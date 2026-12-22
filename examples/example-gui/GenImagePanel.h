#pragma once

#include <memory>
#include <string>

#include "packs/rigImGui/src/ImGuiPanel.h"
#include "packs/rigImage/src/Image.h"

namespace rigkit {
class rigGenImage;
}

/**
 * @brief Interactive panel over rigGenImage: pick backend/model, submit prompts, preview output.
 * @details Usage: created through MWindow by the example app. Call poll() from IApp::update() so
 * completed PNGs load on the main thread, and releaseImage() from IApp::exit() while the GL
 * context is still alive. Stays usable when no backend is available and shows the reason why.
 */
class GenImagePanel : public rigkit::ImGuiPanel {
  public:
	explicit GenImagePanel(std::shared_ptr<rigkit::rigGenImage> gen);

	/** @brief Drain finished jobs and upload the resulting PNG texture. Needs the GL context. */
	void poll();
	/** @brief Free the preview GL texture. Needs the GL context. */
	void releaseImage();

  protected:
	void renderContents() override;

  private:
	std::shared_ptr<rigkit::rigGenImage> m_gen;
	std::string m_backendId;
	std::string m_model;
	char m_prompt[512] = "a simple red cube on a wooden table, studio light";
	char m_negative[256] = "";
	char m_sessionToken[256] = "";
	int m_width = 1024;
	int m_height = 1024;
	int m_steps = 4;
	int m_seed = -1;
	std::string m_resultInfo;
	rigkit::image::GpuTexture m_tex;
};
