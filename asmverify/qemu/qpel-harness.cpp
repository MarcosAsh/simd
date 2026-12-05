#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

using Kernel = void(uint8_t *, const uint8_t *, ptrdiff_t);
#define PAIR(width, ref, neon) extern "C" Kernel ref, neon;
#include "qpel.def"
#undef PAIR

extern "C" void ff_h264qpel_init_aarch64() { std::abort(); }

static const struct {
    unsigned width;
    const char *name;
    Kernel *fn;
} kernels[] = {
#define PAIR(width, ref, neon) {width, #ref, ref}, {width, #neon, neon},
#include "qpel.def"
#undef PAIR
};

static bool sample(uint8_t &out) {
    char word[4];
    unsigned value;
    if (std::scanf("%3s", word) != 1)
        return false;
    auto end = word + std::strlen(word);
    auto result = std::from_chars(word, end, value, 16);
    if (end - word > 2 || result.ec != std::errc{} || result.ptr != end) {
        std::fprintf(stderr, "invalid hex sample: %s\n", word);
        std::exit(2);
    }
    out = value;
    return true;
}

int main(int argc, char **argv) {
    if (argc != 3) {
        std::fputs("usage: qpel-harness SYMBOL STRIDE\n", stderr);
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
        unsigned pitch = stride < 0 ? -stride : stride;
        if (pitch < w + 8 || pitch > 4096)
            return 2;
        std::vector<uint8_t> buf((2 * w + 5) * pitch);
        // a negative stride walks up from the bottom rows
        size_t dst = stride < 0 ? (w - 1) * pitch : 0;
        size_t src = w * pitch + (stride < 0 ? w + 2 : 2) * pitch + 2;
        bool seen = false;
        while (sample(buf[0])) {
            seen = true;
            for (size_t i = 1; i < buf.size(); i++)
                if (!sample(buf[i])) return 2;
            kernel.fn(buf.data() + dst, buf.data() + src, stride);
            for (size_t i = 0; i < w * pitch; i++)
                std::printf("%02x%c", buf[i], i + 1 == w * pitch ? '\n' : ' ');
        }
        return seen && std::feof(stdin) && !std::ferror(stdin) && !std::fflush(stdout) ? 0 : 2;
    }
    std::fprintf(stderr, "unknown qpel function: %s\n", argv[1]);
    return 2;
}
