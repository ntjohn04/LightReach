#pragma once

namespace LightScaler
{
	// Installs the per-frame hook. Call once at SKSE load.
	void Install();

	// Forces every tracked light to be re-evaluated next frame (call after the multiplier changes).
	void MarkDirty();

	struct Stats
	{
		std::uint32_t trackedLights;    // point lights currently tracked
		std::uint32_t rewrittenLights;  // of those, how many had their radius changed by something else recently
	};
	// Thread-safe snapshot, refreshed about every 10 seconds of gameplay.
	Stats GetStats();
}
