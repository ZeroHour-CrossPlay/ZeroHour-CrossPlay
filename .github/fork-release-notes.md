ZeroHour CrossPlay, an independent fork based on GeneralsX 1.5.1.

Changes in older versions: [CHANGELOG.md](https://github.com/ZeroHour-CrossPlay/ZeroHour-CrossPlay/blob/main/CHANGELOG.md)

## New in 1.6.26

- No Rush also stops Hijackers, Saboteurs and car bombs. Before, a Hijacker could steal vehicles in a protected base.
- AI soldiers on their way to an oil derrick no longer turn back again and again to attack occupied buildings.
- The Maverick and Rush AI learned more from the best online players:
  - With every army, they take the oil derricks at their base in the first minutes, and leave the ones at a teammate's base to them.
  - Their factories no longer stand idle while there is money in the bank, and the second supply building comes earlier.
  - With GLA, a worker walks ahead early and digs a tunnel on the way to the enemy, and another one protects their own supplies.
  - Their Hijackers hunt enemy Dozers early. A stolen Dozer builds a Power Plant right away.
  - The Rush AI opens faster, attacks with its whole army and builds a Strategy Center, Propaganda Center or Palace.
  - Humvees stay out of range of slower enemies while the soldiers inside keep firing. Ambulances drive along and heal them, so they go home for repairs less often.
- Replays recorded with 1.6.22 or 1.6.23 play back as they were played again. Since 1.6.24, their AI players did other things than in the match.
- Online: after changing the map, a start position selected before could leave you without a Command Center.
- Switching to a smaller map removes the AI players that no longer fit. Human players stay.
- Online: adding or switching AI players no longer shows the previous selection again for a moment.
- Windows: the update inside the game no longer fails at some versions while unpacking.
- The update window says when the game unpacks the update and restarts, and why an update failed.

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

All builds require original Zero Hour game data. Follow the [installation guide](https://github.com/ZeroHour-CrossPlay/ZeroHour-CrossPlay/blob/main/docs/HOWTO/INSTALLATION.md).
