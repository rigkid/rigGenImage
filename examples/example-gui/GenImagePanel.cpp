#include "GenImagePanel.h"

#include "HfImageBackend.h"
#include "SelectableText.h"
#include "rigGenImage.h"

#include <imgui.h>
#include <algorithm>
#include <cstdint>
#include <cstring>

GenImagePanel::GenImagePanel(std::shared_ptr<rigkit::rigGenImage> gen)
	: ImGuiPanel("Generate Image"), m_gen(std::move(gen)) {
	m_category = "AI";
	if (m_gen) {
		const auto& p = m_gen->service().prefs();
		m_backendId = p.backend;
		m_width = p.width;
		m_height = p.height;
		m_steps = p.steps;
	}
}

void GenImagePanel::poll() {
	if (!m_gen) {
		return;
	}
	rigkit::GenImageResult result;
	if (!m_gen->service().poll(result)) {
		return;
	}
	if (!result.ok) {
		m_resultInfo = "Failed: " + result.error;
		return;
	}
	rigkit::image::destroy(m_tex);
	const bool shown = rigkit::image::loadTexture(result.pngPath, m_tex);
	m_resultInfo = std::string(shown ? "" : "Saved, but preview could not load: ") +
				   result.pngPath + "\nRuns on: " + result.actualBackend +
				   (result.actualDevice.empty() ? "" : " (" + result.actualDevice + ")") +
				   ", seed " + std::to_string(result.seed);
}

void GenImagePanel::releaseImage() {
	rigkit::image::destroy(m_tex);
}

void GenImagePanel::renderContents() {
	if (!m_gen) {
		ImGui::TextDisabled("rigGenImage is not loaded.");
		return;
	}

	auto& svc = m_gen->service();
	const auto backends = svc.backends();
	rigkit::IGenImageBackend* backend =
		m_backendId.empty() ? svc.activeBackend() : svc.backend(m_backendId);
	const rigkit::GenImageBackendStatus st =
		backend ? backend->status() : rigkit::GenImageBackendStatus{};

	const std::string backendPreview =
		m_backendId.empty() ? ("Automatic (" + (backend ? st.label : std::string("none")) + ")")
							: (backend ? st.label : m_backendId);
	ImGui::SetNextItemWidth(280.f);
	if (ImGui::BeginCombo("Backend", backendPreview.c_str())) {
		if (ImGui::Selectable("Automatic", m_backendId.empty())) {
			m_backendId.clear();
			m_model.clear();
			svc.setActiveBackend({});
		}
		for (rigkit::IGenImageBackend* b : backends) {
			const auto bst = b->status();
			const std::string item = bst.label + (bst.available ? "" : " (unavailable)");
			if (ImGui::Selectable(item.c_str(), m_backendId == b->id())) {
				m_backendId = b->id();
				m_model.clear();
				svc.setActiveBackend(m_backendId);
			}
		}
		ImGui::EndCombo();
	}

	ImGui::TextDisabled("Runs on: %s%s%s",
						st.actualBackend.empty() ? "unavailable" : st.actualBackend.c_str(),
						st.actualDevice.empty() ? "" : " (",
						st.actualDevice.empty() ? "" : (st.actualDevice + ")").c_str());

	if (!backend) {
		ImGui::TextWrapped("No image-generation backend is registered.");
	} else if (!st.available) {
		rigkit::selectableTextWrapped("##gen_unavail", "Unavailable: " + st.unavailableReason);
	}

	if (backend && st.backendId == "hf") {
		const bool hasSession = rigkit::HfImageBackend::hasSessionToken();
		const bool hasEnv = rigkit::HfImageBackend::hasEnvToken();
		if (!st.available || hasSession) {
			ImGui::SetNextItemWidth(260.f);
			ImGui::InputTextWithHint("##hf_session_token", "Paste HF_TOKEN (session only)",
									 m_sessionToken, sizeof(m_sessionToken),
									 ImGuiInputTextFlags_Password);
			ImGui::SameLine();
			ImGui::BeginDisabled(std::strlen(m_sessionToken) == 0);
			if (ImGui::Button("Use token")) {
				rigkit::HfImageBackend::setSessionToken(m_sessionToken);
				std::memset(m_sessionToken, 0, sizeof(m_sessionToken));
			}
			ImGui::EndDisabled();
			if (hasSession) {
				ImGui::SameLine();
				if (ImGui::Button("Clear token")) {
					rigkit::HfImageBackend::setSessionToken({});
				}
			}
			ImGui::TextDisabled(
				hasSession
					? "Using session token in RAM only (not saved to rigkit_settings.json)."
					: (hasEnv ? "Using HF_TOKEN from environment."
							  : "Kept in RAM only, never saved to settings JSON. Set HF_TOKEN in "
								"your environment to persist across restarts."));
		}
	}

	if (backend) {
		const std::string defaultModel = backend->modelLabel(rigkit::GenImageMode::TextToImage);
		const auto choices = backend->modelChoices(rigkit::GenImageMode::TextToImage);
		const std::string modelPreview = m_model.empty() ? ("Default: " + defaultModel) : m_model;
		ImGui::SetNextItemWidth(340.f);
		if (ImGui::BeginCombo("Model", modelPreview.c_str())) {
			if (ImGui::Selectable(("Default: " + defaultModel).c_str(), m_model.empty())) {
				m_model.clear();
			}
			for (const auto& c : choices) {
				if (ImGui::Selectable(c.c_str(), m_model == c)) {
					m_model = c;
				}
			}
			ImGui::EndCombo();
		}
	}

	ImGui::Separator();
	ImGui::InputTextMultiline("Prompt", m_prompt, sizeof(m_prompt), ImVec2(-1.f, 72.f));
	ImGui::InputText("Negative", m_negative, sizeof(m_negative));

	ImGui::SetNextItemWidth(110.f);
	ImGui::InputInt("Width", &m_width, 64, 128);
	ImGui::SameLine();
	ImGui::SetNextItemWidth(110.f);
	ImGui::InputInt("Height", &m_height, 64, 128);
	ImGui::SameLine();
	ImGui::SetNextItemWidth(90.f);
	ImGui::InputInt("Steps", &m_steps, 1, 4);
	ImGui::SameLine();
	ImGui::SetNextItemWidth(110.f);
	ImGui::InputInt("Seed (-1)", &m_seed, 1, 10);

	m_width = std::clamp(m_width, 64, 2048);
	m_height = std::clamp(m_height, 64, 2048);
	m_steps = std::clamp(m_steps, 1, 100);

	const bool busy = svc.busy();
	const bool hasPrompt = std::strlen(m_prompt) > 0;
	const bool canGenerate = backend && st.available && !busy && hasPrompt;

	ImGui::BeginDisabled(!canGenerate);
	if (ImGui::Button("Generate")) {
		rigkit::GenImageRequest req;
		req.backendId = backend->id();
		req.model = m_model;
		req.prompt = m_prompt;
		req.negativePrompt = m_negative;
		req.width = m_width;
		req.height = m_height;
		req.steps = m_steps;
		req.seed = m_seed;
		if (!svc.submit(std::move(req))) {
			m_resultInfo = "Could not start: " + svc.statusText();
		}
	}
	ImGui::EndDisabled();

	ImGui::SameLine();
	ImGui::BeginDisabled(!busy);
	if (ImGui::Button("Cancel")) {
		svc.cancel();
	}
	ImGui::EndDisabled();

	ImGui::SameLine();
	ImGui::TextDisabled("%s", svc.statusText().c_str());

	if (!m_resultInfo.empty()) {
		rigkit::selectableTextWrapped("##gen_result_info", m_resultInfo);
	}

	if (m_tex.tex != 0) {
		ImGui::Separator();
		float w = static_cast<float>(m_tex.w);
		float h = static_cast<float>(m_tex.h);
		const float avail = ImGui::GetContentRegionAvail().x;
		if (avail > 1.f && w > avail) {
			h *= avail / w;
			w = avail;
		}
		ImGui::Image(reinterpret_cast<ImTextureID>(static_cast<uintptr_t>(m_tex.tex)),
					 ImVec2(w, h));
	}
}
