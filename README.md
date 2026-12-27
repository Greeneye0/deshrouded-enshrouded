# Deshrouded for Enshrouded

Customize Shroud fog, map visibility, time limits and fast travel.

## One ZIP for standalone and Kiln

Download **Deshrouded-1.1.0.zip** from [Releases](https://github.com/Greeneye0/deshrouded-enshrouded/releases/latest). Kiln is optional. Choose one method.

**Standalone** — Close the game and copy `dbgcore.dll` and the `greeneye` folder beside `enshrouded.exe`. On Linux or Steam Deck, follow `LINUX.txt`.

**Kiln** — Close the game. In your Kiln profile, choose **Add Mod** and select the unopened ZIP. Keep the Greeneye entry enabled to run the mod. Enable **Deshrouded Settings** to use Kiln’s controls, or turn off just that entry for the original controls. Kiln includes the Greeneye runtime by default. If you disabled it, include it again in the runtime installer. Launch through Kiln and enter a world before checking or changing settings. The main menu may show defaults until the first sync.

### Switching from standalone to Kiln

1. Close Enshrouded. Leave the `greeneye` folder in place so the mod can keep using your settings and player data.
2. On Windows, if you're moving all your Greeneye mods to Kiln, move the standalone Greeneye loader (`dbgcore.dll`) out of the game folder. If another mod still needs it, leave it in place and check that mod's instructions before switching.
3. Follow the Kiln steps above.

**Already using Kiln?** Import the updated ZIP into the same profile with **Add Mod**. Keep Greeneye enabled. Your Kiln settings entry can stay off if you prefer the original controls.

Less Shroud. Thin the Shroud's fog with a slider, see the Shroud Roots without their cloud, take your time in the Shroud and fast travel out of it.

- **Shroud fog slider**: from the game's own fog (100%) down to none (0%). Only the look changes.
- **Shroud Roots in plain sight**: at 50% fog or less, the purple cloud around Shroud Roots and the blue haze of the small Shroud growths are hidden.
- **Unlimited time in the Shroud**: the timer never runs down (it shows the infinity sign). Optionally in deadly Shroud too.
- **Fast travel in the Shroud**: the "not possible while in the Shroud" check is gone; falling and being under water still block it.
- **No Shroud at all** (`NoShroud`, off by default): one switch for no fog, unlimited time in deadly Shroud too with no timer or "In deadly Shroud" text on the screen, no Shroud sounds (the sizzle of deadly Shroud and the sounds of entering), fast travel, and building in the Shroud. The other building rules stay (Flame Altar, no-build zones, enemies nearby). The timer, fast travel and building are decided where the world runs, so a dedicated server needs the mod with `NoShroud=true` in its own ini; the menu says when a server leaves them out.
- **Cleared Shroud stays gone** (`KeepClearedShroud`, off by default): the patch of Shroud a destroyed Shroud Root clears never comes back in that world, and building there works. Remembered per world in `cleared_shroud.ini` (`src/cleared.h`), where the world runs; joined players' games ask the host for the list. All other Shroud stays as it is.
- **Shroud Root Progress** (`ShroudRootProgress`, off by default): the world is freed of Shroud root by root as you play. Destroying a root clears all the Shroud nearer to it than to another root, for good (it includes the setting above). The Coldest Elixir Well has three roots and one place in the ancient capital has two: their Shroud clears once all of them are destroyed. All 79 roots count, 23 of them in Elixir Wells; the red sea around the map stays. The World Map and minimap show the cleared areas without Shroud (the HD map needs a map mod version that reads them). The game does the clearing itself: its table of Shroud patches gets an entry per root and Shroud level, and the Shroud's voxels are relabeled as they load (`src/areas.h`, `src/area_tiles.h`; `src/area_data.h` is made by `tools/areas`). Idea by u/Gauddi on Reddit.
- **Count earlier roots** (`CountEarlierRoots`, off by default; in the menu, the ini and Kiln, under Shroud Root Progress): with Shroud Root Progress, roots the players in the world destroyed before the mod count too. The game keeps that with each character (the knowledge from the root's skill point), whatever world it was in. Read where the world runs, with the game's own lookup (`src/cleared.h`, `LookEarlier`; `src/root_knowledge.h` is made by `tools/areas/root_knowledge.py`). 78 of the 79 roots have such an entry.
- With [The Worst Map Mod](https://www.nexusmods.com/enshrouded/mods/220) installed, Shroud Root Progress adds a setting of the same name to its Settings > World Map: cleared Shroud in green, Shroud whose root still stands in red, and every root's marker in the same color.
- **F7** turns it all on or off, **Alt+F7** opens a small menu drawn with the game's own interface (mouse or controller: left stick press + B; left stick press + Y switches it on or off). 15 languages, following the game's setting (`src/strings.h`).
- With the HD map add-on of [The Worst Map Mod](https://www.nexusmods.com/enshrouded/mods/220), the World Map and minimap show the Shroud at half strength while Deshrouded is on, or as much as the "Shroud on the map" slider (MapShroud, 50% by default) asks; "Only on the map" (MapOnly) keeps the world as in the game (shared block `Local\GreeneyeDeshrouded-<pid>`, `src/shared_state.h`).

Download and install instructions: see the [Nexus Mods page](https://www.nexusmods.com/enshrouded/mods/518). The player-facing readme is [dist/README.txt](dist/README.txt).

## Settings

`greeneye\deshrouded\deshrouded.ini`, each setting documented in the file. The zip does not ship it: the mod writes it with the defaults on first start, so an update never resets it. It is read again within a second of being saved, and the menu writes what the player changes into it.

## Building

Needs Visual Studio 2022 Build Tools (x64) and Python 3 with Pillow for the tools.

```
build.bat                     -> bin\loader\deshrouded.dll (deshrouded.ini built in), mod.json
build-dev.bat                 -> with DESHROUDED_DEV and GREENEYE_INPUT_TEST (testing aids; never ship it)
tools\package.py              -> dist\Deshrouded-<version>.zip
tools\make_nexus_images.py    -> dist\nexus\images\*.jpg
tools\swaptest                -> test of the code-swap helper used for the timer
```

The mod runs through the Greeneye Loader (API 2), on the client and on the dedicated server. Nothing is a fixed address: every game function is found by byte signature and layout offsets are read out of the game's own code at start (`src/layout_table.cpp`). If something is missing, the affected part (the menu, the timer, fast travel, the fog or the cloud hiding) stays off and `greeneye\loader.log` says why. Every detour holds a loader lease, so the mod hot reloads.

- `main.cpp`: settings, the ini watcher, the per-frame tick, the server side.
- `timer.h`: the Shroud timer (its drain sites swapped out while on, restored when off).
- `server.h`: whose world this is, and asking a server what it allows (one hidden chat line, `hidden_chat.h`).
- `cleared.h`: the patches of destroyed Shroud Roots, remembered per world and kept cleared.
- `areas.h`, `area_tiles.h`, `area_data.h`: which root each piece of Shroud belongs to, and giving it to the game.
- `area_draw.h`, `area_fog.h`: taking cleared areas out of the fog the game draws.
- `map_draw.h`, `map_fog.h`: taking cleared areas out of the game's own World Map pictures.
- `area_map.h`: tells the map mods which areas are cleared (shared memory).
- `fog.h`: the Shroud fog material's density, scaled by the slider.
- `roots.h`: the Shroud Root cloud and growth haze effects, hidden by their draw distance.
- `menu.h`, `native_panel.h`: the hotkeys and the panel, drawn in the in-game UI pass.
- `strings.h`: the menu's words in 15 languages.

## License

MIT, see [LICENSE](LICENSE). Made with the help of AI (Claude by Anthropic). Enshrouded and its assets belong to Keen Games.

## Building the optional controls

Run `kiln/build.ps1` with the .NET SDK and Kiln installed to build the optional controls. The standalone build needs neither.
