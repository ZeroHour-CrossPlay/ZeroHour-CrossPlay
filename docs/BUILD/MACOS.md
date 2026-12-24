# Building on macOS (Apple Silicon)

You need the Xcode command-line tools (`xcode-select --install`), [Homebrew](https://brew.sh), [vcpkg](https://github.com/microsoft/vcpkg) with `VCPKG_ROOT` pointing to it, and the [Vulkan SDK](https://vulkan.lunarg.com/sdk/home#mac) 1.4.341.1.

```sh
brew install cmake ninja meson pkg-config ccache autoconf autoconf-archive automake libtool \
  ffmpeg freetype fontconfig protobuf abseil openssl@3 glslang sdl3
git clone https://github.com/ZeroHour-CrossPlay/ZeroHour-CrossPlay.git
cd ZeroHour-CrossPlay
cmake --preset macos-vulkan
cmake --build build/macos-vulkan --target z_generals
```

`scripts/build/macos/bundle-macos-zh.sh` makes the `.app`. The release build with all its options is in [build-macos.yml](../../.github/workflows/build-macos.yml).
