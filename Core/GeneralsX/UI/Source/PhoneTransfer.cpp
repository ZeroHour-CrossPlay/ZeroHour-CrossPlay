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

// FILE: PhoneTransfer.cpp ///////////////////////////////////////////////////
// GeneralsX @feature ClaudeCode 24/12/2026 Web server that hands the game files to a phone, see PhoneTransfer.h.

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#endif

#include "PhoneTransfer.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <list>
#include <mutex>
#include <random>
#include <thread>

namespace fs = std::filesystem;

namespace
{

#ifdef _WIN32
typedef SOCKET Socket;
const Socket NO_SOCKET = INVALID_SOCKET;
void closeSocket(Socket s) { closesocket(s); }
void setTimeout(Socket s, int option, int seconds)
{
	const DWORD value = seconds * 1000;
	setsockopt(s, SOL_SOCKET, option, (const char *)&value, sizeof(value));
}
const int SHUT_ALL = SD_BOTH;
const int SEND_FLAGS = 0;
#else
typedef int Socket;
const Socket NO_SOCKET = -1;
void closeSocket(Socket s) { close(s); }
void setTimeout(Socket s, int option, int seconds)
{
	timeval value = {};
	value.tv_sec = seconds;
	setsockopt(s, SOL_SOCKET, option, &value, sizeof(value));
}
const int SHUT_ALL = SHUT_RDWR;
#ifdef MSG_NOSIGNAL
const int SEND_FLAGS = MSG_NOSIGNAL;
#else
const int SEND_FLAGS = 0;
#endif
#endif

const int FIRST_PORT = 8090;
const int LAST_PORT = 8110;
const int MAX_CONNECTIONS = 12;
const int TIMEOUT_SECONDS = 30;

std::string lower(std::string text)
{
	for (char &c : text)
		c = (char)tolower((unsigned char)c);
	return text;
}

std::string utf8(const fs::path &path)
{
	const auto text = path.generic_u8string();
	return std::string(text.begin(), text.end());
}

/// Networks a phone at home or in a hotspot can be in, the usual home network first. 0 for everything else.
int rankAddress(uint32_t address)
{
	if ((address >> 16) == 0xC0A8)		// 192.168.x.x
		return 3;
	if ((address >> 24) == 10)
		return 2;
	if ((address >> 20) == 0xAC1)			// 172.16.x.x, also used by virtual networks
		return 1;
	return 0;
}

std::vector<uint32_t> listAddresses()
{
	std::vector<uint32_t> addresses;
#ifdef _WIN32
	char name[256] = {};
	addrinfo hints = {};
	hints.ai_family = AF_INET;
	addrinfo *found = nullptr;
	if (gethostname(name, sizeof(name) - 1) == 0 && getaddrinfo(name, nullptr, &hints, &found) == 0)
	{
		for (addrinfo *info = found; info; info = info->ai_next)
			addresses.push_back(ntohl(((sockaddr_in *)info->ai_addr)->sin_addr.s_addr));
		freeaddrinfo(found);
	}
#else
	ifaddrs *found = nullptr;
	if (getifaddrs(&found) == 0)
	{
		for (ifaddrs *info = found; info; info = info->ifa_next)
		{
			// VPNs are point-to-point.
			if (info->ifa_addr && info->ifa_addr->sa_family == AF_INET && (info->ifa_flags & IFF_UP) && !(info->ifa_flags & IFF_POINTOPOINT))
				addresses.push_back(ntohl(((sockaddr_in *)info->ifa_addr)->sin_addr.s_addr));
		}
		freeifaddrs(found);
	}
#endif
	return addresses;
}

std::string findLocalAddress()
{
	uint32_t best = 0;

	// The network that leads to the internet. Connecting a UDP socket only picks the way, it sends nothing.
	const Socket probe = socket(AF_INET, SOCK_DGRAM, 0);
	if (probe != NO_SOCKET)
	{
		sockaddr_in there = {};
		there.sin_family = AF_INET;
		there.sin_port = htons(53);
		there.sin_addr.s_addr = htonl(0x08080808);
		sockaddr_in here = {};
		socklen_t length = sizeof(here);
		if (connect(probe, (sockaddr *)&there, sizeof(there)) == 0 && getsockname(probe, (sockaddr *)&here, &length) == 0)
			best = ntohl(here.sin_addr.s_addr);
		closeSocket(probe);
	}

	// A VPN can take that way, so a more likely home network goes first.
	for (const uint32_t address : listAddresses())
	{
		if (rankAddress(address) > rankAddress(best))
			best = address;
	}
	if (rankAddress(best) == 0)
		return std::string();

	char text[32];
	snprintf(text, sizeof(text), "%u.%u.%u.%u", best >> 24, best >> 16 & 255, best >> 8 & 255, best & 255);
	return text;
}

struct TransferFile
{
	fs::path path;
	std::string name;
	uint64_t size;
};

bool hasFile(const fs::path &folder, const char *name)
{
	std::error_code error;
	for (fs::directory_iterator it(folder, error), end; !error && it != end; it.increment(error))
		if (lower(utf8(it->path().filename())) == name)
			return true;
	return false;
}

/// The archives and the Data folder. The Windows programs are of no use on a phone, and the app has its own generalsx.big.
void collect(const fs::path &folder, const std::string &game, std::vector<TransferFile> &files)
{
	const auto add = [&](const fs::directory_entry &entry, const std::string &name) {
		std::error_code error;
		const uint64_t size = entry.file_size(error);
		if (!error)
			files.push_back({ entry.path(), game + "/" + name, size });
	};

	std::error_code error;
	for (fs::directory_iterator it(folder, error), end; !error && it != end; it.increment(error))
	{
		std::error_code ignored;
		const std::string name = utf8(it->path().filename());
		if (it->is_regular_file(ignored))
		{
			if (lower(utf8(it->path().extension())) == ".big" && lower(name) != "generalsx.big")
				add(*it, name);
		}
		else if (it->is_directory(ignored) && lower(name) == "data")
		{
			std::error_code inner;
			for (fs::recursive_directory_iterator data(it->path(), fs::directory_options::skip_permission_denied, inner), last;
				!inner && data != last; data.increment(inner))
			{
				const std::string extension = lower(utf8(data->path().extension()));
				if (data->is_regular_file(ignored) && extension != ".exe" && extension != ".dll" && extension != ".bak")
					add(*data, name + "/" + utf8(data->path().lexically_relative(it->path())));
			}
		}
	}
}

void collectArchive(const fs::path &folder, const char *archive, const std::string &game, std::vector<TransferFile> &files)
{
	std::error_code error;
	for (fs::directory_iterator it(folder, error), end; !error && it != end; it.increment(error))
	{
		std::error_code ignored;
		const std::string name = utf8(it->path().filename());
		if (lower(name) == archive)
			files.push_back({ it->path(), game + "/" + name, it->file_size(ignored) });
	}
}

const char PAGE[] = R"html(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>ZeroHour CrossPlay</title><style>
body{margin:0;min-height:100vh;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:1.2em;
padding:1.5em;box-sizing:border-box;background:#10141c;color:#e8ecf2;font:18px/1.5 system-ui,sans-serif;text-align:center}
a{background:#f0b429;color:#10141c;padding:.9em 1.6em;border-radius:.5em;font-weight:700;text-decoration:none}
p{margin:0;max-width:26em}</style></head><body>
<h1>ZeroHour CrossPlay</h1>
%NOTE%
<a id="copy" href="%LINK%">Copy the game to this device</a>
<p id="apple" hidden>If nothing happens, the ZeroHour CrossPlay app is not installed on this device.</p>
<p>Keep the window with the code open on your PC until everything is copied.</p>
<script>
if (/iPhone|iPad|iPod/.test(navigator.userAgent) || /Macintosh/.test(navigator.userAgent) && navigator.maxTouchPoints > 1) {
document.getElementById("copy").href = "%APPLE%";
document.getElementById("apple").hidden = false;
}
</script>
</body></html>)html";

void replace(std::string &text, const std::string &from, const std::string &to)
{
	const size_t at = text.find(from);
	if (at != std::string::npos)
		text.replace(at, from.size(), to);
}

} // namespace

struct PhoneTransfer::Server
{
	struct Connection
	{
		std::thread thread;
		Socket socket = NO_SOCKET;
		std::atomic<bool> finished{ false };
	};

	std::vector<TransferFile> files;
	std::string error;
	std::string host;				///< address and port
	std::string code;
	std::string address;
	uint64_t total = 0;
	std::atomic<uint64_t> sent{ 0 };
	std::atomic<int> state{ STATE_WAITING };
	std::atomic<bool> stopping{ false };
	Socket listener = NO_SOCKET;
	std::thread thread;
	std::mutex lock;				///< for the sockets of the connections
	std::list<Connection> connections;
#ifdef _WIN32
	bool winsock = false;
#endif

	~Server()
	{
		stopping = true;
		if (thread.joinable())
			thread.join();
		{
			std::lock_guard<std::mutex> guard(lock);
			for (Connection &connection : connections)
				if (connection.socket != NO_SOCKET)
					shutdown(connection.socket, SHUT_ALL);
		}
		for (Connection &connection : connections)
			connection.thread.join();
		if (listener != NO_SOCKET)
			closeSocket(listener);
#ifdef _WIN32
		if (winsock)
			WSACleanup();
#endif
	}

	bool start(const std::vector<std::string> &folders)
	{
		bool zeroHour = false;
		bool generals = false;
		fs::path zeroHourFolder;
		for (const std::string &folder : folders)
		{
			const fs::path path(folder.empty() ? "." : folder);
			if (!zeroHour && hasFile(path, "inizh.big"))
			{
				zeroHour = true;
				zeroHourFolder = path;
				collect(path, "Zero Hour", files);
			}
			if (!generals && hasFile(path, "ini.big"))
			{
				generals = true;
				// With both games in one folder everything is there already. The app still asks for the
				// second folder, so it gets the one archive it looks for.
				std::error_code ignored;
				if (zeroHour && fs::equivalent(path, zeroHourFolder, ignored))
					collectArchive(path, "ini.big", "Generals", files);
				else
					collect(path, "Generals", files);
			}
		}
		if (!zeroHour || !generals)
		{
			error = "The files of Zero Hour or Generals were not found.";
			return false;
		}
		for (const TransferFile &file : files)
			total += file.size;

#ifdef _WIN32
		WSADATA data;
		winsock = WSAStartup(MAKEWORD(2, 2), &data) == 0;
#endif
		const std::string ip = findLocalAddress();
		if (ip.empty())
		{
			error = "No local network found. Connect this PC and your phone to the same network.";
			return false;
		}

		int port = FIRST_PORT;
		for (; port <= LAST_PORT; ++port)
		{
			listener = socket(AF_INET, SOCK_STREAM, 0);
			if (listener == NO_SOCKET)
				break;
			sockaddr_in here = {};
			here.sin_family = AF_INET;
			here.sin_port = htons((unsigned short)port);
			here.sin_addr.s_addr = htonl(INADDR_ANY);
			if (bind(listener, (sockaddr *)&here, sizeof(here)) == 0 && listen(listener, 16) == 0)
				break;
			closeSocket(listener);
			listener = NO_SOCKET;
		}
		if (listener == NO_SOCKET)
		{
			error = "The connection for the phone could not be opened.";
			return false;
		}

		std::random_device random;
		char text[16];
		snprintf(text, sizeof(text), "%08x", (unsigned int)random());
		code = text;
		host = ip + ":" + std::to_string(port);
		address = "http://" + host + "/" + code;
		thread = std::thread([this] { acceptConnections(); });
		return true;
	}

	void acceptConnections()
	{
		while (!stopping)
		{
			fd_set waiting;
			FD_ZERO(&waiting);
			FD_SET(listener, &waiting);
			timeval timeout = {};
			timeout.tv_usec = 200 * 1000;
			const bool ready = select((int)listener + 1, &waiting, nullptr, nullptr, &timeout) > 0;

			for (auto it = connections.begin(); it != connections.end();)
			{
				if (it->finished)
				{
					it->thread.join();
					std::lock_guard<std::mutex> guard(lock);
					it = connections.erase(it);
				}
				else
					++it;
			}
			if (!ready)
				continue;

			const Socket client = ::accept(listener, nullptr, nullptr);
			if (client == NO_SOCKET)
				continue;
			if (connections.size() >= MAX_CONNECTIONS)
			{
				closeSocket(client);
				continue;
			}
			setTimeout(client, SO_RCVTIMEO, TIMEOUT_SECONDS);
			setTimeout(client, SO_SNDTIMEO, TIMEOUT_SECONDS);
#ifdef SO_NOSIGPIPE
			const int on = 1;
			setsockopt(client, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
#endif
			std::lock_guard<std::mutex> guard(lock);
			connections.emplace_back();
			Connection &connection = connections.back();
			connection.socket = client;
			connection.thread = std::thread([this, &connection] { serve(connection); });
		}
	}

	void serve(Connection &connection)
	{
		Socket client;
		{
			std::lock_guard<std::mutex> guard(lock);
			client = connection.socket;
		}
		std::string head;
		char buffer[2048];
		while (!stopping && head.size() < 16384 && head.find("\r\n\r\n") == std::string::npos)
		{
			const int count = (int)recv(client, buffer, sizeof(buffer), 0);
			if (count <= 0)
			{
				head.clear();
				break;
			}
			head.append(buffer, count);
		}
		if (head.find("\r\n\r\n") != std::string::npos)
			answer(client, head);
		{
			std::lock_guard<std::mutex> guard(lock);
			connection.socket = NO_SOCKET;
		}
		// The other side gets the rest before the connection closes.
#ifdef _WIN32
		shutdown(client, SD_SEND);
#else
		shutdown(client, SHUT_WR);
#endif
		closeSocket(client);
		connection.finished = true;
	}

	bool sendAll(Socket client, const char *data, size_t size)
	{
		while (size > 0 && !stopping)
		{
			const int count = (int)send(client, data, (int)std::min<size_t>(size, 1 << 18), SEND_FLAGS);
			if (count <= 0)
				return false;
			data += count;
			size -= count;
		}
		return size == 0;
	}

	bool sendHead(Socket client, int status, const char *type, uint64_t length)
	{
		const std::string head = "HTTP/1.1 " + std::to_string(status) + (status < 300 ? " OK" : " Error") + "\r\nContent-Type: " + type
			+ "\r\nContent-Length: " + std::to_string(length) + "\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n";
		return sendAll(client, head.data(), head.size());
	}

	void sendText(Socket client, int status, const char *type, const std::string &text)
	{
		if (sendHead(client, status, type, text.size()))
			sendAll(client, text.data(), text.size());
	}

	void answer(Socket client, const std::string &head)
	{
		const std::string request = head.substr(0, head.find("\r\n"));
		const size_t first = request.find(' ');
		const size_t second = first == std::string::npos ? first : request.find(' ', first + 1);
		if (second == std::string::npos)
			return sendText(client, 400, "text/plain", "Bad request");
		const std::string method = request.substr(0, first);
		std::string path = request.substr(first + 1, second - first - 1);
		std::string query;
		const size_t mark = path.find('?');
		if (mark != std::string::npos)
		{
			query = path.substr(mark + 1);
			path.resize(mark);
		}

		const std::string base = "/" + code;
		if (path != base && path.compare(0, base.size() + 1, base + "/") != 0)
			return sendText(client, 404, "text/plain", "Please scan the code on the PC again.");
		const std::string action = path.substr(base.size());

		if (method == "POST" && action == "/done")
		{
			state = STATE_DONE;
			return sendText(client, 200, "text/plain", "ok");
		}
		if (method != "GET")
			return sendText(client, 400, "text/plain", "Bad request");
		if (action.empty() || action == "/" || action == "/noapp")
			return sendPage(client, action == "/noapp");
		if (action == "/files")
		{
			sent = query.compare(0, 5, "have=") == 0 ? std::min<uint64_t>(total, strtoull(query.c_str() + 5, nullptr, 10)) : 0;
			state = STATE_COPYING;
			std::string list;
			for (const TransferFile &file : files)
				list += std::to_string(file.size) + "\t" + file.name + "\n";
			return sendText(client, 200, "text/plain; charset=utf-8", list);
		}
		if (action == "/get" && query.compare(0, 2, "n=") == 0)
		{
			const size_t index = (size_t)strtoull(query.c_str() + 2, nullptr, 10);
			if (index < files.size())
				return sendFile(client, files[index], head);
		}
		sendText(client, 404, "text/plain", "Not found");
	}

	void sendPage(Socket client, bool noApp)
	{
		// Android browsers open the app with this kind of link, and the second address if the app is missing.
		std::string page = PAGE;
		replace(page, "%LINK%", "intent://" + host + "/" + code + "#Intent;scheme=zerohour;package=eu.tigerware.zerohour;"
			"S.browser_fallback_url=http%3A%2F%2F" + host + "%2F" + code + "%2Fnoapp;end");
		replace(page, "%APPLE%", "zerohour://" + host + "/" + code);
		replace(page, "%NOTE%", noApp ? "<p><b>The ZeroHour CrossPlay app is not installed on this phone.</b> Install it first, then scan the code again.</p>" : "");
		sendText(client, 200, "text/html; charset=utf-8", page);
	}

	void sendFile(Socket client, const TransferFile &file, const std::string &head)
	{
		uint64_t start = 0;
		const std::string headers = lower(head);
		const size_t range = headers.find("\r\nrange: bytes=");
		if (range != std::string::npos)
			start = strtoull(headers.c_str() + range + 15, nullptr, 10);
		std::ifstream in(file.path, std::ios::binary);
		if (!in || start > file.size)
			return sendText(client, 404, "text/plain", "Not found");
		in.seekg((std::streamoff)start);

		if (!sendHead(client, start > 0 ? 206 : 200, "application/octet-stream", file.size - start))
			return;
		std::vector<char> buffer(1 << 18);
		for (uint64_t left = file.size - start; left > 0 && !stopping;)
		{
			const size_t count = (size_t)std::min<uint64_t>(left, buffer.size());
			// A file that got shorter ends the connection early, and the app asks again.
			if (!in.read(buffer.data(), (std::streamsize)count) || !sendAll(client, buffer.data(), count))
				return;
			left -= count;
			sent += count;
		}
	}
};

PhoneTransfer::PhoneTransfer() : m_server(new Server) {}
PhoneTransfer::~PhoneTransfer() {}

bool PhoneTransfer::start(const std::vector<std::string> &gameFolders) { return m_server->start(gameFolders); }
const std::string &PhoneTransfer::address() const { return m_server->address; }
const std::string &PhoneTransfer::error() const { return m_server->error; }
PhoneTransfer::State PhoneTransfer::state() const { return (State)m_server->state.load(); }
int PhoneTransfer::sentMegabytes() const { return (int)(std::min<uint64_t>(m_server->sent, m_server->total) >> 20); }
int PhoneTransfer::totalMegabytes() const { return (int)(m_server->total >> 20); }
