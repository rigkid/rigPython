#pragma once

#include <string>

namespace rigkit {
class MEcs;
class rigPython;
} // namespace rigkit

namespace sketch {

/**
 * @brief Inject the example `rig` module — retained style, then ECS shapes.
 * @details Needs CPython embed. Covers the Graphics / `rigDraw` artist surface
 * (fill/stroke, matrix, path, 2D primitives) without matching another tool's
 * API. Each primitive writes an entity through `rig::make*` + `CDrawStyle`.
 * `page(w, h)` calls `rig::makePage`; later shapes use `rig::placeOnPage`.
 */
bool install(rigkit::rigPython& py, rigkit::MEcs* ecs, std::string* err = nullptr);

/** @brief Destroy entities spawned by the last sketch run and reset style. */
void clear();

int shapeCount();

} // namespace sketch
