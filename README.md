# rigPython


![preview](examples/python/img/preview.png)


Embedded **Python** host for artist sketches (`sketch.py`).

## Status

CPython **Development.Embed** is linked when CMake finds it (`RIGPYTHON_EMBED=ON`,
default). Then `available()` is true and `eval` / `runFile` run source. If Python
headers/libs are missing, the pack still builds and `available()` stays false —
no fake eval.

## Usage

```cpp
auto py = std::make_shared<rigkit::rigPython>();
packs->registerPack(py);
// after init/setup:
if (py->available()) {
	py->addLibPath(AppPaths::getDataDir());
	py->runFile(AppPaths::joinPath(AppPaths::getDataDir(), "sketch.py"));
}
```

The hero puts the sketch on a `CCode` entity (language `python`). **rigCodeEditor**
mirrors that buffer; Reload evals it. A tiny example `rig` module (`circle` /
`rect` / `line` / `clear`) writes ECS shapes. Product packs do the same for
their own helpers (`rigcad`).

## Hero

```bash
cmake -S packs/rigPython/examples/python -B packs/rigPython/examples/python/build
cmake --build packs/rigPython/examples/python/build
./packs/rigPython/examples/python/build/bin/python --smoke
```

`--smoke` runs `data/sketch.py`, requires spawned shapes, and exits.
`--screenshot[=PATH]` writes a framebuffer PNG (used for this README).

## Pi note

Desktop-first. Linking a full CPython on Raspberry Pi is optional and heavy —
keep off lean install apps; gate on `available()`.

## License

MIT.

[API/docs](https://rigkid.github.io/rigPython/)
