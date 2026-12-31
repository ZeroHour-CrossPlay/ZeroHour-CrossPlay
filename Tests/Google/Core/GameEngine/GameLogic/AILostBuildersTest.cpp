/* SPDX-License-Identifier: GPL-3.0-or-later */
// On Purple Hearts a Laser General sent five dozers in a row past the same enemy to the same supply pile.
#include <gtest/gtest.h>

#include "Common/GameCommon.h"
#include "GameLogic/AILostBuilders.h"

TEST(AILostBuilders, NoSecondBuilderForFiveMinutes)
{
	AILostBuilders lost;
	EXPECT_FALSE(lost.isNear(250.0f, 1577.0f, 100));
	lost.add(250.0f, 1577.0f, 100);
	EXPECT_TRUE(lost.isNear(188.0f, 1602.0f, 101));
	EXPECT_FALSE(lost.isNear(900.0f, 1577.0f, 101));
	EXPECT_FALSE(lost.isNear(250.0f, 1577.0f, 100 + 300 * LOGICFRAMES_PER_SECOND));
}

TEST(AILostBuilders, OnceThePlaceIsOursTheyMayGo)
{
	AILostBuilders lost;
	lost.add(250.0f, 1577.0f, 100);
	lost.add(2000.0f, 1577.0f, 100);
	EXPECT_TRUE(lost.isNear(250.0f, 1577.0f, 101));
	lost.forget(300.0f, 1500.0f);
	EXPECT_FALSE(lost.isNear(250.0f, 1577.0f, 101));
	EXPECT_TRUE(lost.isNear(2000.0f, 1577.0f, 101));
}
