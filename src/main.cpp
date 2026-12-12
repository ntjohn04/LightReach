#include "LightScaler.h"
#include "Settings.h"
#include "UI.h"

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse);

	logger::info("PointLightResizer {} loading", SKSE::GetPluginVersion().string());

	Settings::Load();
	if (Settings::verboseLog) {
		spdlog::set_level(spdlog::level::debug);
	}

	LightScaler::Install();

	SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* a_msg) {
		if (a_msg->type == SKSE::MessagingInterface::kPostLoad) {
			UI::Register();
		} else if (a_msg->type == SKSE::MessagingInterface::kDataLoaded) {
			logger::info("Data loaded, radius multiplier x{:.3f}", Settings::Multiplier());
		}
	});

	return true;
}
