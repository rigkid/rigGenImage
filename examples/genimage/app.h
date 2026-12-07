#pragma once

#include "core/U_core.h"

#include <memory>
#include <string>

namespace rigkit {
class rigGenImage;
}

class GenImageApp : public rigkit::IApp {
  public:
	void parseCommandLineArgs(const rigkit::CommandLineArgs& args) override;
	void setup() override;
	void update(float) override {}

	bool failed() const { return m_failed; }

  private:
	bool runSmokeOrCli();

	std::shared_ptr<rigkit::rigGenImage> m_gen;
	bool m_smoke = false;
	bool m_failed = false;
	std::string m_prompt = "a simple red cube on a wooden table, studio light";
	std::string m_outPath;
	std::string m_backendId;
};
