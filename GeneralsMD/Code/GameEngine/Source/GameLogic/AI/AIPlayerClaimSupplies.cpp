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


// AIPlayerClaimSupplies.cpp ///////////////////////////////////////////////////////////////////////
// New supply centers on the schedule of people who beat the Hard AI.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"
#include "Common/Player.h"
#include "Common/ThingFactory.h"
#include "Common/ThingTemplate.h"
#include "GameLogic/GameLogic.h"

using namespace MaverickAI;

// GeneralsX @feature ClaudeCode 26/12/2026 Janis: see AI_RULES_CLAIM_SUPPLIES. People who beat EA's Hard AI put
// their second supply center down at minute 1.9 (most of them, at the nearest pile just outside the base), a third at
// 3.3 to 3.5 and a fourth at 5.5 to 6.5, on every side (medians of 544 winners). Only a center with supplies left
// counts, so a drained one is replaced. While one is due, a pile is free and a builder stands, its price stays in the
// bank for a minute at most, and not while the enemy is in the base. Every three seconds, beside the tactics.
void AIPlayer::claimSupplies(UnsignedInt cash)
{
	const UnsignedInt now = TheGameLogic->getFrame();
	m_claimHold = 0;
	if (!TheGameLogic->followsAIRules(AI_RULES_CLAIM_SUPPLIES) || !isMaverickAI() || TheGameLogic->isInSinglePlayerGame() ||
	    m_wingRole == WingPocket || TheGameLogic->isNoRushEconomyPhase() || !m_baseCenterSet)
		return;
	const UnsignedInt second = now / LOGICFRAMES_PER_SECOND;
	const Int wanted = second >= 360 ? 4 : (second >= 210 ? 3 : (second >= 114 ? 2 : 1));
	Int working = 0;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		if (o->getControllingPlayer() == m_player && o->isKindOf(KINDOF_FS_SUPPLY_CENTER) && !o->isEffectivelyDead() &&
		    (o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) || hasSuppliesNearby(o)))
			++working;
	if (working == 0 || working >= wanted || m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_DOZER), KINDOFMASK_NONE) == 0)
		return;
	const ThingTemplate *center = nullptr;
	for (BuildListInfo *info = m_player->getBuildList(); info && !center; info = info->getNext())
	{
		const ThingTemplate *t = info->isSupplyBuilding() ? TheThingFactory->findTemplate(info->getTemplateName()) : nullptr;
		if (t && t->isKindOf(KINDOF_STRUCTURE) && t->isKindOf(KINDOF_CASH_GENERATOR))
			center = t;
	}
	if (!center)
		return;
	const UnsignedInt cost = UnsignedInt(center->calcCostToBuild(m_player));
	const Bool planned = hasPlannedSupplyCenter();
	const Object *pile = planned ? nullptr : findSupplyCenter(1000);
	if (!planned && !pile)
		return;
	if (cash >= cost)
	{
		if (planned)
			return;
		queueNextSupplyCenter();
		m_claimDueSince = 0;
		if (TheGlobalData->m_aiTrace)
			printf("GX_CLAIM_SUPPLIES %u %d %d %d %.0f %.0f %d\n", now, m_player->getPlayerIndex(), working, wanted,
			       pile->getPosition()->x, pile->getPosition()->y, int(hasPlannedSupplyCenter()));
		return;
	}
	// Short of its price: it stays in the bank, planned or not, unless the enemy is in the base.
	if (armedValueNear(m_baseCenter, max(300.0f, 1.5f * m_baseRadius), FALSE) > 0)
		return;
	if (m_claimDueLevel != wanted)
	{
		m_claimDueLevel = wanted;
		m_claimDueSince = now;
	}
	if (now < m_claimDueSince + 60u * LOGICFRAMES_PER_SECOND)
	{
		m_claimHold = Int(cost);
		if (TheGlobalData->m_aiTrace && (now / (LOGICFRAMES_PER_SECOND / 2)) % 30 == 1)
			printf("GX_CLAIM_HOLD %u %d %d %d %u %d\n", now, m_player->getPlayerIndex(), working, wanted, cash, int(planned));
	}
}
