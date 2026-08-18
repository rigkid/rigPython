#pragma once

#include <string>

namespace rigkit {
class MEcs;
class rigPython;
} // namespace rigkit

namespace sketch {

/**
 * @brief Inject the example `rig` module (circle / rect / line / clear).
 * @details Needs CPython embed. Helpers write ECS shapes through `rig::make*`.
 */
bool install(rigkit::rigPython& py, rigkit::MEcs* ecs, std::string* err = nullptr);

/** @brief Destroy entities spawned by the last sketch run. */
void clear();

int shapeCount();

} // namespace sketch
