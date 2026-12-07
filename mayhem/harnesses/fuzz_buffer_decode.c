/* string.buffer deserializer (lj_serialize.c decode: tables, dict refs, metatable refs, int64/
 * uint64/complex cdata, lib_buffer.c), then encode the decoded value back (round trip).
 * The first byte selects plain decode or a buffer object with dict/metatable options. */
#include "fuzz_common.h"

static const char script[] =
  "local buf, data, mode = ...\n"
  "local ok, v\n"
  "if mode % 2 == 0 then\n"
  "  ok, v = pcall(buf.decode, data)\n"
  "else\n"
  "  local mt = {}\n"
  "  local b = buf.new({ dict = {'a','b','id','name','x','y'}, metatable = {mt, {__index = mt}} })\n"
  "  b:set(data)\n"
  "  ok, v = pcall(b.decode, b)\n"
  "  if ok then pcall(b.encode, b, v); pcall(b.tostring, b) end\n"
  "end\n"
  "if ok then pcall(buf.encode, v) end\n";

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  if (size < 1) return 0;
  lua_State *L = fuzz_newstate();
  if (!L) return 0;
  fuzz_openlib(L, luaopen_base, "");
  fuzz_openlib(L, luaopen_string, LUA_STRLIBNAME);
  lua_pushcfunction(L, luaopen_ffi); /* cdata (int64/complex) decode needs the FFI ctype state */
  lua_call(L, 0, 0);
  if (luaL_loadbuffer(L, script, sizeof(script) - 1, "=decode")) abort();
  lua_pushcfunction(L, luaopen_string_buffer);
  lua_call(L, 0, 1);
  lua_pushlstring(L, (const char *)data + 1, size - 1);
  lua_pushinteger(L, data[0]);
  lua_pcall(L, 3, 0, 0);
  lua_close(L);
  return 0;
}
