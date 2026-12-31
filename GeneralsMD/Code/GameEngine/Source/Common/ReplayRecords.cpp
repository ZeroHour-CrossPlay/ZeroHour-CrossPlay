// @feature TigerWare 30/12/2026 The records of a replay file, and those with the commands of the computer players.
#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "Common/ReplayRecords.h"

#include <algorithm>
#include <cstring>

#include "Common/MessageStream.h"
#include "Compression.h"

namespace ReplayRecords
{

static const Int FORMAT = 1;	///< of the commands, see AIRecord.h
static const size_t MAX_PIECE = 200000;	///< a record holds at most 255 * 255 integers
static const size_t HEADER_BYTES = 13;	///< frame, type, player and the number of argument types

template <class T>
static T valueAt(const std::vector<UnsignedByte> &file, size_t at)
{
	T value;
	memcpy(&value, &file[at], sizeof(value));
	return value;
}

template <class T>
static void add(std::vector<UnsignedByte> &file, const T &value)
{
	const UnsignedByte *bytes = reinterpret_cast<const UnsignedByte *>(&value);
	file.insert(file.end(), bytes, bytes + sizeof(value));
}

static size_t argumentBytes(UnsignedByte type, size_t wideCharBytes)
{
	switch (type)
	{
	case ARGUMENTDATATYPE_BOOLEAN: return sizeof(Bool);
	case ARGUMENTDATATYPE_LOCATION: return sizeof(Coord3D);
	case ARGUMENTDATATYPE_PIXEL: return sizeof(ICoord2D);
	case ARGUMENTDATATYPE_PIXELREGION: return sizeof(IRegion2D);
	case ARGUMENTDATATYPE_WIDECHAR: return wideCharBytes;
	default: return sizeof(Int);
	}
}

Bool read(const std::vector<UnsignedByte> &file, size_t at, size_t wideCharBytes, Record &record)
{
	if (file.size() < at + HEADER_BYTES)
		return FALSE;
	record.frame = valueAt<UnsignedInt>(file, at);
	record.type = valueAt<Int>(file, at + 4);
	size_t types = at + HEADER_BYTES;
	record.arguments = types + 2 * file[types - 1];
	if (file.size() < record.arguments)
		return FALSE;
	record.end = record.arguments;
	for (; types < record.arguments; types += 2)
		record.end += argumentBytes(file[types], wideCharBytes) * file[types + 1];
	return record.end <= file.size();
}

std::vector<UnsignedByte> pack(const std::vector<UnsignedByte> &commands, UnsignedInt frame)
{
	std::vector<UnsignedByte> records;
	for (size_t at = 0; at < commands.size(); at += MAX_PIECE)
	{
		std::vector<UnsignedByte> piece(commands.begin() + at, commands.begin() + std::min(at + MAX_PIECE, commands.size()));
		std::vector<UnsignedByte> packed(CompressionManager::getMaxCompressedSize(Int(piece.size()), COMPRESSION_ZLIB5));
		packed.resize(CompressionManager::compressData(COMPRESSION_ZLIB5, piece.data(), Int(piece.size()), packed.data(), Int(packed.size())));

		size_t integers = 2 + (packed.size() + 3) / 4;
		const Int size = Int(packed.size());
		packed.resize((integers - 2) * 4);
		add(records, frame);
		add(records, COMPUTER_COMMANDS);
		add(records, Int(0));	// player
		add(records, UnsignedByte((integers + 254) / 255));
		for (; integers; integers -= std::min<size_t>(integers, 255))
		{
			add(records, UnsignedByte(ARGUMENTDATATYPE_INTEGER));
			add(records, UnsignedByte(std::min<size_t>(integers, 255)));
		}
		add(records, FORMAT);
		add(records, size);
		records.insert(records.end(), packed.begin(), packed.end());
	}
	return records;
}

static Bool unpackRecord(const std::vector<UnsignedByte> &file, const Record &record, std::vector<UnsignedByte> &commands)
{
	const size_t start = record.arguments + 8;
	if (record.end < start || valueAt<Int>(file, record.arguments) != FORMAT)
		return FALSE;
	const Int size = valueAt<Int>(file, record.arguments + 4);
	if (size <= 0 || size_t(size) > record.end - start)
		return FALSE;
	std::vector<UnsignedByte> packed(file.begin() + start, file.begin() + start + size);
	if (CompressionManager::getCompressionType(packed.data(), size) != COMPRESSION_ZLIB5)
		return FALSE;
	const Int pieceSize = CompressionManager::getUncompressedSize(packed.data(), size);
	if (pieceSize <= 0 || size_t(pieceSize) > MAX_PIECE)
		return FALSE;
	const size_t before = commands.size();
	commands.resize(before + pieceSize);
	return CompressionManager::decompressData(packed.data(), size, &commands[before], pieceSize) == pieceSize;
}

ComputerCommands unpack(const std::vector<UnsignedByte> &file, size_t wideCharBytes)
{
	ComputerCommands result;
	Bool good = TRUE;
	Record record;
	for (; read(file, result.end, wideCharBytes, record); result.end = record.end)
	{
		result.frame = record.frame;
		if (record.type != COMPUTER_COMMANDS)
			continue;
		result.found = TRUE;
		good = good && unpackRecord(file, record, result.commands);
	}
	if (!good)
	{
		fprintf(stderr, "[AIRecord] Can't read the commands of the computer players, they come from a newer version or are damaged\n");
		fflush(stderr);
		result.commands.clear();
	}
	return result;
}

}
