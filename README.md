# rigPython


![preview](examples/python/img/preview.png)


Embedded **Python** host for artist sketches (`sketch.py`).

## Status

CPython **Development.Embed** is linked when CMake finds it (`RIGPYTHON_EMBED=ON`,
default). Then `available()` is true and `eval` / `runFile` run source. If Python
headers/libs are missing, the pack still builds and `available()` stays false  - 
no fake eval.

## Usage

```cpp
auto py = std::make_shared<rigkit::rigPython>();
packs->registerPack(py);
// after init/setup:
if (py->available()) {
	py->addLibPath(rigkit::appPaths::getDataDir());
	py->runFile(rigkit::appPaths::joinPath(rigkit::appPaths::getDataDir(), "sketch.py"));
}
```

The hero puts the sketch on a `CCode` entity (language `python`). **rigCodeEditor**
mirrors that buffer; Reload evals it. A tiny example `rig` module covers the
Graphics / `rigDraw` artist surface - retained `fill` / `stroke`, a matrix stack,
a path builder, then 2D primitives that write ECS shapes. `page(w, h)` is `rig::makePage` from **rigProject** (`rig/pages.h`) - any app
can add the same stacked board. Drag the canvas to pan, wheel to zoom. The
**Pages** window switches Scroll vs One page and lists boards; PDF emit is **rigPdf**. Not a 1:1 port of another tool. Product packs inject
their own helpers the same way (`rigcad`).

## Raster scripts (`PythonRaster.h`)

`runRasterScript(script, key, view, err)` runs a script over one RGBA
raster - the core behind RigVJ's **Draw: Python** layers. The script
gets `w`, `h`, `time`, `frame`, the incoming picture as `src` bytes,
an `out` bytearray prefilled with a copy of it, and helpers
`get_src(x, y)`, `get(x, y)`, `set(x, y, r, g, b, a=255, size=1)` and
`fill(r, g, b, a=255)` (out-of-range reads return black, writes are
ignored). Compiled code is cached per `key`; top-level variables
persist between frames under the same key until the script text
changes. `print()` is discarded while drawing. On failure `err`
carries the traceback and `out` is left untouched so the caller can
fall back to a last-good frame. Without the embed it returns false
with an explanation. The host owns scaling and error display; this
bridge owns only the interpreter side.

## Hero

```bash
cmake -S packs/rigPython/examples/python -B packs/rigPython/examples/python/build
cmake --build packs/rigPython/examples/python/build
./packs/rigPython/examples/python/build/bin/example-python --smoke
```

`--smoke` runs `data/sketch.py`, requires spawned shapes, and exits.
`--screenshot[=PATH]` writes a framebuffer PNG (used for this README).

## Pi note

Desktop-first. Linking a full CPython on Raspberry Pi is optional and heavy  - 
keep off lean install apps; gate on `available()`.

## License

MIT.

## Style

Format first-party `src/` and `examples/` with clang-format before commit (never `third_party/`).

```bash
./tools/format.sh
./tools/install-hooks.sh    # once per clone - pre-commit formats staged C/C++
```

Hooks only look for `clang-format` on PATH and warn, without formatting, when it is missing. Put it on PATH:

- **Windows:** install [LLVM](https://github.com/llvm/llvm-project/releases) (enable "Add LLVM to the system PATH"), or `winget install LLVM.LLVM`, then open a new shell. Confirm: `clang-format --version`.
- **macOS:** `brew install clang-format`
- **Linux:** `sudo apt install clang-format`

From a RigKit host checkout, `./tools/install-hooks.sh` wires every pack repo. Full policy: [RigKit packs Style](https://github.com/rigkid/RigKit/blob/main/packs/README.md#style).

[API/docs](https://rigkid.github.io/rigPython/)
