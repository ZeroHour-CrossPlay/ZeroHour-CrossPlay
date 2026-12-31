ZeroHour CrossPlay, an independent fork based on GeneralsX 1.5.1.

Changes in older versions: [CHANGELOG.md](https://github.com/ZeroHour-CrossPlay/ZeroHour-CrossPlay/blob/main/CHANGELOG.md)

## New in 1.6.28

- Replays now contain what the computer players did. They keep playing back correctly when a later version changes the AI. The files get larger, up to about 600 KB for a long match with many computer players.
- Replays also name the version they were recorded with.
- For older replays, `GeneralsXZH.exe -headless -replay <file> -addComputerCommands` saves a copy that contains it too, if the replay still plays back correctly.
- The Maverick AI varies more, and Maverick and Rush work with their team:
  - Against people, Maverick draws one of several armies that top players win with, for example Comanches, Marauders, Overlords or Nuke Cannons.
  - They answer the beacons of their teammates. Beside enemy defenses they attack with jets, a general's power and ground forces, beside an attacked base they help. They say what they do, and remove the beacon when it is done.
  - The Air Force General's Raptors gather for big strikes on tanks, troop transports and defenses, most of all where the team attacks, and fly home around air defenses.
  - Maverick's Auroras can destroy all air defenses of a place at once.
  - Maverick saves for Overlords and Emperors and equips them, and its Infantry General fights from Listening Outposts.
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
