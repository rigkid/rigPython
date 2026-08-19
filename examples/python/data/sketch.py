# sketch.py — pages stack downward; drag to pan, wheel to zoom.
# Edit in the Code Editor, then Reload.
# rotate() is radians (same as Graphics / glm).
from rig import *
import math

print("rigPython", 2 + 2)

page(520, 380)
cx, cy = 260.0, 190.0
n = 16

pushMatrix()
translate(cx, cy)
stroke(0.22, 0.24, 0.30)
strokeWidth(2)
noFill()
for i in range(n):
    line(0, 0, 130, 0)
    rotate(math.tau / n)
popMatrix()

noStroke()
for i in range(n):
    a = i * (math.tau / n)
    t = i / n
    fill(0.20 + 0.55 * t, 0.42 + 0.25 * (1.0 - t), 0.95)
    circle(cx + math.cos(a) * 130, cy + math.sin(a) * 130, 20)

fill(0.95, 0.52, 0.22)
circle(cx, cy, 42)

page(520, 380)
fill(0.22, 0.38, 0.72)
star(260, 190, 88, 36, 5, -18)
noFill()
stroke(0.18, 0.20, 0.24)
strokeWidth(2)
regularPolygon(260, 190, 130, 6, 30)
triangle(260, 86, 318, 248, 202, 248)
