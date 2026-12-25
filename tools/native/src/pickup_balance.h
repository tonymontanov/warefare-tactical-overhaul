#ifndef WTO_PICKUP_BALANCE_H
#define WTO_PICKUP_BALANCE_H

typedef struct { void *key; int count; } PickupPair;
enum { PICKUP_MAX_KEYS = 8 };
typedef struct {
    void *key;
    int capacity, stock, users;
} PickupChange;
typedef struct {
    char *carrier;
    int size;
    PickupChange changes[PICKUP_MAX_KEYS];
} PickupTransfer;
typedef struct {
    int (*readable)(const void *, unsigned);
    int (*rows)(void *, int, unsigned, char **);
    char *(*depot)(char *);
    void (*log)(const char *, ...);
} PickupAccess;

#ifdef __cplusplus
extern "C" {
#endif
int pickup_prepare(const PickupAccess *, char *, void *);
void pickup_plan(const PickupAccess *, PickupTransfer *, char *, void *, int);
void pickup_commit(const PickupAccess *, const PickupTransfer *, int);
#ifdef __cplusplus
}
#endif
#endif
