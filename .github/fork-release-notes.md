ZeroHour CrossPlay, an independent fork based on GeneralsX 1.5.1.

Changes in older versions: [CHANGELOG.md](https://github.com/ZeroHour-CrossPlay/ZeroHour-CrossPlay/blob/main/CHANGELOG.md)

## New in 1.6.24

- A saved match is copied to the other players in every online lobby, with or without a password. Before, this did not work even with a password.
- Online lobbies with a password no longer limit the host's pauses to 2 minutes.
- After "Load Game", the lobby shows the computer players, teams, colors and armies of the saved match.
- The OK button for a lobby password is next to the entry field on every screen size.
- The Maverick and Rush AI learned from the winners of online games:
  - They claim supplies earlier, put supply centers at the best distance and buy the upgrades that pay off.
  - Their units shoot what they destroy the most value of, and attack waves grow after a failed attack.
  - They raid supply lines and oil derricks, and defend their own workers, trucks and buildings.
  - Their infantry mans buildings on the way into the base and rides along in Humvees.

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
