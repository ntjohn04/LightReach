#pragma once

namespace Settings
{
	inline std::atomic<bool> enabled{ true };
	// Percent added to every point light's radius: 100 = double radius, 0 = vanilla, -50 = half.
	inline std::atomic<float> radiusPercent{ 100.0f };
	inline std::atomic<bool>  includeShadowLights{ true };
	// Strongly coloured, non-warm lights (green, blue, purple...) get only part of the increase.
	inline std::atomic<bool>  warmLightPriority{ true };
	inline std::atomic<float> coloredLightShare{ 25.0f };  // percent of the increase those lights still get
	inline std::atomic<bool>  verboseLog{ false };

	inline constexpr float kMinPercent = -90.0f;
	inline constexpr float kMaxPercent = 400.0f;

	std::filesystem::path IniPath();
	void                  Load();
	void                  Save();

	// Effective multiplier: 1.0 when disabled, otherwise derived from radiusPercent.
	float Multiplier();
}
