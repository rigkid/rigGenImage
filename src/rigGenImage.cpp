#include "rigGenImage.h"

#include "core/RigKitEngine.h"
#include "core/pack/PackRegistry.h"
#include "core/util/AppPaths.h"
#include "core/util/MSettings.h"
#include "ecs/MEcs.h"
#include "ecs/SystemRegistry.h"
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
	auto* ecs = engine->getECSManager();
	if (!ecs) {
		return;
	}

	m_service.setOutputDir(AppPaths::joinPath(AppPaths::getUserDataDir(), "genimage"));

	if (auto* settings = engine->getSettingsManager()) {
		settings->registerPreferences("rigGenImage.gen", "rigGenImage", &m_service.prefs(), nullptr,
									  "AI");
		settings->clearDirty();
	}

	ecs->registerSystem("SGenImageTrigger", SystemPhase::Update, [this](MEcs& e, float dt) {
		ecs::SGenImageTrigger(e, dt, m_service, m_triggerByEntity, m_sourceFn, m_doneFn);
	});

	spdlog::info("[rigGenImage] setup - out='{}' backends={} (SGenImageTrigger)",
				 m_service.outputDir(), m_service.backends().size());
}

void rigGenImage::cleanup() {
	m_service.cancel();
	m_triggerByEntity.clear();
	m_sourceFn = {};
	m_doneFn = {};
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
