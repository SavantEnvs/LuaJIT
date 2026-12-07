local t = {5, 2, 8, 1, 9}
table.sort(t); print(table.concat(t, ","))
table.insert(t, 1, 0); table.remove(t); print(table.concat(t, " "), #t)
local mt = setmetatable({}, {__index = function(_, k) return k * 2 end})
print(mt[21], rawget(mt, 21), select("#", 1, nil, 3), unpack({1, 2, 3}))
