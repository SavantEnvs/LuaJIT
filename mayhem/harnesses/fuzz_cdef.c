/* FFI C declaration parser (lj_cparse.c, lj_ctype.c, lj_strscan in C-number mode).
 * The first byte picks the API: ffi.cdef(decls) or ffi.typeof/ffi.sizeof/ffi.alignof(type).
 * Declared symbols are never called and no cdata memory is touched. */
#include "fuzz_common.h"

static const char *const fns[] = { "cdef", "typeof", "sizeof", "alignof", "istype" };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  if (size < 1) return 0;
  lua_State *L = fuzz_newstate();
  if (!L) return 0;
  fuzz_openlib(L, luaopen_base, "");
  lua_pushcfunction(L, luaopen_ffi);
  lua_call(L, 0, 1);
  const char *fn = fns[data[0] % (sizeof(fns) / sizeof(fns[0]))];
  lua_getfield(L, -1, fn);
  if (data[0] % 5 == 4) { /* istype(ct, obj) */
    lua_pushlstring(L, (const char *)data + 1, size - 1);
    lua_pushinteger(L, 0);
    lua_pcall(L, 2, 0, 0);
  } else {
    lua_pushlstring(L, (const char *)data + 1, size - 1);
    lua_pcall(L, 1, 0, 0);
  }
  lua_close(L);
  return 0;
}
