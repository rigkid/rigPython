# python hero

Sketch runner for **rigPython**. Seeds a `CCode` buffer from
`<exeDir>/data/sketch.py`, opens it in **rigCodeEditor**, and evals that text
on Reload. The sketch uses retained `fill` / `stroke` (and a matrix stack) then
`circle` / `line`; each call writes an ECS shape. `page(w, h)` is `rig::makePage`;
`setPage(index)` moves later shapes onto that page (**rigProject** `rig/pages.h`). Drag the canvas
to pan, wheel to zoom. The **Pages** window lists boards and switches Scroll vs
One page. PDF emit is **rigPdf**. Coverage of
the Graphics / `rigDraw` surface, not another tool's API.

```bash
cmake -S . -B build
cmake --build build
./build/bin/python --smoke
./build/bin/python --screenshot=img/preview.png
# or: powershell -File ./capture-preview.ps1
```

See [pack README](../../README.md).
