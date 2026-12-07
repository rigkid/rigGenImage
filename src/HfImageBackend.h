#pragma once

#include "GenImagePrefs.h"
#include "IGenImageBackend.h"

namespace rigkit {

/**
 * @brief Hugging Face Inference cloud backend (`hf`).
 * @details Registered by rigGenImage itself. Text, image-to-image, and inpaint through
 * HfImageClient with `HF_TOKEN` from the environment. Reports unavailable when the pack was
 * built without libcurl or the token is unset. Reads model names from the prefs it was given;
 * does not own them.
 */
class HfImageBackend : public IGenImageBackend {
  public:
	explicit HfImageBackend(const GenImagePrefs& prefs) : m_prefs(prefs) {}

	std::string id() const override { return "hf"; }
	GenImageBackendStatus status() const override;
	bool supportsMode(GenImageMode mode) const override;
	std::string modelLabel(GenImageMode mode) const override;
	std::string validate(const GenImageRequest& req) const override;
	GenImageBackendResult generate(const GenImageRequest& req,
								   const GenImageJobControl& job) override;

	/**
	 * @brief Set an in-memory Hugging Face token for the current process only.
	 * @details Never written to `rigkit_settings.json`, `.rig`, or logs. Pass an empty string to
	 * clear and fall back to the `HF_TOKEN` environment variable. Thread-safe.
	 */
	static void setSessionToken(std::string token);
	static bool hasSessionToken();
	static bool hasEnvToken();
	/** @brief Active token: session override when set, else `HF_TOKEN` from the environment. */
	static std::string effectiveToken();

  private:
	const GenImagePrefs& m_prefs;
};

} // namespace rigkit
