#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "GenImagePrefs.h"
#include "GenImageRequest.h"
#include "IGenImageBackend.h"

namespace rigkit {

/**
 * @brief Async image-generation jobs for hosts and agent tools.
 * @details Usage: a leaf registers backends with addBackend(); hosts call submit() and poll()
 * every frame. One worker thread, one job at a time. The service owns the queue, cancel, the
 * output directory, and the PNG + sidecar JSON; a backend only turns a request into image
 * bytes. Does not pick models - the backend does when `GenImageRequest::model` is empty.
 */
class GenImageService {
  public:
	GenImageService() = default;
	~GenImageService();

	GenImagePrefs& prefs() { return m_prefs; }
	const GenImagePrefs& prefs() const { return m_prefs; }

	/** @brief Directory for PNG + sidecar JSON (created on submit). */
	void setOutputDir(std::string dir) { m_outputDir = std::move(dir); }
	const std::string& outputDir() const { return m_outputDir; }

	/**
	 * @brief Register a backend. Call from a pack `setup()` on the main thread.
	 * @details Replaces an existing backend with the same id. Ignored while a job is running.
	 */
	void addBackend(std::unique_ptr<IGenImageBackend> backend);

	/** @brief Registered backends in registration order (non-owning). */
	std::vector<IGenImageBackend*> backends() const;

	/** @brief Backend by id, or nullptr. */
	IGenImageBackend* backend(const std::string& id) const;

	/**
	 * @brief Backend that submit() uses when the request names none.
	 * @details `prefs().backend` when set and registered; otherwise the first available local
	 * backend, then the first available cloud backend, then the first registered (so its
	 * unavailable reason shows). nullptr when none are registered.
	 */
	IGenImageBackend* activeBackend() const;

	/** @brief Choose the active backend (stored in prefs; empty = automatic). */
	void setActiveBackend(const std::string& id) { m_prefs.backend = id; }

	bool busy() const;
	std::string statusText() const;

	/**
	 * @brief Queue one job. Fills size / steps / strength from prefs when zero.
	 * @return false when busy, the prompt is empty, no backend is available, or the request
	 * does not fit the backend. `statusText()` carries the reason.
	 */
	bool submit(GenImageRequest req);

	/** @brief Ask the worker to stop after the current backend step. */
	void cancel();

	/**
	 * @brief Drain one completed result (ok or error).
	 * @return true when a result was available.
	 */
	bool poll(GenImageResult& out);

	/**
	 * @brief Block until a result (CLI / smoke).
	 * @return false on timeout, cancel, or when no job is pending.
	 */
	bool waitForResult(GenImageResult& out, int timeoutMs = 300000);

  private:
	void workerRun(IGenImageBackend* backend, GenImageRequest req);
	void finish(GenImageResult result, std::string status);
	void setStatus(std::string text);
	std::string makeOutputStem(const GenImageRequest& req) const;
	bool writeOutputs(const GenImageRequest& req, const GenImageBackendResult& run,
					  GenImageResult& result);

	GenImagePrefs m_prefs;
	std::string m_outputDir;
	std::vector<std::unique_ptr<IGenImageBackend>> m_backends;

	std::atomic<bool> m_cancel{false};
	mutable std::mutex m_mu;
	bool m_busy = false;
	bool m_haveResult = false;
	GenImageResult m_result;
	std::string m_status = "Idle";
};

} // namespace rigkit
