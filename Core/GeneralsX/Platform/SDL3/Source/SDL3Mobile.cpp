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

// SDL3Mobile.cpp - start, folders and app lifecycle on iOS and Android
// GeneralsX @feature ClaudeCode 24/12/2026 The lifecycle handling and the iOS start follow the
// iPad port by Ammaar Reshi (github.com/ammaarreshi/Generals-Mac-iOS-iPad, GPL v3).

#include "Platform/PlatformMobile.h"

#if GX_MOBILE

#include <SDL3/SDL.h>

#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

#if GX_ANDROID
#include <SDL3/SDL_system.h>
#include <jni.h>
#else
#include "../../iOS/Source/SetupScreen.h"
#endif

extern SDL_Window *TheSDL3Window;

namespace fs = std::filesystem;

namespace GeneralsX
{
namespace Platform
{
namespace Mobile
{
namespace
{

std::atomic<bool> s_background{false};
std::atomic<bool> s_inactive{false};
std::atomic<bool> s_activityPaused{false};
std::atomic<unsigned int> s_updateCount{0};
std::atomic<unsigned int> s_resumeCount{0};
std::atomic<Uint64> s_backgroundSince{0};

constexpr Uint64 BACKGROUND_MATCH_MS = 3 * 60 * 1000;
constexpr Uint64 BACKGROUND_LOBBY_MS = 10 * 60 * 1000;

void suspend(std::atomic<bool> &reason)
{
	if (!isSuspended())
		s_backgroundSince.store(SDL_GetTicks());
	reason.store(true);
}

bool SDLCALL lifecycleWatcher(void *, SDL_Event *event)
{
	switch (event->type)
	{
		case SDL_EVENT_WILL_ENTER_BACKGROUND:
		case SDL_EVENT_DID_ENTER_BACKGROUND:
			suspend(s_background);
			break;
		case SDL_EVENT_DID_ENTER_FOREGROUND:
			if (s_background.exchange(false))
				s_resumeCount.fetch_add(1);
			break;
#if GX_IOS
		// The app switcher and Control Center take the Metal layer without a background transition.
		// Drawing during that time ends in a crash later.
		case SDL_EVENT_WINDOW_FOCUS_LOST:
			s_inactive.store(true);
			break;
		case SDL_EVENT_WINDOW_FOCUS_GAINED:
			s_inactive.store(false);
			break;
#endif
		default:
			break;
	}
	return true;
}

// stderr of an app is not visible to anyone, so it goes into a file next to the game data.
// The log of the previous session stays: it is often all that is left after a crash.
void redirectLog(const std::string &folder)
{
	const std::string log = folder + "/ZeroHourCrossPlay.log";
	rename(log.c_str(), (folder + "/ZeroHourCrossPlay-previous.log").c_str());
	if (freopen(log.c_str(), "w", stderr))
		setvbuf(stderr, nullptr, _IOLBF, 0);
}

bool hasFile(const std::string &folder, const char *name)
{
	std::error_code error;
	for (const fs::directory_entry &entry : fs::directory_iterator(folder, error))
	{
		if (SDL_strcasecmp(entry.path().filename().string().c_str(), name) == 0)
			return true;
	}
	return false;
}

bool hasGameData(const std::string &folder)
{
	return hasFile(folder, "INIZH.big");
}

#if GX_ANDROID
template <typename... Arguments>
void tellActivity(const char *method, const char *signature, Arguments... arguments)
{
	JNIEnv *env = static_cast<JNIEnv *>(SDL_GetAndroidJNIEnv());
	jobject activity = static_cast<jobject>(SDL_GetAndroidActivity());
	if (!env || !activity)
		return;
	jclass type = env->GetObjectClass(activity);
	if (jmethodID id = env->GetMethodID(type, method, signature))
		env->CallVoidMethod(activity, id, arguments...);
	env->ExceptionClear();
	env->DeleteLocalRef(type);
	env->DeleteLocalRef(activity);
}
#endif

// Copying the "Zero Hour" folder as a whole is the obvious thing to do, so look one level down too.
std::string findGameData(const std::string &root)
{
	if (hasGameData(root))
		return root;
	std::error_code error;
	for (const fs::directory_entry &entry : fs::directory_iterator(root, error))
	{
		std::error_code entryError;
		if (entry.is_directory(entryError) && hasGameData(entry.path().string()))
			return entry.path().string();
	}
	return std::string();
}

// The first game, whose archives Zero Hour needs too. Steam keeps them inside the Zero Hour folder.
std::string findBaseGame(const std::string &root)
{
	std::error_code error;
	for (const fs::directory_entry &entry : fs::directory_iterator(root, error))
	{
		std::error_code entryError;
		if (entry.is_directory(entryError) && hasFile(entry.path().string(), "INI.big")
			&& !hasGameData(entry.path().string()))
			return entry.path().string();
	}
	return std::string();
}

} // namespace

bool prepareEnvironment()
{
	std::string dataRoot;
	std::string resources;

#if GX_ANDROID
	const char *external = SDL_GetAndroidExternalStoragePath();
	const char *internal = SDL_GetAndroidInternalStoragePath();
	if (!external || !internal)
		return false;
	// <Android/data/app/files>: reachable over USB. The app copies its fonts and certificates to <resources>.
	dataRoot = external;
	resources = std::string(internal) + "/resources";
	setenv("HOME", external, 1);
	setenv("XDG_DATA_HOME", (dataRoot + "/UserData").c_str(), 1);
#else
	const char *home = getenv("HOME");
	const char *base = SDL_GetBasePath();
	if (!home || !base)
		return false;
	// The app's folder in the Files app.
	dataRoot = std::string(home) + "/Documents";
	resources = base;
#endif

	redirectLog(dataRoot);
	setenv("GX_BUNDLE_FONTS", (resources + "/fonts").c_str(), 1);
	setenv("GX_CA_FILE", (resources + "/cacert.pem").c_str(), 1);

#if GX_IOS
	runSetupScreen(dataRoot, [&dataRoot] { return !findGameData(dataRoot).empty(); });
#endif
	const std::string gameData = findGameData(dataRoot);
	if (gameData.empty())
	{
		fprintf(stderr, "FATAL: no game data (INIZH.big) below %s\n", dataRoot.c_str());
#if GX_IOS
		const char *where = "Copy your Zero Hour folder (with the .big files) into \"ZeroHour CrossPlay\" "
			"in the Files app, then start the game again.";
#else
		const char *where = "The Zero Hour game files are missing. Start the app again and choose your Zero Hour folder.";
#endif
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "ZeroHour CrossPlay", where, nullptr);
		return false;
	}

	if (chdir(gameData.c_str()) != 0)
	{
		fprintf(stderr, "FATAL: chdir(%s): %s\n", gameData.c_str(), strerror(errno));
		return false;
	}
	setenv("CNC_GENERALS_ZH_PATH", gameData.c_str(), 1);
	fprintf(stderr, "INFO: game data in %s\n", gameData.c_str());

	const std::string baseGame = gameData == dataRoot ? std::string() : findBaseGame(dataRoot);
	if (!baseGame.empty())
	{
		setenv("CNC_GENERALS_PATH", baseGame.c_str(), 1);
		fprintf(stderr, "INFO: base game in %s\n", baseGame.c_str());
	}

	std::error_code copyError;
	fs::copy_file(resources + "/generalsx.big", gameData + "/generalsx.big", fs::copy_options::overwrite_existing, copyError);
	if (copyError)
		fprintf(stderr, "WARNING: generalsx.big: %s\n", copyError.message().c_str());
	return true;
}

void setSdlHints()
{
	// SDL would turn the first finger into a mouse and get in the way of the gestures.
	SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
	SDL_SetHint(SDL_HINT_MOUSE_TOUCH_EVENTS, "0");
	SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
#if GX_IOS
	SDL_SetHint(SDL_HINT_IOS_HIDE_HOME_INDICATOR, "2");
#else
	SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
	SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE, "0"); // See shouldPauseGame().
#endif
}

void addScreenResolutionArguments(int &argc, char **&argv)
{
	static char *arguments[64];
	static char xresFlag[] = "-xres";
	static char yresFlag[] = "-yres";
	static char xres[16];
	static char yres[16];

	for (int i = 1; i < argc; ++i)
	{
		if (strcmp(argv[i], xresFlag) == 0 || strcmp(argv[i], yresFlag) == 0)
			return;
	}

	int width = 0;
	int height = 0;
	SDL_GetWindowSizeInPixels(::TheSDL3Window, &width, &height);
	if (width < height)
	{
		// The rotation to landscape may still be under way.
		const int swap = width;
		width = height;
		height = swap;
	}
	if (height <= 0 || argc > 58)
		return;

	snprintf(xres, sizeof(xres), "%d", width & ~1);
	snprintf(yres, sizeof(yres), "%d", height & ~1);
	int count = 0;
	for (int i = 0; i < argc; ++i)
		arguments[count++] = argv[i];
	arguments[count++] = xresFlag;
	arguments[count++] = xres;
	arguments[count++] = yresFlag;
	arguments[count++] = yres;
	arguments[count] = nullptr;
	argc = count;
	argv = arguments;
	fprintf(stderr, "INFO: screen resolution %sx%s\n", xres, yres);
}

void installLifecycleWatcher()
{
	SDL_AddEventWatch(lifecycleWatcher, nullptr);
}

bool isSuspended()
{
	return s_background.load() || s_inactive.load();
}

#if GX_ANDROID
bool waitUntilVisible()
{
	SDL_PumpEvents();
	while (s_background.load() || s_activityPaused.load())
	{
		if (SDL_HasEvent(SDL_EVENT_QUIT))
			return false;
		SDL_Delay(20);
		SDL_PumpEvents();
	}
	s_inactive.store(false);
	return true;
}

void installUpdate()
{
	tellActivity("installUpdate", "()V");
}
#endif

bool shouldPollEvents()
{
	return !(s_background.load() && s_activityPaused.load());
}

bool shouldPauseGame(NetworkGame networkGame, bool pausedByHost)
{
	s_updateCount.fetch_add(1);
#if GX_ANDROID
	static NetworkGame current = NetworkGame::None;
	if (networkGame != current)
	{
		if ((networkGame == NetworkGame::None) != (current == NetworkGame::None))
			tellActivity("setNetworkGameRunning", "(Z)V", static_cast<jboolean>(networkGame != NetworkGame::None));
		current = networkGame;
		// A match that starts while the player is away gets its own three minutes.
		s_backgroundSince.store(SDL_GetTicks());
	}
	if (!s_activityPaused.load())
		s_inactive.store(false);
	if (pausedByHost)
		s_backgroundSince.store(SDL_GetTicks());
	if (networkGame != NetworkGame::None && isSuspended())
		return SDL_GetTicks() - s_backgroundSince.load() > (networkGame == NetworkGame::Match ? BACKGROUND_MATCH_MS : BACKGROUND_LOBBY_MS);
#else
	(void)networkGame;
	(void)pausedByHost;
#endif
	return isSuspended();
}

unsigned int getResumeCount()
{
	return s_resumeCount.load();
}

} // namespace Mobile
} // namespace Platform
} // namespace GeneralsX

#if GX_ANDROID
extern "C" JNIEXPORT void JNICALL Java_eu_tigerware_zerohour_GameActivity_setPaused(JNIEnv *, jclass, jboolean paused)
{
	using namespace GeneralsX::Platform::Mobile;
	if (paused)
		suspend(s_inactive);
	s_activityPaused.store(paused);

	// The surface goes away right after this, so the frame that is being drawn has to be finished first.
	const unsigned int updateCount = s_updateCount.load();
	const Uint64 start = SDL_GetTicks();
	while (paused && s_updateCount.load() == updateCount && SDL_GetTicks() - start < 250)
		SDL_Delay(2);
}
#endif

#endif // GX_MOBILE
