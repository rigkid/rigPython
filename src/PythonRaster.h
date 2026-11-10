#pragma once

/**
 * @file PythonRaster.h
 * @brief Run a user Python script over one RGBA raster (the DRAW filter core).
 * @details The host (RigVJ's Python layer bridge) owns scaling, fallback
 * pictures and error display; this file owns the interpreter side only: it
 * feeds the script its buffers, caches the compiled code, and keeps each
 * script's variables alive between frames so counters and trails work.
 *
 * The script runs with these names prepared:
 * - `w`, `h`: picture size in pixels; `time`: seconds; `frame`: frame count.
 * - `src`: the incoming picture as bytes (read-only), `out`: a bytearray
 *   that STARTS AS A COPY of `src` and is read back after the script ends.
 * - `get_src(x, y)` / `get(x, y)`: read one pixel as `(r, g, b, a)`.
 * - `set(x, y, r, g, b, a=255, size=1)`: paint a square (values clamp to 0..255).
 * - `fill(r, g, b, a=255)`: paint the whole picture one colour.
 * Out-of-range reads return `(0, 0, 0, 0)`; out-of-range writes are ignored,
 * so beginner scripts do not crash on edges. `print()` output is discarded
 * while drawing live. Defining variables at top level keeps them for the
 * next frame (per `key`) until the script text changes.
 */

#include <cstdint>
#include <string>

namespace rigkit {
namespace python {

/// One frame of raster to run a script over. `out` must point at w*h*4
/// writable RGBA bytes, prefilled by the caller (usually a copy of `src`).
struct RasterView {
	const uint8_t* src = nullptr; ///< Incoming RGBA bytes (w*h*4).
	uint8_t* out = nullptr;		  ///< Output RGBA bytes (w*h*4), script result lands here.
	int w = 0;					  ///< Picture width in pixels.
	int h = 0;					  ///< Picture height in pixels.
	float time = 0.f;			  ///< Seconds since the host clock started.
	int frame = 0;				  ///< Host frame counter for this layer.
};

/**
 * @brief Compile (once) and run `script` over `view`.
 * @param key Stable id of the layer (RigVJ: the step id). Selects the
 * persistent variable set and the compiled-code cache slot; changing the
 * script text under the same key resets both.
 * @param err On failure, the Python traceback (or why no interpreter ran).
 * @return True when the script ran and `view.out` holds its result. On
 * false `view.out` is left untouched so the caller can fall back.
 */
bool runRasterScript(const std::string& script, uint32_t key, const RasterView& view,
					 std::string& err);

/// Drop the persistent variables and compiled code kept for `key`.
void clearRasterScript(uint32_t key);

} // namespace python
} // namespace rigkit
