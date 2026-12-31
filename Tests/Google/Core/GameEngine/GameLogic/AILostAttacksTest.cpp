/* SPDX-License-Identifier: GPL-3.0-or-later */
// Where an AI lost its attacks: on Purple Hearts the Nuke General ran into the same defenses three times.
#include <gtest/gtest.h>

#include "Common/GameCommon.h"
#include "GameLogic/AILostAttacks.h"

namespace
{
const UnsignedInt MINUTE = 60u * LOGICFRAMES_PER_SECOND;
}

TEST(AILostAttacks, TheWavesOfPurpleHeartsWereLost)
{
	EXPECT_TRUE(AILostAttacks::isLost(1600.0f, 1080.0f, 0.0f));
	EXPECT_TRUE(AILostAttacks::isLost(7200.0f, 5020.0f, 1300.0f));
	// A good trade, and one with few losses so far.
	EXPECT_FALSE(AILostAttacks::isLost(4828.0f, 1912.0f, 3300.0f));
	EXPECT_FALSE(AILostAttacks::isLost(1600.0f, 102.0f, 0.0f));
	EXPECT_FALSE(AILostAttacks::isLost(0.0f, 0.0f, 0.0f));
}

TEST(AILostAttacks, TheNextAttackThereNeedsMore)
{
	AILostAttacks lost;
	EXPECT_FALSE(lost.any(0));
	lost.add(1700.0f, 3700.0f, 1600.0f, 4 * MINUTE);
	EXPECT_TRUE(lost.any(5 * MINUTE));
	EXPECT_FLOAT_EQ(4000.0f, lost.needAt(1900.0f, 3200.0f, 5 * MINUTE));
	EXPECT_FLOAT_EQ(0.0f, lost.needAt(3000.0f, 3700.0f, 5 * MINUTE));	// another place
	EXPECT_FLOAT_EQ(0.0f, lost.needAt(1700.0f, 3700.0f, 9 * MINUTE));	// five minutes later
	EXPECT_FALSE(lost.any(9 * MINUTE));
}

TEST(AILostAttacks, ASmallerLossDoesNotLowerTheNeed)
{
	AILostAttacks lost;
	lost.add(1700.0f, 3700.0f, 7200.0f, 6 * MINUTE);
	lost.add(1800.0f, 3600.0f, 800.0f, 7 * MINUTE);
	EXPECT_FLOAT_EQ(18000.0f, lost.needAt(1700.0f, 3700.0f, 8 * MINUTE));
}

TEST(AILostAttacks, TheOldestPlaceMakesRoom)
{
	AILostAttacks lost;
	for (Int i = 0; i < 9; ++i)
		lost.add(2000.0f * Real(i), 0.0f, 1000.0f, MINUTE + UnsignedInt(i));
	EXPECT_FLOAT_EQ(0.0f, lost.needAt(0.0f, 0.0f, 2 * MINUTE));
	for (Int i = 1; i < 9; ++i)
		EXPECT_FLOAT_EQ(2500.0f, lost.needAt(2000.0f * Real(i), 0.0f, 2 * MINUTE)) << i;
}
