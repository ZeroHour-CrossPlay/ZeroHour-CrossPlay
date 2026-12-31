/* SPDX-License-Identifier: GPL-3.0-or-later */
// On Purple Hearts a Laser General sent five dozers in a row past the same enemy to the same supply pile.
#include <gtest/gtest.h>

#include "Common/GameCommon.h"
#include "GameLogic/AILostBuilders.h"

TEST(AILostBuilders, NoThirdBuilderForFourMinutes)
{
	AILostBuilders lost;
	lost.add(250.0f, 1577.0f, 100);
	EXPECT_FALSE(lost.bars(250.0f, 1577.0f, 101));
	lost.add(188.0f, 1602.0f, 200);
	EXPECT_TRUE(lost.bars(250.0f, 1577.0f, 201));
	EXPECT_FALSE(lost.bars(900.0f, 1577.0f, 201));
	EXPECT_FALSE(lost.bars(250.0f, 1577.0f, 101 + 240 * LOGICFRAMES_PER_SECOND));
}
