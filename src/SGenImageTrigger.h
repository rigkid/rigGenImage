#pragma once

#include "ecs/MEcs.h"
#include "GenImageRequest.h"
#include "GenImageService.h"

#include <cstdint>
#include <functional>
#include <unordered_map>

namespace rigkit {
namespace ecs {

/**
 * @brief Fill `req.sourcePng` (and optional mask) before a job is queued.
 * @return false to skip this frame's submit (e.g. tile not ready).
 */
using GenImageSourceFn = std::function<bool(entt::entity jobEntity, GenImageRequest& req)>;

/** @brief Called on the main thread when a job finishes (ok or error). */
using GenImageDoneFn = std::function<void(entt::entity jobEntity, const GenImageResult& result)>;

/**
 * @brief Per-job cooldown / rising-edge / single-flight state for SGenImageTrigger.
 */
struct GenImageTriggerState {
	float cooldownRemain = 0.f;
	float prevTrigger = 0.f;
	int generationCount = 0;
	bool pending = false;
	float submittedStrength = 0.f;
};

/**
 * @brief Watch `CGenImageJob`, queue one GenImageService job at a time.
 * @details Rising edge on `trigger` (>0.5) queues when cooled and the service is
 * idle. `sourceFn` fills PNG bytes (POD never holds buffers). Results poll onto
 * the main thread; sidecar JSON gains `generationCount` / `chaos` (= strength).
 */
void SGenImageTrigger(MEcs& ecs, float dt, GenImageService& service,
					  std::unordered_map<std::uint32_t, GenImageTriggerState>& byEntity,
					  const GenImageSourceFn& sourceFn, const GenImageDoneFn& doneFn);

} // namespace ecs
} // namespace rigkit
