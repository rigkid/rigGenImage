#include "SGenImageTrigger.h"

#include "core/json.h"
#include "CGenImageJob.h"

#include <algorithm>
#include <fstream>
#include <spdlog/spdlog.h>

namespace rigkit {
namespace ecs {
namespace {

GenImageMode toMode(CGenImageJob::Mode m) {
	switch (m) {
	case CGenImageJob::Mode::TextToImage:
		return GenImageMode::TextToImage;
	case CGenImageJob::Mode::Inpaint:
		return GenImageMode::Inpaint;
	default:
		return GenImageMode::ImageToImage;
	}
}

void appendSidecarMeta(const GenImageResult& result, int generationCount, float chaos) {
	if (result.sidecarPath.empty()) {
		return;
	}
	try {
		std::ifstream in(result.sidecarPath);
		if (!in) {
			return;
		}
		json j;
		in >> j;
		in.close();
		j["generationCount"] = generationCount;
		j["chaos"] = chaos;
		std::ofstream out(result.sidecarPath);
		if (out) {
			out << j.dump(2);
		}
	} catch (...) {
		// Sidecar enrichment is best-effort; the PNG is the product.
	}
}

} // namespace

void SGenImageTrigger(MEcs& ecs, float dt, GenImageService& service,
					  std::unordered_map<std::uint32_t, GenImageTriggerState>& byEntity,
					  const GenImageSourceFn& sourceFn, const GenImageDoneFn& doneFn) {
	// Drain completed work first so a finished job frees the single-flight slot.
	GenImageResult done;
	while (service.poll(done)) {
		entt::entity jobEntity = entt::null;
		for (auto& [id, st] : byEntity) {
			if (st.pending) {
				jobEntity = static_cast<entt::entity>(id);
				st.pending = false;
				if (done.ok) {
					++st.generationCount;
					appendSidecarMeta(done, st.generationCount, st.submittedStrength);
				}
				break;
			}
		}
		if (jobEntity != entt::null && doneFn) {
			doneFn(jobEntity, done);
		} else if (!done.ok) {
			spdlog::warn("[SGenImageTrigger] job failed: {}", done.error);
		}
	}

	for (auto e : ecs.view<CGenImageJob>()) {
		auto& job = ecs.getComponent<CGenImageJob>(e);
		auto& st = byEntity[static_cast<std::uint32_t>(e)];

		if (st.cooldownRemain > 0.f) {
			st.cooldownRemain = std::max(0.f, st.cooldownRemain - dt);
		}

		const float trig = job.trigger;
		const bool rising = trig > 0.5f && st.prevTrigger <= 0.5f;
		st.prevTrigger = trig;

		if (!rising || st.pending || st.cooldownRemain > 0.f || service.busy()) {
			continue;
		}

		GenImageRequest req;
		req.prompt = job.prompt.empty() ? "memory tile" : job.prompt;
		req.negativePrompt = job.negativePrompt;
		req.model = job.modelId;
		req.width = job.width > 0 ? job.width : 128;
		req.height = job.height > 0 ? job.height : 128;
		req.steps = job.steps > 0 ? job.steps : 2;
		req.cfgScale = job.cfgScale;
		req.seed = job.seed;
		req.mode = toMode(job.mode);
		req.strength = std::clamp(job.strength, 0.05f, 1.f);

		if (sourceFn && !sourceFn(e, req)) {
			continue;
		}

		if (!service.submit(std::move(req))) {
			spdlog::warn("[SGenImageTrigger] submit skipped: {}", service.statusText());
			continue;
		}

		st.pending = true;
		st.submittedStrength = job.strength;
		st.cooldownRemain = std::max(0.05f, job.cooldownSec);
		// Clear trigger so a sustained activation can rise again after cooldown.
		job.trigger = 0.f;
		st.prevTrigger = 0.f;
		spdlog::info("[SGenImageTrigger] queued job entity={} strength={:.2f}",
					 static_cast<std::uint32_t>(e), job.strength);
	}
}

} // namespace ecs
} // namespace rigkit
