#pragma once

#include "core/pack/IPack.h"
#include "GenImageService.h"

namespace rigkit {

/**
 * @brief Image-generation trunk pack.
 * @details No ImGui. Owns one GenImageService and registers the built-in Hugging Face cloud
 * backend (`hf`, `HF_TOKEN` env only). Leaf packs such as **rigStableDiffusion** register
 * their own `IGenImageBackend` on @ref service() from `setup()`. Hosts poll the service and
 * place PNGs (e.g. PixelDoc overlay). Opt-in author tool - keep off lean Pi installs.
 */
class rigGenImage : public IPack {
  public:
	rigGenImage();

	bool init() override;
	void setup() override;
	void cleanup() override;

	GenImageService& service() { return m_service; }
	const GenImageService& service() const { return m_service; }

  private:
	GenImageService m_service;
};

} // namespace rigkit
