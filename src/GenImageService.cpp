#include "GenImageService.h"

#include "core/json.h"
#include "core/util/AppPaths.h"
#include "GenImageModels.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <spdlog/spdlog.h>
#include <thread>

namespace rigkit {
namespace {

std::string sanitizeStem(std::string s) {
	for (char& c : s) {
		if (c < 32 || c == '<' || c == '>' || c == ':' || c == '"' || c == '/' || c == '\\' ||
			c == '|' || c == '?' || c == '*') {
			c = '_';
		}
	}
	while (!s.empty() && (s.back() == ' ' || s.back() == '.')) {
		s.pop_back();
	}
	if (s.size() > 48) {
		s.resize(48);
	}
	if (s.empty()) {
		s = "gen";
	}
	return s;
}

} // namespace

GenImageService::~GenImageService() {
	cancel();
	// Wait briefly so a detached worker does not touch a destroyed mutex or backend.
	for (int i = 0; i < 50; ++i) {
		if (!busy()) {
			break;
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(100));
	}
}

void GenImageService::addBackend(std::unique_ptr<IGenImageBackend> backend) {
	if (!backend || busy()) {
		return;
	}
	const std::string id = backend->id();
	for (auto& existing : m_backends) {
		if (existing->id() == id) {
			existing = std::move(backend);
			return;
		}
	}
	m_backends.push_back(std::move(backend));
}

std::vector<IGenImageBackend*> GenImageService::backends() const {
	std::vector<IGenImageBackend*> out;
	out.reserve(m_backends.size());
	for (const auto& b : m_backends) {
		out.push_back(b.get());
	}
	return out;
}

IGenImageBackend* GenImageService::backend(const std::string& id) const {
	for (const auto& b : m_backends) {
		if (b->id() == id) {
			return b.get();
		}
	}
	return nullptr;
}

IGenImageBackend* GenImageService::activeBackend() const {
	if (!m_prefs.backend.empty()) {
		if (auto* chosen = backend(m_prefs.backend)) {
			return chosen;
		}
	}
	IGenImageBackend* firstCloud = nullptr;
	for (const auto& b : m_backends) {
		const GenImageBackendStatus st = b->status();
		if (!st.available) {
			continue;
		}
		if (!st.cloud) {
			return b.get();
		}
		if (!firstCloud) {
			firstCloud = b.get();
		}
	}
	if (firstCloud) {
		return firstCloud;
	}
	return m_backends.empty() ? nullptr : m_backends.front().get();
}

bool GenImageService::busy() const {
	std::lock_guard lock(m_mu);
	return m_busy;
}

std::string GenImageService::statusText() const {
	std::lock_guard lock(m_mu);
	return m_status;
}

void GenImageService::setStatus(std::string text) {
	std::lock_guard lock(m_mu);
	m_status = std::move(text);
}

void GenImageService::cancel() {
	m_cancel = true;
	std::lock_guard lock(m_mu);
	if (m_busy) {
		m_status = "Cancelling...";
	}
}

bool GenImageService::poll(GenImageResult& out) {
	std::lock_guard lock(m_mu);
	if (!m_haveResult) {
		return false;
	}
	out = std::move(m_result);
	m_haveResult = false;
	m_result = {};
	return true;
}

std::string GenImageService::makeOutputStem(const GenImageRequest& req) const {
	namespace fs = std::filesystem;
	std::string dir = m_outputDir;
	if (dir.empty()) {
		dir = AppPaths::joinPath(AppPaths::getUserDataDir(), "genimage");
	}
	std::error_code ec;
	fs::create_directories(dir, ec);
	const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
	const std::string stem = sanitizeStem(req.prompt) + "-" + std::to_string(stamp);
	return AppPaths::joinPath(dir, stem);
}

bool GenImageService::writeOutputs(const GenImageRequest& req, const GenImageBackendResult& run,
								   GenImageResult& result) {
	namespace fs = std::filesystem;
	const std::string stem = makeOutputStem(req);
	const std::string pngPath = stem + ".png";
	const std::string jsonPath = stem + ".json";

	{
		std::ofstream out(pngPath, std::ios::binary);
		if (!out) {
			result.error = "cannot write " + pngPath;
			return false;
		}
		out.write(reinterpret_cast<const char*>(run.bytes.data()),
				  static_cast<std::streamsize>(run.bytes.size()));
	}

	json side = {{"prompt", req.prompt},
				 {"negativePrompt", req.negativePrompt},
				 {"model", req.model},
				 {"backend", result.backendId},
				 {"actualBackend", result.actualBackend},
				 {"actualDevice", result.actualDevice},
				 {"width", req.width},
				 {"height", req.height},
				 {"steps", req.steps},
				 {"cfgScale", req.cfgScale},
				 {"seed", result.seed},
				 {"mode", static_cast<int>(req.mode)},
				 {"strength", req.strength},
				 {"png", fs::path(pngPath).filename().string()}};
	{
		std::ofstream out(jsonPath);
		if (out) {
			out << side.dump(2);
		}
	}

	result.ok = true;
	result.pngPath = pngPath;
	result.sidecarPath = jsonPath;
	result.layerName = sanitizeStem(req.prompt);
	return true;
}

bool GenImageService::submit(GenImageRequest req) {
	if (req.prompt.empty()) {
		setStatus("Empty prompt");
		return false;
	}
	IGenImageBackend* be = req.backendId.empty() ? activeBackend() : backend(req.backendId);
	if (!be) {
		setStatus(req.backendId.empty() ? "No image backend registered"
										: "Unknown backend: " + req.backendId);
		return false;
	}
	const GenImageBackendStatus st = be->status();
	if (!st.available) {
		setStatus(st.label + ": " + st.unavailableReason);
		return false;
	}
	if (!be->supportsMode(req.mode)) {
		setStatus(st.label + " does not support this mode");
		return false;
	}
	const auto* cap = genImageCapability(req.mode);
	if (cap->needsSource && req.sourcePng.empty()) {
		setStatus("Source image required");
		return false;
	}
	if (cap->needsMask && req.maskPng.empty()) {
		setStatus("Selection mask required for inpaint");
		return false;
	}
	if (const std::string why = be->validate(req); !why.empty()) {
		setStatus(why);
		return false;
	}
	{
		std::lock_guard lock(m_mu);
		if (m_busy) {
			return false;
		}
		if (req.width <= 0) {
			req.width = m_prefs.width;
		}
		if (req.height <= 0) {
			req.height = m_prefs.height;
		}
		if (req.steps <= 0) {
			req.steps = m_prefs.steps;
		}
		if (req.strength <= 0.f) {
			req.strength = m_prefs.strength;
		}
		req.backendId = be->id();
		m_busy = true;
		m_cancel = false;
		m_haveResult = false;
		m_status = "Generating...";
	}
	std::thread([this, be, req = std::move(req)]() mutable {
		workerRun(be, std::move(req));
	}).detach();
	return true;
}

void GenImageService::finish(GenImageResult result, std::string status) {
	std::lock_guard lock(m_mu);
	m_result = std::move(result);
	m_haveResult = true;
	m_busy = false;
	m_status = std::move(status);
}

void GenImageService::workerRun(IGenImageBackend* backend, GenImageRequest req) {
	GenImageResult result;
	result.request = req;
	result.backendId = req.backendId;

	if (m_cancel) {
		result.error = "cancelled";
		finish(std::move(result), "Cancelled");
		return;
	}

	const GenImageJobControl job{m_cancel, [this](const std::string& text) { setStatus(text); }};
	const GenImageBackendResult run = backend->generate(req, job);

	if (m_cancel) {
		result.error = "cancelled";
		finish(std::move(result), "Cancelled");
		return;
	}

	const GenImageBackendStatus st = backend->status();
	result.actualBackend = run.actualBackend.empty() ? st.actualBackend : run.actualBackend;
	result.actualDevice = run.actualDevice.empty() ? st.actualDevice : run.actualDevice;
	result.seed = run.seed >= 0 ? run.seed : req.seed;

	if (!run.ok) {
		result.error = run.error.empty() ? "generation failed" : run.error;
		spdlog::warn("[rigGenImage] {}: {}", result.backendId, result.error);
		std::string status = result.error;
		finish(std::move(result), std::move(status));
		return;
	}

	if (!writeOutputs(req, run, result)) {
		std::string status = result.error;
		finish(std::move(result), std::move(status));
		return;
	}

	spdlog::info("[rigGenImage] {} ({}) wrote {}", result.backendId, result.actualBackend,
				 result.pngPath);
	finish(std::move(result), "Ready");
}

bool GenImageService::waitForResult(GenImageResult& out, int timeoutMs) {
	const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
	while (std::chrono::steady_clock::now() < deadline) {
		if (poll(out)) {
			return true;
		}
		if (!busy()) {
			// Idle with no result yet - nothing pending.
			return poll(out);
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(50));
	}
	return false;
}

} // namespace rigkit
