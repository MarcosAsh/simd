#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

using Kernel = void(uint8_t *, int16_t *, ptrdiff_t);
#define PAIR(width, ref, neon) extern "C" Kernel ref, neon;
#include "idct.def"
#undef PAIR

static const struct {
    unsigned width;
    const char *name;
    Kernel *fn;
} kernels[] = {
#define PAIR(width, ref, neon) {width, #ref, ref}, {width, #neon, neon},
#include "idct.def"
#undef PAIR
};

static bool sample(unsigned max, unsigned &value) {
    char word[6];
    if (std::scanf("%5s", word) != 1)
        return false;
    auto end = word + std::strlen(word);
    auto result = std::from_chars(word, end, value, 16);
    if (end - word > 4 || result.ec != std::errc{} || result.ptr != end || value > max) {
        std::fprintf(stderr, "invalid hex sample: %s\n", word);
        std::exit(2);
    }
    return true;
}

int main(int argc, char **argv) {
    if (argc != 3) {
        std::fputs("usage: idct-harness SYMBOL STRIDE\n", stderr);
        return 2;
    }
    int stride;
    auto end = argv[2] + std::strlen(argv[2]);
    auto result = std::from_chars(argv[2], end, stride);
    if (result.ec != std::errc{} || result.ptr != end)
        return 2;
    for (const auto &kernel : kernels) {
        if (std::strcmp(kernel.name, argv[1]) != 0)
            continue;
        unsigned w = kernel.width;
        unsigned pitch = stride < 0 ? -unsigned(stride) : stride;
        if (pitch < w || pitch > UINT32_MAX / w)
            return 2;
        std::vector<uint8_t> dst(w * pitch);
        // A negative stride points at the last row.
        uint8_t *row = dst.data() + (stride < 0 ? (w - 1) * pitch : 0);
        std::vector<int16_t> block(w * w);
        unsigned value;
        bool seen = false;
        while (sample(255, value)) {
            seen = true;
            dst[0] = value;
            for (size_t i = 1; i < dst.size(); i++) {
                if (!sample(255, value)) return 2;
                dst[i] = value;
            }
            for (int16_t &c : block) {
                if (!sample(65535, value)) return 2;
                c = int(value) - (value >= 32768 ? 65536 : 0);
            }
            kernel.fn(row, block.data(), stride);
            for (unsigned pixel : dst)
                std::printf("%02x ", pixel);
            for (size_t i = 0; i < block.size(); i++)
                std::printf("%04x%c", unsigned(uint16_t(block[i])), i + 1 == block.size() ? '\n' : ' ');
        }
        return seen && std::feof(stdin) && !std::ferror(stdin) && !std::fflush(stdout) ? 0 : 2;
    }
    std::fprintf(stderr, "unknown IDCT function: %s\n", argv[1]);
    return 2;
}
