#include "LightScaler.h"

#include "Settings.h"

// How it works
// ------------
// Every frame, after the player update, we walk the lights the renderer currently knows about
// (ShadowSceneNode::activeLights / activeShadowLights). For each NiPointLight (incl. spot lights)
// we remember the radius the *game* gave it, and write original * multiplier.
//
// We never touch records, references or plugins, so whatever radius another lighting mod sets
// (LIGH record edits, reference XRDS overrides, Light Placer, etc.) is what we scale.
//
// If anything else rewrites a light's radius later (the engine, another plugin), the value no longer
// matches what we wrote, so we take the new value as the new original and scale that instead.
// This means we never compound our own scaling.

namespace LightScaler
{
	namespace
	{
		struct Entry
		{
			RE::NiPointer<RE::NiLight> light;  // keeps the pointer valid while we track it
			RE::NiPoint3               original;
			RE::NiPoint3               written;
			RE::NiColor                color;     // diffuse colour when we last scaled (re-evaluate if it changes)
			float                      share{ 1.0f };  // fraction of the increase this light receives
			std::uint32_t              externalRewrites{ 0 };  // times something else changed the radius (this window)
		};

		std::unordered_map<RE::NiLight*, Entry> g_tracked;
		float                                   g_appliedMultiplier = 1.0f;
		std::atomic<bool>                       g_dirty{ true };
		std::uint32_t                           g_frame = 0;

		std::atomic<std::uint32_t> g_statTracked{ 0 };
		std::atomic<std::uint32_t> g_statRewritten{ 0 };
		constexpr std::uint32_t kStatsWindowFrames = 600;  // ~10 s at 60 fps

		float Smoothstep(float a_edge0, float a_edge1, float a_x)
		{
			const float t = std::clamp((a_x - a_edge0) / (a_edge1 - a_edge0), 0.0f, 1.0f);
			return t * t * (3.0f - 2.0f * t);
		}

		// 1.0 for firelight-like colours (reds, oranges, yellows, browns) and near-white/neutral lights,
		// blending smoothly to 0.0 for strongly coloured lights of other hues (green, blue, purple...).
		float Warmth(const RE::NiColor& a_c)
		{
			const float maxC = std::max({ a_c.red, a_c.green, a_c.blue });
			const float minC = std::min({ a_c.red, a_c.green, a_c.blue });
			if (maxC <= 0.0f) {
				return 1.0f;
			}
			const float sat = (maxC - minC) / maxC;

			float hue = 0.0f;  // degrees, 0 = red, 60 = yellow, 120 = green, 240 = blue
			if (maxC > minC) {
				const float d = maxC - minC;
				if (maxC == a_c.red) {
					hue = 60.0f * std::fmod((a_c.green - a_c.blue) / d, 6.0f);
				} else if (maxC == a_c.green) {
					hue = 60.0f * ((a_c.blue - a_c.red) / d + 2.0f);
				} else {
					hue = 60.0f * ((a_c.red - a_c.green) / d + 4.0f);
				}
			}
			if (hue > 180.0f) {
				hue -= 360.0f;  // -180..180, so deep reds/crimson sit just below 0
			}

			// Full weight from crimson (-20) to yellow (65), fading out over 30 degrees either side.
			const float hueWeight = Smoothstep(-50.0f, -20.0f, hue) * (1.0f - Smoothstep(65.0f, 95.0f, hue));
			// Barely tinted lights count as neutral whatever their hue.
			const float neutral = 1.0f - Smoothstep(0.25f, 0.5f, sat);
			return std::max(hueWeight, neutral);
		}

		float ShareFor(const RE::NiColor& a_c)
		{
			if (!Settings::warmLightPriority) {
				return 1.0f;
			}
			const float floor = std::clamp(Settings::coloredLightShare.load() / 100.0f, 0.0f, 1.0f);
			return floor + (1.0f - floor) * Warmth(a_c);
		}

		void Apply(RE::BSLight* a_bsLight, float a_mult, bool a_forceRecompute)
		{
			if (!a_bsLight || a_bsLight->ambientLight) {
				return;
			}
			RE::NiLight* light = a_bsLight->light.get();
			if (!light || !netimmerse_cast<RE::NiPointLight*>(light)) {
				return;
			}

			auto&       runtime = light->GetLightRuntimeData();
			auto&       radius = runtime.radius;
			const auto& color = runtime.diffuse;
			auto [it, inserted] = g_tracked.try_emplace(light);
			Entry& e = it->second;

			if (inserted) {
				e.light.reset(light);
				e.original = radius;
			} else if (!(radius == e.written)) {
				// Someone else (engine or another mod) set a fresh radius: adopt it as the new base.
				e.original = radius;
				++e.externalRewrites;
			} else if (!a_forceRecompute && color == e.color) {
				return;  // already scaled with the current settings
			}

			e.color = color;
			e.share = ShareFor(color);
			const RE::NiPoint3 target = e.original * (1.0f + (a_mult - 1.0f) * e.share);
			radius = target;
			e.written = target;

			if (Settings::verboseLog && (inserted || a_forceRecompute)) {
				logger::debug("Light {:p} '{}': rgb ({:.2f}, {:.2f}, {:.2f}) fade {:.2f}, share {:.0f}%, radius {:.1f} -> {:.1f}",
					static_cast<void*>(light), light->name.c_str(), color.red, color.green, color.blue, runtime.fade,
					e.share * 100.0f, e.original.x, target.x);
			}
		}

		void PruneDeadLights()
		{
			// Only our NiPointer still references the light: the game has released it.
			std::erase_if(g_tracked, [](const auto& kv) {
				return !kv.second.light || kv.second.light->GetRefCount() <= 1;
			});
		}

		void CollectStats()
		{
			std::vector<const Entry*> rewritten;
			for (auto& [ptr, e] : g_tracked) {
				if (e.externalRewrites > 0) {
					rewritten.push_back(&e);
				}
			}
			g_statTracked = static_cast<std::uint32_t>(g_tracked.size());
			g_statRewritten = static_cast<std::uint32_t>(rewritten.size());

			if (Settings::verboseLog) {
				std::ranges::sort(rewritten, std::greater{}, &Entry::externalRewrites);
				logger::info("Stats: {} tracked point lights, {} had their radius changed by something else in the last {} frames",
					g_tracked.size(), rewritten.size(), kStatsWindowFrames);
				for (std::size_t i = 0; i < rewritten.size() && i < 10; ++i) {
					const auto* e = rewritten[i];
					logger::info("  '{}' rewritten {}x, latest base radius {:.1f}",
						e->light ? e->light->name.c_str() : "?", e->externalRewrites, e->original.x);
				}
			}
			for (auto& [ptr, e] : g_tracked) {
				e.externalRewrites = 0;
			}
		}

		void Update()
		{
			auto* ssn = RE::BSShaderManager::State::GetSingleton().shadowSceneNode[0];
			if (!ssn) {
				return;
			}

			const float mult = Settings::Multiplier();
			const bool  force = g_dirty.exchange(false) || mult != g_appliedMultiplier;
			g_appliedMultiplier = mult;

			const float shadowMult = Settings::includeShadowLights ? mult : 1.0f;
			auto  apply = [&](RE::BSLight* a_light) {
				if (a_light) {
					Apply(a_light, a_light->IsShadowLight() ? shadowMult : mult, force);
				}
			};

			auto& data = ssn->GetRuntimeData();
			for (auto& bsLight : data.activeLights) {
				apply(bsLight.get());
			}
			for (auto& bsLight : data.activeShadowLights) {
				apply(bsLight.get());
			}

			if (++g_frame % 120 == 0) {
				PruneDeadLights();
			}
			if (g_frame % kStatsWindowFrames == 0) {
				CollectStats();
			}
		}

		struct PlayerUpdateHook
		{
			static void thunk(RE::PlayerCharacter* a_this, float a_delta)
			{
				func(a_this, a_delta);
				Update();
			}
			static inline REL::Relocation<decltype(thunk)> func;
		};
	}

	void Install()
	{
		REL::Relocation<std::uintptr_t> vtbl{ RE::VTABLE_PlayerCharacter[0] };
		PlayerUpdateHook::func = vtbl.write_vfunc(0xAD, PlayerUpdateHook::thunk);
		logger::info("Installed per-frame light hook");
	}

	void MarkDirty()
	{
		g_dirty = true;
	}

	Stats GetStats()
	{
		return { g_statTracked.load(), g_statRewritten.load() };
	}
}
