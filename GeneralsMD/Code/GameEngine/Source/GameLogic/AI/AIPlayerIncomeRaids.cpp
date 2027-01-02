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


// AIPlayerIncomeRaids.cpp /////////////////////////////////////////////////////////////////////////
// Small fast groups that go after the enemy's income: workers, supply trucks and supply buildings.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/SupplyWarehouseDockUpdate.h"

using namespace MaverickAI;

namespace
{
// A Chinook only for a raid that can shoot aircraft (Quads, Gattlings): it is worth its $1200 and the income it brings.
Bool isIncome(const Object *o, Bool antiAir)
{
	if (o->isKindOf(KINDOF_AIRCRAFT) && (!antiAir || !o->isKindOf(KINDOF_HARVESTER) || !o->isAirborneTarget()))
		return FALSE;
	return o->isKindOf(KINDOF_HARVESTER) || o->isKindOf(KINDOF_DOZER) || o->isKindOf(KINDOF_CASH_GENERATOR) ||
	    o->isKindOf(KINDOF_FS_SUPPLY_DROPZONE) || (o->isKindOf(KINDOF_TECH_BUILDING) && o->getTemplate()->getName() == "TechOilDerrick");
}

// A supply pile with supplies left.
Bool isFullPile(const Object *o)
{
	static const NameKeyType key = NAMEKEY("SupplyWarehouseDockUpdate");
	if (!o->isKindOf(KINDOF_SUPPLY_SOURCE) || !o->isKindOf(KINDOF_STRUCTURE) || o->isEffectivelyDead())
		return FALSE;
	const SupplyWarehouseDockUpdate *dock = (const SupplyWarehouseDockUpdate *)o->findUpdateModule(key);
	return dock && dock->getBoxesStored() > 0;
}

Real healthShare(const Object *o)
{
	const BodyModuleInterface *body = o->getBodyModule();
	return body && body->getMaxHealth() > 0.0f ? body->getHealth() / body->getMaxHealth() : 1.0f;
}
}

// A raid, or guarding a supply site.
Bool AIPlayer::isOnOwnJob(ObjectID id) const
{
	if (isSupplyGuard(id) || isCycleRaider(id) || id == m_microwaveCapture.soldier)
		return TRUE;
	for (Int i = 0; i < m_incomeRaid.count; ++i)
		if (m_incomeRaid.members[i] == id)
			return TRUE;
	return FALSE;
}

// The most valuable income in sight within reach of 'from', away from enemy main bases and not guarded by more than
// most of 'power'; nearer ones count more. With 'piles', also a supply pile the enemy gathers at (one of its supply
// buildings known within 600, or its start within 1300): the map shows the piles to every player, and the trucks
// come there.
Object *AIPlayer::incomeRaidTarget(const Coord3D &from, Real within, Real power, Bool piles, Bool antiAir) const
{
	const Int me = m_player->getPlayerIndex();
	Coord3D bases[MAX_PLAYER_COUNT];
	Int numBases = 0;
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		Player *p = ThePlayerList->getNthPlayer(i);
		if (p && p != m_player && p->isPlayerActive() && m_player->getRelationship(p->getDefaultTeam()) == ENEMIES &&
		    maverickStartPositionLoc(p->getMpStartIndex(), &bases[numBases]))
			++numBases;
	}
	Object *best = nullptr;
	Real bestScore = 0.0f;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->isEffectivelyDead() || !isIncome(o, antiAir) || m_player->getRelationship(o->getTeam()) != ENEMIES ||
		    !maverickKnowsAbout(o, me) || TheGameLogic->isNoRushProtected(o, m_player) ||
		    o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))
			continue;
		const Coord3D &at = *o->getPosition();
		const Real d = wingDist(at, from);
		if (d > sqr(within))
			continue;
		const Real keepOff = o->isKindOf(KINDOF_STRUCTURE) ? 900.0f : 700.0f;
		Bool inBase = FALSE;
		for (Int b = 0; b < numBases && !inBase; ++b)
			inBase = wingDist(at, bases[b]) < sqr(keepOff);
		// Once out, prey near an enemy base is fair game where it is not guarded.
		if ((inBase && piles) || m_influence.enemyAt(at.x, at.y) > 0.6f * power)
			continue;
		const Real worth = o->getTemplate()->getName() == "TechOilDerrick" ? 600.0f : Real(max(200, o->getTemplate()->friend_getBuildCost()));
		const Real score = worth / (1.0f + sqrtf(d) / 1000.0f);
		if (score > bestScore)
		{
			bestScore = score;
			best = o;
		}
	}
	for (Object *o = piles ? TheGameLogic->getFirstObject() : nullptr; o; o = o->getNextObject())
	{
		if (!isFullPile(o) || isOnOwnSide(*o->getPosition()))
			continue;
		const Coord3D &at = *o->getPosition();
		const Real d = wingDist(at, from);
		if (d > sqr(within) || m_influence.enemyAt(at.x, at.y) > 0.6f * power)
			continue;
		Bool used = FALSE;
		for (Int b = 0; b < numBases && !used; ++b)
			used = wingDist(at, bases[b]) < sqr(1300.0f);
		for (Object *c = used ? nullptr : TheGameLogic->getFirstObject(); c && !used; c = c->getNextObject())
			used = c->isKindOf(KINDOF_CASH_GENERATOR) && !c->isEffectivelyDead() && m_player->getRelationship(c->getTeam()) == ENEMIES &&
			    maverickKnowsAbout(c, me) && wingDist(*c->getPosition(), at) < sqr(600.0f);
		if (!used)
			continue;
		const Real score = 700.0f / (1.0f + sqrtf(d) / 1000.0f);
		if (score > bestScore)
		{
			bestScore = score;
			best = o;
		}
	}
	return best;
}

void AIPlayer::endIncomeRaid(const char *why)
{
	for (Int i = 0; i < m_incomeRaid.count; ++i)
	{
		Object *unit = TheGameLogic->findObjectByID(m_incomeRaid.members[i]);
		if (unit && !unit->isEffectivelyDead() && unit->getAI())
			unit->getAI()->aiMoveToPosition(&m_baseCenter, CMD_FROM_AI);
	}
	if (TheGlobalData->m_aiTrace)
		printf("GX_INCOME_RAID_END %u %d %d %s\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), m_incomeRaid.count, why);
	m_incomeRaid = IncomeRaid();
}

// GeneralsX @feature ClaudeCode 26/12/2026 Janis: see AI_RULES_INCOME_RAIDS. Raiders are idle units at home of any
// team but those still gathering; they leave their EA team for the default one, as regrouping units do.
void AIPlayer::doIncomeRaids(Bool defendingHome)
{
	if (!isMaverickAI())
		return;
	const UnsignedInt now = TheGameLogic->getFrame();
	const UnsignedInt second = LOGICFRAMES_PER_SECOND;
	const Int me = m_player->getPlayerIndex();
	if (m_incomeRaid.count)
	{
		Object *units[4];
		Int alive = 0;
		Coord3D center{};
		Real power = 0.0f;
		Bool antiAir = FALSE;
		for (Int i = 0; i < m_incomeRaid.count; ++i)
		{
			Object *unit = TheGameLogic->findObjectByID(m_incomeRaid.members[i]);
			if (!unit || unit->isEffectivelyDead() || unit->getControllingPlayer() != m_player || !unit->getAI())
				continue;
			units[alive++] = unit;
			center.x += unit->getPosition()->x;
			center.y += unit->getPosition()->y;
			power += maverickCombatPower(unit) * healthShare(unit);
			antiAir |= maverickTemplateCanAttackAir(unit->getTemplate());
		}
		for (Int i = 0; i < alive; ++i)
			m_incomeRaid.members[i] = units[i]->getID();
		m_incomeRaid.count = alive;
		if (!alive)
		{
			endIncomeRaid("lost");
			return;
		}
		center.x /= alive;
		center.y /= alive;
		center.z = TheTerrainLogic->getGroundHeight(center.x, center.y);
		// Outmatched on the way: home. At the prey (a truck, worker or Chinook within reach), the raid stays until it is
		// dead: its price and the income it would bring outweigh what the raid loses.
		Object *prey = TheGameLogic->findObjectByID(m_incomeRaid.target);
		Bool engaging = FALSE;
		if (prey && !prey->isEffectivelyDead() && !prey->isKindOf(KINDOF_STRUCTURE))
			for (Int i = 0; i < alive && !engaging; ++i)
				engaging = wingDist(*units[i]->getPosition(), *prey->getPosition()) <= sqr(maverickAttackRange(units[i]) + 100.0f);
		Real ours = 0.0f, theirs = 0.0f;
		localGroundPower(m_player, center, 450.0f, &ours, &theirs);
		if (theirs > 1.2f * ours && !engaging)
		{
			endIncomeRaid("outmatched");
			return;
		}
		// A raid out keeps going when home is attacked: a few raiders home help little, and the pressure on the
		// enemy's income is lost.
		if (now - m_incomeRaid.started > 120u * second)
		{
			endIncomeRaid("time");
			return;
		}
		Object *pile = TheGameLogic->findObjectByID(m_incomeRaid.pile);
		Object *target = TheGameLogic->findObjectByID(m_incomeRaid.target);
		if (pile && (!target || target->isEffectivelyDead()))
		{
			// At a pile: whatever income shows up within 700 is attacked; with none, wait up to 25 s for trucks.
			Object *prey = incomeRaidTarget(center, 700.0f, power, FALSE, antiAir);
			if (prey)
			{
				m_incomeRaid.target = prey->getID();
				for (Int i = 0; i < alive; ++i)
					units[i]->getAI()->aiAttackObject(prey, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
				if (TheGlobalData->m_aiTrace)
					printf("GX_INCOME_RAID_NEXT %u %d %d %d %s\n", now, me, alive, int(prey->getID()), prey->getTemplate()->getName().str());
				return;
			}
			if (!m_incomeRaid.arrived && wingDist(center, *pile->getPosition()) < sqr(300.0f))
				m_incomeRaid.arrived = now;
			if (m_incomeRaid.arrived && now - m_incomeRaid.arrived > 25u * second)
				endIncomeRaid("nothing came");
			return;
		}
		if (target && !target->isEffectivelyDead() && m_player->getRelationship(target->getTeam()) == ENEMIES)
		{
			// Keep at it: an idle raider (a lost target in fog, a finished fight) attacks it again.
			for (Int i = 0; i < alive; ++i)
				if (units[i]->getAI()->isIdle())
					units[i]->getAI()->aiAttackObject(target, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
			return;
		}
		target = incomeRaidTarget(center, 900.0f, power, FALSE, antiAir);
		if (!target)
		{
			endIncomeRaid("nothing left");
			return;
		}
		m_incomeRaid.target = target->getID();
		for (Int i = 0; i < alive; ++i)
			units[i]->getAI()->aiAttackObject(target, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
		if (TheGlobalData->m_aiTrace)
			printf("GX_INCOME_RAID_NEXT %u %d %d %d %s\n", now, me, alive, int(target->getID()), target->getTemplate()->getName().str());
		return;
	}
	if (now < 240u * second || (m_lastIncomeRaid && now - m_lastIncomeRaid < 75u * second))
		return;
	if (defendingHome)
		return;
	// The fastest healthy armed ground units idle on our side of the map, not of a team still gathering.
	const Team *gathering[64];
	Int numGathering = 0;
	for (DLINK_ITERATOR<TeamInQueue> q = iterate_TeamBuildQueue(); !q.done() && numGathering < 64; q.advance())
		if (!q.cur()->m_reinforcement)
			gathering[numGathering++] = q.cur()->m_team;
	for (DLINK_ITERATOR<TeamInQueue> q = iterate_TeamReadyQueue(); !q.done() && numGathering < 64; q.advance())
		if (!q.cur()->m_reinforcement)
			gathering[numGathering++] = q.cur()->m_team;
	Object *pick[4];
	Real pickSpeed[4];
	Int picks = 0;
	for (Object *unit = TheGameLogic->getFirstObject(); unit; unit = unit->getNextObject())
	{
		if (unit->getControllingPlayer() != m_player || maverickInTeamArray(unit->getTeam(), gathering, numGathering) || unit->isEffectivelyDead() ||
		    unit->isContained() || unit->isKindOf(KINDOF_STRUCTURE) || unit->isKindOf(KINDOF_AIRCRAFT) ||
		    unit->isKindOf(KINDOF_DOZER) || unit->isKindOf(KINDOF_HARVESTER) || unit->isKindOf(KINDOF_DRONE) ||
		    !unit->isKindOf(KINDOF_CAN_ATTACK) || !unit->getAI() || !unit->getAI()->isIdle() || maverickIsBound(unit) ||
		    maverickIsPureAASupport(unit) || maverickIsLongRangeSiege(unit) || maverickGroundReach(unit) <= 0.0f ||
		    healthShare(unit) < 0.8f || !isOnOwnSide(*unit->getPosition()))
			continue;
		const ObjectID id = unit->getID();
		if (id == m_capturerID || id == m_hijackerID || id == m_scoutID[0] || id == m_scoutID[1])
			continue;
		const Real speed = unit->getAI()->getCurLocomotorSpeed();
		Int slot = picks < 4 ? picks++ : -1;
		if (slot < 0)
		{
			slot = 0;
			for (Int k = 1; k < 4; ++k)
				if (pickSpeed[k] < pickSpeed[slot])
					slot = k;
			if (pickSpeed[slot] >= speed)
				continue;
		}
		pick[slot] = unit;
		pickSpeed[slot] = speed;
	}
	startIncomeRaid(pick, picks);
}

// Sends 'picks' units after the best income target in reach of them, if there is one.
Bool AIPlayer::startIncomeRaid(Object **pick, Int picks)
{
	const UnsignedInt now = TheGameLogic->getFrame();
	const Int me = m_player->getPlayerIndex();
	if (picks < 2)
		return FALSE;
	Real power = 0.0f;
	Bool antiAir = FALSE;
	for (Int i = 0; i < picks; ++i)
	{
		power += maverickCombatPower(pick[i]);
		antiAir |= maverickTemplateCanAttackAir(pick[i]->getTemplate());
	}
	Object *target = incomeRaidTarget(m_baseCenter, 100000.0f, power, TRUE, antiAir);
	if (!target)
		return FALSE;
	const Bool toPile = target->isKindOf(KINDOF_SUPPLY_SOURCE);
	m_incomeRaid = IncomeRaid();
	m_incomeRaid.started = now;
	if (toPile)
		m_incomeRaid.pile = target->getID();
	else
		m_incomeRaid.target = target->getID();
	const Coord3D spot = maverickComputeOffsetToward(*target->getPosition(), m_baseCenter, 120.0f);
	for (Int i = 0; i < picks; ++i)
	{
		m_incomeRaid.members[m_incomeRaid.count++] = pick[i]->getID();
		// Out of its EA team, so the team's script does not call it back.
		if (pick[i]->getTeam() != m_player->getDefaultTeam())
			pick[i]->setTeam(m_player->getDefaultTeam());
		if (toPile)
			pick[i]->getAI()->aiAttackMoveToPosition(&spot, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
		else
			pick[i]->getAI()->aiAttackObject(target, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
	}
	m_lastIncomeRaid = now;
	if (TheGlobalData->m_aiTrace)
		printf("GX_INCOME_RAID %u %d %d %.0f %d %s\n", now, me, picks, power, int(target->getID()), target->getTemplate()->getName().str());
	return TRUE;
}

// An EA attack team leaving: its two or three fastest armed ground units go after income instead, when no raid is
// out and the last left 75 s ago or more.
void AIPlayer::raidFromTeam(Team *team)
{
	const UnsignedInt now = TheGameLogic->getFrame();
	if (m_incomeRaid.count || now < 240u * LOGICFRAMES_PER_SECOND ||
	    (m_lastIncomeRaid && now - m_lastIncomeRaid < 75u * LOGICFRAMES_PER_SECOND))
		return;
	Object *pick[3];
	Real pickSpeed[3];
	Int picks = 0, members = 0;
	for (DLINK_ITERATOR<Object> it = team->iterate_TeamMemberList(); !it.done(); it.advance())
	{
		Object *unit = it.cur();
		++members;
		if (strstr(team->getPrototype()->getName().str(), "Garrison"))
			return;
		if (unit->isEffectivelyDead() || unit->isContained() || unit->isKindOf(KINDOF_AIRCRAFT) || unit->isKindOf(KINDOF_STRUCTURE) ||
		    unit->isKindOf(KINDOF_DOZER) || unit->isKindOf(KINDOF_HARVESTER) || !unit->isKindOf(KINDOF_CAN_ATTACK) || !unit->getAI() ||
		    maverickIsPureAASupport(unit) || maverickIsLongRangeSiege(unit) || maverickGroundReach(unit) <= 0.0f || healthShare(unit) < 0.8f)
			continue;
		const Real speed = unit->getAI()->getCurLocomotorSpeed();
		Int slot = picks < 3 ? picks++ : -1;
		if (slot < 0)
		{
			slot = 0;
			for (Int k = 1; k < 3; ++k)
				if (pickSpeed[k] < pickSpeed[slot])
					slot = k;
			if (pickSpeed[slot] >= speed)
				continue;
		}
		pick[slot] = unit;
		pickSpeed[slot] = speed;
	}
	// The team keeps at least half of its units.
	while (picks > 0 && members - picks < (members + 1) / 2)
		--picks;
	if (startIncomeRaid(pick, picks) && TheGlobalData->m_aiTrace)
		printf("GX_INCOME_RAID_SPLIT %u %d %s %d %d\n", now, m_player->getPlayerIndex(), team->getPrototype()->getName().str(), picks, members);
}
