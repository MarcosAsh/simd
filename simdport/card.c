#define _GNU_SOURCE
#include <ctype.h>
#include <err.h>
#include <glob.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "simdport.h"

#define TEST_DIR "tests/checkasm/"
#define ARM_ELIF "#elif ARCH_AARCH64"

static Card card;
static char test_file[256], syms[MAX_SYMS][128];
static int nb_syms;

static FILE *xmemstream(char **s, size_t *len)
{
    FILE *f = open_memstream(s, len);
    if (!f)
        err(1, "open_memstream");
    return f;
}

static const char *next_line(const char *s)
{
    s += strcspn(s, "\n");
    return s + (*s == '\n');
}

static glob_t files(const char *pattern)
{
    glob_t g;
    int ret = glob(pattern, GLOB_ERR, NULL, &g);
    if (ret && ret != GLOB_NOMATCH)
        errx(1, "cannot list %s", pattern);
    return g;
}

static int init_name(char *name, const char *file)
{
    const char *base = strrchr(file, '/') + 1;
    regmatch_t m;
    if (!sp_match(base, "(_x86|_aarch64)*_init(_init|_x86|_aarch64)*\\.c$",
                  0, 1, &m))
        return 0;
    sprintf(name, "%.*s", (int)m.rm_so, base);
    return 1;
}

static int add_file(const char *file)
{
    for (int i = 0; i < card.nb_files; i++)
        if (!strcmp(file, card.files[i]))
            return i;
    if (card.nb_files == MAX_FILES)
        errx(1, "too many source files");
    strcpy(card.files[card.nb_files], file);
    return card.nb_files++;
}

static void rules(char *mk, size_t size, const char *tests)
{
    char *obj = card.init + sizeof(FILTERDIR);
    size_t n = strlen(obj);

    obj[n - 1] = 'o';
    for (char *line = mk; line < mk + size; line += strlen(line) + 1) {
        char *cfg = strstr(line, "$(CONFIG_"), *rhs = strstr(line, "+=");
        char *p, base[128], *fmt;
        int off = 0;

        if (!cfg || !rhs || cfg >= rhs || !(p = strstr(rhs + 2, obj)) ||
            (p > rhs + 2 && !isspace((unsigned char)p[-1])) ||
            (p[n] && !isspace((unsigned char)p[n])))
            continue;
        sscanf(cfg, "$(%127[" PORT_IDENT "])%n", base, &off);
        if (!off || cfg + off > rhs)
            continue;
        if (card.nb_cfg == MAX_SYMS)
            errx(1, "too many config keys");
        strcpy(card.cfg[card.nb_cfg++], base);
        fmt = sp_path("AVFILTEROBJS-$(%s) += %%127[" PORT_IDENT "]", base);
        for (const char *t = tests; !*test_file && *t; t = next_line(t)) {
            if (sscanf(t, fmt, base) != 1)
                continue;
            snprintf(test_file, sizeof(test_file), TEST_DIR "%s.c", base);
            if (access(test_file, R_OK))
                *test_file = 0;
        }
        for (p = rhs + 2; *p; p += strspn(p, " \t")) {
            size_t len = strcspn(p, " \t");
            if (!strncmp(p, "x86/", 4) && len > 2 &&
                !memcmp(p + len - 2, ".o", 2)) {
                char *file = sp_path(FILTERDIR "/%.*s.asm", (int)len - 2, p);
                if (!access(file, R_OK))
                    add_file(file);
            }
            p += len;
        }
    }
    if (!card.nb_cfg)
        errx(1, "no make rule for %s", obj);
    obj[n - 1] = 'c';
}

static void discover(const char *filter)
{
    glob_t x86 = files(X86_DIR "*init*.c"), arm = { 0 };
    char name[NAME_MAX + 1], other[sizeof(name)], prev[sizeof(name)] = "";
    size_t size;
    char *mk = sp_read_file(X86_DIR "Makefile", &size);
    char *tests = sp_read_file(TEST_DIR "Makefile", NULL);

    if (!filter)
        arm = files(AARCH64 "/*init*.c");
    for (char *p = mk; (p = strstr(p, "\\\n"));)
        memset(p, ' ', 2);
    for (char *p = mk; (p = strchr(p, '\n')); p++)
        *p = 0;
    for (size_t i = 0; i < x86.gl_pathc; i++) {
        const char *file = x86.gl_pathv[i];
        size_t j;
        if (!init_name(name, file) || !strcmp(prev, name) ||
            (filter && strcmp(filter, name)))
            continue;
        strcpy(prev, name);
        for (j = 0; j < arm.gl_pathc; j++)
            if (init_name(other, arm.gl_pathv[j]) && !strcmp(name, other))
                break;
        if (j < arm.gl_pathc)
            continue;
        memset(&card, 0, sizeof(card));
        test_file[0] = 0;
        nb_syms = 0;
        strcpy(card.init, file);
        rules(mk, size, tests);
        if (filter)
            break;
        printf("%s\t%s\n", name, *test_file ? "checkasm" : "-");
    }
    if (filter && !*card.init)
        errx(1, "no x86 init for %s", filter);
    free(mk);
    free(tests);
    globfree(&x86);
    globfree(&arm);
}

int sp_scan(const Options *opt)
{
    if (chdir(opt->source))
        err(1, "%s", opt->source);
    discover(NULL);
    return 0;
}

static void entries(FILE *f)
{
    char *s = sp_read_file(card.init, NULL);
    regmatch_t m[3];
    for (char *p = s; sp_match(p, "(^|[^[:alnum:]_])"
             "(ff_[[:alnum:]_]*_x86(_init)?)\\([^)]*\\)[[:space:]]*\\{",
             0, 3, m); p += m[2].rm_eo) {
        int len = m[2].rm_eo - m[2].rm_so;
        if (len >= (int)sizeof(syms[0]))
            continue;
        if (nb_syms == MAX_SYMS)
            errx(1, "too many x86 entry points");
        sprintf(syms[nb_syms], "%.*s", len, p + m[2].rm_so);
        fprintf(f, "entry: %s\n", syms[nb_syms++]);
    }
    free(s);
}

static const char *symbol(const char *s, const char *end, char *arm)
{
    for (const char *p = s; p < end && (p = memchr(p, 'f', end - p)); p++) {
        if (p > s && strchr(PORT_IDENT, p[-1]))
            continue;
        for (int i = 0; i < nb_syms; i++) {
            const char *name = syms[i];
            int n = strlen(name);
            if (!strncmp(p, name, n) && p[n] == '(') {
                int x = n - (!strcmp(name + n - 4, "_x86") ? 4 : 9);
                if (arm)
                    sprintf(arm, "%.*s_aarch64%s(", x, name, name + x + 4);
                return p;
            }
        }
    }
    return NULL;
}

static void arm_copy(FILE *f, const char *p, const char *end)
{
    char arm[sizeof(syms[0]) + 8];
    const char *sym;
    while ((sym = symbol(p, end, arm))) {
        fprintf(f, "%.*s%s", (int)(sym - p), p, arm);
        p = strchr(sym, '(') + 1;
    }
    fwrite(p, 1, end - p, f);
}

static const char *branch_end(const char *p)
{
    int depth = 0;
    for (; *p; p = next_line(p)) {
        if (!strncmp(p, "#if", 3))
            depth++;
        else if (!strncmp(p, "#endif", 6)) {
            if (!depth--)
                break;
        } else if (!depth && !strncmp(p, "#el", 3))
            break;
    }
    return p;
}

static int guard(const char *p, FILE *out)
{
    const char *end = p + strcspn(p, "\n");

    if (strncmp(p, "#if ", 4) && strncmp(p, "#elif ", 6))
        return 0;
    if (!out)
        return sp_match(p, "^[^\n]*[^[:alnum:]_\n](ARCH_X86[[:alnum:]_]*"
                        "|HAVE_X86ASM)([^[:alnum:]_]|$)", 0, 0, NULL);
    fputs(ARM_ELIF, out);
    for (p = strchr(p, ' '); p < end;) {
        const char *sep = strstr(p, "&&");
        const char *stop = sep && sep < end ? sep : end;
        size_t n;
        p += strspn(p, " \t");
        while (stop > p && isspace((unsigned char)stop[-1]))
            stop--;
        n = stop - p;
        if (n && (strncmp(p, "ARCH_X86", 8) || n != strspn(p, PORT_IDENT)) &&
            (n != 11 || strncmp(p, "HAVE_X86ASM", n)))
            fprintf(out, " && %.*s", (int)n, p);
        p = sep && sep < end ? sep + 2 : end;
    }
    fputc('\n', out);
    return 1;
}

static int inspect(const char *file, const char *s, FILE *info, FILE *out)
{
    const char *last = s, *branch = s;
    int refs = 0, line = 1;
    for (const char *p = s; *p; p = next_line(p), line++) {
        const char *next = next_line(p), *sym, *semi, *stop = NULL;
        char arm[sizeof(syms[0]) + 8];
        if (p >= last && p >= branch && *p == '#' && guard(p, NULL)) {
            branch = branch_end(next);
            if (out && symbol(next, branch, NULL)) {
                fwrite(last, 1, branch - last, out);
                if (strncmp(branch, ARM_ELIF, sizeof(ARM_ELIF) - 1)) {
                    guard(p, out);
                    arm_copy(out, next, branch);
                }
                last = branch;
            }
        }
        if (!(sym = symbol(p, next, arm)))
            continue;
        semi = sym + strcspn(sym, ";{}");
        if (sym != p && isalpha((unsigned char)*p) && *semi == ';')
            stop = next_line(semi);
        if (info && (stop || p < branch)) {
            fprintf(info, "%s: %s:%d\n", stop ? "prototype" : "hook",
                    file, line);
            card.nb_hooks += !stop;
            refs++;
        } else if (out && stop && p >= last) {
            const char *q = stop, *e = next_line(stop);
            while ((q = strstr(q, arm)) && q < e &&
                   q > stop && strchr(PORT_IDENT, q[-1]))
                q++;
            if (q && q < e)
                continue;
            fwrite(last, 1, stop - last, out);
            arm_copy(out, p, stop);
            last = stop;
        }
    }
    if (out)
        fputs(last, out);
    return refs;
}

static void refs(const char *name, FILE *f)
{
    glob_t g = files(FILTERDIR "/*.[ch]");
    size_t len = strlen(name);
    for (size_t i = 0; i < g.gl_pathc; i++) {
        const char *file = g.gl_pathv[i], *d = file + sizeof(FILTERDIR);
        char *s = sp_read_file(file, NULL);
        int used = inspect(file, s, f, NULL);
        free(s);
        if (used || (!strncmp(d, name, len) &&
                     (d[len] == '.' || !strcmp(d + len, "_init.h")))) {
            card.patch_files[add_file(file)] = !!used;
            fprintf(f, "reference: %s\n", file);
        }
    }
    globfree(&g);
}

static void test_info(FILE *f)
{
    char *reg, *test;
    fprintf(f, "checkasm: %s\n", *test_file ? test_file : "-");
    if (!*test_file)
        return;
    add_file(test_file);
    reg = sp_read_file(TEST_DIR "checkasm.c", NULL);
    test = sp_read_file(test_file, NULL);
    for (const char *p = reg; *p; p = next_line(p)) {
        char suite[128], fn[128];
        if (sscanf(p, " { \"%127[" PORT_IDENT "]\", %127[" PORT_IDENT "]",
                   suite, fn) == 2 && strstr(test, sp_path("void %s(", fn))) {
            fprintf(f, TEST_LABEL "%s\n", strcpy(card.suite, suite));
            break;
        }
    }
    for (const char *p = test; *p; p = next_line(p)) {
        const char *q = p + strspn(p, " \t"), *stop, *end;
        if (strncmp(q, "declare_func(", 13))
            continue;
        stop = strstr(q, ");");
        stop = next_line(stop ? stop : q);
        fputs("declare_func: ", f);
        for (; (end = next_line(q)) < stop; q = end + strspn(end, " \t"))
            fprintf(f, "%.*s ", (int)(end - q - 1), q);
        fwrite(q, 1, stop - q, f);
    }
    free(test);
    free(reg);
}

const Card *sp_collect_card(const Options *opt, int print)
{
    char *data;
    size_t len;
    FILE *f = xmemstream(&data, &len);

    if (chdir(opt->tree))
        err(1, "%s", opt->tree);
    card.init[0] = 0;
    discover(opt->name);
    fprintf(f, "name: %s\n" INIT_LABEL "%s\n", opt->name, card.init);
    for (int i = 0; i < card.nb_files; i++)
        fprintf(f, "x86_asm: %s\n", card.files[i]);
    for (int i = 0; i < card.nb_cfg; i++)
        fprintf(f, "config: %s\n", card.cfg[i]);
    entries(f);
    add_file(card.init);
    refs(opt->name, f);
    test_info(f);
    sp_fclose(f);
    if (chdir(opt->cwd))
        err(1, "%s", opt->cwd);
    sp_write_file(sp_path("%s/" PORT_CARD, opt->work), data, len);
    if (print && fputs(data, stdout) < 0)
        err(1, "stdout");
    free(data);
    return &card;
}

int sp_card(const Options *opt)
{
    sp_collect_card(opt, 1);
    return 0;
}

void sp_patch_refs(const char *tree, FILE *paths)
{
    for (int i = 0; i < card.nb_files; i++) {
        const char *file = card.files[i];
        char *s, *data;
        size_t len;
        FILE *f;
        if (strncmp(file, FILTERDIR "/", sizeof(FILTERDIR)) ||
            strchr(file + sizeof(FILTERDIR), '/'))
            continue;
        s = sp_read_file(sp_path("%s/%s", tree, file), NULL);
        f = xmemstream(&data, &len);
        inspect(file, s, NULL, f);
        sp_fclose(f);
        if (strcmp(data, s)) {
            if (fprintf(paths, "%s\n", file) < 0 || fflush(paths))
                err(1, "paths.txt");
            sp_write_file(sp_path("%s/%s", tree, file), data, len);
        }
        free(data);
        free(s);
    }
}
