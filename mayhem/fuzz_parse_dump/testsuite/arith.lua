local s = 0
for i = 1, 1000 do s = s + i * i end
print(s, math.floor(-3.5), 2^10, 10 % 3, -7 % 3)
print(bit.band(0xff00, 0x0ff0), bit.lshift(1, 31), bit.tohex(255))
