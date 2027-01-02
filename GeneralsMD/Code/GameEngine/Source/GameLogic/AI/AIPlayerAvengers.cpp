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

// AIPlayerAvengers.cpp ////////////////////////////////////////////////////////////////////////////
// GeneralsX @feature TigerWare 01/01/2027 Janis: as online winners do, Maverick buys Avengers for the enemy aircraft it
// has seen and keeps most of them with the army. They drive among the tanks, which are as slow. Humvees are twice as
// fast: the Avengers follow them, and the Humvees close up when aircraft come (avengerCover).
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"
#include <algorithm>

using namespace MaverickAI;

namespace
{
const Real BEHIND_HUMVEES = 130.0f;
const Real AMONG_TANKS = 40.0f;
const Real SIDE_BY_SIDE = 55.0f;
const Real AIRCRAFT_COMING = 800.0f;
const Real HUMVEES_CLOSE_UP = 700.0f;
const Real LONG_WAY = 900.0f;

Bool isAvenger(const ThingTemplate *unit)
{
	return unit->isKindOf(KINDOF_VEHICLE) && unit->getName().endsWith("TankAvenger");
}

// A script team with ground attackers moves together already.
Bool movesWithItsTeam(Object *unit, const Player *player)
{
	Team *team = unit->getTeam();
	if (!team || team == player->getDefaultTeam())
		return FALSE;
	for (DLINK_ITERATOR<Object> it = team->iterate_TeamMemberList(); !it.done(); it.advance())
		if (!it.cur()->isEffectivelyDead() && !maverickIsPureAASupport(it.cur()))
			return TRUE;
	return FALSE;
}
}

// Armed enemy aircraft seen in the last five minutes.
Int AIPlayer::enemyAircraft(Bool *airForce) const
{
	Int count = 0;
	for (const ArmySighting &s : m_sightings)
	{
		if (s.id == INVALID_ID || !(s.kinds & SEEN_AIRCRAFT))
			continue;
		++count;
		const Player *owner = ThePlayerList->getNthPlayer(s.owner);
		if (airForce && owner && owner->getSide() == "AmericaAirForceGeneral")
			*airForce = TRUE;
	}
	return count;
}

Int AIPlayer::avengersWanted() const
{
	Bool airForce = FALSE;
	const Int aircraft = enemyAircraft(&airForce);
	if (!aircraft)
		return 0;
	return (aircraft < 4 ? 1 : aircraft < 9 ? 2 : aircraft < 17 ? 4 : 6) + (airForce ? 1 : 0);
}

// The unit in the middle of the biggest part of our army away from home, rather one near 'front'; null when it is at home.
Object *AIPlayer::armyAwayFromHome(const Coord3D &front) const
{
	std::vector<MaverickCombatAllyInfo> army;
	maverickBuildCombatAllies(m_player, army);
	const Real homeSqr = sqr(1.5f * m_baseRadius);
	Object *group = nullptr;
	Real best = 0.0f;
	for (const MaverickCombatAllyInfo &unit : army)
	{
		const Coord3D &at = *unit.obj->getPosition();
		if (!unit.canAttack || unit.neighbors350 < 2 || wingDist(at, m_baseCenter) <= homeSqr)
			continue;
		const Real score = Real(unit.neighbors350) / (1.0f + WWMath::Sqrtf(wingDist(at, front)) / 1500.0f);
		if (score > best)
		{
			best = score;
			group = unit.obj;
		}
	}
	return group;
}

// The tank in the middle of ours around a point; FALSE with fewer than two. Transports are the fast Humvees.
Bool AIPlayer::tanksAround(const Coord3D &at, Real range, Coord3D *middle) const
{
	std::vector<Coord3D> tanks;
	Coord3D sum = {};
	for (const Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || o->isEffectivelyDead() || o->isContained() || !o->isKindOf(KINDOF_VEHICLE) ||
		    !o->isKindOf(KINDOF_CAN_ATTACK) || o->isKindOf(KINDOF_TRANSPORT) || o->isKindOf(KINDOF_AIRCRAFT) || o->isKindOf(KINDOF_DRONE) ||
		    o->isKindOf(KINDOF_DOZER) || isAvenger(o->getTemplate()) || wingDist(*o->getPosition(), at) > sqr(range))
			continue;
		tanks.push_back(*o->getPosition());
		sum.x += o->getPosition()->x;
		sum.y += o->getPosition()->y;
	}
	if (tanks.size() < 2)
		return FALSE;
	sum.x /= Real(tanks.size());
	sum.y /= Real(tanks.size());
	*middle = *std::min_element(tanks.begin(), tanks.end(), [&sum](const Coord3D &a, const Coord3D &b) { return wingDist(a, sum) < wingDist(b, sum); });
	return TRUE;
}

// The nearest armed enemy aircraft in the air that we see.
const Object *AIPlayer::aircraftNear(const Coord3D &at, Real range) const
{
	const Object *nearest = nullptr;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		if (o->isKindOf(KINDOF_AIRCRAFT) && o->isKindOf(KINDOF_CAN_ATTACK) && !o->isEffectivelyDead() && o->isAirborneTarget() &&
		    m_player->getRelationship(o->getTeam()) == ENEMIES && maverickKnowsAbout(o, m_player->getPlayerIndex()) &&
		    wingDist(*o->getPosition(), at) < (nearest ? wingDist(*nearest->getPosition(), at) : sqr(range)))
			nearest = o;
	return nearest;
}

// The Avenger a fast vehicle closes up to while enemy aircraft are near; FALSE when it is there, or none is in reach.
Bool AIPlayer::avengerCover(const Coord3D &from, Coord3D *to) const
{
	Real nearest = sqr(HUMVEES_CLOSE_UP);
	for (const Coord3D &avenger : m_avengerCover)
		if (wingDist(avenger, from) < nearest)
		{
			nearest = wingDist(avenger, from);
			*to = avenger;
		}
	return nearest < sqr(HUMVEES_CLOSE_UP) && nearest > sqr(150.0f);
}

void AIPlayer::doAvengers()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	const Int me = m_player->getPlayerIndex();
	if (!TheGameLogic->followsAIRules(AI_RULES_AVENGERS_WITH_ARMY) || !isMaverickAI() ||
	    (isRushAI() && !TheGameLogic->followsAIRules(AI_RULES_AVENGERS_GUARD_BASE)) || !m_baseCenterSet ||
	    TheGameLogic->isInSinglePlayerGame() || !m_player->getSide().startsWith("America") || (now + 13 * me) % LOGICFRAMES_PER_SECOND != 0)
		return;
	m_avengerCover.clear();
	std::vector<Object *> avengers;
	const ThingTemplate *type = nullptr;
	Int owned = 0;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || o->isEffectivelyDead() || !isAvenger(o->getTemplate()))
			continue;
		++owned;
		if (!o->getAI() || o->isContained() || maverickHealthShare(o) < 0.5f || o->getAI()->getAIStateType() == AI_DOCK || movesWithItsTeam(o, m_player))
			continue;
		avengers.push_back(o);
	}

	const Int wanted = avengersWanted();
	if (owned < wanted && (now + 13 * me) % (10 * LOGICFRAMES_PER_SECOND) == 0)
	{
		for (const ThingTemplate *t = TheThingFactory->firstTemplate(); t && !type; t = t->friend_getNextTemplate())
			if (isAvenger(t) && m_player->canBuild(t) && findFactory(t, TRUE))
				type = t;
		if (type && ownedAndQueued(m_player, type) < wanted && !waitsForFactory(type, FALSE) &&
		    spendableCash() >= UnsignedInt(type->calcCostToBuild(m_player)) && queueMaverickDefaultTeamUnit(type, FALSE) && TheGlobalData->m_aiTrace)
			printf("GX_AVENGER_BUY %u %d %d %d %d\n", now, me, owned, wanted, enemyAircraft());
	}
	if (avengers.empty() || TheGameLogic->isNoRushActive())
		return;

	// One in four stays by the defenses, the nearest to home.
	std::stable_sort(avengers.begin(), avengers.end(), [this](const Object *a, const Object *b) {
		return wingDist(*a->getPosition(), m_baseCenter) < wingDist(*b->getPosition(), m_baseCenter); });
	const Bool raided = TheGameLogic->followsAIRules(AI_RULES_AVENGERS_GUARD_BASE) && m_airRaid.when && now < m_airRaid.when + 180u * LOGICFRAMES_PER_SECOND;
	const size_t guards = raided ? (avengers.size() + 1) / 2 : avengers.size() / 4;

	const Object *group = armyAwayFromHome(*avengers.back()->getPosition());
	// At home they wait among the tanks, to set out with them.
	Coord3D middle = group ? *group->getPosition() : m_baseCenter;
	const Bool amongTanks = tanksAround(middle, group ? 450.0f : 1.5f * m_baseRadius, &middle);
	const Object *aircraft = group ? aircraftNear(middle, AIRCRAFT_COMING) : nullptr;
	Int sent = 0;
	Real away = 0.0f;
	for (size_t i = 0; i < avengers.size(); ++i)
	{
		Object *avenger = avengers[i];
		const Coord3D &at = *avenger->getPosition();
		Coord3D spot = raided ? m_airRaid.at : m_baseCenter;
		Real slack = raided ? 200.0f : 1.5f * m_baseRadius;
		if (i >= guards && (group || amongTanks))
		{
			// Towards aircraft that come, they stand in front of what those are after.
			spot = aircraft ? maverickComputeOffsetToward(middle, *aircraft->getPosition(), 100.0f) :
			    maverickComputeOffsetToward(middle, m_baseCenter, amongTanks ? AMONG_TANKS : BEHIND_HUMVEES);
			const Real dx = spot.x - middle.x, dy = spot.y - middle.y;
			const Real len = max(1.0f, WWMath::Sqrtf(dx * dx + dy * dy));
			const Real side = Real(Int((i - guards) % 3) - 1) * SIDE_BY_SIDE;
			spot.x += -dy / len * side;
			spot.y += dx / len * side;
			spot.z = TheTerrainLogic->getGroundHeight(spot.x, spot.y);
			slack = group ? 90.0f : 200.0f;
			if (group)
			{
				++sent;
				away += WWMath::Sqrtf(wingDist(at, middle));
				if (aircraft && wingDist(at, middle) < sqr(HUMVEES_CLOSE_UP))
					m_avengerCover.push_back(at);
			}
		}
		if (wingDist(at, spot) <= sqr(slack) ||
		    !TheAI->pathfinder()->clientSafeQuickDoesPathExist(avenger->getAI()->getLocomotorSet(), &at, &spot))
			continue;
		if (wingDist(at, spot) > sqr(LONG_WAY))
			routeMove(avenger, spot);
		else
			avenger->getAI()->aiMoveToPosition(&spot, CMD_FROM_AI);
	}
	if (TheGlobalData->m_aiTrace)
		printf("GX_AVENGERS %u %d owned=%d wanted=%d army=%d group=%d tanks=%d away=%.0f aircraft=%s\n", now, me, owned, wanted, sent, int(group != nullptr),
		       int(amongTanks), sent ? away / sent : 0.0f, aircraft ? aircraft->getTemplate()->getName().str() : "-");
}
