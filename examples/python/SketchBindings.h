#pragma once

#include <string>

namespace rigkit {
class MEcs;
class rigPython;
} // namespace rigkit

namespace sketch {

/**
 * @brief Inject the example `rig` module — Graphics-style fill/stroke, then shapes.
 * @details Needs CPython embed. Style is retained in the module; each primitive
 * writes an ECS entity through `rig::make*` with a `CDrawStyle` Paint.
 */
bool install(rigkit::rigPython& py, rigkit::MEcs* ecs, std::string* err = nullptr);

/** @brief Destroy entities spawned by the last sketch run and reset style. */
void clear();

int shapeCount();

} // namespace sketch
