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

			float percent = Settings::radiusPercent;
			if (ImGui::SliderFloat("Radius increase", &percent, Settings::kMinPercent, Settings::kMaxPercent, "%+.0f%%")) {
				Settings::radiusPercent = percent;
				OnChanged(false);  // applies live while dragging
			}
			if (ImGui::IsItemDeactivatedAfterEdit()) {
				Settings::Save();  // write the INI once, when the slider is released
			}
			ImGui::SetItemTooltip("Ctrl+click to type a value.");

			for (const float preset : { 0.0f, 10.0f, 25.0f, 35.0f, 50.0f }) {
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
			ImGui::SetItemTooltip("Turn off if you notice shadow flicker.");

			bool warm = Settings::warmLightPriority;
			if (ImGui::Checkbox("Prioritize warm lights", &warm)) {
				Settings::warmLightPriority = warm;
				OnChanged(true);
			}
			ImGui::SetItemTooltip("Fire and white lights get the full increase.\nColoured lights (green, blue, purple) get less.");

			ImGui::Separator();
			if (ImGui::Button("Restore defaults")) {
				Settings::ResetToDefaults();
				OnChanged(true);
			}

			const auto stats = LightScaler::GetStats();
			ImGui::TextDisabled("Point lights: %u   Changed by game/mods (last 10 s): %u",
				stats.trackedLights, stats.rewrittenLights);
			ImGui::SetItemTooltip("Lights whose radius the game or another mod reset. Normal for some lights;\nthe increase is reapplied automatically.");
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
		SKSEMenuFramework::SetSection("Light Reach");
		SKSEMenuFramework::AddSectionItem("Settings", Render);
		logger::info("Registered SKSE Menu Framework page");
	}
}
