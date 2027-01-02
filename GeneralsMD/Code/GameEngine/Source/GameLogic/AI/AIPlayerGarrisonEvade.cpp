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

// AIPlayerGarrisonEvade.cpp ////////////////////////////////////////////////////////////////////////
// @feature TigerWare 31/12/2026 Janis: soldiers leave a building only at the last moment, for what clears it coming at it
// (Dragon Tank, Toxin Tractor, Microwave Tank) or a flash-bang or toxin shell on its way. The attack ends with nobody
// inside, and they go back in, sooner when a sniper waits outside. Others of ours nearby go for what drives them out.
// @bugfix TigerWare 01/01/2027 Janis: they popped in and out twice a second. The quickest players online go back
// into a building after 1.6 seconds and are out again after 1.8; half of them take 11 and 7.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"
#include "GameLogic/PartitionManager.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/ContainModule.h"
#include "GameLogic/Module/UpdateModule.h"

using namespace MaverickAI;

namespace
{
// A different delay each time, as a person has.
UnsignedInt frames(Real least, Real most, ObjectID building)
{
	const UnsignedInt spread = UnsignedInt((most - least) * LOGICFRAMES_PER_SECOND);
	return UnsignedInt(least * LOGICFRAMES_PER_SECOND) + (TheGameLogic->getFrame() * 7u + UnsignedInt(building) * 13u) % spread;
}

const Weapon *clearingWeapon(const Object *unit)
{
	const Int slot = unit ? maverickClearingSlot(unit) : -1;
	return slot >= 0 ? unit->getWeaponInWeaponSlot((WeaponSlotType)slot) : nullptr;
}

// A flash-bang, a toxin shell or the like, fired at this building.
Bool isClearingShell(Object *o, const Object *building)
{
	ProjectileUpdateInterface *shell = o->isKindOf(KINDOF_PROJECTILE) ? o->getProjectileUpdateInterface() : nullptr;
	Object *launcher = shell ? TheGameLogic->findObjectByID(shell->projectileGetLauncherID()) : nullptr;
	const Weapon *weapon = clearingWeapon(launcher);
	if (!weapon || !weapon->getTemplate()->getProjectileTemplate() ||
	    !o->getTemplate()->isEquivalentTo(weapon->getTemplate()->getProjectileTemplate()))
		return FALSE;
	return shell->projectileTargetID() == building->getID() ||
	    (launcher->getAI() && launcher->getAI()->getCurrentVictim() == building);
}

// Close enough to clear the building, and attacking or driving at it. Ranger grenades and artillery count once they fire.
Bool comesToClear(const Object *enemy, const Object *building)
{
	if (enemy->isKindOf(KINDOF_AIRCRAFT) || !(enemy->isKindOf(KINDOF_VEHICLE) || enemy->isKindOf(KINDOF_INFANTRY)) || !enemy->getAI() ||
	    maverickClearingSlot(enemy) != PRIMARY_WEAPON)
		return FALSE;
	const Real reach = clearingWeapon(enemy)->getAttackRange(enemy);
	const Coord3D &at = *enemy->getPosition(), &to = *building->getPosition();
	const Real edge = reach + 60.0f + building->getGeometryInfo().getBoundingCircleRadius();
	const Real d = wingDist(at, to);
	if (reach >= 300.0f || d > sqr(edge))
		return FALSE;
	const Object *victim = enemy->getAI()->getCurrentVictim();
	if (victim)
		return victim == building;
	if (!enemy->getAI()->isMoving() || d <= 1.0f)
		return FALSE;
	const Coord3D *facing = enemy->getUnitDirectionVector2D();
	return (facing->x * (to.x - at.x) + facing->y * (to.y - at.y)) >= 0.85f * WWMath::Sqrtf(d);
}
}

void AIPlayer::evadeGarrisonClearers()
{
	if (!TheGameLogic->followsAIRules(AI_RULES_GARRISONS_STAY) || TheGameLogic->isInSinglePlayerGame())
		return;
	const UnsignedInt now = TheGameLogic->getFrame();
	const Int me = m_player->getPlayerIndex();
	const UnsignedInt tick = now + 3 * me;
	if (tick % 5 != 0)
		return;
	if (tick % 30 == 0)
	{
		Int held = 0;
		for (Object *b = TheGameLogic->getFirstObject(); b && held < 16; b = b->getNextObject())
		{
			const ContainModuleInterface *contain = b->getControllingPlayer() == m_player && b->isKindOf(KINDOF_STRUCTURE) ? b->getContain() : nullptr;
			if (contain && contain->isGarrisonable() && !contain->isImmuneToClearBuildingAttacks() && contain->getContainCount() > 0 && !b->isEffectivelyDead())
				m_heldBuildings[held++] = b->getID();
		}
		while (held < 16)
			m_heldBuildings[held++] = INVALID_ID;
	}

	const Bool paced = TheGameLogic->followsAIRules(AI_RULES_HUMAN_PACED_GARRISONS);

	// Back in, as soon as the attack on the empty building ended.
	for (GarrisonEvade &evade : m_garrisonEvades)
	{
		if (evade.building == INVALID_ID || now < evade.leftAt + 10u)
			continue;
		Object *b = TheGameLogic->findObjectByID(evade.building);
		ContainModuleInterface *contain = b && !b->isEffectivelyDead() ? b->getContain() : nullptr;
		Int outside = 0;
		Bool sniped = FALSE;
		for (Int i = 0; i < evade.count; ++i)
		{
			const Object *man = TheGameLogic->findObjectByID(evade.men[i]);
			outside += man && !man->isEffectivelyDead() && !man->isContained();
		}
		if (!contain || !outside || now > evade.leftAt + (paced ? 450u : 300u) || m_player->getRelationship(b->getTeam()) == ENEMIES)
		{
			evade.building = INVALID_ID;
			continue;
		}
		if (evade.returning)
			continue;
		Bool shell = FALSE, attacked = FALSE;
		ObjectIterator *iter = ThePartitionManager->iterateObjectsInRange(b, 500.0f, FROM_CENTER_2D, nullptr, ITER_SORTED_NEAR_TO_FAR);
		MemoryPoolObjectHolder holder(iter);
		for (Object *e = iter->first(); e; e = iter->next())
		{
			if (e->isEffectivelyDead() || m_player->getRelationship(e->getTeam()) != ENEMIES)
				continue;
			shell = shell || isClearingShell(e, b);
			sniped = sniped || (maverickIsSniper(e->getTemplate()) && maverickKnowsAbout(e, me) &&
			    wingDist(*e->getPosition(), *b->getPosition()) <= sqr(maverickAttackRange(e) + 50.0f));
			attacked = attacked || (e->getID() == evade.threat && e->getAI() && e->getAI()->getCurrentVictim() == b);
		}
		if (shell || (attacked && !sniped && now < evade.leftAt + (paced ? 240u : 60u)) ||
		    (paced && now < (sniped ? evade.leftAt + 45u : evade.backFrom)))
			continue;
		evade.returning = TRUE;
		m_garrisonAlarms[evade.building].calmUntil = now + frames(1.5f, 3.0f, evade.building);
		for (Int i = 0; i < evade.count; ++i)
		{
			Object *man = TheGameLogic->findObjectByID(evade.men[i]);
			if (man && !man->isEffectivelyDead() && !man->isContained() && man->getAI() && contain->isValidContainerFor(man, TRUE))
				man->getAI()->aiEnter(b, CMD_FROM_AI);
		}
		if (TheGlobalData->m_aiTrace)
			printf("GX_GARRISON_RETURN %u %d %d %d of %d after %u%s\n", now, me, int(b->getID()), outside, evade.count, now - evade.leftAt,
			       sniped ? " sniper" : "");
	}

	// Out, unless a sniper or a stronger crowd waits outside.
	for (ObjectID id : m_heldBuildings)
	{
		Object *b = id != INVALID_ID ? TheGameLogic->findObjectByID(id) : nullptr;
		ContainModuleInterface *contain = b && !b->isEffectivelyDead() && b->getControllingPlayer() == m_player ? b->getContain() : nullptr;
		if (!contain || contain->getContainCount() == 0)
			continue;
		const Object *threat = nullptr;
		Int others = 0;
		ObjectIterator *iter = ThePartitionManager->iterateObjectsInRange(b, 500.0f, FROM_CENTER_2D, nullptr, ITER_SORTED_NEAR_TO_FAR);
		MemoryPoolObjectHolder holder(iter);
		for (Object *e = iter->first(); e; e = iter->next())
		{
			if (e->isEffectivelyDead() || m_player->getRelationship(e->getTeam()) != ENEMIES)
				continue;
			if (isClearingShell(e, b))
				threat = TheGameLogic->findObjectByID(e->getProjectileUpdateInterface()->projectileGetLauncherID());
			if (!e->isKindOf(KINDOF_CAN_ATTACK) || e->isKindOf(KINDOF_STRUCTURE) || e->isKindOf(KINDOF_PROJECTILE) || !maverickKnowsAbout(e, me))
				continue;
			if (!threat && comesToClear(e, b))
				threat = e;
			const Real reach = maverickGroundReach(e);
			if (reach > 0.0f && wingDist(*e->getPosition(), *b->getPosition()) <= sqr(reach + 50.0f))
				others += maverickIsSniper(e->getTemplate()) ? 100 : 1;
		}
		if (!threat)
			continue;
		// The one that throws grenades may stand in a building or a vehicle itself.
		rememberHit(b, threat->getContainedBy() ? threat->getContainedBy()->getID() : threat->getID());
		if (others > Int(contain->getContainCount()) + 1)
			continue;
		if (paced)
		{
			GarrisonAlarm &alarm = m_garrisonAlarms[id];
			if (now > alarm.last + 2u * LOGICFRAMES_PER_SECOND)
				alarm.since = now + frames(0.3f, 0.8f, id);	// noticed
			alarm.last = now;
			if (now < alarm.since || now < alarm.calmUntil)
				continue;
		}
		GarrisonEvade *evade = nullptr;
		for (GarrisonEvade &e : m_garrisonEvades)
			if (e.building == id || (e.building == INVALID_ID && !evade))
				evade = &e;
		if (!evade || (evade->building == id && now < evade->leftAt + LOGICFRAMES_PER_SECOND / 2))
			continue;
		*evade = GarrisonEvade();
		const ContainedItemsList *items = contain->getContainedItemsList();
		for (ContainedItemsList::const_iterator it = items->begin(); it != items->end() && evade->count < 10; ++it)
			if ((*it)->getAI() && (*it)->getControllingPlayer() == m_player)
				evade->men[evade->count++] = (*it)->getID();
		evade->building = id;
		evade->threat = threat->getID();
		evade->leftAt = now;
		evade->backFrom = now + frames(1.5f, 2.5f, id);
		for (Int i = 0; i < evade->count; ++i)
			TheGameLogic->findObjectByID(evade->men[i])->getAI()->aiExit(b, CMD_FROM_AI);
		if (TheGlobalData->m_aiTrace)
			printf("GX_GARRISON_EVADE %u %d %d %s %s %d %d\n", now, me, int(id), b->getTemplate()->getName().str(),
			       threat->getTemplate()->getName().str(), evade->count, others);
	}
}
