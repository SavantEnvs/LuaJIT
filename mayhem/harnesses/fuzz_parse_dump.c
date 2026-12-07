/* Parse fuzzer-generated Lua SOURCE without running it (lj_lex, lj_parse incl. constant folding
 * and the bytecode emitter), dump the result with lua_dump and string.dump(f, true) (lj_bcwrite),
 * and load each dump back (lj_bcread on well-formed bytecode). */
#include "fuzz_common.h"

typedef struct { char *p; size_t n, cap; } Buf;

static int writer(lua_State *L, const void *p, size_t sz, void *ud)
{
  (void)L;
  Buf *b = (Buf *)ud;
  if (b->n + sz > b->cap) {
    size_t cap = (b->n + sz) * 2;
    char *np = (char *)realloc(b->p, cap);
    if (!np) return 1;
    b->p = np; b->cap = cap;
  }
  memcpy(b->p + b->n, p, sz);
  b->n += sz;
  return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  lua_State *L = fuzz_newstate();
  if (!L) return 0;
  fuzz_openlib(L, luaopen_string, LUA_STRLIBNAME);
  if (luaL_loadbufferx(L, (const char *)data, size, "=fuzz", "t") == 0) {
    int fn = lua_gettop(L);
    Buf b = {0};
    if (lua_dump(L, writer, &b) == 0 && b.n) {
      if (luaL_loadbufferx(L, b.p, b.n, "=dump", "b") == 0) lua_pop(L, 1);
      else lua_pop(L, 1);
    }
    free(b.p);
    /* stripped dump via string.dump(f, true) */
    lua_getglobal(L, "string");
    lua_getfield(L, -1, "dump");
    lua_pushvalue(L, fn);
    lua_pushboolean(L, 1);
    if (lua_pcall(L, 2, 1, 0) == 0 && lua_isstring(L, -1)) {
      size_t n;
      const char *s = lua_tolstring(L, -1, &n);
      luaL_loadbufferx(L, s, n, "=sdump", "b");
    }
  }
  lua_close(L);
  return 0;
}
