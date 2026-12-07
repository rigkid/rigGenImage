#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "GenImageRequest.h"

namespace rigkit {

struct HfImageClientResponse {
	bool ok = false;
	int httpStatus = 0;
	std::string error;
	std::vector<uint8_t> bytes; ///< Raw image bytes (PNG/JPEG) on success
	float retryAfterSec = 0.f;	///< HF 503 cold-start hint when present
};

/**
 * @brief HTTPS POST to Hugging Face Inference (text / image-to-image / fill).
 * @details Reads the Bearer token from the `HF_TOKEN` environment variable.
 * Does not store the token. Image modes send source (and mask) as base64.
 */
class HfImageClient {
  public:
	/** @brief True when `HF_TOKEN` is non-empty. */
	static bool hasToken();

	/**
	 * @brief Run @p req by mode (text-to-image, image-to-image, or inpaint).
	 * @param timeoutMs Overall libcurl timeout (connect + transfer).
	 */
	static HfImageClientResponse generate(const GenImageRequest& req, int timeoutMs = 180000);

	/** @brief Text-to-image only (same as generate with TextToImage mode). */
	static HfImageClientResponse textToImage(const GenImageRequest& req, int timeoutMs = 180000);
};

} // namespace rigkit
