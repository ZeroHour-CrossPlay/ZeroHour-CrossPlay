ZeroHour CrossPlay, an independent fork based on GeneralsX 1.5.1.

Changes in older versions: [CHANGELOG.md](https://github.com/ZeroHour-CrossPlay/ZeroHour-CrossPlay/blob/main/CHANGELOG.md)

## New in 1.6.28

- Replays now contain what the computer players did. They keep playing back correctly when a later version changes the AI. The files get larger, up to about 600 KB for a long match with many computer players.
- Replays also name the version they were recorded with.
- For older replays, `GeneralsXZH.exe -headless -replay <file> -addComputerCommands` saves a copy that contains it too, if the replay still plays back correctly.
- Computer players against people now save for Black Markets, Supply Drop Zones and Internet Centers before the supplies run out, and keep part of their money for defenses, as they already did among themselves. A Rush AI starts with that once its rush is over. Under pressure, too, they save for the first three. The USA starts as soon as it has three Humvees.
- Computer players keep their soldiers in captured buildings. Pathfinders or the soldiers of a Stinger Site no longer drive them out, and new attack groups don't take them from there. They step out only at the last moment, when a Dragon Tank, Toxin Tractor or the like comes at the building or a flash-bang is on its way, and go straight back in. They do so every time, while others nearby attack what drives them out. A Ranger that cannot catch them gets help from a second one.
- Computer players prefer safe supplies. Where a builder died, or an enemy stands, the army goes first, and a defense follows as soon as the supply center is under construction. Workers flee when they are shot at, and only return once the danger is gone.
- Computer players remember where they lost an attack without doing much damage. They only return there with a clearly stronger army, and units still on the way turn back.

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
