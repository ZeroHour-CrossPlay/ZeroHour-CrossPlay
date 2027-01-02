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


// AIPlayerGarrisonInfantry.cpp ////////////////////////////////////////////////////////////////////
// Our infantry in bunkers, fire bases and civilian buildings at home and beside our income.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"
#include "GameLogic/Module/BattlePlanUpdate.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/ContainModule.h"

#include "GameLogic/TerrainLogic.h"
#include "GameLogic/Scripts.h"
#include "GameNetwork/NetworkInterface.h"

using namespace MaverickAI;

namespace
{
const UnsignedInt CREW_WAIT = 45 * LOGICFRAMES_PER_SECOND;

// The second Barracks comes with Search and Destroy, or only after the first Supply Drop Zone, and brings four rocket soldiers.
enum CrewStyle { CREW_TWO_ROCKETS, CREW_THREE_ROCKETS, CREW_SECOND_BARRACKS, CREW_SECOND_BARRACKS_LATER, CREW_STYLE_COUNT };

// Rocket soldiers: infantry with a missile against vehicles (Missile Defender, Tank Hunter, RPG trooper). The
// PreferredAgainst field is rarely filled in for them.
Bool isRocketInfantry(const ThingTemplate *t)
{
	if (!t->isKindOf(KINDOF_INFANTRY))
		return FALSE;
	const WeaponTemplateSetVector &sets = t->getWeaponTemplateSets();
	for (Int slot = 0; !sets.empty() && slot < WEAPONSLOT_COUNT; ++slot)
	{
		const WeaponTemplate *w = sets[0].getNth((WeaponSlotType)slot);
		if (w && w->getDamageType() == DAMAGE_INFANTRY_MISSILE)
			return TRUE;
	}
	return FALSE;
}

// Snipers (Pathfinder) pick off infantry from a building, safe from the tanks that would run them over outside.
Bool isSniperInfantry(const ThingTemplate *t)
{
	if (!t->isKindOf(KINDOF_INFANTRY))
		return FALSE;
	const WeaponTemplateSetVector &sets = t->getWeaponTemplateSets();
	for (Int slot = 0; !sets.empty() && slot < WEAPONSLOT_COUNT; ++slot)
	{
		const WeaponTemplate *w = sets[0].getNth((WeaponSlotType)slot);
		if (w && w->getDamageType() == DAMAGE_SNIPER)
			return TRUE;
	}
	return FALSE;
}

Real healthShare(const Object *o)
{
	const BodyModuleInterface *body = o->getBodyModule();
	return body && body->getMaxHealth() > 0.0f ? body->getHealth() / body->getMaxHealth() : 1.0f;
}

Bool hasLabel(const Waypoint *w, const AsciiString &label)
{
	return !label.compareNoCase(w->getPathLabel1()) || !label.compareNoCase(w->getPathLabel2()) ||
	    !label.compareNoCase(w->getPathLabel3());
}

Real squaredToLeg(const Coord3D &p, const Coord3D &a, const Coord3D &b)
{
	const Real dx = b.x - a.x, dy = b.y - a.y, len = dx * dx + dy * dy;
	Real t = len > 0.0f ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / len : 0.0f;
	t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
	return sqr(a.x + t * dx - p.x) + sqr(a.y + t * dy - p.y);
}

// Squared distance from a point to a labelled path of the map, its legs included; -1 if the map has no such path.
Real squaredToPath(const Coord3D &p, const AsciiString &label)
{
	Real best = -1.0f;
	for (Waypoint *w = TheTerrainLogic->getFirstWaypoint(); w; w = w->getNext())
	{
		if (!hasLabel(w, label))
			continue;
		Real d = sqr(w->getLocation()->x - p.x) + sqr(w->getLocation()->y - p.y);
		for (Int i = 0; i < w->getNumLinks(); ++i)
			if (w->getLink(i) && hasLabel(w->getLink(i), label))
				d = min(d, squaredToLeg(p, *w->getLocation(), *w->getLink(i)->getLocation()));
		if (best < 0.0f || d < best)
			best = d;
	}
	return best;
}
}

Bool MaverickAI::maverickIsSniper(const ThingTemplate *tmpl)
{
	return isSniperInfantry(tmpl);
}

// The way into our base (Center, Flank, Backdoor: the paths the map, or our own map data, lays for attackers) that
// passes within reach of a point, the nearest if several do; -1 if none. On a map without them, any point toward an
// enemy base counts as the first.
Int AIPlayer::garrisonFront(const Coord3D &at, Real reach) const
{
	static const char *const ways[3] = { SKIRMISH_CENTER, SKIRMISH_FLANK, SKIRMISH_BACKDOOR };
	Int front = -1;
	Real best = 0.0f;
	Bool anyPath = FALSE;
	for (Int k = 0; k < 3; ++k)
	{
		AsciiString label;
		label.format("%s%d", ways[k], m_player->getMpStartIndex() + 1);
		const Real d = squaredToPath(at, label);
		anyPath = anyPath || d >= 0.0f;
		if (d >= 0.0f && d <= sqr(reach) && (front < 0 || d < best))
		{
			front = k;
			best = d;
		}
	}
	if (anyPath)
		return front;
	const Real ax = at.x - m_baseCenter.x, ay = at.y - m_baseCenter.y, al = sqrtf(ax * ax + ay * ay);
	for (Int i = 0; i < ThePlayerList->getPlayerCount() && al > 0.0f; ++i)
	{
		Player *p = ThePlayerList->getNthPlayer(i);
		Coord3D start;
		if (!p || p == m_player || m_player->getRelationship(p->getDefaultTeam()) != ENEMIES ||
		    !maverickStartPositionLoc(p->getMpStartIndex(), &start))
			continue;
		const Real ex = start.x - m_baseCenter.x, ey = start.y - m_baseCenter.y, el = sqrtf(ex * ex + ey * ey);
		if (el > 0.0f && (ax * ex + ay * ey) / (al * el) >= 0.7f)
			return 0;
	}
	return -1;
}

// GeneralsX @feature ClaudeCode 26/12/2026 Janis: see AI_RULES_GARRISON_INFANTRY. A building qualifies when it is
// ours or empty and neutral, holds infantry, has room, stands at above half health, and is within 2.5 base radii of
// home or 500 of one of our supply buildings or oil derricks. Our own bunkers and fire bases are filled. Civilian
// buildings at home are used where a way into the base passes within 400, as a player puts rocket soldiers on the
// fronts of a map: 4 a front at first, 6 from minute 10, and 4 more on a front enemies came by in the last four
// minutes; one beside an outlying supply building takes 3. Rocket soldiers are trained for seats nobody nearby fills,
// one at a time while none stands idle, and taken from whatever team picks them up; past the fronts' share they stay
// in the army. Infantry gathering for an attack, heroes and units on a mission stay out. Inside is safer than
// outside: only ground units that clear buildings empty them; a gunship overhead does not.
void AIPlayer::garrisonInfantry()
{
	if (!isMaverickAI() || !m_baseCenterSet)
		return;
	const UnsignedInt now = TheGameLogic->getFrame();
	const Int me = m_player->getPlayerIndex();
	const Team *gathering[64];
	Int numGathering = 0;
	for (DLINK_ITERATOR<TeamInQueue> q = iterate_TeamBuildQueue(); !q.done() && numGathering < 64; q.advance())
		if (!q.cur()->m_reinforcement)
			gathering[numGathering++] = q.cur()->m_team;
	for (DLINK_ITERATOR<TeamInQueue> q = iterate_TeamReadyQueue(); !q.done() && numGathering < 64; q.advance())
		if (!q.cur()->m_reinforcement)
			gathering[numGathering++] = q.cur()->m_team;

	Coord3D income[32];
	Int numIncome = 0;
	for (Object *o = TheGameLogic->getFirstObject(); o && numIncome < 32; o = o->getNextObject())
		if (o->getControllingPlayer() == m_player && !o->isEffectivelyDead() &&
		    (o->isKindOf(KINDOF_CASH_GENERATOR) || (o->isKindOf(KINDOF_TECH_BUILDING) && o->getTemplate()->getName() == "TechOilDerrick")))
			income[numIncome++] = *o->getPosition();

	// Enemy ground units at home mark the way they came by.
	const Real homeReach = m_baseRadius * 2.5f;
	for (Object *e = TheGameLogic->getFirstObject(); e; e = e->getNextObject())
		if (!e->isEffectivelyDead() && e->isKindOf(KINDOF_CAN_ATTACK) && !e->isKindOf(KINDOF_STRUCTURE) &&
		    !e->isKindOf(KINDOF_AIRCRAFT) && !e->isKindOf(KINDOF_DOZER) && !e->isKindOf(KINDOF_HARVESTER) &&
		    m_player->getRelationship(e->getTeam()) == ENEMIES && maverickKnowsAbout(e, me) &&
		    wingDist(*e->getPosition(), m_baseCenter) <= sqr(homeReach))
		{
			const Int k = garrisonFront(*e->getPosition(), 500.0f);
			if (k >= 0)
				m_frontAttacked[k] = now;
		}

	Object *infantry[64];
	Int numInfantry = 0;
	for (Object *unit = TheGameLogic->getFirstObject(); unit && numInfantry < 64; unit = unit->getNextObject())
	{
		// The rocket soldier trained for a seat is taken from whatever team picked it up.
		const Bool trainee = m_garrisonTraineeType && unit->getTemplate() == m_garrisonTraineeType &&
		    unit->getID() >= m_garrisonTraineeFloor && now < m_garrisonerOrdered + 90u * LOGICFRAMES_PER_SECOND;
		if (unit->getControllingPlayer() != m_player || unit->isEffectivelyDead() || unit->isContained() ||
		    !unit->isKindOf(KINDOF_INFANTRY) || !unit->isKindOf(KINDOF_CAN_ATTACK) || unit->isKindOf(KINDOF_HERO) ||
		    !unit->getAI() || (!trainee && !unit->getAI()->isIdle()) || maverickIsBound(unit) || healthShare(unit) < 0.6f ||
		    (!trainee && maverickInTeamArray(unit->getTeam(), gathering, numGathering)) || maverickGroundReach(unit) <= 0.0f)
			continue;
		const ObjectID id = unit->getID();
		if (id == m_capturerID || id == m_hijackerID || id == m_scoutID[0] || id == m_scoutID[1] || isOnOwnJob(id))
			continue;
		// From AI_RULES_CAPTURERS_STAY_OUT a unit on its way to capture something keeps going.
		if (TheGameLogic->followsAIRules(AI_RULES_CAPTURERS_STAY_OUT) &&
		    (isOilCapturer(id) || activeCaptureTarget(unit) != INVALID_ID || strstr(unit->getTeam()->getPrototype()->getName().str(), "Capture")))
			continue;
		infantry[numInfantry++] = unit;
		// Sent lately and idle outside again while it has room: the building could not be reached or entered (a
		// tower on a cliff); it is left alone for ten minutes.
		for (Int j = 0; j < GARRISON_MEMORY; ++j)
			if (m_garrisonSent[j].unit == id && now < m_garrisonSent[j].at + 30u * LOGICFRAMES_PER_SECOND)
			{
				const Object *b = TheGameLogic->findObjectByID(m_garrisonSent[j].building);
				m_garrisonSent[j].unit = INVALID_ID;
				const ContainModuleInterface *contain = b ? b->getContain() : nullptr;
				if (!contain || Int(contain->getContainCount()) >= contain->getContainMax())
					continue;
				m_garrisonRefused[m_garrisonRefusedNext].building = m_garrisonSent[j].building;
				m_garrisonRefused[m_garrisonRefusedNext].until = now + 600u * LOGICFRAMES_PER_SECOND;
				m_garrisonRefusedNext = (m_garrisonRefusedNext + 1) % GARRISON_MEMORY;
				if (TheGlobalData->m_aiTrace)
					printf("GX_GARRISON_UNREACHABLE %u %d %d %d\n", now, me, int(id), int(m_garrisonSent[j].building));
			}
	}

	// The buildings: evacuate those an enemy is about to clear, list the others that take infantry.
	struct Seat { Object *building; Int front; Int room; Bool civilian; Bool home; };
	Seat seats[32];
	Int numSeats = 0;
	Int frontInside[4] = {}, frontRoom[4] = {};
	for (Object *b = TheGameLogic->getFirstObject(); b; b = b->getNextObject())
	{
		ContainModuleInterface *contain = b->getContain();
		if (!contain || !contain->isGarrisonable() || !b->isKindOf(KINDOF_STRUCTURE) || b->isEffectivelyDead() ||
		    b->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))
			continue;
		const Bool ours = b->getControllingPlayer() == m_player;
		// Inside is safer than outside, even in a building about to fall (Janis); only an enemy that kills the
		// people inside or outranges the building (flame, toxins, flash-bangs, Microwave, artillery) coming within
		// its reach and 200 more empties it. From AI_RULES_GARRISONS_STAY evadeGarrisonClearers does this.
		Object *clearer = nullptr;
		for (Object *e = !TheGameLogic->followsAIRules(AI_RULES_GARRISONS_STAY) && ours && contain->getContainCount() > 0 ? TheGameLogic->getFirstObject() : nullptr; e && !clearer; e = e->getNextObject())
			if (!e->isEffectivelyDead() && (e->isKindOf(KINDOF_INFANTRY) || e->isKindOf(KINDOF_VEHICLE)) && !e->isKindOf(KINDOF_AIRCRAFT) &&
			    m_player->getRelationship(e->getTeam()) == ENEMIES &&
			    maverickKnowsAbout(e, me) && maverickClearsGarrison(e) &&
			    wingDist(*e->getPosition(), *b->getPosition()) <= sqr(maverickAttackRange(e) + 200.0f))
				clearer = e;
		if (clearer)
		{
			const ContainedItemsList *items = contain->getContainedItemsList();
			for (ContainedItemsList::const_iterator it = items ? items->begin() : ContainedItemsList::const_iterator(); items && it != items->end(); ++it)
				if ((*it)->getAI() && (*it)->getControllingPlayer() == m_player)
					(*it)->getAI()->aiExit(b, CMD_FROM_AI);
			if (TheGlobalData->m_aiTrace)
				printf("GX_GARRISON_LEAVE %u %d %d %s %s\n", now, me, int(b->getID()), b->getTemplate()->getName().str(),
				       clearer->getTemplate()->getName().str());
			continue;
		}
		if (!ours && (contain->getContainCount() > 0 || m_player->getRelationship(b->getTeam()) == ENEMIES))
			continue;
		Bool refused = FALSE;
		for (Int j = 0; j < GARRISON_MEMORY && !refused; ++j)
			refused = m_garrisonRefused[j].building == b->getID() && now < m_garrisonRefused[j].until;
		if (refused)
			continue;
		const Coord3D &at = *b->getPosition();
		const Bool home = wingDist(at, m_baseCenter) <= sqr(homeReach);
		Bool byIncome = FALSE;
		for (Int i = 0; i < numIncome && !home && !byIncome; ++i)
			byIncome = wingDist(at, income[i]) <= sqr(500.0f);
		if (!home && !byIncome)
			continue;
		const AsciiString &side = b->getTemplate()->getDefaultOwningSide();
		const Bool civilian = side.isEmpty() || !side.compareNoCase("Civilian");
		const Int front = !civilian ? -1 : (home ? garrisonFront(at, 400.0f) : 3);
		if (civilian && front < 0)
			continue;	// a civilian building at the back of the base: its infantry is better in the army
		const Int inside = ours ? Int(contain->getContainCount()) : 0;
		const Int room = contain->getContainMax() - Int(contain->getContainCount());
		if (civilian && front < 3)
		{
			frontInside[front] += inside;
			frontRoom[front] += room;
		}
		if (room <= 0 || healthShare(b) < 0.5f || numSeats >= 32)
			continue;
		const Seat seat = { b, front, civilian && front == 3 ? max(0, 3 - inside) : room, civilian, home };
		seats[numSeats++] = seat;
	}

	// Seats each front still wants: 4 at first, 6 from minute 10, and 4 more where enemies came by in the last 4 minutes.
	Int frontWants[4] = {};
	for (Int k = 0; k < 3; ++k)
	{
		const Bool attacked = m_frontAttacked[k] && now < m_frontAttacked[k] + 240u * LOGICFRAMES_PER_SECOND;
		const Int share = (now >= 600u * LOGICFRAMES_PER_SECOND ? 6 : 4) + (attacked ? 4 : 0);
		frontWants[k] = max(0, min(share - frontInside[k], frontRoom[k]));
	}

	// Civilian buildings on the fronts first, then those by outlying supplies, then our own.
	Int wanted = 0;
	for (Int pass = 0; pass < 3; ++pass)
		for (Int s = 0; s < numSeats; ++s)
		{
			Seat &seat = seats[s];
			if ((pass == 0) != (seat.civilian && seat.front < 3) || (pass == 1) != (seat.civilian && seat.front == 3))
				continue;
			Object *b = seat.building;
			ContainModuleInterface *contain = b->getContain();
			const Coord3D &at = *b->getPosition();
			Int want = seat.room;
			if (pass == 0)
				want = min(want, frontWants[seat.front]);
			Int sent = 0;
			// One sniper a building is enough (Janis).
			Bool hasSniper = FALSE;
			const ContainedItemsList *held = contain->getContainCount() > 0 ? contain->getContainedItemsList() : nullptr;
			for (ContainedItemsList::const_iterator it = held ? held->begin() : ContainedItemsList::const_iterator(); held && it != held->end(); ++it)
				hasSniper = hasSniper || isSniperInfantry((*it)->getTemplate());
			while (sent < want && numInfantry)
			{
				// Rocket soldiers first, then the nearest. A unit at home walks to any building near home; elsewhere
				// only to one close by.
				Int best = -1;
				Real bestScore = 0.0f;
				for (Int i = 0; i < numInfantry; ++i)
				{
					const Real d = wingDist(*infantry[i]->getPosition(), at);
					const Bool bothHome = seat.home && wingDist(*infantry[i]->getPosition(), m_baseCenter) <= sqr(m_baseRadius * 1.5f);
					if (d > sqr(bothHome ? m_baseRadius * 4.0f : 900.0f) || !contain->isValidContainerFor(infantry[i], TRUE))
						continue;
					// From AI_RULES_CAPTURERS_STAY_OUT snipers count as much as rocket soldiers (Janis).
					const ThingTemplate *kind = infantry[i]->getTemplate();
					const Bool sniper = TheGameLogic->followsAIRules(AI_RULES_CAPTURERS_STAY_OUT) && isSniperInfantry(kind);
					if (sniper && hasSniper)
						continue;
					const Bool favoured = isRocketInfantry(kind) || sniper;
					const Real score = (favoured ? 2.0f : 1.0f) / (1.0f + sqrtf(d) / 300.0f);
					if (score > bestScore)
					{
						bestScore = score;
						best = i;
					}
				}
				if (best < 0)
					break;
				Object *unit = infantry[best];
				infantry[best] = infantry[--numInfantry];
				hasSniper = hasSniper || isSniperInfantry(unit->getTemplate());
				// Out of its team, whose orders would call it away before it is in.
				if (unit->getTeam() != m_player->getDefaultTeam())
					unit->setTeam(m_player->getDefaultTeam());
				unit->getAI()->aiEnter(b, CMD_FROM_AI);
				++sent;
				if (m_garrisonTraineeType && unit->getTemplate() == m_garrisonTraineeType && unit->getID() >= m_garrisonTraineeFloor)
					m_garrisonTraineeType = nullptr;
				m_garrisonSent[m_garrisonSentNext].unit = unit->getID();
				m_garrisonSent[m_garrisonSentNext].building = b->getID();
				m_garrisonSent[m_garrisonSentNext].at = now;
				m_garrisonSentNext = (m_garrisonSentNext + 1) % GARRISON_MEMORY;
				if (TheGlobalData->m_aiTrace)
					printf("GX_GARRISON_ENTER %u %d %d %s %d %s %d\n", now, me, int(unit->getID()), unit->getTemplate()->getName().str(),
					       int(b->getID()), b->getTemplate()->getName().str(), seat.front);
			}
			if (pass == 0)
				frontWants[seat.front] -= sent;
			if (pass == 1)
				wanted += want - sent;
		}
	for (Int k = 0; k < 3; ++k)
		wanted += frontWants[k];

	// Seats on the fronts nobody nearby filled: train the cheapest rocket soldier for them, unless one stands idle
	// already (it was not sent, so another would not be either).
	for (Int i = 0; i < numInfantry; ++i)
		if (isRocketInfantry(infantry[i]->getTemplate()))
			return;
	trainGarrisonSoldier(wanted, frontInside[0] + frontInside[1] + frontInside[2]);
}

void AIPlayer::trainGarrisonSoldier(Int wanted, Int inside)
{
	const UnsignedInt now = TheGameLogic->getFrame();
	const Int me = m_player->getPlayerIndex();
	// One at a time: the next once the last went in, or after 90 s.
	if (wanted <= 0 || now < m_garrisonerOrdered + 20u * LOGICFRAMES_PER_SECOND || m_player->getMoney()->countMoney() < 600 ||
	    (m_garrisonTraineeType && now < m_garrisonerOrdered + 90u * LOGICFRAMES_PER_SECOND))
		return;
	const ThingTemplate *cheapest = nullptr;
	for (const ThingTemplate *t = TheThingFactory->firstTemplate(); t; t = t->friend_getNextTemplate())
		if (t->isKindOf(KINDOF_INFANTRY) && !t->isKindOf(KINDOF_HERO) && m_player->canBuild(t) &&
		    isRocketInfantry(t) && findFactory(t, true) &&
		    (!cheapest || t->calcCostToBuild(m_player) < cheapest->calcCostToBuild(m_player)))
			cheapest = t;
	const ObjectID floor = TheGameLogic->getObjectIDCounter();
	if (cheapest && queueMaverickDefaultTeamUnit(cheapest))
	{
		m_garrisonerOrdered = now;
		m_garrisonTraineeType = cheapest;
		m_garrisonTraineeFloor = floor;
		if (TheGlobalData->m_aiTrace)
			printf("GX_GARRISON_TRAIN_ROCKET %u %d %s %d %d\n", now, me, cheapest->getName().str(), wanted,
			       inside);
	}
}

// A bunker only shoots with soldiers inside, and everyone sees that it is empty.
void AIPlayer::manBunkers()
{
	if (!isMaverickAI() || !m_baseCenterSet || TheGameLogic->isInSinglePlayerGame())
		return;
	const Bool enabled = TheGameLogic->followsAIRules(AI_RULES_MANNED_BUNKERS);
	if (!enabled && !TheGlobalData->m_aiTrace)
		return;
	const UnsignedInt now = TheGameLogic->getFrame();
	const Int me = m_player->getPlayerIndex();
	struct Bunker { Object *building; Int missing; Int inside; Bool expectsAttack; };
	std::vector<Bunker> bunkers;
	for (Object *b = TheGameLogic->getFirstObject(); b; b = b->getNextObject())
	{
		const ContainModuleInterface *contain = b->getContain();
		if (b->getControllingPlayer() != m_player || !contain || !contain->isGarrisonable() || !b->isKindOf(KINDOF_FS_BASE_DEFENSE) ||
		    b->isKindOf(KINDOF_CAN_ATTACK) || b->isEffectivelyDead() || b->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) || b->testStatus(OBJECT_STATUS_SOLD))
			continue;
		const Int enemies = armedValueNear(*b->getPosition(), 1000.0f, FALSE);
		const Int front = garrisonFront(*b->getPosition(), 500.0f);
		const Bool attackedLately = front >= 0 && m_frontAttacked[front] && now < m_frontAttacked[front] + 240u * LOGICFRAMES_PER_SECOND;
		const Int wants = min(Int(contain->getContainMax()), enemies > 0 ? min(5, 2 + enemies / 1000) : attackedLately ? 3 : 1);
		const Int inside = contain->getContainCount();
		if (TheGlobalData->m_aiTrace && (now / (2 * LOGICFRAMES_PER_SECOND)) % 5 == 0)
			printf("GX_BUNKER %u %d %d %d %d %d %.2f %s\n", now, me, int(b->getID()), inside, wants, enemies, healthShare(b), b->getTemplate()->getName().str());
		const Bool steppedOut = std::any_of(std::begin(m_garrisonEvades), std::end(m_garrisonEvades), [b](const GarrisonEvade &e) { return e.building == b->getID(); });
		if (inside < wants && !steppedOut)
			bunkers.push_back({ b, wants - inside, inside, enemies > 0 });
	}
	if (!enabled || bunkers.empty())
		return;
	std::stable_sort(bunkers.begin(), bunkers.end(), [](const Bunker &a, const Bunker &b) {
		return a.expectsAttack != b.expectsAttack ? a.expectsAttack : a.inside < b.inside; });

	std::vector<Object *> soldiers;
	for (Object *unit = TheGameLogic->getFirstObject(); unit; unit = unit->getNextObject())
	{
		if (unit->getControllingPlayer() != m_player || unit->isEffectivelyDead() || unit->isContained() || !unit->isKindOf(KINDOF_INFANTRY) ||
		    !unit->isKindOf(KINDOF_CAN_ATTACK) || unit->isKindOf(KINDOF_HERO) || !unit->getAI() || maverickIsBound(unit) ||
		    maverickGroundReach(unit) <= 0.0f)
			continue;
		if (unit->getAI()->getAIStateType() == AI_ENTER)
		{
			for (Bunker &bunker : bunkers)
				bunker.missing -= unit->getAI()->getEnterTarget() == bunker.building;
			continue;
		}
		const ObjectID id = unit->getID();
		if (id != m_capturerID && id != m_hijackerID && id != m_scoutID[0] && id != m_scoutID[1] && !isOnOwnJob(id) && !isOilCapturer(id) &&
		    activeCaptureTarget(unit) == INVALID_ID && !strstr(unit->getTeam()->getPrototype()->getName().str(), "Capture"))
			soldiers.push_back(unit);
	}

	const auto isTrainee = [this](const Object *unit) {
		return m_garrisonTraineeType && unit->getTemplate() == m_garrisonTraineeType && unit->getID() >= m_garrisonTraineeFloor; };
	Int wanted = 0, inside = 0;
	for (const Bunker &bunker : bunkers)
	{
		const Coord3D &at = *bunker.building->getPosition();
		inside += bunker.inside;
		for (Int missing = bunker.missing; missing > 0; --missing)
		{
			std::vector<Object *>::iterator best = soldiers.end();
			Real bestScore = 0.0f;
			for (std::vector<Object *>::iterator it = soldiers.begin(); it != soldiers.end(); ++it)
			{
				Object *unit = *it;
				// Before an attack those who fight beside the bunker go in, too.
				const Real reach = isTrainee(unit) ? 3000.0f : unit->getAI()->isIdle() ? 1200.0f : bunker.expectsAttack ? 400.0f : 0.0f;
				const Real d = wingDist(*unit->getPosition(), at);
				if (d >= sqr(reach) || !bunker.building->getContain()->isValidContainerFor(unit, TRUE))
					continue;
				const Real score = (isRocketInfantry(unit->getTemplate()) ? 2.0f : 1.0f) / (1.0f + WWMath::Sqrtf(d) / 300.0f);
				if (score > bestScore && (d < sqr(300.0f) || !findEnemyOnTheWay(*unit->getPosition(), at)))
				{
					bestScore = score;
					best = it;
				}
			}
			if (best == soldiers.end())
			{
				wanted += missing;
				break;
			}
			Object *unit = *best;
			soldiers.erase(best);
			if (unit->getTeam() != m_player->getDefaultTeam())
				unit->setTeam(m_player->getDefaultTeam());
			if (isTrainee(unit))
				m_garrisonTraineeType = nullptr;
			unit->getAI()->aiEnter(bunker.building, CMD_FROM_AI);
			if (TheGlobalData->m_aiTrace)
				printf("GX_BUNKER_ENTER %u %d %d %s %d\n", now, me, int(unit->getID()), unit->getTemplate()->getName().str(), int(bunker.building->getID()));
		}
	}
	trainGarrisonSoldier(wanted, inside);
}

Bool MaverickAI::ridesInHumvees(const ThingTemplate *infantry)
{
	return isRocketInfantry(infantry) || isSniperInfantry(infantry);
}

// It waits for its crew, and picks it up: by the nearest soldier walking to it, or where the next one is trained.
void AIPlayer::fetchCrew(Object *car)
{
	const UnsignedInt now = TheGameLogic->getFrame();
	AIUpdateInterface *ai = car->getAI();
	ai->keepForPlayerOrders(now + 2 * LOGICFRAMES_PER_SECOND + 1);
	const auto lastOrder = m_transportOrdered.find(car->getID());
	if (lastOrder != m_transportOrdered.end() && now - lastOrder->second < 3u * LOGICFRAMES_PER_SECOND)
		return;	// it is in a fight
	const Coord3D pos = *car->getPosition();
	const Object *soldier = nullptr;
	for (Object *unit = TheGameLogic->getFirstObject(); unit; unit = unit->getNextObject())
		if (unit->getControllingPlayer() == m_player && unit->isKindOf(KINDOF_INFANTRY) && !unit->isContained() && !unit->isEffectivelyDead() &&
		    unit->getAI() && unit->getAI()->getAIStateType() == AI_ENTER && unit->getAI()->getEnterTarget() == car &&
		    (!soldier || wingDist(*unit->getPosition(), pos) < wingDist(*soldier->getPosition(), pos)))
			soldier = unit;
	const Object *meet = soldier ? soldier : m_crewTraineeType ? findFactory(m_crewTraineeType, true) : nullptr;
	if (!meet)
		return;
	const Real way = sqrtf(wingDist(*meet->getPosition(), pos)), beside = soldier ? 30.0f : 100.0f;
	if (way < beside + 60.0f || TheGameLogic->keepsOutOfNoRushBase(car, *meet->getPosition()))
		return;
	Coord3D to = *meet->getPosition();
	to.x += (pos.x - to.x) * beside / way;
	to.y += (pos.y - to.y) * beside / way;
	to.z = TheTerrainLogic->getGroundHeight(to.x, to.y);
	ai->aiMoveToPosition(&to, CMD_FROM_PLAYER);
	if (TheGlobalData->m_aiTrace)
		printf("GX_CREW_FETCH %u %d %d %d %.0f\n", now, m_player->getPlayerIndex(), int(car->getID()), int(meet->getID()), way);
}

Int AIPlayer::finishedBarracks() const
{
	Int count = 0;
	for (const Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		if (o->getControllingPlayer() == m_player && o->isKindOf(KINDOF_FS_BARRACKS) && !o->isEffectivelyDead() &&
		    !o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) && !o->testStatus(OBJECT_STATUS_SOLD))
			++count;
	return count;
}

// Good players crew their Humvees differently, and these tested about equally well. The same for the whole game.
Int AIPlayer::crewStyle() const
{
	if (!TheGameLogic->followsAIRules(AI_RULES_CREW_STYLES))
		return CREW_TWO_ROCKETS;
	if (TheGlobalData->m_aiTrace && !TheNetwork)
	{
		static const char *forced = getenv("GX_QA_CREW_STYLE");
		if (forced)
			return atoi(forced);
	}
	return drawForMatch(0xC2E3u, CREW_STYLE_COUNT);
}

// The range of Search and Destroy makes full Humvees worth their price.
Bool AIPlayer::wantsSecondBarracks() const
{
	const Int style = crewStyle();
	if ((style != CREW_SECOND_BARRACKS && style != CREW_SECOND_BARRACKS_LATER) || !m_player->getBattlePlansActiveSpecific(PLANSTATUS_SEARCHANDDESTROY))
		return FALSE;
	if (style == CREW_SECOND_BARRACKS)
		return TRUE;
	for (const Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		if (o->getControllingPlayer() == m_player && strstr(o->getTemplate()->getName().str(), "SupplyDropZone") && !o->isEffectivelyDead() &&
		    !o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))
			return TRUE;
	return FALSE;
}

// From AI_RULES_HUMVEE_CREWS: small transports the passengers fire from (Humvee) take rocket soldiers (see CrewStyle) while they
// wait at home, and every second one a sniper once one can be trained (Janis).
void AIPlayer::crewTransports()
{
	if (!isMaverickAI() || !m_baseCenterSet || TheGameLogic->isInSinglePlayerGame())
		return;
	const UnsignedInt now = TheGameLogic->getFrame();
	const Int me = m_player->getPlayerIndex();
	const Bool waitForCrew = TheGameLogic->followsAIRules(AI_RULES_HUMVEES_WAIT_FOR_CREW);
	const Bool secondBarracks = wantsSecondBarracks();
	const Int barracks = secondBarracks ? finishedBarracks() : 1;
	const Int rocketsPerCar = barracks >= 2 ? 4 : crewStyle() == CREW_THREE_ROCKETS ? 3 : 2;
	const Team *gathering[64];
	Int numGathering = 0;
	for (DLINK_ITERATOR<TeamInQueue> q = iterate_TeamBuildQueue(); !q.done() && numGathering < 64; q.advance())
		if (!q.cur()->m_reinforcement)
			gathering[numGathering++] = q.cur()->m_team;
	for (DLINK_ITERATOR<TeamInQueue> q = iterate_TeamReadyQueue(); !q.done() && numGathering < 64; q.advance())
		if (!q.cur()->m_reinforcement)
			gathering[numGathering++] = q.cur()->m_team;

	struct Boarding { Int rockets = 0; Int snipers = 0; };
	std::map<ObjectID, Boarding> boarding;	// on their way to each car
	for (Object *unit = waitForCrew ? TheGameLogic->getFirstObject() : nullptr; unit; unit = unit->getNextObject())
		if (unit->getControllingPlayer() == m_player && unit->isKindOf(KINDOF_INFANTRY) && !unit->isContained() && !unit->isEffectivelyDead() &&
		    unit->getAI() && unit->getAI()->getAIStateType() == AI_ENTER && unit->getAI()->getEnterTarget())
		{
			Boarding &riders = boarding[unit->getAI()->getEnterTarget()->getID()];
			riders.rockets += isRocketInfantry(unit->getTemplate()) ? 1 : 0;
			riders.snipers += isSniperInfantry(unit->getTemplate()) ? 1 : 0;
		}

	struct Ride { Object *car; Int rockets; Bool sniper; Int room; Int aboard; Int wanted; };
	Ride rides[16];
	Int numRides = 0, cars = 0, sniperCars = 0;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		ContainModuleInterface *contain = o->getContain();
		if (o->getControllingPlayer() != m_player || o->isEffectivelyDead() || !contain || contain->isGarrisonable() ||
		    !o->isKindOf(KINDOF_VEHICLE) || o->isKindOf(KINDOF_AIRCRAFT) || !contain->isPassengerAllowedToFire() ||
		    contain->getContainMax() < 2 || contain->getContainMax() > 5 || o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))
			continue;
		++cars;
		Int rockets = 0;
		Bool sniper = FALSE;
		const ContainedItemsList *items = contain->getContainCount() > 0 ? contain->getContainedItemsList() : nullptr;
		for (ContainedItemsList::const_iterator it = items ? items->begin() : ContainedItemsList::const_iterator(); items && it != items->end(); ++it)
		{
			rockets += isRocketInfantry((*it)->getTemplate()) ? 1 : 0;
			sniper = sniper || isSniperInfantry((*it)->getTemplate());
		}
		sniperCars += sniper ? 1 : 0;
		// Only while it waits at home: idle or with a team still gathering, near the base.
		const auto waits = m_crewWaits.find(o->getID());
		const Bool drivesToCrew = waitForCrew && waits != m_crewWaits.end() && now - waits->second < CREW_WAIT && o->getAI() && o->getAI()->isSteered();
		const Bool waiting = o->getAI() && (drivesToCrew || o->getAI()->isIdle() || maverickInTeamArray(o->getTeam(), gathering, numGathering));
		Int room = contain->getContainMax() - Int(contain->getContainCount());
		const Int aboard = rockets;
		const auto riders = boarding.find(o->getID());
		if (riders != boarding.end())
		{
			rockets += riders->second.rockets;
			sniper = sniper || riders->second.snipers > 0;
			room -= riders->second.rockets + riders->second.snipers;
		}
		if (waiting && (room > 0 || (waitForCrew && aboard < 2)) && numRides < 16 && wingDist(*o->getPosition(), m_baseCenter) <= sqr(m_baseRadius * 1.5f + 300.0f))
		{
			const Ride ride = { o, rockets, sniper, room, aboard, waitForCrew ? max(2, min(rocketsPerCar, contain->getContainMax() - 1)) : 2 };
			rides[numRides++] = ride;
		}
	}
	m_crewlessRides = 0;
	for (Int r = 0; r < numRides; ++r)
		m_crewlessRides += rides[r].rockets < 2 ? 1 : 0;
	if (secondBarracks && cars >= 3)
		queueRushStructure(KINDOF_FS_BARRACKS, 2);
	if (!numRides)
		return;

	const Bool trainee = m_crewTraineeType && now < m_crewOrdered + 90u * LOGICFRAMES_PER_SECOND;
	Object *infantry[64];
	Int numInfantry = 0;
	for (Object *unit = TheGameLogic->getFirstObject(); unit && numInfantry < 64; unit = unit->getNextObject())
	{
		const Bool fresh = trainee && unit->getTemplate() == m_crewTraineeType && unit->getID() >= m_crewTraineeFloor;
		if (unit->getControllingPlayer() != m_player || unit->isEffectivelyDead() || unit->isContained() ||
		    !unit->isKindOf(KINDOF_INFANTRY) || unit->isKindOf(KINDOF_HERO) || !unit->getAI() ||
		    (!fresh && !unit->getAI()->isIdle()) || maverickIsBound(unit) || healthShare(unit) < 0.6f ||
		    (!fresh && maverickInTeamArray(unit->getTeam(), gathering, numGathering)) ||
		    !(isRocketInfantry(unit->getTemplate()) || isSniperInfantry(unit->getTemplate())))
			continue;
		// The same order again makes one start over, and one still in the Barracks can't walk yet.
		if (waitForCrew && (unit->getAI()->getAIStateType() == AI_ENTER || unit->getAI()->getAIStateType() == AI_FOLLOW_EXITPRODUCTION_PATH))
			continue;
		const ObjectID id = unit->getID();
		if (id == m_capturerID || id == m_hijackerID || id == m_scoutID[0] || id == m_scoutID[1] || isOnOwnJob(id) ||
		    isOilCapturer(id) || activeCaptureTarget(unit) != INVALID_ID)
			continue;
		infantry[numInfantry++] = unit;
	}

	const Bool snipersWanted = 2 * sniperCars < cars;
	Int missing = 0;	// 1: a sniper, 2: a rocket soldier
	Int missingRockets = 0;
	for (Int r = 0; r < numRides; ++r)
	{
		Ride &ride = rides[r];
		ContainModuleInterface *contain = ride.car->getContain();
		for (Int pass = 0; pass < 2 && ride.room > 0; ++pass)
		{
			const Bool wantSniper = pass == 1;
			if ((!wantSniper && ride.rockets >= ride.wanted) || (wantSniper && (ride.sniper || ride.rockets < ride.wanted || !snipersWanted)))
				continue;
			Int best = -1;
			Real bestDist = sqr(900.0f);
			for (Int i = 0; i < numInfantry; ++i)
			{
				const ThingTemplate *kind = infantry[i]->getTemplate();
				if ((wantSniper ? !isSniperInfantry(kind) : !isRocketInfantry(kind)) || !contain->isValidContainerFor(infantry[i], TRUE))
					continue;
				const Real d = wingDist(*infantry[i]->getPosition(), *ride.car->getPosition());
				if (d < bestDist)
				{
					bestDist = d;
					best = i;
				}
			}
			if (best < 0)
			{
				if (!missing)
					missing = wantSniper ? 1 : 2;
				missingRockets += wantSniper ? 0 : min(ride.room, ride.wanted - ride.rockets);
				continue;
			}
			Object *unit = infantry[best];
			infantry[best] = infantry[--numInfantry];
			if (unit->getTeam() != m_player->getDefaultTeam())
				unit->setTeam(m_player->getDefaultTeam());
			unit->getAI()->aiEnter(ride.car, CMD_FROM_AI);
			--ride.room;
			if (wantSniper)
				ride.sniper = TRUE;
			else
				++ride.rockets;
			if (!waitForCrew && m_crewTraineeType && unit->getTemplate() == m_crewTraineeType && unit->getID() >= m_crewTraineeFloor)
				m_crewTraineeType = nullptr;
			if (TheGlobalData->m_aiTrace)
				printf("GX_CREW_ENTER %u %d %d %s %d %s\n", now, me, int(unit->getID()), unit->getTemplate()->getName().str(),
				       int(ride.car->getID()), ride.car->getTemplate()->getName().str());
			if (!wantSniper && ride.rockets < ride.wanted)
				--pass;	// the next rocket soldier
		}
	}

	// A player sends no empty Humvee: it waits up to 45 seconds while soldiers are trained or walk to it.
	for (auto it = m_crewWaits.begin(); it != m_crewWaits.end();)
		it = TheGameLogic->findObjectByID(it->first) ? std::next(it) : m_crewWaits.erase(it);
	for (Int r = 0; waitForCrew && r < numRides; ++r)
	{
		const Ride &ride = rides[r];
		const UnsignedInt since = m_crewWaits.emplace(ride.car->getID(), now).first->second;
		if (ride.aboard < 2 && (ride.rockets > ride.aboard || (m_crewTraineeType && now < m_crewOrdered + 30u * LOGICFRAMES_PER_SECOND)) && now - since < CREW_WAIT)
			fetchCrew(ride.car);
	}

	// Nobody idle to ride along: train the cheapest of the kind missing, one at a time or until the seats are taken.
	if (!missing || (waitForCrew ? now < m_crewOrdered + 3u * LOGICFRAMES_PER_SECOND : trainee || now < m_crewOrdered + 20u * LOGICFRAMES_PER_SECOND) ||
	    m_player->getMoney()->countMoney() < (waitForCrew ? 600 : 800))
		return;
	const Bool sniperMissing = missing == 1;
	const ThingTemplate *cheapest = nullptr;
	for (const ThingTemplate *t = TheThingFactory->firstTemplate(); t; t = t->friend_getNextTemplate())
		if (t->isKindOf(KINDOF_INFANTRY) && !t->isKindOf(KINDOF_HERO) && m_player->canBuild(t) &&
		    (sniperMissing ? isSniperInfantry(t) : isRocketInfantry(t)) && findFactory(t, true) &&
		    (!cheapest || t->calcCostToBuild(m_player) < cheapest->calcCostToBuild(m_player)))
			cheapest = t;
	const ObjectID floor = TheGameLogic->getObjectIDCounter();
	Int count = 1;
	if (waitForCrew && cheapest)
	{
		Int queued = 0;
		for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
			if (const ProductionUpdateInterface *production = o->getControllingPlayer() == m_player ? o->getProductionUpdateInterface() : nullptr)
				queued += production->countUnitTypeInQueue(cheapest);
		const Int affordable = Int(m_player->getMoney()->countMoney()) / max(1, cheapest->calcCostToBuild(m_player));
		count = min(affordable, (sniperMissing ? 1 : min(missingRockets, 3 * max(1, barracks))) - queued);
	}
	if (cheapest && count > 0 && queueMaverickDefaultTeamUnit(cheapest, !waitForCrew, count))
	{
		if (!waitForCrew || !trainee || m_crewTraineeType != cheapest)
			m_crewTraineeFloor = floor;
		m_crewOrdered = now;
		m_crewTraineeType = cheapest;
		if (TheGlobalData->m_aiTrace)
			printf("GX_CREW_TRAIN %u %d %s %d %d\n", now, me, cheapest->getName().str(), cars, numRides);
	}
}

namespace
{
Bool civilianBuilding(const Object *b)
{
	const AsciiString &side = b->getTemplate()->getDefaultOwningSide();
	return side.isEmpty() || !side.compareNoCase("Civilian");
}

Bool enemyGroundNear(const Player *player, const Coord3D &at, Real reach)
{
	const Int me = player->getPlayerIndex();
	for (const Object *e = TheGameLogic->getFirstObject(); e; e = e->getNextObject())
		if (!e->isEffectivelyDead() && e->isKindOf(KINDOF_CAN_ATTACK) && !e->isKindOf(KINDOF_AIRCRAFT) &&
		    !e->isKindOf(KINDOF_DOZER) && !e->isKindOf(KINDOF_HARVESTER) &&
		    player->getRelationship(e->getTeam()) == ENEMIES && maverickKnowsAbout(e, me) &&
		    wingDist(*e->getPosition(), at) <= sqr(reach))
			return TRUE;
	return FALSE;
}
}

// See AI_RULES_GARRISON_HOPS. Bunkers and the Internet Center are left to the scripts.
Bool AIPlayer::scriptGarrisonAllowed(const Object *leader, const Object *building) const
{
	if (!TheGameLogic->followsAIRules(AI_RULES_GARRISON_HOPS) || !(isMaverickAI() || isRushAI()) ||
	    TheGameLogic->isInSinglePlayerGame() || !m_baseCenterSet || !leader || !civilianBuilding(building))
		return TRUE;
	const Coord3D &at = *building->getPosition();
	if (wingDist(*leader->getPosition(), at) > sqr(600.0f))
		return FALSE;
	const Real home = wingDist(at, m_baseCenter);
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		Player *p = ThePlayerList->getNthPlayer(i);
		Coord3D there;
		if (p && p != m_player && p->hasAnyObjects() && m_player->getRelationship(p->getDefaultTeam()) == ENEMIES &&
		    maverickStartPositionLoc(p->getMpStartIndex(), &there) && wingDist(at, there) <= home)
			return FALSE;
	}
	return !enemyGroundNear(m_player, at, 350.0f);
}

// Out of a civilian building after two quiet minutes, to the army.
void AIPlayer::leaveCivilianBuildings()
{
	if (!(isMaverickAI() || isRushAI()) || TheGameLogic->isInSinglePlayerGame())
		return;
	const UnsignedInt now = TheGameLogic->getFrame();
	for (Int h = 0; h < MAX_GARRISON_STAYS; ++h)
	{
		const Object *unit = m_garrisonStays[h].unit != INVALID_ID ? TheGameLogic->findObjectByID(m_garrisonStays[h].unit) : nullptr;
		if (!unit || unit->isEffectivelyDead() || !unit->getContainedBy())
			m_garrisonStays[h].unit = INVALID_ID;
	}
	Team *army = m_player->getDefaultTeam();
	for (Object *unit = TheGameLogic->getFirstObject(); unit; unit = unit->getNextObject())
	{
		Object *b = unit->getContainedBy();
		if (!b || unit->getControllingPlayer() != m_player || unit->isEffectivelyDead() || !unit->isKindOf(KINDOF_INFANTRY) ||
		    !b->isKindOf(KINDOF_STRUCTURE) || !civilianBuilding(b) || unit->getTeam() == army ||
		    !strstr(unit->getTeam()->getPrototype()->getName().str(), "Garrison"))
			continue;
		if (TheGameLogic->followsAIRules(AI_RULES_GARRISONS_STAY) && (isRocketInfantry(unit->getTemplate()) || isSniperInfantry(unit->getTemplate())) &&
		    wingDist(*b->getPosition(), m_baseCenter) <= sqr(m_baseRadius * 2.5f) && garrisonFront(*b->getPosition(), 400.0f) >= 0)
			continue;
		Int slot = -1, free = -1;
		for (Int h = 0; h < MAX_GARRISON_STAYS && slot < 0; ++h)
		{
			if (m_garrisonStays[h].unit == unit->getID())
				slot = h;
			else if (free < 0 && m_garrisonStays[h].unit == INVALID_ID)
				free = h;
		}
		if (slot < 0)
		{
			if (free >= 0)
			{
				m_garrisonStays[free].unit = unit->getID();
				m_garrisonStays[free].since = now;
			}
			continue;
		}
		if (now < m_garrisonStays[slot].since + 120u * LOGICFRAMES_PER_SECOND || enemyGroundNear(m_player, *b->getPosition(), 500.0f) ||
		    !unit->getAI())
			continue;
		unit->getAI()->aiExit(b, CMD_FROM_AI);
		unit->setTeam(army);
		m_garrisonStays[slot].unit = INVALID_ID;
		if (TheGlobalData->m_aiTrace)
			printf("GX_GARRISON_HOP %u %d %d %s %d %s %u\n", now, m_player->getPlayerIndex(), int(unit->getID()),
			       unit->getTemplate()->getName().str(), int(b->getID()), b->getTemplate()->getName().str(),
			       (now - m_garrisonStays[slot].since) / LOGICFRAMES_PER_SECOND);
	}
}
