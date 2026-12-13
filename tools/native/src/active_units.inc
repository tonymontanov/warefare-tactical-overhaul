/* Снимок объектов боя из game.getAllEntities(), как в WTO.after.onGameStarted.
 * Считаем отряды и технику всех сторон, доступные через API. Отдельных бойцов
 * и здания пропускаем. Состояние ИИ и гибель API отдельно не показывает.
 * Вызывать только в бою на основном потоке, после подключения shop.inc. */
#define ACTIVE_ENTITY_LIMIT 8192
static int g_perf_squads = -1, g_perf_vehicles = -1;

/* Экспорты игровой lua.dll из tools/native/build/lua.def. */
int luaL_getn(lua_State *L, int index);
void lua_rawgeti(lua_State *L, int index, int n);
void lua_pushvalue(lua_State *L, int index);
void lua_call(lua_State *L, int nargs, int nresults);
lua_CFunction lua_tocfunction(lua_State *L, int index);
void lua_rawget(lua_State *L, int index);

static int active_game_table(lua_State *L)
{
    char *app;
    /* Как get_pool: при смене карты не передаём API пустой экземпляр игры. */
    lua_pushstring(L, "gameapp.instance");
    lua_rawget(L, LUA_REGISTRYINDEX);
    app = (char *)lua_touserdata(L, -1);
    lua_pop(L, 1);
    if (!readable(app, 8) || !readable(*(char **)(app + 4), 0x80)) return 0;
    if (!readable(*(char **)(*(char **)(app + 4) + 0x7C), 8)) return 0;
    lua_pushstring(L, "game");
    lua_rawget(L, LUA_GLOBALSINDEX);
    return lua_type(L, 1) == LUA_TTABLE;
}

/* R6 §3. Запрашиваем только положение в конце интервала. Отдельный pcall
 * позволяет сохранить счётчики юнитов при недоступности камеры. */
static int camera_snapshot(lua_State *L)
{
    if (!active_game_table(L)) return 0;
    lua_pushstring(L, "getCameraPos");
    lua_rawget(L, 1);
    if (lua_type(L, 2) != LUA_TFUNCTION ||
        (void *)lua_tocfunction(L, 2) != game_addr(0x10038DE0u)) return 0;
    lua_call(L, 0, 1);
    if (lua_type(L, 2) != LUA_TTABLE) return 0;
    lua_pushstring(L, "x");
    lua_rawget(L, 2);
    lua_pushstring(L, "y");
    lua_rawget(L, 2);
    return 2;
}

static void profile_camera(int map, double seconds)
{
    lua_State *L = g_L;
    if (!g_engine_ok || !L || lua_gettop(L)) return;
    lua_pushcclosure(L, camera_snapshot, 0);
    if (!lua_pcall(L, 0, 2, 0) && lua_type(L, 1) == LUA_TNUMBER &&
        lua_type(L, 2) == LUA_TNUMBER) {
        double x = lua_tonumber(L, 1), y = lua_tonumber(L, 2);
        /* Движок также возвращает (0,0), когда камеры нет. */
        if (x != 0 || y != 0)
            wto_logf("camera: map=%d game_s=%.1f camera_x=%.2f camera_y=%.2f", map, seconds, x, y);
    }
    lua_settop(L, 0);
}

static int active_unit_snapshot(lua_State *L)
{
    int i, n, fn, match, counts[2] = {0, 0};
    /* R6, раздел 3: isCar, isTank и isHeli используют один предикат 10037D80. */
    static const char *names[] = { "isSquad", "isCar", "getAllEntities" };
    static const unsigned methods[] = { 0x10037CC0u, 0x10037D80u, 0x10034850u };
    if (!active_game_table(L)) return 0;
    for (i = 0; i < 3; ++i) {
        lua_pushstring(L, names[i]);
        lua_rawget(L, 1);
        if (lua_type(L, -1) != LUA_TFUNCTION) return 0;
        /* Внутри шага симуляции допустимы только штатные запросы чтения. */
        if ((void *)lua_tocfunction(L, -1) != game_addr(methods[i])) return 0;
    }
    lua_call(L, 0, 1);
    if (lua_type(L, 4) != LUA_TTABLE) return 0;
    n = luaL_getn(L, 4);
    if (n < 0 || n > ACTIVE_ENTITY_LIMIT) return 0;
    for (i = 1; i <= n; ++i) {
        lua_rawgeti(L, 4, i);
        if (lua_type(L, 5) != LUA_TNUMBER) return 0;
        for (fn = 2; fn <= 3; ++fn) {
            lua_pushvalue(L, fn);
            lua_pushvalue(L, 5);
            lua_call(L, 1, 1);
            if (lua_type(L, -1) != LUA_TBOOLEAN) return 0;
            match = lua_toboolean(L, -1);
            lua_pop(L, 1);
            if (match) { ++counts[fn - 2]; break; }
        }
        lua_pop(L, 1);
    }
    lua_pushnumber(L, counts[0]);
    lua_pushnumber(L, counts[1]);
    return 2;
}

static int active_unit_count(void)
{
    lua_State *L = g_L;
    int count = -1;
    g_perf_squads = g_perf_vehicles = -1;
    /* Собственный поток мода также обслуживает колбэки магазина. */
    if (!g_engine_ok || !L || lua_gettop(L) != 0) return -1;
    lua_pushcclosure(L, active_unit_snapshot, 0);
    if (!lua_pcall(L, 0, 2, 0) &&
        lua_type(L, 1) == LUA_TNUMBER && lua_type(L, 2) == LUA_TNUMBER) {
        g_perf_squads = (int)lua_tonumber(L, 1);
        g_perf_vehicles = (int)lua_tonumber(L, 2);
        count = g_perf_squads + g_perf_vehicles;
    }
    lua_settop(L, 0);
    return count;
}
