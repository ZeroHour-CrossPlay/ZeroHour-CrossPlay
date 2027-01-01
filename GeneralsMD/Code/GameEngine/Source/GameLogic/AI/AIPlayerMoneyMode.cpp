/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

// AIPlayerMoneyMode.cpp ////////////////////////////////////////////////////////////////////////
// Army or lasting income: what the money goes into first.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"
#include "GameLogic/Module/SupplyCenterDockUpdate.h"

using namespace MaverickAI;

// From minute 6.75, when the Rush AI saves for its tech building, or from minute 4 when the rush has failed.
Bool AIPlayer::rushIsOver() const
{
	const UnsignedInt second = TheGameLogic->getFrame() / LOGICFRAMES_PER_SECOND;
	return TheGameLogic->followsAIRules(AI_RULES_RUSH_INCOME) && isRushAI() && (second >= 405 || (second >= 240 && rushIsStalled(m_player)));
}

Int AIPlayer::ownArmyValue() const
{
	Int value = 0;
	for (const Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() == m_player && !o->isEffectivelyDead() && o->isKindOf(KINDOF_CAN_ATTACK) && !o->isKindOf(KINDOF_STRUCTURE) &&
		    !o->isKindOf(KINDOF_DOZER) && !o->isKindOf(KINDOF_HARVESTER) && !o->isKindOf(KINDOF_MONEY_HACKER))
			value += o->getTemplate()->calcCostToBuild(m_player);
	}
	return value;
}

Int AIPlayer::lastingIncomeSources() const
{
	return m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_FS_BLACK_MARKET), KINDOFMASK_NONE) +
	    m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_FS_SUPPLY_DROPZONE), KINDOFMASK_NONE) +
	    m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_MONEY_HACKER), KINDOFMASK_NONE) / 4;
}

void AIPlayer::chooseMoneyMode()
{
	if (!TheGameLogic->followsAIRules(AI_RULES_ARMY_OR_INCOME) || !isMaverickAI() || isRushAI() || TheGameLogic->isInSinglePlayerGame() || !m_baseCenterSet)
		return;
	// While nobody may attack, the small army is no reason to wait with the income.
	if (TheGameLogic->isNoRushEconomyPhase() && !preparingArmy())
		return;
	static const NameKeyType key_centerUpdate = NAMEKEY("SupplyCenterDockUpdate");
	AIMoneyMode::Situation s;
	for (const Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || o->isEffectivelyDead() || !o->isKindOf(KINDOF_STRUCTURE) || o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))
			continue;
		s.centers += o->findUpdateModule(key_centerUpdate) != nullptr;
		s.derricks += o->isKindOf(KINDOF_TECH_BUILDING) && o->getTemplate()->getName() == "TechOilDerrick";
	}
	s.now = TheGameLogic->getFrame();
	s.army = ownArmyValue();
	s.sources = lastingIncomeSources();
	s.suppliesLeft = suppliesLeft();
	s.cash = m_player->getMoney()->countMoney();
	s.baseQuiet = baseQuietToSave();
	const char *why = m_moneyMode.choose(s);
	if (why && TheGlobalData->m_aiTrace)
		printf("GX_MONEY_MODE %u %d %s %s army %d sources %d left %d cash %d saved %d\n", s.now, m_player->getPlayerIndex(),
		       m_moneyMode.mode == AIMoneyMode::Army ? "army" : m_moneyMode.mode == AIMoneyMode::Income ? "income" : "both", why, s.army, s.sources,
		       s.suppliesLeft, s.cash, m_moneyMode.keptForIncome);
}
