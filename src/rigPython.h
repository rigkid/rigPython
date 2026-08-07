#pragma once

#include <string>
#include <vector>

#include "core/pack/IPack.h"

namespace rigkit {

/**
 * @brief Embedded Python host for artist sketches.
 * @details When CMake finds Python3 Development.Embed, `available()` is true and
 * `eval` / `runFile` execute source. Opt-in / desktop-first on Pi.
 */
class rigPython : public IPack {
  public:
	rigPython();
	bool init() override;
	void setup() override;
	void cleanup() override;

	/** @brief True when an interpreter is linked and initialized. */
	bool available() const { return m_available; }

	/** @brief Extra import paths (e.g. `<exeDir>/data/lib`). Applied on init. */
	void addLibPath(const std::string& path);
	const std::vector<std::string>& libPaths() const { return m_libPaths; }

	/**
	 * @brief Execute a Python source string in the main module.
	 * @return false on failure (see `lastError()` / `lastStdout()` still may hold text).
	 */
	bool eval(const std::string& code);

	/** @brief Read a UTF-8 file and `eval` it. */
	bool runFile(const std::string& path);

	const std::string& lastError() const { return m_lastError; }
	const std::string& lastStdout() const { return m_lastStdout; }

  private:
	bool ensureInterpreter();
	void applyLibPaths();
	bool runPyString(const std::string& code);

	bool m_available = false;
	bool m_started = false;
	std::vector<std::string> m_libPaths;
	std::string m_lastError;
	std::string m_lastStdout;
};

} // namespace rigkit
