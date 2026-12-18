Deshrouded 1.0.7 for Enshrouded
===============================

Less Shroud: thin its fog with a slider, see the Shroud Roots without their cloud, take your time
in the Shroud and fast travel out of it.

How to use it
-------------
1. Load into a world. Deshrouded is on: the Shroud's fog is at 30% of the game's, the Shroud
   timer doesn't run down (it shows the infinity sign), and fast travel works in the Shroud.
   At 50% fog or less, the purple cloud around Shroud Roots and the blue haze of the small
   Shroud growths are hidden as well.
2. F7 turns everything off and on; a short message on the screen says which.
3. Alt+F7 opens the Deshrouded menu (in the world or over the World Map): the switch, Only on
   the map, the Shroud fog slider (100% = the game's own fog, 0% = none), Shroud on the map,
   Unlimited time in the Shroud, Also in deadly Shroud (off by default) and
   Fast Travel in the Shroud. Use it with the mouse. Click a slider's percentage to type a value
   (Enter sets it, Esc leaves it). Esc or Close when you are done.
   Controller: hold the left stick in and press B for the menu (left stick and Y switch Deshrouded on or off);
   D-pad Up and Down move through the menu, Left and Right change the setting, B closes.
4. With The Worst Map Mod and its HD Map add-on, the World Map and the minimap show no Shroud
   while Deshrouded is on, and F7 works with the map open. The Shroud on the map slider brings
   back as much of the map's Shroud as you like (0% = none, 100% = as in the game).
5. Only on the map (menu switch, MapOnly in the settings): the World Map and minimap lose the
   Shroud, while the world keeps its fog, timer and fast travel rule as in the game.
6. No Shroud at all (menu switch, off by default; NoShroud in the settings): everything at once.
   No fog, unlimited time in deadly Shroud too with no timer on the screen, fast travel, and you
   can build in the Shroud. The rows under it keep their values for when you switch it off. The
   other building rules stay: a Flame Altar, no-build zones, the altar limit, enemies nearby.

Install
-------
1. Close Enshrouded.
2. Open the game folder (Steam: right-click Enshrouded > Manage > Browse local files).
3. Copy everything from this zip into it, keeping the folders: dbgcore.dll next to
   enshrouded.exe, and the greeneye\deshrouded folder.
4. Start the game.

Playing alone or hosting: that's all.
Dedicated server: the timer and fast travel are decided by the server, so copy the same files
into the server's folder too (next to enshrouded_server.exe). It reads its own
greeneye\deshrouded\deshrouded.ini. The fog and the Root clouds need nothing on the server.

Vortex: "Mod Manager Download" works with Vortex's Enshrouded extension 0.4.1 or newer, which
puts the Greeneye Loader in place for you.

Linux (Steam Deck, Proton, Wine): after copying the files,
1. rename dbgcore.dll to dinput8.dll (Wine never loads the name dbgcore.dll), and
2. in Steam, right-click Enshrouded > Properties > Launch Options and enter
       WINEDLLOVERRIDES="dinput8=n,b" %command%
greeneye\linux\LINUX.txt has the full guide: Lutris, plain Wine, dedicated servers, and what
to do when another mod already uses dinput8.dll.

Multiplayer
-----------
The fog and the Root clouds are on your own game, on any server. The timer and fast travel are
decided where the world runs: by you when you play alone or host (then for everyone in your
world), by the server on a dedicated server. On a server or host without Deshrouded they stay
as in the game.
No Shroud at all: the same goes for building in the Shroud. Everyone who wants to build there needs
the mod, and a dedicated server needs NoShroud=true in its own deshrouded.ini. Where the server
leaves something out, the menu says so, and a timer that is running always stays on the screen.

Settings
--------
greeneye\deshrouded\deshrouded.ini (made on the first start), each setting explained in the
file. Changes apply within a second of saving it, and the menu writes what you change into the
same file.
  Enabled              everything on or off (F7)
  ShroudFog            30: percent of the game's fog; 50 or less also hides the Root clouds;
                       tenths under 2% (0.5 and so on)
  UnlimitedTime        true: the Shroud timer never runs down
  AlsoInDeadlyShroud   false: the same in deadly Shroud
  FastTravelInShroud   true
  MapOnly              false: only the map and minimap lose the Shroud
  MapShroud            0: percent of the Shroud the HD map and minimap still show
                       (The Worst Map Mod 1.3.69's Settings > Shroud on the Map changes it too)
  [Keys]               ToggleDeshrouded=F7, Pad:LS+Y and OpenMenu=Alt+F7, Pad:LS+B
  [Menu] Language      auto (the game's), or one of the 15 languages

Updates
-------
If the game changes something the mod needs, that part switches itself off instead of risking
a crash, and greeneye\loader.log says which.

Uninstall
---------
Delete greeneye\deshrouded. If no other Greeneye mod is left, also delete dbgcore.dll and the
greeneye folder.

Problems? Post greeneye\loader.log from the game folder on the mod's Nexus page.
https://github.com/Greeneye0/deshrouded-enshrouded
