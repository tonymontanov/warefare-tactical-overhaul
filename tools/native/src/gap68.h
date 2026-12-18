#ifndef WTO_GAP68_H
#define WTO_GAP68_H
#define GAP68_BASE 0x1019FCD8u
#define GAP68_SIZE (0x1019FD37u - GAP68_BASE)
typedef struct {
    long long elapsed[3];
    unsigned mask, invalid;
} Gap68;
typedef long long (*GapClock)(void);
#ifdef __cplusplus
extern "C" {
#endif
int gap68_prepare(const unsigned char *site, unsigned char *out, Gap68 *data, GapClock clock);
long long gap68_remaining(const Gap68 *data, long long budget);
#ifdef __cplusplus
}
#endif
#endif
