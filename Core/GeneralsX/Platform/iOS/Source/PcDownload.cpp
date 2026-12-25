// PcDownload.cpp - see PcDownload.h

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include "PcDownload.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <thread>

namespace fs = std::filesystem;

namespace
{

#ifdef _WIN32
typedef SOCKET Socket;
const Socket NO_SOCKET = INVALID_SOCKET;
void closeSocket(Socket s) { closesocket(s); }
void setBlocking(Socket s, bool blocking)
{
	u_long mode = blocking ? 0 : 1;
	ioctlsocket(s, FIONBIO, &mode);
}
#else
typedef int Socket;
const Socket NO_SOCKET = -1;
void closeSocket(Socket s) { close(s); }
void setBlocking(Socket s, bool blocking)
{
	const int flags = fcntl(s, F_GETFL, 0);
	fcntl(s, F_SETFL, blocking ? flags & ~O_NONBLOCK : flags | O_NONBLOCK);
}
#endif

const int WORKERS = 3;
const int ATTEMPTS = 6;
const int TIMEOUT_SECONDS = 20;
/// The first try waits this long: iOS asks for access to the local network and refuses everything until the answer.
const int FIRST_CONTACT_SECONDS = 90;
const uint64_t RESERVED_SPACE = 200ull << 20;
const char ZERO_HOUR[] = "Zero Hour";
const char GENERALS[] = "Generals";

bool parseLink(const std::string &link, std::string &host, int &port, std::string &code)
{
	const std::string scheme = "zerohour://";
	if (link.compare(0, scheme.size(), scheme) != 0)
		return false;
	unsigned int a, b, c, d, p;
	char text[9] = {};
	int end = 0;
	const std::string rest = link.substr(scheme.size());
	if (sscanf(rest.c_str(), "%3u.%3u.%3u.%3u:%5u/%8[0-9a-f]%n", &a, &b, &c, &d, &p, text, &end) != 6
		|| (size_t)end != rest.size() || strlen(text) != 8 || a > 255 || b > 255 || c > 255 || d > 255 || p == 0 || p > 65535)
		return false;
	// Only the own network: a link from anywhere else must not make the app fetch files.
	if (!(a == 192 && b == 168) && a != 10 && !(a == 172 && b >= 16 && b < 32))
		return false;
	host = std::to_string(a) + "." + std::to_string(b) + "." + std::to_string(c) + "." + std::to_string(d);
	port = (int)p;
	code = text;
	return true;
}

/// False for everything that is not a plain path inside one of the two game folders.
bool isGamePath(const std::string &path)
{
	std::vector<std::string> names(1);
	for (const char c : path)
	{
		if ((unsigned char)c < 32 || c == '\\' || c == ':')
			return false;
		if (c == '/')
			names.emplace_back();
		else
			names.back() += c;
	}
	if (names.size() < 2 || (names[0] != ZERO_HOUR && names[0] != GENERALS))
		return false;
	for (const std::string &name : names)
		if (name.empty() || name == "." || name == ".." || (name.size() >= 5 && name.compare(name.size() - 5, 5, ".part") == 0))
			return false;
	return true;
}

bool hasFile(const fs::path &folder, const std::string &lowerName)
{
	std::error_code error;
	for (fs::directory_iterator it(folder, error), end; !error && it != end; it.increment(error))
	{
		std::string name = it->path().filename().string();
		for (char &c : name)
			c = (char)tolower((unsigned char)c);
		if (name == lowerName)
			return true;
	}
	return false;
}

uint64_t sizeOf(const fs::path &file)
{
	std::error_code error;
	const uint64_t size = fs::is_regular_file(file, error) ? (uint64_t)fs::file_size(file, error) : 0;
	return error ? 0 : size;
}

} // namespace

/// One HTTP request. The PC closes the connection after every answer.
class PcDownload::Request
{
public:
	~Request()
	{
		if (m_socket != NO_SOCKET)
			closeSocket(m_socket);
	}

	bool open(const std::string &host, int port, const char *method, const std::string &path, uint64_t start, const std::atomic<bool> &stopped)
	{
		m_stopped = &stopped;
		m_socket = socket(AF_INET, SOCK_STREAM, 0);
		if (m_socket == NO_SOCKET)
			return problem("socket");
#ifdef SO_NOSIGPIPE
		const int on = 1;
		setsockopt(m_socket, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
#endif
		// Waiting happens in select, so that stopping never takes long.
		setBlocking(m_socket, false);
		sockaddr_in there = {};
		there.sin_family = AF_INET;
		there.sin_port = htons((unsigned short)port);
		inet_pton(AF_INET, host.c_str(), &there.sin_addr);
		connect(m_socket, (sockaddr *)&there, sizeof(there));
		if (!ready(true))
			return problem("no answer");
		int failure = 0;
		socklen_t length = sizeof(failure);
		getsockopt(m_socket, SOL_SOCKET, SO_ERROR, (char *)&failure, &length);
		if (failure != 0)
			return problem(strerror(failure));

		std::string head = std::string(method) + " " + path + " HTTP/1.1\r\nHost: " + host + "\r\nConnection: close\r\n";
		if (start > 0)
			head += "Range: bytes=" + std::to_string(start) + "-\r\n";
		head += "\r\n";
		for (size_t sent = 0; sent < head.size();)
		{
			if (!ready(true))
				return problem("no answer");
			const int count = (int)send(m_socket, head.data() + sent, (int)(head.size() - sent), 0);
			if (count <= 0)
				return problem("connection closed");
			sent += count;
		}

		size_t end;
		while ((end = m_rest.find("\r\n\r\n")) == std::string::npos)
		{
			char buffer[2048];
			const int count = m_rest.size() < 16384 ? receive(buffer, sizeof(buffer)) : -1;
			if (count <= 0)
				return problem("connection closed");
			m_rest.append(buffer, count);
		}
		m_status = m_rest.compare(0, 9, "HTTP/1.1 ") == 0 ? atoi(m_rest.c_str() + 9) : 0;
		m_rest.erase(0, end + 4);
		if (m_status != (start > 0 ? 206 : 200))
			return problem("HTTP " + std::to_string(m_status));
		return true;
	}

	/// 0 at the end, less if the connection is gone.
	int read(char *buffer, size_t size)
	{
		if (m_rest.empty())
			return receive(buffer, size);
		const size_t count = std::min(size, m_rest.size());
		memcpy(buffer, m_rest.data(), count);
		m_rest.erase(0, count);
		return (int)count;
	}

	int status() const { return m_status; }
	const std::string &error() const { return m_error; }

private:
	bool ready(bool toWrite)
	{
		for (int i = 0; i < TIMEOUT_SECONDS * 5 && !*m_stopped; ++i)
		{
			fd_set waiting, failed;
			FD_ZERO(&waiting);
			FD_SET(m_socket, &waiting);
			failed = waiting;		// Windows reports a refused connection there
			timeval timeout = {};
			timeout.tv_usec = 200 * 1000;
			const int count = select((int)m_socket + 1, toWrite ? nullptr : &waiting, toWrite ? &waiting : nullptr, &failed, &timeout);
			if (count != 0)
				return count > 0;
		}
		return false;
	}

	int receive(char *buffer, size_t size)
	{
		return ready(false) ? (int)recv(m_socket, buffer, (int)size, 0) : -1;
	}

	bool problem(const std::string &text)
	{
		m_error = text;
		return false;
	}

	Socket m_socket = NO_SOCKET;
	const std::atomic<bool> *m_stopped = nullptr;
	std::string m_rest;
	std::string m_error;
	int m_status = 0;
};

PcDownload::PcDownload(const std::string &link, const fs::path &folder) : m_folder(folder)
{
	parseLink(link, m_host, m_port, m_code);
}

bool PcDownload::isValidLink(const std::string &link)
{
	std::string host, code;
	int port;
	return parseLink(link, host, port, code);
}

PcDownload::Result PcDownload::run()
{
	m_failed = false;
	m_error.clear();
	m_done = m_total = 0;
	m_queue.clear();

	std::vector<RemoteFile> files;
	if (!readList(files))
		return m_stopped ? STOPPED : FAILED;
	std::error_code error;
	fs::create_directories(m_folder, error);
	for (const RemoteFile &file : files)
	{
		m_total += file.size;
		const fs::path target = m_folder / file.name;
		if (fs::is_regular_file(target, error) && sizeOf(target) == file.size)
			m_done += file.size;
		else
			m_queue.push_back(file);
	}
	std::reverse(m_queue.begin(), m_queue.end());

	const fs::space_info space = fs::space(m_folder, error);
	m_needed = m_total - m_done;
	m_free = !error && space.available > RESERVED_SPACE ? (uint64_t)space.available - RESERVED_SPACE : 0;
	if (!error && m_needed > m_free)
		return NO_SPACE;

	{
		// Tells the PC where its progress starts.
		Request request;
		request.open(m_host, m_port, "GET", "/" + m_code + "/files?have=" + std::to_string(m_done), 0, m_stopped);
	}

	std::vector<std::thread> workers;
	for (int i = 0; i < WORKERS; ++i)
		workers.emplace_back([this] { work(); });
	for (std::thread &worker : workers)
		worker.join();
	return m_stopped ? STOPPED : m_failed ? FAILED : DONE;
}

bool PcDownload::finish(const fs::path &target)
{
	if (!hasFile(m_folder / ZERO_HOUR, "inizh.big") || !hasFile(m_folder / GENERALS, "ini.big"))
	{
		m_error = "Files of Zero Hour or Generals are missing.";
		return false;
	}
	// Zero Hour comes last: its folder is what counts as the installed game.
	for (const char *name : { GENERALS, ZERO_HOUR })
	{
		std::error_code error;
		fs::remove_all(target / name, error);
		fs::rename(m_folder / name, target / name, error);
		if (error)
		{
			m_error = error.message();
			return false;
		}
	}
	std::error_code ignored;
	fs::remove_all(m_folder, ignored);
	Request request;
	request.open(m_host, m_port, "POST", "/" + m_code + "/done", 0, m_stopped);
	return true;
}

bool PcDownload::readList(std::vector<RemoteFile> &files)
{
	std::string text;
	const auto start = std::chrono::steady_clock::now();
	for (;;)
	{
		Request request;
		if (request.open(m_host, m_port, "GET", "/" + m_code + "/files", 0, m_stopped))
		{
			char buffer[8192];
			for (int count; (count = request.read(buffer, sizeof(buffer))) > 0;)
				text.append(buffer, count);
			break;
		}
		if (request.status() != 0 || std::chrono::steady_clock::now() - start > std::chrono::seconds(FIRST_CONTACT_SECONDS) || !wait(1))
		{
			fail(request.error());
			return false;
		}
	}

	for (size_t at = 0, end; (end = text.find('\n', at)) != std::string::npos; at = end + 1)
	{
		const std::string line = text.substr(at, end - at);
		const size_t tab = line.find('\t');
		RemoteFile file;
		file.index = files.size();
		file.name = tab == std::string::npos ? std::string() : line.substr(tab + 1);
		char *rest = nullptr;
		file.size = strtoull(line.c_str(), &rest, 10);
		if (tab == std::string::npos || tab == 0 || rest != line.c_str() + tab || !isGamePath(file.name))
		{
			fail(line);
			return false;
		}
		files.push_back(file);
	}
	if (files.empty())
		fail("no files");
	return !files.empty();
}

void PcDownload::work()
{
	while (!m_stopped && !m_failed)
	{
		RemoteFile file;
		{
			std::lock_guard<std::mutex> guard(m_lock);
			if (m_queue.empty())
				return;
			file = m_queue.back();
			m_queue.pop_back();
		}
		if (!fetch(file))
			return;
	}
}

bool PcDownload::fetch(const RemoteFile &file)
{
	const fs::path target = m_folder / file.name;
	// The real name only appears when the file is complete.
	fs::path partial = target;
	partial += ".part";
	std::error_code error;
	fs::create_directories(target.parent_path(), error);
	fs::remove(partial, error);
	int failures = 0;
	for (;;)
	{
		const uint64_t start = sizeOf(partial);
		std::string problem;
		if (receive(file, partial, start, problem))
			break;
		if (m_stopped || m_failed)
			return false;
		failures = sizeOf(partial) > start ? 1 : failures + 1;
		if (failures >= ATTEMPTS)
		{
			fail(problem);
			return false;
		}
		if (!wait(failures))
			return false;
	}
	fs::rename(partial, target, error);
	if (error)
		fail(error.message());
	return !error;
}

bool PcDownload::receive(const RemoteFile &file, const fs::path &partial, uint64_t start, std::string &error)
{
	FILE *out = fopen(partial.string().c_str(), "ab");
	if (!out)
	{
		error = strerror(errno);
		return false;
	}
	bool complete = start == file.size;
	Request request;
	if (!complete && request.open(m_host, m_port, "GET", "/" + m_code + "/get?n=" + std::to_string(file.index), start, m_stopped))
	{
		std::vector<char> buffer(1 << 18);
		uint64_t left = file.size - start;
		while (left > 0 && !m_failed)
		{
			const int count = request.read(buffer.data(), (size_t)std::min<uint64_t>(left, buffer.size()));
			if (count <= 0)
			{
				error = "connection closed";
				break;
			}
			if (fwrite(buffer.data(), 1, count, out) != (size_t)count)
			{
				error = strerror(errno);
				break;
			}
			left -= count;
			m_done += count;
		}
		complete = left == 0;
	}
	else if (!complete)
		error = request.error();
	if (fclose(out) != 0 && complete)
	{
		error = strerror(errno);
		return false;
	}
	return complete;
}

bool PcDownload::wait(int seconds)
{
	for (int i = 0; i < seconds * 10 && !m_stopped && !m_failed; ++i)
		std::this_thread::sleep_for(std::chrono::milliseconds(100));
	return !m_stopped && !m_failed;
}

void PcDownload::fail(const std::string &error)
{
	std::lock_guard<std::mutex> guard(m_lock);
	if (!m_failed)
		m_error = error;
	m_failed = true;
}
