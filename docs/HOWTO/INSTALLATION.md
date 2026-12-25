# Installation

You need the original Zero Hour first, for example [from Steam](https://store.steampowered.com/app/2732960/). The First Decade, the EA App and retail CDs work too. Everyone in your group needs the same version. The game updates itself.

## Windows

1. Download [windows-x64-GeneralsXZH.zip](https://github.com/ZeroHour-CrossPlay/ZeroHour-CrossPlay/releases/latest/download/windows-x64-GeneralsXZH.zip).
2. Extract everything into your Zero Hour folder. In Steam, right-click the game, then **Manage** and **Browse local files**.
3. Start `GeneralsXZH.exe`. If Windows warns about an unknown app, choose **More info**, then **Run anyway**.

## macOS (Apple Silicon)

1. Download [macos-arm64-GeneralsXZH.zip](https://github.com/ZeroHour-CrossPlay/ZeroHour-CrossPlay/releases/latest/download/macos-arm64-GeneralsXZH.zip), extract it and move `GeneralsXZH.app` to Applications.
2. Copy your Zero Hour game files into `GeneralsX/GeneralsZH` and those of Generals into `GeneralsX/Generals`, both in your home folder.
3. Open the app. If macOS blocks it, allow it in **System Settings** under **Privacy & Security**.

## Linux (x86_64)

1. Download [linux-x86_64-GeneralsXZH.flatpak](https://github.com/ZeroHour-CrossPlay/ZeroHour-CrossPlay/releases/latest/download/linux-x86_64-GeneralsXZH.flatpak) and install it:
   ```sh
   flatpak install --user linux-x86_64-GeneralsXZH.flatpak
   ```
   It replaces an installed Flatpak of the original GeneralsX.
2. Copy your Zero Hour game files into `~/GeneralsX/GeneralsZH` and those of Generals into `~/GeneralsX/Generals`.
3. Start it from the app menu or with `flatpak run com.fbraz3.GeneralsXZH`.

## Android

You need a 64-bit phone or tablet with Android 9 or newer and Vulkan 1.1, about 3 GB of free space, and a PC with ZeroHour CrossPlay 1.6.18 or newer in the same network.

1. Open [android-arm64-GeneralsXZH.apk](https://github.com/ZeroHour-CrossPlay/ZeroHour-CrossPlay/releases/latest/download/android-arm64-GeneralsXZH.apk) on the phone and install it. Android asks once whether your browser may install apps.
2. On the PC, open **CrossPlay** in the main menu and choose **Copy to phone**. If Windows asks about network access, allow it.
3. Scan the code with the phone's camera, open the page and tap **Copy the game to this device**.

Without ZeroHour CrossPlay on the PC, open the app instead. It shows an address for the browser of a computer that has the game folder.

The app tells you about new versions. Install them over the old one, the game files and settings stay.

The file and folder names still contain "GeneralsX", the project this one is based on. The updater relies on them.
