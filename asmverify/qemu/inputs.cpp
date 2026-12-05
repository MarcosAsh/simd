#include <charconv>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>

static unsigned number(const char *s) {
    unsigned value;
    auto end = s + std::strlen(s);
    auto result = std::from_chars(s, end, value);
    if (result.ec != std::errc{} || result.ptr != end)
        std::exit(2);
    return value;
}

int main(int argc, char **argv) {
    if (argc != 5) {
        std::fputs("usage: inputs SIZE BITS N SEED\n", stderr);
        return 2;
    }
    unsigned size = number(argv[1]), bits = number(argv[2]), count = number(argv[3]);
    if (!size || size % 2 || bits == 0 || bits > 16)
        return 2;
    std::mt19937 rng(number(argv[4]));
    unsigned max = (1u << bits) - 1;
    for (uint64_t i = 0; i < 3 + uint64_t(count); i++) {
        for (unsigned j = 0; j < size / 2; j++) {
            unsigned value;
            switch (i) {
            case 0: value = 0; break;
            case 1: value = max; break;
            case 2: value = (j & 1) * max; break;
            default: value = rng() & max; break;
            }
            std::printf("%04x%c", value, j + 1 == size / 2 ? '\n' : ' ');
        }
    }
    return std::fflush(stdout) == 0 ? 0 : 2;
}
