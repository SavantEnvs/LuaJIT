local ffi = require("ffi")
ffi.cdef[[ typedef struct { int a; double b; char c[3]; } pt_t; ]]
print(ffi.sizeof("pt_t"), ffi.alignof("pt_t"), ffi.offsetof("pt_t", "c"), tostring(ffi.typeof("int[4]")))
local buf = require("string.buffer")
local v = buf.decode(buf.encode({1, "two", {x = 3}, true}))
print(v[1], v[2], v[3].x, v[4], #buf.encode("hello"))
print(tostring(1/0), tostring(-0.0), string.format("%.14g", 0.1), 2^53)
