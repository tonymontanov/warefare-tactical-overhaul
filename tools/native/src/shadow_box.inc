/* World2 +3DC60. A large box is expanded to 12 edges. Each corner
 * occurs three times; keep the engine's exact x87 calculation and order
 * of the resulting 24 points. No data lives beyond this invocation. */
#include "shadow_edges.h"
typedef unsigned (__attribute__((fastcall)) *CornerFn)(void *,int,unsigned *,unsigned);
static CornerFn shadow_corner;
static Prep1 shadow_expand;
static const unsigned char edge_order[24]={
    0,1, 0,2, 0,4, 3,1, 3,2, 3,7, 5,1, 5,4, 5,7, 6,2, 6,4, 6,7
};
static volatile LONG box_failed;
static int box_check;

static void __attribute__((fastcall)) shadow_edges(void *box,unsigned *out)
{
    unsigned i;
    if (!box_failed) {
        /* TinyCC leaves the 24-way lookup loop intact. Each line below
         * produces one edge, preserving first use order and x87 writes. */
#define SHADOW_VERTEX(i,k) shadow_corner(box,0,out+3*(i),k)
#ifdef WTO_CPP
#define SHADOW_COPY(i,j) ((void)0)
#else
#define SHADOW_COPY(i,j) do { \
    out[3*(i)]=out[3*(j)]; out[3*(i)+1]=out[3*(j)+1]; out[3*(i)+2]=out[3*(j)+2]; \
} while (0)
#endif
        SHADOW_VERTEX(0,0);   SHADOW_VERTEX(1,1);
        SHADOW_COPY(2,0);     SHADOW_VERTEX(3,2);
        SHADOW_COPY(4,0);     SHADOW_VERTEX(5,4);
        SHADOW_VERTEX(6,3);   SHADOW_COPY(7,1);
        SHADOW_COPY(8,6);     SHADOW_COPY(9,3);
        SHADOW_COPY(10,6);    SHADOW_VERTEX(11,7);
        SHADOW_VERTEX(12,5);  SHADOW_COPY(13,1);
        SHADOW_COPY(14,12);   SHADOW_COPY(15,5);
        SHADOW_COPY(16,12);   SHADOW_COPY(17,11);
        SHADOW_VERTEX(18,6);  SHADOW_COPY(19,3);
        SHADOW_COPY(20,18);   SHADOW_COPY(21,5);
        SHADOW_COPY(22,18);   SHADOW_COPY(23,11);
#undef SHADOW_COPY
#undef SHADOW_VERTEX
#ifdef WTO_CPP
        shadow_repeat_points(out);
#endif
        if (!box_check || !prep_owner || prep_owner!=(LONG)GetCurrentThreadId() ||
            (++prep.edges&31)!=1) return;
    }
    for (i=0;i<24;++i) {
        unsigned original[3];
        shadow_corner(box,0,original,edge_order[i]);
        if (!box_failed) {
            ++prep.checked;
            if (memcmp(original,out+3*i,12)) {
                InterlockedExchange(&box_failed,1);
                wto_logf("perf: shadow corner mismatch, using original calculations");
            }
        }
        memcpy(out+3*i,original,12);
    }
}

/* +3DBE5 just expanded this same box with this point. Only in the
 * benchmark, check the second expansion on the live box and retain it. */
static unsigned __attribute__((fastcall)) check_expand(void *bounds,int unused,void *point)
{
    if (box_failed) return shadow_expand(bounds,0,point);
    if (prep_owner && prep_owner==(LONG)GetCurrentThreadId() && (++prep.points&63)==1) {
        unsigned before[7],result;
        memcpy(before,bounds,sizeof before);
        result=shadow_expand(bounds,0,point);
        ++prep.repeated;
        if (memcmp(before,bounds,sizeof before)) {
            InterlockedExchange(&box_failed,1);
            wto_logf("perf: shadow expansion mismatch, using original calculations");
        }
        return result;
    }
    return (unsigned)bounds;
}

static int shadow_box_attach(char *base,int benchmark)
{
    static const unsigned char twice[]={
        0x53,0x8b,0xcf,0xe8,6,0xf1,0xfc,0xff,0x53,0x8b,0xcf,0xe8,0xfe,0xf0,0xfc,0xff
    };
    /* lea edx,[esp+A0h], mov ecx,esi, call shadow_edges, jmp +3DFC5 */
    unsigned char code[]={0x8d,0x94,0x24,0xa0,0,0,0,0x8b,0xce,0xe8,0,0,0,0,0xe9,0,0,0,0};
    unsigned char *point=(unsigned char *)base+0x3DBE2, *edges=(unsigned char *)base+0x3DE2D;
    unsigned i,delta,hash=2166136261u;
    DWORD old;
    if (shadow_corner || !readable(point,0x3DFC5-0x3DBE2) || memcmp(point,twice,sizeof twice)) return 0;
    for (i=0;i<408;++i) hash=(hash^edges[i])*16777619u;
    if (hash!=0xcdd23174u) return 0;
    if (!VirtualProtect(point,0x3DFC5-0x3DBE2,PAGE_EXECUTE_READWRITE,&old)) return 0;
    shadow_corner=(CornerFn)(base+0x16610);
    shadow_expand=(Prep1)(base+0xCCF0);
    box_check=benchmark;
    delta=(unsigned)shadow_edges-(unsigned)(edges+14);
    memcpy(code+10,&delta,4);
    delta=408-sizeof code;
    memcpy(code+15,&delta,4);
    memcpy(edges,code,sizeof code);
    if (benchmark) {
        delta=(unsigned)check_expand-(unsigned)(point+16);
        memcpy(point+12,&delta,4);
    } else memset(point+8,0x90,8);
    VirtualProtect(point,0x3DFC5-0x3DBE2,old,&old);
    FlushInstructionCache(GetCurrentProcess(),point,0x3DFC5-0x3DBE2);
    return 1;
}
