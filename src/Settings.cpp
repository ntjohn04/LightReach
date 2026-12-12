#include "Settings.h"

#include <fstream>
#include <sstream>

namespace Settings
{
	namespace
	{
		std::string Trim(std::string s)
		{
			const auto ws = " \t\r\n";
			s.erase(0, s.find_first_not_of(ws));
			const auto end = s.find_last_not_of(ws);
			s.erase(end == std::string::npos ? 0 : end + 1);
			return s;
		}

		bool ParseBool(const std::string& v)
		{
			return v == "1" || v == "true" || v == "True" || v == "TRUE";
		}
	}

	std::filesystem::path IniPath()
	{
		// Relative to the game's working directory; MO2's VFS maps this to the mod's own folder.
		return std::filesystem::path("Data/SKSE/Plugins/LightReach.ini");
	}

	void Load()
	{
		std::ifstream in(IniPath());
		if (!in) {
			logger::info("No INI found at {}, using defaults", IniPath().string());
			return;
		}

		std::string line;
		while (std::getline(in, line)) {
			line = Trim(line);
			if (line.empty() || line[0] == ';' || line[0] == '#' || line[0] == '[') {
				continue;
			}
			const auto eq = line.find('=');
			if (eq == std::string::npos) {
				continue;
			}
			const auto key = Trim(line.substr(0, eq));
			auto       value = Trim(line.substr(eq + 1));
			if (const auto c = value.find(';'); c != std::string::npos) {
				value = Trim(value.substr(0, c));
			}

			try {
				if (key == "bEnabled") {
					enabled = ParseBool(value);
				} else if (key == "fRadiusPercent") {
					radiusPercent = std::clamp(std::stof(value), kMinPercent, kMaxPercent);
				} else if (key == "bIncludeShadowLights") {
					includeShadowLights = ParseBool(value);
				} else if (key == "bWarmLightPriority") {
					warmLightPriority = ParseBool(value);
				} else if (key == "fColoredLightShare") {
					coloredLightShare = std::clamp(std::stof(value), 0.0f, 100.0f);
				} else if (key == "bVerboseLog") {
					verboseLog = ParseBool(value);
				}
			} catch (...) {
				logger::warn("Could not parse INI value '{}' for key '{}'", value, key);
			}
		}

		logger::info("Settings: bEnabled={}, fRadiusPercent={} (x{:.3f}), bIncludeShadowLights={}, bWarmLightPriority={}, fColoredLightShare={}, bVerboseLog={}",
			enabled.load(), radiusPercent.load(), Multiplier(), includeShadowLights.load(), warmLightPriority.load(), coloredLightShare.load(), verboseLog.load());
	}

	void Save()
	{
		std::ofstream out(IniPath(), std::ios::trunc);
		if (!out) {
			logger::warn("Could not write INI to {}", IniPath().string());
			return;
		}
		out << "[General]\n"
			<< "; Master switch. 0 = all lights keep their normal radius.\n"
			<< "bEnabled = " << (enabled.load() ? 1 : 0) << "\n"
			<< "; Percent added to the radius of every point light. 100 = double radius, 0 = vanilla, -50 = half.\n"
			<< "fRadiusPercent = " << radiusPercent.load() << "\n"
			<< "; Also scale shadow-casting lights.\n"
			<< "bIncludeShadowLights = " << (includeShadowLights.load() ? 1 : 0) << "\n"
			<< "; Warm (red/orange/yellow/brown) and near-white lights get the full increase; strongly coloured lights\n"
			<< "; of other hues (green, blue, purple...) blend down to fColoredLightShare percent of it.\n"
			<< "bWarmLightPriority = " << (warmLightPriority.load() ? 1 : 0) << "\n"
			<< "fColoredLightShare = " << coloredLightShare.load() << "\n"
			<< "; Log every light that gets resized (with its colour and how much of the increase it got), plus a\n"
			<< "; periodic summary of lights whose radius something else keeps rewriting. Debug only, noisy.\n"
			<< "bVerboseLog = " << (verboseLog.load() ? 1 : 0) << "\n";
	}

	void ResetToDefaults()
	{
		enabled = Defaults::enabled;
		radiusPercent = Defaults::radiusPercent;
		includeShadowLights = Defaults::includeShadowLights;
		warmLightPriority = Defaults::warmLightPriority;
	}

	float Multiplier()
	{
		if (!enabled) {
			return 1.0f;
		}
		return 1.0f + std::clamp(radiusPercent.load(), kMinPercent, kMaxPercent) / 100.0f;
	}
}
