#define _GNU_SOURCE
#include <ctype.h>
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "simdport.h"

#define PORT_TSV  "log.tsv"
#define CHECKASM  "tests/checkasm/checkasm"
#define PORT_TIMED_OUT 256
#define NEON_MARK "<<<NEON>>>"
#define INIT_MARK "<<<INIT>>>"
#define END_MARK  "<<<END>>>"
#define ARM_MAKE AARCH64 "/Makefile"
#define PROBE_SRC "tests/checkasm/ext/src/checkasm.c"
#define PROBE_KEY "simdport_check_call"
#define PROBE_HEADER "checkasm/platform/aarch64.h"
#define PROBE_MARK "simdport-neon "
#define SUBJECT "avfilter/aarch64: add NEON %s"

#define ARGS(...) ((const char *[]){ __VA_ARGS__, NULL })
#define WORK(file) sp_path("%s/%s", opt->work, file)
#define TREE(file) sp_path("%s/%s", opt->tree, file)
#define BUILD(file) sp_path("%s/%s", opt->build, file)

#define format(dst, ...) do {                      \
    if (asprintf(&(dst), __VA_ARGS__) < 0)          \
        err(1, "asprintf");                         \
} while (0)

static char neon[PATH_MAX], init_c[PATH_MAX], object[PATH_MAX];
static const Card *card;

static const char tool_error[] = "tool-error";
static const char *pending = tool_error;
static FILE *journal;
static int round_no;
static time_t started;

static void make_dir(const char *dir)
{
    struct stat st;
    if (mkdir(dir, 0777) &&
        (errno != EEXIST || stat(dir, &st) || !S_ISDIR(st.st_mode)))
        err(1, "%s", dir);
}

static int64_t millis(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static int run(const char *dir, const char *const argv[], const char *in,
               const char *out, const char *log, int timeout)
{
    static const int stop[] = { SIGHUP, SIGINT, SIGTERM };
    int sig = SIGCHLD, status;
    FILE *f;
    int64_t end = millis() + 1000LL * timeout;
    sigset_t set, old;
    pid_t pid, done;

    sigemptyset(&set);
    sigaddset(&set, SIGCHLD);
    sigprocmask(SIG_SETMASK, NULL, &old);
    for (size_t i = 0; i < sizeof(stop) / sizeof(*stop); i++)
        if (!sigismember(&old, stop[i]))
            sigaddset(&set, stop[i]);
    sigprocmask(SIG_BLOCK, &set, NULL);
    fflush(NULL);
    pid = fork();
    if (pid < 0)
        err(1, "fork");
    if (!pid) {
        if (setpgid(0, 0))
            _exit(126);
        sigprocmask(SIG_SETMASK, &old, NULL);
        if ((log && !freopen(log, "a", stderr)) ||
            (in && !freopen(in, "r", stdin)) ||
            (out && !freopen(out, "w", stdout)) ||
            (!out && log && dup2(2, 1) < 0) || (dir && chdir(dir))) {
            warn("%s", argv[0]);
            _exit(126);
        }
        execvp(argv[0], (char *const *)argv);
        warn("%s", argv[0]);
        _exit(127);
    }
    setpgid(pid, pid);
    while (!(done = waitpid(pid, &status, WNOHANG)) ||
           (done < 0 && errno == EINTR)) {
        int64_t ms = end - millis();
        struct timespec left = { ms / 1000, ms % 1000 * 1000000 };

        sig = ms > 0 ? sigtimedwait(&set, NULL, &left) : 0;
        if (sig == SIGCHLD || (sig < 0 && errno == EINTR))
            continue;
        if (sig < 0 && errno == EAGAIN)
            sig = 0;
        kill(-pid, SIGKILL);
        while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
            continue;
        /* Deliver the signal once the child process group is gone */
        if (sig > 0)
            raise(sig);
        break;
    }
    sigprocmask(SIG_SETMASK, &old, NULL);
    if (done > 0 && WIFEXITED(status)) {
        status = WEXITSTATUS(status);
        return status == 126 || status == 127 ? -1 : status;
    }
    if (done <= 0 && sig)
        return -1;
    f = log ? sp_fopen(log, "a") : stderr;
    if (done > 0)
        fprintf(f, "%s killed by signal %d\n", argv[0], WTERMSIG(status));
    else
        fprintf(f, "%s: timeout after %d s\n", argv[0], timeout);
    if (log)
        sp_fclose(f);
    return done > 0 ? 128 + WTERMSIG(status) : PORT_TIMED_OUT;
}

static void record(void)
{
    if (fprintf(journal, "%d\t%s\t%.0f\n", round_no, pending ? pending : "pass",
                difftime(time(NULL), started)) < 0 || fflush(journal)) {
        warn(PORT_TSV);
        _Exit(1);
    }
}

static void must(int ret, const char *what)
{
    if (ret) {
        if (ret == PORT_TIMED_OUT)
            pending = "timeout";
        errx(1, "%s failed", what);
    }
}

static int command(const char *cmd, const char *const args[], const char *in,
                   const char *out, const char *log, int timeout)
{
    const char *argv[10] = { "sh", "-c", NULL, cmd };
    int n = 4, shell = access(cmd, X_OK);

    argv[2] = sp_path("%s \"$@\"", cmd);
    while (*args)
        argv[n++] = *args++;
    return run(NULL, argv + (shell ? 0 : 3), in, out, log, timeout);
}

static char *git_output(const Options *opt, const char *dir,
                        const char *const args[])
{
    char *file = WORK("git-output.txt"), *s;
    size_t len;

    must(run(dir, args, NULL, file, NULL, opt->timeout), args[1]);
    s = sp_read_file(file, &len);
    if (len && s[len - 1] == '\n')
        s[len - 1] = 0;
    unlink(file);
    return s;
}

void sp_prepare_work(Options *opt, int need_tree)
{
    const char *const *args = ARGS("git", "rev-parse", "--path-format=absolute",
                                   "--git-common-dir");
    char *a, *b;
    int fd;

    make_dir("work");
    if (!(opt->cwd = getcwd(NULL, 0)))
        err(1, "getcwd");
    sp_make_path(neon, AARCH64 "/%s_neon.S", opt->name);
    sp_make_path(object, AARCH64 "/%s_neon.o", opt->name);
    sp_make_path(opt->work, "%s/work/%s", opt->cwd, opt->name);
    sp_make_path(opt->tree, "%s/tree", opt->work);
    sp_make_path(opt->build, "%s/build", opt->work);
    fd = open(sp_path("work/.lock-%s", opt->name),
              O_WRONLY | O_CREAT | O_CLOEXEC, 0666);
    if (fd < 0 || lockf(fd, F_TLOCK, 0))
        err(1, "work lock");
    if (!need_tree)
        return;
    make_dir(opt->work);
    if (access(TREE(".git"), F_OK)) {
        must(run(opt->source, ARGS("git", "worktree", "add", "-q", "--detach",
                                   opt->tree, "HEAD"), NULL, NULL, NULL,
                 opt->timeout), "worktree");
        return;
    }
    a = git_output(opt, opt->source, args);
    b = git_output(opt, opt->tree, args);
    if (strcmp(a, b))
        errx(1, "wrong source for %s", opt->tree);
    free(a);
    free(b);
}

static void append(FILE *out, const char *dir, const char *file)
{
    char buf[16384];
    FILE *f = dir ? sp_fopen(sp_path("%s/%s", dir, file), "r")
                  : fopen(file, "r");
    size_t n;

    if (!f)
        return;
    if (dir)
        fprintf(out, "\n--- %s ---\n", file);
    else if (fseek(f, -(long)sizeof(buf), SEEK_END))
        rewind(f);
    while ((n = fread(buf, 1, sizeof(buf), f)))
        fwrite(buf, 1, n, out);
    sp_fclose(f);
    if (dir)
        fputc('\n', out);
}

static int warnings(FILE *f, FILE *out)
{
    char *line = NULL;
    size_t size = 0;
    int found = 0;

    while (getline(&line, &size, f) >= 0) {
        if (!strcasestr(line, "warning:") ||
            (!strstr(line, neon) && !strstr(line, init_c)))
            continue;
        if (out) {
            if (!found)
                fputs("\nBuild warnings\n", out);
            fputs(line, out);
        }
        found = 1;
    }
    free(line);
    if (!feof(f))
        err(1, "read log");
    return found;
}

static void prompt(const Options *opt, const char *file, const char *prev,
                   const char *answer, const char *status)
{
    FILE *f = sp_fopen(file, "w");

    fprintf(f, "Port %s from x86 to baseline AArch64 NEON. Match the C "
            "reference, fallback, widths, strides and unaligned access. Keep "
            "x86 signatures with _aarch64 suffixes. Match x86 bytes per loop; "
            "stay within w*step bytes per line. Follow colordetect: asm.S "
            "function/endfunc, 8-space indent, mnemonics padded to 16 columns. "
            "Omit .arch and .arch_extension. Only comment non-obvious assembly "
            "and check each comment for accuracy. Omit entry checks for "
            "impossible inputs (e.g. w <= 0) unless the C reference handles "
            "them. Use int cpu_flags = av_get_cpu_flags(); and "
            "if (have_neon(cpu_flags)). simdport adds the license, prototypes, "
            "hooks and Makefile rules. Return %s and %s without Markdown:\n"
            NEON_MARK "\n<assembly>\n" INIT_MARK "\n<C source>\n" END_MARK "\n",
            opt->name, neon, init_c);
    append(f, opt->work, PORT_CARD);
    for (int i = 0; i < card->nb_files; i++)
        append(f, opt->tree, card->files[i]);
    append(f, opt->tree, AARCH64 "/vf_colordetect_neon.S");
    append(f, opt->tree, AARCH64 "/vf_colordetect_init.c");
    if (prev) {
        fputs("\nPrevious answer (tail):\n", f);
        append(f, NULL, answer);
        if (!strcmp(status, "warning") || !strcmp(status, "build")) {
            FILE *log = sp_fopen(prev, "r");

            warnings(log, f);
            fclose(log);
        }
        if (strcmp(status, "warning")) {
            fputs("\nFailure output (tail):\n", f);
            append(f, NULL, prev);
        }
    }
    sp_fclose(f);
}

static int rule(char **data, const char *block, const char *cfg,
                const char *src)
{
    const char *obj = src + strlen(FILTERDIR "/");
    char *key = sp_path("%s$(%s)", block, cfg);
    char *rhs = sp_path("+= %.*s.o", (int)(strrchr(obj, '.') - obj), obj);
    char *rule_text = sp_path("%s+=%s", key, rhs + 3);
    char *old = *data, *where = NULL, *last = NULL;
    int column = 45;

    for (char *line = old; *line;) {
        char *end = line + strcspn(line, "\n");
        const char *start = line + strspn(line, " \t");

        if (!strncmp(start, block, strlen(block))) {
            const char *plus = memchr(start, '+', end - start);
            const char *wanted = rule_text;
            int cmp;

            for (; start < end; start++) {
                if (isspace((unsigned char)*start))
                    continue;
                if (*start != *wanted)
                    break;
                wanted++;
            }
            cmp = (start < end ? (unsigned char)*start : 0) -
                  (unsigned char)*wanted;
            if (!cmp)
                return 0;
            if (!last && plus)
                column = plus - line;
            if (!where && cmp > 0)
                where = line;
            last = end + !!*end;
        }
        line = end + !!*end;
    }
    if (!where)
        where = last ? last : old + strlen(old);
    format(*data, "%.*s%s%s%-*s%s\n%s", (int)(where - old), old,
                where > old && where[-1] != '\n' ? "\n" : "",
                !last && where > old ? "\n" : "", column, key, rhs, where);
    free(old);
    return 1;
}

static char *source(char *p)
{
    for (;;) {
        char *s = p + strspn(p, " \t\r\n");

        if (!strncmp(s, "/*", 2)) {
            if (!(p = strstr(s + 2, "*/")))
                return NULL;
            p += 2;
        } else if (!strncmp(s, "//", 2)) {
            p = s + strcspn(s, "\n");
        } else {
            if (!*s)
                return NULL;
            while (s > p && s[-1] != '\n')
                s--;
            return s;
        }
    }
}

static const char *install(const Options *opt, const char *answer,
                           const char *license, FILE *log)
{
    static const char pattern[] = "^[[:space:]]*" NEON_MARK "\r?\n"
        "(.*\n)" INIT_MARK "\r?\n(.*\n)" END_MARK "\r?(\n[[:space:]]*)?$";
    regmatch_t m[3];
    size_t len;
    char *text = sp_read_file(answer, &len), *asm_src, *init;
    const char *status = "format";
    char *makefile = TREE(ARM_MAKE), *mk;
    int changed = 0;
    FILE *paths;

    if (strlen(text) != len || !sp_match(text, pattern, 0, 3, m))
        goto bad_format;
    text[m[1].rm_eo] = text[m[2].rm_eo] = 0;
    asm_src = source(text + m[1].rm_so);
    init = source(text + m[2].rm_so);
    if (!asm_src || !init || strstr(asm_src, NEON_MARK) ||
        strstr(asm_src, END_MARK) ||
        sp_match(asm_src, "(^|\n)" INIT_MARK "\r?\n", 0, 0, NULL) ||
        sp_match(init, "(^|\n)" END_MARK "\r?\n", 0, 0, NULL) ||
        strstr(init, NEON_MARK) || strstr(init, INIT_MARK))
        goto bad_format;
    status = "source";
    if (sp_match(asm_src, "\\.arch(_extension)?([^[:alnum:]_]|$)",
                 REG_ICASE, 0, NULL)) {
        fputs("omit .arch and .arch_extension from the assembly\n", log);
        goto done;
    }
    if (strcasestr(asm_src, "copyright") || strcasestr(init, "copyright")) {
        fputs("omit copyright notices from the sources\n", log);
        goto done;
    }
    paths = sp_fopen(WORK("paths.txt"), "a");
    mk = sp_read_file(makefile, NULL);
    for (int i = 0; i < 2; i++) {
        const char *file = i ? neon : init_c;
        char *data;
        format(data, "%s%s", license, i ? asm_src : init);

        sp_write_file(TREE(file), data, strlen(data));
        free(data);
        for (int j = 0; j < card->nb_cfg; j++)
            changed |= rule(&mk, i ? "NEON-OBJS-" : "OBJS-",
                            card->cfg[j], file);
    }
    if (changed)
        sp_write_file(makefile, mk, strlen(mk));
    free(mk);
    sp_patch_refs(opt->tree, paths);
    status = NULL;
    sp_fclose(paths);
    goto done;
bad_format:
    fputs("expected NEON, INIT and END sections\n", log);
done:
    free(text);
    return status;
}

static char *filter_name(char *arg, const char *cfg, const char *conf)
{
    char key[128];
    regmatch_t match[2];
    size_t len = strlen(cfg);
    const char *name = key;

    for (size_t j = 0; j <= len; j++)
        key[j] = tolower((unsigned char)cfg[j]);
    if (len > 7 && !strcmp(key + len - 7, "_filter")) {
        len -= 7;
    } else {
        if (!sp_match(conf, sp_path("([[:alnum:]_]+)_filter_select=\""
                     "([^\"]*[[:space:]])?%s([[:space:]]|\")", key),
                     0, 2, match))
            errx(1, "no filter selects %s", key);
        name = conf + match[1].rm_so;
        len = match[1].rm_eo - match[1].rm_so;
    }
    return sp_make_path(arg, "--enable-filter=%.*s", (int)len, name);
}

static int configure(const Options *opt, const char *log)
{
    char filters[MAX_SYMS][PATH_MAX], *file = TREE("configure");
    const char *args[MAX_SYMS + 16] = {
        file, "--enable-cross-compile", "--arch=aarch64", "--target-os=linux",
        sp_path("--cross-prefix=%s", opt->cross), "--disable-everything",
        "--disable-autodetect", "--disable-programs", "--disable-doc",
        "--enable-gpl", "--extra-cflags=-iquote."
    };
    char *cc = sp_path("--cc=ccache %sgcc", opt->cross);
    char *conf = sp_read_file(file, NULL);
    int n = 11, ret;

    if (!run(NULL, (const char *[]){ "ccache", "--version", NULL },
                  NULL, "/dev/null", "/dev/null", opt->timeout))
        args[n++] = cc;
    for (int i = 0; i < card->nb_cfg; i++)
        args[n++] = filter_name(filters[i], card->cfg[i] + strlen("CONFIG_"),
                                conf);
    free(conf);
    ret = run(opt->build, args, NULL, NULL, log, opt->timeout);
    if (ret) {
        FILE *f = sp_fopen(log, "a");
        append(f, NULL, BUILD("ffbuild/config.log"));
        sp_fclose(f);
    }
    return ret;
}

static void make_probe(const Options *opt)
{
    /* Relative addresses, so PIE load addresses do not matter */
    static const char probe[] =
        "#include \"src/" PROBE_SRC "\"\n\n"
        "void " PROBE_KEY "(uintptr_t version)\n{\n"
        "    static const CheckasmFuncVersion *last;\n\n"
        "    if (!cfg.bench && !current.should_fail && current.cpu &&\n"
        "        !strcmp(current.cpu->suffix, \"neon\") &&\n"
        "        current.func_ver && current.func_ver->key == version &&\n"
        "        current.func_ver != last) {\n"
        "        fprintf(stderr, \"" PROBE_MARK "%\" PRIxPTR \"\\n\",\n"
        "                version - (uintptr_t)" PROBE_KEY ");\n"
        "        last = current.func_ver;\n    }\n}\n";
    const char *file = TREE("tests/checkasm/ext/include/" PROBE_HEADER);
    char *src = sp_read_file(file, NULL);
    char *macro, *line, *point, *header;
    const char *dirs[] = { "mkdir", "-p", "checkasm/platform",
                           "tests/checkasm/ext/src", NULL };

    macro = strstr(src, "#define checkasm_call_checked(");
    line = macro ? strchr(macro, '\n') : NULL;
    point = line ? strstr(++line, "checkasm_set_signal_handler_state(1),") :
                   NULL;
    if (!point || point >= line + strcspn(line, "\n"))
        errx(1, "cannot instrument " PROBE_HEADER);
    must(run(opt->build, dirs, NULL, NULL, NULL, opt->timeout), "mkdir");
    format(header, "%.*svoid " PROBE_KEY "(uintptr_t);\n"
                 "%.*s" PROBE_KEY "((uintptr_t)(func)), %s",
                 (int)(macro - src), src, (int)(point - macro), macro, point);
    sp_write_file(BUILD(PROBE_HEADER), header, strlen(header));
    free(header);
    sp_write_file(BUILD(PROBE_SRC), probe, sizeof(probe) - 1);
    free(src);
}

static int symbols(const Options *opt, const char *target, const char *out,
                   const char *log)
{
    return run(opt->build, ARGS(sp_path("%snm", opt->cross), "-P", "-g",
               "--defined-only", target), NULL, out, log, opt->timeout);
}

static char *symbol_row(char **table, const char *name, int len, uint64_t *addr)
{
    while (**table) {
        char *s = *table, *end = strchrnul(s, '\n'), term = *end, type;
        char *fields = s + strcspn(s, " \t\n");
        int used;

        *table = end + !!term;
        *end = 0;
        if (fields == s || sscanf(fields, " %c %" SCNx64 "%n",
                                  &type, addr, &used) != 2 ||
            (fields[used] && !isblank((unsigned char)fields[used])))
            errx(1, "invalid nm output");
        *end = term;
        if ((type == 'T' || type == 'W') &&
            (!name || (fields - s == len && !memcmp(s, name, len))))
            return s;
    }
    return NULL;
}

static const char *failure(int ret, const char *status)
{
    return ret == PORT_TIMED_OUT ? "timeout" : ret < 0 ? tool_error : status;
}

static const char *check_candidate(const Options *opt, const char *log, FILE *f)
{
    char *file = WORK("nm.txt"), *tables[2] = { NULL };
    char seed[] = "1", *calls = NULL, *list, *name;
    const char *args[] = { BUILD(CHECKASM),
                           sp_path("--test=%s", card->suite), seed, NULL };
    uint64_t base = 0, addr;
    size_t size = 0;
    ssize_t count;
    const char *status = "untested";
    int ret;

    for (int i = 0; i < 2; i++) {
        ret = symbols(opt, i ? CHECKASM : object, file, log);
        if (ret) {
            status = failure(ret, tool_error);
            goto end;
        }
        tables[i] = sp_read_file(file, NULL);
    }
    list = tables[0];
    if (!symbol_row(&list, NULL, 0, &addr) || !*card->suite) {
        fputs("no NEON functions or checkasm test\n", f);
        goto end;
    }
    list = tables[1];
    while (symbol_row(&list, NULL, 0, &addr))
        continue;
    list = tables[1];
    if (!symbol_row(&list, PROBE_KEY, strlen(PROBE_KEY), &base))
        errx(1, "missing checkasm probe");
    if (fseeko(f, 0, SEEK_END))
        err(1, "seek log");
    for (; seed[0] <= '3'; seed[0]++) {
        ret = command(opt->runner, args, NULL, NULL, log, opt->check);
        if (ret) {
            status = failure(ret, "check");
            goto end;
        }
    }
    count = getdelim(&calls, &size, 0, f);
    if (count < 0 && !feof(f))
        err(1, "read log");
    list = tables[0];
    status = NULL;
    while ((name = symbol_row(&list, NULL, 0, &addr))) {
        int len = strcspn(name, " \t");
        char *linked = tables[1];
        if (symbol_row(&linked, name, len, &addr)) {
            char *key = sp_path("\n" PROBE_MARK "%" PRIx64 "\n", addr - base);

            if (count > 0 && (strstr(calls, key) ||
                             !strncmp(calls, key + 1, strlen(key + 1))))
                continue;
        }
        fprintf(f, "NEON function not checked: %.*s\n", len, name);
        status = "untested";
    }
end:
    free(calls);
    free(tables[0]);
    free(tables[1]);
    unlink(file);
    return status;
}

static const char *run_round(const Options *opt, const char *input,
                             const char *answer, const char *license,
                             const char *const make[], const char *log, FILE *f)
{
    const char *gen = sp_env("SIMDPORT_GEN", "./gen-codex.sh"), *reason;
    int ret = command(gen, (const char *[]){ NULL }, input, answer, log,
                      opt->timeout);

    if (ret)
        return failure(ret, "generator");
    if (fseeko(f, 0, SEEK_END))
        return tool_error;
    reason = install(opt, answer, license, f);
    if (reason)
        return reason;
    ret = run(opt->build, make, NULL, NULL, log, opt->timeout);
    if (ret)
        return failure(ret, "build");
    if (warnings(f, NULL))
        return "warning";
    return check_candidate(opt, log, f);
}

static char *license_header(const Options *opt)
{
    const char *author = sp_env("SIMDPORT_AUTHOR", NULL);
    char *owner = NULL, *license = NULL;
    char *ref = sp_read_file(TREE(AARCH64 "/vf_colordetect_init.c"), NULL);
    static const char part[] = "\n *\n * This file is part of FFmpeg.";
    char *body = strstr(ref, part);
    char *end = body ? strstr(body, "\n */") : NULL;
    time_t now = time(NULL);
    struct tm *date = localtime(&now);

    if (!author)
        author = owner = git_output(opt, opt->tree,
                                    ARGS("git", "config", "user.name"));
    if (!*author || strpbrk(author, "\r\n") || strstr(author, "*/"))
        errx(1, "invalid author");
    if (!end || !date)
        errx(1, "cannot prepare license header");
    format(license, "/*\n * Copyright (c) %d %s%.*s\n\n", date->tm_year + 1900,
                  author, (int)(end + 4 - body), body);
    free(owner);
    free(ref);
    return license;
}

static void paths(char *data, const char **files)
{
    int n = 0;

    for (char *s = strtok(data, "\n"); s; s = strtok(NULL, "\n")) {
        int len = 0, i = 0;

        sscanf(s, FILTERDIR "/%*[" PORT_IDENT "].%*1[ch]%n", &len);
        if (!len || s[len])
            errx(1, "invalid patch path: %s", s);
        while (i < n && strcmp(files[i], s))
            i++;
        if (i == n) {
            if (n == MAX_FILES)
                errx(1, "too many patch paths");
            files[n++] = s;
        }
    }
    files[n] = NULL;
}

static int git(const Options *opt, const char *log, const char *const args[],
               const char *const files[])
{
    const char *argv[MAX_FILES + 16] = { "git" };
    int n = 1;

    while (*args)
        argv[n++] = *args++;
    if (files) {
        argv[n++] = "--";
        while (*files)
            argv[n++] = *files++;
    }
    return run(opt->tree, argv, NULL, NULL, log, opt->timeout);
}

static int export_head(const Options *opt, const char *log)
{
    char *file = WORK("export-base"), *head, *base, *id, *parent, *subject;
    int missing = access(file, F_OK), exported = 0;

    if (missing && errno != ENOENT)
        err(1, "%s", file);
    if (missing && log)
        return 0;
    subject = head = git_output(opt, opt->tree, ARGS("git", "log", "-1",
                                "--no-show-signature", "--format=%H%n%P%n%s"));
    id = strsep(&subject, "\n");
    parent = strsep(&subject, "\n");
    if (!subject)
        errx(1, "invalid git log");
    if (missing) {
        sp_write_file(file, id, strlen(id));
    } else {
        base = sp_read_file(file, NULL);
        exported = strcmp(id, base) != 0;
        if (exported && (strcmp(base, parent) ||
            (strcmp(subject, sp_path(SUBJECT, opt->filter)) &&
             strcmp(subject, sp_path(SUBJECT, opt->name)))))
            errx(1, "worktree HEAD differs from the saved export");
        if (exported && log)
            must(git(opt, log, ARGS("update-ref", "--no-deref", "HEAD",
                                    base, id), NULL), "update-ref");
        free(base);
    }
    free(head);
    return exported;
}

static int reset_candidate(const Options *opt, const char *log)
{
    const char *restore[MAX_FILES + 2] = { ARM_MAKE };
    const char *sources[] = { neon, init_c, NULL, NULL };
    char *legacy = sp_path(AARCH64 "/%s_init_aarch64.c", opt->name);
    char *list = WORK("paths.txt"), *base = WORK("export-base"), *data = NULL;
    int reset = 1, n = 1, ret;
    struct stat st;

    if (!access(list, F_OK)) {
        data = sp_read_file(list, NULL);
        paths(data, restore + 1);
    } else if (errno != ENOENT) {
        err(1, "%s", list);
    } else if (strcmp(legacy, init_c) && !lstat(TREE(legacy), &st)) {
        ret = git(opt, "/dev/null",
                  ARGS("cat-file", "-e", sp_path("HEAD:%s", legacy)), NULL);
        if (ret != 128)
            must(ret ? ret : -1, "cannot remove legacy source");
        for (int i = 0; i < card->nb_files; i++)
            if (card->patch_files[i])
                restore[n++] = card->files[i];
    } else {
        reset = 0;
    }
    if (reset) {
        export_head(opt, log);
        must(git(opt, log, ARGS("restore", "--source=HEAD", "--staged",
                             "--worktree"), restore), "git restore");
        must(git(opt, log, ARGS("reset", "-q", "HEAD"), sources), "git reset");
        if (!data)
            sources[2] = legacy;
        must(git(opt, log, ARGS("clean", "-q", "-f"), sources), "git clean");
        free(data);
    }
    for (int i = 0; i < 2; i++)
        if (!lstat(TREE(sources[i]), &st) || errno != ENOENT)
            errx(1, "AArch64 source already exists: %s", sources[i]);
    if (reset && ((unlink(base) && errno != ENOENT) ||
                  (unlink(list) && errno != ENOENT)))
        err(1, "reset");
    return reset;
}

int sp_generate(const Options *opt)
{
    long cpus = sysconf(_SC_NPROCESSORS_ONLN);
    char *jobs = sp_path("-j%ld", cpus < 1 ? 1 : cpus > 8 ? 8 : cpus);
    const char *make[] = { "env", "LC_ALL=C", "make", jobs, "checkasm", NULL };
    char *log = WORK("setup.log"), *license, prev[PATH_MAX] = "";
    char *input = WORK("prompt.txt"), *answer = WORK("answer.txt");
    const char *bin = BUILD(CHECKASM);

    journal = sp_fopen(WORK(PORT_TSV), "w");
    atexit(record);
    started = time(NULL);
    sp_write_file(log, "", 0);
    make_dir(opt->build);
    card = sp_collect_card(opt, 0);
    sp_make_path(init_c, AARCH64 "/%s", strrchr(card->init, '/') + 1);
    if (reset_candidate(opt, log))
        card = sp_collect_card(opt, 0);
    if (!card->nb_hooks)
        errx(1, "no x86 hook for %s", opt->name);
    must(configure(opt, log), log);
    make_probe(opt);
    must(run(opt->build, make, NULL, NULL, log, opt->timeout), log);
    must(command(opt->runner, ARGS(bin, "--help"), NULL, NULL, log,
                 opt->check), log);
    must(symbols(opt, CHECKASM, "/dev/null", log), log);
    license = license_header(opt);
    for (round_no = 1; ; round_no++) {
        const char *previous = pending;
        FILE *f;

        log = sp_path("%s/round-%d.txt", opt->work, round_no);
        pending = tool_error;
        started = time(NULL);
        f = sp_fopen(log, "w+");
        prompt(opt, input, round_no > 1 ? prev : NULL, answer, previous);
        previous = run_round(opt, input, answer, license, make, log, f);
        sp_fclose(f);
        pending = previous;

        if (pending)
            warnx("%s: %s", pending, log);
        if (!pending || pending == tool_error || round_no == opt->rounds)
            break;
        record();
        strcpy(prev, log);
    }
    free(license);
    return pending != NULL;
}

static char *card_field(const Options *opt, const char *pattern)
{
    char *text = sp_read_file(WORK(PORT_CARD), NULL);
    regmatch_t m[2];

    if (!sp_match(text, pattern, 0, 2, m))
        errx(1, "invalid card.txt");
    text[m[1].rm_eo] = 0;
    memmove(text, text + m[1].rm_so, strlen(text + m[1].rm_so) + 1);
    return text;
}

int sp_bench(const Options *opt)
{
    char *bin = BUILD(CHECKASM), *log = WORK("bench.log");
    char *out = WORK("bench.txt"), *suite, *help, *format = NULL, *data;
    const char *test, *host = opt->host;
    int timeout = opt->check, rows = 0, ret;

    if (!host) {
        puts("QEMU timings are meaningless. Benchmark on real hardware.");
        fflush(stdout);
    }
    if (access(bin, X_OK))
        err(1, "%s", bin);
    sp_write_file(log, "", 0);
    if (host && (!*host || *host == '-' ||
                 host[strspn(host, PORT_IDENT ".@-")]))
        errx(1, "invalid host %s", host);
    suite = card_field(opt, "\n" TEST_LABEL "([[:alnum:]_]+)\n");
    test = sp_path("--test=%s", suite);
    free(suite);
    if (!host)
        must(command(opt->runner, ARGS(bin, "--help"), NULL, NULL, log,
                     timeout), log);
    help = host ? TREE(PROBE_SRC) : log;
    if (!host || !access(help, R_OK)) {
        data = sp_read_file(help, NULL);
        format = strstr(data, "--tsv") ? "--tsv" :
                 strstr(data, "--csv") ? "--csv" : NULL;
        free(data);
    }
    if (host) {
        const char *script = sp_path(
            "set -e; f=$(mktemp /tmp/simdport.XXXXXXXXXX); "
            "trap 'rm -f \"$f\"' EXIT; trap 'exit 1' HUP INT TERM; "
            "cat >\"$f\"; chmod 700 \"$f\"; "
            "ld=/lib/ld-linux-aarch64.so.1; set -- \"$f\" %s --bench %s; "
            "if [ -x \"$ld\" ]; then set -- \"$ld\" \"$@\"; fi; \"$@\"",
            test, format ? format : "");

        ret = run(NULL, ARGS("ssh", host, script), bin, out, log, timeout);
    } else {
        ret = command(opt->runner, ARGS(bin, test, "--bench", format),
                      NULL, out, log, timeout);
    }
    must(ret, log);
    data = sp_read_file(out, NULL);
    if (format) {
        rows = strchr(data, format[2] == 't' ? '\t' : ',') &&
               strchr(data, '\n');
        if (rows)
            fputs(data, stdout);
    } else {
        for (char *s = strtok(data, "\n"); s; s = strtok(NULL, "\n")) {
            char number[2];
            if (sscanf(s, " %*[^: \t]: %1[-" PORT_DIGITS "]", number) == 1) {
                puts(s);
                rows++;
            }
        }
    }
    free(data);
    if (!rows)
        errx(1, "no benchmark results: %s", log);
    return 0;
}

int sp_export(const Options *opt)
{
    const char *files[MAX_FILES + 4] = { neon, init_c, ARM_MAKE };
    const char *subject = sp_path(SUBJECT, opt->filter);
    char *init, *data;

    data = sp_read_file(WORK(PORT_TSV), NULL);
    if (!sp_match(data, "(^|\n)[^\t\n]*\tpass\t[^\n]*\n?$", 0, 0, NULL))
        errx(1, "last round did not pass");
    free(data);
    init = card_field(opt, "\n" INIT_LABEL X86_DIR "([[:alnum:]_]+\\.c)\n");
    sp_make_path(init_c, AARCH64 "/%s", init);
    free(init);
    data = sp_read_file(WORK("paths.txt"), NULL);
    paths(data, files + 3);
    if (export_head(opt, NULL)) {
        must(git(opt, NULL, ARGS("diff", "--quiet", "HEAD"), files),
             "candidate differs from the exported commit");
    } else {
        must(git(opt, NULL, ARGS("add"), files), "git add");
        must(git(opt, NULL, ARGS("commit", "--only", "-m", subject), files),
             "git commit");
    }
    free(data);
    return git(opt, NULL, ARGS("-c", "diff.noprefix=false", "format-patch",
                               "-1", "-o", opt->work), NULL);
}

int sp_clean(const Options *opt)
{
    if ((!access(TREE(".git"), F_OK) &&
         run(opt->source, ARGS("git", "worktree", "remove", "--force",
                  opt->tree), NULL, NULL, NULL, opt->timeout)) ||
        run(opt->source, ARGS("git", "worktree", "prune"), NULL, NULL,
                 NULL, opt->timeout))
        return -1;
    return run(NULL, ARGS("rm", "-rf", "--", opt->work), NULL, NULL, NULL,
                    opt->timeout);
}
