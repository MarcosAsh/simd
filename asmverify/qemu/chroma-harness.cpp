#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

using Kernel = void(uint8_t *, const uint8_t *, ptrdiff_t, int, int, int);
#define PAIR(width, ref, neon) extern "C" Kernel ref, neon;
#include "chroma.def"
#undef PAIR

static const struct {
    const char *name;
    Kernel *fn;
} kernels[] = {
#define PAIR(width, ref, neon) {#ref, ref}, {#neon, neon},
#include "chroma.def"
#undef PAIR
};

extern "C" void unexpected_ffmpeg_call() {
    std::abort();
}

static long number(const char *s) {
    long value;
    auto end = s + std::strlen(s);
    auto result = std::from_chars(s, end, value);
    if (result.ec != std::errc{} || result.ptr != end)
        std::exit(2);
    return value;
}

static bool byte(uint8_t &out) {
    char word[4];
    if (std::scanf("%3s", word) != 1)
        return false;
    unsigned value;
    auto end = word + std::strlen(word);
    auto result = std::from_chars(word, end, value, 16);
    if (result.ec != std::errc{} || result.ptr != end || value > 255) {
        std::fprintf(stderr, "invalid hex byte: %s\n", word);
        std::exit(2);
    }
    out = value;
    return true;
}

int main(int argc, char **argv) {
    if (argc != 10) {
        std::fputs("usage: chroma-harness SYMBOL STRIDE H X Y DSTSIZE SRCSIZE DSTOFF SRCOFF\n", stderr);
        return 2;
    }
    long stride = number(argv[2]), h = number(argv[3]), x = number(argv[4]), y = number(argv[5]);
    long dstSize = number(argv[6]), srcSize = number(argv[7]);
    long dstOff = number(argv[8]), srcOff = number(argv[9]);
    if (dstOff < 0 || dstOff >= dstSize || srcOff < 0 || srcOff >= srcSize)
        return 2;
    for (const auto &kernel : kernels) {
        if (std::strcmp(kernel.name, argv[1]) != 0)
            continue;
        std::vector<uint8_t> dst(dstSize), src(srcSize);
        bool seen = false;
        while (byte(dst[0])) {
            seen = true;
            for (size_t i = 1; i < dst.size(); i++)
                if (!byte(dst[i])) return 2;
            for (uint8_t &s : src)
                if (!byte(s)) return 2;
            kernel.fn(dst.data() + dstOff, src.data() + srcOff, stride, h, x, y);
            for (size_t i = 0; i < dst.size(); i++)
                std::printf("%02x%c", dst[i], i + 1 == dst.size() ? '\n' : ' ');
        }
        return seen && std::feof(stdin) && !std::ferror(stdin) && !std::fflush(stdout) ? 0 : 2;
    }
    std::fprintf(stderr, "unknown chroma function: %s\n", argv[1]);
    return 2;
}
