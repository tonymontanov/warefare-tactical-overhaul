/* tcc -m32 -Wall -I tools/native/src tools/native/build/lua.def -run tools/tests/active_units.c
 * В PATH добавить bin/outrelease игры. Запускается только Lua 5.0 с имитацией game. */
#include <assert.h>
#include <stdio.h>
#include <time.h>
#include <string.h>
#include "lua50.h"
lua_State *lua_open(void);
void lua_close(lua_State *L);
int luaL_loadbuffer(lua_State *L, const char *text, size_t size, const char *name);
static lua_State *g_L;
static int g_engine_ok;
static void *app[2];
static char instance[0x80];
/* Lua mocks have a null C function pointer. Simulate a replaced method too. */
static int replaced;
static int camera_logs;
static void wto_logf(const char *fmt, int map, double seconds, double x, double y)
{
    assert(strstr(fmt, "camera:") && map == 1 && seconds == 10 && x == -5.25 && y == 12);
    ++camera_logs;
}
static void *game_addr(unsigned address) { return replaced ? app : 0; }
static int readable(const void *p, unsigned n)
{
    return (p == app && n <= sizeof app) || (p == instance && n <= sizeof instance);
}
#include "active_units.inc"

static void script(const char *text)
{
    assert(!luaL_loadbuffer(g_L, text, strlen(text), "active_units"));
    assert(!lua_pcall(g_L, 0, 0, 0));
}

static void check_count(int squads, int vehicles)
{
    int expected = squads < 0 ? -1 : squads + vehicles;
    assert(active_unit_count() == expected);
    assert(g_perf_squads == squads && g_perf_vehicles == vehicles);
    assert(lua_gettop(g_L) == 0);
}

static void benchmark(int n)
{
    int i;
    char init[80];
    clock_t start;
    sprintf(init, "ids = {} for i=1,%d do ids[i]=i end", n);
    script(init);
    start = clock();
    for (i = 0; i < 1000; ++i) check_count(1, 3);
    printf("active_units: %d simulated IDs, %.3f ms/sample\n", n,
           (double)(clock()-start) / CLOCKS_PER_SEC);
}

int main(void)
{
    assert(active_unit_count() == -1);
    g_L = lua_open();
    assert(g_L);
    script("game = {} ids = {1,2,3,4,5,6} "
           "function game.getAllEntities() return ids end "
           "function game.isSquad(i) return i == 1 end "
           "function game.isCar(i) return i >= 2 and i <= 4 end");
    check_count(-1, -1);
    g_engine_ok = 1;
    check_count(-1, -1);
    lua_pushstring(g_L, "gameapp.instance");
    lua_pushlightuserdata(g_L, app);
    lua_settable(g_L, LUA_REGISTRYINDEX);
    check_count(-1, -1);
    app[1] = instance;
    check_count(-1, -1);
    *(void **)(instance + 0x7C) = app;
    profile_camera(1,10);
    assert(!camera_logs && !lua_gettop(g_L));
    script("function game.getCameraPos() return {x=-5.25,y=12} end");
    replaced = 1;
    profile_camera(1,10);
    assert(!camera_logs && !lua_gettop(g_L));
    check_count(-1, -1);
    replaced = 0;
    profile_camera(1,10);
    assert(camera_logs == 1 && !lua_gettop(g_L));
    script("function game.getCameraPos() return {x=0,y=0} end");
    profile_camera(1,10);
    script("function game.getCameraPos() return {x=5} end");
    profile_camera(1,10);
    script("function game.getCameraPos() return missing() end");
    profile_camera(1,10);
    assert(camera_logs == 1 && !lua_gettop(g_L));
    check_count(1, 3);
    lua_pushnumber(g_L, 42);
    assert(active_unit_count() == -1 && lua_gettop(g_L) == 1 && lua_tonumber(g_L, 1) == 42);
    assert(g_perf_squads == -1 && g_perf_vehicles == -1);
    lua_pop(g_L, 1);
    script("ids = {2,3,4}");
    check_count(0, 3);
    script("ids = {1}");
    check_count(1, 0);
    script("ids = {}");
    check_count(0, 0);
    script("ids = {2, 'broken'}");
    check_count(-1, -1);
    script("ids = nil");
    check_count(-1, -1);
    script("ids = {} for i=1,8193 do ids[i]=i end");
    check_count(-1, -1);
    benchmark(1000);
    benchmark(8000);
    script("function game.isCar(i) return missing() end");
    check_count(-1, -1);
    script("game.isCar = nil");
    check_count(-1, -1);
    script("game = nil");
    check_count(-1, -1);
    lua_close(g_L);
    puts("active_units OK");
    return 0;
}
