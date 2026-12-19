#include "dyn_names.h"

namespace dyn_names {
static bool has_zero(unsigned word)
{
    return ((word-0x01010101u)&~word&0x80808080u)!=0;
}

// Only load complete words. A NUL stops the old strstr even if finish lies
// beyond it. Keep the final byte when it may start a tag in the next word.
static unsigned find_tag(const char *text,unsigned i,unsigned n)
{
    while (i+4<=n) {
        unsigned word;
        __builtin_memcpy(&word,text+i,4);
        const unsigned marks=word^0x5f5f5f5fu;
        if (has_zero(word) || has_zero(marks|(marks>>8))) break;
        i+=4;
    }
    for (;i+1<n && text[i];++i)
        if (text[i]=='_' && text[i+1]=='_') return i;
    return n;
}
}

int dyn_tagged_name(const char *s,char *out,unsigned cap,unsigned mode,
                    int (*readable)(const void *,unsigned))
{
    static_assert(sizeof(void *)==4);
    if (!readable(s,0x18)) return 0;
    const char *start,*finish,*storage;
    __builtin_memcpy(&storage,s+0x14,4);
    __builtin_memcpy(&finish,s+0x10,4);
    if (storage==s+16) start=s;
    else __builtin_memcpy(&start,s,4);
    const unsigned len=reinterpret_cast<unsigned>(finish)-reinterpret_cast<unsigned>(start);
    if (len>=cap || (len && !readable(start,len)) || len<2) return 0;
    unsigned i=0;
    if (mode==DYN_NAME_LOCALE) {
        if (len<10 || __builtin_memcmp(start,"locale/",7)) return 0;
        for (i=7;i<len && start[i]!='#';++i) if (!start[i]) return 0;
        if (i==len) return 0;
        ++i;
    }
    const unsigned cut=dyn_names::find_tag(start,i,len);
    if (cut==len) return 0;
    const unsigned copied=mode==DYN_NAME_FULL ? len : cut;
    __builtin_memcpy(out,start,copied);
    out[copied]=0;
    return 1;
}
