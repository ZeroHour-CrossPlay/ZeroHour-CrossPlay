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

// AIPlayerTargetChoice.cpp ////////////////////////////////////////////////////////////////////////
// Which enemy each fighting unit shoots at, as the people who beat EA's Hard AI choose.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"
#include "GameLogic/PartitionManager.h"
#include "GameLogic/Weapon.h"

using namespace MaverickAI;

namespace
{
// Health a unit's weapons take from the target per logic frame, after the target's armor: what it is good against.
Real shareOfHealthPerFrame(Object *unit, Object *target)
{
	const BodyModuleInterface *body = target->getBodyModule();
	if (!body || body->getHealth() <= 0.0f)
		return 0.0f;
	const Bool air = target->isAirborneTarget();
	const WeaponBonus plain;
	Real best = 0.0f;
	for (Int slot = 0; slot < WEAPONSLOT_COUNT; ++slot)
	{
		Weapon *w = unit->getWeaponInWeaponSlot((WeaponSlotType)slot);
		if (!w)
			continue;
		const Int anti = w->getAntiMask();
		if (air ? !(anti & WEAPON_ANTI_AIRBORNE_VEHICLE) : !(anti & WEAPON_ANTI_GROUND))
			continue;
		const WeaponTemplate *t = w->getTemplate();
		const Int clip = t->getClipSize();
		const Real delay = Real(t->getDelayBetweenShots(plain));
		// A clip's reload counts against every shot in it, so a launcher is not rated like a machine gun.
		const Real perShot = clip > 0 ? (clip * delay + Real(t->getClipReloadTime(plain))) / clip : delay;
		best = max(best, w->estimateWeaponDamage(unit, target) / max(perShot, 1.0f));
	}
	// Remaining health, not full health: a hurt unit is quicker to finish, up to four times.
	return best / max(body->getHealth(), 0.25f * body->getMaxHealth());
}

// What killing this target is worth per frame of this unit's fire: its price times the share of its health the unit
// takes each frame. Long-range units and units shooting at our buildings count a quarter more.
Real targetValue(Object *unit, Object *target, const Player *player)
{
	const Real share = shareOfHealthPerFrame(unit, target);
	if (share <= 0.0f)
		return 0.0f;
	const Player *owner = target->getControllingPlayer();
	Real value = Real(max(100, owner ? target->getTemplate()->calcCostToBuild(owner) : target->getTemplate()->friend_getBuildCost())) * share;
	if (!target->isKindOf(KINDOF_STRUCTURE) && !target->isKindOf(KINDOF_AIRCRAFT) && maverickGroundReach(target) >= 300.0f)
		value *= 1.25f;
	if (AIUpdateInterface *ai = target->getAI())
	{
		const Object *victim = ai->getCurrentVictim();
		if (victim && victim->isKindOf(KINDOF_STRUCTURE) && victim->getControllingPlayer() == player)
			value *= 1.25f;
	}
	return value;
}
}

// GeneralsX @feature ClaudeCode 26/12/2026 Janis: people who beat EA's Hard AI pick their targets. Their attack orders
// went at an $800 unit (median) that was mostly at full health, and 82% of those died within 15 s; of the units near
// the target it was the most expensive one twice as often as by chance, and a long-range one 55% of the time against
// 38%. People also set the units at what they are good against (Quad Cannons at infantry, tanks and rocket soldiers at
// vehicles). Every half second each of our fighting ground units now weighs the enemies in its reach by the value it
// destroys per second of its fire: the target's price times the share of its health the unit's weapons take, after the
// target's armor. A unit switches only to a clearly better target and at most every two seconds.
void AIPlayer::chooseTargets()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	const Int me = m_player->getPlayerIndex();
	for (Object *unit = TheGameLogic->getFirstObject(); unit; unit = unit->getNextObject())
	{
		if (unit->getControllingPlayer() != m_player || unit->isEffectivelyDead() || unit->isContained() ||
		    unit->isKindOf(KINDOF_STRUCTURE) || unit->isKindOf(KINDOF_AIRCRAFT) || unit->isKindOf(KINDOF_DOZER) ||
		    unit->isKindOf(KINDOF_HARVESTER) || unit->isKindOf(KINDOF_DRONE) || unit->isKindOf(KINDOF_PROJECTILE) ||
		    !unit->isKindOf(KINDOF_CAN_ATTACK) || !unit->isAbleToAttack() || maverickIsBound(unit))
			continue;
		const ObjectID id = unit->getID();
		if (id == m_capturerID || id == m_hijackerID || id == m_scoutID[0] || id == m_scoutID[1] || isOnOwnJob(id))
			continue;
		AIUpdateInterface *ai = unit->getAI();
		if (!ai)
			continue;
		Object *victim = ai->getCurrentVictim();
		// A unit on its way somewhere (regrouping, retreating, rallying) keeps going; a base defense under siege
		// stays the target the siege picked.
		if (!victim && !ai->isIdle())
			continue;
		if (victim && victim->isKindOf(KINDOF_FS_BASE_DEFENSE))
			continue;
		std::map<ObjectID, UnsignedInt>::iterator last = m_targetSwitched.find(id);
		if (last != m_targetSwitched.end() && now - last->second < 2u * LOGICFRAMES_PER_SECOND)
			continue;
		const Real reach = maverickAttackRange(unit);
		if (reach <= 0.0f)
			continue;

		Object *best = nullptr;
		Real bestValue = 0.0f;
		Real current = 0.0f;
		// From AI_RULES_ECONOMY_TARGETS: the enemy's income in reach, and whether anything armed reaches this unit.
		const Bool economy = TheGameLogic->followsAIRules(AI_RULES_ECONOMY_TARGETS);
		Object *income = nullptr;
		Bool threatened = FALSE;
		ObjectIterator *iter = ThePartitionManager->iterateObjectsInRange(unit, reach + 25.0f, FROM_BOUNDINGSPHERE_2D, nullptr, ITER_SORTED_NEAR_TO_FAR);
		MemoryPoolObjectHolder holder(iter);
		for (Object *enemy = iter->first(); enemy; enemy = iter->next())
		{
			if (economy && !enemy->isEffectivelyDead() && !enemy->isKindOf(KINDOF_PROJECTILE) &&
			    m_player->getRelationship(enemy->getTeam()) == ENEMIES && maverickKnowsAbout(enemy, me))
			{
				const Real threat = maverickThreatReach(enemy, *unit->getPosition());
				if (threat > 0.0f && !enemy->isKindOf(KINDOF_DOZER) && !enemy->isKindOf(KINDOF_HARVESTER) &&
				    wingDist(*enemy->getPosition(), *unit->getPosition()) <= sqr(threat + 50.0f))
					threatened = TRUE;
				if (!income && enemy->isKindOf(KINDOF_STRUCTURE) && !enemy->testStatus(OBJECT_STATUS_SOLD) &&
				    (enemy->isKindOf(KINDOF_FS_SUPPLY_CENTER) || enemy->isKindOf(KINDOF_CASH_GENERATOR) ||
				     enemy->getTemplate()->getName() == "TechOilDerrick") &&
				    !TheGameLogic->isNoRushProtected(enemy, m_player) &&
				    unit->getAbleToAttackSpecificObject(ATTACK_NEW_TARGET, enemy, CMD_FROM_AI) == ATTACKRESULT_POSSIBLE)
					income = enemy;
			}
			if (enemy->isEffectivelyDead() || enemy->isKindOf(KINDOF_STRUCTURE) || enemy->isKindOf(KINDOF_PROJECTILE) ||
			    enemy->isKindOf(KINDOF_MINE) || m_player->getRelationship(enemy->getTeam()) != ENEMIES ||
			    !maverickKnowsAbout(enemy, me) || TheGameLogic->isNoRushProtected(enemy, m_player) ||
			    unit->getAbleToAttackSpecificObject(ATTACK_NEW_TARGET, enemy, CMD_FROM_AI) != ATTACKRESULT_POSSIBLE)
				continue;
			Real value = targetValue(unit, enemy, m_player);
			// A worker, truck or dozer costs the enemy its price and the income it would have brought.
			if (economy && (enemy->isKindOf(KINDOF_HARVESTER) || enemy->isKindOf(KINDOF_DOZER)))
				value *= 3.0f;
			if (enemy == victim)
				current = value;
			// Nearest first, so a tie keeps the nearer one.
			if (value > bestValue)
			{
				bestValue = value;
				best = enemy;
			}
		}
		// Nothing armed reaches it and no unit to shoot: the enemy's income in reach, before any other building.
		const Bool victimIsIncome = victim && victim->isKindOf(KINDOF_STRUCTURE) &&
		    (victim->isKindOf(KINDOF_FS_SUPPLY_CENTER) || victim->isKindOf(KINDOF_CASH_GENERATOR) ||
		     victim->getTemplate()->getName() == "TechOilDerrick");
		if (!best && income && !threatened && !victimIsIncome && (!victim || victim->isKindOf(KINDOF_STRUCTURE)))
		{
			ai->aiAttackObject(income, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
			m_targetSwitched[id] = now;
			if (TheGlobalData->m_aiTrace)
				printf("GX_TARGET_INCOME %u %d %d %s %d %s\n", now, me, int(id), unit->getTemplate()->getName().str(), int(income->getID()),
				       income->getTemplate()->getName().str());
			continue;
		}
		// Switch only for a clearly better target: half as much again as the current one, which keeps the group on
		// the unit it is already killing. A building being shot at gives way to any unit worth shooting.
		if (!best || best == victim || (victim && !victim->isKindOf(KINDOF_STRUCTURE) && bestValue < 1.5f * current))
			continue;
		ai->aiAttackObject(best, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
		m_targetSwitched[id] = now;
		if (TheGlobalData->m_aiTrace)
			printf("GX_TARGET %u %d %d %s %d %s %.2f %.2f\n", now, me, int(id), unit->getTemplate()->getName().str(), int(best->getID()),
			       best->getTemplate()->getName().str(), bestValue * LOGICFRAMES_PER_SECOND, current * LOGICFRAMES_PER_SECOND);
	}
	if (m_targetSwitched.size() > 256)
		for (std::map<ObjectID, UnsignedInt>::iterator it = m_targetSwitched.begin(); it != m_targetSwitched.end();)
			if (now - it->second > 30u * LOGICFRAMES_PER_SECOND)
				m_targetSwitched.erase(it++);
			else
				++it;
}

// Called from the building's body as it loses health: keeps the latest hit of each attacker for defendBuildings.
void AIPlayer::onBuildingHit(Object *building, ObjectID attacker)
{
	if (!TheGameLogic->followsAIRules(AI_RULES_DEFEND_BUILDINGS) || !isMaverickAI() ||
	    (!building->isKindOf(KINDOF_STRUCTURE) && !TheGameLogic->followsAIRules(AI_RULES_PROTECT_WORKERS)))
		return;
	// From the worker rule on, fields and other things that are not units call no defenders.
	if (TheGameLogic->followsAIRules(AI_RULES_PROTECT_WORKERS))
	{
		const Object *source = TheGameLogic->findObjectByID(attacker);
		if (!source || !source->getAI())
			return;
	}
	for (BuilderTrip &trip : m_builderTrips)
		if (trip.builder == building->getID())
			trip.attacker = attacker;
	rememberHit(building, attacker);
}

void AIPlayer::rememberHit(const Object *building, ObjectID attacker)
{
	const UnsignedInt now = TheGameLogic->getFrame();
	for (size_t i = 0; i < m_buildingHits.size(); ++i)
		if (m_buildingHits[i].attacker == attacker)
		{
			m_buildingHits[i].building = building->getID();
			m_buildingHits[i].frame = now;
			return;
		}
	if (m_buildingHits.size() < 32)
	{
		BuildingHit hit = { attacker, building->getID(), now };
		m_buildingHits.push_back(hit);
	}
}

// GeneralsX @feature ClaudeCode 26/12/2026 Janis: an enemy shooting at our buildings is met by the units at home and
// those of ours nearby, nearest first, until they outweigh the enemy force around it by half again. A unit already
// shooting at another unit keeps fighting; one sent goes for that attacker (or to the building, if the attacker
// cannot be seen) and is not sent again for five seconds.
void AIPlayer::defendBuildings()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	const Int me = m_player->getPlayerIndex();
	for (size_t i = 0; i < m_buildingHits.size();)
	{
		const BuildingHit &hit = m_buildingHits[i];
		Object *attacker = TheGameLogic->findObjectByID(hit.attacker);
		Object *building = TheGameLogic->findObjectByID(hit.building);
		if (now - hit.frame > 4u * LOGICFRAMES_PER_SECOND || !attacker || attacker->isEffectivelyDead() || !building ||
		    building->isEffectivelyDead() || m_player->getRelationship(attacker->getTeam()) != ENEMIES)
		{
			m_buildingHits.erase(m_buildingHits.begin() + i);
			continue;
		}
		++i;
	}
	for (size_t h = 0; h < m_buildingHits.size(); ++h)
	{
		Object *attacker = TheGameLogic->findObjectByID(m_buildingHits[h].attacker);
		Object *building = TheGameLogic->findObjectByID(m_buildingHits[h].building);
		const Bool seen = maverickKnowsAbout(attacker, me);
		// Jets strike and leave: only a helicopter or plane in sight is worth meeting, by units that can hit it.
		const Bool flying = attacker->isKindOf(KINDOF_AIRCRAFT);
		if (flying && !seen)
			continue;
		// From 287: planes a power calls in (strikes, drops, barrages) pass on a fixed path and are gone in seconds.
		if (flying && attacker->isKindOf(KINDOF_IGNORED_IN_GUI) && TheGameLogic->followsAIRules(AI_RULES_TUNNEL_ANTI_AIR))
			continue;
		// From 287: a player sees the incoming shells or missiles and where they come from, so units go there and
		// find the artillery instead of waiting at the building it shells.
		const Bool towardShots = !seen && TheGameLogic->followsAIRules(AI_RULES_TUNNEL_ANTI_AIR);
		const Coord3D &at = seen ? *attacker->getPosition() : *building->getPosition();
		Real ours = 0.0f, theirs = 0.0f;
		localGroundPower(m_player, at, 450.0f, &ours, &theirs);
		if (theirs <= 0.0f)
			theirs = Real(max(100, attacker->getTemplate()->friend_getBuildCost()));
		// Those already on it count toward the force.
		Real sent = 0.0f;
		Object *pick[64];
		Real pickSqr[64];
		Int picks = 0;
		for (Object *unit = TheGameLogic->getFirstObject(); unit; unit = unit->getNextObject())
		{
			if (unit->getControllingPlayer() != m_player || unit->isEffectivelyDead() || unit->isContained() ||
			    unit->isKindOf(KINDOF_STRUCTURE) || unit->isKindOf(KINDOF_AIRCRAFT) || unit->isKindOf(KINDOF_DOZER) ||
			    unit->isKindOf(KINDOF_HARVESTER) || unit->isKindOf(KINDOF_DRONE) || !unit->isKindOf(KINDOF_CAN_ATTACK) ||
			    !unit->isAbleToAttack() || maverickIsBound(unit) || !unit->getAI())
				continue;
			const ObjectID id = unit->getID();
			if (id == m_capturerID || id == m_hijackerID || id == m_scoutID[0] || id == m_scoutID[1] || isOnOwnJob(id) || isTakingOil(unit))
				continue;
			const BodyModuleInterface *body = unit->getBodyModule();
			const Real worth = Real(max(100, unit->getTemplate()->friend_getBuildCost())) *
			    (body && body->getMaxHealth() > 0.0f ? body->getHealth() / body->getMaxHealth() : 1.0f);
			const Object *victim = unit->getAI()->getCurrentVictim();
			if (victim == attacker)
			{
				sent += worth;
				continue;
			}
			std::map<ObjectID, UnsignedInt>::iterator last = m_defenderSent.find(id);
			if (last != m_defenderSent.end() && now - last->second < 5u * LOGICFRAMES_PER_SECOND)
				continue;
			if (victim && !victim->isKindOf(KINDOF_STRUCTURE))
				continue;
			// It fights better from the Humvee it is about to reach.
			const Object *ride = TheGameLogic->followsAIRules(AI_RULES_HUMVEES_WAIT_FOR_CREW) && unit->getAI()->getAIStateType() == AI_ENTER ? unit->getAI()->getEnterTarget() : nullptr;
			if (ride && ride->isKindOf(KINDOF_VEHICLE) && wingDist(*ride->getPosition(), *unit->getPosition()) < sqr(250.0f))
				continue;
			const Real dSqr = wingDist(*unit->getPosition(), at);
			const Bool home = wingDist(*unit->getPosition(), m_baseCenter) <= sqr(m_baseRadius * 2.5f);
			if ((!home && dSqr > sqr(1500.0f)) ||
			    (seen && unit->getAbleToAttackSpecificObject(ATTACK_NEW_TARGET, attacker, CMD_FROM_AI) < ATTACKRESULT_POSSIBLE_AFTER_MOVING) ||
			    (flying && !maverickTemplateCanAttackAir(unit->getTemplate())))
				continue;
			// Keep the 64 nearest.
			Int slot = picks < 64 ? picks++ : -1;
			if (slot < 0)
			{
				slot = 0;
				for (Int k = 1; k < 64; ++k)
					if (pickSqr[k] > pickSqr[slot])
						slot = k;
				if (pickSqr[slot] <= dSqr)
					continue;
			}
			pick[slot] = unit;
			pickSqr[slot] = dSqr;
		}
		Int ordered = 0;
		while (sent < 1.5f * theirs && picks > 0)
		{
			Int nearest = 0;
			for (Int k = 1; k < picks; ++k)
				if (pickSqr[k] < pickSqr[nearest])
					nearest = k;
			Object *unit = pick[nearest];
			pick[nearest] = pick[--picks];
			pickSqr[nearest] = pickSqr[picks];
			if (seen)
				unit->getAI()->aiAttackObject(attacker, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
			else
				unit->getAI()->aiAttackMoveToPosition(towardShots ? attacker->getPosition() : building->getPosition(), NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
			m_defenderSent[unit->getID()] = now;
			m_targetSwitched[unit->getID()] = now;
			const BodyModuleInterface *body = unit->getBodyModule();
			sent += Real(max(100, unit->getTemplate()->friend_getBuildCost())) *
			    (body && body->getMaxHealth() > 0.0f ? body->getHealth() / body->getMaxHealth() : 1.0f);
			++ordered;
		}
		if (ordered && TheGlobalData->m_aiTrace)
			printf("GX_DEFEND %u %d %d %s %d %s %d %d %.0f %.0f\n", now, me, int(attacker->getID()), attacker->getTemplate()->getName().str(),
			       int(building->getID()), building->getTemplate()->getName().str(), ordered, int(seen), sent, theirs);
	}
	if (m_defenderSent.size() > 256)
		for (std::map<ObjectID, UnsignedInt>::iterator it = m_defenderSent.begin(); it != m_defenderSent.end();)
			if (now - it->second > 30u * LOGICFRAMES_PER_SECOND)
				m_defenderSent.erase(it++);
			else
				++it;
}
