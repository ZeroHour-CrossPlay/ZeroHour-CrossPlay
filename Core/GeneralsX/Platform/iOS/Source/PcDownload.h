// PcDownload.h - fetches the game from the PC, whose "Copy to phone" window shows a QR code that leads here.
// GeneralsX @feature ClaudeCode 25/12/2026 The same as PcDownload.java; PhoneTransfer.cpp has the other side.
// Own sockets instead of the system's web classes: those refuse plain addresses in the local network.

#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

class PcDownload
{
public:
	enum Result { DONE, STOPPED, FAILED, NO_SPACE };

	/// 'link' as in zerohour://192.168.1.10:8090/0123abcd. Files that are already complete in 'folder' are kept.
	PcDownload(const std::string &link, const std::filesystem::path &folder);

	/// False if the link does not lead to a device in the own network.
	static bool isValidLink(const std::string &link);

	/// Returns when every file is there. Can be called again after a failure and goes on.
	Result run();
	void stop() { m_stopped = true; }

	/// Moves the two game folders to 'target'. Tells the PC about it.
	bool finish(const std::filesystem::path &target);

	uint64_t doneBytes() const { return m_done; }
	uint64_t totalBytes() const { return m_total; }
	uint64_t neededBytes() const { return m_needed; }
	uint64_t freeBytes() const { return m_free; }
	const std::string &error() const { return m_error; }

private:
	struct RemoteFile
	{
		size_t index;
		std::string name;
		uint64_t size;
	};
	class Request;

	bool readList(std::vector<RemoteFile> &files);
	void work();
	bool fetch(const RemoteFile &file);
	bool receive(const RemoteFile &file, const std::filesystem::path &partial, uint64_t start, std::string &error);
	bool wait(int seconds);
	void fail(const std::string &error);

	std::string m_host;
	int m_port = 0;
	std::string m_code;
	std::filesystem::path m_folder;
	std::vector<RemoteFile> m_queue;
	std::mutex m_lock;
	std::string m_error;
	std::atomic<bool> m_stopped{ false };
	std::atomic<bool> m_failed{ false };
	std::atomic<uint64_t> m_done{ 0 };
	std::atomic<uint64_t> m_total{ 0 };
	uint64_t m_needed = 0;
	uint64_t m_free = 0;
};
