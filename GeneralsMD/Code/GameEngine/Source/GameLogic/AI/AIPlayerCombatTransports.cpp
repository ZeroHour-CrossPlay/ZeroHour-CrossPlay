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

// AIPlayerCombatTransports.cpp ////////////////////////////////////////////////////////////////
// Humvees and other wheeled transports whose passengers fire: they stay out of the enemy's reach
// while the passengers shoot, and ambulances drive with them.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"
#include "Common/ActionManager.h"
#include "GameLogic/Locomotor.h"
#include "GameLogic/Module/PhysicsUpdate.h"

using namespace MaverickAI;

struct NearbyEnemy
{
	Object *obj;
	Coord3D pos;
	Real hull;
	Real reach;		// on the ground, counting its passengers; 0 for an unarmed one
	Real speed;		// per second
	Bool avoided;	// the transport stays out of its reach
};

namespace
{
const Real ENEMY_SIGHT = 520.0f;	// how far around it a transport minds enemies
const Real CALM_GAP = 120.0f;	// farther outside every reach the usual orders apply
const Real AMBULANCE_SEARCH = 700.0f;
const Real DEPOT_SEARCH = 1200.0f;
const Real MANEUVER_LENGTH = 90.0f;
const Real GROUP_GAP = 80.0f;	// an ambulance heals within 100
const Real HURT_HEALTH = 0.85f;
const Real REPAIRED_HEALTH = 0.95f;
const Real AMBULANCE_REPAIR_HEALTH = 0.5f;
const UnsignedInt LOOK_INTERVAL = 5;	// frames
const UnsignedInt ORDER_INTERVAL = 6;	// frames: one more group order each time, 5 a second as top players manage
const Int MAX_SAVED_ORDERS = 10;
const UnsignedInt SAME_VEHICLE_INTERVAL = 15;	// frames
const Real SELECTION_RADIUS = 200.0f;
const Int DIRECTIONS = 16;
const Int LOOK_AHEAD_STEPS = 6;
const Real STEP_SECONDS = 0.2f;

Real hullOf(const Object *o) { return o->getGeometryInfo().getBoundingCircleRadius(); }

Real distance(const Coord3D &a, const Coord3D &b) { return sqrtf(wingDist(a, b)); }

Real speedPerSecond(const Object *o)
{
	const AIUpdateInterface *ai = o->isKindOf(KINDOF_STRUCTURE) ? nullptr : o->getAI();
	return ai ? ai->getCurLocomotorSpeed() * LOGICFRAMES_PER_SECOND : 0.0f;
}

Real healthShare(const Object *o)
{
	const BodyModuleInterface *body = o->getBodyModule();
	return body && body->getMaxHealth() > 0.0f ? body->getHealth() / body->getMaxHealth() : 1.0f;
}

Bool recentlyHit(const Object *o)
{
	const UnsignedInt *lastHit = o->getBodyModule()->getLastDamageTimestamp();
	return lastHit && *lastHit <= TheGameLogic->getFrame() && TheGameLogic->getFrame() - *lastHit < 5u * LOGICFRAMES_PER_SECOND;
}

Coord3D onGround(const Coord3D &from, Real direction, Real length)
{
	Coord3D at = {from.x + length * Cos(direction), from.y + length * Sin(direction), 0.0f};
	at.z = TheTerrainLogic->getGroundHeight(at.x, at.y);
	return at;
}

Bool seenGroundEnemy(const Player *player, const Object *o)
{
	return !o->isEffectivelyDead() && !o->isContained() && !o->isKindOf(KINDOF_AIRCRAFT) && !o->isKindOf(KINDOF_PROJECTILE) &&
	       (o->isKindOf(KINDOF_CAN_ATTACK) || o->isKindOf(KINDOF_STRUCTURE) || o->isKindOf(KINDOF_VEHICLE) || o->isKindOf(KINDOF_INFANTRY)) &&
	       player->getRelationship(o->getTeam()) == ENEMIES && maverickKnowsAbout(o, player->getPlayerIndex()) &&
	       (!o->testStatus(OBJECT_STATUS_STEALTHED) || o->testStatus(OBJECT_STATUS_DETECTED));
}

// Inside the playable map and not in a base No Rush still protects.
Bool mayDriveTo(const Object *vehicle, const Coord3D &to)
{
	Region3D map;
	TheTerrainLogic->getExtent(&map);
	return to.x > map.lo.x && to.x < map.hi.x && to.y > map.lo.y && to.y < map.hi.y && !TheGameLogic->keepsOutOfNoRushBase(vehicle, to);
}

// Until it is outside, another order would leave it standing in the building.
Bool isExitingOrDocking(const Object *vehicle)
{
	const auto state = vehicle->getAI()->getAIStateType();
	return state == AI_FOLLOW_EXITPRODUCTION_PATH || state == AI_DOCK;
}

Bool isWheeledCombatTransport(const Object *o)
{
	const AIUpdateInterface *ai = o->getAI();
	return o->isKindOf(KINDOF_VEHICLE) && !o->isKindOf(KINDOF_AIRCRAFT) && ai && ai->getCurLocomotor() &&
	       ai->getCurLocomotor()->getAppearance() == LOCO_WHEELS_FOUR && o->getPhysics() && !o->isContained() && !o->isDisabled() &&
	       o->getContain() && o->getContain()->isPassengerAllowedToFire();
}

// From the transport's middle to the target's hull.
Real firingRange(Object *transport, Object **gunner)
{
	Real range = 0.0f;
	const ContainedItemsList *passengers = transport->getContain()->getContainCount() > 0 ? transport->getContain()->getContainedItemsList() : nullptr;
	if (passengers)
		for (Object *passenger : *passengers)
		{
			const Weapon *w = passenger->isEffectivelyDead() ? nullptr : passenger->getWeaponInWeaponSlot(PRIMARY_WEAPON);
			if (!w || !(w->getAntiMask() & WEAPON_ANTI_GROUND) || w->getAttackRange(passenger) + hullOf(passenger) <= range)
				continue;
			range = w->getAttackRange(passenger) + hullOf(passenger);
			*gunner = passenger;
		}
	if (range > 0.0f)
		return range;
	const Weapon *own = transport->getCurrentWeapon();
	if (!own || !(own->getAntiMask() & WEAPON_ANTI_GROUND) || transport->getAI()->getWhichTurretForCurWeapon() == TURRET_INVALID)
		return 0.0f;
	*gunner = transport;
	return own->getAttackRange(transport) + hullOf(transport);
}

void fireFromTransport(Object *transport, Object *target)
{
	AIUpdateInterface *ai = transport->getAI();
	const WhichTurretType turret = ai->getWhichTurretForCurWeapon();
	if (turret != TURRET_INVALID && transport->getCurrentWeapon() && transport->getCurrentWeapon()->isWithinAttackRange(transport, target))
	{
		AIRecord::Act act(AIRecord::DID_AIM_TURRET, transport, turret, target);
		ai->setTurretTargetObject(turret, target);
	}
	if (transport->getContain()->getContainCount() == 0)
		return;
	for (Object *passenger : *transport->getContain()->getContainedItemsList())
	{
		AIUpdateInterface *gunner = passenger->getAI();
		// Those told to get out keep going.
		if (gunner && !passenger->isEffectivelyDead() && gunner->getAIStateType() != AI_EXIT && gunner->getCurrentVictim() != target && gunner->getGoalObject() != target)
			gunner->aiAttackObject(target, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
	}
}

const NearbyEnemy *chooseTarget(Object *transport, Object *gunner, Real range, const std::vector<NearbyEnemy> &enemies)
{
	const NearbyEnemy *target = nullptr;
	Real targetScore = 0.0f;
	for (const NearbyEnemy &e : enemies)
	{
		const Real gap = distance(e.pos, *transport->getPosition()) - e.hull;
		if (gap > range + 130.0f || gunner->getAbleToAttackSpecificObject(ATTACK_NEW_TARGET, e.obj, CMD_FROM_AI) < ATTACKRESULT_POSSIBLE_AFTER_MOVING)
			continue;
		const Real score = gap + (e.obj->isKindOf(KINDOF_STRUCTURE) ? 200.0f : 0.0f) + (e.reach > 0.0f ? 0.0f : 60.0f);
		if (!target || score < targetScore)
		{
			target = &e;
			targetScore = score;
		}
	}
	return target;
}

// Weighs what a transport can do next by driving it over the next moments, with the enemies closing in meanwhile.
struct ManeuverPlanner
{
	Object *transport;
	const std::vector<NearbyEnemy> &enemies;
	const NearbyEnemy *target;
	Real range;
	const Coord3D *repairSpot;
	Bool hurt;

	Real danger = 0.0f;	// of the last maneuver weighed
	Coord3D end = {};	// of the last maneuver weighed

	Real maneuverCost(Bool drives, Bool reverses, Real direction)
	{
		const Real hull = hullOf(transport), speed = speedPerSecond(transport);
		const Real forwardSpeed = transport->getPhysics()->getForwardSpeed2D() * LOGICFRAMES_PER_SECOND;
		const Real turnSpeed = max(20.0f, speed / 4.0f);	// wheels turn only while they roll, and slowly
		Real heading = transport->getOrientation();
		Real cost = 0.0f;
		danger = 0.0f;
		end = *transport->getPosition();
		for (Int i = 1; i <= LOOK_AHEAD_STEPS; ++i)
		{
			if (drives)
			{
				Real rest = STEP_SECONDS;
				if (i == 1 && (reverses ? forwardSpeed > 1.0f : forwardSpeed < -1.0f))
					rest -= 0.08f;	// brakes first
				const Real off = stdAngleDiff(direction + (reverses ? PI : 0.0f), heading);
				const Real turn = min(fabsf(off), PI * rest);
				heading += off < 0.0f ? -turn : turn;
				const Real step = (turn / PI * turnSpeed + (rest - turn / PI) * speed) * (reverses ? -1.0f : 1.0f);
				end.x += Cos(heading) * step;
				end.y += Sin(heading) * step;
			}
			for (const NearbyEnemy &e : enemies)
			{
				if (!e.avoided)
					continue;
				const Real inReach = e.reach + e.hull + hull + 3.0f - distance(e.pos, end);
				const Real closing = inReach > 0.0f ? inReach : min(0.0f, inReach + e.speed * i * STEP_SECONDS);
				if (closing >= 0.0f)
					danger += 3.0f + closing / 15.0f;
			}
			const Real outOfRange = target ? distance(target->pos, end) - target->hull - range + 3.0f : 0.0f;
			if (outOfRange > 0.0f)
				cost += (hurt ? 0.3f : 1.0f) + outOfRange / 100.0f;
		}
		if (repairSpot)
			cost += 0.02f * max(0.0f, distance(end, *repairSpot) - GROUP_GAP);
		return cost + danger;
	}

	Bool clearLine(const Coord3D &from, const Coord3D &to) const
	{
		return mayDriveTo(transport, to) && TheAI->pathfinder()->isLinePassable(transport, transport->getAI()->getLocomotorSet().getValidSurfaces(), transport->getLayer(), from, to, FALSE, FALSE);
	}

	// Costs more the fewer ways lead on from here.
	Real corneredPenalty(const Coord3D &at) const
	{
		Int open = 0;
		for (Int i = 0; i < 8 && open < 3; ++i)
		{
			const Coord3D to = onGround(at, i * PI / 4, 80.0f);
			Bool closed = FALSE;
			for (const NearbyEnemy &e : enemies)
				closed = closed || (e.reach > 0.0f && e.reach < range + 30.0f && wingDist(e.pos, to) < sqr(e.reach + e.hull + hullOf(transport)));
			if (!closed && clearLine(at, to))
				++open;
		}
		return 0.5f * (3 - open);
	}
};

// Beside the group and in nobody's reach.
Coord3D besideGroup(const Object *ambulance, const Coord3D &group, const std::vector<NearbyEnemy> &enemies)
{
	const Coord3D pos = *ambulance->getPosition();
	Coord3D best = pos;
	Real bestCost = 0.0f;
	for (Int i = -1; i < DIRECTIONS; ++i)
	{
		const Coord3D at = i < 0 ? pos : onGround(group, 2.0f * PI * i / DIRECTIONS, 60.0f);
		Real inReach = 0.0f;
		for (const NearbyEnemy &e : enemies)
			if (e.reach > 0.0f)
				inReach = max(inReach, e.reach + e.hull + hullOf(ambulance) + e.speed * LOOK_AHEAD_STEPS * STEP_SECONDS - distance(e.pos, at));
		const Real cost = 3.0f * inReach + 0.2f * distance(at, pos) + 2.0f * max(0.0f, distance(at, group) - GROUP_GAP);
		if (i >= 0 && (cost >= bestCost || !mayDriveTo(ambulance, at)))
			continue;
		best = at;
		bestCost = cost;
	}
	return best;
}
}

// Attack first, then drive on: the passengers keep firing at the target meanwhile. Without a place to go it stays where it is.
void AIPlayer::orderTransport(Object *vehicle, const Coord3D *to, Object *target, UnsignedInt until)
{
	AIUpdateInterface *ai = vehicle->getAI();
	ai->keepForPlayerOrders(until);
	const Coord3D pos = *vehicle->getPosition();
	const Coord3D *goal = ai->getGoalPosition();
	const Bool driving = ai->isMoving();
	const Coord3D way = {to ? to->x - pos.x : 0.0f, to ? to->y - pos.y : 0.0f, 0.0f};
	Bool onItsWay = !driving;
	if (to)
	{
		// About the same way, and not there soon: no new order.
		const Coord3D ahead = {goal ? goal->x - pos.x : 0.0f, goal ? goal->y - pos.y : 0.0f, 0.0f};
		const Real left = sqrtf(sqr(ahead.x) + sqr(ahead.y));
		onItsWay = driving && ai->getAIStateType() == AI_MOVE_TO && goal &&
		    (wingDist(*goal, *to) < sqr(30.0f) || (left > 45.0f && ahead.x * way.x + ahead.y * way.y > 0.9f * left * sqrtf(sqr(way.x) + sqr(way.y))));
	}
	const Weapon *own = vehicle->getCurrentWeapon();
	const Bool staysToFire = !to && target && own && own->isWithinAttackRange(vehicle, target);
	const Bool moves = target ? !staysToFire : !onItsWay;
	if (target || moves)
		m_transportOrders.push_back({vehicle, way, moves, target, nullptr, (target ? 1 : 0) + (moves ? 1 : 0)});
}

void AIPlayer::orderTransportRepairs(Object *vehicle, Object *depot, UnsignedInt until)
{
	vehicle->getAI()->keepForPlayerOrders(until);
	if (vehicle->getAI()->getAIStateType() != AI_DOCK)
		m_transportOrders.push_back({vehicle, {}, FALSE, nullptr, depot, 1});
}

// As a player does: select one vehicle and those beside it that shall do the same, then give the order once.
void AIPlayer::giveTransportOrders()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	std::vector<Bool> given(m_transportOrders.size(), FALSE);
	for (size_t i = 0; i < m_transportOrders.size(); ++i)
	{
		const TransportOrder order = m_transportOrders[i];
		auto justOrdered = [&](const Object *vehicle) {
			const auto last = m_transportOrdered.find(vehicle->getID());
			return last != m_transportOrdered.end() && now - last->second < SAME_VEHICLE_INTERVAL;
		};
		if (given[i] || order.clicks > m_transportOrdersLeft || justOrdered(order.vehicle))
			continue;
		m_transportOrdersLeft -= order.clicks;
		const Real length = sqrtf(sqr(order.way.x) + sqr(order.way.y));
		Int selected = 0;
		for (size_t j = i; j < m_transportOrders.size(); ++j)
		{
			const TransportOrder &other = m_transportOrders[j];
			const Real otherLength = sqrtf(sqr(other.way.x) + sqr(other.way.y));
			const Real along = other.way.x * order.way.x + other.way.y * order.way.y;
			if (given[j] || justOrdered(other.vehicle) || other.moves != order.moves || other.target != order.target || other.depot != order.depot ||
			    (length > 0.0f) != (otherLength > 0.0f) || along < 0.7f * length * otherLength ||
			    wingDist(*other.vehicle->getPosition(), *order.vehicle->getPosition()) > sqr(SELECTION_RADIUS))
				continue;
			given[j] = TRUE;
			++selected;
			m_transportOrdered[other.vehicle->getID()] = now;
			AIUpdateInterface *ai = other.vehicle->getAI();
			Coord3D to = *other.vehicle->getPosition();
			to.x += order.way.x;
			to.y += order.way.y;
			to.z = TheTerrainLogic->getGroundHeight(to.x, to.y);
			if (order.depot)
				ai->aiGetRepaired(order.depot, CMD_FROM_PLAYER);
			if (order.target)
				ai->aiAttackObject(order.target, NO_MAX_SHOTS_LIMIT, CMD_FROM_PLAYER);
			if (order.moves && (j == i || mayDriveTo(other.vehicle, to)))
				ai->aiMoveToPosition(&to, CMD_FROM_PLAYER);
		}
		if (TheGlobalData->m_aiTrace)
			printf("GX_TRANSPORT_ORDER %u %d %d %d %s%s\n", now, m_player->getPlayerIndex(), int(order.vehicle->getID()), selected,
			       order.depot ? "repair" : order.target ? "attack" : "", !order.moves ? "" : length > 0.0f ? "+move" : "+stay");
	}
	m_transportOrders.clear();
}

// See AI_RULES_COMBAT_TRANSPORTS and AI_RULES_FIELD_REPAIRS.
void AIPlayer::doCombatTransports()
{
	const Bool playerOrders = TheGameLogic->followsAIRules(AI_RULES_HUMVEES_PLAYER_ORDERS);
	const UnsignedInt interval = playerOrders ? ORDER_INTERVAL : LOOK_INTERVAL;
	if (!TheGameLogic->followsAIRules(AI_RULES_COMBAT_TRANSPORTS) || !m_baseCenterSet || TheGameLogic->isInSinglePlayerGame() ||
	    (TheGameLogic->getFrame() + m_player->getPlayerIndex()) % interval != 0)
		return;
	if (playerOrders)
	{
		m_transportOrdersLeft = min(m_transportOrdersLeft + 1, MAX_SAVED_ORDERS);
		for (auto it = m_transportOrdered.begin(); it != m_transportOrdered.end();)
			it = TheGameLogic->findObjectByID(it->first) ? std::next(it) : m_transportOrdered.erase(it);
	}
	const Bool fieldRepairs = TheGameLogic->followsAIRules(AI_RULES_FIELD_REPAIRS);
	const UnsignedInt until = TheGameLogic->getFrame() + interval + 1;
	std::vector<Object *> transports, ambulances;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || o->isEffectivelyDead())
			continue;
		if (isWheeledCombatTransport(o) && (!loadsOwnBus(o) || steersLikeHumvee(o)))
			transports.push_back(o);
		else if (fieldRepairs && o->getAI() && !o->isContained() && !o->isDisabled() && maverickIsMobileHealer(o))
			ambulances.push_back(o);
	}
	if (fieldRepairs)
		trainAmbulance(transports.size(), ambulances.size());
	if (transports.empty())
		return;
	std::vector<NearbyEnemy> enemies;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (!seenGroundEnemy(m_player, o))
			continue;
		const Coord3D &at = *o->getPosition();
		auto nearEnemy = [&](const Object *own) { return wingDist(*own->getPosition(), at) < sqr(ENEMY_SIGHT); };
		if (std::any_of(transports.begin(), transports.end(), nearEnemy) || std::any_of(ambulances.begin(), ambulances.end(), nearEnemy))
			enemies.push_back({o, at, hullOf(o), o->isDisabled() ? 0.0f : maverickThreatReach(o, at), speedPerSecond(o), FALSE});
	}
	if (playerOrders)
	{
		// The one deepest in an enemy's reach first.
		std::vector<std::pair<Real, Object *>> byDanger;
		for (Object *transport : transports)
		{
			Real deepest = -1.0e9f;
			for (const NearbyEnemy &e : enemies)
				if (e.reach > 0.0f)
					deepest = max(deepest, e.reach + e.hull - distance(e.pos, *transport->getPosition()));
			byDanger.emplace_back(-deepest, transport);
		}
		std::stable_sort(byDanger.begin(), byDanger.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
		for (size_t i = 0; i < transports.size(); ++i)
			transports[i] = byDanger[i].second;
	}
	for (Object *transport : transports)
		steerCombatTransport(transport, enemies, ambulances, until);

	if (fieldRepairs)
		steerAmbulances(transports, ambulances, enemies, until);
	giveTransportOrders();
}

// Each ambulance drives with the group that needs it most and has none yet.
void AIPlayer::steerAmbulances(const std::vector<Object *> &transports, const std::vector<Object *> &ambulances, const std::vector<NearbyEnemy> &enemies, UnsignedInt until)
{
	const Bool playerOrders = TheGameLogic->followsAIRules(AI_RULES_HUMVEES_PLAYER_ORDERS);
	std::vector<Coord3D> escortedGroups;
	for (Object *ambulance : ambulances)
	{
		AIUpdateInterface *ai = ambulance->getAI();
		Object *depot = healthShare(ambulance) < AMBULANCE_REPAIR_HEALTH || ai->getAIStateType() == AI_DOCK ? repairDepotNear(ambulance, DEPOT_SEARCH) : nullptr;
		if (depot && playerOrders)
			orderTransportRepairs(ambulance, depot, until);
		else if (depot)
			ai->steerToRepairs(depot, until);
		if (depot || isExitingOrDocking(ambulance))
			continue;
		const Object *escorted = nullptr;
		Real mostNeed = 0.0f;
		for (const Object *transport : transports)
		{
			const Coord3D &at = *transport->getPosition();
			Real need = 0.0f;
			for (const Object *other : transports)
				if (wingDist(*other->getPosition(), at) < sqr(200.0f))
					need += healthShare(other) < HURT_HEALTH ? 4.0f : 1.0f;
			for (const Coord3D &group : escortedGroups)
				if (wingDist(group, at) < sqr(250.0f))
					need *= 0.3f;
			// Not across the map for a single one.
			need /= 1.0f + 0.002f * distance(at, *ambulance->getPosition());
			if (!escorted || need > mostNeed)
			{
				escorted = transport;
				mostNeed = need;
			}
		}
		escortedGroups.push_back(*escorted->getPosition());
		const Coord3D beside = besideGroup(ambulance, *escorted->getPosition(), enemies);
		const Bool there = wingDist(beside, *ambulance->getPosition()) < sqr(15.0f);
		if (playerOrders)
			orderTransport(ambulance, there ? nullptr : &beside, nullptr, until);
		else if (there)
			ai->steerStop(until);
		else
			ai->steerTo(beside, FALSE, FALSE, until);
		if (TheGlobalData->m_aiTrace && TheGameLogic->getFrame() % (LOOK_INTERVAL * 30) < LOOK_INTERVAL)
		{
			Int escorts = 0;
			for (const Object *transport : transports)
				escorts += wingDist(*transport->getPosition(), *ambulance->getPosition()) < sqr(120.0f);
			printf("GX_AMBULANCE_AT %u %d %d beside=%d of=%d home=%.0f\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), int(ambulance->getID()),
			       escorts, int(transports.size()), distance(*ambulance->getPosition(), m_baseCenter));
		}
	}
}

// One after the third transport, one more for every five: top players have theirs after 4, 7 and 13 Humvees.
void AIPlayer::trainAmbulance(size_t transports, size_t ambulances)
{
	const UnsignedInt now = TheGameLogic->getFrame();
	if (transports < 3 || ambulances >= 1 + (transports - 3) / 5 || (now + m_player->getPlayerIndex()) % (LOOK_INTERVAL * 30) != 0)
		return;
	Int queued = 0;
	const ThingTemplate *ambulance = buildableUnit("VehicleMedic", &queued);
	if (!ambulance || queued || waitsForFactory(ambulance, FALSE) || Int(m_player->getMoney()->countMoney()) < ambulance->calcCostToBuild(m_player) ||
	    !queueMaverickDefaultTeamUnit(ambulance, FALSE))
		return;
	if (TheGlobalData->m_aiTrace)
		printf("GX_AMBULANCE %u %d transports=%d ambulances=%d\n", now, m_player->getPlayerIndex(), int(transports), int(ambulances));
}

Object *AIPlayer::repairDepotNear(const Object *vehicle, Real distance) const
{
	Object *depot = nullptr;
	Real nearest = sqr(distance);
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || !(o->isKindOf(KINDOF_FS_WARFACTORY) || o->isKindOf(KINDOF_REPAIR_PAD)) ||
		    !maverickIsSafeHub(o, m_influence) || !TheActionManager->canGetRepairedAt(vehicle, o, CMD_FROM_AI))
			continue;
		const Real d = wingDist(*o->getPosition(), *vehicle->getPosition());
		if (d < nearest)
		{
			depot = o;
			nearest = d;
		}
	}
	return depot;
}

void AIPlayer::steerCombatTransport(Object *transport, const std::vector<NearbyEnemy> &seenEnemies, const std::vector<Object *> &ambulances, UnsignedInt until)
{
	AIUpdateInterface *ai = transport->getAI();
	const Coord3D pos = *transport->getPosition();
	const Real speed = speedPerSecond(transport);
	Object *gunner = nullptr;
	const Real range = firingRange(transport, &gunner);
	if (range <= 0.0f || speed <= 0.0f)
		return;

	const Bool playerOrders = TheGameLogic->followsAIRules(AI_RULES_HUMVEES_PLAYER_ORDERS);
	const Bool fieldRepairs = TheGameLogic->followsAIRules(AI_RULES_FIELD_REPAIRS);
	const Real health = healthShare(transport);
	const Bool hurt = fieldRepairs && health < HURT_HEALTH;
	const Coord3D *ambulancePos = nullptr;
	for (const Object *a : ambulances)
		if (fieldRepairs && health < REPAIRED_HEALTH && !isExitingOrDocking(transport) && maverickCanAutoHealUnit(a, transport) && wingDist(*a->getPosition(), pos) < (ambulancePos ? wingDist(*ambulancePos, pos) : sqr(AMBULANCE_SEARCH)))
			ambulancePos = a->getPosition();
	// Below the damaged mark it loses half its speed. Without an ambulance it goes to be repaired until it is whole.
	Object *depot = nullptr;
	if (fieldRepairs && !ambulancePos && (health < TheGlobalData->m_unitDamagedThresh || (health < REPAIRED_HEALTH && ai->getAIStateType() == AI_DOCK)))
		depot = repairDepotNear(transport, DEPOT_SEARCH);
	if (fieldRepairs && !depot && isExitingOrDocking(transport))
		return;

	std::vector<NearbyEnemy> enemies;
	Real deepestInReach = -1.0e9f, deepestInAnyReach = -1.0e9f;
	for (NearbyEnemy e : seenEnemies)
	{
		const Real dist = distance(e.pos, pos);
		if (dist >= ENEMY_SIGHT)
			continue;
		e.avoided = e.reach > 0.0f && (hurt || e.speed < 0.9f * speed);
		const Real inReach = e.reach + e.hull + hullOf(transport) - dist;
		if (e.reach > 0.0f)
			deepestInAnyReach = max(deepestInAnyReach, inReach);
		if (e.avoided)
			deepestInReach = max(deepestInReach, inReach);
		enemies.push_back(e);
	}
	if (deepestInReach < -CALM_GAP)
	{
		// Too fast for a formation with the Avengers, it closes up to them when enemy aircraft come.
		Coord3D cover;
		if (playerOrders && !hurt && !depot && deepestInAnyReach < -CALM_GAP && avengerCover(pos, &cover))
		{
			orderTransport(transport, &cover, nullptr, until);
			return;
		}
		// A lightly hurt one does not break off a fight for the ambulance.
		if (!hurt && !depot && (deepestInAnyReach >= -CALM_GAP || recentlyHit(transport)))
			return;
		if (depot && playerOrders)
			orderTransportRepairs(transport, depot, until);
		else if (depot)
			ai->steerToRepairs(depot, until);
		else if (ambulancePos && playerOrders)
			orderTransport(transport, wingDist(pos, *ambulancePos) > sqr(GROUP_GAP) ? ambulancePos : nullptr, nullptr, until);
		else if (ambulancePos && wingDist(pos, *ambulancePos) > sqr(GROUP_GAP))
			ai->steerTo(*ambulancePos, FALSE, FALSE, until);
		else if (ambulancePos)
			ai->steerStop(until);
		return;
	}

	// In a fight only a hurt one keeps to the ambulance.
	if (!hurt)
		ambulancePos = nullptr;
	const NearbyEnemy *target = depot ? nullptr : chooseTarget(transport, gunner, range, enemies);
	const Coord3D *repairSpot = depot ? depot->getPosition() : ambulancePos;
	ManeuverPlanner planner = {transport, enemies, target, range, repairSpot, hurt};
	// Nothing to shoot, and what it does now keeps it out of reach: the usual orders go on.
	if (!target && !repairSpot)
	{
		planner.maneuverCost(ai->isMoving(), FALSE, transport->getOrientation());
		if (planner.danger <= 0.0f)
			return;
	}

	const Real standing = planner.maneuverCost(FALSE, FALSE, 0.0f);
	if (depot && planner.danger <= 0.0f && wingDist(pos, *repairSpot) < sqr(150.0f))
	{
		if (playerOrders)
			orderTransportRepairs(transport, depot, until);
		else
			ai->steerToRepairs(depot, until);
		return;
	}
	// Each change costs an order: it drives on unless standing is clearly better.
	const Bool onOwnWay = playerOrders && ai->isSteered() && ai->isMoving();
	Real bestCost = standing + planner.corneredPenalty(pos) + (onOwnWay ? 0.5f : 0.0f);
	Coord3D goal = pos;
	Bool drives = FALSE, reverses = FALSE;
	const Bool mayReverse = !TheGameLogic->followsAIRules(AI_RULES_HUMVEES_DRIVE_FORWARD);
	const Real length = playerOrders ? 1.6f * MANEUVER_LENGTH : MANEUVER_LENGTH;	// told less often, it must not arrive before
	const Coord3D *current = ai->isSteered() && ai->isMoving() ? ai->getGoalPosition() : nullptr;
	const Real currentDirection = current ? WWMath::Atan2(current->y - pos.y, current->x - pos.x) : 0.0f;
	for (Int i = 0; bestCost > 0.0f && i < DIRECTIONS; ++i)
	{
		// Relative to its heading.
		const Real direction = transport->getOrientation() + 2.0f * PI * i / DIRECTIONS;
		const Coord3D to = onGround(pos, direction, MANEUVER_LENGTH);
		// From just outside its own spot: a parked vehicle beside it would close every direction.
		if (!planner.clearLine(onGround(pos, direction, 25.0f), to))
			continue;
		const Bool sameDirection = current && fabsf(stdAngleDiff(direction, currentDirection)) < PI / DIRECTIONS;
		for (const Bool reverse : { FALSE, TRUE })
		{
			if (reverse && !mayReverse)
				break;
			Real cost = planner.maneuverCost(TRUE, reverse, direction) + 0.1f - (sameDirection && ai->isReversing() == reverse ? 0.3f : 0.0f);
			if (cost < bestCost)
				cost += planner.corneredPenalty(planner.end);
			if (cost >= bestCost)
				continue;
			bestCost = cost;
			const Coord3D farther = onGround(pos, direction, length);
			goal = playerOrders && planner.clearLine(to, farther) ? farther : to;
			drives = TRUE;
			reverses = reverse;
		}
	}
	const Real targetDist = target ? distance(target->pos, pos) : 0.0f;
	const Bool fires = target && targetDist - target->hull <= range;
	if (playerOrders)
	{
		// The passengers pick targets themselves too: told only when they have none, or a player would want another.
		const AIUpdateInterface *gunnerAI = gunner->getAI();
		const Object *victim = gunner == transport ? target ? target->obj : nullptr : gunnerAI ? gunnerAI->getCurrentVictim() : nullptr;
		const Bool newTarget = fires && (!victim || (victim != target->obj && distance(*victim->getPosition(), pos) - hullOf(victim) > range));
		orderTransport(transport, drives ? &goal : deepestInReach > 0.0f ? &m_baseCenter : nullptr, newTarget ? target->obj : nullptr, until);
	}
	else if (drives)
		ai->steerTo(goal, reverses, transport->getLayer() == LAYER_GROUND, until);
	else if (deepestInReach > 0.0f)
		ai->steerTo(m_baseCenter, FALSE, FALSE, until);	// no clear line out: the pathfinder's way
	else
		ai->steerStop(until);

	if (fires && !playerOrders)
		fireFromTransport(transport, target->obj);
	if (TheGlobalData->m_aiTrace)
		printf("GX_RIDE %u %d %d %s %.0f %.0f %s crew=%d fires=%d speed=%.0f health=%.2f cost=%.1f/%.1f at=%.0f,%.0f\n", TheGameLogic->getFrame(),
		       m_player->getPlayerIndex(), int(transport->getID()), depot ? "mend" : ambulancePos ? "heal" : drives ? (reverses ? "reverse" : "drive") : deepestInReach > 0.0f ? "way" : "stand",
		       deepestInReach, targetDist, target ? target->obj->getTemplate()->getName().str() : "-", int(transport->getContain()->getContainCount()),
		       int(fires), transport->getPhysics()->getForwardSpeed2D() * LOGICFRAMES_PER_SECOND, health, bestCost, standing, pos.x, pos.y);
}
