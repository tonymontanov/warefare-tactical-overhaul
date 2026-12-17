/* World2 +552E0 streams geometry into three dynamic buffers. +558C0
 * writes two indices per iteration. Keep the original odd tail at +558F0.
 * The low dword is not masked before OR; preserve that even on overflow. */
#define INDEX_SITE 0x558C0
#include "geometry.h"
#ifndef WTO_CPP
static const unsigned *pack_indices(const unsigned *src, unsigned **output,
                                    unsigned pairs, unsigned base)
{
    unsigned *dst = *output;
    if (pairs >= 4) {
        /* TinyCC's assembler lacks SSE2 mnemonics. Registers are volatile.
         * movd xmm0, eax / pshufd xmm0,xmm0,0 broadcasts the base.
         * Load 8 indices, add the base, gather even and odd lanes separately,
         * then shift the odd lanes left and combine. No aligned loads. */
        unsigned runs = pairs >> 2;
        __asm__ volatile (
            ".byte 0x66,0x0f,0x6e,0xc0, 0x66,0x0f,0x70,0xc0,0\n"
            "1:\n"
            ".byte 0x0f,0x10,0x09, 0x0f,0x10,0x51,16\n"
            ".byte 0x66,0x0f,0xfe,0xc8, 0x66,0x0f,0xfe,0xd0\n"
            ".byte 0x0f,0x28,0xd9, 0x0f,0xc6,0xca,0x88, 0x0f,0xc6,0xda,0xdd\n"
            ".byte 0x66,0x0f,0x72,0xf3,16, 0x0f,0x56,0xcb, 0x0f,0x11,0x0a\n"
            "add $32, %%ecx\n add $16, %%edx\n dec %%ebx\n jnz 1b\n"
            : "+c"(src), "+d"(dst), "+b"(runs) : "a"(base) : "memory","cc");
        pairs &= 3;
    }
    while (pairs--) {
        *dst++ = (src[0] + base) | ((src[1] + base) << 16);
        src += 2;
    }
    *output = dst;
    return src;
}

#endif

/* Never read back a locked GPU buffer. During benchmark sampling,
 * verify every 64th mesh in scratch space before copying its words. */
static volatile LONG index_failed;
static const unsigned *checked_indices(const unsigned *src,unsigned **out,unsigned pairs,unsigned base)
{
    unsigned i;
    if (!index_failed && stream_active() && (stream.meshes&63)==1 && pairs<=2048) {
        static unsigned tmp[2048];
        unsigned *end=tmp;
        const unsigned *next=pack_indices(src,&end,pairs,base);
        for (i=0;i<pairs;++i)
            if (tmp[i]!=((src[i*2]+base)|((src[i*2+1]+base)<<16))) break;
        stream.checked+=i;
        if (i==pairs && next==src+2*pairs && end==tmp+pairs) {
            memcpy(*out,tmp,4*pairs);
            *out+=pairs;
            return next;
        }
        InterlockedExchange(&index_failed,1);
        wto_logf("perf: index mismatch, using scalar loop");
    }
    if (!index_failed) return pack_indices(src,out,pairs,base);
    for (i=0;i<pairs;++i)
        (*out)[i]=(src[2*i]+base)|((src[2*i+1]+base)<<16);
    *out+=pairs;
    return src+2*pairs;
}

static int scene_indices_attach(char *base,int benchmark)
{
    static const unsigned char expected[] =
        "\x8b\x11\x8b\x71\x04\x03\x74\x24\x14\x83\xc1\x04\xc1\xe6\x10\x03"
        "\xd7\x8b\x7c\x24\x14\x0b\xd6\x8b\x74\x24\x1c\x83\xe8\x01\x89\x16"
        "\x83\xc6\x04\x83\xc1\x04\x85\xc0\x89\x74\x24\x1c\x75\xd2\x33\xf6";
    unsigned char call[] = {
        0x8D,0x54,0x24,0x1C, 0x57,0x50,0x52,0x51, /* &dst, push base,pairs,&dst,src */
        0xE8,0,0,0,0, 0x83,0xC4,16,              /* call, pop arguments */
        0x8B,0xC8, 0x33,0xF6, 0xEB,26             /* ECX = next, ESI = 0, tail */
    };
    char *site = base + INDEX_SITE;
    DWORD old;
    unsigned offset = (unsigned)(benchmark ? checked_indices : pack_indices) - (unsigned)(site + 13);
    if (!IsProcessorFeaturePresent(PF_XMMI64_INSTRUCTIONS_AVAILABLE) ||
        !readable(site,sizeof expected-1) || memcmp(site,expected,sizeof expected-1) ||
        !VirtualProtect(site,sizeof call,PAGE_EXECUTE_READWRITE,&old)) return 0;
    memcpy(call+9,&offset,4);
    memcpy(site,call,sizeof call);
    VirtualProtect(site,sizeof call,old,&old);
    FlushInstructionCache(GetCurrentProcess(),site,sizeof call);
    return 1;
}
