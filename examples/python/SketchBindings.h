#pragma once

#include <string>

namespace rigkit {
class MEcs;
class rigPython;
} // namespace rigkit

namespace sketch {

/**
 * @brief Inject the example `rig` module - retained style, then ECS shapes.
 * @details Needs CPython embed. Wrappers over `rig/sketch.h` plus page
 * placement (`makePage` / `setPage` / `placeOnPage` / `clearPages`) which
 * stays here so the sketch layer does not depend on rigProject.
 */
bool install(rigkit::rigPython& py, rigkit::MEcs* ecs, std::string* err = nullptr);

/** @brief Destroy entities spawned by the last sketch run and reset style. */
void clear();

int shapeCount();

} // namespace sketch
