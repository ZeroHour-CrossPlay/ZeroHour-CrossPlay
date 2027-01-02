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


// AIPlayerWorkerDefense.cpp ///////////////////////////////////////////////////////////////////////
// Enemy fighters closing on our workers and supply trucks are met before they fire.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"
#include "GameLogic/PartitionManager.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/DozerAIUpdate.h"

using namespace MaverickAI;

// GeneralsX @feature ClaudeCode 26/12/2026 Janis: every second each of our workers looks for enemy fighters in sight
// within their reach and 250 more; each is handed to defendBuildings as if it had hit the worker, which sends the
// nearest home units and those within 1500 against it (anti-air ones against aircraft). Where our fighters there
// are weaker than the enemy's, the worker also moves out of the way: home when it was out of the base and the threat
// is farther from home, else 500 away from it. A Chinook counts too, against what can shoot aircraft; fast and
// sturdy, it only leaves below 60% health. A worker goes back to work once the threats it left are dead (Janis:
// earlier is too risky); if they are alive but gone for 45 s and nothing outweighs us at its spot, it goes back too.
void AIPlayer::protectWorkers()
{
	if (!isMaverickAI())
		return;
	const Int me = m_player->getPlayerIndex();
	const UnsignedInt now = TheGameLogic->getFrame();
	for (Object *worker = TheGameLogic->getFirstObject(); worker; worker = worker->getNextObject())
	{
		if (worker->getControllingPlayer() != m_player || worker->isEffectivelyDead() || worker->isContained() ||
		    !(worker->isKindOf(KINDOF_HARVESTER) || worker->isKindOf(KINDOF_DOZER)) || worker->isKindOf(KINDOF_STRUCTURE))
			continue;
		ObjectIterator *iter = ThePartitionManager->iterateObjectsInRange(worker, 700.0f, FROM_BOUNDINGSPHERE_2D, nullptr, ITER_SORTED_NEAR_TO_FAR);
		MemoryPoolObjectHolder holder(iter);
		Int found = 0;
		const Object *groundThreat = nullptr;
		Bool hunted = FALSE;	// a tunnel or soldiers beside them did not stop one Technical from shooting nine workers
		const Bool flying = worker->isKindOf(KINDOF_AIRCRAFT);
		ObjectID threats[3] = { INVALID_ID, INVALID_ID, INVALID_ID };
		for (Object *enemy = iter->first(); enemy && found < 3; enemy = iter->next())
		{
			if (enemy->isEffectivelyDead() || enemy->isKindOf(KINDOF_STRUCTURE) || enemy->isKindOf(KINDOF_PROJECTILE) ||
			    enemy->isKindOf(KINDOF_MINE) || enemy->isKindOf(KINDOF_DOZER) || enemy->isKindOf(KINDOF_HARVESTER) ||
			    !enemy->isKindOf(KINDOF_CAN_ATTACK) || enemy->isKindOf(KINDOF_IGNORED_IN_GUI) ||
			    m_player->getRelationship(enemy->getTeam()) != ENEMIES || !maverickKnowsAbout(enemy, me) ||
			    TheGameLogic->isNoRushProtected(enemy, m_player))
				continue;
			const Real reach = flying ? (maverickTemplateCanAttackAir(enemy->getTemplate()) ? maverickAttackRange(enemy) : 0.0f)
			                          : maverickGroundReach(enemy);
			if (reach <= 0.0f || wingDist(*enemy->getPosition(), *worker->getPosition()) > sqr(reach + 250.0f))
				continue;
			rememberHit(worker, enemy->getID());
			if (!groundThreat && (flying || !enemy->isKindOf(KINDOF_AIRCRAFT)))
				groundThreat = enemy;
			const Object *victim = enemy->getAI() ? enemy->getAI()->getCurrentVictim() : nullptr;
			hunted = hunted || (TheGameLogic->followsAIRules(AI_RULES_SAFE_SUPPLIES) && !flying && victim &&
			    victim->getControllingPlayer() == m_player && (victim->isKindOf(KINDOF_HARVESTER) || victim->isKindOf(KINDOF_DOZER)));
			threats[found] = enemy->getID();
			++found;
			if (TheGlobalData->m_aiTrace && now % (5u * LOGICFRAMES_PER_SECOND) == 0)
				printf("GX_WORKER_THREAT %u %d %d %s %d %s\n", now, me, int(worker->getID()), worker->getTemplate()->getName().str(),
				       int(enemy->getID()), enemy->getTemplate()->getName().str());
		}
		AIUpdateInterface *ai = worker->getAI();
		std::map<ObjectID, WorkerAway>::iterator away = m_workersAway.find(worker->getID());
		if (!groundThreat || !ai)
		{
			if (away == m_workersAway.end())
				continue;
			Bool threatsDead = TRUE;
			for (Int t = 0; t < 3 && threatsDead; ++t)
			{
				const Object *threat = TheGameLogic->findObjectByID(away->second.threats[t]);
				threatsDead = !threat || threat->isEffectivelyDead() || m_player->getRelationship(threat->getTeam()) != ENEMIES;
			}
			Real oursThere = 0.0f, theirsThere = 0.0f;
			localGroundPower(m_player, away->second.spot, 600.0f, &oursThere, &theirsThere);
			if (threatsDead || (now - away->second.threatened >= 45u * LOGICFRAMES_PER_SECOND && theirsThere <= oursThere))
			{
				m_workersAway.erase(away);
				if (ai && ai->getSupplyTruckAIInterface())
				{
					{
						AIRecord::Act act(AIRecord::DID_WANTING_STATE, worker, Bool(TRUE));
						ai->getSupplyTruckAIInterface()->setForceWantingState(TRUE);
					}
					ai->aiIdle(CMD_FROM_AI);
				}
			}
			continue;
		}
		Real ours = 0.0f, theirs = 0.0f;
		localGroundPower(m_player, *worker->getPosition(), 450.0f, &ours, &theirs);
		if (away != m_workersAway.end())
		{
			away->second.threatened = now;
			for (Int t = 0; t < found; ++t)
			{
				Bool known = FALSE;
				for (Int k = 0; k < 3 && !known; ++k)
					known = away->second.threats[k] == threats[t];
				for (Int k = 0; k < 3 && !known; ++k)
				{
					const Object *old = TheGameLogic->findObjectByID(away->second.threats[k]);
					if (!old || old->isEffectivelyDead())
					{
						away->second.threats[k] = threats[t];
						known = TRUE;
					}
				}
			}
			// One on its way back to work is not out of danger.
			if (ai->isMoving() && !(ai->getAIStateType() == AI_DOCK && TheGameLogic->followsAIRules(AI_RULES_SAFE_SUPPLIES)))
				continue;
		}
		else if (!hunted && (ours >= theirs || (flying && worker->getBodyModule() &&
		         worker->getBodyModule()->getHealth() >= 0.6f * worker->getBodyModule()->getMaxHealth())))
			continue;
		const Coord3D &at = *worker->getPosition();
		const Coord3D &from = *groundThreat->getPosition();
		Coord3D dest;
		const Bool sheltered = !flying && TheGameLogic->followsAIRules(AI_RULES_BUILDERS_NEED_SAFE_WAY) && findShelter(worker, groundThreat, &dest);
		if (!sheltered && (flying || (wingDist(from, m_baseCenter) > wingDist(at, m_baseCenter) && wingDist(at, m_baseCenter) > sqr(m_baseRadius))))
			dest = m_baseCenter;
		else if (!sheltered)
		{
			const Real dx = at.x - from.x, dy = at.y - from.y;
			const Real len = max(1.0f, sqrtf(dx * dx + dy * dy));
			dest = at;
			dest.x += dx / len * 500.0f;
			dest.y += dy / len * 500.0f;
		}
		Region3D extent;
		TheTerrainLogic->getExtent(&extent);
		dest.x = clamp(extent.lo.x + 60.0f, dest.x, extent.hi.x - 60.0f);
		dest.y = clamp(extent.lo.y + 60.0f, dest.y, extent.hi.y - 60.0f);
		dest.z = TheTerrainLogic->getGroundHeight(dest.x, dest.y);
		// Out of the dock first: a move during one lasts 20 seconds, then it walks back.
		if (ai->getAIStateType() == AI_DOCK && TheGameLogic->followsAIRules(AI_RULES_SAFE_SUPPLIES))
			ai->aiIdle(CMD_FROM_AI);
		ai->aiMoveToPosition(&dest, CMD_FROM_AI);
		if (away == m_workersAway.end())
		{
			WorkerAway w = { now, at, { threats[0], threats[1], threats[2] } };
			m_workersAway[worker->getID()] = w;
		}
		else
			away->second.threatened = now;
		if (TheGlobalData->m_aiTrace)
			printf("GX_WORKER_AWAY %u %d %d %s %d %s %.0f %.0f%s\n", now, me, int(worker->getID()), worker->getTemplate()->getName().str(),
			       int(groundThreat->getID()), groundThreat->getTemplate()->getName().str(), ours, theirs, sheltered ? " shelter" : "");
	}
	for (std::map<ObjectID, WorkerAway>::iterator it = m_workersAway.begin(); it != m_workersAway.end();)
		if (!TheGameLogic->findObjectByID(it->first))
			m_workersAway.erase(it++);
		else
			++it;
}

// @bugfix TigerWare 31/12/2026 Janis: the AI ordered fleeing workers back to a supply center under attack and trained
// more there, one after the other: a GLA player lost 14 in a minute.
Bool AIPlayer::isDeadlyForWorkers(const Coord3D &pos) const
{
	if (!TheGameLogic->followsAIRules(AI_RULES_SAFE_SUPPLIES) || !isMaverickAI() || TheGameLogic->isInSinglePlayerGame())
		return FALSE;
	if (TheGameLogic->followsAIRules(AI_RULES_NO_WORKERS_UNDER_FIRE))
		for (const std::pair<const ObjectID, WorkerAway> &away : m_workersAway)
			if (wingDist(away.second.spot, pos) < sqr(600.0f))
				return TRUE;
	Real ours = 0.0f, theirs = 0.0f;
	localGroundPower(m_player, pos, 600.0f, &ours, &theirs);
	return theirs > ours;
}

// The nearest of our armed units and defenses that the worker reaches before the enemy, and that are stronger.
Bool AIPlayer::findShelter(const Object *worker, const Object *threat, Coord3D *at) const
{
	const Coord3D &from = *worker->getPosition();
	const Real threatValue = Real(threat->getTemplate()->calcCostToBuild(threat->getControllingPlayer()));
	Real nearest = sqr(2000.0f);
	for (const Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || o->isEffectivelyDead() || o->isContained() || !o->isKindOf(KINDOF_CAN_ATTACK) ||
		    o->isKindOf(KINDOF_AIRCRAFT) || o->isKindOf(KINDOF_PROJECTILE) || o->isKindOf(KINDOF_DOZER) || o->isKindOf(KINDOF_HARVESTER) ||
		    o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) || maverickGroundReach(o) <= 0.0f)
			continue;
		const Coord3D &place = *o->getPosition();
		const Real distance = wingDist(place, from);
		// Beside it already, and still hunted: it does not help.
		if (distance >= nearest || distance < sqr(250.0f) || wingDist(place, *threat->getPosition()) <= distance)
			continue;
		Real ours = 0.0f, theirs = 0.0f;
		localGroundPower(m_player, place, 450.0f, &ours, &theirs);
		if (ours < 1.5f * max(theirs, threatValue))
			continue;
		nearest = distance;
		*at = place;
	}
	return nearest < sqr(2000.0f);
}

Bool AIPlayer::isFleeing(const Object *worker) const
{
	return TheGameLogic->followsAIRules(AI_RULES_SAFE_SUPPLIES) && m_workersAway.count(worker->getID()) > 0;
}

// Known enemies that can shoot at the straight way outside our base, where our fighters are weaker.
Bool AIPlayer::findEnemyOnTheWay(const Coord3D &from, const Coord3D &to, Coord3D *at) const
{
	const Real dx = to.x - from.x, dy = to.y - from.y, length2 = dx * dx + dy * dy;
	const Real home = sqr(max(m_baseRadius, 400.0f));
	Real nearest = 2.0f;
	for (const Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->isEffectivelyDead() || o->isContained() || o->isKindOf(KINDOF_AIRCRAFT) || o->isKindOf(KINDOF_PROJECTILE) ||
		    m_player->getRelationship(o->getTeam()) != ENEMIES || !maverickKnowsAbout(o, m_player->getPlayerIndex()))
			continue;
		const Coord3D &enemy = *o->getPosition();
		const Real along = length2 > 0.0f ? clamp(0.0f, ((enemy.x - from.x) * dx + (enemy.y - from.y) * dy) / length2, 1.0f) : 0.0f;
		Coord3D point = { from.x + along * dx, from.y + along * dy, 0.0f };
		if (along >= nearest || wingDist(point, m_baseCenter) < home)
			continue;
		// Soldiers inside a building shoot too.
		const Real reach = o->isKindOf(KINDOF_STRUCTURE) ? max(maverickGroundReach(o), maverickThreatReach(o, point)) : maverickGroundReach(o);
		if (reach <= 0.0f || wingDist(enemy, point) > sqr(reach + 50.0f))
			continue;
		Real ours = 0.0f, theirs = 0.0f;
		localGroundPower(m_player, point, 450.0f, &ours, &theirs);
		theirs = max(theirs, Real(o->getTemplate()->calcCostToBuild(o->getControllingPlayer())));
		if (ours > 0.0f && ours >= 1.5f * theirs)
			continue;
		if (!at)
			return TRUE;
		nearest = along;
		*at = point;
	}
	return nearest <= 1.0f;
}

Bool AIPlayer::isBuildersWayBlocked(const Object *builder, const Coord3D &site, Coord3D *at) const
{
	return TheGameLogic->followsAIRules(AI_RULES_BUILDERS_NEED_SAFE_WAY) && isMaverickAI() && !TheGameLogic->isInSinglePlayerGame() &&
	    m_baseCenterSet && wingDist(site, m_baseCenter) > sqr(expansionDistance()) &&
	    wingDist(*builder->getPosition(), site) > sqr(200.0f) && findEnemyOnTheWay(*builder->getPosition(), site, at);
}

// Our army holds the place, or the enemy left it: we see that, or know of none there for five minutes.
Bool AIPlayer::isLossOver(const AILostBuilders::Loss &loss, UnsignedInt forgetSeconds) const
{
	Coord3D at = { loss.diedX, loss.diedY, 0.0f };
	at.z = TheTerrainLogic->getGroundHeight(at.x, at.y);
	// As watched on the way, or a building is ordered and cancelled in turns.
	if (findEnemyOnTheWay(at, at))
		return FALSE;
	Bool over = armyHolds(at);
	if (!over)
	{
		const Object *killer = TheGameLogic->findObjectByID(loss.killer);
		const Bool stillThere = killer && !killer->isEffectivelyDead() && !killer->isKindOf(KINDOF_AIRCRAFT) &&
		    m_player->getRelationship(killer->getTeam()) == ENEMIES && maverickKnowsAbout(killer, m_player->getPlayerIndex()) &&
		    wingDist(*killer->getPosition(), at) < sqr(max(600.0f, maverickGroundReach(killer)));
		over = !stillThere && (ThePartitionManager->getShroudStatusForPlayer(m_player->getPlayerIndex(), &at) == CELLSHROUD_CLEAR ||
		    TheGameLogic->getFrame() >= loss.since + forgetSeconds * LOGICFRAMES_PER_SECOND) &&
		    armedValueNear(at, 600.0f, FALSE) == 0;
	}
	if (over && TheGlobalData->m_aiTrace)
		printf("GX_BUILDER_SAFE %u %d %.0f %.0f\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), loss.diedX, loss.diedY);
	return over;
}

// Remembers where our builders were going when they died, see AILostBuilders.
void AIPlayer::watchBuilders()
{
	if (!TheGameLogic->followsAIRules(AI_RULES_SAFE_SUPPLIES) || !m_baseCenterSet)
		return;
	const UnsignedInt now = TheGameLogic->getFrame();
	for (BuilderTrip &trip : m_builderTrips)
	{
		const Object *builder = trip.builder != INVALID_ID ? TheGameLogic->findObjectByID(trip.builder) : nullptr;
		if (trip.builder == INVALID_ID || (builder && !builder->isEffectivelyDead()))
			continue;
		const Coord3D &diedAt = TheGameLogic->followsAIRules(AI_RULES_REMEMBER_LOST_BUILDERS) ? trip.at : trip.site;
		m_lostBuilders.add(trip.site.x, trip.site.y, diedAt.x, diedAt.y, now, TheGameLogic->followsAIRules(AI_RULES_BUILDERS_NEED_SAFE_WAY), trip.attacker);
		if (TheGlobalData->m_aiTrace)
			printf("GX_BUILDER_LOST %u %d %d %.0f %.0f at %.0f %.0f\n", now, m_player->getPlayerIndex(), int(trip.builder), trip.site.x, trip.site.y, trip.at.x, trip.at.y);
		trip.builder = INVALID_ID;
	}
	m_lostBuilders.forgetWhere([this](const AILostBuilders::Loss &loss) { return isLossOver(loss); });
	const Real base = sqr(expansionDistance());
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || !o->isKindOf(KINDOF_DOZER) || o->isEffectivelyDead() || !o->getAI())
			continue;
		// A GLA worker fetching supplies is no builder.
		DozerAIInterface *dozer = o->getAI()->getDozerAIInterface();
		if (o->isKindOf(KINDOF_HARVESTER) && (!dozer || !dozer->isAnyTaskPending()))
			continue;
		BuilderTrip *trip = nullptr;
		for (BuilderTrip &t : m_builderTrips)
			if (t.builder == o->getID() || (t.builder == INVALID_ID && !trip))
				trip = &t;
		if (!trip)
			continue;
		const Bool known = trip->builder == o->getID();
		// The danger is where it had to flee, not where it flees to.
		if (TheGameLogic->followsAIRules(AI_RULES_BUILDERS_NEED_SAFE_WAY) && isFleeing(o) && wingDist(*o->getPosition(), m_baseCenter) > base)
		{
			if (!known)
				*trip = { o->getID(), *o->getPosition(), *o->getPosition() };
			continue;
		}
		trip->at = *o->getPosition();
		const Coord3D *goal = o->getAI()->isMoving() ? o->getAI()->getGoalPosition() : nullptr;
		if (goal && o->getID() == m_expansionWalker && isBuildersWayBlocked(o, *goal))
		{
			m_expansionWalker = INVALID_ID;
			trip->builder = INVALID_ID;
			pullBack(o, m_baseCenter);
			continue;
		}
		if (goal && wingDist(*goal, m_baseCenter) > base)
		{
			if (TheGlobalData->m_aiTrace && !(known && wingDist(trip->site, *goal) < 1.0f))
				printf("GX_BUILDER_TRIP %u %d %d %.0f %.0f %s\n", now, m_player->getPlayerIndex(), int(o->getID()), goal->x, goal->y,
				       isFleeing(o) ? "fleeing" : dozer && dozer->isAnyTaskPending() ? "building" : "walking");
			if (!known)
				trip->attacker = INVALID_ID;
			trip->builder = o->getID();
			trip->site = *goal;
		}
		else if (known && (goal || (wingDist(*o->getPosition(), m_baseCenter) <= base)))
			trip->builder = INVALID_ID;	// back home
	}
}
