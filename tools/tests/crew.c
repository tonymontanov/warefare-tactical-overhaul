/* TinyCC win32: tcc -run tools/tests/crew.c. Synthetic, isolated snapshots. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define WTO_CREW_TEST 1
static void *deployed;
static int brem_stationary(void *entity) { return entity && entity == deployed; }
#define DYN_NAME_MAX 256
#define ENTITY_VT_FACETS 0x4C
#define ENTITY_VT_PROTOTYPE 0x20
typedef char *(__attribute__((fastcall)) *entity_get_fn)(void *);
static int readable(const void *p, unsigned size) { return p != 0; }
static int read_string(const char *s, char *out, int cap)
{
    if (!s || strlen(s) >= cap) return 0;
    strcpy(out, s);
    return 1;
}
static void *logic_addr(unsigned);
static int logged;
static void wto_logf(const char *fmt, int pct, const char *kind, const char *id)
{
    assert(*kind && *id && (pct==60 || pct==80 || pct==85 || pct==100));
    logged++;
}
#include "../native/src/crew.inc"

static char facets[0x50], ai[0x20], ctrl[0x128], proto[0x2a0], vis[0x50];
static char aih[12], owner[12], person[4], *roster[]={person};
static void *entity_vt[20], *squad_vt[20];
static void **vehicle = entity_vt, **squad = squad_vt;
static char *current;

static char *__attribute__((fastcall)) get_facets(void *p)
{
    assert(p == &vehicle);
    return facets;
}
static char *__attribute__((fastcall)) get_name(void *p)
{
    assert(p == &squad);
    return current;
}
static char *__cdecl get_squad(void *p)
{
    assert(p == person);
    return current ? (char *)&squad : 0;
}
static float *__attribute__((fastcall)) get_period(char *xp, int unused, float *out, void *key)
{
    memcpy(out, key, 2 * sizeof(float));
    return out;
}
static float *__attribute__((fastcall)) get_deviation(char *xp, int unused, float *out, void *key)
{
    memcpy(out, key, 6 * sizeof(float));
    return out;
}
static float __attribute__((fastcall)) get_limit(char *motion) { return 25.0f; }
static void *logic_addr(unsigned addr)
{
    if (addr == CREW_SPEED_LIMIT) return (void *)get_limit;
    if (addr == CREW_PERIOD_A || addr == CREW_PERIOD_B) return (void *)get_period;
    if (addr == CREW_DEVIATION) return (void *)get_deviation;
    return addr == CREW_PERSON_SQUAD ? (void *)get_squad : (void *)addr;
}
#define PUT(a,n,p) (*(void **)((a)+(n)) = (void *)(p))
int main(void)
{
    int i;
    float original[6]={12,24,36,48,60,72}, out[7]={0,0,0,0,0,0,123};
    float missing[6]={1,1,1,1,1,1};
    char xp[16]={0};
    char motion[8]={0}, state[0x40]={0};
    PUT(motion,4,state);
    PUT(state,0x3c,&vehicle);
    assert(sizeof(void *) == 4);
    entity_vt[0x4c/4] = get_facets;
    squad_vt[0x20/4] = get_name;
    PUT(facets,0x14,ai);
    PUT(ai,0,CREW_AI_VT);
    PUT(ai,0x18,aih);
    PUT(aih,8,ctrl);
    PUT(ctrl,0,CREW_CTRL_VT);
    PUT(ctrl,0x18,&vehicle);
    PUT(ctrl,0x1c,proto);
    PUT(vis,0,CREW_VIS_VT);
    PUT(vis,8,owner);
    PUT(owner,8,&vehicle);
    PUT(xp,8,owner);
    *(float *)(vis+0x48)=200.0f;
    *(float *)(vis+0x44)=0.5f;
    *(int *)(proto+0x298)=CREW_LIGHT;
    strcpy(ctrl+0x10c,"us_tank_crew_01");
    assert(crew_radius(vis)==100.0f);
    *(int *)(ctrl+0x34)=3;
    assert(crew_radius(vis)==80.0f);
    PUT(ctrl,0x68,roster);
    PUT(ctrl,0x6C,roster+1);
    assert(crew_radius(vis)==100.0f);
    current="scripts/species/squads.txt#us_btr_crew_01__c123";
    assert(crew_radius(vis)==100.0f);
    current="us_tank_crew_01__x200";
    assert(crew_limit(motion)==20.0f);
    deployed = &vehicle;
    assert(crew_limit(motion)==0.0f);
    deployed = 0;
    assert(crew_limit(motion)==20.0f);
    for (i=0;i<40;i++) assert(crew_radius(vis)==80.0f);
    assert(crew_period_a(xp,0,out,original)==out && out[0]==15 && out[1]==30 && out[2]==0);
    assert(crew_period_b(xp,0,out,original)==out && out[0]==15 && out[1]==30 && out[2]==0);
    *(int *)(proto+0x298)=CREW_HEAVY;
    assert(crew_radius(vis)==100.0f);
    assert(crew_period_b(xp,0,out,original)==out && out[0]==12 && out[1]==24);
    current="us_cia_team_01";
    assert(crew_limit(motion)>14.99f && crew_limit(motion)<15.01f);
    for (i=0;i<40;i++) assert(crew_radius(vis)>59.99f && crew_radius(vis)<60.01f);
    assert(crew_period_a(xp,0,out,original)==out && out[0]==20 && out[1]==40);
    for (i=0;i<40;i++) assert(crew_deviation(xp,0,out,original)==out);
    for (i=0;i<6;i++) assert(out[i]==20*(i+1) && original[i]==12*(i+1));
    assert(out[6]==123);
    current="us_tank_crew_01";
    assert(crew_limit(motion)==25.0f && crew_radius(vis)==100.0f);
    current="us_cia_team_01";
    assert(crew_deviation(xp,0,out,missing)==out && out[0]==1 && out[5]==1);
    current="ar_infantry_small_01";
    assert(crew_radius(vis)==100.0f);
    assert(crew_percent("us_infantry_01",16)==100);
    assert(crew_percent("us_heli_crew_01",16)==100);
    assert(crew_percent("us_heli_crew_01",4)==60);
    assert(crew_percent("us_infantry_01",4)==60);
    assert(crew_percent("wto_fire_support",4)==60);
    assert(crew_percent("us_tank_crew_010",4)==60);
    assert(crew_scale(25.0f,80)==20.0f);
    assert(crew_scale(25.0f,100)==25.0f);
    assert(crew_for_entity(0)==100);
    assert(logged==3);
    current="scripts/species/squads.txt#saudi_tank_crew_01__x200";
    assert(crew_radius(vis)==100.0f && crew_limit(motion)==21.25f);
    assert(crew_period_a(xp,0,out,original)==out && out[0]==1200.0f/85.0f);
    assert(crew_period_b(xp,0,out,original)==out && out[1]==2400.0f/85.0f);
    assert(crew_deviation(xp,0,out,original)==out && out[5]==7200.0f/85.0f);
    assert(crew_percent("saudi_tank_crew_010",8)==100);
    assert(crew_percent("saudi_tank_crew_01",4)==85);
    current="us_tank_crew_01";
    assert(crew_limit(motion)==25.0f && logged==4);
    puts("Crew OK");
    return 0;
}
