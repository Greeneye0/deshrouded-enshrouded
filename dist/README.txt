Deshrouded 1.1.0 for Enshrouded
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
4. With The Worst Map Mod and its HD Map add-on, the World Map and the minimap show the Shroud
   at half strength while Deshrouded is on, and F7 works with the map open. The Shroud on the map
   slider sets how much of it stays (50% at first; 0% = none, 100% = as in the game).
5. Only on the map (menu switch, MapOnly in the settings): the World Map and minimap lose the
   Shroud, while the world keeps its fog, timer and fast travel rule as in the game.
6. No Shroud at all (menu switch, off by default; NoShroud in the settings): everything at once.
   No fog, unlimited time in deadly Shroud too with no timer or Shroud text on the screen, no
   sizzle in deadly Shroud, fast travel, and you can build in the Shroud. The rows under it keep their values for when you switch it off. The
   other building rules stay: a Flame Altar, no-build zones, the altar limit, enemies nearby.
7. Cleared Shroud stays gone (menu switch, off by default; KeepClearedShroud in the settings): the
   patch of Shroud a destroyed Shroud Root clears never comes back in that world, and you can
   build there. Roots destroyed before you had this version are not known: destroy them once
   more when they have grown back, or see 9. All other Shroud stays as it is.
8. Shroud Root Progress (menu switch, off by default; ShroudRootProgress in
   the settings): the more Shroud Roots you destroy, the more of the world is free of Shroud for
   good. Destroying a root clears all the Shroud nearer to it than to another root, and
   it stays gone. All 79 roots count, the 23 in Elixir Wells too, so a big Shroud area with
   several roots clears piece by piece, on the World Map and minimap too. The red sea around the
   map stays.
9. Count earlier roots (menu switch, off by default; CountEarlierRoots in the settings): with Shroud Root
   Progress, the roots you and the players with you destroyed before you had this version count
   too, so you need not destroy them again. The game remembers them with each character, whatever
   world they were in: a player who has destroyed them all clears the whole world. Off:
   everyone starts fresh. Whoever runs the world decides this, and a dedicated server uses its
   own deshrouded.ini. Switching it off takes those areas back. One root of the 79, at the Vorgoth fight, is not remembered by the
   game and has to be destroyed again.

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
leaves something out, the menu says so, and a timer that is running always stays on the screen
and the Shroud keeps its sounds.
Cleared Shroud stays gone: decided where the world runs too. A dedicated server needs
KeepClearedShroud=true in its own deshrouded.ini, and players who join switch it on as well.
Shroud Root Progress: the same, with ShroudRootProgress=true. To count the roots its players
destroyed before, add CountEarlierRoots=true.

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
  NoShroud             false: no Shroud at all, everything at once
  KeepClearedShroud    false: Shroud cleared by destroying a Shroud Root never comes back
  ShroudRootProgress   false: a destroyed Shroud Root clears its whole area, for good
  CountEarlierRoots    false: with ShroudRootProgress, roots destroyed before count too
  MapOnly              false: only the map and minimap lose the Shroud
  MapShroud            50: percent of the Shroud the HD map and minimap still show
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
