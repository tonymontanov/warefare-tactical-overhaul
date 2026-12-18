#include "heal_percent.h"

// Scan only complete four-byte blocks in the already verified STLport range.
// A zero byte in the XOR result marks a possible 'x'. Check exact positions
// in order so that malformed first tags still suppress later tags.
extern "C" int heal_tag_cpp(const char *text, unsigned length)
{
    unsigned i = 2;
    constexpr char prefix[] = "scripts/species/humans.txt#";
    static_assert(sizeof(prefix)==28 && sizeof(unsigned)==4);
    if (length >= sizeof(prefix)-1) {
        unsigned diff=0;
        // Overlap the last word so no load goes past the 27-byte prefix.
        for (unsigned j=0; j<28; j+=4) {
            unsigned a,b,off=j==24 ? 23 : j;
            __builtin_memcpy(&a,text+off,4);
            __builtin_memcpy(&b,prefix+off,4);
            diff |= a^b;
        }
        if (!diff) i += sizeof(prefix)-1;
    }
    while (i < length) {
        if (length - i >= 4) {
            unsigned word;
            __builtin_memcpy(&word, text + i, 4);
            word ^= 0x78787878u;
            if (!((word - 0x01010101u) & ~word & 0x80808080u)) {
                i += 4;
                continue;
            }
        }
        if (text[i] != 'x' || text[i-1] != '_' || text[i-2] != '_') {
            ++i;
            continue;
        }
        for (unsigned j = 0; j < i; ++j) if (!text[j]) return 0;
        unsigned value = 0;
        for (++i; i < length && text[i] >= '0' && text[i] <= '9'; ++i) {
            // Unusually large numeric tags retain the original atoi semantics.
            if (value > 1000) return -1;
            value = value * 10 + unsigned(text[i] - '0');
        }
        return value <= 1000 ? int(value) : 0;
    }
    return 0;
}
