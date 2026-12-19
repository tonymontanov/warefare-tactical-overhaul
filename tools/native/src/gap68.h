#ifndef WTO_GAP68_H
#define WTO_GAP68_H
#define GAP68_BASE 0x1019FCD8u
#define GAP68_SIZE (0x1019FD37u - GAP68_BASE)
#define TRIGGER_BASE 0x10198410u
#define TRIGGER_SIZE (0x10198543u - TRIGGER_BASE)
#define DC_BASE 0x100DC640u
#define WTO_DC_SIZE 31u
typedef struct {
    long long elapsed[3];
    int count[3];
    unsigned mask;
} DcParts;
typedef struct {
    long long elapsed[7];
    unsigned mask, active;
    unsigned raw, actions_plus_one; /* zero means unavailable */
} TriggerParts;
typedef struct {
    long long elapsed[3];
    unsigned mask, invalid;
    long long fd_cycles, dc_cycles;
    unsigned method, table;
    TriggerParts parts;
    DcParts graveyard;
} Gap68;
typedef struct {
    long long total, peak, peak_cycles;
    unsigned count, step;
} CallStats;
typedef struct {
    CallStats fd,dc;
    unsigned method,table;
    TriggerParts parts;
    DcParts graveyard;
} TailStats;
typedef long long (*GapClock)(void);
typedef int (__attribute__((stdcall)) *ThreadCycles)(void *,unsigned long long *);
#ifdef __cplusplus
extern "C" {
#endif
int gap68_prepare(const unsigned char *site, unsigned char *out, Gap68 *data, GapClock clock);
typedef int (*TriggerReadable)(void *,unsigned);
typedef unsigned (__attribute__((fastcall)) *DcQueue)(void *,unsigned);
typedef unsigned (__attribute__((fastcall)) *DcTimers)(void *,unsigned,void *);
typedef struct {
    DcQueue first,second;
    DcTimers timers;
    TriggerReadable readable;
    GapClock clock;
} DcMethods;
int dc_prepare(const unsigned char *,DcMethods *,TriggerReadable,GapClock);
unsigned dc_measure(const DcMethods *,DcParts *,void *,void *);
long long dc_remaining(const DcParts *,long long);
int trigger_prepare(const unsigned char *site, unsigned char *out, TriggerReadable);
void trigger_identity(TriggerParts *,void *,TriggerReadable);
long long trigger_remaining(const TriggerParts *,long long budget);
long long gap68_remaining(const Gap68 *data, long long budget);
void gap68_init_cycles(ThreadCycles query);
long long gap68_cycles(void);
void gap68_record(TailStats *, const Gap68 *, long long budget, long long dc, unsigned step);
#ifdef __cplusplus
}
#endif
#endif
