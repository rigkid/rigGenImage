#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace rigkit {

/** @brief Generation mode - defaults and required fields in GenImageModels.h. */
enum class GenImageMode : int { TextToImage = 0, ImageToImage = 1, Inpaint = 2 };

/**
 * @brief One image-generation job (plain fields, not an ECS component).
 * @details Text-to-image uses prompt + size + steps + seed. Image-to-image and
 * inpaint also need `sourcePng`; inpaint needs `maskPng` (white = edit). Engine-only knobs
 * (VAE, text encoders, sampler, threads) live in the backend's own prefs, not here.
 */
struct GenImageRequest {
	std::string backendId; ///< Empty = the active backend (prefs, else first available local).
	std::string prompt;
	std::string negativePrompt;
	std::string model; ///< Empty = the backend's own default for this mode.
	int width = 1024;
	int height = 1024;
	int steps = 4;
	float cfgScale = 0.f; ///< <= 0 = backend / model default.
	int64_t seed = -1;	  ///< -1 = engine picks.
	GenImageMode mode = GenImageMode::TextToImage;
	float strength = 0.75f;			///< ImageToImage / Inpaint denoise strength.
	std::vector<uint8_t> sourcePng; ///< ImageToImage / Inpaint.
	std::vector<uint8_t> maskPng;	///< Inpaint (white = edit, black = keep).
};

/** @brief Completed job ready for the host to place as a layer. */
struct GenImageResult {
	bool ok = false;
	std::string error;
	std::string pngPath;	   ///< Written under the output directory.
	std::string sidecarPath;   ///< Same stem `.json` with prompt / model / seed / backend.
	std::string layerName;	   ///< Suggested overlay name.
	std::string backendId;	   ///< Backend that ran the job.
	std::string actualBackend; ///< `cloud-https`, `vulkan`, `cuda`, `metal`, `cpu`.
	std::string actualDevice;
	int64_t seed = -1; ///< Seed the engine used (-1 when it did not report one).
	GenImageRequest request;
};

} // namespace rigkit
