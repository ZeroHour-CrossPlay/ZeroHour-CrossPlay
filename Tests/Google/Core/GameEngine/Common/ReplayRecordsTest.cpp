/* SPDX-License-Identifier: GPL-3.0-or-later */
// What the computer players did, in a replay file.
#include <gtest/gtest.h>

#include "Common/ReplayRecords.h"

namespace
{
using Bytes = std::vector<UnsignedByte>;

Bytes noise(size_t size)
{
	Bytes bytes(size);
	UnsignedInt value = 1;
	for (UnsignedByte &byte : bytes)
	{
		value = value * 1103515245u + 12345u;
		byte = UnsignedByte(value >> 16);
	}
	return bytes;
}

// An order at frame 7 with one integer, one place and two wide characters.
Bytes order(size_t wideCharBytes)
{
	Bytes bytes = { 7, 0, 0, 0, 0x2C, 4, 0, 0, 2, 0, 0, 0, 3, 0, 1, 6, 1, 10, 2 };
	bytes.resize(bytes.size() + 4 + 12 + 2 * wideCharBytes);
	return bytes;
}

Bytes operator+(Bytes a, const Bytes &b)
{
	a.insert(a.end(), b.begin(), b.end());
	return a;
}
}

TEST(ReplayRecords, KeepsTheCommandsBetweenTheOrders)
{
	const Bytes first = noise(450000), second = { 1, 2, 3 };	// the first needs several records
	for (const size_t wideCharBytes : { 2, 4 })
	{
		const Bytes file = order(wideCharBytes) + ReplayRecords::pack(first, 7) + order(wideCharBytes) + ReplayRecords::pack(second, 9);
		const ReplayRecords::ComputerCommands read = ReplayRecords::unpack(file, wideCharBytes);
		EXPECT_TRUE(read.found);
		EXPECT_EQ(read.commands, first + second);
		EXPECT_EQ(read.end, file.size());
		EXPECT_EQ(read.frame, 9u);
	}
}

TEST(ReplayRecords, StopsAtACutOffRecord)
{
	const Bytes whole = order(2) + ReplayRecords::pack({ 1, 2, 3 }, 7);
	const Bytes last = ReplayRecords::pack(noise(300), 8);
	for (size_t size = 0; size < last.size(); ++size)
	{
		const ReplayRecords::ComputerCommands read = ReplayRecords::unpack(whole + Bytes(last.begin(), last.begin() + size), 2);
		EXPECT_EQ(read.end, whole.size());
		EXPECT_EQ(read.commands, (Bytes{ 1, 2, 3 }));
	}
}

TEST(ReplayRecords, IgnoresCommandsOfANewerVersion)
{
	Bytes file = ReplayRecords::pack({ 1, 2, 3 }, 7);
	ReplayRecords::Record record;
	ASSERT_TRUE(ReplayRecords::read(file, 0, 2, record));
	++file[record.arguments];
	const ReplayRecords::ComputerCommands read = ReplayRecords::unpack(file, 2);
	EXPECT_TRUE(read.found);
	EXPECT_TRUE(read.commands.empty());
}
