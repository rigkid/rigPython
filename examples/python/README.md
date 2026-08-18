# python hero

Sketch runner for **rigPython**. Seeds a `CCode` buffer from
`<exeDir>/data/sketch.py`, opens it in **rigCodeEditor**, and evals that text
on Reload. The sketch calls `rig.circle` / `rig.line` to spawn ECS shapes.

```bash
cmake -S . -B build
cmake --build build
./build/bin/python --smoke
./build/bin/python --screenshot=img/preview.png
# or: powershell -File ./capture-preview.ps1
```

See [pack README](../../README.md).
