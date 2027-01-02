ZeroHour CrossPlay, an independent fork based on GeneralsX 1.5.1.

Changes in older versions: [CHANGELOG.md](https://github.com/ZeroHour-CrossPlay/ZeroHour-CrossPlay/blob/main/CHANGELOG.md)

## New in 1.6.28

- Replays name the version they were recorded with.
- Computer players against people now save for Black Markets, Supply Drop Zones and Internet Centers before the supplies run out, and keep part of their money for defenses, as they already did among themselves. A Rush AI starts with that once its rush is over. It sells its Command Center only when the enemy is near, with China only in a duel and with USA never, so that it can replace lost Dozers. A building they have the money for no longer waits behind others. Under pressure, too, they save for the first three. The USA starts as soon as it has three Humvees.
- Computer players keep their soldiers in captured buildings. Pathfinders or the soldiers of a Stinger Site no longer drive them out, and new attack groups don't take them from there. They step out only at the last moment, when a Dragon Tank, Toxin Tractor or the like comes at the building or a flash-bang is on its way, and go back in, both no faster than good players do. Others nearby attack what drives them out. A Ranger that cannot catch them gets help from a second one.
- Computer players prefer safe supplies. Where a builder died, or an enemy stands at the place or on the way, no other goes before the army has cleared it, and the army stays until the building stands. A defense follows as soon as the supply center is under construction. Workers flee when they are shot at, to nearby soldiers or defenses if there are any, and only return once the danger is gone. Until then no new ones are sent there.
- Computer players cancel buildings that would be destroyed before they are finished, and get their money back. With USA and China they also sell finished buildings that are about to be destroyed, and with every faction those that an enemy is about to capture.
- Computer players get a lost War Factory or Barracks back first, with the buildings it needs, don't rebuild where the enemy still stands, and move to a safer place when their base has fallen. They sell supply centers without supplies, all but one, and build new ones only at supplies that are safe or that their army can take.
- Computer players no longer stop building while one of their builders walks across the map, or when there is no room for a building near the middle of their base. The Air Force General between two teammates builds Supply Drop Zones as well. A builder that they send away stops building, as yours does.
- Computer players with China keep at least one soldier in each of their bunkers, and up to five when an attack is near.
- Computer players remember where they lost an attack without doing much damage. They only return there with a clearly stronger army, and units still on the way turn back.
- The Maverick AI varies more, and Maverick and Rush work with their team:
  - Against people, Maverick draws one of several armies that top players win with, for example Comanches, Marauders, Battle Buses, Overlords, Helixes or Nuke Cannons.
  - Maverick buys what winning top players buy early, in the middle and late in a match: later fewer Rangers and Rebels and more Auroras, Comanches and Rocket Buggies. It no longer builds Sentry Drones.
  - With USA, Maverick builds Avengers for the number of enemy aircraft it has seen. Most of them drive among the tanks, which are as slow. Humvees stay fast, and close up to the Avengers when aircraft come. Where aircraft destroyed a building, half of them stand guard for a while, and the Rush AI builds them, too. Late in the match a single Microwave Tank comes along and switches off defenses, preferably healthy ones, or a building that a Ranger then captures: its owner can't sell it while the beam is on.
  - Combat Cycles of Maverick's Demolition General, which come with a Terrorist, drive round the defenses to power plants and lasting income, and hit expensive tanks and artillery that are busy firing.
  - Maverick's Battle Buses keep their distance as Humvees do, and all passengers but one leave a shot-down bus before its wreck falls.
  - They answer the beacons of their teammates. Beside enemy defenses they attack with jets, a general's power and ground forces, beside an attacked base they help. They say what they do, and remove the beacon when it is done.
  - The Air Force General's Raptors gather for big strikes on tanks, troop transports and defenses, most of all where the team attacks, and fly home around air defenses.
  - Maverick's Auroras can destroy all air defenses of a place at once.
  - Maverick saves for Overlords and Emperors and equips them, and its Infantry General fights from Listening Outposts.
  - Maverick switches between its army and lasting income, as top players do, and does both at once when it earns enough. It no longer stands there without an army while it saves for an Overlord.
  - Units that are told to retreat no longer drive at the enemy first, and Humvees no longer drive backwards.
  - They drive Humvees and ambulances with the same orders a player gives, at most five a second, and send them in groups.
  - With USA, they put two to four rocket soldiers into each Humvee, whatever army they play. New Humvees wait in front of the Barracks for them, and the War Factory stands beside it. How many soldiers, and whether a second Barracks follows later, differs from match to match.
  - GLA uses the scan of the Radar Van against invisible attackers.

## Good to know

- Grid hotkeys and keyboard-layout-aware labels are enabled by default. Set `GridHotkeys = No` and `KeyboardOverlay = No` in `Options.ini` to turn them off.
- Customizable default keys include Select Same Type, Select All, Stop, Return to Base, Idle Worker, Beacon, and Generals Promotions. Use `KeyBindings = Retail` for the original bindings.
- Logs map transfers to `MapTransfer.log` in the options directory.
- For multiplayer, use the same release and mod versions across players.

## Downloads

- Windows x64 — extract `windows-x64-GeneralsXZH.zip` into an existing licensed Zero Hour installation. Keep the executable and bundled DLLs together.
- macOS Apple Silicon — extract `macos-arm64-GeneralsXZH.zip` and move `GeneralsXZH.app` to Applications.
- Linux x64 — run `flatpak install --user linux-x86_64-GeneralsXZH.flatpak` and put the Zero Hour game data into `~/GeneralsX/GeneralsZH`. It replaces an installed Flatpak of the original GeneralsX.
- Android (64-bit, Android 9 or newer, Vulkan 1.1): install `android-arm64-GeneralsXZH.apk`, then copy the game from your PC with "Copy to phone".
- iPhone and iPad (iOS 16.3 or newer, test version): install `ios-arm64-GeneralsXZH.ipa` from a computer, see the installation guide. It has not been tried on a real device yet.

All builds require original Zero Hour game data. Follow the [installation guide](https://github.com/ZeroHour-CrossPlay/ZeroHour-CrossPlay/blob/main/docs/HOWTO/INSTALLATION.md).
