#include "../native/src/difficulty_options.h"

extern "C" int options_show(int slot, int rows);
extern "C" int options_apply(int row);
extern "C" int options_factor(char choice);

// The C harness provides a temporary profile with Normal selected.
extern "C" int check_options()
{
    if (wto_difficulty_row(0, 0, 0) != 1 || wto_difficulty_row(0, 0, 1) != 0)
        return 0;
    if (options_show(0, 3) != 1 || options_apply(0) != 0 || !options_factor('L'))
        return 0;
    if (options_show(0, 3) != 0 || options_apply(2) != 1 || !options_factor('L'))
        return 0;
    if (options_show(1, 3) != 2 || options_apply(1) != 0 || !options_factor('N'))
        return 0;
    // A partial hook installation must leave the original two rows intact.
    return options_show(0, 2) == 0 && options_apply(0) == 0 && options_factor('N');
}
