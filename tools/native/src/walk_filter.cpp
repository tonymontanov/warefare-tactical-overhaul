#include "walk_filter.h"

// World2 x86 layout, read only. The compiler folds the fixed-size copies
// into unaligned loads without imposing C++ types on engine objects.
namespace {
static_assert(sizeof(unsigned) == 4 && sizeof(void *) == 4);
inline unsigned walk_word(const void *base, unsigned offset)
{
    unsigned value;
    __builtin_memcpy(&value, static_cast<const char *>(base) + offset, sizeof value);
    return value;
}
}

int walk_filter_cpp(const void *obj, const void *ray, unsigned world, unsigned logic)
{
    const unsigned vt = walk_word(obj, 0);
    if (vt != world + 0xC9760 && vt != world + 0xC9CC0) return 0;
    const auto *fields = reinterpret_cast<const void *>(walk_word(ray, 0x18));
    if (!fields) return 0;
    const unsigned filter = walk_word(fields, 0);
    const bool extended = filter == logic + 0x31D9E4;
    if (!extended && filter != logic + 0x31D9D8) return 0;
    const auto *methods = reinterpret_cast<const void *>(vt);
    if (walk_word(methods, 0xA4) != world + 0x17130 ||
        walk_word(methods, 0x94) != world + 0x15320 ||
        (walk_word(obj, 0x168) & 0x20)) return 0;
    const unsigned id = walk_word(obj, 0x198);
    if (!id || (id != walk_word(fields, 8) && id != walk_word(fields, 16) &&
                (!extended || id != walk_word(fields, 20)))) return 0;
    const auto *part = reinterpret_cast<const void *>(walk_word(obj, 0x24));
    if (!part || walk_word(part, 12) || walk_word(part, 0) != world + 0xCAAB8) return 0;
    return walk_word(reinterpret_cast<const void *>(world + 0xCAAB8), 32) == world + 0x1D620 &&
           walk_word(reinterpret_cast<const void *>(filter), 0) == logic + (extended ? 0xE1B60 : 0xE1A60);
}
