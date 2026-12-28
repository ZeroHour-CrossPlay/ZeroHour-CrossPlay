ZeroHour CrossPlay, an independent fork based on GeneralsX 1.5.1.

Changes in older versions: [CHANGELOG.md](https://github.com/ZeroHour-CrossPlay/ZeroHour-CrossPlay/blob/main/CHANGELOG.md)

## New in 1.6.26

- No Rush also stops Hijackers, Saboteurs and car bombs. Before, a Hijacker could steal vehicles in a protected base.

## New in 1.6.25

- Online: the host kicks a player by changing their slot to open, closed or an AI. This no longer worked since September. The player sees that they were kicked.
- If your version is too old to play online, the game offers the update right there. Windows, Mac and Linux install it and restart, Android installs it in the start screen of the app, and iPhone and iPad open the download page.
- Exit works right after surrendering. Before, the defeat message closed the menu, or the game kept running for up to 30 seconds when another player had already left.
- The Maverick and Rush AI learned more from the winners of online games:
  - They defend the narrow ways into their base early, in team games and against computers with bonus money.
  - With the Air Force general, they fly more King Raptors when their allies stand between them and the enemy, and build only a few Stealth Fighters.
  - With the Infantry general, they train fewer Minigunners and more Tank Hunters.
  - With GLA, they put the Supply Stash closer to the supplies, which brings more income.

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
