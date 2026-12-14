/* tcc -m32 -Wall -I tools/native/src -run tools/tests/heal.c
 * Замер только чтения метки. Игра и игровые библиотеки не загружаются. */
#include <windows.h>
#include <assert.h>
#include <stdarg.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#define DYN_NAME_MAX 256
#define PREFIX "scripts/species/humans.txt#"
static int g_engine_ok;
static char logline[512];
static void wto_logf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(logline, sizeof logline, fmt, ap);
    va_end(ap);
}
static int readable(const void *p, unsigned n) { return p && !IsBadReadPtr(p, n); }
static void *logic_addr(unsigned addr) { return NULL; }
static int fix_call(unsigned a, unsigned b, void *target) { return 0; }
#define VirtualProtect(p,size,mode,old) (*(old) = PAGE_READWRITE, 1)
#include "heal.inc"

/* Прежний read_string и разбор на нуль-терминированной копии. */
static int old_percent(const char *s)
{
    char name[DYN_NAME_MAX + 64];
    const char *start, *finish, *t;
    int len, pct;
    if (!readable(s, 0x18)) return 100;
    finish = *(const char **)(s + 0x10);
    start = (*(const char **)(s + 0x14) == s + 16) ? s : *(const char **)s;
    len = (int)(finish - start);
    if (len < 0 || len >= sizeof name) return 100;
    if (len > 0 && !readable(start, len)) return 100;
    memcpy(name, start, len);
    name[len] = 0;
    t = strstr(name, "__x");
    if (!t || t[3] < '0' || t[3] > '9') return 100;
    pct = atoi(t + 3);
    return pct > 0 && pct <= 1000 ? pct : 100;
}

static void bind_name(char *s, const char *name, int n)
{
    if (n < 16) {
        memcpy(s, name, n);
        name = s;
        *(char **)(s + 0x14) = s + 16;
    } else {
        *(const char **)s = name;
        *(const char **)(s + 0x14) = name + n;
    }
    *(const char **)(s + 0x10) = name + n;
}
static void check(const char *name, int n, int expected)
{
    char s[24];
    memset(s, '7', sizeof s);
    bind_name(s, name, n);
    assert(old_percent(s) == expected);
    assert(heal_name_percent(s) == expected);
}
#define CHECK(name,pct) check(name,sizeof(name)-1,pct)

/* Имена из humans.xml и журнала игры от 13 декабря. */
static const char *names[] = {
    PREFIX "ar_infantry_01_ak", PREFIX "ar_infantry_01_pk",
    PREFIX "ar_infantry_01_rpg", PREFIX "ar_mojahed_01_ak",
    PREFIX "ar_mojahed_02_pk", PREFIX "ar_mojahed_04_rpg",
    PREFIX "ar_sniper", PREFIX "us_infantry_01_m16",
    PREFIX "us_pmc_01__h121__v73__a110__s110__x200__rinf_m16__twto_inf_m4_opt",
    PREFIX "wto_pmc_m249o__h121__v73__a110__s110__x200__rinf_m16__twto_inf_m4_opt"
};
static char sample[1000][24];
static double measure(int (*parse)(const char *), int expected)
{
    LARGE_INTEGER start, end, frequency;
    int i, pass, total = 0;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&start);
    for (pass = 0; pass < 1000; ++pass)
        for (i = 0; i < 1000; ++i) total += parse(sample[i]);
    QueryPerformanceCounter(&end);
    assert(total == expected);
    return (double)(end.QuadPart-start.QuadPart) * 1000 / frequency.QuadPart;
}

static char facets[64], active[44], part[200], name_obj[24];
static char *__attribute__((fastcall)) get_facets(void *entity) { return facets; }
static char *__attribute__((fastcall)) get_name(void *entity) { return name_obj; }
static void check_wounded(const char *file)
{
    unsigned char branch[56];
    unsigned delta;
    void *vt[20] = {0}, **entity = vt;
    char *heal = part + HEAL_IN_PART;
    float dt = 0.125f;
    int step, tag;
    const int rates[] = {100,125,150,200,1000};
    if (file) {
        FILE *f = fopen(file,"rb");
        assert(f && !fseek(f,0x1D9BE8,SEEK_SET));
        assert(fread(branch,1,sizeof branch,f)==sizeof branch);
        fclose(f);
        branch[12] ^= 1;
        assert(!heal_attach_wounded(branch));
        branch[12] ^= 1;
        assert(heal_attach_wounded(branch) && !heal_attach_wounded(branch));
        assert(!memcmp(branch+41,"\x56\x8d\x4c\x24\x18\xe8",6) && branch[51]==0xE8);
        memcpy(&delta,branch+47,4);
        assert((unsigned)(branch+51)+delta == (unsigned)heal_wounded);
    }
    vt[19]=get_facets;
    vt[8]=get_name;
    *(void **)heal=&entity;
    *(char **)(facets+60)=active;
    *(char **)(active+40)=part;
    bind_name(name_obj,"a__x200",7);
    heal_wounded(&dt,0,heal);
    assert(dt==0.25f && *(float *)(heal+12)==0.25f);
    bind_name(name_obj,"plain",5);
    heal_wounded(&dt,0,heal);
    assert(dt==0.25f && *(float *)(heal+12)==0.5f);
    bind_name(name_obj,"a__x150",7);
    heal_wounded(&dt,0,heal);
    assert(dt==0.375f && *(float *)(heal+12)==0.875f);
    for (tag=0; tag<5; ++tag) {
        char name[16];
        float elapsed = 0;
        int pct = rates[tag];
        sprintf(name,"a__x%d",pct);
        bind_name(name_obj,name,strlen(name));
        *(float *)(heal+12) = 0;
        for (step=0; step<=250; ++step) {
            float expected;
            dt = step * 0.001f;
            expected = dt;
            if (pct != 100) expected = dt * (float)pct / 100.0f;
            elapsed += expected;
            heal_wounded(&dt,0,heal);
            assert(!memcmp(&dt,&expected,4) && !memcmp(heal+12,&elapsed,4));
        }
    }
}

int main(int argc, char **argv)
{
    char long_name[320];
    int i;
    double before, after;
    CHECK("a__x200", 200);
    assert(!strcmp(logline,"heal: a__x200 heals at 200%"));
    check_wounded(argc>1 ? argv[1] : NULL);
    CHECK("", 100);
    CHECK("__x", 100);
    CHECK("a__x0", 100);
    CHECK("a__x000125x", 125);
    CHECK("a__x1000", 1000);
    CHECK("a__x1001", 100);
    CHECK("a__x-20", 100);
    CHECK("a__x__x200", 100);
    CHECK("a__x150__x200", 150);
    CHECK("a\0__x200", 100);
    CHECK("a__x150\0__x200", 150);
    CHECK(PREFIX "xx__x200", 200);
    CHECK(PREFIX "xx__x", 100);
    CHECK(PREFIX "xx__x123456789012345678901", 100);
    memset(long_name, 'a', sizeof long_name);
    memcpy(long_name+313, "__x250", 6);
    check(long_name, 319, 250);
    check(long_name, 320, 100);
    assert(heal_name_percent(NULL) == 100);
    assert(heal_percent(NULL) == 100);
    install_heal_hooks(0);
    g_heal_logged = 5;
    for (i = 0; i < 1000; ++i) {
        const char *name = names[i % 10];
        bind_name(sample[i], name, strlen(name));
        assert(old_percent(sample[i]) == heal_name_percent(sample[i]));
    }
    before = measure(old_percent, 120000000);
    after = measure(heal_name_percent, 120000000);
    printf("heal OK: 1M label checks (20%% with medkit), old %.2f ms, new %.2f ms\n", before, after);
    return 0;
}
