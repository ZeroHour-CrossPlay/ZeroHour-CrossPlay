/* SPDX-License-Identifier: GPL-3.0-or-later */
// On Purple Hearts a Laser General sent five dozers in a row past the same enemy to the same supply pile.
#include <gtest/gtest.h>

#include "Common/GameCommon.h"
#include "GameLogic/AILostBuilders.h"

TEST(AILostBuilders, NoSecondBuilderForFiveMinutes)
{
	AILostBuilders lost;
	EXPECT_FALSE(lost.isNear(250.0f, 1577.0f, 100));
	lost.add(250.0f, 1577.0f, 250.0f, 1577.0f, 100);
	EXPECT_TRUE(lost.isNear(188.0f, 1602.0f, 101));
	EXPECT_FALSE(lost.isNear(900.0f, 1577.0f, 101));
	EXPECT_FALSE(lost.isNear(250.0f, 1577.0f, 100 + 300 * LOGICFRAMES_PER_SECOND));
}

TEST(AILostBuilders, OnceThePlaceIsOursTheyMayGo)
{
	AILostBuilders lost;
	lost.add(250.0f, 1577.0f, 250.0f, 1577.0f, 100);
	lost.add(2000.0f, 1577.0f, 2000.0f, 1577.0f, 100);
	EXPECT_TRUE(lost.isNear(250.0f, 1577.0f, 101));
	lost.forget(300.0f, 1500.0f);
	EXPECT_FALSE(lost.isNear(250.0f, 1577.0f, 101));
	EXPECT_TRUE(lost.isNear(2000.0f, 1577.0f, 101));
}

// Five dozers in a row died halfway to a place where our supply center and its Patriot stood.
TEST(AILostBuilders, HoldingThePlaceDoesNotMakeTheWaySafe)
{
	AILostBuilders lost;
	lost.add(2059.0f, 4097.0f, 2513.0f, 3574.0f, 100);
	lost.forget(2190.0f, 3980.0f);
	EXPECT_TRUE(lost.isNear(2079.0f, 4017.0f, 101));
	EXPECT_TRUE(lost.onTheWayTo(2079.0f, 4017.0f, 101));
	EXPECT_FALSE(lost.onTheWayTo(2079.0f, 4017.0f, 100 + 300 * LOGICFRAMES_PER_SECOND));
}

// Janis: a fixed time is wrong either way, the place has to be safe.
TEST(AILostBuilders, OnlyASafePlaceEndsIt)
{
	AILostBuilders lost;
	lost.add(2059.0f, 4097.0f, 2513.0f, 3574.0f, 100, TRUE, ObjectID(7));
	const UnsignedInt anHour = 3600 * LOGICFRAMES_PER_SECOND;
	ASSERT_NE(lost.find(2059.0f, 4097.0f, anHour), nullptr);
	EXPECT_EQ(lost.find(2059.0f, 4097.0f, anHour)->killer, ObjectID(7));
	EXPECT_TRUE(lost.isNear(2513.0f, 3574.0f, anHour));	// another site where the enemy stands
	EXPECT_EQ(lost.find(2513.0f, 3574.0f, anHour, FALSE), nullptr);	// unless that is our base
	lost.forgetWhere([](const AILostBuilders::Loss &loss) { return loss.killer != ObjectID(7); });
	EXPECT_TRUE(lost.isNear(2059.0f, 4097.0f, anHour));
	lost.forgetWhere([](const AILostBuilders::Loss &loss) { return loss.diedX == 2513.0f; });
	EXPECT_FALSE(lost.isNear(2059.0f, 4097.0f, anHour));

	AILostBuilders timed;	// how matches recorded before played
	timed.add(2059.0f, 4097.0f, 2059.0f, 4097.0f, 100);
	timed.forgetWhere([](const AILostBuilders::Loss &) { return TRUE; });
	EXPECT_TRUE(timed.isNear(2059.0f, 4097.0f, 101));
}
