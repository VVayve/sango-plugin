# Anastasia's Playthrough, Route 101 build

Target: Pokémon Alpha Sapphire v1.4 (`000400000011C500`), Sango Plugin v7.6.0.

## Install

1. Download the `plugins` artifact from this branch's successful **Build** action.
2. Extract `anastasia-release.3gx` from the artifact.
3. Place it at `sdmc:/luma/plugins/000400000011C500/anastasia-release.3gx`. Enable only this Sango plugin for the game; remove or disable the original Sango `.3gx` at that title's plugin path.
4. Start the game with a compatible plugin loader and playtest ordinary Route 101 grass encounters. No compilation or ROM patch is required.

## Selection

Sango's existing `kEncounterSetPokemon` hook calls the native selection routine. Immediately before that call, this product draws one of 43 roster entries and temporarily fills all 12 Route 101 grass slots with it at level 2. The native routine supplies the encounter's other properties. Immediately afterward, the original slots are restored. Other routes and encounter methods retain their tables. The 1/8 shiny setting uses Sango's existing shiny patch.

The RNG uses rejection sampling over a documented `[0, max)` Sango draw. It accepts 4,294,967,280 values, divisible by 43, then takes the remainder. Under a uniform RNG draw, each species has exactly 99,882,960 accepted values.

If the map, encounter resource, or Route 101 walk table is unavailable, the callback leaves native selection alone. The hook also leaves the table untouched outside the overworld process. Scripted encounters, hordes, and DexNav are not directly modified; DexNav continues to read the original 12-slot table and does not list the full expanded roster.

## Playtest status and limitations

Compilation and static tests do not establish runtime compatibility. Playtest repeated grass encounters, including at least the second encounter, and check levels, species-specific moves, abilities, gender, forms, and stats. Verify other routes, scripted encounters, hordes, DexNav, and shiny frequency. The hook ordering and the native routine's use of the grass table remain runtime assumptions until tested on Alpha Sapphire v1.4.
