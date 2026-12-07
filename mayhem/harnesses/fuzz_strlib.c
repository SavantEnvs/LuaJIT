/* string library: pattern matcher (find/match/gmatch/gsub incl. captures, %b, %f) in
 * lib_string.c and the formatter (string.format, lj_strfmt.c, lj_strfmt_num.c, lj_buf.c).
 * Input: <pattern-or-format> NUL <subject>. */
#include "fuzz_common.h"

static const char script[] =
  "local p, s = ...\n"
  "local n = #s > 0 and s:byte(1) or 0\n"
  "pcall(string.find, s, p)\n"
  "pcall(string.find, s, p, (n % 7) - 3)\n"
  "pcall(string.match, s, p)\n"
  "pcall(function() local c = 0; for a, b in string.gmatch(s, p) do c = c + 1; if c > 1000 then break end end end)\n"
  "pcall(string.gsub, s, p, '%0%1', 100)\n"
  "pcall(string.gsub, s, p, {a = 'x'})\n"
  "pcall(string.format, p, n * 1.5 - 77.25, s, n, s, n)\n"
  "pcall(string.format, p, s, s, s)\n"
  "pcall(string.format, p, 0/0, 1/0, -2^63, 2^53 + 1, n)\n";

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  const uint8_t *nul = memchr(data, 0, size);
  size_t plen = nul ? (size_t)(nul - data) : size;
  lua_State *L = fuzz_newstate();
  if (!L) return 0;
  fuzz_openlib(L, luaopen_base, "");
  fuzz_openlib(L, luaopen_string, LUA_STRLIBNAME);
  if (luaL_loadbuffer(L, script, sizeof(script) - 1, "=strlib")) abort();
  lua_pushlstring(L, (const char *)data, plen);
  if (nul) lua_pushlstring(L, (const char *)nul + 1, size - plen - 1);
  else lua_pushliteral(L, "");
  fuzz_sethook(L); /* patterns backtrack exponentially; bound by VM work like the scripts */
  lua_pcall(L, 2, 0, 0);
  lua_close(L);
  return 0;
}
