/* SPDX-License-Identifier: GPL-3.0-or-later */
// Computer players lost unfinished buildings for their full price. Cancelling one gives all of it back.
#include <gtest/gtest.h>

#include "Common/GameCommon.h"
#include "GameLogic/AIDoomedBuilding.h"

namespace
{
using Situation = AIDoomedBuilding::Situation;

Situation building(Real health, Real secondsToFinish)
{
	Situation s;
	s.health = s.maxHealth = health;
	s.secondsToFinish = secondsToFinish;
	return s;
}

// Loses the same health at every look, twice a second.
AIDoomedBuilding::Fate underFire(Situation s, Real damage, Int looks)
{
	AIDoomedBuilding watched;
	watched.look(s, 0);
	for (Int i = 1; i <= looks; ++i)
	{
		s.health -= damage;
		const AIDoomedBuilding::Fate fate = watched.look(s, i * LOGICFRAMES_PER_SECOND / 2);
		if (fate != AIDoomedBuilding::Keep)
			return fate;
	}
	return AIDoomedBuilding::Keep;
}
}

TEST(AIDoomedBuilding, IsCancelledBeforeItDies)
{
	EXPECT_EQ(underFire(building(1000.0f, 20.0f), 100.0f, 9), AIDoomedBuilding::Cancel);
}

TEST(AIDoomedBuilding, GoesOnWithoutOrWithLittleDamage)
{
	EXPECT_EQ(underFire(building(1000.0f, 20.0f), 0.0f, 20), AIDoomedBuilding::Keep);
	EXPECT_EQ(underFire(building(1000.0f, 20.0f), 5.0f, 20), AIDoomedBuilding::Keep);
}

TEST(AIDoomedBuilding, IsFinishedWhenThatIsSooner)
{
	EXPECT_EQ(underFire(building(1000.0f, 1.0f), 150.0f, 3), AIDoomedBuilding::Keep);
}

TEST(AIDoomedBuilding, IsCancelledAtOnceWhenNobodyCanHelp)
{
	Situation s = building(1000.0f, 20.0f);
	EXPECT_EQ(underFire(s, 40.0f, 6), AIDoomedBuilding::Keep);
	s.theirs = 3000.0f;
	s.ours = 1000.0f;
	EXPECT_EQ(underFire(s, 40.0f, 6), AIDoomedBuilding::Cancel);
}

TEST(AIDoomedBuilding, TheBuilderTurnsBackWhenTheEnemyBlocksItsWay)
{
	Situation s = building(1.0f, 40.0f);
	EXPECT_EQ(underFire(s, 0.0f, 4), AIDoomedBuilding::Keep);
	s.blockedBeforeStart = TRUE;
	EXPECT_EQ(underFire(s, 0.0f, 1), AIDoomedBuilding::Cancel);
}

TEST(AIDoomedBuilding, WithoutABuilderItWaitsOnlyForAnArmyThatCanTakeThePlace)
{
	Situation s = building(1000.0f, 9999.0f);
	s.builderGone = TRUE;
	EXPECT_EQ(underFire(s, 0.0f, 60), AIDoomedBuilding::Keep);
	s.canBeFinished = FALSE;
	EXPECT_EQ(underFire(s, 0.0f, 4), AIDoomedBuilding::Keep);
	EXPECT_EQ(underFire(s, 0.0f, 10), AIDoomedBuilding::Cancel);
}

TEST(AIDoomedBuilding, AFinishedOneIsSoldWhileThereIsTimeLeft)
{
	Situation s = building(1000.0f, 0.0f);
	EXPECT_EQ(underFire(s, 30.0f, 20), AIDoomedBuilding::Keep);
	s.theirs = 3000.0f;
	EXPECT_EQ(underFire(s, 30.0f, 20), AIDoomedBuilding::Keep);
	s.refundsWhenSold = TRUE;
	EXPECT_EQ(underFire(s, 30.0f, 20), AIDoomedBuilding::Sell);
	EXPECT_EQ(underFire(s, 60.0f, 15), AIDoomedBuilding::Keep);	// dead before the money comes, six seconds later
	EXPECT_EQ(underFire(s, 150.0f, 2), AIDoomedBuilding::Keep);	// more than half of its health left
	s.health = 400.0f;
	EXPECT_EQ(underFire(s, 5.0f, 6), AIDoomedBuilding::Keep);	// stands for another minute
}
