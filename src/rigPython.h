#pragma once

#include <string>
#include <vector>
#include "core/pack/IPack.h"

namespace rigkit {

/**
 * @brief Embedded Python host for artist sketches and host script windows.
 * @details When CMake finds Python3 Development.Embed, `available()` is true and
 * `eval` / `runFile` / `runSource` execute source. Opt-in / desktop-first on Pi.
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
	 * @brief Execute a Python source string in `__main__`.
	 * @details Sketch hosts use this so successive reloads share module state.
	 * Tracebacks name `<string>`. Replaces `lastStdout` / `lastError` for this run.
	 */
	bool eval(const std::string& code);

	/**
	 * @brief Run @p code as its own module, compiled under @p filename.
	 * @details Globals do not leak into the next play. Tracebacks use @p filename.
	 * Empty @p filename falls back to `<script>`.
	 */
	bool runSource(const std::string& code, const std::string& filename);

	/** @brief Read a UTF-8 file and `runSource` it under that path. */
	bool runFile(const std::string& path);

	/**
	 * @brief Read a Unicode string from `__main__` after `eval`.
	 * @details Empty / missing / non-str returns false and leaves @p out unchanged.
	 * Does nothing useful after `runSource` (isolated module). No embed: false.
	 */
	bool getMainString(const char* name, std::string& out) const;

	const std::string& lastError() const { return m_lastError; }
	const std::string& lastStdout() const { return m_lastStdout; }

  private:
	bool ensureInterpreter();
	void applyLibPaths();
	bool runPyString(const std::string& code);
	bool runIsolated(const std::string& code, const std::string& filename);

	bool m_available = false;
	bool m_started = false;
	std::vector<std::string> m_libPaths;
	std::string m_lastError;
	std::string m_lastStdout;
};

} // namespace rigkit
