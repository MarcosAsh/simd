#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef void Kernel(uint8_t *, ptrdiff_t);

#define PAIR(width, ref, neon) extern Kernel ref, neon;
#include "pairs.def"
#undef PAIR

static const struct {
    unsigned width;
    const char *name;
    Kernel *fn;
} functions[] = {
#define PAIR(width, ref, neon) {width, #ref, ref}, {width, #neon, neon},
#include "pairs.def"
#undef PAIR
};

void unexpected_ffmpeg_call(void)
{
    abort();
}

static ptrdiff_t number(const char *s)
{
    char *end;
    errno = 0;
    long value = strtol(s, &end, 10);
    if (errno || !*s || *end) {
        fprintf(stderr, "invalid integer: %s\n", s);
        exit(2);
    }
    return value;
}

static int read_sample(uint16_t *out)
{
    char word[6];
    int ret = scanf("%5s", word);
    if (ret == EOF && feof(stdin))
        return 0;
    if (ret != 1 || strlen(word) > 4 ||
        strspn(word, "0123456789abcdefABCDEF") != strlen(word)) {
        fputs("invalid hex input\n", stderr);
        exit(2);
    }
    *out = (uint16_t)strtoul(word, NULL, 16);
    return 1;
}

int main(int argc, char **argv)
{
    if (argc != 5) {
        fputs("usage: harness SYM STRIDE OFF SIZE\n", stderr);
        return 2;
    }
    size_t i = 0;
    while (i < sizeof(functions) / sizeof(*functions) &&
           strcmp(functions[i].name, argv[1]))
        i++;
    if (i == sizeof(functions) / sizeof(*functions)) {
        fprintf(stderr, "unknown function: %s\n", argv[1]);
        return 2;
    }
    ptrdiff_t stride = number(argv[2]), off = number(argv[3]), size = number(argv[4]);
    unsigned w = functions[i].width;
    int left = strstr(argv[1], "plane") || strstr(argv[1], "hor") ||
               (strstr(argv[1], "_dc_") && !strstr(argv[1], "top_dc"));
    int top = !strstr(argv[1], "hor");
    int corner = strstr(argv[1], "plane") != NULL;
    if ((stride | off | size) & 1 || size <= 0 || off < 0 || off >= size)
        return 2;
    for (int y = -top; y < (int)w; y++) {
        __int128 row = off + (__int128)y * stride;
        if (row - 2 * (y < 0 ? corner : left) < 0 || row + 2 * w > size) {
            fputs("kernel footprint outside buffer\n", stderr);
            return 2;
        }
    }
    uint16_t *buf = malloc(size);
    if (!buf)
        return 2;
    while (read_sample(buf)) {
        for (ptrdiff_t j = 1; j < size / 2; j++) {
            if (!read_sample(buf + j)) {
                fputs("incomplete buffer\n", stderr);
                return 2;
            }
        }
        functions[i].fn((uint8_t *)buf + off, stride);
        for (ptrdiff_t j = 0; j < size / 2; j++)
            printf("%04x%c", (unsigned)buf[j], j + 1 == size / 2 ? '\n' : ' ');
    }
    free(buf);
    return fflush(stdout) == 0 ? 0 : 2;
}
