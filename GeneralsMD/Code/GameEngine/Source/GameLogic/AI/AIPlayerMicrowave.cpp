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

// AIPlayerMicrowave.cpp ///////////////////////////////////////////////////////////////////////////
// GeneralsX @feature TigerWare 01/01/2027 Janis: late in the match one Microwave Tank drives behind the army and switches off
// the defenses it attacks. More than one did not pay.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"
#include "GameLogic/AIRecord.h"

using namespace MaverickAI;

Bool MaverickAI::isMicrowaveTank(const ThingTemplate *unit)
{
	return unit->getName().endsWith("TankMicrowave");
}

static Bool isWorkingDefense(Object *o, const Player *player)
{
	return o->isKindOf(KINDOF_FS_BASE_DEFENSE) && !o->isEffectivelyDead() && !o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) &&
	    player->getRelationship(o->getTeam()) == ENEMIES && maverickGroundReach(o) > 0.0f && maverickKnowsAbout(o, player->getPlayerIndex());
}

Bool AIPlayer::wantsMicrowaveTank() const
{
	if (TheGameLogic->getFrame() < 600u * LOGICFRAMES_PER_SECOND || !m_player->getSide().startsWith("America"))
		return FALSE;
	Int defenses = 0;
	for (Object *o = TheGameLogic->getFirstObject(); o && defenses < 2; o = o->getNextObject())
		defenses += isWorkingDefense(o, m_player);
	return defenses >= 2;
}

// The soldier nearest to an enemy building who can capture it.
Object *AIPlayer::capturerNear(const Coord3D &at) const
{
	Object *best = nullptr;
	Real nearest = sqr(750.0f);
	for (Object *unit = TheGameLogic->getFirstObject(); unit; unit = unit->getNextObject())
	{
		const ObjectID id = unit->getID();
		if (unit->getControllingPlayer() != m_player || unit->isEffectivelyDead() || unit->isContained() || !unit->getAI() || !unit->isKindOf(KINDOF_INFANTRY) ||
		    !unit->findSpecialPowerModuleInterface(SPECIAL_INFANTRY_CAPTURE_BUILDING) || activeCaptureTarget(unit) != INVALID_ID ||
		    unit->getAI()->getAIStateType() == AI_ENTER || id == m_capturerID || id == m_scoutID[0] || id == m_scoutID[1] || isOilCapturer(id) ||
		    (isOnOwnJob(id) && id != m_microwaveCapture.soldier))
			continue;
		const Real d = wingDist(*unit->getPosition(), at);
		if (d < nearest)
		{
			nearest = d;
			best = unit;
		}
	}
	return best;
}

// The most expensive enemy building beside our stronger army that a soldier can capture, away from working defenses.
Object *AIPlayer::buildingToCapture(const Coord3D &armyAt) const
{
	if (!captureUpgradeDone(m_player))
		return nullptr;
	Object *best = nullptr;
	Real bestValue = 0.0f;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		const Coord3D &at = *o->getPosition();
		if (!worthTaking(o, m_player) || !o->isKindOf(KINDOF_CAPTURABLE) || o->isKindOf(KINDOF_IMMUNE_TO_CAPTURE) || o->isEffectivelyDead() ||
		    wingDist(at, armyAt) > sqr(450.0f) || !maverickKnowsAbout(o, m_player->getPlayerIndex()) || TheGameLogic->isNoRushProtected(o, m_player))
			continue;
		const Real value = Real(o->getTemplate()->calcCostToBuild(o->getControllingPlayer())) * (o->getID() == m_microwaveCapture.building ? 1.5f : 1.0f);
		if (value <= bestValue)
			continue;
		Real ours, theirs;
		localGroundPower(m_player, at, 420.0f, &ours, &theirs);
		if (2.0f * theirs > ours)
			continue;
		Bool covered = FALSE;
		for (Object *defense = TheGameLogic->getFirstObject(); defense && !covered; defense = defense->getNextObject())
			covered = isWorkingDefense(defense, m_player) && wingDist(*defense->getPosition(), at) < sqr(maverickGroundReach(defense) + 40.0f);
		if (covered || !capturerNear(at))
			continue;
		best = o;
		bestValue = value;
	}
	return best;
}

// Its owner can't sell a building that the beam has switched off. The soldier waits for that, and the beam stays on until he is done.
Bool AIPlayer::captureWithMicrowave(Object *tank, const Object *army)
{
	if (!TheGameLogic->followsAIRules(AI_RULES_MICROWAVE_CAPTURES))
		return FALSE;
	Object *building = TheGameLogic->findObjectByID(m_microwaveCapture.building);
	const Object *soldier = TheGameLogic->findObjectByID(m_microwaveCapture.soldier);
	const Bool capturing = building && soldier && worthTaking(building, m_player) && activeCaptureTarget(soldier) == building->getID();
	if (!capturing)
		building = army && wingDist(*tank->getPosition(), *army->getPosition()) <= sqr(500.0f) ? buildingToCapture(*army->getPosition()) : nullptr;
	AIUpdateInterface *ai = tank->getAI();
	if (!building)
	{
		m_microwaveCapture = MicrowaveCapture();
		if (const Object *victim = ai->getCurrentVictim(); victim && m_player->getRelationship(victim->getTeam()) != ENEMIES)
			ai->aiIdle(CMD_FROM_AI);	// captured
		return FALSE;
	}
	m_microwaveCapture.building = building->getID();
	if (ai->getCurrentVictim() != building && ai->getGoalObject() != building)
	{
		ai->aiAttackObject(building, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
		if (TheGlobalData->m_aiTrace)
			printf("GX_MICROWAVE_CAPTURE %u %d %d %d %s\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), int(tank->getID()), int(building->getID()),
			       building->getTemplate()->getName().str());
	}
	if (capturing)
		return TRUE;
	Object *capturer = capturerNear(*building->getPosition());
	m_microwaveCapture.soldier = capturer->getID();
	if (building->isDisabledByType(DISABLED_SUBDUED) && TheActionManager->canCaptureBuilding(capturer, building, CMD_FROM_AI))
	{
		AIRecord::specialPowerAtObject(capturer->findSpecialPowerModuleInterface(SPECIAL_INFANTRY_CAPTURE_BUILDING), building, 0);
		return TRUE;
	}
	const Coord3D spot = maverickComputeOffsetToward(*building->getPosition(), *army->getPosition(), 150.0f);
	if (wingDist(*capturer->getPosition(), spot) > sqr(60.0f))
		capturer->getAI()->aiMoveToPosition(&spot, CMD_FROM_AI);
	return TRUE;
}

void AIPlayer::doMicrowaveTank()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	const Int me = m_player->getPlayerIndex();
	if (!TheGameLogic->followsAIRules(AI_RULES_NO_SPARE_UNITS) || !isMaverickAI() || isRushAI() || !m_baseCenterSet ||
	    TheGameLogic->isInSinglePlayerGame() || !m_player->getSide().startsWith("America") ||
	    (now < 600u * LOGICFRAMES_PER_SECOND && !TheGameLogic->followsAIRules(AI_RULES_MICROWAVE_CAPTURES)) ||
	    (now + 17 * me) % LOGICFRAMES_PER_SECOND != 0)
		return;
	Object *tank = nullptr;
	for (Object *o = TheGameLogic->getFirstObject(); o && !tank; o = o->getNextObject())
		if (o->getControllingPlayer() == m_player && !o->isEffectivelyDead() && o->getAI() && isMicrowaveTank(o->getTemplate()))
			tank = o;
	// A hurt one goes to be repaired.
	const Bool leaves = tank && (tank->getAI()->getAIStateType() == AI_DOCK || maverickHealthShare(tank) < 0.4f);
	if (!tank || leaves)
		m_microwaveCapture = MicrowaveCapture();
	if (!tank)
	{
		if ((now + 17 * me) % (20 * LOGICFRAMES_PER_SECOND) != 0 || !armyAwayFromHome(m_baseCenter) || !wantsMicrowaveTank())
			return;
		for (const ThingTemplate *t = TheThingFactory->firstTemplate(); t; t = t->friend_getNextTemplate())
			if (isMicrowaveTank(t) && m_player->canBuild(t) && findFactory(t, TRUE) && !waitsForFactory(t, FALSE) &&
			    ownedAndQueued(m_player, t) == 0 && spendableCash() >= 2u * UnsignedInt(t->calcCostToBuild(m_player)))
			{
				if (queueMaverickDefaultTeamUnit(t, FALSE) && TheGlobalData->m_aiTrace)
					printf("GX_MICROWAVE_BUY %u %d\n", now, me);
				return;
			}
		return;
	}
	if (leaves)
		return;
	AIUpdateInterface *ai = tank->getAI();
	Object *army = armyAwayFromHome(*tank->getPosition());
	if (captureWithMicrowave(tank, army))
		return;
	if (!army)
		return;
	const Coord3D &at = *tank->getPosition();
	const Coord3D &armyAt = *army->getPosition();
	// The defense nearest to the army. An almost destroyed one is left to the army, and a hurt one counts as farther away.
	Object *defense = nullptr;
	Real nearest = 1.0e9f;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (!isWorkingDefense(o, m_player))
			continue;
		const Real away = wingDist(*o->getPosition(), armyAt);
		const Real health = maverickHealthShare(o);
		if (away > sqr(450.0f) || health < 0.3f)
			continue;
		const Real d = WWMath::Sqrtf(away) + 300.0f * (1.0f - health) - (ai->getGoalObject() == o || ai->getCurrentVictim() == o ? 80.0f : 0.0f);
		if (d < nearest)
		{
			nearest = d;
			defense = o;
		}
	}
	if (defense && wingDist(at, armyAt) <= sqr(500.0f))
	{
		if (ai->getCurrentVictim() == defense || ai->getGoalObject() == defense)
			return;
		ai->aiAttackObject(defense, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
		if (TheGlobalData->m_aiTrace)
			printf("GX_MICROWAVE %u %d %d %s %.0f\n", now, me, int(tank->getID()), defense->getTemplate()->getName().str(), WWMath::Sqrtf(wingDist(at, *defense->getPosition())));
		return;
	}
	if (ai->getCurrentVictim())
		return;	// clearing a building
	const Coord3D spot = maverickComputeOffsetToward(armyAt, m_baseCenter, 110.0f);
	if (wingDist(at, spot) <= sqr(100.0f) || !TheAI->pathfinder()->clientSafeQuickDoesPathExist(ai->getLocomotorSet(), &at, &spot))
		return;
	if (wingDist(at, spot) > sqr(900.0f))
		routeMove(tank, spot);
	else
		ai->aiMoveToPosition(&spot, CMD_FROM_AI);
}
