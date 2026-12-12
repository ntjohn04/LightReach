// In-game settings page via SKSE Menu Framework (optional: does nothing if it isn't installed).
// Kept in its own file because the framework header pulls in <windows.h>.
#include "UI.h"

#include "LightScaler.h"
#include "Settings.h"

#ifndef NOMINMAX
#	define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#	define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
// The framework header calls GetModuleHandle with a wide string; this project isn't built as UNICODE.
#undef GetModuleHandle
#define GetModuleHandle GetModuleHandleW
#include "SKSEMenuFramework.h"

namespace UI
{
	namespace
	{
		void OnChanged(bool a_save)
		{
			LightScaler::MarkDirty();
			if (a_save) {
				Settings::Save();
			}
		}

		void __stdcall Render()
		{
			bool enabled = Settings::enabled;
			if (ImGui::Checkbox("Enabled", &enabled)) {
				Settings::enabled = enabled;
				OnChanged(true);
			}
			ImGui::SetItemTooltip("Turn off to compare against the normal light radius.");

			float percent = Settings::radiusPercent;
			if (ImGui::SliderFloat("Radius increase", &percent, Settings::kMinPercent, Settings::kMaxPercent, "%+.0f%%")) {
				Settings::radiusPercent = percent;
				OnChanged(false);  // applies live while dragging
			}
			if (ImGui::IsItemDeactivatedAfterEdit()) {
				Settings::Save();  // write the INI once, when the slider is released
			}
			ImGui::SetItemTooltip("Added to every point light's radius. +100%% = double, 0%% = unchanged. Ctrl+click to type a value.");

			for (const float preset : { 0.0f, 25.0f, 50.0f, 100.0f }) {
				char label[16];
				std::snprintf(label, sizeof(label), "%+.0f%%", preset);
				if (ImGui::Button(label)) {
					Settings::radiusPercent = preset;
					OnChanged(true);
				}
				ImGui::SameLine();
			}
			ImGui::NewLine();

			bool shadows = Settings::includeShadowLights;
			if (ImGui::Checkbox("Include shadow-casting lights", &shadows)) {
				Settings::includeShadowLights = shadows;
				OnChanged(true);
			}

			bool warm = Settings::warmLightPriority;
			if (ImGui::Checkbox("Prioritize warm lights", &warm)) {
				Settings::warmLightPriority = warm;
				OnChanged(true);
			}
			ImGui::SetItemTooltip(
				"Firelight colours (reds, oranges, yellows, browns) and near-white lights get the full increase.\n"
				"Strongly coloured lights of other hues (green alchemy glow, blue magic, purple...) blend smoothly\n"
				"down to %.0f%% of it.",
				Settings::coloredLightShare.load());

			ImGui::Separator();
			ImGui::Text("Effective multiplier: x%.2f", Settings::Multiplier());
			const auto stats = LightScaler::GetStats();
			ImGui::TextDisabled("Point lights tracked: %u   Changed by something else (last ~10 s): %u",
				stats.trackedLights, stats.rewrittenLights);
		}
	}

	void Register()
	{
		// The framework header caches its module handle at static-init time, which can run before the
		// framework's DLL is loaded; refresh it now that all SKSE plugins are loaded.
		menuFramework = GetModuleHandleW(L"SKSEMenuFramework");
		if (!menuFramework) {
			logger::info("SKSE Menu Framework not found; in-game menu disabled (INI still works)");
			return;
		}
		SKSEMenuFramework::SetSection("Point Light Resizer");
		SKSEMenuFramework::AddSectionItem("Settings", Render);
		logger::info("Registered SKSE Menu Framework page");
	}
}
