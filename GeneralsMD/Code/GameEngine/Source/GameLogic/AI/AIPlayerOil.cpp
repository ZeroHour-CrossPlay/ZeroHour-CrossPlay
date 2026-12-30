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

// AIPlayerOil.cpp /////////////////////////////////////////////////////////////////////////////
// GLA oil play: derrick captures and tunnels beside them.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"
#include "GameLogic/Module/SupplyWarehouseDockUpdate.h"

using namespace MaverickAI;


static Bool isOilDerrick(const Object *obj)
{
	return obj->isKindOf(KINDOF_TECH_BUILDING) && obj->getTemplate()->getName() == "TechOilDerrick";
}

Bool AIPlayer::playsOil() const
{
	// GeneralsX @feature ClaudeCode 22/12/2026 Janis: oil is income that outlasts the supply piles, for every army.
	return TheGameLogic->followsAIRules(AI_RULES_MASS_STRIKES) && isMaverickAI() && m_wingRole != WingFlank &&
	    (m_player->getSide().startsWith("GLA") || TheGameLogic->followsAIRules(AI_RULES_STEADY_ECONOMY));
}

// Closer to our start than to any enemy start.
Bool AIPlayer::isOnOwnSide(const Coord3D &pos) const
{
	const Real own = wingDist(pos, m_baseCenter);
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		Player *p = ThePlayerList->getNthPlayer(i);
		Coord3D start;
		if (p != m_player && p->isPlayableSide() && p->isPlayerActive() &&
		    m_player->getRelationship(p->getDefaultTeam()) == ENEMIES &&
		    maverickStartPositionLoc(p->getMpStartIndex(), &start) && wingDist(pos, start) < own)
			return FALSE;
	}
	return TRUE;
}

// A derrick at a living teammate's base, nearer to it than to ours: left to them for the first minutes.
Bool AIPlayer::isTeammatesOil(const Object *derrick) const
{
	const Real homeRange = 900.0f;
	if (!TheGameLogic->followsAIRules(AI_RULES_TEAMMATES_OIL) || TheGameLogic->getFrame() >= 300u * LOGICFRAMES_PER_SECOND ||
	    !isOilDerrick(derrick))
		return FALSE;
	const Coord3D &pos = *derrick->getPosition();
	const Real own = wingDist(pos, m_baseCenter);
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		Player *p = ThePlayerList->getNthPlayer(i);
		Coord3D start;
		if (p != m_player && p->isPlayableSide() && p->isPlayerActive() &&
		    m_player->getRelationship(p->getDefaultTeam()) == ALLIES &&
		    maverickStartPositionLoc(p->getMpStartIndex(), &start) && wingDist(pos, start) < min(own, sqr(homeRange)))
			return TRUE;
	}
	return FALSE;
}

Bool AIPlayer::isHomeOil(const Object *derrick) const
{
	return isOilDerrick(derrick) && wingDist(*derrick->getPosition(), m_baseCenter) < sqr(900.0f) &&
	    isOnOwnSide(*derrick->getPosition()) && !isTeammatesOil(derrick);
}

Bool AIPlayer::sendsRebelsForOil() const
{
	return TheGameLogic->followsAIRules(AI_RULES_REBELS_FOR_OIL) && playsOil() &&
	    (m_player->getSide().startsWith("GLA") || TheGameLogic->followsAIRules(AI_RULES_OIL_EVERY_ARMY));
}

// Rebels; from AI_RULES_OIL_EVERY_ARMY in the other armies whatever captures at the lowest price.
Bool AIPlayer::isOilInfantry(const ThingTemplate *unit) const
{
	return unit && (strstr(unit->getName().str(), "InfantryRebel") || (m_oilInfantry && unit->isEquivalentTo(m_oilInfantry)));
}

// Neither the base's defense, our tunnels nor our ambushes call these away: twenty seconds at a derrick are worth more than
// one soldier in the fight. One that is shot at breaks off by itself.
Bool AIPlayer::isTakingOil(const Object *unit) const
{
	return m_oilOpen && TheGameLogic->followsAIRules(AI_RULES_REBELS_FOR_OIL) && (isOilCapturer(unit->getID()) || activeCaptureTarget(unit) != INVALID_ID);
}

// Rebels still to be trained for the derricks at our base, two at most; those in the Barracks' queue count as trained.
Int AIPlayer::oilRebelsMissing() const
{
	Int derricks = 0, rebels = 0;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->isEffectivelyDead())
			continue;
		if (isHomeOil(o))
			++derricks;
		if (o->getControllingPlayer() != m_player)
			continue;
		if (o->findSpecialPowerModuleInterface(SPECIAL_INFANTRY_CAPTURE_BUILDING))
			++rebels;
		else if (const ProductionUpdateInterface *pu = o->isKindOf(KINDOF_STRUCTURE) ? o->getProductionUpdateInterface() : nullptr)
			for (const ProductionEntry *e = pu->firstProduction(); e; e = pu->nextProduction(e))
				if (e->getProductionType() == PRODUCTION_UNIT && isOilInfantry(e->getProductionObject()))
					++rebels;
	}
	return max(0, min(derricks, 2) - rebels);
}

// The capture research goes behind these Rebels in the Barracks' queue. By second 100 it no longer waits.
Bool AIPlayer::waitsForOilRebels() const
{
	return sendsRebelsForOil() && TheGameLogic->getFrame() < oilOpeningEnd() && oilRebelsMissing() > 0;
}

// Until then the Barracks trains for the derricks first. A Rush AI's USA and China Barracks comes after its War Factory, at
// second 98 (median), and gets its minute too.
UnsignedInt AIPlayer::oilOpeningEnd() const
{
	const UnsignedInt usual = 100u * LOGICFRAMES_PER_SECOND;
	return m_oilBarracksAt ? max(usual, m_oilBarracksAt + 60u * LOGICFRAMES_PER_SECOND) : usual;
}

// The Nuke general rushes with tanks only and had no Barracks, so nobody to take its derricks: one follows the War Factory.
Bool AIPlayer::wantsOilBarracks() const
{
	return m_oilAtHome && TheGameLogic->followsAIRules(AI_RULES_OIL_EVERY_ARMY) && sendsRebelsForOil() &&
	    (opensWithBarracks() || m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_FS_WARFACTORY), KINDOFMASK_NONE) > 0) &&
	    m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_FS_BARRACKS), KINDOFMASK_NONE) == 0;
}

// What the base has to offer, counted once, before the supplies are used up. Derricks count only inside the base, where they
// are easy to defend (Janis): on Defcon they stand 270 to 545 from the start, on Final Crusade 740 to 880.
void AIPlayer::countHomeSupplies() const
{
	if (m_homeSupplies >= 0 || !m_baseCenterSet)
		return;
	static const NameKeyType key = NAMEKEY("SupplyWarehouseDockUpdate");
	m_homeSupplies = m_homeDerricks = 0;
	Coord3D start;
	if (!maverickStartPositionLoc(m_player->getMpStartIndex(), &start))
		start = m_baseCenter;
	for (const Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (!o->isKindOf(KINDOF_STRUCTURE) || o->isEffectivelyDead())
			continue;
		const Real d = wingDist(*o->getPosition(), m_baseCenter);
		const SupplyWarehouseDockUpdate *dock = o->isKindOf(KINDOF_SUPPLY_SOURCE) ? (const SupplyWarehouseDockUpdate *)o->findUpdateModule(key) : nullptr;
		if (dock && d < sqr(1100.0f) && dock->getBoxesStored() * TheGlobalData->m_baseValuePerSupplyBox >= 10000)
			++m_homeSupplies;
		else if (isOilDerrick(o) && wingDist(*o->getPosition(), start) < sqr(600.0f))
			++m_homeDerricks;
	}
}

// One big supply and two oil derricks in the base, as at every start on Defcon. Where a second big supply is near (Fallen
// Empire) that one is taken first.
Bool AIPlayer::isOilBase() const
{
	countHomeSupplies();
	return m_homeSupplies >= 0 && m_homeSupplies <= 1 && m_homeDerricks >= 2;
}

// Take the derricks on our side early, one capturer each, like a GLA player sending Rebels out at the start.
void AIPlayer::captureOil()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	const Bool smart = TheGameLogic->followsAIRules(AI_RULES_SMART_SORTIES);
	if (now % (m_oilRebelsFirst ? LOGICFRAMES_PER_SECOND / 3 : 2 * LOGICFRAMES_PER_SECOND) != 0)
		return;
	Object *targets[maxOilCapturers];
	Real distance[maxOilCapturers];
	Int count = 0;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->isEffectivelyDead() || !isOilDerrick(o) || o->getControllingPlayer() == m_player ||
		    m_player->getRelationship(o->getTeam()) == ALLIES)
			continue;
		if (isTeammatesOil(o))
			continue;
		const Coord3D &pos = *o->getPosition();
		const Real d = wingDist(pos, m_baseCenter);
		if (d > sqr(2200.0f) || !isOnOwnSide(pos) || armedValueNear(pos, 350.0f, FALSE) > 0)
			continue;
		Int i = count < maxOilCapturers ? count++ : maxOilCapturers;
		for (; i > 0 && distance[i - 1] > d; --i)
		{
			if (i < maxOilCapturers)
			{
				targets[i] = targets[i - 1];
				distance[i] = distance[i - 1];
			}
		}
		if (i < maxOilCapturers)
		{
			targets[i] = o;
			distance[i] = d;
		}
	}

	// The money for the capture research was often gone when the first Rebel went into training. A Supply Stash may still
	// take it.
	m_oilOpen = count > 0;
	m_oilAtHome = count > 0 && isHomeOil(targets[0]);
	if (!m_oilBarracksAt && now < 240u * LOGICFRAMES_PER_SECOND && TheGameLogic->followsAIRules(AI_RULES_OIL_EVERY_ARMY) &&
	    !m_player->getSide().startsWith("GLA"))
		for (Object *o = TheGameLogic->getFirstObject(); o && !m_oilBarracksAt; o = o->getNextObject())
			if (o->getControllingPlayer() == m_player && o->isKindOf(KINDOF_FS_BARRACKS) && !o->isEffectivelyDead() &&
			    !o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))
				m_oilBarracksAt = now;
	m_oilHold = 0;
	m_oilRebelsFirst = FALSE;
	if (sendsRebelsForOil() && m_oilAtHome && now < oilOpeningEnd() + 20u * LOGICFRAMES_PER_SECOND)
	{
		const UpgradeTemplate *research = TheUpgradeCenter->findUpgrade("Upgrade_InfantryCaptureBuilding");
		if (research && !m_player->hasUpgradeComplete(research) && !m_player->hasUpgradeInProduction(research))
		{
			// Janis: one Rebel for each of the two derricks, then the research, then rocket soldiers and the rest.
			m_oilRebelsFirst = now < oilOpeningEnd();
			const ThingTemplate *rebel = cheapestCapturerTemplate(TRUE);
			if (!m_player->getSide().startsWith("GLA"))
				m_oilInfantry = rebel;
			if (rebel)
				m_oilHold = research->calcCostToBuild(m_player);
			const Int missing = rebel && m_oilRebelsFirst ? oilRebelsMissing() : 0;
			if (missing > 0 && findMaverickUnitFactory(rebel))
			{
				const Bool canBuildUnits = m_player->getCanBuildUnits();
				m_player->setCanBuildUnits(true);
				m_oilBatch = TRUE;
				if (queueMaverickDefaultTeamUnit(rebel, FALSE, missing))
					m_oilRecruited = now;
				m_oilBatch = FALSE;
				m_player->setCanBuildUnits(canBuildUnits);
			}
		}
	}

	Object *capturers[maxOilCapturers];
	Int ready = 0;
	for (Int s = 0; s < maxOilCapturers; ++s)
	{
		Object *c = TheGameLogic->findObjectByID(m_oilCapturers[s]);
		if (!c || c->isEffectivelyDead() || c->getControllingPlayer() != m_player)
			m_oilCapturers[s] = INVALID_ID;
		else
			capturers[ready++] = c;
	}
	for (Object *o = TheGameLogic->getFirstObject(); o && ready < count; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || o->isEffectivelyDead() || o->isContained() || !o->getAI() ||
		    !o->getAI()->isIdle() || o->getID() == m_capturerID || isOilCapturer(o->getID()) ||
		    !o->findSpecialPowerModuleInterface(SPECIAL_INFANTRY_CAPTURE_BUILDING))
			continue;
		for (Int s = 0; s < maxOilCapturers; ++s)
		{
			if (m_oilCapturers[s] == INVALID_ID)
			{
				m_oilCapturers[s] = o->getID();
				if (smart)
					for (auto &id : m_scoutID) if (id == o->getID()) id = INVALID_ID;
				capturers[ready++] = o;
				break;
			}
		}
	}
	// The derricks at our base come before anything else a Rebel at home is doing (the scripts send them to a refinery far out).
	if (sendsRebelsForOil())
	{
		Int home = 0;
		for (Int t = 0; t < count; ++t)
			if (isHomeOil(targets[t]))
				++home;
		for (Object *o = TheGameLogic->getFirstObject(); o && ready < home; o = o->getNextObject())
		{
			if (o->getControllingPlayer() != m_player || o->isEffectivelyDead() || o->isContained() || !o->getAI() ||
			    o->getID() == m_capturerID || isOilCapturer(o->getID()) || o->testStatus(OBJECT_STATUS_IS_USING_ABILITY) ||
			    !o->findSpecialPowerModuleInterface(SPECIAL_INFANTRY_CAPTURE_BUILDING) ||
			    wingDist(*o->getPosition(), m_baseCenter) > sqr(1100.0f))
				continue;
			const Object *target = TheGameLogic->findObjectByID(activeCaptureTarget(o));
			if (target && isOilDerrick(target))
				continue;
			for (Int s = 0; s < maxOilCapturers; ++s)
			{
				if (m_oilCapturers[s] == INVALID_ID)
				{
					m_oilCapturers[s] = o->getID();
					for (auto &id : m_scoutID) if (id == o->getID()) id = INVALID_ID;
					o->getAI()->aiIdle(CMD_FROM_AI);
					capturers[ready++] = o;
					break;
				}
			}
		}
	}
	if (ready < count && now >= m_oilRecruited + 5 * LOGICFRAMES_PER_SECOND)
	{
		const Bool canBuildUnits = m_player->getCanBuildUnits();
		m_player->setCanBuildUnits(true);
		const ThingTemplate *capturerType = cheapestCapturerTemplate(sendsRebelsForOil());
		if (capturerType && m_player->getMoney()->countMoney() >= 2 * (UnsignedInt)capturerType->calcCostToBuild(m_player) &&
		    queueMaverickDefaultTeamUnit(capturerType))
			m_oilRecruited = now;
		m_player->setCanBuildUnits(canBuildUnits);
	}
	// Research capturing while the first capturers walk out, not after they arrive.
	static const AsciiString captureUpgradeName("Upgrade_InfantryCaptureBuilding");
	const UpgradeTemplate *captureUpgrade = TheUpgradeCenter->findUpgrade(captureUpgradeName);
	if (count && captureUpgrade && !m_player->hasUpgradeComplete(captureUpgrade))
		buildUpgrade(captureUpgradeName);
	if (!count || !ready)
		return;

	// Each derrick, nearest first, takes the nearest capturer still without a derrick.
	Bool busy[maxOilCapturers] = {};
	for (Int t = 0; t < count; ++t)
	{
		if (smart && captureTargetClaimed(targets[t], nullptr, m_player)) continue;
		Int pick = -1;
		for (Int c = 0; c < ready; ++c)
		{
			if (smart && activeCaptureTarget(capturers[c]) != INVALID_ID) continue;
			if (!busy[c] && (pick < 0 || wingDist(*capturers[c]->getPosition(), *targets[t]->getPosition()) <
			                                 wingDist(*capturers[pick]->getPosition(), *targets[t]->getPosition())))
				pick = c;
		}
		if (pick < 0)
			return;
		busy[pick] = TRUE;
		Object *capturer = capturers[pick];
		AIUpdateInterface *ai = capturer->getAI();
		const SpecialAbilityUpdate *ability = capturer->findSpecialAbilityUpdate(SPECIAL_INFANTRY_CAPTURE_BUILDING);
		if (capturer->testStatus(OBJECT_STATUS_IS_USING_ABILITY) || (ability && ability->isActive()) ||
		    (ai->getGoalObject() == targets[t] && ai->isMoving()))
			continue;
		SpecialPowerModuleInterface *capture = capturer->findSpecialPowerModuleInterface(SPECIAL_INFANTRY_CAPTURE_BUILDING);
		if (capture && capture->getPercentReady() >= 1.0f && TheActionManager->canCaptureBuilding(capturer, targets[t], CMD_FROM_AI))
		{
			if (TheGlobalData->m_aiTrace)
				printf("GX_OIL_CAPTURE %u %d %d\n", now, m_player->getPlayerIndex(), int(targets[t]->getID()));
			capture->doSpecialPowerAtObject(targets[t], 0);
		}
		else if (wingDist(*capturer->getPosition(), *targets[t]->getPosition()) > sqr(150.0f))
			ai->aiMoveToObject(targets[t], CMD_FROM_AI);
	}
	m_strategy = "Taking oil";
}

Bool AIPlayer::isOilCapturer(ObjectID id) const
{
	for (ObjectID capturer : m_oilCapturers)
		if (capturer != INVALID_ID && capturer == id)
			return TRUE;
	return FALSE;
}

// A tunnel beside each held derrick cluster guards it and links it to the network.
void AIPlayer::digOilTunnels()
{
	if (TheGameLogic->getFrame() % (3 * LOGICFRAMES_PER_SECOND) != 0 || m_player->getMoney()->countMoney() < 1300)
		return;
	Coord3D tunnels[16];
	Int count = 0;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() == m_player && !o->isEffectivelyDead() && o->isKindOf(KINDOF_STRUCTURE) &&
		    o->getContain() && o->getContain()->isTunnelContain() && !isSneakAttackTunnel(o))
		{
			if (count == 16)
				return;
			tunnels[count++] = *o->getPosition();
		}
	}
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || o->isEffectivelyDead() || !isOilDerrick(o))
			continue;
		const Coord3D &pos = *o->getPosition();
		Bool covered = FALSE;
		for (Int i = 0; i < count && !covered; ++i)
			covered = wingDist(tunnels[i], pos) < sqr(350.0f);
		if (covered || armedValueNear(pos, 400.0f, FALSE) > 0)
			continue;
		Object *worker = findDozer(&pos);
		const ThingTemplate *structure = worker ? tunnelTemplateOf(worker) : nullptr;
		if (structure && digTunnelNear(worker, structure, pos))
		{
			if (TheGlobalData->m_aiTrace)
				printf("GX_OIL_TUNNEL %u %d %d\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), int(o->getID()));
			m_strategy = "Tunnel at oil";
		}
		return;
	}
}
