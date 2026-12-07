#pragma once

#include "GenImageRequest.h"

#include <cstddef>
#include <string>

namespace rigkit {

/**
 * @brief What one generation mode needs and which HF model is the default.
 * @details Pack data, not UI if-chains. Provider availability still varies —
 * a mode that the chosen provider rejects surfaces the HTTP error, never a
 * silent no-op.
 */
struct GenImageCapability {
	GenImageMode mode = GenImageMode::TextToImage;
	const char* label = "";
	const char* defaultModel = "";
	bool needsSource = false;
	bool needsMask = false;
	bool supportsStrength = false;
};

inline constexpr GenImageCapability kGenImageCapabilities[] = {
	{GenImageMode::TextToImage, "Text to image", "black-forest-labs/FLUX.1-schnell", false, false,
	 false},
	{GenImageMode::ImageToImage, "Image to image", "black-forest-labs/FLUX.1-Kontext-dev", true,
	 false, true},
	{GenImageMode::Inpaint, "Inpaint", "black-forest-labs/FLUX.1-Fill-dev", true, true, true},
};

inline constexpr std::size_t kGenImageCapabilityCount =
	sizeof(kGenImageCapabilities) / sizeof(kGenImageCapabilities[0]);

inline const GenImageCapability* genImageCapability(GenImageMode mode) {
	for (std::size_t i = 0; i < kGenImageCapabilityCount; ++i) {
		if (kGenImageCapabilities[i].mode == mode) {
			return &kGenImageCapabilities[i];
		}
	}
	return &kGenImageCapabilities[0];
}

inline std::string genImageDefaultModel(GenImageMode mode) {
	return genImageCapability(mode)->defaultModel;
}

/**
 * @brief True when @p model is listed as able to run @p mode.
 * @details Unknown models are allowed (user override); only catalog defaults
 * are checked for the UI disable path.
 */
inline bool genImageModelSupportsMode(const std::string& model, GenImageMode mode) {
	if (model.empty()) {
		return true;
	}
	const GenImageCapability* cap = genImageCapability(mode);
	if (model == cap->defaultModel) {
		return true;
	}
	// Schnell is text-only in the catalog.
	if (mode != GenImageMode::TextToImage && model == "black-forest-labs/FLUX.1-schnell") {
		return false;
	}
	// Fill is inpaint-only in the catalog.
	if (mode != GenImageMode::Inpaint && model == "black-forest-labs/FLUX.1-Fill-dev") {
		return false;
	}
	return true;
}

} // namespace rigkit
