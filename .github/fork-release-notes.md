ZeroHour CrossPlay, an independent fork based on GeneralsX 1.5.1.

Changes in older versions: [CHANGELOG.md](https://github.com/ZeroHour-CrossPlay/ZeroHour-CrossPlay/blob/main/CHANGELOG.md)

## New in 1.6.22

- Online: a new game starts with the settings of the last one you hosted: map, computer players, armies, teams, colors, positions, money and No Rush. A player who joins again gets the same army and team back.
- A drop-down menu opens again with the first click after you chose something in it.
- Android: scroll lists and menus with two fingers. In a list or drop-down menu, the entry under your finger lights up and gets selected when you let go.
- Android: an online lobby stays open for ten minutes while the phone is locked or another app is in front.
- Android: the game no longer uses more and more memory while the phone is locked during a match, until Android ended it.
- Android: the game no longer crashes when the screen turns off, or you switch to another app, while it starts.
- If the connection to the server is lost for too long in the lobby, the game says so instead of "The host has left".
- Leaving a match no longer crashes the game after the connection to the lobby was lost.
- Android: the app downloads and installs updates itself. The first time, Android asks you to allow it.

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
