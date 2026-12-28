/* SPDX-License-Identifier: GPL-3.0-or-later */
// The self-update of the fork: which release is newer, what GitHub answers, and unpacking and swapping in the files.
#ifdef SAGE_UPDATE_CHECK

#include <windows.h>
#include <gtest/gtest.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <vector>

#define Byte zlib_Byte
#include <zlib.h>
#undef Byte

#include "Common/ForkUpdater.h"
#include "../../../../../Core/GameEngine/Source/Common/ForkUpdaterPlatform.h"

namespace fs = std::filesystem;

namespace
{
constexpr size_t BLOCK = 1 << 16;

struct ZipEntry
{
	std::string name;
	std::string content;
	std::string packed;		// raw deflate
};

void put16(std::string &out, unsigned value)
{
	out.push_back(static_cast<char>(value & 0xff));
	out.push_back(static_cast<char>(value >> 8 & 0xff));
}

void put32(std::string &out, uLong value)
{
	put16(out, value & 0xffff);
	put16(out, value >> 16 & 0xffff);
}

std::string deflated(const std::string &content, int flush)
{
	z_stream stream = {};
	EXPECT_EQ(deflateInit2(&stream, 9, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY), Z_OK);
	std::string out(deflateBound(&stream, static_cast<uLong>(content.size())) + 16, '\0');
	stream.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(content.data()));
	stream.avail_in = static_cast<uInt>(content.size());
	stream.next_out = reinterpret_cast<Bytef *>(&out[0]);
	stream.avail_out = static_cast<uInt>(out.size());
	deflate(&stream, flush);
	out.resize(stream.total_out);
	deflateEnd(&stream);
	return out;
}

ZipEntry packedEntry(const std::string &name, const std::string &content)
{
	return { name, content, deflated(content, Z_FINISH) };
}

std::string storedBlock(const std::string &content, bool isLast)
{
	std::string block(1, isLast ? '\1' : '\0');
	put16(block, static_cast<unsigned>(content.size()));
	put16(block, static_cast<unsigned>(content.size()) ^ 0xffff);
	return block + content;
}

// The first 64 KB block unpacks to exactly 64 KB. Up to 1.6.25 the updater gave up on such a file, see updatable_zip.py.
ZipEntry bufferFillingEntry(const std::string &name)
{
	for (size_t size = 1; size < 200; ++size)
	{
		const std::string zeros(size, '\0');
		const std::string packed = deflated(zeros, Z_SYNC_FLUSH);
		if (packed.size() + 5 != size)
			continue;
		const std::string middle(BLOCK - size, 'x');
		const std::string tail = "the end";
		return { name, zeros + middle + tail, packed + storedBlock(middle, false) + storedBlock(tail, true) };
	}
	ADD_FAILURE() << "no size fits";
	return packedEntry(name, "");
}

std::string zipOf(const std::vector<ZipEntry> &entries)
{
	std::string files, directory;
	for (const ZipEntry &entry : entries)
	{
		std::string common;
		put16(common, 20);
		put16(common, 0);
		put16(common, 8);
		put32(common, 0);
		put32(common, crc32(0, reinterpret_cast<const Bytef *>(entry.content.data()), static_cast<uInt>(entry.content.size())));
		put32(common, static_cast<uLong>(entry.packed.size()));
		put32(common, static_cast<uLong>(entry.content.size()));
		put16(common, static_cast<unsigned>(entry.name.size()));
		put16(common, 0);

		directory += "PK\1\2";
		put16(directory, 20);
		directory += common;
		put16(directory, 0);
		put16(directory, 0);
		put16(directory, 0);
		put32(directory, 0);
		put32(directory, static_cast<uLong>(files.size()));
		directory += entry.name;

		files += "PK\3\4" + common + entry.name + entry.packed;
	}
	std::string end = "PK\5\6";
	put32(end, 0);
	put16(end, static_cast<unsigned>(entries.size()));
	put16(end, static_cast<unsigned>(entries.size()));
	put32(end, static_cast<uLong>(directory.size()));
	put32(end, static_cast<uLong>(files.size()));
	put16(end, 0);
	return files + directory + end;
}

void writeFile(const fs::path &path, const std::string &content)
{
	std::ofstream(path, std::ios::binary) << content;
}

std::string readFile(const fs::path &path)
{
	std::ifstream file(path, std::ios::binary);
	return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

class ForkUpdaterUnpackTest : public ::testing::Test
{
protected:
	void SetUp() override
	{
		m_dir = fs::temp_directory_path() / ("ForkUpdaterTest_" + std::to_string(std::random_device()()));
		fs::create_directories(m_dir);
	}
	void TearDown() override { fs::remove_all(m_dir); }

	bool unpack(const std::string &zip)
	{
		writeFile(m_dir / "download.part", zip);
		return ForkUpdaterPlatform::unpack((m_dir / "download.part").string(), m_dir.string());
	}

	fs::path m_dir;
};
} // namespace

TEST(ForkUpdater, OffersOnlyNewerReleases)
{
	EXPECT_TRUE(ForkUpdater::isNewerRelease("1.6.25", "1.6.22"));
	EXPECT_TRUE(ForkUpdater::isNewerRelease("1.6.10", "1.6.9"));
	EXPECT_TRUE(ForkUpdater::isNewerRelease("1.7.0", "1.6.99"));
	EXPECT_TRUE(ForkUpdater::isNewerRelease("2.0.0", "1.9.9"));
	EXPECT_FALSE(ForkUpdater::isNewerRelease("1.6.25", "1.6.25"));
	EXPECT_FALSE(ForkUpdater::isNewerRelease("1.6.24", "1.6.25"));

	// The names of releases before 1.6.18.
	EXPECT_TRUE(ForkUpdater::isNewerRelease("1.6.25", "1.6.14-bluejanis-2026-12-23"));
	EXPECT_TRUE(ForkUpdater::isNewerRelease("1.6.25", "1.6.16-crossplay-2026-12-24"));

	EXPECT_FALSE(ForkUpdater::isNewerRelease("1.6.26-rc1", "1.6.25"));
	EXPECT_FALSE(ForkUpdater::isNewerRelease("1.6.26-crossplay-2026-12-30-preview", "1.6.25"));
	EXPECT_FALSE(ForkUpdater::isNewerRelease("latest", "1.6.25"));
	EXPECT_FALSE(ForkUpdater::isNewerRelease("", "1.6.25"));
	EXPECT_FALSE(ForkUpdater::isNewerRelease("1.6.26", nullptr));
}

TEST(ForkUpdater, FindsTheDownloadAndItsChecksum)
{
	const std::string checksum(64, 'a');
	const std::string otherChecksum(64, 'b');
	const std::string json = R"({"tag_name": "1.6.25", "name": "ZeroHour CrossPlay 1.6.25", "assets": [)"
		R"({"name": "macos-arm64-GeneralsXZH.zip", "label": null, "digest": "sha256:)" + otherChecksum +
		R"(", "browser_download_url": "https://example.com/mac.zip"},)"
		R"({"name": "windows-x64-GeneralsXZH.zip", "label": null, "digest": "sha256:)" + checksum +
		R"(", "browser_download_url": "https://example.com/windows.zip"}]})";

	std::string tag;
	EXPECT_TRUE(ForkUpdater::extractString(json, "tag_name", &tag));
	EXPECT_EQ(tag, "1.6.25");

	std::string url, sha256;
	ASSERT_TRUE(ForkUpdater::findAsset(json, "windows-x64-GeneralsXZH.zip", &url, &sha256));
	EXPECT_EQ(url, "https://example.com/windows.zip");
	EXPECT_EQ(sha256, checksum);
	EXPECT_FALSE(ForkUpdater::findAsset(json, "linux-x86_64-GeneralsXZH.flatpak", &url, &sha256));
}

TEST(ForkUpdater, RefusesADownloadWithoutChecksum)
{
	std::string url, sha256;
	EXPECT_FALSE(ForkUpdater::findAsset(
		R"({"assets": [{"name": "windows-x64-GeneralsXZH.zip", "digest": null, "browser_download_url": "https://example.com/a.zip"}]})",
		"windows-x64-GeneralsXZH.zip", &url, &sha256));
}

TEST_F(ForkUpdaterUnpackTest, UnpacksFilesAndFolders)
{
	std::string large;
	for (int i = 0; i < 60000; ++i)
		large += std::to_string(i * 7919);
	ASSERT_TRUE(unpack(zipOf({ packedEntry("GeneralsXZH.exe", large), packedEntry("fonts/a.ttf", "font") })));
	EXPECT_TRUE(readFile(m_dir / "files" / "GeneralsXZH.exe") == large);
	EXPECT_EQ(readFile(m_dir / "files" / "fonts" / "a.ttf"), "font");
}

TEST_F(ForkUpdaterUnpackTest, UnpacksAFileThatFillsTheBufferExactly)
{
	const ZipEntry entry = bufferFillingEntry("GeneralsXZH.exe");
	ASSERT_TRUE(unpack(zipOf({ entry })));
	EXPECT_TRUE(readFile(m_dir / "files" / "GeneralsXZH.exe") == entry.content);
}

TEST_F(ForkUpdaterUnpackTest, RefusesDamagedFiles)
{
	ZipEntry entry = packedEntry("GeneralsXZH.exe", "the game");
	entry.packed = deflated("the gamf", Z_FINISH);
	EXPECT_FALSE(unpack(zipOf({ entry })));
	EXPECT_FALSE(fs::exists(m_dir / "files"));

	const std::string zip = zipOf({ packedEntry("GeneralsXZH.exe", "the game") });
	EXPECT_FALSE(unpack(zip.substr(0, zip.size() / 2)));
	EXPECT_FALSE(unpack(""));
}

TEST_F(ForkUpdaterUnpackTest, RefusesFilesOutsideTheGameFolder)
{
	EXPECT_FALSE(unpack(zipOf({ packedEntry("GeneralsXZH.exe", "game"), packedEntry("../outside.txt", "x") })));
	EXPECT_FALSE(fs::exists(m_dir / "outside.txt"));
}

TEST_F(ForkUpdaterUnpackTest, RefusesAZipWithoutTheGame)
{
	EXPECT_FALSE(unpack(zipOf({ packedEntry("readme.txt", "hello") })));
}

// Before a release: point GENERALSX_TEST_RELEASE_ZIP at the finished Windows download.
TEST_F(ForkUpdaterUnpackTest, UnpacksTheFinishedDownload)
{
	const char *zip = getenv("GENERALSX_TEST_RELEASE_ZIP");
	if (!zip || !*zip)
		GTEST_SKIP() << "GENERALSX_TEST_RELEASE_ZIP is not set";
	ASSERT_TRUE(fs::exists(zip)) << zip;
	EXPECT_TRUE(ForkUpdaterPlatform::unpack(zip, m_dir.string()));
}

// The updater replaces the files next to the running program, here the folder of the test program.
class ForkUpdaterInstallTest : public ::testing::Test
{
protected:
	void SetUp() override
	{
		// These tests share the folder, and CTest runs several at the same time.
		m_turn = CreateMutexW(nullptr, FALSE, L"ForkUpdaterInstallTest");
		WaitForSingleObject(m_turn, INFINITE);

		wchar_t path[MAX_PATH];
		ASSERT_LT(GetModuleFileNameW(nullptr, path, MAX_PATH), static_cast<DWORD>(MAX_PATH));
		m_root = fs::path(path).parent_path();
		ForkUpdaterPlatform::captureLaunch(0, nullptr);
		ASSERT_TRUE(ForkUpdaterPlatform::stagingDir(&m_staging, true));
		fs::create_directories(fs::path(m_staging) / "files" / "updater-test");
		writeFile(m_root / FIRST, "old first");
		writeFile(m_root / LAST, "old last");
		writeFile(fs::path(m_staging) / "files" / FIRST, "new first");
		writeFile(fs::path(m_staging) / "files" / LAST, "new last");
		writeFile(fs::path(m_staging) / "files" / "updater-test" / "added.txt", "added");
	}

	void TearDown() override
	{
		ForkUpdaterPlatform::cleanupLeftovers();
		fs::remove(m_root / FIRST);
		fs::remove(m_root / LAST);
		fs::remove_all(m_root / "updater-test");
		fs::remove_all(m_staging);
		ReleaseMutex(m_turn);
		CloseHandle(m_turn);
	}

	// The updater handles them in this order.
	static constexpr const char *FIRST = "updater-test-1.dll";
	static constexpr const char *LAST = "updater-test-2.dll";
	HANDLE m_turn = nullptr;
	fs::path m_root;
	std::string m_staging;
};

TEST_F(ForkUpdaterInstallTest, ReplacesTheFiles)
{
	EXPECT_TRUE(ForkUpdaterPlatform::install(m_staging));
	EXPECT_EQ(readFile(m_root / FIRST), "new first");
	EXPECT_EQ(readFile(m_root / LAST), "new last");
	EXPECT_EQ(readFile(m_root / "updater-test" / "added.txt"), "added");
	EXPECT_FALSE(fs::exists(m_staging));
}

TEST_F(ForkUpdaterInstallTest, KeepsTheOldVersionWhenAFileIsLocked)
{
	const HANDLE locked = CreateFileW((m_root / LAST).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
	ASSERT_NE(locked, INVALID_HANDLE_VALUE);
	EXPECT_FALSE(ForkUpdaterPlatform::install(m_staging));
	CloseHandle(locked);
	EXPECT_EQ(readFile(m_root / FIRST), "old first");
	EXPECT_EQ(readFile(m_root / LAST), "old last");
	EXPECT_FALSE(fs::exists(m_staging));
}

#endif // SAGE_UPDATE_CHECK
