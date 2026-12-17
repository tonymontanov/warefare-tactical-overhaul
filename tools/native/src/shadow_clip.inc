/* World2 +3DC60. Only cache the ordered stream of points passed to
 * +3DBD0, never the projected coordinates or the accumulated bounds.
 * +3DBD0 still runs on the current state, including on every cache hit. */
#include "geometry.h"
#ifndef WTO_CPP
static int same_frustum(const unsigned *planes,const unsigned *corners,const char *view)
{
    return !memcmp(planes,view,96) && !memcmp(corners,view+0x78,96);
}
#endif
#define CLIP_LIMIT 24
typedef struct {
    unsigned count, xyz[CLIP_LIMIT][3];
} ClipPoints;
typedef struct {
    unsigned control, box[16], planes[24], corners[24];
    ClipPoints points;
} ClipEntry;
typedef struct { ClipEntry entries[2]; unsigned next; } ClipSet;
static ClipSet clip_table[2048];
static Prep1 clip_emit;
static DWORD clip_owner;
static int clip_failed;
#ifdef WTO_CPP
static int clip_sse2;
#endif
static int clip_view_equal(const unsigned *planes,const unsigned *corners,const char *view)
{
#ifdef WTO_CPP
    if (clip_sse2) return same_frustum_sse2(planes,corners,view);
#endif
    return same_frustum(planes,corners,view);
}
/* Compare the first large box's frustum once per shadow pass. A changing
 * frustum bypasses storage for this pass only. Every actual hit still
 * requires clip_same, even if the frustum changes within a pass. */
static int clip_first, clip_moving;
static unsigned clip_planes[24], clip_corners[24];
static ClipPoints *clip_record;
static void *clip_context;
static unsigned inverse_control(void);

static unsigned __attribute__((fastcall)) clip_point(void *self,int unused,void *point)
{
    if (GetCurrentThreadId()==clip_owner && self==clip_context && clip_record) {
        unsigned n=clip_record->count;
        if (n<CLIP_LIMIT) memcpy(clip_record->xyz[n],point,12);
        if (n<=CLIP_LIMIT) ++clip_record->count;
    }
    return clip_emit(self,0,point);
}

static int clip_same(const ClipEntry *entry,unsigned control,const unsigned *box,const char *view)
{
    return entry->control==control && !memcmp(entry->box,box,64) &&
           clip_view_equal(entry->planes,entry->corners,view);
}

static unsigned clip_box(void *self,unsigned *box,unsigned flag,int sample)
{
    unsigned h,cw,result,i;
    const char *view=(const char *)self+0x288;
    ClipSet *set;
    ClipEntry *entry=NULL;
    ClipPoints current;
    Prep2 original=(Prep2)prep_fn[0];
    if (GetCurrentThreadId()!=clip_owner || clip_failed || box_failed || clip_context)
        return original(self,0,box,flag);
    if (clip_first) {
        clip_first=0;
        clip_moving=!clip_view_equal(clip_planes,clip_corners,view);
        if (clip_moving) {
            memcpy(clip_planes,view,96);
            memcpy(clip_corners,view+0x78,96);
        }
    }
    if (clip_moving) {
        if (sample) ++prep.bypassed;
        return original(self,0,box,flag);
    }
    cw=inverse_control();
    if ((cw&63)!=63) return original(self,0,box,flag);
    h=((box[13]*16777619u^box[14])*16777619u^box[15])*2654435761u;
    set=&clip_table[h>>21];
    for (i=0;i<2;++i) {
        if (clip_same(&set->entries[i],cw,box,view)) {
            entry=&set->entries[i];
            break;
        }
    }
    if (entry && !sample) {
        unsigned n=entry->points.count;
        clip_context=self;
        for (i=0;i<n;++i) clip_emit(self,0,entry->points.xyz[i]);
        clip_context=NULL;
        return 0; /* +484E1 discards the return value. */
    }
    current.count=0;
    clip_context=self;
    clip_record=&current;
    result=original(self,0,box,flag);
    clip_record=NULL;
    clip_context=NULL;
    if (entry) {
        ++prep.matches;
        if (current.count!=entry->points.count ||
            memcmp(current.xyz,entry->points.xyz,current.count*12)) {
            clip_failed=1;
            wto_logf("perf: shadow clip mismatch, cache disabled");
        } else prep.emitted+=current.count;
    } else if (current.count<=CLIP_LIMIT) {
        entry=&set->entries[set->next];
        set->next^=1;
        memcpy(entry->box,box,64);
        memcpy(entry->planes,view,96);
        memcpy(entry->corners,view+0x78,96);
        entry->points.count=current.count;
        memcpy(entry->points.xyz,current.xyz,current.count*12);
        entry->control=cw;
    } else if (sample) ++prep.overflow;
    return result;
}

/* The four sites are the only externally visible output of the large-box
 * branch. The small-box and flag paths are outside these call sites. */
static int clip_attach(char *base)
{
    static const unsigned calls[]={0x3E025,0x3E5BC,0x3E600,0x3E636,0x484DC};
    unsigned i,delta;
    DWORD a,b;
    char *start=base+calls[0], *site=base+calls[4];
    int measured=prep_fn[0]!=NULL;
    if (clip_emit || !readable(start,0x616) || !readable(site,5)) return 0;
    for (i=0;i<5;++i) {
        unsigned expected=i<4 ? (unsigned)(base+0x3DBD0) :
            (measured ? (unsigned)prep_box : (unsigned)(base+0x3DC60));
        memcpy(&delta,base+calls[i]+1,4);
        if ((unsigned char)base[calls[i]]!=0xE8 || (unsigned)(base+calls[i]+5)+delta!=expected) return 0;
    }
    if (!VirtualProtect(start,0x616,PAGE_EXECUTE_READWRITE,&a)) return 0;
    if (!measured && !VirtualProtect(site,5,PAGE_EXECUTE_READWRITE,&b)) {
        VirtualProtect(start,0x616,a,&a);
        return 0;
    }
#ifdef WTO_CPP
    clip_sse2=IsProcessorFeaturePresent(PF_XMMI64_INSTRUCTIONS_AVAILABLE);
#endif
    clip_owner=GetCurrentThreadId();
    clip_emit=(Prep1)(base+0x3DBD0);
    for (i=0;i<4;++i) {
        delta=(unsigned)clip_point-(unsigned)(base+calls[i]+5);
        memcpy(base+calls[i]+1,&delta,4);
    }
    if (!measured) {
        prep_fn[0]=base+0x3DC60;
        delta=(unsigned)prep_box-(unsigned)(site+5);
        memcpy(site+1,&delta,4);
        VirtualProtect(site,5,b,&b);
        FlushInstructionCache(GetCurrentProcess(),site,5);
    }
    VirtualProtect(start,0x616,a,&a);
    FlushInstructionCache(GetCurrentProcess(),start,0x616);
    return 1;
}
