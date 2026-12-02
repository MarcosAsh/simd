#!/usr/bin/env python3

import argparse
import csv
import math
import operator
import re
import sys
from bisect import bisect_right
from collections import Counter, defaultdict
from functools import lru_cache
from pathlib import Path
from tempfile import TemporaryDirectory


pp_string = r'"(?:\\.|[^"\\])*"' + r"|'(?:\\.|[^'\\])*'"
pp_word = re.compile(pp_string + r'|\b\w+\b')
pp_arg = re.compile(pp_string + r'|[(),]')
pp_comment = re.compile(pp_string + r'|/\*.*?\*/|//[^\n]*', re.S)
pp_define = re.compile(r'(\w+)(?:\(([^()]*)\))?\s*(.*)')
pp_paste = re.compile(r'\s*##\s*')
pp_compare = {'==': operator.eq, '!=': operator.ne, '>': operator.gt,
              '<': operator.lt, '<=': operator.le, '>=': operator.ge}


@lru_cache(maxsize=256)
def source_lines(path):
    code = path.read_text(errors='replace').replace('\\\n', '\v')

    def strip(m):
        s = m[0]
        if s.startswith('/'):
            return ' ' + ''.join(re.findall(r'[\n\v]', s))
        return s

    result = []
    line = 1
    for s in pp_comment.sub(strip, code).split('\n'):
        if s.strip():
            result.append((line, s.replace('\v', ' ')))
        line += 1 + s.count('\v')
    return result


class PartialCall(Exception):
    pass


def macro_args(s, start):
    depth = 0
    args = []
    for m in pp_arg.finditer(s, start):
        token = m[0]
        if token == '(':
            depth += 1
        elif token == ')' and depth:
            depth -= 1
        elif not depth and token in (',', ')'):
            args.append(s[start:m.start()].strip())
            start = m.end()
            if token == ')':
                return args, start
    raise PartialCall


def expand_macros(s, macros, busy=frozenset()):
    out = []
    end = 0
    for m in pp_word.finditer(s):
        name = m[0]
        if m.start() < end or name not in macros or name in busy:
            continue
        params, body = macros[name]
        pos = m.end()
        blocked = busy | {name}
        while params is None and body in macros and body not in blocked:
            blocked = blocked | {body}
            params, body = macros[body]
        if params is not None:
            opening = re.match(r'\s*\(', s[pos:])
            if not opening:
                continue
            args, pos = macro_args(s, pos + opening.end())
            if params and params[-1] == '...':
                n = len(params) - 1
                args[n:] = [', '.join(args[n:])]
                params = (*params[:n], '__VA_ARGS__')
            raw = dict(zip(params, args))
            values = {}

            def subst(key):
                arg = key[0]
                if arg not in raw:
                    return arg
                if (body[:key.start()].rstrip().endswith('##') or
                    body[key.end():].lstrip().startswith('##')):
                    return raw[arg] or '\0'
                if arg not in values:
                    values[arg] = expand_macros(raw[arg], macros, busy)
                return values[arg]

            body = pp_word.sub(subst, body)
        body = pp_paste.sub('', body).replace('\0', '')
        out.append(s[end:m.start()])
        out.append(expand_macros(body, macros, blocked))
        end = pos
    return ''.join(out) + s[end:]


def pp_truth(expr, macros):
    expr = expr.strip()
    for sep in ('||', '&&'):
        if sep in expr:
            vals = [pp_truth(v, macros) for v in expr.split(sep)]
            decisive = sep == '||'
            if decisive in vals:
                return decisive
            return None if None in vals else not decisive
    if expr.startswith('!'):
        v = pp_truth(expr[1:], macros)
        return None if v is None else not v
    value = expand_macros(expr, macros).strip('() ')
    if value.isdigit():
        return bool(int(value))
    m = re.fullmatch(r'(\d+)\s*([!=<>]=|[<>])\s*(\d+)', value)
    if m:
        return pp_compare[m[2]](int(m[1]), int(m[3]))
    return None


@lru_cache(maxsize=1024)
def dispatch_header(path):
    return any(re.match(r'^\s*#\s*define\b', line) and '->' in line
               and next(member_stores(pp_paste.sub('', line)), None)
               for _, line in source_lines(path))


def expanded_lines(root, path):
    macros = {}
    archdir = root.joinpath(*path.relative_to(root).parts[:2])

    def read(p, parents, inherited=()):
        stack = []
        lines = source_lines(p)
        i = 0
        while i < len(lines):
            number, s = lines[i]
            i += 1
            cmd = re.match(r'^\s*#\s*(\w+)\s*(.*)', s)
            op, arg = cmd.groups() if cmd else ('', '')
            arg = arg.strip()
            if op in ('if', 'ifdef', 'ifndef'):
                if op == 'if':
                    active = pp_truth(arg, macros)
                elif arg.startswith(('HAVE_', 'CONFIG_', 'ARCH_', '__')):
                    active = None
                else:
                    active = (arg in macros) == (op == 'ifdef')
                stack.append((active, active, arg))
            elif op in ('else', 'elif') and stack:
                _, taken, old = stack.pop()
                cond = True if op == 'else' else pp_truth(arg, macros)
                active = False if taken or cond is False else cond
                if active and taken is None:
                    active = None
                if taken is False or cond is True:
                    taken = cond
                stack.append((active, taken, arg or '!(' + old + ')'))
            elif op == 'endif' and stack:
                stack.pop()
            elif any(active is False for active, _, _ in stack):
                continue
            elif op == 'define':
                m = pp_define.fullmatch(arg)
                if m:
                    name, params, body = m.groups()
                    if params is not None:
                        params = tuple(map(str.strip, params.split(',')))
                    macros[name] = (params, body.strip())
            elif op == 'undef':
                macros.pop(arg, None)
            elif op == 'include' and re.fullmatch(r'"[^"]+"', arg):
                name = arg[1:-1]
                inc = (p.parent / name).resolve()
                if not inc.is_file():
                    inc = (root / name).resolve()
                if inc == p or inc in parents or not inc.is_file():
                    continue
                if (archdir not in inc.parents and
                    name != 'libavcodec/bit_depth_template.c' and
                    not (inc.suffix == '.h' and dispatch_header(inc))):
                    continue
                if inc.name in ('cpu.h', 'asm.h'):
                    continue
                extra = tuple(g for a, _, g in stack if a is None)
                yield from read(inc, parents | {p}, inherited + extra)
            elif not cmd and (p.suffix == '.c' or p.name.endswith('init.h')):
                while True:
                    try:
                        code = expand_macros(s, macros)
                        break
                    except PartialCall:
                        if (i == len(lines) or
                            lines[i][1].lstrip().startswith('#')):
                            code = s
                            break
                        s += ' ' + lines[i][1].lstrip()
                        i += 1
                guards = tuple(g for a, _, g in stack if a is None)
                yield p, number, code, inherited + guards

    macros['AV_GLUE'] = (('a', 'b'), 'a ## b')
    macros['AV_JOIN'] = (('a', 'b'), 'AV_GLUE(a, b)')
    yield from read(path, set())


INDEX_TOKEN = re.compile(r'\w+|==|!=|<=|>=|<<|>>|&&|\|\||\+\+|--|\S', re.ASCII)
INTEGER = re.compile(r'(0[xX][0-9a-fA-F]+|0[bB][01]+|0[0-7]*|[1-9][0-9]*)'
                     r'(?:[uU](?:ll|LL|[lL])?|(?:ll|LL|[lL])[uU]?)?')
PRECEDENCE = {
    op: level for level, group in enumerate((
        '||', '&&', '|', '^', '&', '== !=', '< > <= >=', '<< >>', '+ -',
        '* / %'), 1) for op in group.split()
}
UNARY = {'+': operator.pos, '-': operator.neg, '~': operator.invert,
         '!': operator.not_}
BINARY = {**pp_compare, '+': operator.add, '-': operator.sub, '*': operator.mul,
          '&': operator.and_, '^': operator.xor, '|': operator.or_,
          '<<': operator.lshift, '>>': operator.rshift}


def index_binary(op, a, b):
    if op == '&&' and a == 0:
        return 0
    if op == '||' and a is not None and a != 0:
        return 1
    if a is None or b is None:
        return None
    if op in ('&&', '||'):
        return int(bool(b))
    if op in ('/', '%'):
        if not b:
            return None
        quotient = abs(a) // abs(b)
        if (a < 0) != (b < 0):
            quotient = -quotient
        return quotient if op == '/' else a - quotient * b
    if op in ('<<', '>>') and not 0 <= b < 64:
        return None
    return int(BINARY[op](a, b))


def index_value(expr, constants):
    if expr.isidentifier():
        return constants.get(expr)
    if re.fullmatch(r'0|[1-9][0-9]{0,18}', expr):
        return int(expr)
    tokens = [''] + INDEX_TOKEN.findall(expr)[::-1]
    literals = {}
    unsigned = False
    for token in tokens:
        m = INTEGER.fullmatch(token)
        if m:
            digits = m[1]
            base = 8 if re.fullmatch(r'0[0-7]*', digits) else 0
            try:
                value = int(digits, base)
            except ValueError:
                return None
            literals[token] = value
            if ('u' in token.lower() or
                    (digits.startswith('0') and value >= 2**31)):
                unsigned = True

    def bounded(value):
        # Folding outside this range needs the unsigned type's width.
        if unsigned and value is not None and not 0 <= value < 2**32:
            return None
        return value

    def operand():
        token = tokens.pop()
        if token == '(':
            value = expression()
            if tokens.pop() != ')':
                raise ValueError
            return value
        if token in UNARY:
            value = operand()
            return None if value is None else bounded(int(UNARY[token](value)))
        if token.isidentifier():
            return bounded(constants.get(token))
        return bounded(literals[token])

    def expression(level=0):
        value = operand()
        while PRECEDENCE.get(tokens[-1], 0) > level:
            op = tokens.pop()
            value = bounded(index_binary(op, value, expression(PRECEDENCE[op])))
        if level == 0 and tokens[-1] == '?':
            tokens.pop()
            yes = expression()
            if tokens.pop() != ':':
                raise ValueError
            no = expression()
            if value is not None:
                value = yes if value else no
        return value

    try:
        value = expression()
        return value if tokens == [''] else None
    except (KeyError, RecursionError, ValueError):
        return None


@lru_cache(maxsize=4096)
def constant_declarations(path):
    values = {}
    s = path.read_text(errors='replace').replace('\\\n', '')
    s = re.sub(r'/\*.*?\*/|//[^\n]*', ' ', s, flags=re.S)
    for name, expr in re.findall(
        r'^\s*#\s*define[ \t]+([A-Z]\w*)[ \t]+(.*)$', s, re.M
    ):
        values.setdefault(name, set()).add(index_value(expr.strip(), {}))
    for body in re.findall(r'\benum\s*(?:\w+\s*)?\{([^{}]*)\}', s):
        local = {}
        value = -1
        conditional = '#' in body
        if conditional:
            body = re.sub(r'^\s*#.*$', '', body, flags=re.M)
        for item in body.split(','):
            decl = re.fullmatch(r'\s*(\w+)\s*(?:=\s*(.+))?\s*',
                                item, re.S)
            if not decl or conditional:
                value = None
            elif decl[2] is not None:
                value = index_value(decl[2].strip(), local)
            elif value is not None:
                value += 1
            if decl:
                values.setdefault(decl[1], set()).add(value)
                if value is not None:
                    local[decl[1]] = value
    return values


def resolved_indices(values):
    return {name: next(iter(v)) for name, v in values.items()
            if len(v) == 1 and None not in v}


@lru_cache(maxsize=16)
def library_indices(directory):
    values = defaultdict(set)
    for path in directory.rglob('*.h'):
        for name, definitions in constant_declarations(path).items():
            values[name].update(definitions)
    conflicts = {k for k, v in values.items() if len(v) > 1}
    return resolved_indices(values), conflicts


def index_constants(root, lib):
    return library_indices(root / lib)[0]


@lru_cache(maxsize=4096)
def include_files(root, path):
    includes = []
    for header in re.findall(r'^\s*#\s*include\s*"([^"]+)"',
                             path.read_text(errors='replace'), re.M):
        inc = path.parent / header
        if not inc.is_file():
            inc = root / header
        if inc.is_file() and root in inc.resolve().parents:
            includes.append(inc.resolve())
    return includes


def unit_constants(root, path, constants):
    _, conflicts = library_indices(root / path.relative_to(root).parts[0])
    pending = [path]
    seen, values = set(), defaultdict(set)
    while pending:
        source = pending.pop()
        if source in seen:
            continue
        seen.add(source)
        decls = constant_declarations(source)
        for name in conflicts.intersection(decls):
            values[name].update(decls[name])
        pending.extend(include_files(root, source))
    return constants | resolved_indices(values)


BRACKET = re.compile(pp_string + r'|\[|\]')


def index_spans(text, start=0):
    depth = 0
    for m in BRACKET.finditer(text, start):
        if m[0] == '[':
            if not depth:
                opening = m.start()
            depth += 1
        elif m[0] == ']' and depth:
            depth -= 1
            if not depth:
                yield opening, m.end()


def replace_indices(member, replace):
    parts = []
    pos = 0
    for start, end in index_spans(member):
        field = ''.join(member[pos:start].split())
        parts.extend((field, '[', replace(member[start+1:end-1].strip()), ']'))
        pos = end
    return ''.join(parts) + ''.join(member[pos:].split())


def canonical_member(member, constants, unresolved=None):
    def fold(expr):
        value = index_value(expr, constants)
        if value is None:
            if unresolved is not None:
                unresolved.add(expr)
            return expr
        return str(value)

    return replace_indices(member, fold)


def array_dimensions(root, lib, constants):
    fields = {}
    for path in (root / lib).rglob('*.h'):
        s = re.sub(r'/\*.*?\*/|//[^\n]*', ' ',
                   path.read_text(errors='replace'), flags=re.S)
        for block in re.finditer(
            r'\btypedef\s+struct\s*(?:\w+\s*)?\{([^{}]*)\}\s*(\w+)\s*;', s
        ):
            body, typ = block.groups()
            for name, expr in re.findall(
                r'(?:\(\s*\*\s*|\b\w+\s+)(\w+)\s*\[([^\]]+)\]', body
            ):
                fields.setdefault((typ, name), set()).add(
                    index_value(expr.strip(), constants))
            for sub, name in re.findall(r'\b(\w+)\s+(\w+)\s*;', body):
                fields.setdefault((typ, name), set()).add(sub)
    return {key: next(iter(v)) for key, v in fields.items() if len(v) == 1}


def member_slots(member, loops, guards, typ, dimensions, constants, unresolved=None):
    members = [member]
    for expr in loops:
        m = re.fullmatch(r'(?:int|unsigned)?(\w+)=(\d+);\1(<=?)(.+);'
                         r'(?:\+\+\1|\1\+\+)', expr)
        if not m:
            continue
        var = re.compile(r'\b' + m[1] + r'\b')
        if not var.search(member):
            continue
        limit = index_value(m[4], constants)
        length = re.fullmatch(r'FF_ARRAY_ELEMS\(\w+->([\w.]+)\)', m[4])
        compact = re.sub(r'\s+', '', member)
        field_path = compact.split('[', 1)[0]
        plane_loop = (m[3] == '<' and
                      re.fullmatch(r'(?:\w+->)?nb_planes', m[4]) and
                      compact == f'{field_path}[{m[1]}]')
        if plane_loop or (length and field_path == length[1]):
            limit = typ
            for field in field_path.split('.'):
                limit = dimensions.get((limit, field))
        if type(limit) is not int or limit > 64:
            members = [replace_indices(v, lambda s: '' if var.search(s) else s)
                       for v in members]
            continue
        stop = limit + (m[3] == '<=')
        slots = []
        for n in range(int(m[2]), stop):
            for guard, truth in guards:
                if var.search(guard):
                    ok = index_value(guard, {m[1]: n})
                    if ok is not None and bool(ok) != truth:
                        break
            else:
                slots.extend(var.sub(str(n), v) for v in members)
        members = slots
        if not members:
            break
    return [canonical_member(slot, constants, unresolved) for slot in members]


def getter_targets(root, lib):
    targets = {}
    assign = re.compile(
        r'\b(\w+)\s*->\s*(\w+)\s*=\s*'
        r'(ff_\w+_get_(?:fn|func_ptr))\s*\('
    )
    for path in (root / lib).glob('*.c'):
        source = path.read_text()
        if '_get_fn' not in source and '_get_func_ptr' not in source:
            continue
        source = re.sub(r'/\*.*?\*/|//[^\n]*', '', source, flags=re.S)
        for call in assign.finditer(source):
            owner, member, name = call.groups()
            start = source.rfind('\n}', 0, call.start())
            prefix = source[max(start, 0):call.start()]
            types = re.findall(
                r'\b(\w+)\s*\*\s*' + owner + r'\s*[,)=;]', prefix
            )
            if types:
                target = types[-1], member
                targets.setdefault(name, set()).add(target)
    if 'ff_yuv2rgb_get_func_ptr' in targets:
        targets['ff_yuv2rgb_init'] = targets['ff_yuv2rgb_get_func_ptr']
    return targets


LIBS = ('libavcodec', 'libavfilter', 'libswscale', 'libswresample',
        'libavutil')
ARCHES = ('x86', 'aarch64', 'arm', 'riscv', 'loongarch', 'ppc', 'mips', 'wasm')
ALL_DEPTHS = frozenset(range(8, 17))
DEPTH = r'(?:bit_?depth|bpp|bd|depth|bpc|bits_per_raw_sample)'
FEATURE = re.compile(
    r'\b(?:EXTERNAL_|INLINE_|X86_|PPC_|AV_CPU_FLAG_)([A-Z0-9_]+)'
    r'|\bhave_([a-z0-9_]+)\s*\(')
ISA = re.compile(
    r'(?:^|_)(mmx(?:ext)?|sse(?:[234]|42)?|ssse3|avx(?:2|512icl|512)?|'
    r'aesni|fma[34]|xop|bmi[12]|neon|dotprod|i8mm|sve2?|sme2?|'
    r'armv[568](?:te)?|vfp(?:v3)?|rvv|rvb|rvi|lsx|lasx|mmi|msa|'
    r'altivec|vsx|simd128)(?:_|$)', re.I)
TYPE_VAR = re.compile(r'\b(\w+)\s*\*\s*(?:const\s+)?(\w+)\b')
REF = re.compile(pp_string + r'|\b(\w+)\s*->\s*(?=(\w+))')
SUFFIX = re.compile(r'\s*(?:\.\s*\w+|\[)')
ASSIGN = re.compile(r'\s*=(?!=)')
TOKEN = re.compile(pp_string + r'|\w+|->|==|!=|>=|<=|&&|\|\||\+\+|--|[^\s]')
SIMPLE = re.compile(r'&?\s*(\w+(?:\[\w+\](?:\.\w+)?)?)$')


def member_refs(text):
    for ref in REF.finditer(text):
        if ref[1] is None:
            continue
        end = ref.end(2)
        while suffix := SUFFIX.match(text, end):
            end = suffix.end()
            if text[end-1] == '[':
                span = next(index_spans(text, end-1), None)
                if span is None:
                    break
                end = span[1]
        else:
            yield ref[1], text[ref.start(2):end], ref.start(), end


def member_stores(stmt):
    for owner, member, start, end in member_refs(stmt):
        assign = ASSIGN.match(stmt, end)
        if assign:
            yield owner, member, start, assign.end()


def strip_outer(s):
    while s.startswith('(') and s.endswith(')'):
        n = 0
        for i, c in enumerate(s):
            n += (c == '(') - (c == ')')
            if n == 0:
                break
        if i != len(s) - 1:
            break
        s = s[1:-1]
    return s


@lru_cache(maxsize=8192)
def condition(s, positive):
    """Possible sample depths and CPU requirements on one control-flow edge."""
    s = strip_outer(s)
    for sep in ('||', '&&'):
        parts = re.split(re.escape(sep), s)
        if len(parts) == 1:
            continue
        terms = [parts[0]]
        for part in parts[1:]:
            if terms[-1].count('(') != terms[-1].count(')'):
                terms[-1] += sep + part
            else:
                terms.append(part)
        if len(terms) > 1:
            values = [condition(t, positive) for t in terms]
            conj = (sep == '&&') == positive
            op = frozenset.intersection if conj else frozenset.union
            depths = op(*(v[0] for v in values))
            flags = [v[1] for v in values]
            if not conj and all(flags):
                return depths, frozenset({'(' + '|'.join(
                    '+'.join(sorted(f)) for f in flags) + ')'})
            return depths, frozenset.union(*flags) if conj else frozenset()
    if s.startswith('!'):
        return condition(s[1:], not positive)
    literal = re.fullmatch(r'(\d+)(==|!=|<=|>=|<|>)(\d+)', s)
    if literal:
        value = pp_compare[literal[2]](int(literal[1]), int(literal[3]))
        return (ALL_DEPTHS if value == positive else frozenset()), frozenset()
    if s in ('high_bit_depth', 'high_depth'):
        return condition('bit_depth>8', positive)
    reverse = re.fullmatch(r'(\d+)(==|!=|>=|<=|>|<)([\w.>\-]+)', s)
    if reverse:
        op = reverse[2].translate(str.maketrans('<>', '><'))
        s = reverse[3] + op + reverse[1]
    m = re.fullmatch(r'(?:\w+(?:->|\.))*' + DEPTH +
                     r'(==|!=|<=|>=|<|>)(\d+)', s, re.I)
    if m:
        ok = pp_compare[m[1]]
        return frozenset(d for d in ALL_DEPTHS
                         if ok(d, int(m[2])) == positive), frozenset()
    flags = {a or b.upper() for a, b in FEATURE.findall(s) if positive}
    if positive:
        for n in re.findall(r'ff_rv_vlen_least\((\d+)\)|\bzvl(\d+)b\b', s):
            flags.add('VLEN>=' + (n[0] or n[1]))
        for unit, n in re.findall(r'\bvlen(b?)>=(\d+)', s):
            flags.add(f'VLEN>={int(n) * (8 if unit else 1)}')
    return ALL_DEPTHS, frozenset(flags)


def restrictions(guards):
    depths, flags = ALL_DEPTHS, frozenset()
    for expr, positive in guards:
        d, f = condition(expr, positive)
        depths &= d
        flags |= f
    return depths, flags


class TranslationUnit:
    def __init__(self, root, path):
        self.ends = []
        self.lines = []
        parts = []
        size = 0
        for p, line, code, guards in expanded_lines(root, path):
            parts.append(code)
            size += len(code) + 1
            self.ends.append(size)
            self.lines.append((p, line, guards))
        self.code = '\n'.join(parts)
        self.tokens = list(TOKEN.finditer(self.code))
        self.words = [m[0] for m in self.tokens]
        self.pairs = {}
        self.local = set()
        stack = {'(': [], '[': [], '{': []}
        for i, t in enumerate(self.words):
            if t in stack:
                stack[t].append(i)
            elif t in (')', ']', '}'):
                opening = stack[{')': '(', ']': '[', '}': '{'}[t]]
                if opening:
                    j = opening.pop()
                    self.pairs[j] = i
                    self.pairs[i] = j

    def span(self, a, b):
        if a >= b:
            return ''
        return self.code[self.tokens[a].start():self.tokens[b - 1].end()]

    def definitions(self):
        i = 0
        while i < len(self.words):
            if self.words[i] == '{' and i in self.pairs:
                end = self.pairs[i]
                if i and self.words[i - 1] == ')' and i - 1 in self.pairs:
                    a = self.pairs[i - 1]
                    if a and self.words[a - 1].isidentifier():
                        name = self.words[a - 1]
                        j = a - 1
                        while j and self.words[j-1] not in (';', '}', '{'):
                            j -= 1
                        if 'static' in self.words[j:a]:
                            self.local.add(name)
                        yield name, self.span(a+1, i-1), i+1, end
                i = end
            i += 1

    def statements(self, start, limit):
        words = self.words
        pairs = self.pairs

        def sequence(i, end, guards, switch='', loops=()):
            cases = []
            prev_label = False
            while i < end:
                if words[i] in ('case', 'default'):
                    j = i + 1
                    while j < end and words[j] != ':':
                        j += 1
                    if not prev_label:
                        cases.clear()
                    cases.append(''.join(words[i+1:j]))
                    prev_label = True
                    i = j + 1
                    continue
                branch = guards
                if switch and cases and all(
                        n.isdigit() or n.startswith('AV_SAMPLE_FMT_')
                        for n in cases):
                    expr = '||'.join(switch + '==' + n for n in cases)
                    branch += ((expr, True),)
                prev_label = False
                i, rest = yield from statement(i, end, branch, loops)
                if not switch:
                    guards += rest
            return i

        def statement(i, end, guards, loops):
            w = words[i]
            if w == '{' and i in pairs:
                j = min(pairs[i], end)
                yield from sequence(i + 1, j, guards, loops=loops)
                return j + 1, ()
            if w == 'do' and i + 1 < end:
                return (yield from statement(i + 1, end, guards, loops))
            if (w in ('if', 'for', 'while', 'switch') and i + 1 in pairs
                    and words[i + 1] == '('):
                j = pairs[i + 1] + 1
                expr = ''.join(words[i+2:j-1])
                if j >= end:
                    return j, ()
                if w == 'switch' and words[j] == '{' and j in pairs:
                    k = min(pairs[j], end)
                    yield from sequence(j+1, k, guards, expr, loops)
                    return k + 1, ()
                inside = guards + (((expr, True),) if w == 'if' else ())
                if w == 'for':
                    loops += (expr,)
                k, _ = yield from statement(j, end, inside, loops)
                exits = words[j] in ('return', 'continue') or (
                    words[j] == '{' and k >= 3 and
                    words[k-2:k] == [';', '}'] and
                    words[k-3] in ('return', 'continue'))
                rest = ((expr, False),) if exits and w == 'if' else ()
                if k < end and words[k] == 'else':
                    k, other = yield from statement(
                        k+1, end, guards + ((expr, False),), loops)
                    if exits:
                        rest += other
                return k, rest
            j = i
            while j < end and words[j] != ';':
                if words[j] in ('(', '[', '{') and j in pairs:
                    j = pairs[j]
                j += 1
            yield i, j, guards, loops
            if w == 'av_assert0' and i+1 in pairs:
                return j+1, ((''.join(words[i+2:pairs[i+1]]), True),)
            return j+1, ()

        yield from sequence(start, limit, ())


def possible_symbols(rhs, guards):
    rhs = strip_outer(rhs.strip())
    if '?' in rhs and ':' in rhs:
        cond, arms = rhs.split('?', 1)
        yes, no = arms.split(':', 1)
        for value, truth in ((yes, True), (no, False)):
            yield from possible_symbols(value, guards + (
                (re.sub(r'\s+', '', cond), truth),))
    else:
        rhs = re.sub(r'^\(\s*\w+\s*\*?\s*\)\s*', '', rhs)
        m = SIMPLE.fullmatch(re.sub(r'\s+', '', rhs))
        if m:
            yield m[1], guards


def infer_flag(symbol, func, compile_flags, arch):
    for text in (symbol, func):
        m = ISA.search(text)
        if m:
            return m[1].upper()
    for expr in reversed(compile_flags):
        for tag in re.findall(r'(?<!!)\bHAVE_(\w+)', expr):
            base = tag.split('_')[0]
            if ISA.fullmatch(base):
                return base
            if tag.startswith(('RV_', 'MIPSFPU')):
                return tag
    return arch.upper()


def scan_arch(root, lib, arch, getters, constants, dimensions, audit,
              audit_indices=False):
    directory = root / lib / arch
    outputs = output_parameters(root, directory)
    scalar = scalar_callbacks(directory)
    constraints = scale_constraints if lib == 'libswscale' else restrictions
    universe = SCALE_PAIRS if lib == 'libswscale' else ALL_DEPTHS
    records, edges = defaultdict(list), defaultdict(set)
    for path in sorted(directory.rglob('*.c')):
        if 'template' in path.stem:
            continue
        unit = TranslationUnit(root, path)
        local_constants = unit_constants(root, path, constants)
        defs = list(unit.definitions())
        symbols = {name for name, _, _, _ in defs}

        def identity(name):
            return (path if name in unit.local else None, name)

        for name, params, a, b in defs:
            getter = getters.get(name.removesuffix('_' + arch), ())
            body = unit.span(a, b)
            if not (getter or 'init' in name or ('->' in body and '=' in body) or
                    name in outputs or TYPE_VAR.search(params)):
                continue
            aliases = cast_aliases(unit, a, b)
            types = {var: typ for typ, var in TYPE_VAR.findall(params)}
            types.update((var, typ) for typ, var in TYPE_VAR.findall(body)
                         if typ[:1].isupper() and typ != 'NULL')
            for i, j, guards, loops in unit.statements(a, b):
                if i >= j:
                    continue
                stmt = unit.span(i, j)
                loc = bisect_right(unit.ends, unit.tokens[i].start())
                origin, line, cpp = unit.lines[loc]
                stores = list(member_stores(stmt))
                if stores:
                    rhs = stmt[stores[-1][3]:]
                    dest = [(types.get(owner), member, start)
                            for owner, member, start, _ in stores]
                elif (out := indirect_store(stmt, params, outputs.get(name))):
                    targets, rhs = out
                    dest = [(typ, member, None) for typ, member in targets]
                elif getter and unit.words[i] == 'return':
                    rhs = unit.span(i+1, j)
                    dest = [(typ, member, None) for typ, member in getter]
                else:
                    call = re.match(r'^(\w+)\s*\(', stmt)
                    if call:
                        edges[identity(call[1])].add(
                            (identity(name), constraints(guards)))
                        if 'init' in name and call[1].isupper():
                            audit['macro'].add((origin, line, call[1]))
                    continue
                if audit_indices:
                    for typ, member, start in dest:
                        if '[' not in member:
                            continue
                        unresolved = set()
                        member_slots(member, loops, guards, typ, dimensions,
                                     local_constants, unresolved)
                        if unresolved:
                            pos = unit.tokens[i].start() + (start or 0)
                            loc_index = bisect_right(unit.ends, pos)
                            p, n, _ = unit.lines[loc_index]
                            offset = pos - (unit.ends[loc_index-1] if loc_index else 0)
                            source = (stmt[start:] if start is not None
                                      else f'{member} = {rhs}')
                            audit['index'].add((p, n, offset, source.strip()))
                dest = [(typ, member) for typ, member, _ in dest if typ]
                found = False
                branches = assigned_symbols(rhs, guards, aliases)
                for symbol, conditions in branches:
                    if identity(symbol) in scalar:
                        audit['scalar'].add((origin, line, symbol))
                        continue
                    if (symbol.isupper() or symbol.endswith('_c') or
                        symbol in ('ff_op_priv_free', 'ff_op_priv_unref') or
                        not (symbol.startswith('ff_') or symbol in symbols or
                             ISA.search(symbol))):
                        continue
                    depths, flags = constraints(conditions)
                    for typ, member in dest:
                        for slot in member_slots(member, loops, conditions, typ,
                                                 dimensions, local_constants):
                            for fmt in audio_variants(typ, slot, conditions):
                                key = typ, slot, fmt
                                records[identity(name)].append((
                                    key, depths, flags, symbol, cpp, origin))
                                found = True
                if stores and not found and dest:
                    audit['other'].add((origin, line, stmt.strip()))
                if found:
                    end_loc = bisect_right(unit.ends, unit.tokens[j-1].start())
                    for p, ln, _ in unit.lines[loc:end_loc+1]:
                        audit['hit'].add((p, ln))

    @lru_cache(None)
    def callers(name, visited=frozenset()):
        contexts = set()
        for parent, (depths, flags) in edges[name]:
            if parent in visited or parent == name:
                continue
            for d, f in callers(parent, visited | {name}):
                contexts.add((depths & d, flags | f))
        return contexts or {(universe, frozenset())}

    for name, sites in records.items():
        for inherited, required in callers(name):
            for key, depths, flags, symbol, cpp, origin in sites:
                d = depths & inherited
                if key[0] in ('VP9DSPContext', 'VVCDSPContext'):
                    d &= {8, 10, 12}
                f = flags | required
                flag = '+'.join(sorted(f))
                if not flag:
                    flag = infer_flag(symbol, name[1], cpp, arch)
                if d:
                    yield key, d, (flag, symbol), origin


def partition(sites):
    by_depth = defaultdict(lambda: defaultdict(set))
    for arch, depths, impl in sites:
        for d in depths:
            by_depth[d][arch].add(impl)
    groups = []
    for d, impls in sorted(by_depth.items()):
        if groups and groups[-1][1]+1 == d and impls == groups[-1][2]:
            groups[-1][1] = d
        else:
            groups.append([d, d, impls])
    for lo, hi, impls in groups:
        label = '' if (lo, hi) == (8, 16) else str(lo)
        if label and lo != hi:
            label += '..' + str(hi)
        yield label, impls


def output_parameters(root, directory):
    targets = defaultdict(lambda: defaultdict(set))
    call = re.compile(r'\b(ff_\w*init\w*)\s*\(')
    for path in directory.rglob('*.c'):
        raw = path.read_text(errors='replace')
        if not re.search(r'&\s*\w+\s*->', raw) or 'init' not in raw:
            continue
        unit = TranslationUnit(root, path)
        for _, params, a, b in unit.definitions():
            types = {v: t for t, v in TYPE_VAR.findall(params)}
            body = unit.span(a, b)
            for m in call.finditer(body):
                args, _ = macro_args(body, m.end())
                for pos, arg in enumerate(args):
                    for owner, member, start, end in member_refs(arg):
                        if (arg[:start].strip() == '&' and end == len(arg)
                                and owner in types):
                            targets[m[1]][pos].add((types[owner], member))
    return targets


def indirect_store(stmt, params, targets):
    m = re.fullmatch(r'\*\s*(\w+)\s*=\s*(.+)', stmt, re.S)
    if m and targets:
        args, _ = macro_args(params + ')', 0)
        for pos, keys in targets.items():
            if pos < len(args) and re.search(r'\b' + m[1] + '$', args[pos]):
                return keys, m[2]


def cast_aliases(unit, a, b):
    aliases = defaultdict(list)
    store = r'\b(\w+)\s*=\s*\(\s*\w+\s*\)\s*&?\s*(ff_\w+)'
    if re.search(store, unit.span(a, b)):
        for i, j, guards, _ in unit.statements(a, b):
            m = re.fullmatch(store, unit.span(i, j))
            if m:
                aliases[m[1]].append((m[2], guards))
    return aliases


def assigned_symbols(rhs, guards, aliases):
    for sym, cond in possible_symbols(rhs, guards):
        for name, extra in aliases.get(sym, ((sym, ()),)):
            yield name, cond + extra


def scalar_callbacks(directory):
    types = (r'void|int|unsigned|signed|long|short|char|float|double|'
             r'u?int(?:8|16|32|64|ptr)_t|ptrdiff_t|size_t')
    scalar = re.compile(r'\b(?:' + types + r')\b')
    decl = re.compile(r'\b(?:' + types + r')\b\s*\**\s*(\w+)')
    functions = re.compile(
        r'^(static\s+)?(?:(?:inline|av_\w+)\s+)*(?:' + types + r')\s+(\w+)\s*'
        r'\(([^(){};#]*)\)\s*\{(.*?)^\}', re.M | re.S)
    allowed = set('const restrict if else for while return sizeof break '
                  'continue FFSWAP FFMIN FFMAX FFABS'.split())
    if directory.name == 'mips':
        allowed.add('av_clip_uint8')
    proven, unknown = set(), set()
    for path in directory.rglob('*.c'):
        source = pp_comment.sub(lambda m: ' ' if m[0].startswith('/')
                                else m[0], path.read_text(errors='replace'))
        helpers, pending = set(), defaultdict(set)
        for static, name, params, body in functions.findall(source):
            key = (path if static else None, name)
            if (re.search(r'[#\\\x22\x27]', body) or
                    body.count('{') != body.count('}')):
                unknown.add(key)
                continue
            code = params + ';' + body
            variables = set(decl.findall(code))
            var = r'[A-Za-z_]\w*(?:\s*=\s*\d+)?'
            for group in re.findall(r'\b(?:' + types + r')\s+(' + var +
                                    r'(?:\s*,\s*' + var + r')+)\s*;', body):
                variables.update(re.findall(r'[A-Za-z_]\w*', group))
            words = set(re.findall(r'\b[A-Za-z_]\w*\b', scalar.sub('', code)))
            deps = words - allowed - variables
            calls = set(re.findall(r'\b(\w+)\s*\(', body)) - allowed
            if deps - calls:
                unknown.add(key)
            else:
                pending[key].update(calls)
        while pending:
            ready = {key for key, deps in pending.items()
                     if deps <= helpers and key not in unknown}
            if not ready:
                unknown.update(pending)
                break
            proven.update(ready)
            helpers.update(name for p, name in ready if p)
            for key in ready:
                del pending[key]
    return proven - unknown


SCALE_BITS = (8, 9, 10, 12, 14, 16, 32)
SCALE_PAIRS = frozenset((s, d) for s in SCALE_BITS for d in SCALE_BITS)
SCALE_FIELD = re.compile(r'\b(?:\w+(?:->|\.))*(srcBpc|dstBpc)\b')


@lru_cache(maxsize=1024)
def scale_predicate(expr, positive):
    rgb = r'(?:isAnyRGB\(\w+->opts\.src_format\)|\w+->opts\.src_format' \
          r'==AV_PIX_FMT_PAL8)'
    expr = re.sub(rgb, lambda m: '(srcBpc==16&&' + m[0] + ')', expr)
    if not SCALE_FIELD.search(expr):
        return SCALE_PAIRS if condition(expr, positive)[0] else frozenset()
    possible = set()
    for src, dst in SCALE_PAIRS:
        def value(m):
            return str(src if m[1] == 'srcBpc' else dst)

        if condition(SCALE_FIELD.sub(value, expr), positive)[0]:
            possible.add((src, dst))
    return frozenset(possible)


def scale_constraints(guards):
    pairs = SCALE_PAIRS
    for expr, positive in guards:
        pairs &= scale_predicate(expr, positive)
    return pairs, restrictions(guards)[1]


def scale_range(bits):
    runs = []
    prev = False
    for depth in SCALE_BITS:
        if depth in bits:
            if prev and depth != 32:
                runs[-1][1] = depth
            else:
                runs.append([depth, depth])
        prev = depth in bits
    return '|'.join(str(lo) if lo == hi else f'{lo}..{hi}' for lo, hi in runs)


def scale_partition(sites):
    by_src = defaultdict(lambda: defaultdict(lambda: defaultdict(set)))
    for arch, pairs, impl in sites:
        for src, dst in pairs:
            by_src[src][dst][arch].add(impl)

    rectangles = defaultdict(set)
    for src, targets in by_src.items():
        dests = defaultdict(set)
        for dst, impls in targets.items():
            signature = frozenset((a, frozenset(f)) for a, f in impls.items())
            dests[signature].add(dst)
        for signature, bits in dests.items():
            rectangles[(signature, frozenset(bits))].add(src)
    for (signature, dests), sources in rectangles.items():
        dims = [('src', sources), ('dst', dests)]
        label = ','.join(k + '=' + scale_range(bits) for k, bits in dims
                         if len(bits) < len(SCALE_BITS))
        yield label, dict(signature)


AUDIO_FORMATS = ('U8', 'S16', 'S32', 'FLT', 'DBL', 'S64',
                 'U8P', 'S16P', 'S32P', 'FLTP', 'DBLP', 'S64P')
AUDIO_TEST = re.compile(r'\b(?:\w+(?:->|\.))*(format|fmt|out_fmt|in_fmt)'
                        r'(==|!=)AV_SAMPLE_FMT_(\w+)')


@lru_cache(maxsize=1024)
def audio_suffixes(context, guards):
    if context == 'AudioConvert':
        pairs = ((a, b) for a in AUDIO_FORMATS for b in AUDIO_FORMATS)
    elif context == 'FLACDSPContext':
        pairs = ((a, '') for a in ('S16', 'S16P', 'S32', 'S32P'))
    else:
        pairs = ((a, '') for a in ('S16P', 'S32P', 'FLTP', 'DBLP'))

    result = []
    tests = [(expr, yes) for expr, yes in guards if AUDIO_TEST.search(expr)]
    for src, dst in pairs:
        def match(m):
            value = dst if m[1] == 'out_fmt' else src
            ok = (m[2] == '==') == (value == m[3])
            return '1==1' if ok else '1==0'

        if all(condition(AUDIO_TEST.sub(match, expr), yes)[0]
               for expr, yes in tests):
            suffix = f'in={src},out={dst}' if dst else f'fmt={src}'
            result.append(suffix)
    return tuple(result)


def audio_variants(context, member, guards):
    if ((context == 'ResampleContext' and member.startswith('dsp.resample')) or
        (context == 'FLACDSPContext' and member.startswith('decorrelate[')) or
        (context == 'SwrContext' and member.startswith('mix_')) or
        (context == 'AudioConvert' and member == 'simd_f')):
        return audio_suffixes(context, guards)
    return ('',)


def benchmark_slot(test, name):
    """Decode checkasm names for slots whose x86 symbols can be shared."""
    if test == 'sw_scale':
        m = re.fullmatch(r'yuv2yuvX_(\d+)(?:BE|LE)?_\d+_\d+_\d+_'
                         r'(?:approximate|accurate)', name)
        if m:
            return {'yuv2planeX'}, {'dst': int(m[1])}
        m = re.fullmatch(r'hscale_(\d+)_to_(\d+)__fs_\d+_dstW_\d+', name)
        if m:
            return {'hcScale'}, {'src': int(m[1]), 'dst': int(m[2]) - 1}
    if test == 'sw_range_convert':
        m = re.fullmatch(r'(lum|chr)Range(?:From|To)Jpeg(\d+)_\d+', name)
        if m:
            return {m[1] + 'ConvertRange'}, {'dst': int(m[2])}
    if test in ('hevc_sao', 'vvc_sao'):
        m = re.fullmatch(test + r'_(band|edge)_(\d+)_(\d+)', name)
        if m:
            kind, width, depth = m.groups()
            widths = ['8', '16', '32', '48', '64', '80', '96', '112', '128']
            if width in widths:
                prefix = 'sao.' if test == 'vvc_sao' else 'sao_'
                return {f'{prefix}{kind}_filter[{widths.index(width)}]'}, depth
    if test == 'vp9dsp':
        m = re.fullmatch(r'vp9_inv_(\w+)_(\d+)x\2_sub\d+_add_(\d+)', name)
        if m:
            mode, width, depth = m.groups()
            size = ['4', '8', '16', '32']
            modes = ['dct_dct', 'adst_dct', 'dct_adst', 'adst_adst']
            enums = ['DCT_DCT', 'DCT_ADST', 'ADST_DCT', 'ADST_ADST']
            if mode == 'wht_wht':
                return {'itxfm_add[4][0]', 'itxfm_add[4][DCT_DCT]'}, depth
            if mode in modes and width in size:
                i, j = size.index(width), modes.index(mode)
                return {f'itxfm_add[{s}][{t}]'
                        for s in (i, f'TX_{width}X{width}')
                        for t in (j, enums[j])}, depth
    if test == 'h264qpel':
        m = re.fullmatch(r'(avg|put)_h264_qpel_(4|8|16)_mc([0-3])([0-3])_'
                         r'(\d+)', name)
        if m:
            op, width, x, y, depth = m.groups()
            i = ['16', '8', '4'].index(width)
            j = int(x) + 4 * int(y)
            return {f'{op}_h264_qpel_pixels_tab[{i}][{j}]'}, depth
    if test == 'vc1dsp':
        m = re.fullmatch(r'vc1dsp\.((?:avg|put)_vc1_mspel_pixels_tab)_'
                         r'mc([0-3])([0-3])_(8|16)', name)
        if m:
            member, x, y, width = m.groups()
            i = int(width == '8')
            j = int(x) + 4 * int(y)
            return {f'{member}[{i}][{j}]'}, ''
    if test == 'hevc_pel':
        m = re.fullmatch(r'put_hevc_([eq]?pel)(_(?:bi|uni)(?:_w)?)?_'
                         r'(pixels|h|v|hv)(\d+)_(\d+)', name)
        if m:
            pel, op, direction, width, depth = m.groups()
            widths = ['2', '4', '6', '8', '12', '16', '24', '32', '48', '64']
            if width in widths:
                i = widths.index(width)
                y, x = int('v' in direction), int('h' in direction)
                kinds = ('epel', 'qpel') if pel == 'pel' else (pel,)
                return {f'put_hevc_{p}{op or ""}[{i}][{y}][{x}]'
                        for p in kinds}, depth
    if test in ('h264chroma', 'h264pred', 'hevc_add_res', 'hevc_dequant',
                'hevc_idct', 'hevc_pred', 'vvc_alf'):
        m = re.search(r'_(8|9|10|12)$', name)
    elif test == 'vvc_mc':
        m = re.search(r'_(8|10|12)_\d+x\d+$', name)
    else:
        m = re.search(r'_(\d+)bpp$', name)
    return set(), m[1] if m else ''


def timing_depth_matches(variant, depth):
    if isinstance(depth, dict):
        axes = dict(s.split('=') for s in variant.split(',') if '=' in s)
        return all(n in SCALE_BITS and timing_depth_matches(axes.get(k, ''), n)
                   for k, n in depth.items())
    if not depth or not variant:
        return True
    for span in variant.split('|'):
        limits = re.fullmatch(r'(\d+)(?:\.\.(\d+))?', span)
        if limits and (int(limits[1]) <= int(depth)
                       <= int(limits[2] or limits[1])):
            return True
    return False


def rank_gaps(rows, timing_path, ffmpeg):
    with timing_path.open(newline='') as f:
        reader = csv.DictReader(f, delimiter='\t')
        required = {'test', 'function', 'best_asm_isa', 'ratio_B'}
        if not required.issubset(reader.fieldnames or []):
            raise ValueError(f'{timing_path} requires {sorted(required)}')
        timings = list(reader)

    symbols, names, bases = (defaultdict(set) for _ in range(3))
    isas = {b['best_asm_isa'] for b in timings}
    for key, impls in rows.items():
        if impls.get('x86'):
            names[key[2]].add(key)
        for _, symbol in impls.get('x86', ()):
            symbols[(key[0], symbol)].add(key)
            base, _, isa = symbol.rpartition('_')
            if isa in isas:
                bases[base.removeprefix('ff_')].add(key)

    measured = {}
    provenance = timing_path.parent / 'raw' / 'provenance.tsv'
    if provenance.is_file():
        with provenance.open(newline='') as f:
            for r in csv.DictReader(f, delimiter='\t'):
                if r['kind'] == 'simd':
                    k = r['test'], r['function'], r['suffix']
                    measured[k] = r['source'].split('/')[0], r['symbol']

    contexts = {}
    best = {}
    for b in timings:
        test, name, isa = b['test'], b['function'], b['best_asm_isa']
        ratio = float(b['ratio_B'])
        if not math.isfinite(ratio) or ratio <= 0:
            raise ValueError(f'invalid ratio for {test}/{name}')
        ident = measured.get((test, name, isa))
        candidates = symbols.get(ident, set())
        slots, depth = benchmark_slot(test, name)
        scoped_name = name.removeprefix(test + '.')
        if '[' in scoped_name and scoped_name in names:
            slots = {scoped_name}
        if not candidates or (slots and not any(k[2] in slots for k in candidates)):
            if test not in contexts:
                src = ffmpeg / 'tests' / 'checkasm' / (test + '.c')
                contexts[test] = (set(re.findall(r'\w+', pp_comment.sub(
                    ' ', src.read_text()))) if src.is_file() else None)
            candidates = set(bases.get(scoped_name, ()))
            if contexts[test] is None:
                if len(candidates) != 1:
                    continue
            else:
                candidates.update(names.get(scoped_name, ()))
                for slot in slots:
                    candidates.update(names.get(slot, ()))
                candidates = {k for k in candidates if k[1] in contexts[test]}
            if ident:
                candidates = {k for k in candidates if k[0] == ident[0]}
        if slots:
            candidates = {k for k in candidates if k[2] in slots}
        elif len(candidates) > 1:
            named = {k for k in candidates if k[2] == scoped_name}
            candidates = named or candidates
        candidates = [k for k in candidates
                      if timing_depth_matches(k[3], depth)]
        if len(candidates) == 1:
            key = candidates[0]
            record = (test, name, b['ratio_B'])
            if key not in best or ratio > float(best[key][2]):
                best[key] = record
    return best


def inventory(root, audit_indices=False):
    rows, origins = {}, defaultdict(set)
    audit = defaultdict(set)
    for lib in LIBS:
        getters = getter_targets(root, lib)
        constants = index_constants(root, lib)
        dimensions = array_dimensions(root, lib, constants)
        members = defaultdict(set)
        for arch in ARCHES:
            for key, depths, impl, path in scan_arch(
                    root, lib, arch, getters, constants, dimensions, audit,
                    audit_indices):
                members[key].add((arch, depths, impl))
                origins[(lib, *key[:2], arch)].add(path)
        split = scale_partition if lib == 'libswscale' else partition
        for (context, member, fmt), sites in members.items():
            for depth, variants in split(sites):
                rows[(lib, context, member, fmt or depth)] = variants
    return rows, origins, audit


def write_table(path, header, records):
    with path.open('w', newline='') as f:
        writer = csv.writer(f, delimiter='\t', lineterminator='\n')
        writer.writerow(header)
        writer.writerows(records)


def flags(impls, arch):
    return ','.join(sorted({f for f, _ in impls.get(arch, ())}))


def report(root, timing_path, out, verbose):
    rows, sources, audit = inventory(root, verbose)
    matches = rank_gaps(rows, timing_path, root)
    fields = ['library', 'context', 'member', 'variant']
    write_table(out / 'gaps.tsv', fields + list(ARCHES),
                (k + tuple(flags(rows[k], a) for a in ARCHES)
                 for k in sorted(rows)))
    print(f'{len(rows)} slots')
    counts = Counter(k[0] for k in rows)
    print(' '.join(f'{lib}={counts[lib]}' for lib in LIBS))
    print(' '.join(f'{a}={sum(a in impl for impl in rows.values())}'
                   for a in ARCHES))
    for a in ('aarch64', 'riscv', 'loongarch'):
        gaps = [k for k, impl in rows.items()
                if 'x86' in impl and a not in impl]
        gaps.sort(key=lambda k: (-float(matches[k][2]) if k in matches else 0,
                                 k))
        write_table(out / (a + '.tsv'), fields + ['x86', 'test', 'function',
                                                   'ratio_B'],
                    (k + (flags(rows[k], 'x86'),)
                     + matches.get(k, ('', '', '')) for k in gaps))
        count = sum(k in matches for k in gaps)
        pct = 100 * count / len(gaps) if gaps else 0
        print(f'{a}: {len(gaps)} x86 gaps, {count} matched ({pct:.1f}%)')

    physical = set()
    macro_lines = set()
    for lib in LIBS:
        for arch in ARCHES:
            for p in (root / lib / arch).rglob('*init*.c'):
                macro = False
                for n, line in enumerate(p.read_text().splitlines(), 1):
                    macro = macro or bool(re.match(r'^\s*#\s*define\b', line))
                    if re.search(r'=\s*ff_\w+', line):
                        physical.add((p, n))
                        if macro:
                            macro_lines.add((p, n))
                    macro = macro and line.endswith('\\')
    lost = physical - audit['hit']
    print(f'Init-file lines containing "= ff_": {len(physical)}, '
          f'{len(lost)} without a source-line hit, '
          f'including {len(lost & macro_lines)} macro definition lines')
    macros = audit['macro']
    print(f'{len(macros)} unexpanded macro call sites in init functions')
    if verbose:
        print(f"{len(audit['index'])} assignments with an unresolved index")
        for p, n, _, stmt in sorted(audit['index']):
            brief = ' '.join(stmt.split())
            print(f'{p.relative_to(root)}:{n}: unresolved index: {brief}',
                  file=sys.stderr)
        for p, n, name in sorted(macros):
            print(f'{p.relative_to(root)}:{n}: {name}(...)', file=sys.stderr)
        for p, n in sorted(lost):
            print(f'{p.relative_to(root)}:{n}: literal', file=sys.stderr)
        for p, n, symbol in sorted(audit['scalar']):
            print(f'{p.relative_to(root)}:{n}: scalar {symbol}',
                  file=sys.stderr)
        for p, n, stmt in sorted(audit['other']):
            brief = ' '.join(stmt.split())
            print(f'{p.relative_to(root)}:{n}: {brief}', file=sys.stderr)
        groups = defaultdict(set)
        for k, impl in rows.items():
            if (k[0] == 'libavfilter' and 'x86' in impl
                    and 'aarch64' not in impl):
                for p in sources[(*k[:3], 'x86')]:
                    groups[p.stem.removesuffix('_init')].add(k)
        for name in sorted(groups):
            print(f'libavfilter gap group {name}: {len(groups[name])}')


def main():
    parser = argparse.ArgumentParser(description='Scan FFmpeg DSP dispatch.')
    parser.add_argument('ffmpeg', type=Path, nargs='?',
                        default=Path.home() / 'dev/ffmpeg')
    parser.add_argument('--timings', type=Path, default=Path(__file__).resolve()
                        .parent.parent / 'dspcc/measure/gap.tsv')
    parser.add_argument('--output', type=Path, default=Path('.'),
                        help='directory for the four TSV files (default: .)')
    parser.add_argument('--audit', action='store_true',
                        help='list skipped sites, unresolved indices and '
                             'libavfilter gap groups')
    args = parser.parse_args()
    if args.timings.resolve() == (args.output / 'gaps.tsv').resolve():
        parser.error('--timings is one of the output files')
    root = args.ffmpeg.resolve()
    if not any((root / lib).is_dir() for lib in LIBS):
        parser.error(f'no FFmpeg library directories under {root}')
    try:
        args.output.mkdir(parents=True, exist_ok=True)
        with TemporaryDirectory(dir=args.output) as staging:
            report(root, args.timings, Path(staging), args.audit)
            for path in Path(staging).iterdir():
                path.replace(args.output / path.name)
    except (OSError, ValueError) as e:
        parser.exit(1, f'{parser.prog}: {e}\n')


if __name__ == '__main__':
    main()
