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

// AIPlayerDoomedBuildings.cpp //////////////////////////////////////////////////////////////////////
// Buildings that won't survive or stay ours give their money back: cancelled while unfinished, else sold.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"
#include "GameLogic/AIRecord.h"
#include "GameLogic/Module/BodyModule.h"
#include "GameLogic/Module/SpecialAbilityUpdate.h"

using namespace MaverickAI;

namespace
{
// Captured civilian and tech buildings have no Sell button.
Bool canBeSold(const Object *building)
{
	if (building->isKindOf(KINDOF_COMMANDCENTER) && TheGameLogic->getNoRushMinutes())
		return FALSE;
	// A Microwave Tank blocks the Sell button.
	if (building->isDisabledByType(DISABLED_SUBDUED) || building->testScriptStatusBit(OBJECT_STATUS_SCRIPT_UNSELLABLE))
		return FALSE;
	const CommandSet *set = TheControlBar->findCommandSet(building->getCommandSetString());
	for (Int b = 0; set && b < MAX_COMMANDS_PER_SET; ++b)
		if (const CommandButton *button = set->getCommandButton(b); button && button->getCommandType() == GUI_COMMAND_SELL)
			return TRUE;
	return FALSE;
}
}

void AIPlayer::cancelConstruction(Object *building)
{
	AIRecord::Act act(AIRecord::DID_CANCEL_BUILDING, building);
	Player *owner = building->getControllingPlayer();
	owner->getMoney()->deposit(building->getTemplate()->calcCostToBuild(owner), TRUE, FALSE);
	building->kill();
}

Bool AIPlayer::getsNextBuilder(const Object *building) const
{
	if (isForeign(building->getTemplate()))
		return TRUE;
	for (const BuildListInfo *info = m_player->getBuildList(); info; info = info->getNext())
		if (info->getObjectID() == building->getID())
			return TRUE;
	return FALSE;
}

void AIPlayer::giveUpDoomedBuildings()
{
	if (!isMaverickAI() || TheGameLogic->isInSinglePlayerGame() || !m_baseCenterSet)
		return;
	const UnsignedInt now = TheGameLogic->getFrame();
	const Bool gla = m_player->getSide().startsWith("GLA");	// its buildings come back from their holes for nothing
	struct Verdict { ObjectID building; AIDoomedBuilding::Fate fate; AIDoomedBuilding::Situation s; };
	std::vector<Verdict> doomed;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || !o->isKindOf(KINDOF_STRUCTURE) || o->isEffectivelyDead() || o->testStatus(OBJECT_STATUS_SOLD))
			continue;
		const Bool unfinished = o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION);
		BodyModuleInterface *body = o->getBodyModule();
		if (!body || (unfinished ? o->testStatus(OBJECT_STATUS_RECONSTRUCTING) ||
		    (o->getBuilderID() == INVALID_ID && !m_shakyBuildings.count(o->getID())) : gla))
			continue;
		// Only damage makes a finished building worth a look.
		const UnsignedInt *hit = body->getLastDamageTimestamp();
		if (!unfinished && (!hit || *hit + 5u * LOGICFRAMES_PER_SECOND < now))
		{
			m_shakyBuildings.erase(o->getID());
			continue;
		}
		const Coord3D &at = *o->getPosition();
		AIDoomedBuilding::Situation s;
		Coord3D blockedAt = at;
		s.health = body->getHealth();
		s.maxHealth = body->getMaxHealth();
		localGroundPower(m_player, at, 600.0f, &s.ours, &s.theirs);
		s.refundsWhenSold = !unfinished && canBeSold(o);
		if (unfinished)
		{
			const Object *builder = TheGameLogic->findObjectByID(o->getBuilderID());
			s.builderGone = !builder || builder->isEffectivelyDead() || builder->getControllingPlayer() != m_player;
			const Bool keepsPlace = !s.builderGone || getsNextBuilder(o);
			// A captured Dozer only puts its buildings down, our own workers finish them.
			if (!s.builderGone && !isForeign(o->getTemplate()) && isBuildersWayBlocked(builder, at, &blockedAt))
			{
				s.blockedBeforeStart = o->getConstructionPercent() <= 0.0f;
				s.builderGone = TRUE;
				if (!m_lostBuilders.isNear(at.x, at.y, now))
					m_lostBuilders.add(at.x, at.y, blockedAt.x, blockedAt.y, now, TRUE);
			}
			s.secondsToFinish = s.builderGone ? 9999.0f : max(1.0f, (100.0f - o->getConstructionPercent()) / 100.0f *
			    o->getTemplate()->calcTimeToBuild(m_player) / LOGICFRAMES_PER_SECOND);
			s.canBeFinished = keepsPlace && (s.theirs <= 0.0f || max(s.ours, Real(armedValueNear(m_baseCenter, 2.5f * m_baseRadius, TRUE))) >= 1.5f * s.theirs);
		}
		std::map<ObjectID, AIDoomedBuilding>::iterator known = m_shakyBuildings.find(o->getID());
		if (known == m_shakyBuildings.end())
		{
			known = m_shakyBuildings.insert(std::make_pair(o->getID(), AIDoomedBuilding())).first;
			known->second.lastHealth = s.health;
		}
		const AIDoomedBuilding::Fate fate = known->second.look(s, now);
		if (fate != AIDoomedBuilding::Keep)
			doomed.push_back({ o->getID(), fate, s });
	}
	for (const Verdict &v : doomed)
	{
		Object *building = TheGameLogic->findObjectByID(v.building);
		if (!building || building->isEffectivelyDead())
			continue;
		if (TheGlobalData->m_aiTrace)
			printf("GX_%s %u %d %d %d %.0f %.0f %.0f %.0f %d %d %s\n", v.fate == AIDoomedBuilding::Cancel ? "CANCELS" : "SELLS_DOOMED", now,
			       m_player->getPlayerIndex(), int(v.building), building->getTemplate()->calcCostToBuild(m_player), v.s.health,
			       building->getConstructionPercent(), v.s.ours, v.s.theirs, int(v.s.builderGone), int(v.s.blockedBeforeStart), building->getTemplate()->getName().str());
		if (v.fate == AIDoomedBuilding::Cancel)
		{
			Object *builder = v.s.blockedBeforeStart ? TheGameLogic->findObjectByID(building->getBuilderID()) : nullptr;
			if (isForeign(building->getTemplate()))
				m_noForeignSitesBefore = now + 30u * LOGICFRAMES_PER_SECOND;
			cancelConstruction(building);
			if (builder && builder->getAI() && !isFleeing(builder))
				pullBack(builder, m_baseCenter);
		}
		else
			TheBuildAssistant->sellObject(building);
		m_shakyBuildings.erase(v.building);
	}
	for (std::map<ObjectID, AIDoomedBuilding>::iterator it = m_shakyBuildings.begin(); it != m_shakyBuildings.end();)
		if (!TheGameLogic->findObjectByID(it->first))
			m_shakyBuildings.erase(it++);
		else
			++it;
}

// The building flashes while it is being captured, so its owner knows. The money comes six seconds after the sale.
void AIPlayer::sellBeforeCapture()
{
	if (!isMaverickAI() || TheGameLogic->isInSinglePlayerGame())
		return;
	std::vector<ObjectID> lost;
	for (const Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (!o->isKindOf(KINDOF_INFANTRY) || o->isEffectivelyDead() || m_player->getRelationship(o->getTeam()) != ENEMIES)
			continue;
		for (const SpecialPowerType type : { SPECIAL_INFANTRY_CAPTURE_BUILDING, SPECIAL_BLACKLOTUS_CAPTURE_BUILDING })
		{
			const SpecialAbilityUpdate *capture = o->findSpecialAbilityUpdate(type);
			const UnsignedInt left = capture ? capture->getPreparationFramesLeft() : 0;
			const Object *building = left > 0 && left <= 8u * LOGICFRAMES_PER_SECOND ? TheGameLogic->findObjectByID(capture->getActiveTargetID()) : nullptr;
			if (!building || building->getControllingPlayer() != m_player || building->isEffectivelyDead() ||
			    building->testStatus(OBJECT_STATUS_SOLD) || building->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) || !canBeSold(building))
				continue;
			lost.push_back(building->getID());
			if (TheGlobalData->m_aiTrace)
				printf("GX_SELLS_CAPTURED %u %d %d %d %.1f %s\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), int(building->getID()),
				       building->getTemplate()->calcCostToBuild(m_player), Real(left) / LOGICFRAMES_PER_SECOND, building->getTemplate()->getName().str());
		}
	}
	for (const ObjectID id : lost)
		TheBuildAssistant->sellObject(TheGameLogic->findObjectByID(id));
}
