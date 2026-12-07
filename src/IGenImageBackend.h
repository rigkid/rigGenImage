#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "GenImageRequest.h"

namespace rigkit {

/**
 * @brief What one backend can do right now, for panels and agent tools.
 * @details `actualBackend` is what ran or would run (`cloud-https`, `vulkan`, `cuda`, `metal`,
 * `cpu`, or `unavailable`) - never only what prefs asked for. A backend that cannot run fills
 * `unavailableReason`; it is never a silent no-op.
 */
struct GenImageBackendStatus {
	bool available = false;
	bool pending = false;	   ///< Still probing (devices, runtime); `available` may flip soon.
	bool cloud = false;		   ///< Needs a network and a token; never the automatic default.
	std::string backendId;	   ///< Same value as IGenImageBackend::id().
	std::string label;		   ///< Panel text, e.g. "Hugging Face (cloud)".
	std::string actualBackend; ///< `cloud-https`, `vulkan`, `cuda`, `metal`, `cpu`, `unavailable`.
	std::string actualDevice;  ///< GPU name, or the provider endpoint for a cloud backend.
	std::string unavailableReason;
};

/** @brief Output of one backend run. */
struct GenImageBackendResult {
	bool ok = false;
	std::string error;
	std::vector<uint8_t> bytes; ///< Encoded image (PNG or JPEG) on success.
	int64_t seed = -1;			///< Seed the engine used; -1 when it does not say.
	std::string actualBackend;	///< Backend that really ran (empty = use status()).
	std::string actualDevice;
};

/**
 * @brief Worker-side handle: poll for cancel, report progress text.
 * @details Built by GenImageService per job. `progress` always set. Never retain it.
 */
struct GenImageJobControl {
	const std::atomic<bool>& cancel;
	std::function<void(const std::string&)> progress;

	bool cancelled() const { return cancel.load(); }
};

/**
 * @brief One image-generation engine registered on GenImageService.
 * @details Usage: a leaf pack builds its backend and calls
 * `rigGenImage::service().addBackend(...)` from `setup()`. `status()` and the const queries
 * are called from the UI thread while `generate()` runs on the worker, so implementations
 * guard their own state. Does not own the output directory, sidecar JSON, or the job queue.
 */
class IGenImageBackend {
  public:
	virtual ~IGenImageBackend() = default;

	/** @brief Stable id used in `GenImageRequest::backendId` and prefs (`hf`, `stable-diffusion`).
	 */
	virtual std::string id() const = 0;

	/** @brief Current availability and actual backend. Thread-safe. */
	virtual GenImageBackendStatus status() const = 0;

	virtual bool supportsMode(GenImageMode mode) const = 0;

	/** @brief Model this backend would use for @p mode when the request leaves `model` empty. */
	virtual std::string modelLabel(GenImageMode mode) const = 0;

	/**
	 * @brief Models a user may pick for @p mode, for panel combos (values for `req.model`).
	 * @details Default is the single default model. A local backend lists the files it found
	 * in the shared model store. Empty `req.model` always remains valid.
	 */
	virtual std::vector<std::string> modelChoices(GenImageMode mode) const {
		return {modelLabel(mode)};
	}

	/**
	 * @brief Reason @p req cannot run on this backend, or empty when it can.
	 * @details Called before the job is queued. Mode, source, and mask presence are already
	 * checked by the service.
	 */
	virtual std::string validate(const GenImageRequest& req) const {
		(void)req;
		return {};
	}

	/** @brief Run one job on the worker thread. Honors `job.cancelled()` between steps. */
	virtual GenImageBackendResult generate(const GenImageRequest& req,
										   const GenImageJobControl& job) = 0;
};

} // namespace rigkit
