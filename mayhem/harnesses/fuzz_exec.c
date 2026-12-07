/* Run fuzzer-generated Lua SOURCE (mode "t") on the LuaJIT VM.
 * Built twice: fuzz_exec_jit (JIT on, hotloop=1/hotexit=1 so nearly every loop is traced and
 * every side exit compiled: lj_record, lj_snap, lj_opt_*, lj_asm, lj_trace) and fuzz_exec_interp
 * (-DFUZZ_JIT_OFF: interpreter only, deterministic stack/err/metamethod paths). Both reach the
 * stack-overflow handling in lj_state.c/lj_err.c via deep recursion, coroutines and xpcall.
 * Only the interpreter build arms the count hook; the JIT build is bounded by the Mayhemfile
 * timeout:, so a script that loops forever there is an ordinary timeout finding. */
#include "fuzz_common.h"

static const char jit_prelude[] =
#ifdef FUZZ_JIT_OFF
  "jit.off()\n";
#else
  "jit.on()\n"
  "jit.opt.start(3, 'hotloop=1', 'hotexit=1', 'tryside=1', 'recunroll=2', 'callunroll=2')\n";
#endif

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  lua_State *L = fuzz_newstate();
  if (!L) return 0;
  fuzz_open_script_libs(L);
#ifdef FUZZ_JIT_OFF
  luaJIT_setmode(L, 0, LUAJIT_MODE_ENGINE | LUAJIT_MODE_OFF);
#endif
  if (luaL_loadbuffer(L, jit_prelude, sizeof(jit_prelude) - 1, "=jit") || lua_pcall(L, 0, 0, 0))
    abort();
  /* Keep jit.* out of the script's reach after setup: jit.on/off/flush would let one input switch
   * the engine this target is meant to pin. */
  lua_pushnil(L);
  lua_setglobal(L, "jit");
  if (luaL_loadbufferx(L, (const char *)data, size, "=fuzz", "t") == 0) {
#ifdef FUZZ_JIT_OFF
    fuzz_sethook(L); /* instruction budget; the JIT build has none, so trace bodies run (fuzz_common.h) */
#endif
    lua_pcall(L, 0, 0, 0);
  }
  lua_close(L);
  return 0;
}
