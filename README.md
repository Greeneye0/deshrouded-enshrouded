# Deshrouded for Enshrouded

Customize Shroud fog, map visibility, time limits and fast travel.

## One ZIP for standalone and Kiln

Download **Deshrouded-1.0.5.zip** from [Releases](https://github.com/Greeneye0/deshrouded-enshrouded/releases/latest). Kiln is optional. Choose one method.

**Standalone** — Close the game and copy `dbgcore.dll` and the `greeneye` folder beside `enshrouded.exe`. Skip the `kiln` folder. Keep existing settings and saves. On Linux or Steam Deck, follow `LINUX.txt`.

**Kiln** — Close the game. In your Kiln profile, choose **Add Mod** and select the unopened ZIP. Keep both entries enabled, even if their names match. Greeneye runs the mod and Kiln provides the controls. Kiln includes the Greeneye runtime by default. If you disabled it, include it again in the runtime installer. Launch through Kiln and enter a world before checking or changing settings. The main menu may show defaults until the first sync.

### Switching from standalone to Kiln

Back up `greeneye/deshrouded` outside the game folder and leave the original folder in place. Keep the settings and player data. If moving all your manually installed Greeneye mods, move their standalone Greeneye loader (`dbgcore.dll` on Windows) to the backup before launching. Leave unrelated DLLs alone. If other mods still rely on that loader, check their requirements first. Follow the Kiln steps above and check your settings before cleaning up.

If you already used **Add Mod**, import the universal ZIP into the same profile. Keep both current entries enabled. Removing the Greeneye entry leaves only the controls.

Less Shroud. Thin the Shroud's fog with a slider, see the Shroud Roots without their cloud, take your time in the Shroud and fast travel out of it.

- **Shroud fog slider**: from the game's own fog (100%) down to none (0%). Only the look changes.
- **Shroud Roots in plain sight**: at 50% fog or less, the purple cloud around Shroud Roots and the blue haze of the small Shroud growths are hidden.
- **Unlimited time in the Shroud**: the timer never runs down (it shows the infinity sign). Optionally in deadly Shroud too.
- **Fast travel in the Shroud**: the "not possible while in the Shroud" check is gone; falling and being under water still block it.
- **F7** turns it all on or off, **Alt+F7** opens a small menu drawn with the game's own interface (mouse or controller: left stick press + B; left stick press + Y switches it on or off). 15 languages, following the game's setting (`src/strings.h`).
- With the HD map add-on of [The Worst Map Mod](https://www.nexusmods.com/enshrouded/mods/220), the World Map and minimap show no Shroud while Deshrouded is on, or as much as the "Shroud on the map" slider (MapShroud) asks; "Only on the map" (MapOnly) keeps the world as in the game (shared block `Local\GreeneyeDeshrouded-<pid>`, `src/shared_state.h`).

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
- `fog.h`: the Shroud fog material's density, scaled by the slider.
- `roots.h`: the Shroud Root cloud and growth haze effects, hidden by their draw distance.
- `menu.h`, `native_panel.h`: the hotkeys and the panel, drawn in the in-game UI pass.
- `strings.h`: the menu's words in 15 languages.

## License

MIT, see [LICENSE](LICENSE). Made with the help of AI (Claude by Anthropic). Enshrouded and its assets belong to Keen Games.

## Building the optional controls

Run `kiln/build.ps1` with the .NET SDK and Kiln installed to build the optional controls. The standalone build needs neither.
