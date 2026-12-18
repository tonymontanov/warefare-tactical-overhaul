#include "shadow_edges.h"

// Only copy words after all eight x87 results have been written.
void shadow_repeat_points(unsigned *out)
{
    static_assert(sizeof(unsigned) == 4);
    auto copy = [out](unsigned to, unsigned from) {
        __builtin_memcpy(out + 3 * to, out + 3 * from, 12);
    };
    copy(2, 0);   copy(4, 0);
    copy(7, 1);   copy(13, 1);
    copy(9, 3);   copy(19, 3);
    copy(15, 5);  copy(21, 5);
    copy(8, 6);   copy(10, 6);
    copy(17, 11); copy(23, 11);
    copy(14, 12); copy(16, 12);
    copy(20, 18); copy(22, 18);
}
