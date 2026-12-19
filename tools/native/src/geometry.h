#ifndef WTO_GEOMETRY_H
#define WTO_GEOMETRY_H
#define INVERSE_BITS 13u
#define INVERSE_SLOTS (1u << INVERSE_BITS)

#define CLIP_LIMIT 24
typedef struct {
    unsigned count, xyz[CLIP_LIMIT][3];
} ClipPoints;
typedef struct {
    unsigned control, box[16], planes[24], corners[24];
    ClipPoints points;
} ClipEntry;
typedef struct { ClipEntry entries[2]; unsigned next; } ClipSet;

static inline unsigned clip_slot(const unsigned *box)
{
    unsigned h=((box[13]*16777619u^box[14])*16777619u^box[15])*2654435761u;
    return h>>21;
}

typedef struct {
    unsigned input[16], output[16], control;
} InverseEntry;

/* The hash picks a candidate only. Always compare the entire input. */
static inline unsigned inverse_slot(const unsigned *p)
{
    unsigned h=p[0]^p[5]^p[10];
    h=(h*16777619u)^p[12];
    h=(h*16777619u)^p[13];
    h=(h*16777619u)^p[14];
    return (h*2654435761u) >> (32u - INVERSE_BITS);
}

#ifdef __cplusplus
extern "C" {
#endif
#ifdef WTO_CPP
typedef void (__attribute__((fastcall)) *InverseCallback)(unsigned *);
typedef unsigned long (__attribute__((stdcall)) *InverseThread)(void);
typedef struct {
    InverseEntry **table;
    InverseCallback *original, validate;
    InverseThread thread;
    unsigned owner;
    const volatile long *sampling;
    const int *failed;
} InverseContext;
void inverse_configure(const InverseContext *);
void __attribute__((fastcall)) inverse_dispatch(unsigned *);
const unsigned *pack_indices(const unsigned *, unsigned **, unsigned, unsigned);
ClipEntry *clip_probe(ClipSet *, unsigned, const unsigned *, const char *, ClipSet **);
InverseEntry *inverse_probe(InverseEntry *, unsigned *, unsigned, int);
int same_frustum_sse2(const unsigned *, const unsigned *, const char *);
void inverse_store(InverseEntry *, const unsigned *, unsigned);
void inverse_store_sse2(InverseEntry *, const unsigned *, unsigned);
int same_frustum(const unsigned *, const unsigned *, const char *);
#endif
#ifdef __cplusplus
}
#endif
#ifndef __cplusplus
#include "clip_store.h"
#endif
#include "shadow_edges.h"
#include "walk_filter.h"
#endif
