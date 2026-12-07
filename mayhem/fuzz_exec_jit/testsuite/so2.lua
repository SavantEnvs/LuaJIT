local t = {}
local function deep(n, ...) if n == 0 then return select('#', ...) end return deep(n - 1, n, ...) end
for i = 1, 300 do t[i] = pcall(deep, i * 10) end
local function grow(n) local a, b, c, d, e, f, g, h = n, n, n, n, n, n, n, n; if n > 0 then return grow(n - 1) + a end return 0 end
for i = 1, 50 do pcall(grow, 100000) end
local mt = setmetatable({}, {__index = function(t, k) return t[k + 1] end})
print(pcall(function() return mt[1] end))
local s = string.rep("a", 1000)
for i = 1, 100 do s = s:gsub("a", "b", 3) end
print(#s, string.format("%5.1f %s %q", 1.25, s:sub(1, 4), "x\0y"))
