#ifndef WTO_GEOMETRY_H
#define WTO_GEOMETRY_H
#define INVERSE_SLOTS 4096u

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
    return (h*2654435761u) >> 20;
}

#ifdef __cplusplus
extern "C" {
#endif
#ifdef WTO_CPP
const unsigned *pack_indices(const unsigned *, unsigned **, unsigned, unsigned);
InverseEntry *inverse_probe(InverseEntry *, unsigned *, unsigned, int);
int same_frustum_sse2(const unsigned *, const unsigned *, const char *);
void inverse_store(InverseEntry *, const unsigned *, unsigned);
int same_frustum(const unsigned *, const unsigned *, const char *);
#endif
#ifdef __cplusplus
}
#endif
#endif
