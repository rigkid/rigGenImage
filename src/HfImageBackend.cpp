#include "HfImageBackend.h"

#include "GenImageModels.h"

#include <cstdlib>
#include <mutex>

#if defined(RIGGENIMAGE_HAS_CURL)
#include "HfImageClient.h"
#endif

namespace rigkit {
namespace {

std::mutex g_hfTokenMu;
std::string g_hfSessionToken;

std::string envToken() {
	const char* t = std::getenv("HF_TOKEN");
	return (t && t[0] != '\0') ? std::string(t) : std::string{};
}

} // namespace

void HfImageBackend::setSessionToken(std::string token) {
	std::lock_guard<std::mutex> lock(g_hfTokenMu);
	g_hfSessionToken = std::move(token);
}

bool HfImageBackend::hasSessionToken() {
	std::lock_guard<std::mutex> lock(g_hfTokenMu);
	return !g_hfSessionToken.empty();
}

bool HfImageBackend::hasEnvToken() {
	return !envToken().empty();
}

std::string HfImageBackend::effectiveToken() {
	{
		std::lock_guard<std::mutex> lock(g_hfTokenMu);
		if (!g_hfSessionToken.empty()) {
			return g_hfSessionToken;
		}
	}
	return envToken();
}

GenImageBackendStatus HfImageBackend::status() const {
	GenImageBackendStatus st;
	st.backendId = id();
	st.label = "Hugging Face (cloud)";
	st.cloud = true;
	st.actualDevice = "router.huggingface.co";
#if defined(RIGGENIMAGE_HAS_CURL)
	if (!effectiveToken().empty()) {
		st.available = true;
		st.actualBackend = "cloud-https";
	} else {
		st.actualBackend = "unavailable";
		st.unavailableReason = "HF_TOKEN not set";
	}
#else
	st.actualBackend = "unavailable";
	st.unavailableReason = "rigGenImage was built without libcurl";
#endif
	return st;
}

bool HfImageBackend::supportsMode(GenImageMode mode) const {
	(void)mode;
	return true;
}

std::string HfImageBackend::modelLabel(GenImageMode mode) const {
	std::string model;
	if (mode == GenImageMode::ImageToImage) {
		model = m_prefs.editModel;
	} else if (mode == GenImageMode::Inpaint) {
		model = m_prefs.fillModel;
	} else {
		model = m_prefs.model;
	}
	return model.empty() ? genImageDefaultModel(mode) : model;
}

std::string HfImageBackend::validate(const GenImageRequest& req) const {
	const std::string model = req.model.empty() ? modelLabel(req.mode) : req.model;
	if (!genImageModelSupportsMode(model, req.mode)) {
		return "Model does not support this mode";
	}
	return {};
}

GenImageBackendResult HfImageBackend::generate(const GenImageRequest& req,
											   const GenImageJobControl& job) {
	GenImageBackendResult out;
	out.actualBackend = "cloud-https";
	out.actualDevice = "router.huggingface.co";
#if defined(RIGGENIMAGE_HAS_CURL)
	GenImageRequest call = req;
	if (call.model.empty()) {
		call.model = modelLabel(call.mode);
	}
	job.progress("Generating (Hugging Face)...");
	const HfImageClientResponse res = HfImageClient::generate(call);
	out.ok = res.ok;
	out.error = res.error;
	out.bytes = res.bytes;
	out.seed = req.seed;
	if (!res.ok && out.error.empty()) {
		out.error = "generation failed";
	}
#else
	(void)req;
	(void)job;
	out.actualBackend = "unavailable";
	out.error = "rigGenImage was built without libcurl";
#endif
	return out;
}

} // namespace rigkit
