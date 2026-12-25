/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

// FILE: PhoneTransfer.h /////////////////////////////////////////////////////
// GeneralsX @feature ClaudeCode 24/12/2026 Janis: copying the game to a phone should be easy. While the "Copy to
// phone" window is open the game is a small web server in the local network. The phone's camera reads its address
// from a QR code, the page starts the ZeroHour CrossPlay app there and the app fetches the game files.
//
//   GET  /code               page with the link into the app
//   GET  /code/files?have=N  one line per file: size, tab, path below "Zero Hour" or "Generals"; N bytes are there
//   GET  /code/get?n=N       file N of that list, "Range: bytes=N-" goes on in the middle
//   POST /code/done          the app has everything

#pragma once

#include <memory>
#include <string>
#include <vector>

class PhoneTransfer
{
public:
	enum State
	{
		STATE_WAITING,			///< no phone yet
		STATE_COPYING,
		STATE_DONE
	};

	PhoneTransfer();
	~PhoneTransfer();			///< ends all connections

	/// Looks for both games in these folders and opens the port. FALSE sets error().
	bool start(const std::vector<std::string> &gameFolders);

	const std::string &address() const;
	const std::string &error() const;
	State state() const;
	int sentMegabytes() const;
	int totalMegabytes() const;

private:
	struct Server;
	std::unique_ptr<Server> m_server;
};
