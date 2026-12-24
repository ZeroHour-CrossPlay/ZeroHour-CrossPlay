# Building on Linux (x86_64)

The simplest way is the Flatpak, which brings its own compiler and libraries. You need Git, Python 3, `flatpak`, `flatpak-builder` and `elfutils`.

```sh
git clone https://github.com/ZeroHour-CrossPlay/ZeroHour-CrossPlay.git
cd ZeroHour-CrossPlay
flatpak --user remote-add --if-not-exists flathub https://flathub.org/repo/flathub.flatpakrepo
./scripts/build/linux/build-linux-flatpak.sh linux64-deploy GeneralsMD
flatpak install --user build/linux-x86_64-GeneralsXZH.flatpak
```

To build without Flatpak, use the `linux64-deploy` preset with CMake, Ninja and [vcpkg](https://github.com/microsoft/vcpkg), or `scripts/build/linux/docker-build-linux-zh.sh` in Docker.
