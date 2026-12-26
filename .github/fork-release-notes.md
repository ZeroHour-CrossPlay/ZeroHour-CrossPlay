ZeroHour CrossPlay, an independent fork based on GeneralsX 1.5.1.

## New in 1.6.19

- When the host pauses a match, everyone sees a countdown. After resuming, the match continues after 3 seconds.
- The host can pause for up to 5 minutes, or 2 minutes in online lobbies without a password. Choose 2, 5, or 10 minutes under "Longest pause as host" in the CrossPlay options (Gameplay).
- The online lobby lists running games in gray below the open ones, with the time since they started. Hold the mouse over a game to see its players.
- **Tooltips are back:** hold the mouse over a unit to see its name and owner, or over a supply pile to see the money left in it. On a touchscreen, hold a finger on it.
- The lobby list and match pages tell Rush AI and Maverick AI apart.
- Windows: the game no longer starts with a small window before it goes fullscreen, and it moves back when it ends up between two screens.
- Android: a long pause by the host no longer stops the match on a locked phone.

Changes in older versions: [CHANGELOG.md](https://github.com/ZeroHour-CrossPlay/ZeroHour-CrossPlay/blob/main/CHANGELOG.md)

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
