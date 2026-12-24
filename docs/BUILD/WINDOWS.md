# Building on Windows

You need Visual Studio 2022 or newer with **Desktop development with C++**, Git, and [vcpkg](https://github.com/microsoft/vcpkg) with `VCPKG_ROOT` pointing to it. vcpkg fetches the other libraries.

In a "x64 Native Tools Command Prompt":

```bat
git clone https://github.com/ZeroHour-CrossPlay/ZeroHour-CrossPlay.git
cd ZeroHour-CrossPlay
cmake --preset win64
cmake --build build/win64 --config RelWithDebInfo --target z_generals
```

The game is `build/win64/GeneralsMD/RelWithDebInfo/GeneralsXZH.exe`. The release build with all its options is in [build-windows.yml](../../.github/workflows/build-windows.yml).
