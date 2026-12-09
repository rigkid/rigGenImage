#include "app.h"

#include "rendering/U_gladGlfw.h"
#include "core/RigKitEngine.h"
#include "core/pack/MPack.h"
#include "core/util/CommandLineArgs.h"
#include "packs/rigComponent/src/rigComponent.h"
#include "packs/rigSystems/src/rigSystems.h"
#include "GenImagePanel.h"
#include "Mui.h"
#include "rigGenImage.h"
#include "rigImGui.h"

#include <cstdlib>
#include <iostream>
#include <spdlog/spdlog.h>

void GenImageGuiApp::parseCommandLineArgs(const rigkit::CommandLineArgs& args) {
	IApp::parseCommandLineArgs(args);
	if (args.hasFlag("smoke") || args.hasFlag("smoke-genimage")) {
		m_smoke = true;
	}
	if (args.hasFlag("help") || args.hasFlag("h")) {
		std::cout << "example-gui - windowed GUI for rigGenImage\n\n"
				  << "  --smoke   Verify setup and panel creation, then exit 0\n"
				  << "  --help\n\n"
				  << "Stays open even when HF_TOKEN is unset; set HF_TOKEN in the environment\n"
				  << "to enable the Hugging Face cloud backend.\n";
		std::exit(0);
	}
}

void GenImageGuiApp::setup() {
	spdlog::info("example-gui (rigGenImage)");
	auto* packs = m_engine->getPackManager();
	if (!packs) {
		m_failed = true;
		return;
	}
	packs->registerPack<rigkit::rigComponent>();
	packs->registerPack<rigkit::rigSystems>();
	packs->registerPack<rigkit::rigImGui>();
	packs->registerPack<rigkit::rigGenImage>();
	packs->initAll();
	packs->setupAll();
	m_gen = packs->getPack<rigkit::rigGenImage>();

	if (auto* mui = rigkit::rigImGui::mui(m_engine)) {
		if (auto* wm = mui->getWindowManager()) {
			m_panel = wm->createWindow<GenImagePanel>(m_gen).get();
			wm->showWindow("Generate Image");
		}
	}
	if (!m_gen || !m_panel) {
		spdlog::error("example-gui: failed to create Generate Image panel");
		m_failed = true;
	}

	if (m_smoke) {
		if (m_gen) {
			const auto* backend = m_gen->service().activeBackend();
			const auto st = backend ? backend->status() : rigkit::GenImageBackendStatus{};
			spdlog::info("example-gui --smoke: backend='{}' available={} reason='{}'", st.backendId,
						 st.available, st.unavailableReason);
		}
		if (auto* win = m_engine->getWindow()) {
			glfwSetWindowShouldClose(win, GLFW_TRUE);
		}
	}
}

void GenImageGuiApp::update(float) {
	if (m_panel) {
		m_panel->poll();
	}
}

void GenImageGuiApp::exit() {
	if (m_panel) {
		m_panel->releaseImage();
	}
}
