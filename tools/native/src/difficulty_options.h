/* MainOptions passes the selected row to the UI but stores a two-value
   difficulty in GameOptions. Keep the third row out of engine data. */
#ifndef WTO_DIFFICULTY_OPTIONS_H
#define WTO_DIFFICULTY_OPTIONS_H
#ifdef __cplusplus
extern "C" {
#endif
int wto_difficulty_row(int slot, char profile, int light_default);
char wto_difficulty_choice(int row, int slot);
#ifdef __cplusplus
}
#endif

#if defined(__cplusplus) || !defined(WTO_CPP)
int wto_difficulty_row(int slot, char profile, int light_default)
{
    if (slot == 1) return 2;
    return profile == 'L' || (!profile && light_default) ? 0 : 1;
}

char wto_difficulty_choice(int row, int slot)
{
    if (slot != 0) return 0;
    return row == 0 ? 'L' : row == 1 ? 'N' : 0;
}
#endif
#endif
