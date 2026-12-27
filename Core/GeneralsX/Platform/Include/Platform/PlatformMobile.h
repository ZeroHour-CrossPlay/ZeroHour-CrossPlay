/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// PlatformMobile.h - iPad, iPhone and Android support
// GeneralsX @feature ClaudeCode 24/12/2026 One mobile layer for both systems.

#pragma once

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

#if defined(__ANDROID__)
#define GX_ANDROID 1
#else
#define GX_ANDROID 0
#endif

#if defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE
#define GX_IOS 1
#else
#define GX_IOS 0
#endif

#define GX_MOBILE (GX_IOS || GX_ANDROID)

#if GX_MOBILE

struct SDL_Window;
union SDL_Event;
class SDL3Mouse;
class GameWindow;

namespace GeneralsX
{
namespace Platform
{
namespace Mobile
{

// Before anything opens a file: log file, game data folder, user data folder, certificates.
// Returns false when the game data is missing; the player has been told by then.
bool prepareEnvironment();

// Before SDL's video subsystem starts.
void setSdlHints();

// Appends -xres/-yres for the screen, unless the player passed them.
void addScreenResolutionArguments(int &argc, char **&argv);

void installLifecycleWatcher();
bool isSuspended();

#if GX_ANDROID
// There is no drawing surface while the screen is off or another app is in front, and asking for one crashes.
// For the start of the game, before anything calls shouldPauseGame(). Returns false when the app gets closed.
bool waitUntilVisible();

// Leaves the game for the start screen of the app, which downloads and installs the update.
void installUpdate();
#endif

// SDL takes 0.1 seconds for this while an Android app is in the background, which would slow down a network match.
bool shouldPollEvents();

enum class NetworkGame { None, OnlineLobby, Match };

// Another app is in front, or the screen is locked. A network match goes on for three minutes then, so that
// a phone call does not end it for everybody, and a lobby stays open for ten. A pause by the host does not count.
// Call it every frame, after the events.
bool shouldPauseGame(NetworkGame networkGame, bool pausedByHost);

// Counts how often the app came back; the drawing surface is a new one each time on Android.
unsigned int getResumeCount();

void handleTouchEvent(SDL3Mouse *mouse, SDL_Window *window, const SDL_Event &event);
void updateTouch(SDL3Mouse *mouse, SDL_Window *window);

// One finger rests on the screen for longer than a tap.
bool isHoldingFinger();

// The row that gets selected when the finger leaves the list, or -1.
int getRowUnderFinger(GameWindow *list);

} // namespace Mobile
} // namespace Platform
} // namespace GeneralsX

#endif // GX_MOBILE
