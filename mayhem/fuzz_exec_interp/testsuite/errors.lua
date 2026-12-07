local function rec(n) return 1 + rec(n + 1) end
local ok, err = pcall(rec, 1)
print(ok, (err:gsub("^.-:%d+: ", "")))
local co = coroutine.create(function(a) local b = coroutine.yield(a + 1); return b * 2 end)
print(coroutine.resume(co, 1)); print(coroutine.resume(co, 10)); print(coroutine.status(co))
print(xpcall(function() error({code = 7}) end, function(e) return e.code end))
print(pcall(getfenv, -1))
print(getfenv(1) == _G, select(2, pcall(error, "boom", 0)))
