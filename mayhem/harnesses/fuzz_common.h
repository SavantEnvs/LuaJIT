/* Shared helpers for the LuaJIT fuzz harnesses (mayhem/harnesses/).
 *
 * Every input gets a FRESH lua_State (created and closed per input), so no Lua state survives
 * between inputs. Allocation goes through a capped realloc-based allocator so ASan sees every
 * block and a script like string.rep("x", 2^40) gets a Lua "not enough memory" error instead of
 * exhausting the host. Both limits below are deterministic (bytes, VM instructions), not clocks.
 */
#ifndef FUZZ_COMMON_H
#define FUZZ_COMMON_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include "luajit.h"

#define FUZZ_MEM_LIMIT ((size_t)256 << 20)

static size_t fuzz_mem_used;

static void *fuzz_alloc(void *ud, void *ptr, size_t osize, size_t nsize)
{
  (void)ud;
  if (nsize == 0) {
    if (ptr) fuzz_mem_used -= osize;
    free(ptr);
    return NULL;
  }
  size_t old = ptr ? osize : 0;
  if (nsize > old && fuzz_mem_used - old + nsize > FUZZ_MEM_LIMIT)
    return NULL;
  void *p = realloc(ptr, nsize);
  if (p) fuzz_mem_used = fuzz_mem_used - old + nsize;
  return p;
}

static lua_State *fuzz_newstate(void)
{
  fuzz_mem_used = 0;
  return lua_newstate(fuzz_alloc, NULL);
}

static void fuzz_openlib(lua_State *L, lua_CFunction f, const char *name)
{
  lua_pushcfunction(L, f);
  lua_pushstring(L, name);
  lua_call(L, 1, 0);
}

/* Instruction budget for script-executing targets: a count hook raises a normal Lua error once
 * the budget is spent (and on every later hook call, so a script cannot pcall its way past it).
 * Only for targets that run in the interpreter: the library is built WITHOUT
 * LUAJIT_ENABLE_CHECKHOOK, so the hook doesn't fire inside JIT-compiled traces (and with that define
 * a set hook would make every trace exit at its first guard). fuzz_exec_jit therefore sets no hook
 * and relies on the Mayhemfile timeout: to bound a looping script (a hang finding). */
#define FUZZ_HOOK_EVERY 1000
#define FUZZ_HOOK_BUDGET 2000 /* hook calls → 2M VM instructions */
static int fuzz_hook_calls;

static void fuzz_hook(lua_State *L, lua_Debug *ar)
{
  (void)ar;
  if (++fuzz_hook_calls > FUZZ_HOOK_BUDGET)
    luaL_error(L, "fuzz instruction budget exhausted");
}

static void fuzz_sethook(lua_State *L)
{
  fuzz_hook_calls = 0;
  lua_sethook(L, fuzz_hook, LUA_MASKCOUNT, FUZZ_HOOK_EVERY);
}

/* Libraries a fuzzed SCRIPT may use: no io/os/package/debug/ffi (filesystem, processes, raw
 * memory) and no bytecode loading (LuaJIT does not verify bytecode; running malicious bytecode
 * crashes by design). print is silenced. */
static const char fuzz_sandbox_prelude[] =
  "local l = load\n"
  "load = function(c, n, m, ...) return l(c, n, 't', ...) end\n"
  "loadstring = function(s, n) return l(s, n, 't') end\n"
  "dofile, loadfile = nil, nil\n"
  "print = function() end\n";

static int fuzz_open_script_libs(lua_State *L)
{
  fuzz_openlib(L, luaopen_base, "");
  fuzz_openlib(L, luaopen_string, LUA_STRLIBNAME);
  fuzz_openlib(L, luaopen_table, LUA_TABLIBNAME);
  fuzz_openlib(L, luaopen_math, LUA_MATHLIBNAME);
  fuzz_openlib(L, luaopen_bit, LUA_BITLIBNAME);
  fuzz_openlib(L, luaopen_jit, LUA_JITLIBNAME);
  if (luaL_loadbuffer(L, fuzz_sandbox_prelude, sizeof(fuzz_sandbox_prelude) - 1, "=prelude") ||
      lua_pcall(L, 0, 0, 0))
    abort(); /* the prelude is ours: failing here is a harness bug */
  return 0;
}

#endif
