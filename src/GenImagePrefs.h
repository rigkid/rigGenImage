#pragma once

#include <string>
#include <vector>
#include "ecs/PropertyReflection.h"

namespace rigkit {

/**
 * @brief Preferences for **rigGenImage** (File > Preferences).
 * @details No API token here - read `HF_TOKEN` from the environment only.
 * Never write the token into settings JSON, `.rig`, or logs. The three model names belong to
 * the Hugging Face backend; local backends keep their own model prefs. `backend` is the
 * chosen backend id, empty = automatic (first available local backend, then cloud).
 */
struct GenImagePrefs {
	std::string backend;
	std::string model = "black-forest-labs/FLUX.1-schnell";
	std::string editModel = "black-forest-labs/FLUX.1-Kontext-dev";
	std::string fillModel = "black-forest-labs/FLUX.1-Fill-dev";
	int width = 1024;
	int height = 1024;
	int steps = 4;
	float strength = 0.75f;

	std::vector<sProp> GetProperties() {
		return {
			{0, "Text Model", EPT_STRING, &model},	   {1, "Edit Model", EPT_STRING, &editModel},
			{2, "Fill Model", EPT_STRING, &fillModel}, {3, "Width", EPT_INT, &width},
			{4, "Height", EPT_INT, &height},		   {5, "Steps", EPT_INT, &steps},
			{6, "Strength", EPT_FLOAT, &strength},	   {7, "Backend", EPT_STRING, &backend},
		};
	}
};

} // namespace rigkit
