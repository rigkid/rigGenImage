#pragma once

#include "core/U_core.h"

#include <memory>

namespace rigkit {
class rigGenImage;
}
class GenImagePanel;

class GenImageGuiApp : public rigkit::IApp {
  public:
	void parseCommandLineArgs(const rigkit::CommandLineArgs& args) override;
	void setup() override;
	void update(float) override;
	void exit() override;

	bool failed() const { return m_failed; }

  private:
	std::shared_ptr<rigkit::rigGenImage> m_gen;
	GenImagePanel* m_panel = nullptr;
	bool m_smoke = false;
	bool m_failed = false;
};
