/* Number scanning (lj_strscan.c: decimal/hex/binary/float, the tonumber() rules) and number
 * formatting back (lj_strfmt_num.c via lua_tolstring / tostring). The first byte picks the
 * tonumber() base (2..36, or none); the rest is the string. */
#include "fuzz_common.h"

static const char script[] =
  "local s, base = ...\n"
  "local v = base and tonumber(s, base) or tonumber(s)\n"
  "if v then local t = tostring(v); assert(t ~= nil); tonumber(t); string.format('%.17g %a', v, v) end\n";

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  if (size < 1) return 0;
  lua_State *L = fuzz_newstate();
  if (!L) return 0;
  fuzz_openlib(L, luaopen_base, "");
  fuzz_openlib(L, luaopen_string, LUA_STRLIBNAME);
  lua_pushlstring(L, (const char *)data + 1, size - 1);
  if (lua_isnumber(L, -1)) {
    lua_Number n = lua_tonumber(L, -1);
    lua_pushnumber(L, n);
    lua_tolstring(L, -1, NULL);
    lua_pop(L, 1);
  }
  if (luaL_loadbuffer(L, script, sizeof(script) - 1, "=tonumber")) abort();
  lua_insert(L, -2);
  int b = data[0] % 37;
  if (b >= 2) lua_pushinteger(L, b); else lua_pushnil(L);
  lua_pcall(L, 2, 0, 0);
  lua_close(L);
  return 0;
}
