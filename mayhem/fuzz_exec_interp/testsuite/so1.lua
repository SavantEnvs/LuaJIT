local function up(n) if n > 0 then return up(n - 1) + 1 end return 0 end
for i = 1, 100 do up(i * 50) end
local function rec(...) return rec(1, ...) end
print(pcall(rec))
local co = coroutine.wrap(function() local function r(x) return r(x + 1) + 1 end return pcall(r, 1) end)
print(co())
print(xpcall(function() local function f() return f() + 1 end return f() end, function(e) local function g(n) if n > 0 then return g(n-1) end return e end return g(20000) end))
print(pcall(getfenv, -1), pcall(setfenv, -2, {}), getfenv(0) == _G)
