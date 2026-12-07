jit.opt.start("hotloop=1")
local function fib(n) if n < 2 then return n end return fib(n-1) + fib(n-2) end
local acc = {}
for i = 1, 200 do acc[#acc + 1] = (i * 3) % 7 end
local s = 0; for i = 1, #acc do s = s + acc[i] end
print(fib(20), s, jit.status() ~= nil)
local f = loadstring("return function(x) return x * 2 + 1 end")()
local bc = string.dump(f)
print(loadstring(bc)(20), #bc > 0)
