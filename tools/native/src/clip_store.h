#ifndef WTO_CLIP_STORE_H
#define WTO_CLIP_STORE_H

/* Only the wrapper knows when the point list is complete. A rejected
 * list must not advance replacement or touch any bytes in either slot. */
#if defined(WTO_CPP) && !defined(__cplusplus)
int clip_store(ClipSet *, unsigned, const unsigned *, const char *, const ClipPoints *);
#else
#ifdef __cplusplus
#define WTO_CLIP_COPY __builtin_memcpy
extern "C"
#else
#define WTO_CLIP_COPY memcpy
static
#endif
int clip_store(ClipSet *set, unsigned cw, const unsigned *box,
               const char *view, const ClipPoints *points)
{
    ClipEntry *entry;
    if (points->count > CLIP_LIMIT) return 0;
    entry = &set->entries[set->next];
    set->next ^= 1;
    WTO_CLIP_COPY(entry->box, box, sizeof entry->box);
    WTO_CLIP_COPY(entry->planes, view, sizeof entry->planes);
    WTO_CLIP_COPY(entry->corners, view + 0x78, sizeof entry->corners);
    entry->points.count = points->count;
    WTO_CLIP_COPY(entry->points.xyz, points->xyz, points->count * sizeof points->xyz[0]);
    entry->control = cw;
    return 1;
}
#undef WTO_CLIP_COPY
#endif
#endif
