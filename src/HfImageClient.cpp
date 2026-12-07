#include "HfImageClient.h"

#include "core/json.h"
#include "GenImageModels.h"

#include <chrono>
#include <cstdlib>
#include <curl/curl.h>
#include <spdlog/spdlog.h>
#include <string>
#include <thread>
#include <vector>

namespace rigkit {
namespace {

size_t writeBytes(char* ptr, size_t size, size_t nmemb, void* userdata) {
	auto* out = static_cast<std::vector<uint8_t>*>(userdata);
	const size_t n = size * nmemb;
	out->insert(out->end(), reinterpret_cast<uint8_t*>(ptr), reinterpret_cast<uint8_t*>(ptr) + n);
	return n;
}

struct CurlOnce {
	CurlOnce() { curl_global_init(CURL_GLOBAL_DEFAULT); }
	~CurlOnce() { curl_global_cleanup(); }
};
static CurlOnce g_curl;

std::string tokenFromEnv() {
	const char* t = std::getenv("HF_TOKEN");
	if (!t || t[0] == '\0') {
		return {};
	}
	return t;
}

bool looksLikeImage(const std::vector<uint8_t>& bytes) {
	if (bytes.size() < 8) {
		return false;
	}
	if (bytes[0] == 0x89 && bytes[1] == 0x50 && bytes[2] == 0x4E && bytes[3] == 0x47) {
		return true;
	}
	if (bytes[0] == 0xFF && bytes[1] == 0xD8) {
		return true;
	}
	if (bytes.size() >= 12 && bytes[0] == 'R' && bytes[1] == 'I' && bytes[2] == 'F' &&
		bytes[3] == 'F' && bytes[8] == 'W' && bytes[9] == 'E' && bytes[10] == 'B' &&
		bytes[11] == 'P') {
		return true;
	}
	return false;
}

std::string base64Encode(const std::vector<uint8_t>& bytes) {
	static constexpr char kTable[] =
		"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	std::string out;
	out.reserve(((bytes.size() + 2) / 3) * 4);
	size_t i = 0;
	while (i + 2 < bytes.size()) {
		const unsigned n = (static_cast<unsigned>(bytes[i]) << 16) |
						   (static_cast<unsigned>(bytes[i + 1]) << 8) |
						   static_cast<unsigned>(bytes[i + 2]);
		out.push_back(kTable[(n >> 18) & 63]);
		out.push_back(kTable[(n >> 12) & 63]);
		out.push_back(kTable[(n >> 6) & 63]);
		out.push_back(kTable[n & 63]);
		i += 3;
	}
	if (i < bytes.size()) {
		unsigned n = static_cast<unsigned>(bytes[i]) << 16;
		out.push_back(kTable[(n >> 18) & 63]);
		if (i + 1 < bytes.size()) {
			n |= static_cast<unsigned>(bytes[i + 1]) << 8;
			out.push_back(kTable[(n >> 12) & 63]);
			out.push_back(kTable[(n >> 6) & 63]);
			out.push_back('=');
		} else {
			out.push_back(kTable[(n >> 12) & 63]);
			out.push_back('=');
			out.push_back('=');
		}
	}
	return out;
}

std::string resolveModel(const GenImageRequest& req) {
	if (!req.model.empty()) {
		return req.model;
	}
	return genImageDefaultModel(req.mode);
}

json buildBody(const GenImageRequest& req) {
	json parameters = json::object();
	if (req.steps > 0) {
		parameters["num_inference_steps"] = req.steps;
	}
	if (req.seed >= 0) {
		parameters["seed"] = req.seed;
	}
	if (!req.negativePrompt.empty()) {
		parameters["negative_prompt"] = req.negativePrompt;
	}

	if (req.mode == GenImageMode::TextToImage) {
		json body = {{"inputs", req.prompt}};
		if (req.width > 0) {
			parameters["width"] = req.width;
		}
		if (req.height > 0) {
			parameters["height"] = req.height;
		}
		if (!parameters.empty()) {
			body["parameters"] = parameters;
		}
		return body;
	}

	// Image-to-image / inpaint: HF image-to-image task — inputs = base64 image.
	parameters["prompt"] = req.prompt;
	if (req.width > 0 && req.height > 0) {
		parameters["target_size"] = {{"width", req.width}, {"height", req.height}};
	}
	const auto* cap = genImageCapability(req.mode);
	if (cap->supportsStrength) {
		parameters["strength"] = req.strength;
	}
	if (req.mode == GenImageMode::Inpaint && !req.maskPng.empty()) {
		parameters["mask"] = base64Encode(req.maskPng);
		parameters["mask_image"] = parameters["mask"];
	}
	return {{"inputs", base64Encode(req.sourcePng)}, {"parameters", parameters}};
}

HfImageClientResponse postOnce(const GenImageRequest& req, const std::string& token,
							   int timeoutMs) {
	HfImageClientResponse out;
	CURL* curl = curl_easy_init();
	if (!curl) {
		out.error = "curl_easy_init failed";
		return out;
	}

	const std::string payload = buildBody(req).dump();
	const std::string model = resolveModel(req);
	const std::string url = "https://router.huggingface.co/hf-inference/models/" + model;

	std::vector<uint8_t> responseBytes;
	struct curl_slist* headers = nullptr;
	headers = curl_slist_append(headers, "Content-Type: application/json");
	const std::string auth = "Authorization: Bearer " + token;
	headers = curl_slist_append(headers, auth.c_str());

	curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
	curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
	curl_easy_setopt(curl, CURLOPT_POSTFIELDS, payload.c_str());
	curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(payload.size()));
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeBytes);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, &responseBytes);
	curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, static_cast<long>(timeoutMs));
	curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
	curl_easy_setopt(curl, CURLOPT_USERAGENT, "rigGenImage/0.1");

	const CURLcode rc = curl_easy_perform(curl);
	long status = 0;
	curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
	out.httpStatus = static_cast<int>(status);

	curl_slist_free_all(headers);
	curl_easy_cleanup(curl);

	if (rc != CURLE_OK) {
		out.error = curl_easy_strerror(rc);
		return out;
	}

	if (status >= 200 && status < 300 && looksLikeImage(responseBytes)) {
		out.ok = true;
		out.bytes = std::move(responseBytes);
		return out;
	}

	std::string bodyText(responseBytes.begin(), responseBytes.end());
	try {
		const json err = json::parse(bodyText);
		if (err.contains("estimated_time")) {
			out.retryAfterSec = err["estimated_time"].get<float>();
		}
		if (err.contains("error") && err["error"].is_string()) {
			out.error = err["error"].get<std::string>();
		} else {
			out.error = bodyText.substr(0, 400);
		}
	} catch (...) {
		out.error = "HTTP " + std::to_string(status);
		if (!bodyText.empty()) {
			out.error += ": " + bodyText.substr(0, 400);
		}
	}
	return out;
}

HfImageClientResponse generateOnceWithRetry(const GenImageRequest& req, const std::string& token,
											int timeoutMs) {
	HfImageClientResponse out = postOnce(req, token, timeoutMs);
	if (!out.ok && out.httpStatus == 503) {
		const int waitMs =
			out.retryAfterSec > 0.f ? static_cast<int>(out.retryAfterSec * 1000.f) + 500 : 2000;
		const int capped = waitMs > 20000 ? 20000 : waitMs;
		spdlog::info("[rigGenImage] HF cold start - retry in {} ms", capped);
		std::this_thread::sleep_for(std::chrono::milliseconds(capped));
		out = postOnce(req, token, timeoutMs);
	}
	return out;
}

} // namespace

bool HfImageClient::hasToken() {
	return !tokenFromEnv().empty();
}

HfImageClientResponse HfImageClient::generate(const GenImageRequest& req, int timeoutMs) {
	HfImageClientResponse out;
	if (req.prompt.empty()) {
		out.error = "empty prompt";
		return out;
	}
	const auto* cap = genImageCapability(req.mode);
	if (cap->needsSource && req.sourcePng.empty()) {
		out.error = "source image required for this mode";
		return out;
	}
	if (cap->needsMask && req.maskPng.empty()) {
		out.error = "mask image required for inpaint";
		return out;
	}
	if (!genImageModelSupportsMode(req.model.empty() ? resolveModel(req) : req.model, req.mode)) {
		out.error = "model does not support this mode";
		return out;
	}
	const std::string token = tokenFromEnv();
	if (token.empty()) {
		out.error = "HF_TOKEN not set";
		return out;
	}
	return generateOnceWithRetry(req, token, timeoutMs);
}

HfImageClientResponse HfImageClient::textToImage(const GenImageRequest& req, int timeoutMs) {
	GenImageRequest copy = req;
	copy.mode = GenImageMode::TextToImage;
	return generate(copy, timeoutMs);
}

} // namespace rigkit
