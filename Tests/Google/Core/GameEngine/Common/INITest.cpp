/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

#include <cmath>
#include <cstdio>
#include <limits>
#include <gtest/gtest.h>

#include "Common/INI.h"

// Mods have numbers that don't fit their field. They become the nearest number that does.
TEST(INI, OversizedIntegersSaturate)
{
	const Int signedMax = std::numeric_limits<Int>::max();
	const Int signedMin = std::numeric_limits<Int>::min();
	const UnsignedInt unsignedMax = std::numeric_limits<UnsignedInt>::max();
	const struct {
		const char* token;
		Int signedExpected;
		UnsignedInt unsignedExpected;
	} cases[] = {
		{"9999999999999999999",                               signedMax, unsignedMax},
		{"+9999999999999999999",                              signedMax, unsignedMax},
		{"-9999999999999999999",                              signedMin,          0u},
		{"9999999999999999999suffix",                         signedMax, unsignedMax},
		{"2147483648",                                        signedMax, 2147483648u},
		{"4294967296",                                        signedMax, unsignedMax},
		{"9223372036854775807",                               signedMax, unsignedMax},
		{"9223372036854775808",                               signedMax, unsignedMax},
		{"-9223372036854775809",                              signedMin,          0u},
		{"99999999999999999999999999999999999999999999999999", signedMax, unsignedMax},
		{"-1",                                                       -1, unsignedMax}
	};
	for (const auto& test : cases)
	{
		SCOPED_TRACE(test.token);
		EXPECT_EQ(INI::scanInt(test.token), test.signedExpected);
		EXPECT_EQ(INI::scanUnsignedInt(test.token), test.unsignedExpected);
	}
}

TEST(INI, InvalidIntegersAreRejected)
{
	for (const char* token : {"abc", "+", "-", "++1", "+-99999999", "+-9999999999999999999"})
	{
		SCOPED_TRACE(token);
		EXPECT_THROW(INI::scanInt(token), decltype(INI_INVALID_DATA));
		EXPECT_THROW(INI::scanUnsignedInt(token), decltype(INI_INVALID_DATA));
		Int legacySigned;
		UnsignedInt legacyUnsigned;
		EXPECT_NE(std::sscanf(token, "%d", &legacySigned), 1);
		EXPECT_NE(std::sscanf(token, "%u", &legacyUnsigned), 1);
	}
}

TEST(INI, RealRangeErrorsMatchLegacyParser)
{
	const Real infinity = std::numeric_limits<Real>::infinity();
	const Real subnormal = std::numeric_limits<Real>::denorm_min();
	const struct {
		const char* token;
		Real expected;
	} cases[] = {
		{"1e100",         infinity},
		{"+1e100",        infinity},
		{"-1e100",       -infinity},
		{"3.5e38",        infinity},
		{"1e100suffix",   infinity},
		{"1e-100",            0.0f},
		{"+1e-100",           0.0f},
		{"-1e-100",          -0.0f},
		{"1e-45",        subnormal},
		{"-1e-45",      -subnormal},
		{"+1.25",            1.25f}
	};
	for (const auto& test : cases)
	{
		SCOPED_TRACE(test.token);
		const Real actual = INI::scanReal(test.token);
		EXPECT_EQ(actual, test.expected);
		EXPECT_EQ(std::signbit(actual), std::signbit(test.expected));
#ifdef _WIN32
		// As above, scanf is a Windows compatibility check, not a portable overflow oracle.
		Real legacy;
		ASSERT_EQ(std::sscanf(test.token, "%f", &legacy), 1);
		EXPECT_EQ(legacy, test.expected);
		EXPECT_EQ(std::signbit(legacy), std::signbit(test.expected));
#endif
	}
}

TEST(INI, InvalidRealsAreRejected)
{
	for (const char* token : {"abc", "+", "-", "++1.25", "+-1.25", "+-1e100", "+-1e-100"})
	{
		SCOPED_TRACE(token);
		EXPECT_THROW(INI::scanReal(token), decltype(INI_INVALID_DATA));
		Real legacy;
		EXPECT_NE(std::sscanf(token, "%f", &legacy), 1);
	}
}
