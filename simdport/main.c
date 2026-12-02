#define _GNU_SOURCE
#include <err.h>
#include <errno.h>
#include <signal.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "simdport.h"

char *sp_make_path(char *buf, const char *fmt, ...)
{
    va_list ap;
    int n;
    va_start(ap, fmt);
    n = vsnprintf(buf, PATH_MAX, fmt, ap);
    va_end(ap);
    if (n < 0 || n >= PATH_MAX)
        errx(1, "path too long");
    return buf;
}

const char *sp_env(const char *key, const char *def)
{
    const char *s = getenv(key);
    return s && *s ? s : def;
}

FILE *sp_fopen(const char *file, const char *mode)
{
    FILE *f = fopen(file, mode);
    if (!f)
        err(1, "%s", file);
    return f;
}

void sp_fclose(FILE *f)
{
    if (ferror(f) || fclose(f))
        err(1, "stream");
}

char *sp_read_file(const char *file, size_t *size)
{
    FILE *f = sp_fopen(file, "rb");
    struct stat st;
    char *s;
    if (fstat(fileno(f), &st) || !(s = malloc(st.st_size + 1)) ||
        fread(s, 1, st.st_size, f) != (size_t)st.st_size)
        err(1, "%s", file);
    sp_fclose(f);
    if (size)
        *size = st.st_size;
    s[st.st_size] = 0;
    return s;
}

void sp_write_file(const char *file, const char *buf, size_t len)
{
    char *tmp = sp_path("%s.XXXXXX", file);
    struct stat st;
    int fd, mode = 0644;
    if (!stat(file, &st))
        mode = st.st_mode & 07777;
    else if (errno != ENOENT)
        err(1, "%s", file);
    if ((fd = mkstemp(tmp)) < 0)
        err(1, "%s", tmp);
    if (write(fd, buf, len) != (ssize_t)len || fchmod(fd, mode) ||
        close(fd) || rename(tmp, file)) {
        unlink(tmp);
        err(1, "%s", file);
    }
}

int sp_match(const char *s, const char *pattern, int flags,
             size_t n, regmatch_t *m)
{
    regex_t re;
    int ret;
    if (regcomp(&re, pattern, REG_EXTENDED | flags))
        errx(1, "invalid pattern");
    ret = regexec(&re, s, n, m, 0);
    regfree(&re);
    if (ret && ret != REG_NOMATCH)
        errx(1, "regex match failed");
    return !ret;
}

static int positive(const char *s)
{
    char *end;
    long n;
    errno = 0;
    n = strtol(s, &end, 10);
    if (errno || *end || n <= 0 || n > INT_MAX)
        errx(1, "invalid number: %s", s);
    return n;
}

int main(int argc, char **argv)
{
    static const struct {
        const char *name;
        int (*run)(const Options *opt);
    } cmds[] = {
        { "scan", sp_scan }, { "card", sp_card }, { "gen", sp_generate },
        { "bench", sp_bench }, { "export", sp_export }, { "clean", sp_clean },
        { NULL, NULL }
    };
    static Options opt = { .timeout = 600, .check = 60 };
    const char *dir = sp_path("%s/dev/ffmpeg", sp_env("HOME", ""));
    const char *limit = sp_env("SIMDPORT_TIMEOUT", NULL), *args[2];
    int (*job)(const Options *);
    int n = 0, cmd;

    signal(SIGCHLD, SIG_DFL);
    for (int i = 1; i < argc; i++) {
        char *s = argv[i];
        if (*s != '-' && n < 2)
            args[n++] = s;
        else if (!strcmp(s, "-f") && argv[i + 1])
            dir = argv[++i];
        else if (!strcmp(s, "-n") && !opt.rounds && argv[i + 1])
            opt.rounds = positive(argv[++i]);
        else if (!strcmp(s, "-H") && !opt.host && argv[i + 1])
            opt.host = argv[++i];
        else
            goto usage;
    }
    for (cmd = 0; n && cmds[cmd].name && strcmp(args[0], cmds[cmd].name); cmd++)
        continue;
    job = cmds[cmd].run;
    if (!job || n != (cmd ? 2 : 1) ||
        (opt.rounds && job != sp_generate) || (opt.host && job != sp_bench))
        goto usage;
    opt.runner = sp_env("SIMDPORT_RUN", "qemu-aarch64 -cpu cortex-a53");
    opt.cross = sp_env("SIMDPORT_CROSS", "aarch64-unknown-linux-gnu-");
    if (limit)
        opt.timeout = opt.check = positive(limit);
    if (!opt.rounds)
        opt.rounds = 5;
    if (job != sp_bench && job != sp_export && !realpath(dir, opt.source))
        err(1, "%s", dir);
    if (!cmd)
        return sp_scan(&opt) != 0;
    opt.name = args[1];
    opt.filter = !strncmp(opt.name, "vf_", 3) || !strncmp(opt.name, "af_", 3)
               ? opt.name + 3 : opt.name;
    if (!*opt.name || opt.name[strspn(opt.name, PORT_LOWER PORT_DIGITS "_")])
        goto usage;
    sp_prepare_work(&opt, job == sp_card || job == sp_generate);
    return job(&opt) != 0;
usage:
    errx(1, "usage: simdport [-f dir] scan|card|gen|bench|export|clean "
         "[name] [-n rounds] [-H host]");
}
