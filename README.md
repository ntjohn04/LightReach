# Light Reach

SKSE plugin that multiplies the radius of every point light in Skyrim by a chosen percentage, at runtime.
It has no ESP and no record edits, so it doesn't conflict with any plugin.

## How it works

Every frame, after the player update, the plugin walks the renderer's live light lists
(`ShadowSceneNode::activeLights` and `activeShadowLights`). For each `NiPointLight`, including spot lights
and excluding ambient lights, it:

1. remembers the radius the game gave the light (after every plugin, reference override and SKSE light mod
   has already had its say),
2. writes `original × multiplier`,
3. re-reads the radius next frame. If something else changed it, that new value becomes the original. This
   means our own scaling never compounds.

Covered: placed lights (LIGH plus reference XRDS radius overrides), carried torches, magic and spell
lights, projectile and explosion lights, enchantment lights, and lights added by SKSE mods through the
game's light system (e.g. Light Placer).

Not covered: lights that don't exist as game lights, such as Community Shaders "particle lights" and ENB
particle lights. Those are created inside the shader mods themselves.

## Settings

`Data/SKSE/Plugins/LightReach.ini`

Also adjustable live in game under **SKSE Menu Framework → Light Reach** (optional dependency).
Changes there are saved back to the INI.

Community Shaders' Light Limit Fix is recommended. In vanilla Skyrim, lighting the larger radius
produces a visible hard edge.

| Key | Default | Meaning |
| --- | --- | --- |
| `bEnabled` | 1 | Master switch |
| `fRadiusPercent` | 25 | Percent added to radius. 100 doubles, 0 is vanilla, -50 halves |
| `bIncludeShadowLights` | 1 | Also scale shadow-casting lights |
| `bWarmLightPriority` | 1 | Warm (red/orange/yellow/brown) and near-white lights get the full increase. Strongly coloured lights of other hues blend smoothly down to `fColoredLightShare` |
| `fColoredLightShare` | 25 | Percent of the increase that strongly coloured, non-warm lights still get |
| `bVerboseLog` | 0 | Log every resized light with its colour and share |

Log: `Documents/My Games/Skyrim Special Edition/SKSE/LightReach.log`

## Build

Requires Visual Studio 2022+ with the C++ workload. Run `./build.ps1`; the output lands in
`dist/LightReach.zip`, ready to install in MO2.

Requirements in game: SKSE, Address Library for SKSE Plugins. SE 1.5.97 and AE 1.6.x / 1.7.x supported (VR not yet).

## License

GPL-3.0 (see `LICENSE`), as required by CommonLibSSE-NG, which is statically linked.
`extern/SKSEMenuFramework/SKSEMenuFramework.h` is MIT-licensed (see the LICENSE file next to it).
