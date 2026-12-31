// @feature TigerWare 30/12/2026 The records of a replay file, and those with the commands of the computer players.
#pragma once

#include <vector>

#include "Lib/BaseType.h"

namespace ReplayRecords
{
	struct Record
	{
		UnsignedInt frame;
		Int type;
		size_t arguments;	///< where they start
		size_t end;
	};

	// Reads the record at this position; FALSE if there is no complete one.
	Bool read(const std::vector<UnsignedByte> &file, size_t at, size_t wideCharBytes, Record &record);

	// The type is no GameMessage. Laid out like an order with integers, so other programs can skip it.
	constexpr Int COMPUTER_COMMANDS = 0x434D4F43;	// COMC
	std::vector<UnsignedByte> pack(const std::vector<UnsignedByte> &commands, UnsignedInt frame);

	struct ComputerCommands
	{
		std::vector<UnsignedByte> commands;	///< empty if the file has none or can't be read
		size_t end = 0;	///< of the last complete record
		UnsignedInt frame = 0;	///< of the last complete record
		Bool found = FALSE;
	};
	ComputerCommands unpack(const std::vector<UnsignedByte> &file, size_t wideCharBytes);
}
