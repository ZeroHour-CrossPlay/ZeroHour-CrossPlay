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

// AIPlayerCycleRaids.cpp //////////////////////////////////////////////////////////////////////////
// GeneralsX @feature TigerWare 01/01/2027 Janis: the Demolition General's Combat Cycles come with a Terrorist. One to
// three of them, as many as the target needs bombs, drive round the known guns to a power plant or lasting income.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"
#include <algorithm>

using namespace MaverickAI;

namespace
{
const Int MAX_CYCLES = 3;
const Real BOMB_DAMAGE = 650.0f;	// SuicideBikeBomb does 700
const Real CYCLE_COST = 550.0f;
const Real CLOSE_TO_TARGET = 260.0f;
const Real EXPENSIVE_VEHICLE = 900.0f;
const Real VEHICLE_DISTANCE = 1500.0f;

Bool carriesTerrorist(const Object *cycle)
{
	const ContainModuleInterface *contain = cycle->getContain();
	const ContainedItemsList *riders = contain && contain->getContainCount() > 0 ? contain->getContainedItemsList() : nullptr;
	return riders && !riders->empty() && strstr(riders->front()->getTemplate()->getName().str(), "Terrorist");
}

Bool isCycle(const ThingTemplate *unit)
{
	return unit->getName().endsWith("VehicleCombatBike");
}

// What its loss costs the enemy; 0 for what is no target. Not Dozers and trucks: of eight such raids one hit.
Real worthOf(const Object *o)
{
	const Real cost = Real(o->getTemplate()->friend_getBuildCost());
	// Only while it is busy firing.
	if (TheGameLogic->followsAIRules(AI_RULES_CYCLES_HIT_VEHICLES) && o->isKindOf(KINDOF_VEHICLE) && !o->isKindOf(KINDOF_AIRCRAFT) &&
	    o->isKindOf(KINDOF_CAN_ATTACK) && cost >= EXPENSIVE_VEHICLE)
		return o->getAI() && o->getAI()->getCurrentVictim() ? cost : 0.0f;
	if (!o->isKindOf(KINDOF_STRUCTURE) || o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) || o->testStatus(OBJECT_STATUS_SOLD))
		return 0.0f;
	// Without power its defenses, radar and factories slow down or stop.
	if (o->isKindOf(KINDOF_FS_POWER) && !o->isKindOf(KINDOF_CASH_GENERATOR))
		return 2.2f * cost;
	return o->isKindOf(KINDOF_FS_BLACK_MARKET) || o->isKindOf(KINDOF_FS_SUPPLY_DROPZONE) || o->isKindOf(KINDOF_FS_INTERNET_CENTER) ? cost : 0.0f;
}
}

Bool AIPlayer::isCycleRaider(ObjectID id) const
{
	for (Int i = 0; i < m_cycleRaid.count; ++i)
		if (m_cycleRaid.members[i] == id)
			return TRUE;
	return FALSE;
}

// The target that pays most for at most 'cycles' of them, with a way to it past no known gun. Without a cycle to ask for
// the way, the best one is only a reason to train some.
Object *AIPlayer::cycleRaidTarget(Object *cycle, const Coord3D &from, Int cycles, Coord3D *spot, Int *needed)
{
	struct Prey { Object *object; Int cycles; Real score; };
	std::vector<Prey> prey;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->isEffectivelyDead() || m_player->getRelationship(o->getTeam()) != ENEMIES || !maverickKnowsAbout(o, m_player->getPlayerIndex()) ||
		    TheGameLogic->isNoRushProtected(o, m_player) || !o->getBodyModule())
			continue;
		const Real worth = worthOf(o);
		const Int bombs = max(1, Int(ceilf(o->getBodyModule()->getHealth() / BOMB_DAMAGE)));
		if (worth <= CYCLE_COST * bombs || bombs > cycles ||
		    (!o->isKindOf(KINDOF_STRUCTURE) && wingDist(*o->getPosition(), from) > sqr(VEHICLE_DISTANCE)))
			continue;
		prey.push_back({o, bombs, (worth - 0.5f * CYCLE_COST * bombs) / (1.0f + WWMath::Sqrtf(wingDist(*o->getPosition(), from)) / 4000.0f)});
	}
	std::stable_sort(prey.begin(), prey.end(), [](const Prey &a, const Prey &b) { return a.score > b.score; });
	const size_t best = min(prey.size(), size_t(4));
	const Bool oneLook = cycle && !m_cycleRaid.started && best > 0;
	const size_t first = oneLook ? size_t(m_cycleRaid.looks++) % best : 0;
	for (size_t i = first; i < (oneLook ? first + 1 : best); ++i)
	{
		Object *o = prey[i].object;
		*needed = prey[i].cycles;
		*spot = *o->getPosition();
		if (!cycle)
			return o;
		const Bool vehicle = !o->isKindOf(KINDOF_STRUCTURE);
		if (!vehicle)
			*spot = maverickComputeOffsetToward(*spot, from, o->getGeometryInfo().getBoundingCircleRadius() + 30.0f);
		const Bool reachable = vehicle || (TheAI->pathfinder()->adjustToPossibleDestination(cycle, cycle->getAI()->getLocomotorSet(), spot) &&
		    wingDist(*spot, *o->getPosition()) <= sqr(CLOSE_TO_TARGET - 30.0f));
		Coord3D next;
		// They set out only past every known gun: with a way past the defenses alone, Tank Hunters and Gattlings stopped half.
		if (reachable && wayRoundGuns(cycle, *spot, vehicle || m_cycleRaid.started != 0, &next))
			return o;
		if (TheGlobalData->m_aiTrace)
			printf("GX_CYCLE_REFUSED %u %d %s reachable=%d guns=%d\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(),
			       o->getTemplate()->getName().str(), int(reachable), armedValueNear(*spot, 250.0f, FALSE));
	}
	return nullptr;
}

void AIPlayer::endCycleRaid(const char *why)
{
	for (Int i = 0; i < m_cycleRaid.count; ++i)
	{
		Object *cycle = TheGameLogic->findObjectByID(m_cycleRaid.members[i]);
		if (cycle && !cycle->isEffectivelyDead() && cycle->getAI())
			pullBack(cycle, m_baseCenter);
	}
	if (TheGlobalData->m_aiTrace)
		printf("GX_CYCLE_RAID_END %u %d %d %s\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), m_cycleRaid.count, why);
	m_cycleRaid = CycleRaid();
}

// Keeps the cycles at home for a raid, where the army would take them, and trains what the target needs. TRUE once they
// leave: enough of them, or for a smaller target those that waited.
Bool AIPlayer::startCycleRaid()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	const Int me = m_player->getPlayerIndex();
	CycleRaid &raid = m_cycleRaid;
	if (now < m_cyclesWithArmyUntil)
		return FALSE;
	Int kept = 0;
	for (Int i = 0; i < raid.count; ++i)
	{
		const Object *cycle = TheGameLogic->findObjectByID(raid.members[i]);
		if (cycle && !cycle->isEffectivelyDead() && cycle->getControllingPlayer() == m_player && carriesTerrorist(cycle))
			raid.members[kept++] = raid.members[i];
	}
	raid.count = kept;
	for (Object *o = TheGameLogic->getFirstObject(); o && raid.count < MAX_CYCLES; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || o->isEffectivelyDead() || !isCycle(o->getTemplate()) || !o->getAI() || o->isContained() ||
		    isCycleRaider(o->getID()) || !carriesTerrorist(o) || o->getAI()->getCurrentVictim() || !isOnOwnSide(*o->getPosition()))
			continue;
		// Out of its EA team, so that the team's script does not call it.
		if (o->getTeam() != m_player->getDefaultTeam())
			o->setTeam(m_player->getDefaultTeam());
		if (!raid.count)
			raid.waiting = now;
		raid.members[raid.count++] = o->getID();
		if (wingDist(*o->getPosition(), m_baseCenter) > sqr(1.5f * m_baseRadius))
			pullBack(o, m_baseCenter);
	}
	Object *first = raid.count ? TheGameLogic->findObjectByID(raid.members[0]) : nullptr;
	const Coord3D from = first ? *first->getPosition() : m_baseCenter;
	Coord3D spot;
	Int needed = 0;
	Object *target = cycleRaidTarget(first, from, MAX_CYCLES, &spot, &needed);
	if (TheGlobalData->m_aiTrace && first)
		printf("GX_CYCLE_WAIT %u %d %d of %d %s\n", now, me, raid.count, needed, target ? target->getTemplate()->getName().str() : "-");
	if (target)
		raid.found = now;
	if (target && raid.count < needed)
	{
		for (const ThingTemplate *t = TheThingFactory->firstTemplate(); t; t = t->friend_getNextTemplate())
			if (isCycle(t) && m_player->canBuild(t) && findFactory(t, TRUE))
			{
				if (!waitsForFactory(t, FALSE) && ownedAndQueued(m_player, t) < needed && spendableCash() >= UnsignedInt(t->calcCostToBuild(m_player)) &&
				    queueMaverickDefaultTeamUnit(t, FALSE) && TheGlobalData->m_aiTrace)
					printf("GX_CYCLE_BUY %u %d %d %d %s\n", now, me, raid.count, needed, target->getTemplate()->getName().str());
				break;
			}
		target = first && now > raid.waiting + 45u * LOGICFRAMES_PER_SECOND ? cycleRaidTarget(first, from, raid.count, &spot, &needed) : nullptr;
	}
	// Nothing in reach for so long: the army gets them, and the next try comes later.
	if (!target && raid.count && now > max(raid.waiting, raid.found) + 120u * LOGICFRAMES_PER_SECOND)
	{
		raid = CycleRaid();
		m_cyclesWithArmyUntil = now + 120u * LOGICFRAMES_PER_SECOND;
		return FALSE;
	}
	if (!target || (m_lastCycleRaid && now < m_lastCycleRaid + (target->isKindOf(KINDOF_STRUCTURE) ? 60u : 10u) * LOGICFRAMES_PER_SECOND))
		return FALSE;
	raid.count = needed;
	raid.started = m_lastCycleRaid = now;
	raid.target = target->getID();
	raid.spot = spot;
	if (TheGlobalData->m_aiTrace)
		printf("GX_CYCLE_RAID %u %d %d %d %s\n", now, me, needed, int(target->getID()), target->getTemplate()->getName().str());
	return TRUE;
}

void AIPlayer::doCycleRaids()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	const UnsignedInt turn = now + 19 * m_player->getPlayerIndex();
	if (!TheGameLogic->followsAIRules(AI_RULES_CYCLE_RAIDS) || !isMaverickAI() || isRushAI() || !m_baseCenterSet || TheGameLogic->isInSinglePlayerGame() ||
	    m_player->getSide() != "GLADemolitionGeneral" || now < 200u * LOGICFRAMES_PER_SECOND || turn % LOGICFRAMES_PER_SECOND != 0 || TheGameLogic->isNoRushActive())
		return;
	if (!m_cycleRaid.started && (turn % (2 * LOGICFRAMES_PER_SECOND) != 0 || !startCycleRaid()))
		return;

	CycleRaid &raid = m_cycleRaid;
	Object *cycles[MAX_CYCLES];
	Int alive = 0;
	for (Int i = 0; i < raid.count; ++i)
	{
		Object *cycle = TheGameLogic->findObjectByID(raid.members[i]);
		if (!cycle || cycle->isEffectivelyDead() || cycle->getControllingPlayer() != m_player || !cycle->getAI() || !carriesTerrorist(cycle))
			continue;
		raid.members[alive] = raid.members[i];
		raid.way[alive] = raid.way[i];
		cycles[alive++] = cycle;
	}
	raid.count = alive;
	Object *target = TheGameLogic->findObjectByID(raid.target);
	const Bool hit = !target || target->isEffectivelyDead();
	if (!alive || now > raid.started + 120u * LOGICFRAMES_PER_SECOND)
	{
		endCycleRaid(alive ? "time" : hit ? "destroyed" : "lost");
		return;
	}
	const auto choose = [&]() {
		Int needed = 0;
		target = cycleRaidTarget(cycles[0], *cycles[0]->getPosition(), alive, &raid.spot, &needed);
		raid.target = target ? target->getID() : INVALID_ID;
		raid.blocked = 0;
		for (Coord3D &way : raid.way)
			way = Coord3D();
		if (target && TheGlobalData->m_aiTrace)
			printf("GX_CYCLE_RAID_NEXT %u %d %d %d %s\n", now, m_player->getPlayerIndex(), alive, int(target->getID()), target->getTemplate()->getName().str());
		return target != nullptr;
	};
	if (hit && !choose())
	{
		endCycleRaid("nothing left");
		return;
	}
	if (!target->isKindOf(KINDOF_STRUCTURE))
		raid.spot = *target->getPosition();
	for (Int i = 0; i < alive; ++i)
	{
		AIUpdateInterface *ai = cycles[i]->getAI();
		const Coord3D &at = *cycles[i]->getPosition();
		if (wingDist(at, *target->getPosition()) <= sqr(CLOSE_TO_TARGET))
		{
			if (ai->getGoalObject() != target)
				ai->aiAttackObject(target, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
			continue;
		}
		Coord3D next = raid.way[i], unused;
		// On its way to a point beside the guns it keeps to that while the way there is free.
		const Bool keeps = (next.x != 0.0f || next.y != 0.0f) && wingDist(next, raid.spot) > sqr(60.0f) && wingDist(at, next) > sqr(120.0f) &&
		    wayRoundGuns(cycles[i], next, TRUE, &unused) && wingDist(unused, next) < 1.0f;
		// Single soldiers hardly hit anything so fast.
		if (!keeps && !wayRoundGuns(cycles[i], raid.spot, TRUE, &next))
		{
			// So near, turning round costs as much as going on.
			if (wingDist(at, *target->getPosition()) <= sqr(600.0f))
			{
				ai->aiAttackObject(target, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
				continue;
			}
			if (!raid.blocked)
				raid.blocked = now;
			if (TheGlobalData->m_aiTrace)
				printf("GX_CYCLE_NO_WAY %u %d %d %.0f,%.0f to %.0f,%.0f guns=%d\n", now, m_player->getPlayerIndex(), int(cycles[i]->getID()), at.x, at.y,
				       raid.spot.x, raid.spot.y, armedValueNear(raid.spot, 250.0f, FALSE));
			// For some seconds the way so far will do.
			if (now < raid.blocked + 8u * LOGICFRAMES_PER_SECOND)
				continue;
			if (!choose())
				endCycleRaid("no way");
			return;
		}
		raid.blocked = 0;
		const Coord3D *goal = ai->getGoalPosition();
		raid.way[i] = next;
		if (!ai->isMoving() || !goal || wingDist(*goal, next) > sqr(80.0f))
			ai->aiMoveToPosition(&next, CMD_FROM_AI);
	}
}
