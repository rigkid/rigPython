# sketch.py — 2D scene for the python hero
# Edit in the Code Editor, then Reload.
import math

print("rigPython", 2 + 2)

cx, cy = 780.0, 340.0
n = 16
for i in range(n):
    a = i * (math.tau / n)
    x = cx + math.cos(a) * 168
    y = cy + math.sin(a) * 168
    t = i / n
    rig.line(cx, cy, x, y, 0.22, 0.24, 0.30)
    rig.circle(x, y, 26, 0.20 + 0.55 * t, 0.42 + 0.25 * (1.0 - t), 0.95)

rig.circle(cx, cy, 54, 0.95, 0.52, 0.22)
