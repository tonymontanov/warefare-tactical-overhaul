// Standalone x86 test. Link the freestanding object with tcc -m32.
#include "../native/src/heal_percent.cpp"
extern "C" int printf(const char *, ...);
extern "C" int clock();
extern "C" int atoi(const char *);
extern "C" const char *memchr(const char *, int, unsigned);
extern "C" unsigned strlen(const char *);
extern "C" void *memcpy(void *, const void *, unsigned);

static int reference(const char *text, unsigned len)
{
    char digits[320];
    if (len < 4) return 0;
    const char *end = text + len;
    for (const char *x=text+2; x<end && (x=memchr(x,'x',end-x)); ++x) {
        if (x[-1]!='_' || x[-2]!='_') continue;
        if (x+1==end || x[1]<'0' || x[1]>'9' || memchr(text,0,x-text)) return 0;
        memcpy(digits,x+1,end-x-1);
        digits[end-x-1]=0;
        int n=atoi(digits);
        return n>0 && n<=1000 ? n : 0;
    }
    return 0;
}

static int candidate(const char *p, unsigned n)
{
    int result=heal_tag_cpp(p,n);
    return result<0 ? reference(p,n) : result;
}

static const char *names[] = {
    "scripts/species/humans.txt#ar_mojahed_01_ak",
    "scripts/species/humans.txt#ar_infantry_01_rpg",
    "scripts/species/humans.txt#ar_sniper",
    "scripts/species/humans.txt#us_infantry_01_m16",
    "scripts/species/humans.txt#wto_pmc_m249o__h121__v73__a110__s110__x200__rinf_m16"
};
static int measure(int (*parse)(const char *,unsigned), unsigned frequency)
{
    unsigned lengths[5], sum=0;
    for (unsigned i=0;i<5;++i) lengths[i]=strlen(names[i]);
    int begin=clock();
    for (unsigned i=0;i<1000000;++i) {
        unsigned k=i%20 < frequency ? 4 : i%4;
        sum+=parse(names[k],lengths[k]);
    }
    return sum==frequency*10000000u ? clock()-begin : -1;
}

extern "C" int main()
{
    char text[320];
    const char prefix[]="scripts/species/humans.txt#__x100";
    for (unsigned i=0;i<sizeof prefix;++i) {
        memcpy(text,prefix,sizeof prefix);
        text[i]=0;
        if (candidate(text,sizeof prefix)!=reference(text,sizeof prefix)) return 4;
    }
    for (unsigned i=0;i<320;++i) text[i]='a';
    const char *suffixes[]={"__x200","__x0","__x1000","__x1001","__x_1__x200",
        "__x000125x","__x999999999999999","__x150__x200","__x-20","xx__x100","__x"};
    for (auto s:suffixes) {
        unsigned n=strlen(s);
        for (unsigned i=0;i+n<320;++i) {
            memcpy(text+i,s,n);
            for (unsigned j=0;j<=n;++j)
                if (candidate(text,i+j)!=reference(text,i+j)) return 1;
            if (i) {
                text[i-1]=0;
                if (candidate(text,i+n)!=0) return 2;
                text[i-1]='a';
            }
            for (unsigned j=0;j<n;++j) text[i+j]='a';
        }
    }
    for (unsigned f=0;f<=1;++f) for (int i=0;i<6;++i) {
        int a,b;
        if (i&1) { b=measure(candidate,f); a=measure(reference,f); }
        else { a=measure(reference,f); b=measure(candidate,f); }
        if (a<0 || b<0) return 3;
        printf("heal 1M tags %u%% reference=%d ms candidate=%d ms\n",f*5,a,b);
    }
    return 0;
}
