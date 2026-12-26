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

////////////////////////////////////////////////////////////////////////////////
//
//  PlatformOS.cpp
//  SDL3 / native implementation of OS utility facade (SDL3 linked PRIVATE)
//  GeneralsX @refactor Mr. Meeseeks 21/12/2026 Isolate SDL3 OS utilities from GameEngine
//
////////////////////////////////////////////////////////////////////////////////

#include "Platform/PlatformOS.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <thread>

#if defined(SAGE_USE_SDL3)
#include <SDL3/SDL.h>
#include "Platform/PlatformMobile.h"
#include "Platform/PlatformWindow.h"
#include <string>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif
#elif defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>
#endif

namespace GeneralsX
{
namespace Platform
{

bool openBrowserURL(const char *url)
{
	if (!url || url[0] == '\0')
	{
		return false;
	}
#if defined(SAGE_USE_SDL3)
	return SDL_OpenURL(url);
#elif defined(_WIN32)
	HINSTANCE hInst = ShellExecuteA(nullptr, "open", url, nullptr, nullptr, SW_SHOWNORMAL);
	return (reinterpret_cast<intptr_t>(hInst) > 32);
#else
	return false;
#endif
}

#if defined(SAGE_USE_SDL3)
#ifdef _WIN32
static std::wstring toWide(const char *text)
{
	std::wstring wide(MultiByteToWideChar(CP_ACP, 0, text, -1, nullptr, 0), L'\0');
	MultiByteToWideChar(CP_ACP, 0, text, -1, wide.data(), static_cast<int>(wide.size()));
	wide.pop_back();
	return wide;
}

static std::string toUtf8(const char *text)
{
	char *utf8 = SDL_iconv_wchar_utf8(toWide(text).c_str());
	std::string result = utf8 ? utf8 : "";
	SDL_free(utf8);
	return result;
}

static void openFolderOf(const char *file)
{
	std::wstring command = L"explorer.exe /select,\"" + toWide(file) + L"\"";
	STARTUPINFOW startup = { sizeof(startup) };
	PROCESS_INFORMATION process = {};
	if (CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process))
	{
		CloseHandle(process.hThread);
		CloseHandle(process.hProcess);
	}
}
#else
static std::string toUtf8(const char *text)
{
	return text;
}

static void openFolderOf(const char *file)
{
	const std::string path = file;
	std::string url = "file://";
	for (const char c : path.substr(0, path.rfind('/')))
	{
		if (c == ' ')
			url += "%20";
		else
			url += c;
	}
	SDL_OpenURL(url.c_str());
}
#endif

void showErrorWithDetails(const char *title, const char *text, const char *detailsFile)
{
	fprintf(stderr, "ERROR: %s\n", text);
#if !GX_MOBILE
	dismissSplashScreen();

	enum { CLOSE_GAME, OPEN_FOLDER };
	const SDL_MessageBoxButtonData buttons[] = {
		{ 0, OPEN_FOLDER, "Open folder" },
		{ SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT | SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, CLOSE_GAME, "Close" },
	};
	const std::string message = toUtf8(text);
	const SDL_MessageBoxData box = { SDL_MESSAGEBOX_ERROR, nullptr, title, message.c_str(), SDL_arraysize(buttons), buttons, nullptr };
	int pressed = CLOSE_GAME;
	if (SDL_ShowMessageBox(&box, &pressed) && pressed == OPEN_FOLDER)
	{
		openFolderOf(detailsFile);
	}
#endif
}
#endif

bool canOpenBrowser()
{
#if defined(SAGE_USE_SDL3) || defined(_WIN32)
	return true;
#else
	return false;
#endif
}

int getLogicalCPUCores()
{
#if defined(SAGE_USE_SDL3)
	return SDL_GetNumLogicalCPUCores();
#else
	return static_cast<int>(std::thread::hardware_concurrency());
#endif
}

int getSystemRAMMB()
{
#if defined(SAGE_USE_SDL3)
	return SDL_GetSystemRAM();
#elif defined(_WIN32)
	MEMORYSTATUSEX memStatus;
	memStatus.dwLength = sizeof(memStatus);
	if (GlobalMemoryStatusEx(&memStatus))
	{
		return static_cast<int>(memStatus.ullTotalPhys / (1024ULL * 1024ULL));
	}
	return 0;
#else
	return 0;
#endif
}

} // namespace Platform
} // namespace GeneralsX
