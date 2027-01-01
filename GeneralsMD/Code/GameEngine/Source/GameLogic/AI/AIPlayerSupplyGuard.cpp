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

// AIPlayerSupplyGuard.cpp //////////////////////////////////////////////////////////////////////////
// @feature TigerWare 31/12/2026 Janis: no builder goes to supplies the enemy stands at, or where one died, before an
// army took the place. Units waiting at home clear the next supply site outside the base and hold it until a defense
// stands beside the supply center.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"
#include "Common/ThingFactory.h"
#include "GameLogic/Module/AIUpdate.h"

using namespace MaverickAI;

namespace
{
const Real SITE_RANGE = 600.0f;
const Int GUARD_WORTH = 1000;
const Int GUARD_WORTH_LEAST = 600;
const Int GUARD_WORTH_AFTER_LOSS = 2000;

Real healthShare(const Object *o)
{
	const BodyModuleInterface *body = o->getBodyModule();
	return body && body->getMaxHealth() > 0.0f ? body->getHealth() / body->getMaxHealth() : 1.0f;
}

BuildListInfo *plannedOutside(Player *player, const Coord3D &base, Real radius)
{
	for (BuildListInfo *info = player->getBuildList(); info; info = info->getNext())
	{
		const ThingTemplate *t = TheThingFactory->findTemplate(info->getTemplateName());
		if (t && t->isKindOf(KINDOF_FS_SUPPLY_CENTER) && info->isPriorityBuild() && info->isBuildable() &&
		    info->getObjectID() == INVALID_ID && wingDist(*info->getLocation(), base) > sqr(radius))
			return info;
	}
	return nullptr;
}

Bool defenseBeside(const Player *player, const Coord3D &at)
{
	for (const Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		if (o->getControllingPlayer() == player && !o->isEffectivelyDead() && !o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) &&
		    (o->isKindOf(KINDOF_FS_BASE_DEFENSE) || (o->getContain() && o->getContain()->isTunnelContain())) &&
		    wingDist(*o->getPosition(), at) <= sqr(380.0f))
			return TRUE;
	return FALSE;
}
}

Bool AIPlayer::isSupplyGuard(ObjectID id) const
{
	for (Int i = 0; i < m_supplyGuard.count; ++i)
		if (m_supplyGuard.members[i] == id)
			return TRUE;
	return FALSE;
}

Bool AIPlayer::armyHolds(const Coord3D &site) const
{
	return armedValueNear(site, SITE_RANGE, TRUE) >= max(GUARD_WORTH, armedValueNear(site, SITE_RANGE, FALSE) * 3 / 2);
}

// What keeps us from building the planned supply center, for the next attack to clear first. Only what our units at home outweigh.
const Object *AIPlayer::enemyAtSupplySite()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	if (!m_supplyUnsafeSince || now < m_supplyUnsafeSince + 5u * LOGICFRAMES_PER_SECOND ||
	    (m_supplyClearedAt && now < m_supplyClearedAt + 90u * LOGICFRAMES_PER_SECOND))
		return nullptr;
	const BuildListInfo *plan = plannedOutside(m_player, m_baseCenter, expansionDistance());
	const Int worth = plan ? armedValueNear(*plan->getLocation(), SITE_RANGE, FALSE) : 0;
	if (worth <= 0 || armedValueNear(m_baseCenter, 2.5f * m_baseRadius, TRUE) < 2 * worth || isCloserToEnemy(plan->getLocation()))
		return nullptr;
	const Object *nearest = nullptr;
	for (const Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		if (!o->isEffectivelyDead() && !o->isContained() && o->isKindOf(KINDOF_CAN_ATTACK) && !o->isKindOf(KINDOF_AIRCRAFT) &&
		    m_player->getRelationship(o->getTeam()) == ENEMIES && maverickKnowsAbout(o, m_player->getPlayerIndex()) &&
		    (!nearest || wingDist(*o->getPosition(), *plan->getLocation()) < wingDist(*nearest->getPosition(), *plan->getLocation())))
			nearest = o;
	return nearest;
}

void AIPlayer::secureSupplies(const TacticsScan &scan)
{
	if (!TheGameLogic->followsAIRules(AI_RULES_SAFE_SUPPLIES) || !isMaverickAI() || TheGameLogic->isInSinglePlayerGame() ||
	    !m_baseCenterSet || isWingPocket() || TheGameLogic->isNoRushActive())
		return;
	const UnsignedInt now = scan.now;
	const UnsignedInt second = LOGICFRAMES_PER_SECOND;
	const Real homeRadius = expansionDistance();
	if ((now / (second / 2)) % 4 == 0)
		defendExpansions();

	BuildListInfo *plan = plannedOutside(m_player, m_baseCenter, homeRadius);
	const ThingTemplate *center = plan ? TheThingFactory->findTemplate(plan->getTemplateName()) : nullptr;
	if (!plan || (isLocationSafe(plan->getLocation(), center) && !isCloserToEnemy(plan->getLocation())))
		m_supplyUnsafeSince = 0;
	else if (!m_supplyUnsafeSince)
		m_supplyUnsafeSince = now;
	else if (now >= m_supplyUnsafeSince + 15 * second)
	{
		// A plan the builders cannot follow keeps them from every other supply pile.
		const Object *other = findSupplyCenter(1000);
		if (other && wingDist(*other->getPosition(), *plan->getLocation()) > sqr(400.0f) && isLocationSafe(other->getPosition(), center) &&
		    (isOnOurSide(*other->getPosition()) || !isOnOurSide(*plan->getLocation())))
		{
			if (TheGlobalData->m_aiTrace)
				printf("GX_SUPPLY_ELSEWHERE %u %d %.0f %.0f %.0f %.0f\n", now, scan.me, plan->getLocation()->x, plan->getLocation()->y,
				       other->getPosition()->x, other->getPosition()->y);
			plan->setNumRebuilds(0);
			queueNextSupplyCenter();
			m_supplyUnsafeSince = 0;
			plan = plannedOutside(m_player, m_baseCenter, homeRadius);
		}
	}

	// The site: the planned supply center, else the newest one without a defense.
	const Object *undefended = nullptr;
	for (const Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || !o->isKindOf(KINDOF_FS_SUPPLY_CENTER) || o->isEffectivelyDead() ||
		    wingDist(*o->getPosition(), m_baseCenter) <= sqr(homeRadius))
			continue;
		if (defenseBeside(m_player, *o->getPosition()))
			m_lostBuilders.forget(o->getPosition()->x, o->getPosition()->y);
		else if (!undefended || o->getID() > undefended->getID())
			undefended = o;
	}
	SupplyGuard &guard = m_supplyGuard;
	// Janis: where a builder died at work, the army goes before the next one, and stays until the building stands.
	const Object *unfinished = nullptr;
	const Bool needsSafeWay = TheGameLogic->followsAIRules(AI_RULES_BUILDERS_NEED_SAFE_WAY);
	for (const Object *o = needsSafeWay ? TheGameLogic->getFirstObject() : nullptr; o && !unfinished; o = o->getNextObject())
		if (o->getControllingPlayer() == m_player && o->isKindOf(KINDOF_STRUCTURE) && !o->isEffectivelyDead() &&
		    o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) && wingDist(*o->getPosition(), m_baseCenter) > sqr(homeRadius) &&
		    getsNextBuilder(o) && (guard.building == o->getID() || m_lostBuilders.isNear(o->getPosition()->x, o->getPosition()->y, now)))
			unfinished = o;
	guard.building = unfinished ? unfinished->getID() : INVALID_ID;
	BuildListInfo *blockedPlan = nullptr;
	for (BuildListInfo *info = needsSafeWay ? m_player->getBuildList() : nullptr; info && !blockedPlan; info = info->getNext())
		if (info->isPriorityBuild() && info->isBuildable() && info->getObjectID() == INVALID_ID &&
		    wingDist(*info->getLocation(), m_baseCenter) > sqr(homeRadius) && m_lostBuilders.isNear(info->getLocation()->x, info->getLocation()->y, now))
			blockedPlan = info;
	const Coord3D *site = unfinished ? unfinished->getPosition() : plan ? plan->getLocation() : blockedPlan ? blockedPlan->getLocation() : undefended ? undefended->getPosition() : nullptr;
	Int alive = 0, worth = 0;
	Coord3D middle = {};
	for (Int i = 0; i < guard.count; ++i)
	{
		const Object *unit = TheGameLogic->findObjectByID(guard.members[i]);
		if (!unit || unit->isEffectivelyDead() || unit->isContained() || unit->getControllingPlayer() != m_player || healthShare(unit) < 0.35f)
			continue;
		guard.members[alive++] = unit->getID();
		worth += unit->getTemplate()->calcCostToBuild(m_player);
		middle.x += unit->getPosition()->x;
		middle.y += unit->getPosition()->y;
	}
	guard.count = alive;
	if (!site)
	{
		guard = SupplyGuard();
		return;
	}
	if (wingDist(guard.site, *site) > sqr(300.0f))
	{
		guard.site = *site;
		guard.centerSince = 0;
	}
	guard.centerSince = plan || unfinished || blockedPlan ? 0 : guard.centerSince ? guard.centerSince : now;
	// A minute and a half beside a supply center is enough: its defense may never come.
	if (guard.centerSince && now > guard.centerSince + 90 * second)
	{
		guard.count = 0;
		return;
	}
	Coord3D spot = *site;
	const AILostBuilders::Loss *loss = m_lostBuilders.find(site->x, site->y, now);
	Coord3D blocked;
	const Bool isWayBlocked = needsSafeWay && findEnemyOnTheWay(m_baseCenter, *site, &blocked);
	if (isWayBlocked)
		spot = blocked;
	else if (loss && needsSafeWay)
	{
		spot.x = loss->diedX;
		spot.y = loss->diedY;
	}
	spot.z = TheTerrainLogic->getGroundHeight(spot.x, spot.y);
	if (alive)
	{
		middle.x /= alive;
		middle.y /= alive;
		Real ours = 0.0f, theirs = 0.0f;
		localGroundPower(m_player, middle, 450.0f, &ours, &theirs);
		const Bool outmatched = theirs > 1.6f * ours;
		for (Int i = 0; i < alive; ++i)
		{
			Object *unit = TheGameLogic->findObjectByID(guard.members[i]);
			AIUpdateInterface *ai = unit->getAI();
			if (outmatched)
				ai->aiMoveToPosition(&m_baseCenter, CMD_FROM_AI);
			else if (ai->isIdle() && wingDist(*unit->getPosition(), spot) > sqr(250.0f))
				ai->aiAttackMoveToPosition(&spot, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
		}
		if (outmatched)
		{
			if (TheGlobalData->m_aiTrace)
				printf("GX_SUPPLY_GUARD_BACK %u %d %d %.0f %.0f\n", now, scan.me, alive, ours, theirs);
			guard.count = 0;
			m_supplyGuardWait = now + 40 * second;
			return;
		}
	}

	Int enemies = armedValueNear(*site, SITE_RANGE, FALSE);
	if (isWayBlocked || (loss && loss->onTheWay && needsSafeWay))
		enemies = max(enemies, armedValueNear(spot, SITE_RANGE, FALSE));
	const Bool dangerous = enemies > 0 || loss;
	// Once we know the enemy, the guard is as large as it takes.
	const Int wanted = max(dangerous && !(needsSafeWay && enemies > 0) ? GUARD_WORTH_AFTER_LOSS : GUARD_WORTH, 3 * enemies / 2);
	if (worth >= wanted || scan.defendingHome || now < m_supplyGuardWait || (isRushAI() && now < 300 * second && !rushIsStalled(m_player)))
		return;
	Object *pick[8];
	Real pickFar[8];
	Int picks = 0;
	const Int room = Int(ARRAY_SIZE(guard.members)) - alive;
	for (Object *unit = TheGameLogic->getFirstObject(); unit && room > 0; unit = unit->getNextObject())
	{
		// A Humvee waiting for its crew does not follow our orders.
		if (unit->getControllingPlayer() != m_player || unit->isEffectivelyDead() || unit->isContained() || unit->isKindOf(KINDOF_STRUCTURE) ||
		    unit->isKindOf(KINDOF_AIRCRAFT) || unit->isKindOf(KINDOF_DOZER) || unit->isKindOf(KINDOF_HARVESTER) || unit->isKindOf(KINDOF_DRONE) ||
		    !unit->isKindOf(KINDOF_CAN_ATTACK) || !unit->getAI() || !unit->getAI()->isIdle() || unit->getAI()->isSteered() || maverickIsBound(unit) ||
		    maverickInTeamArray(unit->getTeam(), scan.assemblingTeams, scan.numAssembling) || maverickIsPureAASupport(unit) ||
		    maverickIsLongRangeSiege(unit) || maverickGroundReach(unit) <= 0.0f || healthShare(unit) < 0.7f)
			continue;
		const ObjectID id = unit->getID();
		if (id == m_capturerID || id == m_hijackerID || id == m_scoutID[0] || id == m_scoutID[1] || isOnOwnJob(id) || isOilCapturer(id) ||
		    activeCaptureTarget(unit) != INVALID_ID || wingGuardAssigned(id) || reservedTechnicalSafety(id))
			continue;
		// Soldiers on foot take twice as long.
		const Real away = wingDist(*unit->getPosition(), *site) * (unit->isKindOf(KINDOF_INFANTRY) ? 4.0f : 1.0f);
		Int slot = picks < room ? picks++ : -1;
		for (Int k = 0; slot < 0 && k < picks; ++k)
			if (pickFar[k] > away && (slot < 0 || pickFar[k] > pickFar[slot]))
				slot = k;
		if (slot < 0)
			continue;
		pick[slot] = unit;
		pickFar[slot] = away;
	}
	Int available = worth;
	for (Int i = 0; i < picks; ++i)
		available += pick[i]->getTemplate()->calcCostToBuild(m_player);
	// Too few would only die one after the other.
	if (!picks || available < (dangerous ? wanted : GUARD_WORTH_LEAST))
		return;
	while (picks > 0 && worth < wanted)
	{
		Int nearest = 0;
		for (Int k = 1; k < picks; ++k)
			if (pickFar[k] < pickFar[nearest])
				nearest = k;
		Object *unit = pick[nearest];
		pick[nearest] = pick[--picks];
		pickFar[nearest] = pickFar[picks];
		// Out of its EA team, so the team's script does not call it back.
		if (unit->getTeam() != m_player->getDefaultTeam())
			unit->setTeam(m_player->getDefaultTeam());
		unit->getAI()->aiAttackMoveToPosition(&spot, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
		guard.members[guard.count++] = unit->getID();
		worth += unit->getTemplate()->calcCostToBuild(m_player);
	}
	m_strategy = "Securing supplies";
	if (TheGlobalData->m_aiTrace)
		printf("GX_SUPPLY_GUARD %u %d %d %d %d %d %.0f %.0f\n", now, scan.me, guard.count, worth, enemies, int(dangerous), site->x, site->y);
}
