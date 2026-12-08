#pragma once

#include "core/pack/IPack.h"
#include "GenImageService.h"
#include "SGenImageTrigger.h"

#include <cstdint>
#include <unordered_map>

namespace rigkit {

/**
 * @brief Image-generation trunk pack.
 * @details No ImGui. Owns one GenImageService and registers the built-in Hugging Face cloud
 * backend (`hf`, `HF_TOKEN` env only). Leaf packs such as **rigStableDiffusion** register
 * their own `IGenImageBackend` on @ref service() from `setup()`. Hosts poll the service and
 * place PNGs (e.g. PixelDoc overlay). Opt-in author tool - keep off lean Pi installs.
 *
 * `SGenImageTrigger` watches `CGenImageJob` each Update. Hosts set @ref setSourceProvider
 * to supply img2img PNG bytes (buffers stay host-side).
 */
class rigGenImage : public IPack {
  public:
	rigGenImage();

	bool init() override;
	void setup() override;
	void cleanup() override;

	GenImageService& service() { return m_service; }
	const GenImageService& service() const { return m_service; }

	void setSourceProvider(ecs::GenImageSourceFn fn) { m_sourceFn = std::move(fn); }
	void setDoneHandler(ecs::GenImageDoneFn fn) { m_doneFn = std::move(fn); }

	const std::unordered_map<std::uint32_t, ecs::GenImageTriggerState>& triggerState() const {
		return m_triggerByEntity;
	}

  private:
	GenImageService m_service;
	ecs::GenImageSourceFn m_sourceFn;
	ecs::GenImageDoneFn m_doneFn;
	std::unordered_map<std::uint32_t, ecs::GenImageTriggerState> m_triggerByEntity;
};

} // namespace rigkit
