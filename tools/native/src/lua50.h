/*
 * Minimal declarations of the Lua 5.0.2 C API as exported by the game's lua.dll.
 * Verified against the binary (R6_engine_notes.md, section 3.1): cdecl, lua_Number is double.
 * Only functions that lua.dll really exports are declared here.
 */
#ifndef WTO_LUA50_H
#define WTO_LUA50_H

#include <stddef.h>

typedef struct lua_State lua_State;
typedef double lua_Number;
typedef int (*lua_CFunction)(lua_State *L);

#define LUA_REGISTRYINDEX (-10000)
#define LUA_GLOBALSINDEX  (-10001)

#define LUA_TNIL           0
#define LUA_TBOOLEAN       1
#define LUA_TLIGHTUSERDATA 2
#define LUA_TNUMBER        3
#define LUA_TSTRING        4
#define LUA_TTABLE         5
#define LUA_TFUNCTION      6
#define LUA_TUSERDATA      7
#define LUA_TTHREAD        8

int         lua_gettop(lua_State *L);
void        lua_settop(lua_State *L, int idx);
int         lua_type(lua_State *L, int idx);
lua_Number  lua_tonumber(lua_State *L, int idx);
int         lua_toboolean(lua_State *L, int idx);
const char *lua_tostring(lua_State *L, int idx);
void       *lua_touserdata(lua_State *L, int idx);

void        lua_pushnil(lua_State *L);
void        lua_pushnumber(lua_State *L, lua_Number n);
void        lua_pushstring(lua_State *L, const char *s);
void        lua_pushboolean(lua_State *L, int b);
void        lua_pushcclosure(lua_State *L, lua_CFunction fn, int n);
void        lua_pushlightuserdata(lua_State *L, void *p);

void        lua_gettable(lua_State *L, int idx);
void        lua_settable(lua_State *L, int idx);
void        lua_rawseti(lua_State *L, int idx, int n);
void        lua_newtable(lua_State *L);

const char *luaL_checklstring(lua_State *L, int narg, size_t *len);
lua_Number  luaL_checknumber(lua_State *L, int narg);
int         lua_pcall(lua_State *L, int nargs, int nresults, int errfunc);
lua_State  *lua_newthread(lua_State *L);
lua_State  *lua_tothread(lua_State *L, int idx);

#define lua_pop(L, n) lua_settop(L, -(n) - 1)

#endif
