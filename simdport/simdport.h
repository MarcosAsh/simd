#ifndef SIMDPORT_H
#define SIMDPORT_H

#include <limits.h>
#include <regex.h>
#include <stdio.h>

#define FILTERDIR "libavfilter"
#define AARCH64   FILTERDIR "/aarch64"
#define X86_DIR   FILTERDIR "/x86/"
#define PORT_CARD "card.txt"
#define INIT_LABEL "x86_init: "
#define TEST_LABEL "test: "
#define MAX_FILES 32
#define MAX_SYMS  16

#define PORT_LOWER "abcdefghijklmnopqrstuvwxyz"
#define PORT_DIGITS "0123456789"
#define PORT_IDENT PORT_LOWER "ABCDEFGHIJKLMNOPQRSTUVWXYZ" PORT_DIGITS "_"

typedef struct Options {
    char source[PATH_MAX], work[PATH_MAX], tree[PATH_MAX], build[PATH_MAX];
    const char *name, *filter, *host, *cwd, *runner, *cross;
    int rounds, timeout, check;
} Options;

typedef struct Card {
    char init[PATH_MAX], suite[128];
    char files[MAX_FILES][PATH_MAX];
    char cfg[MAX_SYMS][128];
    char patch_files[MAX_FILES];
    int nb_files, nb_cfg, nb_hooks;
} Card;

char *sp_make_path(char *buf, const char *fmt, ...);
#define sp_path(...) sp_make_path((char[PATH_MAX]){ 0 }, __VA_ARGS__)
const char *sp_env(const char *key, const char *def);
FILE *sp_fopen(const char *file, const char *mode);
void sp_fclose(FILE *f);
char *sp_read_file(const char *file, size_t *size);
void sp_write_file(const char *file, const char *buf, size_t len);
int sp_match(const char *s, const char *pattern, int flags,
             size_t n, regmatch_t *m);

int sp_scan(const Options *opt);
int sp_card(const Options *opt);
const Card *sp_collect_card(const Options *opt, int print);
void sp_patch_refs(const char *tree, FILE *paths);

void sp_prepare_work(Options *opt, int need_tree);
int sp_generate(const Options *opt);
int sp_bench(const Options *opt);
int sp_export(const Options *opt);
int sp_clean(const Options *opt);

#endif
