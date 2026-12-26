ZeroHour CrossPlay, an independent fork based on GeneralsX 1.5.1.

All players need this release, otherwise matches with AI players go out of sync.

## New in 1.6.18

- A lost connection to the online server comes back on its own, in the lobby and during a match.
- Online matches with AI players now count for a ranking of their own: https://zerohour.tigerware.eu/ranking. "View match online" on the score screen shows the result of the match.
- Saves of matches with AI players on maps without AI paths load reliably. Saves from 1.6.17 still load.
- After a lost connection, a match that has run for 30 seconds or less is no longer saved.
- No Rush: AI players no longer send units into a protected base or fire at it with unit abilities (Comanche rocket pods, laser missiles). They set off so that they arrive when No Rush ends.
- The AI follows the build order and army mix of online players, and uses more aircraft. Its aircraft strike on their own and fly around known anti-air defences.
- The AI also plays on maps that have no AI waypoints or were made without AI players.
- AI players with bonus money no longer sell their whole base in the first minute.
- Matches with only AI players no longer crash when an AI has no enemy left.
- First version for Android phones and tablets, with touch controls. "Copy to phone" in the CrossPlay options shows a QR code: scan it with the phone, and the game files are copied over the local network. A match goes on for three minutes while the phone is locked or another app is in front.
- Messages in the online lobby appear once instead of twice.
- The CrossPlay options also open when the game is installed in a folder of its own.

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
