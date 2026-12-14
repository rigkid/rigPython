#include "app.h"
#include "core/RigKitEngine.h"
#include "core/util/CommandLineArgs.h"

#include <memory>

int main(int argc, char* argv[]) {
	auto app = std::make_unique<PythonApp>();
	auto* raw = app.get();
	const bool headless = rigkit::CommandLineArgs(argc, argv).hasFlag("smoke");
	rigkit::RigKitEngine engine(std::move(app), {}, argc, argv, headless);
	engine.run();
	return raw->smokeFailed() ? 1 : 0;
}
