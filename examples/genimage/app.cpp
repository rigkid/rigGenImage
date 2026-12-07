#include "app.h"

#include "rendering/U_gladGlfw.h"
#include "core/RigKitEngine.h"
#include "core/pack/MPack.h"
#include "core/util/CommandLineArgs.h"
#include "rigGenImage.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <spdlog/spdlog.h>

void GenImageApp::parseCommandLineArgs(const rigkit::CommandLineArgs& args) {
	IApp::parseCommandLineArgs(args);
	if (args.hasFlag("smoke") || args.hasFlag("smoke-genimage")) {
		m_smoke = true;
	}
	if (const auto p = args.getValue("prompt")) {
		m_prompt = *p;
	}
	if (const auto o = args.getValue("out")) {
		m_outPath = *o;
	}
	if (const auto b = args.getValue("backend")) {
		m_backendId = *b;
	}
	if (args.hasFlag("help") || args.hasFlag("h")) {
		std::cout
			<< "example-genimage - rigGenImage CLI / smoke\n\n"
			<< "  --smoke              Skip the live call when no backend is available (exit 0)\n"
			<< "  --prompt <text>      Generation prompt\n"
			<< "  --backend <id>       Backend id (default: first available local, then hf)\n"
			<< "  --out <file.png>     Copy result PNG here\n"
			<< "  --help\n\n"
			<< "Only the cloud backend is registered here; it needs HF_TOKEN and libcurl\n"
			<< "(~$0.003 / FLUX.1-schnell).\n";
		std::exit(0);
	}
}

bool GenImageApp::runSmokeOrCli() {
	if (!m_gen) {
		spdlog::error("example-genimage: missing rigGenImage");
		return false;
	}
	auto& svc = m_gen->service();

	rigkit::IGenImageBackend* backend =
		m_backendId.empty() ? svc.activeBackend() : svc.backend(m_backendId);
	const rigkit::GenImageBackendStatus status =
		backend ? backend->status() : rigkit::GenImageBackendStatus{};
	spdlog::info("example-genimage: backend '{}' available={} actual={} device='{}'",
				 backend ? status.backendId : "(none)", status.available, status.actualBackend,
				 status.actualDevice);
	if (!backend || !status.available) {
		const std::string why = backend ? status.unavailableReason : "no backend registered";
		if (m_smoke) {
			spdlog::info("example-genimage --smoke: backend unavailable ({}) - skip (ok)", why);
			return true;
		}
		spdlog::error("example-genimage: backend unavailable ({}); pass --smoke to skip", why);
		return false;
	}

	rigkit::GenImageRequest req;
	req.backendId = backend->id();
	req.prompt = m_prompt;
	req.width = svc.prefs().width;
	req.height = svc.prefs().height;
	req.steps = svc.prefs().steps;
	if (!svc.submit(std::move(req))) {
		spdlog::error("example-genimage: submit failed ({})", svc.statusText());
		return false;
	}

	rigkit::GenImageResult result;
	if (!svc.waitForResult(result, 300000)) {
		spdlog::error("example-genimage: timed out ({})", svc.statusText());
		return false;
	}
	if (!result.ok) {
		spdlog::error("example-genimage: {}", result.error);
		return false;
	}
	spdlog::info("example-genimage: {} ({} on {}, seed {})", result.pngPath, result.actualBackend,
				 result.actualDevice, result.seed);

	if (!m_outPath.empty()) {
		namespace fs = std::filesystem;
		std::error_code ec;
		fs::create_directories(fs::path(m_outPath).parent_path(), ec);
		fs::copy_file(result.pngPath, m_outPath, fs::copy_options::overwrite_existing, ec);
		if (ec) {
			spdlog::error("example-genimage: copy to '{}' failed: {}", m_outPath, ec.message());
			return false;
		}
		spdlog::info("example-genimage: copied to {}", m_outPath);
	}
	return true;
}

void GenImageApp::setup() {
	spdlog::info("example-genimage");
	auto* packs = m_engine->getPackManager();
	if (!packs) {
		m_failed = true;
		return;
	}
	packs->registerPack<rigkit::rigGenImage>();
	packs->initAll();
	packs->setupAll();
	m_gen = packs->getPack<rigkit::rigGenImage>();

	m_failed = !runSmokeOrCli();
	if (auto* win = m_engine->getWindow()) {
		glfwSetWindowShouldClose(win, GLFW_TRUE);
	}
}
