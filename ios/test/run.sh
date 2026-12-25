#!/bin/bash
# Tests the start screen of the iPhone and iPad app in Apple's simulator, on a Mac: link, copying, start of the game.
# It uses the real SDL and the real server of the PC version, and made-up game files. Screenshots go to $OUT.
set -euo pipefail
cd "$(dirname "$0")/../.."
OUT=${OUT:-$PWD/build/ios-test}
SDL=$OUT/SDL
APP=$OUT/Test.app
ID=eu.tigerware.zerohour
mkdir -p "$OUT/shots"

version=$(grep -oE 'SDL3_VERSION "[0-9.]+' cmake/sdl3.cmake | grep -oE '[0-9.]+$' | head -1)
if [ ! -f "$SDL/build/libSDL3.a" ]; then
	mkdir -p "$SDL"
	curl -fsSL "https://github.com/libsdl-org/SDL/releases/download/release-$version/SDL3-$version.tar.gz" | tar xz -C "$SDL" --strip-components 1
	cmake -S "$SDL" -B "$SDL/build" -G Ninja -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator -DCMAKE_OSX_ARCHITECTURES="$(uname -m)" \
		-DCMAKE_OSX_DEPLOYMENT_TARGET=16.3 -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TESTS=OFF -DSDL_CAMERA=OFF -DCMAKE_BUILD_TYPE=Release > "$OUT/sdl.log"
	cmake --build "$SDL/build" >> "$OUT/sdl.log"
fi

rm -rf "$APP" && mkdir -p "$APP"
source=Core/GeneralsX/Platform/iOS/Source
xcrun -sdk iphonesimulator clang++ -target "$(uname -m)-apple-ios16.3-simulator" -std=c++20 -Wall -fobjc-arc -I"$SDL/include" \
	-x objective-c++ $source/SetupScreen.mm $source/PcDownload.cpp ios/test/main.cpp -x none "$SDL/build/libSDL3.a" -o "$APP/GeneralsXZH" \
	-framework UIKit -framework Foundation -framework Metal -framework QuartzCore -framework CoreGraphics -framework AVFoundation -framework AudioToolbox \
	-framework CoreAudio -framework CoreBluetooth -framework CoreMotion -framework GameController -framework OpenGLES -framework CoreHaptics -framework CoreMedia \
	-framework CoreVideo -framework ImageIO -framework UniformTypeIdentifiers -framework IOKit -liconv
cp ios/Info.plist.in "$APP/Info.plist"
plutil -replace UIRequiredDeviceCapabilities -json '["metal"]' "$APP/Info.plist"
plutil -replace CFBundleSupportedPlatforms -json '["iPhoneSimulator"]' "$APP/Info.plist"
plutil -lint "$APP/Info.plist"
codesign -s - "$APP"
clang++ -std=c++20 -O1 Core/GeneralsX/UI/Source/PhoneTransfer.cpp ios/test/server.cpp -o "$OUT/server"

mkdir -p "$OUT/pc/zh/Data/Scripts" "$OUT/pc/gen"
[ -f "$OUT/pc/zh/INIZH.big" ] || {
	head -c 3000001 /dev/urandom > "$OUT/pc/zh/INIZH.big"
	head -c 1500000000 /dev/zero > "$OUT/pc/zh/TexturesZH.big"
	head -c 17 /dev/urandom > "$OUT/pc/zh/Data/Scripts/SkirmishScripts.scb"
	head -c 5000000 /dev/urandom > "$OUT/pc/gen/INI.big"
}

device=$(xcrun simctl list devices available | grep -E "${DEVICE:-iPhone 16 \(}" | head -1 | grep -oE '[0-9A-F-]{36}')
xcrun simctl boot "$device" 2>/dev/null || true
xcrun simctl bootstatus "$device" -b > /dev/null
# Nobody is here to tap "Open" when iOS asks whether a link may open the app. It reads the answer when it starts.
xcrun simctl spawn "$device" defaults write com.apple.launchservices.schemeapproval "com.apple.CoreSimulator.CoreSimulatorBridge-->zerohour" $ID
xcrun simctl shutdown "$device"
xcrun simctl boot "$device"
xcrun simctl bootstatus "$device" -b > /dev/null
shot() { xcrun simctl io "$device" screenshot "$OUT/shots/${NAME:-iphone}-$1.png" > /dev/null 2>&1; }
until_log() {
	for _ in $(seq "$2"); do grep -q "$1" "$log" && return 0; sleep 1; done
	echo "FAILED: '$1' did not happen"; cat "$log"; shot failed
	sample "$(pgrep -f Test.app/GeneralsXZH | head -1)" 3 -file "$OUT/stuck.log" > /dev/null 2>&1 || true
	exit 1
}
serve() {
	: > "$OUT/server.log"
	"$OUT/server" "$OUT/pc/zh" "$OUT/pc/gen" > "$OUT/server.log" &
	server=$!
	for _ in $(seq 60); do address=$(head -1 "$OUT/server.log"); [ -n "$address" ] && return 0; sleep 1; done
	echo "FAILED: the server did not start"; exit 1
}
start() { xcrun simctl terminate "$device" $ID 2>/dev/null || true; : > "$log"; xcrun simctl launch --stderr="$log" "$device" $ID; }

log=$OUT/app.log
xcrun simctl uninstall "$device" $ID 2>/dev/null || true
xcrun simctl install "$device" "$APP"
data=$(xcrun simctl get_app_container "$device" $ID data)/Documents

echo "== 1. Without the game"
start
until_log "SETUP: ZeroHour CrossPlay needs" 30
sleep 3; shot 1-ask

echo "== 2. The scanned code while the app is open"
serve
trap 'kill $server 2>/dev/null || true' EXIT
echo "$address"
xcrun simctl openurl "$device" "zerohour${address#http}"
sleep 2; shot 2-copy
until_log "SETUP: done" 120
until_log "TEST: window open" 120
sleep 2; shot 3-game
wait $server || true
grep -q "^done" "$OUT/server.log"
diff -r "$OUT/pc/zh" "$data/Zero Hour"
diff -r "$OUT/pc/gen" "$data/Generals"
xattr "$data/Zero Hour" | grep -q com_apple_backup_excludeItem && echo "left out of the backup"

echo "== 3. The next start goes straight to the game"
start
until_log "TEST: window open" 120
if grep -q SETUP: "$log"; then echo "FAILED: the screen came up again"; exit 1; fi

echo "== 4. A code that starts the app, with the game already there and no PC"
xcrun simctl terminate "$device" $ID
xcrun simctl openurl "$device" "zerohour://192.168.250.250:8090/0123abcd"
sleep 5; shot 4-again

echo "== 5. The page behind the code"
serve
# The first start of Safari can take longer than simctl waits.
for _ in 1 2 3; do xcrun simctl openurl "$device" "$address" && break; sleep 10; done
sleep 8; shot 5-page
echo "PASSED"
