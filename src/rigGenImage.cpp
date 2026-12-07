#include "rigGenImage.h"

#include "core/RigKitEngine.h"
#include "core/pack/PackRegistry.h"
#include "core/util/AppPaths.h"
#include "core/util/MSettings.h"
#include "HfImageBackend.h"

#include <spdlog/spdlog.h>

namespace rigkit {

rigGenImage::rigGenImage() : IPack("rigGenImage") {}

bool rigGenImage::init() {
	// Trunk first: dependent leaf packs run setup() after this one and add their backends.
	m_service.addBackend(std::make_unique<HfImageBackend>(m_service.prefs()));
	spdlog::info("[rigGenImage] init");
	return true;
}

void rigGenImage::setup() {
	auto* engine = getEngine();
	if (!engine) {
		return;
	}

	m_service.setOutputDir(AppPaths::joinPath(AppPaths::getUserDataDir(), "genimage"));

	if (auto* settings = engine->getSettingsManager()) {
		settings->registerPreferences("rigGenImage.gen", "rigGenImage", &m_service.prefs(), nullptr,
									  "AI");
		settings->clearDirty();
	}

	spdlog::info("[rigGenImage] setup - out='{}' backends={}", m_service.outputDir(),
				 m_service.backends().size());
}

void rigGenImage::cleanup() {
	m_service.cancel();
	if (auto* engine = getEngine()) {
		if (auto* settings = engine->getSettingsManager()) {
			settings->unregisterPreferences("rigGenImage.gen");
		}
	}
}

} // namespace rigkit

namespace {
struct rigGenImageRegistrar {
	rigGenImageRegistrar() {
		rigkit::PackRegistry::instance().addFactory("rigGenImage", []() {
			return std::shared_ptr<rigkit::IPack>(std::make_shared<rigkit::rigGenImage>());
		});
	}
};
static rigGenImageRegistrar rigGenImage_auto_reg;
} // namespace
