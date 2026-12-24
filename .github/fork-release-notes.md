ZeroHour CrossPlay, an independent fork based on GeneralsX 1.5.1.

All players need this release, otherwise matches with AI players go out of sync.

## New in 1.6.17

- **The name ZeroHour CrossPlay everywhere.** The main menu button and options, the online login, the default lobby name, the Linux and macOS app and its icon no longer say GeneralsX or Generals Online. The names of the downloads, the exe and your game folders stay.
- **The update button** in the main menu looks like the other buttons, its text stays inside, and one click installs the update and restarts the game. Click it during the download and it does so as soon as the download is done.
- **Shorter version names.** From 1.6.18 on, releases are only named by their number. Versions before 1.6.17 cannot read that form, so install this release first.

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

All builds require original Zero Hour game data. Follow the [installation guide](https://github.com/ZeroHour-CrossPlay/ZeroHour-CrossPlay/blob/main/docs/HOWTO/INSTALLATION.md).
