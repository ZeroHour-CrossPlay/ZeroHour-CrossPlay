/* SPDX-License-Identifier: GPL-3.0-or-later */
// Army or lasting income: a Nuke General that saved for income and an Overlord had almost no army left.
#include <gtest/gtest.h>

#include "Common/GameCommon.h"
#include "GameLogic/AIMoneyMode.h"

namespace
{
AIMoneyMode::Situation at(UnsignedInt second, Int army, Int sources = 0, Int suppliesLeft = 30000)
{
	AIMoneyMode::Situation s;
	s.now = second * LOGICFRAMES_PER_SECOND;
	s.army = army;
	s.sources = sources;
	s.suppliesLeft = suppliesLeft;
	s.centers = 1;
	s.cash = 2000;
	return s;
}
}

TEST(AIMoneyMode, ArmyAndIncomeByTurns)
{
	AIMoneyMode m;
	EXPECT_STREQ("weak", m.choose(at(0, 0)));
	EXPECT_EQ(AIMoneyMode::Army, m.mode);
	EXPECT_EQ(nullptr, m.choose(at(44, 5000)));
	EXPECT_STREQ("enough", m.choose(at(45, 5000)));
	EXPECT_EQ(AIMoneyMode::Income, m.mode);
	m.lastIncomeHold = 2500;
	EXPECT_STREQ("bought", m.choose(at(60, 5000, 1)));
	EXPECT_EQ(AIMoneyMode::Army, m.mode);
	EXPECT_EQ(0, m.keptForIncome);
	EXPECT_EQ(nullptr, m.choose(at(110, 5400, 1)));	// one source more to protect
	EXPECT_STREQ("enough", m.choose(at(111, 5500, 1)));
}

TEST(AIMoneyMode, WhatWasSavedStaysBack)
{
	AIMoneyMode m;
	m.choose(at(0, 0));
	m.choose(at(45, 5000));
	m.lastIncomeHold = 2500;
	EXPECT_EQ(nullptr, m.choose(at(134, 5000)));
	EXPECT_STREQ("time", m.choose(at(135, 5000)));
	EXPECT_EQ(2000, m.keptForIncome);	// no more than the bank holds
	AIMoneyMode::Situation attacked = at(140, 5000);
	attacked.baseQuiet = FALSE;
	EXPECT_EQ(nullptr, m.choose(attacked));
	EXPECT_EQ(0, m.keptForIncome);
}

TEST(AIMoneyMode, SpentMoneyIsNoLongerKept)
{
	AIMoneyMode m;
	m.choose(at(0, 0));
	m.choose(at(45, 5000));
	m.lastIncomeHold = 2500;
	m.choose(at(135, 5000));
	AIMoneyMode::Situation poorer = at(136, 5000);
	poorer.cash = 700;
	m.choose(poorer);
	EXPECT_EQ(700, m.keptForIncome);
	m.choose(at(137, 5000));
	EXPECT_EQ(700, m.keptForIncome);
	m.choose(at(138, 5000, 1));
	EXPECT_EQ(0, m.keptForIncome);
}

TEST(AIMoneyMode, WhatWasSavedWhileDoingBothStaysBackToo)
{
	AIMoneyMode m;
	EXPECT_STREQ("bought", m.choose(at(0, 9000, 2)));
	EXPECT_STREQ("rich", m.choose(at(1, 9000, 3)));
	m.choose(at(2, 9000, 4));
	m.lastIncomeHold = 1500;
	EXPECT_STREQ("weak", m.choose(at(3, 4000, 4)));
	EXPECT_EQ(1500, m.keptForIncome);
}

TEST(AIMoneyMode, TheArmyGetsItsTurnAfterAnAttack)
{
	AIMoneyMode m;
	AIMoneyMode::Situation attacked = at(200, 500);
	attacked.baseQuiet = FALSE;
	m.choose(attacked);
	attacked.now = 300 * LOGICFRAMES_PER_SECOND;
	m.choose(attacked);
	EXPECT_EQ(nullptr, m.choose(at(419, 500)));
	EXPECT_STREQ("broke", m.choose(at(420, 500)));
}

TEST(AIMoneyMode, TheArmyComesFirstWhenItIsWeakOrTheBaseAttacked)
{
	AIMoneyMode m;
	m.choose(at(0, 0));
	EXPECT_STREQ("broke", m.choose(at(120, 1000)));
	EXPECT_EQ(nullptr, m.choose(at(164, 1000)));
	EXPECT_STREQ("weak", m.choose(at(165, 1000)));
	EXPECT_EQ(0, m.keptForIncome);	// nothing was saved
	m.choose(at(210, 5000));
	EXPECT_EQ(AIMoneyMode::Income, m.mode);
	EXPECT_EQ(nullptr, m.choose(at(260, 2000)));	// half an army is not weak
	AIMoneyMode::Situation attacked = at(261, 5000);
	attacked.baseQuiet = FALSE;
	EXPECT_STREQ("attacked", m.choose(attacked));
}

TEST(AIMoneyMode, ARichAIDoesBoth)
{
	AIMoneyMode m;
	m.choose(at(0, 0));
	AIMoneyMode::Situation s = at(1, 3000);
	s.centers = 2;
	EXPECT_EQ(nullptr, m.choose(s));
	s.derricks = 2;
	EXPECT_STREQ("rich", m.choose(s));
	EXPECT_EQ(AIMoneyMode::Both, m.mode);
	s.army = 1000;
	EXPECT_STREQ("weak", m.choose(s));
	s.army = 6000;
	s.derricks = 0;
	s.centers = 3;
	EXPECT_STREQ("rich", m.choose(s));
	AIMoneyMode sources;
	sources.choose(at(0, 0));
	EXPECT_STREQ("rich", sources.choose(at(1, 9000, 3)));
	// With the supplies nearly gone, only much lasting income counts.
	AIMoneyMode low;
	EXPECT_STREQ("bought", low.choose(at(1, 9000, 5, 5000)));
	EXPECT_STREQ("rich", low.choose(at(2, 9000, 6, 5000)));
}

TEST(AIMoneyMode, APoorAISavesForUpToFiveMinutes)
{
	AIMoneyMode m;
	m.choose(at(0, 0, 0, 5000));
	EXPECT_STREQ("enough", m.choose(at(20, 2000, 0, 5000)));
	EXPECT_EQ(nullptr, m.choose(at(319, 2000, 0, 5000)));
	EXPECT_STREQ("time", m.choose(at(320, 2000, 0, 5000)));
}

TEST(AIMoneyMode, DestroyedIncomeIsBoughtAgain)
{
	AIMoneyMode m;
	m.choose(at(0, 0, 2));
	m.choose(at(45, 9000, 2));
	EXPECT_EQ(nullptr, m.choose(at(50, 9000, 1)));
	EXPECT_STREQ("bought", m.choose(at(60, 9000, 2)));
}
