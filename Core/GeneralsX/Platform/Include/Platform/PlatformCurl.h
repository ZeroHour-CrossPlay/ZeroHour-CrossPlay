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

// PlatformCurl.h - include after <curl/curl.h>
// GeneralsX @feature ClaudeCode 24/12/2026 OpenSSL finds no certificates on iOS and Android,
// so every handle gets the list that ships with the app (GX_CA_FILE).

#pragma once

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

#if defined(__ANDROID__) || (defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE)
#include <cstdlib>

inline CURL *gxCurlEasyInit()
{
	CURL *handle = curl_easy_init();
	if (handle)
	{
		if (const char *caFile = std::getenv("GX_CA_FILE"))
			curl_easy_setopt(handle, CURLOPT_CAINFO, caFile);
	}
	return handle;
}
#define curl_easy_init gxCurlEasyInit
#endif
