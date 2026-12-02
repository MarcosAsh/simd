#!/usr/bin/env python3
"""Join FFmpeg's AArch64 dispatch gaps to Apple clang loop-vectorizer remarks."""
import csv
import importlib.util
import posixpath
import re
import subprocess
import sys
from bisect import bisect_right
from collections import Counter, defaultdict
from functools import lru_cache
from pathlib import Path, PurePosixPath
from statistics import median

WORK = Path(__file__).resolve().parent
GAPS = WORK.parent / 'ffgaps'
REPO = WORK.parent / 'c-restrict-sweep'
REVISION = '6efe500d2e9e24a81bffda8825511f6bc9760cb1'


def load_scanner():
    # Importing the scanner must not create a cache in its checkout.
    spec = importlib.util.spec_from_file_location('ffgaps', GAPS / 'ffgaps.py')
    module = importlib.util.module_from_spec(spec)
    cached = sys.dont_write_bytecode
    try:
        sys.dont_write_bytecode = True
        spec.loader.exec_module(module)
    finally:
        sys.dont_write_bytecode = cached
    return module


ffgaps = load_scanner()


@lru_cache(None)
def src(path):
    return subprocess.check_output(
        ['git', '-C', str(REPO), 'show', f'{REVISION}:{path}']).decode('utf-8', 'replace')


@lru_cache(None)
def source_files():
    output = subprocess.check_output(['git', '-C', str(REPO), 'ls-tree', '-r',
                                      '--name-only', REVISION])
    return set(output.decode().splitlines())


def read_table(path):
    with path.open(newline='') as f:
        return list(csv.DictReader(f, delimiter='\t'))


# Generic C translation units for the remaining libavcodec initializers.
CODEC_UNITS = dict(line.split() for line in """
AC3DSPContext ac3dsp
ALACDSPContext alacdsp
APVDSPContext apv_dsp
AudioDSPContext audiodsp
BlockDSPContext blockdsp
BswapDSPContext bswapdsp
CFHDDSPContext cfhddsp
CFHDEncDSPContext cfhdencdsp
CeltPVQ opus/pvq
DNXHDEncContext dnxhdenc
DWTContext dirac_dwt
DiracDSPContext diracdsp
ExrDSPContext exrdsp
FLACDSPContext flacdsp
FLACEncDSPContext flacencdsp
G722DSPContext g722dsp
H263DSPContext h263dsp
HuffYUVDSPContext huffyuvdsp
HuffYUVEncDSPContext huffyuvencdsp
IDCTDSPContext idctdsp
Jpeg2000DSPContext jpeg2000dsp
LLAudDSPContext lossless_audiodsp
LLVidDSPContext lossless_videodsp
LLVidEncDSPContext lossless_videoencdsp
LPCContext lpc
MECmpContext me_cmp
MLPDSPContext mlpdsp
MPADSPContext mpegaudiodsp
MPVEncContext mpegvideo_enc
MPVUnquantDSPContext mpegvideo_unquantize
Mpeg4VideoDSPContext mpeg4videodsp
MpegvideoEncDSPContext mpegvideoencdsp
PSDSPContext aacpsdsp_float
ProresDSPContext proresdsp
SBCDSPContext sbcdsp
SVQ1EncDSPContext svq1enc
SnowDWTContext snow_dwt
TAKDSPContext takdsp
TTADSPContext ttadsp
TTAEncDSPContext ttaencdsp
UTVideoDSPContext utvideodsp
V210DecContext v210dec
V210EncContext v210enc
VP3DSPContext vp3dsp
VP6DSPContext vp6dsp
VideoDSPContext videodsp
""".strip().splitlines())


def include_path(path, header):
    local = str(PurePosixPath(path).parent / header)
    # FFmpeg uses relative includes across adjacent codec subdirectories.
    local = posixpath.normpath(local)
    return local if local in source_files() else header


class InitSource:
    def __init__(self, text):
        self.text = text

    def read_text(self, **kwargs):
        return self.text


@lru_cache(None)
def logical_lines(path):
    return ffgaps.source_lines(InitSource(src(path)))


def generic_lines(root, path):
    """Expand generic C templates and DSP headers, retaining definition locations."""
    macros = {'AV_GLUE': (('a', 'b'), 'a ## b'),
              'AV_JOIN': (('a', 'b'), 'AV_GLUE(a,b)')}

    def truth(expr):
        expr = re.sub(r'defined\s*\(\s*(\w+)\s*\)', lambda m: str(int(m[1] in macros)), expr)
        expr = re.sub(r'\b(?:ARCH_\w+|HAVE_(?:X86ASM|INLINE_ASM|INTRINSICS_\w+))\b', '0', expr)
        return ffgaps.pp_truth(expr, macros)

    def read(file, parents):
        conditions = []
        lines = iter(logical_lines(file))
        for n, line in lines:
            cmd = re.match(r'^\s*#\s*(\w+)\s*(.*)', line)
            op, arg = cmd.groups() if cmd else ('', '')
            arg = arg.strip()
            if op in ('ifdef', 'ifndef', 'if'):
                active = truth(arg) if op == 'if' else (arg in macros) == (op == 'ifdef')
                conditions.append((active, active))
            elif op in ('elif', 'else'):
                _, taken = conditions.pop()
                active = False if taken is True else (True if op == 'else' else truth(arg))
                conditions.append((active, taken or active))
            elif op == 'endif':
                conditions.pop()
            elif any(active is False for active, _ in conditions):
                continue
            elif op == 'define':
                decl = ffgaps.pp_define.fullmatch(arg)
                if decl:
                    name, params, body = decl.groups()
                    params = None if params is None else tuple(p.strip() for p in params.split(','))
                    macros[name] = params, body.strip()
            elif op == 'undef':
                macros.pop(arg, None)
            elif op == 'include' and re.fullmatch(r'"[^"]+"', arg):
                inc = include_path(file, arg[1:-1])
                header = PurePosixPath(inc).name
                if (inc in source_files() and inc not in parents and
                    (inc.endswith('.c') or 'template' in header or
                     header.endswith(('dsp.h', '_init.h')) or header in
                     ('aac_defines.h', 'mpegaudio.h', 'mpegvideoencdsp.h'))):
                    yield from read(inc, parents | {inc})
            elif not op:
                while True:
                    try:
                        expanded = ffgaps.expand_macros(line, macros)
                        break
                    except ffgaps.PartialCall:
                        following = next(lines, None)
                        if following is None:
                            expanded = line
                            break
                        line += ' ' + following[1].lstrip()
                yield file, n, expanded, ()
    yield from read(path, {path})


ffgaps.expanded_lines = generic_lines


def location(unit, token):
    index = bisect_right(unit.ends, unit.tokens[token].start())
    return unit.lines[index][:2]


@lru_cache(None)
def scan_unit(file):
    # TranslationUnit normally reads architecture-specific files from disk.
    # Feed it pristine, template-expanded generic C using the same token and store grammar.
    unit = ffgaps.TranslationUnit(None, file)
    definitions, assignments, callees = {}, defaultdict(list), {}
    for name, params, start, end in unit.definitions():
        definitions[name] = location(unit, unit.pairs[start-2]-1)
        body = unit.span(start, end)
        callees[name] = set(re.findall(r'\b([A-Za-z_]\w*)\s*\(', body))
        if '->' not in body:
            continue
        types = {var: typ for typ, var in ffgaps.TYPE_VAR.findall(params + ' ' + body)
                 if typ in CODEC_UNITS}
        if not types:
            continue
        for i, j, guards, loops in unit.statements(start, end):
            stmt = unit.span(i, j)
            stores = list(ffgaps.STORE.finditer(stmt))
            if not stores:
                continue
            for store in stores:
                typ = types.get(store[1])
                if not typ:
                    continue
                for sym, cond in ffgaps.possible_symbols(stmt[stores[-1].end():], guards):
                    if not sym.isidentifier() or sym in ('NULL', '0'):
                        continue
                    for member in ffgaps.loop_members(store[2], loops, cond, typ, {}):
                        indices = init_constants(src, 'jpeg2000dwt.h') if typ == 'Jpeg2000DSPContext' else {}
                        member = ffgaps.canonical_member(member, indices)
                        depths = ffgaps.restrictions(cond)[0]
                        fmts = ffgaps.audio_variants(typ, member, cond)
                        assignments[typ, member].append((sym, depths, fmts, *location(unit, i)))
    return definitions, assignments, callees


def codec_bindings(row):
    ctx, member, variant = (row[k] for k in ('context', 'member', 'variant'))
    if ctx not in CODEC_UNITS:
        return []
    base = 'libavcodec/' + CODEC_UNITS[ctx]
    source = base + '.c'
    allowed = None
    if ctx == 'IDCTDSPContext':
        # The Xvid init is called only on the final else arm of ff_idctdsp_init.
        # x86 sets the high-depth idct_add pointer to NULL.
        if variant in ('11', '13..16'):
            source = 'libavcodec/xvididct.c'
        elif variant in ('10', '12') and member != 'idct_add':
            allowed = {f'ff_simple_{member}_int16_{variant}bit'}
        else:
            return []
    elif ctx == 'DWTContext':
        # ff_spatial_idwt_init_x86 is called only for 8-bit. Match the
        # wavelet types it replaces, including both Haar modes.
        arms = {'horizontal_compose': ('horizontal_compose_dd97i', 'horizontal_compose_haar0i', 'horizontal_compose_haar1i'),
                'vertical_compose': ('vertical_compose_haar',),
                'vertical_compose_l0.tap3': ('vertical_compose53iL0',),
                'vertical_compose_h0.tap3': ('vertical_compose_dirac53iH0',),
                'vertical_compose_l0.tap5': ('vertical_compose_dd137iL0',),
                'vertical_compose_h0.tap5': ('vertical_compose_dd97iH0',)}
        allowed = {s + '_8bit' for s in arms[member]}
    elif ctx == 'DNXHDEncContext':
        allowed = {'dnxhd_8bit_get_pixels_8x4_sym'}
    elif ctx == 'CFHDDSPContext' and member == 'horiz_filter_clip':
        allowed = {'horiz_filter_clip'}  # Both x86 stores require !bayer.
    elif ctx == 'MPVEncContext':
        allowed = {'dct_quantize_c'}  # Trellis replaces the x86 pointer later.
    elif ctx == 'MPVUnquantDSPContext' and member == 'dct_unquantize_mpeg2_intra':
        allowed = {'dct_unquantize_mpeg2_intra_c'}  # x86 requires !bitexact.

    _, stores, _ = scan_unit(source)
    result = []
    for sym, depths, fmts, path, line in stores[ctx, member]:
        if allowed is not None and sym not in allowed:
            continue
        if variant.startswith('fmt=') and variant not in fmts:
            continue
        if variant and variant[0].isdigit():
            bits = [int(v) for v in variant.split('..')]
            if not depths.intersection(range(bits[0], bits[-1] + 1)):
                continue
        # External definitions referenced from the generic init.
        externals = {'ff_dct32_float': 'dct32_float',
                     'ff_imdct36_blocks_float': 'mpegaudiodsp_float',
                     'ff_snow_inner_add_yblock_c': 'snow'}
        obj = source[:-2]
        if re.fullmatch(r'ff_(put|avg)_dirac_pixels(16|32)_c', sym):
            obj = 'libavcodec/qpeldsp'
        elif sym.startswith('ff_simple_idct'):
            obj = 'libavcodec/simple_idct'
        elif sym in externals:
            obj = 'libavcodec/' + externals[sym]
        result.append((obj + '.o', sym, path, line))
    if ctx == 'AC3DSPContext' and member == 'downmix':
        site = 'ac3_downmix_c(samples, matrix, out_ch, in_ch, len);'
        line = 1 + src(source).count('\n', 0, src(source).index(site))
        result.append((base + '.o', 'ac3_downmix_c', source, line))
    return result


@lru_cache(None)
def init_lines(src, unit):
    return ffgaps.source_lines(InitSource(src('libavcodec/' + unit)))


@lru_cache(None)
def init_constants(src, header):
    return ffgaps.resolved_indices(ffgaps.constant_declarations(
        InitSource(src('libavcodec/' + header))))


BIG_UNITS = {
    'HEVCDSPContext': 'hevc/dsp',
    'VVCDSPContext': 'vvc/dsp',
    'VP9DSPContext': 'vp9dsp_template',
    'H264ChromaContext': 'h264chroma',
    'H264QpelContext': 'h264qpel',
    'H264PredContext': 'h264pred',
    'H264DSPContext': 'h264dsp',
    'CAVSDSPContext': 'cavsdsp',
    'QpelDSPContext': 'qpeldsp',
    'RV34DSPContext': 'rv34dsp',
    'VC1DSPContext': 'vc1dsp',
}


def _dispatch_slice(src, unit, macro_name):
    lines = init_lines(src, unit + '.c')
    return [item for item in lines if re.match(
        r'\s*#\s*define\s+' + macro_name + r'\b', item[1])]


def _init_macros(lines):
    macros = {}
    for _, line in lines:
        define = re.match(r'\s*#\s*define\s+(.+)', line)
        if define:
            name, params, body = ffgaps.pp_define.fullmatch(define[1]).groups()
            macros[name] = (tuple(p.strip() for p in params.split(','))
                            if params is not None else None, body.strip())
    return macros


@lru_cache(None)
def codec_init_table(context, depth, src):
    if context not in BIG_UNITS:
        return {}
    table = defaultdict(list)
    unit = BIG_UNITS[context]
    constants = {}

    def load(file, calls, obj=None, prefix='', loop_sizes=None, extra_macros=None):
        lines = init_lines(src, file + '.c')
        macros = _init_macros(lines)
        if extra_macros:
            macros.update(extra_macros)
        for lineno, statement in calls:
            code = ffgaps.expand_macros(statement, macros)
            for part in code.split(';'):
                stores = list(ffgaps.STORE.finditer(part))
                if not stores:
                    continue
                value = re.match(r'\s*(\w+(?:\.[\w\[\] ]+)?)', part[stores[-1].end():])
                if not value:
                    continue
                symbol = value[1].replace(' ', '')
                if symbol == 'NULL':
                    continue
                result_obj = obj or unit
                if re.fullmatch(r'ff_(put|avg)_pixels(8x8|16x16)_c', symbol):
                    result_obj = 'qpeldsp'
                if result_obj == 'h264dsp' and symbol.startswith('ff_h264_') and 'idct' in symbol:
                    result_obj = 'h264idct'
                if symbol.startswith('qpel.'):
                    targets = codec_init_table('H264QpelContext', '8', src)
                    pairs = targets.get(symbol.removeprefix('qpel.'), ())
                else:
                    pairs = [('libavcodec/' + result_obj + '.o', symbol,
                              'libavcodec/' + file + '.c', lineno)]
                for store in stores:
                    members = [ffgaps.canonical_member(store[2], constants)]
                    for counter, size in (loop_sizes or {}).items():
                        marker = '[' + counter + ']'
                        if marker in members[0]:
                            members = [m.replace(marker, f'[{i}]') for m in members for i in range(size)]
                    for member in members:
                        for pair in pairs:
                            if pair not in table[prefix + member]:
                                table[prefix + member].append(pair)

    def statements(file, pattern):
        return [(n, line) for n, line in init_lines(src, file + '.c')
                if re.match(pattern, line.strip())]

    def macro_call(name, args):
        [(n, _)] = _dispatch_slice(src, unit, name)
        return [(n, f'{name}({args})')]

    if context == 'HEVCDSPContext':
        load(unit, macro_call('HEVC_DSP', depth), loop_sizes={'i': 10})
    elif context == 'VVCDSPContext':
        constants = init_constants(src, 'vvc/dec.h')
        # VVC includes both subcontext initializers from dsp_template.c at each depth.
        suffix = {'FUNC': (('a',), 'a ## _ ## ' + depth)}
        file = 'vvc/inter_template'
        load(file, statements(file, r'FUNCS\((LUMA|CHROMA),|inter->dmvr\['),
             prefix='inter.', loop_sizes={'w': 7}, extra_macros=suffix)
        file = 'vvc/filter_template'
        load(file, statements(file, r'sao->(band|edge)_filter\[i\]'),
             prefix='sao.', loop_sizes={'i': 9}, extra_macros=suffix)
    elif context == 'VP9DSPContext':
        constants = init_constants(src, 'vp9.h')
        calls = statements(unit, r'init_intra_pred\(TX_')
        if depth == '12':
            # The 12-bit init calls its 10-bit sibling, then replaces four modes.
            inherited = codec_init_table(context, '10', src)
            calls = [(n, c.replace('init_intra_pred(', 'init_intra_pred_bd_aware(')) for n, c in calls]
        load(unit, calls, f'vp9dsp_{depth}bpp')
        if depth == '12':
            return inherited | table
    elif context == 'H264ChromaContext':
        lo, *hi = map(int, depth.split('..'))
        if lo == 8 and hi:
            raise ValueError(f'unexpected mixed storage depths: {depth}')
        load(unit, macro_call('SET_CHROMA', 16 if lo > 8 else 8))
    elif context == 'H264QpelContext':
        size = '16' if int(depth) > 8 else '8'
        load(unit, macro_call('SET_QPEL', f'FPEL, {size}') +
             macro_call('SET_QPEL', f'dspfunc2, {depth}'))
    elif context == 'H264DSPContext' and depth:
        size = '16' if int(depth) > 8 else '8'
        load(unit, macro_call('SET_PIXSIZE_FUNCS', size) + macro_call('H264_DSP', depth))
    elif context == 'H264PredContext':
        constants = init_constants(src, 'h264pred.h')
        calls = macro_call('H264_PRED', depth)
        if depth == '8':
            calls += statements(unit, r'h->pred(?:4x4|8x8|16x16)\s*\[')
        load(unit, calls)
        # Several codecs share this context. Keep the C modes with an x86
        # override for that index and depth.
        asm = defaultdict(set)
        lines = statements('x86/h264_intrapred_init', r'h->pred\w*\s*\[')
        for _, line in lines:
            store = ffgaps.STORE.search(line)
            if store:
                match = re.match(r'\s*ff_(\w+)_' + depth + r'_(?:sse\d*|ssse3|avx2?);',
                                 line[store.end():])
                if match:
                    asm[ffgaps.canonical_member(store[2], constants)].add(match[1])
        for member, candidates in table.items():
            table[member] = [
                t for t in candidates if re.sub(r'(?:_\d+)?_c$', '', t[1]) in asm[member]]
    elif context in ('QpelDSPContext', 'CAVSDSPContext', 'VC1DSPContext'):
        load(unit, statements(unit, r'(?:dspfunc|FN_ASSIGN)\(\w+\s*,|'
                                    r'(?:c|dsp)->(?:cavs_idct8_add|\w+_mspel_pixels_tab)\b'))
    elif context == 'RV34DSPContext':
        # Only RV40 installs x86 motion compensation into this shared context.
        load(unit, statements(unit, r'c->rv34_'))
        load('rv40dsp', statements('rv40dsp', r'c->(?:put_pixels_tab|avg_pixels_tab|rv40_weight_pixels_tab)\['),
             obj='rv40dsp')
    return dict(table)



# Translation unit containing the scalar implementation, followed by a separate
# init file when the assignment and compiled object have different names.
FILTER_UNITS = {
    "ATADenoiseDSPContext": "vf_atadenoise",
    "AudioFIRDSPContext": "af_afir af_afirdsp.h",
    "AudioNLMDNDSPContext": "af_anlmdn",
    "BWDIFDSPContext": "bwdifdsp",
    "BlackDetectContext": "vf_blackdetect vf_blackdetect.h",
    "ColorSpaceDSPContext": "colorspacedsp",
    "ConvolutionContext": "vf_convolution",
    "EBUR128DSPContext": "f_ebur128",
    "EQContext": "vf_eq vf_eq.h",
    "FSPPDSPContext": "vf_fsppdsp vf_fsppdsp.h",
    "FilterParams": "vf_blend vf_blend_init.h",
    "FlipContext": "vf_hflip vf_hflip_init.h",
    "FrameRateContext": "vf_framerate",
    "GBlurContext": "vf_gblur vf_gblur_init.h",
    "GradFunContext": "vf_gradfun",
    "IDETDSPContext": "vf_idetdsp",
    "LUT3DContext": "vf_lut3d",
    "LimiterDSPContext": "vf_limiter",
    "MaskedClampDSPContext": "vf_maskedclamp",
    "MaskedMergeContext": "vf_maskedmerge",
    "NoiseContext": "vf_noise",
    "PP7DSPContext": "vf_pp7 vf_pp7dsp.h",
    "PSNRDSPContext": "psnr",
    "PullupContext": "vf_pullup",
    "SPPContext": "vf_spp",
    "SSIMDSPContext": "vf_ssim",
    "ShowCQTContext": "avf_showcqt",
    "Stereo3DDSPContext": "vf_stereo3d",
    "TInterlaceContext": "vf_tinterlace",
    "ThresholdContext": "vf_threshold vf_threshold_init.h",
    "TransVtable": "vf_transpose",
    "V360Context": "vf_v360",
    "VolumeContext": "af_volume",
    "W3FDIFDSPContext": "vf_w3fdif",
    "YADIFContext": "vf_yadif",
}


def other_assignments(library, unit, src, member, select=None, filename=None):
    """Read the simple RHS or the selected ternary arms at a generic store."""
    fields = unit.split()
    filename = filename or (fields[1] if len(fields) > 1 else fields[0] + ".c")
    path = f"{library}/{filename}"
    source = src(path)
    # Include indirect stores in swscale's output-parameter initializers.
    lhs = rf"(?:->|\.|\*)\s*{re.escape(member)}(?:\[\w+\])*\s*=(?!=)"
    result = []
    for store in re.finditer(lhs + r"\s*([^;\n]+);", source):
        rhs = store[1].strip()
        names = [rhs] if select is None and re.fullmatch(r"[a-zA-Z_]\w*", rhs) else []
        if select is not None:
            names = [s for s in select if re.search(rf"\b{re.escape(s)}\b", rhs)]
        for name in names:
            if name != "NULL":
                result.append((f"{library}/{fields[0]}.o", name, path,
                               1 + source.count("\n", 0, store.start())))
    return sorted(set(result))


def other_scale(src, member, variant):
    lib = "libswscale"
    if member in ("hyscale_fast", "hcscale_fast"):
        return other_assignments(lib, "hscale_fast_bilinear swscale.c", src, member)
    if member.startswith("read"):
        # x86/swscale.c INPUT_PLANER_RGB_YUVA_ALL_CASES. MSB and f16
        # dispatches exist in input.c but have no x86 assignment here.
        suffix = {"readAlpPlanar": "a", "readChrPlanar": "uv", "readLumPlanar": "y"}[member]
        depths = ("10", "12", "16", "f32") if suffix == "a" else ("9", "10", "12", "14", "16", "f32")
        types = ["rgb"] + [f"rgb{d}{endian}" for d in depths for endian in ("be", "le")]
        names = [f"planar_{t}_to_{suffix}" for t in types]
        return other_assignments(lib, "input", src, member, names)
    if member == "alpToYV12":
        return other_assignments(lib, "input", src, member, ["uyvyToY_c"])
    if member == "yuv2anyX":
        names = [f"yuv2{pixfmt}_full_X_c" for pixfmt in ("gbrp", "gbrp16", "gbrpf32")]
    elif member.startswith("yuv2packed"):
        # MMXEXT's packed stores require FULL_CHR_H_INT clear. Include both
        # alpha paths. The generic rgb32 switch arm is CONFIG_SMALL only.
        suffix = member[-1]
        names = [f"yuv2{fmt}_{suffix}_c" for fmt in ("rgba32", "rgbx32", "bgr24", "rgb15", "rgb16", "yuyv422")]
    elif member == "yuv2plane1":
        depth = variant.removeprefix("dst=")
        names = [f"yuv2plane1_{depth}LE_c"]
    else:
        # yuv2nv12cX: x86 selects only NV12/21/24/42, all 8-bit.
        return []
    return other_assignments(lib, "output", src, member, names)


def other_filter(row, src):
    lib, ctx, variant = row["library"], row["context"], row["variant"]
    member, *indices = re.findall(r"\w+", row["member"])
    bits = "8" if variant == "8" else "16"
    if member == "sad":
        # The filters call ff_scene_sad_get_fn, which selects this local
        # pointer after the optional architecture getter returns NULL.
        source = src("libavfilter/scene_sad.c")
        sym = "ff_scene_sad_c" if bits == "8" else "ff_scene_sad16_c"
        site = re.search(rf"\bsad\s*=\s*{sym};", source)
        if site:
            return [("libavfilter/scene_sad.o", sym, "libavfilter/scene_sad.c",
                     1 + source.count("\n", 0, site.start()))]
        return []
    if ctx not in FILTER_UNITS:
        # HQDN3D denoise_row, Overlay blend_row and RemoveGrain fl are
        # optional accelerators. The caller contains a separate scalar loop.
        return []
    unit = FILTER_UNITS[ctx]
    if ctx == "FilterParams":
        # Only x86's opacity==1 cases of this depth are in the inventory.
        # Read both switches because some C names depend on storage depth.
        x86 = src("libavfilter/x86/vf_blend_init.c")
        low, high = x86.split("else if (depth == 16)")
        modes = set(re.findall(r"case (BLEND_\w+):", low if bits == "8" else high))
        path = "libavfilter/vf_blend_init.h"
        source = src(path)
        targets = []
        for case in re.finditer(r"case (BLEND_\w+):\s*param->blend\s*=\s*(blend_\w+_)##(?:n?bits|depth)##bit", source):
            if case[1] in modes:
                targets.append(("libavfilter/vf_blend.o", case[2] + bits + "bit", path,
                                1 + source.count("\n", 0, case.start())))
        return targets
    if ctx == "ColorSpaceDSPContext" and indices:
        path = "libavfilter/colorspacedsp.c"
        source = src(path)
        *depths, ss = map(int, indices)
        subsampling = (444, 422, 420)[ss]  # SS_444, SS_422, SS_420 in colorspacedsp.h
        depths = [(8, 10, 12)[i] for i in depths]
        macro = re.search(rf"->({member})\[[^\n=]*\[SS_{subsampling}\] = (\S+)", source)
        if not macro:
            return []
        rhs = macro[2].rstrip(";").replace("##", "")
        for key, d in zip(("bit1", "bit2") if len(depths) == 2 else ("bit",), depths):
            rhs = rhs.replace(key, str(d))
        return [("libavfilter/colorspacedsp.o", rhs, path, 1 + source.count("\n", 0, macro.start()))]
    if ctx == "LUT3DContext":
        # The other x86 branch is planar float32. No listed format makes
        # the scanner's 8..15 variant reachable.
        if variant != "16":
            return []
        path = "libavfilter/vf_lut3d.c"
        source = src(path)
        code = "lut3d->interp = interp_16_##name##_p16"
        if code in source and "SET_FUNC(tetrahedral)" in source:
            return [("libavfilter/vf_lut3d.o", "interp_16_tetrahedral_p16", path,
                     1 + source.count("\n", 0, source.index(code)))]
        return []
    if ctx == "BlackDetectContext":
        path = "libavfilter/vf_blackdetect.h"
        source = src(path)
        code = "fn = depth == 8 ? count_pixels8_c : count_pixels16_c"
        if code in source:
            return [("libavfilter/vf_blackdetect.o", f"count_pixels{bits}_c", path,
                     1 + source.count("\n", 0, source.index(code)))]
        return []
    if ctx == "ConvolutionContext":
        return (other_assignments(lib, unit, src, member, ["filter_3x3"]) +
                other_assignments(lib, unit, src, member, ["filter_sobel"], "convolution.h"))
    selected = {
        "ATADenoiseDSPContext": ["filter_row8", "filter_row8_serial"],
        "BWDIFDSPContext": ["filter_line_c_16bit"],
        "FlipContext": ["hflip_byte_c", "hflip_short_c"],
        "FrameRateContext": [f"blend_frames{bits}_c"],
        "IDETDSPContext": ["ff_idet_filter_line_c" + ("_16bit" if bits == "16" else "")],
        "LimiterDSPContext": [f"limiter{bits}"],
        "MaskedClampDSPContext": [f"maskedclamp{bits}"],
        "MaskedMergeContext": [f"maskedmerge{bits}"],
        "PSNRDSPContext": [f"sse_line_{bits}bit"],
        "ThresholdContext": [f"threshold{bits}"],
        "TransVtable": ["transpose_8x8_8_c", "transpose_8x8_16_c"],
        "V360Context": [f"remap{i}_{bits}bit_line_c" for i in range(1, 5 if bits == "8" else 3)],
        "VolumeContext": ["scale_samples_s16_small", "scale_samples_s32"],
        "W3FDIFDSPContext": [member],
        "YADIFContext": ["filter_line_c" + ("_16bit" if bits == "16" else "")],
    }
    return other_assignments(lib, unit, src, member, selected.get(ctx))


def other_bindings(row, src):
    lib, ctx, member = row["library"], row["context"], row["member"]
    if lib == "libavfilter":
        return other_filter(row, src)
    if lib == "libswscale":
        return other_scale(src, member, row["variant"])
    if lib == "libavutil":
        units = {"AVAES": "aes", "AVFloatDSPContext": "float_dsp",
                 "AVFixedDSPContext": "fixed_dsp", "LLSModel": "lls"}
        names = ["aes_encrypt", "aes_decrypt"] if ctx == "AVAES" else None
        return other_assignments(lib, units[ctx], src, member, names)
    if ctx == "ResampleContext":
        typ = {"DBLP": "double", "FLTP": "float", "S16P": "int16"}[row["variant"][4:]]
        sym = member.split(".")[-1] + "_" + typ
        return other_assignments(lib, "resample_dsp", src, member, [sym])
    if ctx == "AudioConvert":
        # The scalar tail is the entire conversion when simd_f is NULL.
        fmts = dict(field.split("=") for field in row["variant"].split(","))
        source_fmt, dest_fmt = ["AV_SAMPLE_FMT_" + fmts[k].removesuffix("P")
                                for k in ("in", "out")]
        path = "libswresample/audioconvert.c"
        source = src(path)
        site = re.search(rf"FMT_PAIR_FUNC\(\s*{dest_fmt}\s*,\s*{source_fmt}\s*\)", source)
        if site:
            symbol = f"conv_{source_fmt}_to_{dest_fmt}"
            return [("libswresample/audioconvert.o", symbol, path,
                     1 + source.count("\n", 0, site.start()))]
    if ctx == "SwrContext":
        fallback = member.replace("_simd", "_f")
        prefix = "copy" if member == "mix_1_1_simd" else "sum2"
        suffixes = ["float"] if row["variant"] == "fmt=FLTP" else ["s16", "clip_s16"]
        return other_assignments(lib, "rematrix", src, fallback,
                                 [f"{prefix}_{suffix}" for suffix in suffixes])
    return []


def other_mapping_note(row):
    if row["context"] == "AudioConvert":
        return "alternate member conv_f (simd_f is NULL)"
    if row["context"] == "SwrContext":
        return "alternate member " + row["member"].replace("_simd", "_f")
    return ""


def timed_target(row, pairs):
    """Resolve the checkasm input that set ratio_B within a multi-target slot."""
    if not row["ratio_B"] or not pairs:
        return None
    if len(pairs) == 1:
        return next(iter(pairs))
    bench, test, member = row["function"], row["test"], row["member"]
    names = set()
    if test == "aes":
        # tests/checkasm/aes.c names each check with direction and key length.
        match = re.fullmatch(r"(aes_(?:en|de)crypt)_(128|192|256)", bench)
        if match:
            names.add(match[1])
    elif test == "vf_blend":
        # The label and enum can disagree (e.g. xor_16 at this revision).
        case = re.search(rf"check_and_report\(\s*{re.escape(bench)},\s*(BLEND_\w+),\s*(\d+)\)",
                         src("tests/checkasm/vf_blend.c"))
        if case and int(case[2]) * 8 == int(row["variant"]):
            store = re.search(rf"case {case[1]}:\s*param->blend\s*=\s*(blend_\w+_)##(?:n?bits|depth)##bit",
                              src("libavfilter/vf_blend_init.h"))
            if store:
                names.add(store[1] + row["variant"] + "bit")
    elif test == "sw_gbrp":
        # sw_gbrp.c prints the pixel descriptor's name plus filter size/width.
        # Follow that pixel format's case labels, including fallthrough.
        if member == "yuv2anyX":
            match = re.fullmatch(r"yuv2(\w+)_full_X_\d+_\d+", bench)
            unit = "output"
        else:
            channels = {"readAlpPlanar": "a", "readLumPlanar": "y", "readChrPlanar": "uv"}
            match = re.fullmatch(rf"planar_(\w+)_to_{channels.get(member)}_\d+", bench)
            unit = "input"
        if match:
            source = src(f"libswscale/{unit}.c")
            for arm in re.finditer(rf"case AV_PIX_FMT_{match[1].upper()}:([^}}]*?)\bbreak;", source, re.S):
                names.update(re.findall(rf"\*{member}\s*=\s*(\w+);", arm[1]))
    elif test == 'h264pred' and bench.startswith('pred8x8_dc_'):
        # H264PredContext is shared with RV40. checkasm names that DC mode dc_rv40.
        names.update(s for _, s in pairs if ('rv40' in s) == ('rv40' in bench))
    matches = [pair for pair in pairs if pair[1] in names]
    return matches[0] if len(matches) == 1 else None


NO_LOOP = "no loop (straight-line or fully unrolled, SLP territory)"
REASONS = {
    "aliasing": {"UnsafeDep", "CantIdentifyArrayBounds", "TooManySCEVRunTimeChecks",
                 "CantReorderMemOps", "CantCheckMemDepsAtRunTime"},
    "trip count": {"CantComputeNumberOfIterations", "UnknownLoopCountComplexCFG",
                   "NoInductionVariable"},
    "value escapes loop": {"NonReductionValueUsedOutsideLoop", "ValueUsedOutsideLoop"},
    "control flow": {"NoCFGForSelect", "LoopContainsSwitch"},
    "call or unsupported instruction": {"CantVectorizeInstruction", "CantVectorizeLibcall",
                                        "CantVectorizeInstructionReturnType"},
}
MIXED = "mixed/other"


def filter_helpers(obj, symbol, index):
    """Follow the filter calls in these macro-generated motion-compensation wrappers."""
    families = {"libavcodec/cavsdsp.o": "cavs", "libavcodec/h264qpel.o": "h264",
                "libavcodec/rv40dsp.o": "rv40"}
    family = families.get(obj)
    match = re.fullmatch(r"(put|avg)_(cavs|h264|rv40)_?qpel(4|8|16)_mc(\d\d)(?:_(\d+))?_c", symbol)
    if not match or family != match[2]:
        return []
    op, _, width, phase, depth = match.groups()
    if family == "rv40" and phase == "33":
        candidates = [op + "_pixels8_xy2_8_c"]
    else:
        # Expand the name tokens in the wrapper to find the called lowpass functions.
        path = "libavcodec/h264qpel_template.c" if family == "h264" else obj[:-2] + ".c"
        pattern = r"^static void [^\n]*?## _mc" + phase + r"(?:_c)?\b[^\n]*\n(.*?)^\}"
        template = re.search(pattern, src(path), re.M | re.S)
        if not template:
            return []
        body = template[1].replace("OPNAME", op + "_").replace("NAME", family).replace("SIZE", width)
        body = re.sub(r"\s*##\s*", "", body)
        if family == "h264":
            candidates = [f"{name}_{depth}" for name in re.findall(r"FUNC\((\w+_lowpass)\)", body)]
        else:
            candidates = re.findall(r"\b(\w+_lowpass|\w+_cavs_filt\d+_\w+)\(", body)
        # In all three families the 16-pixel filters call the 8-pixel kernel four times.
        candidates = [re.sub(r"(qpel|filt)16_", r"\g<1>8_", name) for name in candidates]
    return [name for name in dict.fromkeys(candidates) if (obj, name) in index]


def lv_location(row):
    path = row["file"].removeprefix("src/")
    line = int(row["line"] or 0)
    return (path, line) if path and line > 0 else ("", 0)


def loop_packets(rows):
    # The TSV retains emission order. Final decisions carry the loop header location.
    pending = []
    for r in rows:
        if r["kind"] == "Missed" and r["name"] == "InterleavingNotBeneficial":
            continue  # paired with a preceding VectorizationNotBeneficial
        pending.append(r)
        if r["kind"] in ("Missed", "Passed"):
            yield pending
            pending = []
    if pending:
        yield pending


@lru_cache(maxsize=256)
def source_loop_ends(path, src):
    """Match only literal C loop headers. Macro expansion lines are ambiguous."""
    try:
        source = src(path)
    except (KeyError, FileNotFoundError):
        return {}
    if not source:
        return {}
    # Keep newlines while hiding comments, string/character literals and continuations.
    source = re.sub(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'',
                    lambda m: re.sub(r"[^\n]", " ", m[0]), source, flags=re.S)
    lines = source.replace("\\\n", " \n").splitlines()
    stack = []
    end = {}
    for n, line in enumerate(lines, 1):
        for token in re.finditer(r"[{}]", line):
            if token[0] == "{":
                stack.append(n)
            elif stack:
                end[stack.pop()] = n
    loops = {}
    for n in range(len(lines), 0, -1):
        line = lines[n - 1]
        if not re.match(r"^\s*(?:for|while)\s*\(", line):
            continue
        if re.search(r"\)\s*\{\s*$", line) and n in end:
            loops[n] = end[n]
        elif line.rstrip().endswith(")"):
            k = n
            while k < len(lines) and not lines[k].strip():
                k += 1
            if k < len(lines):
                if lines[k].strip() == "{" and k + 1 in end:
                    loops[n] = end[k + 1]
                elif k + 1 in loops:
                    loops[n] = loops[k + 1]
                else:
                    loops[n] = k + 2
        else:
            loops[n] = n
    return loops


def packet_bucket(rows):
    terminal = rows[-1]
    names = {r["name"] for r in rows}
    if terminal["kind"] == "Passed" and terminal["name"] == "Vectorized":
        return "vectorized"
    reasons = {bucket for bucket, markers in REASONS.items() if markers & names}
    # An escaping IR value accompanies the memory-dependence report on many strided
    # row loops, including the measured H.264 chroma and VP9 TM kernels.
    if "aliasing" in reasons:
        reasons.discard("value escapes loop")
    unclassified = names - set().union(*REASONS.values()) - {
        "MissedDetails", "InterleavingNotBeneficial", "VectorizationNotBeneficial",
        "Interleaved", "VectorMixedPrecision",
    }
    if unclassified or len(reasons) > 1:
        return MIXED
    if reasons:
        return next(iter(reasons))
    if "VectorizationNotBeneficial" in names:
        return "cost model"
    return MIXED


# Scalar base / restrict timings in restrict/m4-sweep.tsv. These
# exceptions have either a live-out remark alone or no LV remark at all.
TM_OVERRIDE = {
    4: {10: 4.67, 12: 4.67},
    16: {8: 3.91, 10: 3.61, 12: 3.64},
    32: {8: 3.83, 10: 3.59, 12: 3.60},
}


def source_correction(obj, sym, evidence):
    tm = re.fullmatch(r'tm_(4|16|32)x\1_c', sym)
    vp9 = re.fullmatch(r'libavcodec/vp9dsp_(8|10|12)bpp\.o', obj)
    if tm and vp9:
        width = int(tm[1])
        gain = TM_OVERRIDE[width].get(int(vp9[1]))
        if gain:
            line = {4: 229, 16: 273, 32: 305}[width]
            return 'aliasing', f'libavcodec/vp9dsp_template.c:{line}', f'M4 restrict A/B {gain:.2f}x'
    if (obj in ('libavcodec/hevc/dsp.o', 'libavcodec/vvc/dsp.o') and
        re.fullmatch(r'(?:put_hevc_pel_uni_pixels|put_uni_pixels)_\d+', sym) and
        'CantVectorizeInstruction' in {r['name'] for r in evidence}):
        return ('call or unsupported instruction', 'libavcodec/h26x/h2656_inter_template.c:54',
                'source check: row memcpy')
    return None


def classify(remarks):
    if not remarks:
        return NO_LOOP, ""
    groups = []
    pending = {}
    for row in remarks:
        pending.setdefault((row["object"], row["function"]), []).append(row)
    for rows in pending.values():
        packets = list(loop_packets(rows))
        headers = [lv_location(packet[-1]) for packet in packets]
        for packet, (path, n) in zip(packets, headers):
            end = source_loop_ends(path, src).get(n, n) if path else n
            if any(p == path and n < inner < end for p, inner in headers):
                continue
            loc = (path, n) if path else next((lv_location(r) for r in packet if lv_location(r)[0]), ("", 0))
            groups.append((packet_bucket(packet), loc))
    failed = {bucket for bucket, _ in groups} - {"vectorized"}
    if not failed:
        bucket = 'vectorized'
    elif len(failed) == 1:
        bucket = next(iter(failed))
    else:
        bucket = MIXED
    sites = [loc for reason, loc in groups if loc[0] and
             (reason == bucket or bucket == MIXED and reason != 'vectorized')]
    return bucket, '%s:%d' % min(sites) if sites else ""



def bindings(row):
    ctx = row['context']
    if ctx in BIG_UNITS:
        return codec_init_table(ctx, row['variant'], src).get(row['member'], [])
    if row['library'] == 'libavcodec':
        return codec_bindings(row)
    return other_bindings(row, src)


CORPUS = {'libavcodec', 'libavfilter', 'libswscale'}
NO_COVERAGE = 'outside remark coverage'
UNMAPPED = 'unmapped'
BUCKETS = ('vectorized', 'aliasing', 'trip count', 'value escapes loop', 'control flow',
           'call or unsupported instruction', 'cost model', NO_LOOP, MIXED)
XVID_CALLEES = {'ff_put_pixels_clamped_c': 'libavcodec/idctdsp.o',
                'ff_add_pixels_clamped_c': 'libavcodec/idctdsp.o'}


def names(rows):
    return ','.join(sorted({r['name'] for r in rows}))


def diagnose_slots(slots, records):
    index = defaultdict(list)
    objects = set()
    for r in records:
        index[r['object'], r['function']].append(r)
        objects.add(r['object'])

    @lru_cache(None)
    def function_fact(obj, sym):
        file = obj[:-2] + '.c'
        defs, _, calls = scan_unit(file)
        definition = defs.get(sym)
        direct = index.get((obj, sym), [])
        helpers = {(obj, name) for name in filter_helpers(obj, sym, index)}
        if obj.split('/')[0] in CORPUS:
            # Stop at the first function with its own LV record on each call path.
            pending = [sym]
            seen = {sym}
            while pending:
                for name in sorted(calls.get(pending.pop(), ())):
                    if name in seen:
                        continue
                    seen.add(name)
                    target = (obj, name)
                    if name in XVID_CALLEES and obj == 'libavcodec/xvididct.o':
                        target = (XVID_CALLEES[name], name)
                    if target in index:
                        helpers.add(target)
                    elif name in calls:
                        pending.append(name)
        helpers = sorted(helpers)
        evidence = direct + [r for k in helpers for r in index[k]]
        direct_bucket = ''
        if obj.split('/')[0] not in CORPUS:
            bucket, where, basis = '', '', NO_COVERAGE
        elif obj not in objects:
            bucket, where, basis = '', '', 'object absent from remarks'
        elif (obj, sym) == ('libavcodec/vvc/dsp.o', 'dmvr_10'):
            direct_bucket = NO_LOOP
            bucket, where, basis = '', 'libavcodec/vvc/inter_template.c:501', 'av_image_copy_plane outside corpus'
        else:
            direct_bucket, where = classify(direct)
            bucket = direct_bucket
            if helpers:
                bucket, where = classify(evidence)
                basis = 'direct + helper remarks' if direct else 'helper remarks'
            else:
                basis = 'direct remarks' if direct else 'no LV entry for symbol'
            correction = source_correction(obj, sym, evidence)
            if correction:
                bucket, where, basis = correction
        if not where and definition:
            where = '%s:%d' % definition
        return dict(bucket=bucket, direct_bucket=direct_bucket, source=where, basis=basis, remarks=names(direct),
                    helpers=','.join(f'{o}:{s}' for o, s in helpers),
                    helper_remarks=';'.join(names(index[k]) for k in helpers))

    results = []
    for row in slots:
        assignments = defaultdict(set)
        for obj, symbol, path, line in bindings(row):
            assignments[obj, symbol].add(f'{path}:{line}')
        pairs = sorted(assignments)
        facts = [function_fact(*pair) for pair in pairs]
        buckets = {f['bucket'] for f in facts}
        bucket = MIXED if len(buckets) > 1 else next(iter(buckets), '')
        timed = timed_target(row, pairs)
        note = other_mapping_note(row)
        if row['context'] == 'AC3DSPContext' and row['member'] == 'downmix':
            note = 'ac3_downmix_c is called when downmix is NULL'
        details = dict(c_function='|'.join(s for _, s in pairs),
                       object='|'.join(o for o, _ in pairs), bucket=bucket,
                       remark_names='|'.join(f['remarks'] for f in facts),
                       function_bucket='|'.join(f['bucket'] for f in facts),
                       direct_bucket='|'.join(f['direct_bucket'] for f in facts),
                       source='|'.join(f['source'] or sorted(assignments[p])[0]
                                       for f, p in zip(facts, pairs)),
                       dispatch_source='|'.join(','.join(sorted(assignments[p])) for p in pairs),
                       helper='|'.join(f['helpers'] for f in facts),
                       helper_remark_names='|'.join(f['helper_remarks'] for f in facts),
                       evidence='|'.join(f['basis'] for f in facts), mapping_note=note,
                       timed_c_function=timed[1] if timed else '')
        results.append(dict(row, **details))
    return results


def group(row):
    if row['bucket']:
        return row['bucket']
    if not row['c_function']:
        return UNMAPPED
    if row['evidence'] == 'object absent from remarks':
        return row['evidence']
    return NO_COVERAGE


def write_tsv(rows, path):
    fields = [k for k in rows[0] if k != 'ratio_B'] + ['ratio_B']
    with path.open('w', newline='') as stream:
        writer = csv.DictWriter(stream, fieldnames=fields, delimiter='\t', lineterminator='\n')
        writer.writeheader()
        writer.writerows(rows)


def missing_qpel_slots():
    lines = init_lines(src, 'x86/qpeldsp_init.c')
    macros = _init_macros(lines)
    missing = set()
    for _, call in lines:
        if not re.match(r'\s*SET_(?:H|V|HV)_QPEL_FUNCS\s*\(', call):
            continue
        for stmt in ffgaps.expand_macros(call, macros).split(';'):
            if ffgaps.STORE.search(stmt):
                continue
            m = re.search(r'c->(\w+_tab\[[^\]]+\]\[[^\]]+\])\s*=', stmt)
            if m:
                missing.add(ffgaps.canonical_member(m[1], {}))
    return missing


def check_references(rows, records):
    def expect(ok, label):
        if not ok:
            raise ValueError('Reference check failed: ' + label)

    tm = [r for r in rows if r['context'] == 'VP9DSPContext' and r['c_function'].startswith('tm_')]
    expect(len(tm) == 12 and sum(r['bucket'] == 'aliasing' for r in tm) == 11, 'VP9 TM')
    chroma = [r for r in rows if re.fullmatch(r'(avg|put)_h264_chroma_mc[48]_16_c', r['c_function'])]
    expect(len(chroma) == 4 and all(r['bucket'] == 'aliasing' for r in chroma), 'H.264 chroma')
    cavs = [r for r in rows if r['context'] == 'CAVSDSPContext' and
            'pixels_tab' in r['member'] and not r['member'].endswith('[0]')]
    expect(len(cavs) == 16 and all(r['bucket'] == 'aliasing' and 'CantIdentifyArrayBounds'
                                   in r['helper_remark_names'] for r in cavs), 'CAVS filters')
    qpel = {r['member'] for r in rows if r['context'] == 'QpelDSPContext'}
    omitted = missing_qpel_slots()
    expect(len(qpel) == 6 and len(omitted) == 90 and not qpel & omitted, 'MPEG-4 qpel inventory')
    lowpass = {r['function'] for r in records if r['object'] == 'libavcodec/qpeldsp.o' and
               re.fullmatch(r'(?:put|avg|put_no_rnd)_mpeg4_qpel(?:8|16)_[hv]_lowpass', r['function'])
               and r['name'] == 'CantIdentifyArrayBounds'}
    expect(len(lowpass) == 10, 'MPEG-4 lowpass helper remarks')

    extra_slots = [dict(context='QpelDSPContext', member=member, variant='', library='libavcodec',
                        ratio_B='', test='', function='') for member in sorted(omitted)]
    extra = diagnose_slots(extra_slots, records)
    return Counter(group(r) for r in extra)


CHANGES = {
    'vectorized': 'No loop-vectorization fix indicated. Check vector width, scalar tails and the asm for remaining gaps.',
    'aliasing': 'Verify buffer and stride bounds. Use `restrict` if callers guarantee disjoint access, or guard a fast path with an overlap check.',
    'trip count': 'Rewrite `vector_clip_int32_c` as a counted loop. Its length is a positive multiple of 32.',
    'value escapes loop': 'Separate the first or last iteration, or hoist the carried value when possible. A prefix recurrence needs a different algorithm.',
    'control flow': 'Move the FLAC fall-through switch outside the loop by specializing prediction orders. Use branchless selects for simple conditions.',
    'call or unsupported instruction': 'Specialize fixed row widths so `memcpy` can inline. Inspect the remaining unsupported operations individually.',
    'cost model': 'Try compile-time-constant sizes or a cheaper inner operation, then measure.',
    NO_LOOP: 'Check SLP and the generated instructions. Intrinsics or asm are candidates where the remaining straight-line code is slow.',
    MIXED: 'Inspect individual loops, helper calls and mode-specific targets. No single change covers the bucket.',
}

CHECKS = """## Source checks

- VP9 `tm_4x4_c`, `tm_8x8_c`, `tm_16x16_c` and `tm_32x32_c` read top pixels between destination stores (`vp9dsp_template.c:229,249,273,305`). Only the three 8x8 functions report `UnsafeDep`. The six 16x16/32x32 functions report an escaping value, and 4x4 at 10/12 bits has no LV remark. The M4 restrict sweep improved those eight cases by 3.59x to 4.67x. They count as aliasing. The 8-bit 4x4 case measured 1.00x and stays in no loop. The sweep measures the effect of restrict across all compiler passes.
- H.264 chroma put/avg mc4/mc8 use four 16-bit-storage functions for both 9 and 10 bits. Each has a strided row loop with `UnsafeDep` and a live-out (`h264chroma_template.c:82,127`). M4 restrict gains ranged from 1.77x to 2.69x. All 16 filtered CAVS gap wrappers reach an 8-pixel helper with `CantIdentifyArrayBounds`. The 16-pixel horizontal filter calls its helper four times (`cavsdsp.c:275,295,333,444,459`). The four horizontal gap slots gained 1.52x to 1.58x. The other 12 measured 0.99x to 1.00x.
- All six MPEG-4 qpel slots select integer-pixel copy or average. The scanner misses 90 fractional slots because its store pattern rejects `[SIZE == 8]` at `x86/qpeldsp_init.c:252`. Checking them separately gives {qpel_alias} aliasing and {qpel_mixed} mixed. All ten separately emitted H/V lowpass helpers report `CantIdentifyArrayBounds`. The tables use the supplied inventory only.
- `threshold8` and `threshold16` already use a select (`libavfilter/vf_threshold_init.h:40,66`). Both have a cost miss, yet restrict gained 1.39x and 1.48x on M4. VVC `sao_edge_filter_10` reports an array-bounds problem on a table lookup (`h26x/h2656_sao_template.c:70,74`). Its 112-pixel row measured 1.00x with restrict. In `horiz_slice_c`, `UnsafeDep` describes an actual recurrence in the same buffer (`libavfilter/vf_gblur_init.h:55,60`).
- `sub_left_predict_c` carries the preceding input byte across rows (`lossless_videoencdsp.c:92`). The decoder's `add_left_pred_c`, `add_left_pred_int16_c` and `add_median_pred_c` need the previous output (`lossless_videodsp.c:53,68,87`). Moving the final value out of the loop would leave the decoding recurrence intact.
- `vector_clip_int32_c` counts down by eight (`audiodsp.c:52,61`). `flac_lpc_encode_c_16` has a switch in its high-order path and vectorized small-order paths (`flacdsp_lpc_template.c:53,57`). The contiguous inner pixels pass in both `put_hevc_qpel_bi_h_10` and `put_hevc_epel_bi_h_10` (`hevc/dsp_template.c:452,648`).
- The 8-bit `diag_downleft_32x32_c` and `vert_left_32x32_c` have a vectorized preparation loop and a missed loop with row copies and fills (`vp9dsp_template.c:843,847,1042,1049`). The five HEVC/VVC integer-pixel uni functions shared by 67 slots only call memcpy per row (`h26x/h2656_inter_template.c:53`). Source inspection selects call/unsupported from the instruction and live-out remarks, which lack locations. The library copy itself can use SIMD.
- `diag_downleft_4x4_c` and `hor_up_4x4_c` have straight-line stores (`vp9dsp_template.c:824,1069`). An empty entry for `dmvr_10` hides a plane copy in libavutil (`vvc/inter_template.c:501`). Both EXR functions have runtime loops (`exrdsp.c:35,50`), and their entire object is absent. These three diagnoses stay blank.

Unprefixed source paths are under `libavcodec/`. M4 restrict ratios are base C time / patched C time from `../restrict/m4-sweep.tsv`."""


def summary(rows, extra_qpel):
    groups = defaultdict(list)
    functions = defaultdict(set)
    all_pairs = set()
    for row in rows:
        groups[group(row)].append(row)
        if row['c_function']:
            for obj, sym, reason in zip(*(row[k].split('|') for k in ('object', 'c_function', 'function_bucket'))):
                functions[reason or group(row)].add((obj, sym))
                all_pairs.add((obj, sym))

    total = len(rows)
    mapped = total - len(groups[UNMAPPED])
    classified = sum(bool(r['bucket']) for r in rows)
    timed = sum(bool(r['ratio_B']) for r in rows)
    comparison_groups = (*BUCKETS, NO_COVERAGE, 'object absent from remarks', UNMAPPED)
    short = {NO_LOOP: 'no loop', NO_COVERAGE: 'library outside corpus'}
    output = [
        '# AArch64 DSP loop-vectorization gaps', '',
        f'{mapped:,} of {total:,} slots map to C ({100*mapped/total:.1f}%), covering {len(all_pairs)} distinct object/symbol pairs. '
        f'{classified:,} slots have a diagnosis ({100*classified/total:.1f}% of the input). Apple clang 17 compiled FFmpeg `6efe500d2e` at `-O3` with asm disabled. '
        f'{timed:,} slots have an x86 ratio_B (C time / best asm time).',
        '',
        '| Primary bucket | Slots | C functions | Timed slots | Median ratio_B | Max ratio_B |',
        '|---|---:|---:|---:|---:|---:|',
    ]
    for key in comparison_groups:
        items = groups[key]
        values = [float(r['ratio_B']) for r in items if r['ratio_B']]
        stats = f'{median(values):.2f} | {max(values):.2f}' if values else ' | '
        output.append(f'| {short.get(key, key)} | {len(items)} | {len(functions[key])} | {len(values)} | {stats} |')

    multiple = sum('|' in r['c_function'] for r in rows)
    disagree = sum(len(set(r['function_bucket'].split('|'))) > 1 for r in rows)
    output.extend(['',
        f'{multiple} slots have several C targets. The {disagree} with different primary buckets count once under mixed/other. '
        'The function column counts each object/symbol once under its own bucket.',
        '',
        'Vectorized means every reported inner loop passed. '
        'An interleave-only decision with a cost miss counts under cost model. A memory-dependence remark takes precedence over a live-out in the same missed loop. '
        'Other conflicting failures count as mixed. Source nesting identifies inner loops where locations permit. '
        'The remarks contain no hotness data or SLP decisions. No loop means the covered target and its traced helpers have no loop-vectorizer entry.',
        '',
        'In the TSV, `|` separates C targets in matching order across columns. `remark_names` and `direct_bucket` refer to the dispatch target alone. '
        '`helper_remark_names` gives one comma-separated set per helper, in order, separated by semicolons. '
        '`function_bucket` includes helper evidence and source checks. `timed_c_function` identifies the target for the winning checkasm row.',
        '',
        '## Highest x86 ratios', '',
        'Up to ten timed slots per bucket, ranked before rounding. The line identifies the deciding loop, macro expansion or C definition. '
        'Parentheses give the dispatch variant.', ''])
    for key in comparison_groups:
        ranked = sorted((r for r in groups[key] if r['ratio_B']), key=lambda r: -float(r['ratio_B']))[:10]
        if not ranked:
            continue
        output.extend([f'<details><summary>{short.get(key, key)}</summary>', '',
                       '| Slot | Timed C function | Source line | ratio_B |', '|---|---|---|---:|'])
        for r in ranked:
            target = r['timed_c_function']
            syms = r['c_function'].split('|')
            where = r['source'].split('|')[syms.index(target)] if target else ''
            slot = r['context'] + '.' + r['member']
            if r['variant']:
                slot += ' (' + r['variant'] + ')'
            slot = slot.replace('|', r'\|')
            output.append(f"| `{slot}` | `{target}` | `{where}` | {float(r['ratio_B']):.2f} |")
        output.extend(['', '</details>', ''])
    output.extend(['## Source changes', '',
        'In the M4 restrict sweep, 19 of the 32 VP9 TM, H.264 chroma mc4/mc8 and filtered CAVS slots gained 1.52x to 4.67x. The bucket counts below measure candidate coverage.', '',
        '| Bucket | Slots | Source change to test |', '|---|---:|---|'])
    for key in BUCKETS:
        output.append(f'| {short.get(key, key)} | {len(groups[key])} | {CHANGES[key]} |')
    checks = CHECKS.format(qpel_alias=extra_qpel['aliasing'], qpel_mixed=extra_qpel[MIXED])
    output.extend(['', checks, '', '## Coverage limits', '',
        '42 mapped slots are in libavutil or libswresample. Of these, 31 audio slots use the scalar conversion or mixing member when the SIMD member is unset. '
        'The 10-bit VVC plane copy brings the total using code outside the corpus to 43. '
        'A further nine slots are in six objects with no records at all. The TSV cannot establish which of those objects were built.',
        '',
        'The 19 unmapped slots have empty diagnoses. H.264 loop_filter_strength and 11 HQDN3D, overlay and removegrain slots have no matching standalone C callback on the generic path. '
        'Five IDCT rows have no reachable x86 callback at the listed depth/member (including NULL idct_add stores). '
        'The LUT3D and swscale rows have depth ranges incompatible with the x86 pixel formats.', ''])
    return '\n'.join(output)


def main():
    slots = read_table(GAPS / 'aarch64.tsv')
    records = read_table(WORK / 'm4-clang-lv.tsv')
    rows = diagnose_slots(slots, records)
    extra_qpel = check_references(rows, records)
    report = summary(rows, extra_qpel)
    write_tsv(rows, WORK / 'aarch64-diagnosis.tsv')
    (WORK / 'summary.md').write_text(report)
    print(f'{sum(bool(r["c_function"]) for r in rows)}/{len(rows)} slots mapped, '
          f'{sum(bool(r["bucket"]) for r in rows)} diagnosed.')


if __name__ == '__main__':
    main()
