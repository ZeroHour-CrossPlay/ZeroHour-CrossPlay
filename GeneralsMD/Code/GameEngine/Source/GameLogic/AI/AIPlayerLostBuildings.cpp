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

// AIPlayerLostBuildings.cpp ///////////////////////////////////////////////////////////////////////
// @feature TigerWare 02/01/2027 Janis: what the AI does about buildings it has lost. It doesn't rebuild where the enemy
// still stands, gets a lost factory back with all it needs, and moves to a safer place once its base has fallen. On
// Purple Hearts one rebuilt its Black Markets on the same spots for forty minutes, and another had $36,000 but no Arms
// Dealer, because the Supply Stash that it needs was gone as well.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"
#include "GameLogic/Module/BodyModule.h"

using namespace MaverickAI;

namespace
{
// What makes a place a base: not its defenses, and no GLA holes.
Bool isBaseBuilding(const Object *o)
{
	return o->isKindOf(KINDOF_STRUCTURE) && !o->isKindOf(KINDOF_FS_BASE_DEFENSE) && !o->isKindOf(KINDOF_MINE) && !o->isKindOf(KINDOF_TECH_BUILDING) &&
	    !o->isKindOf(KINDOF_REBUILD_HOLE) && o->getTemplate()->getBuildable() != BSTATUS_NO && !o->isEffectivelyDead() && !o->testStatus(OBJECT_STATUS_SOLD);
}

Int costOf(const Object *o)
{
	return o->getTemplate()->calcCostToBuild(o->getControllingPlayer());
}

// The value of a player's finished buildings near a place.
Int buildingsNear(const Player *player, const Coord3D &at, Real range)
{
	Int value = 0;
	for (const Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		if (o->getControllingPlayer() == player && isBaseBuilding(o) && !o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) &&
		    wingDist(*o->getPosition(), at) <= sqr(range))
			value += costOf(o);
	return value;
}

const ThingTemplate *inMenu(const CommandSet *menu, const ThingTemplate *like, KindOfType kind)
{
	for (Int b = 0; menu && b < MAX_COMMANDS_PER_SET; ++b)
	{
		const CommandButton *button = menu->getCommandButton(b);
		const ThingTemplate *t = button && button->getCommandType() == GUI_COMMAND_DOZER_CONSTRUCT ? button->getThingTemplate() : nullptr;
		if (t && (like ? t->isEquivalentTo(like) : t->isKindOf(kind)))
			return t;
	}
	return nullptr;
}

// The building itself when it can be built now, else the first one missing for it.
const ThingTemplate *firstStepTo(const ThingTemplate *building, const CommandSet *menu, const Player *player, Int depth = 0)
{
	if (!building || player->canBuild(building))
		return building;
	for (Int i = 0; depth < 3 && i < building->getPrereqCount(); ++i)
	{
		const ProductionPrerequisite *needs = building->getNthPrereq(i);
		if (needs->isSatisfied(player))
			continue;
		const ThingTemplate *any[8];
		const Int count = needs->getAllPossibleBuildFacilityTemplates(any, 8);
		for (Int t = 0; t < count; ++t)
			if (const ThingTemplate *step = any[t] ? firstStepTo(inMenu(menu, any[t], KINDOF_INVALID), menu, player, depth + 1) : nullptr)
				return step;
	}
	return nullptr;
}
}

Real AIPlayer::homeRange() const
{
	return max(600.0f, 1.5f * m_baseRadius);
}

void AIPlayer::watchBuildings()
{
	if (!TheGameLogic->followsAIRules(AI_RULES_NO_REBUILDING_UNDER_FIRE) || TheGameLogic->isInSinglePlayerGame() || !m_baseCenterSet)
		return;
	const UnsignedInt now = TheGameLogic->getFrame();
	for (std::map<ObjectID, WatchedBuilding>::iterator it = m_watchedBuildings.begin(); it != m_watchedBuildings.end();)
	{
		const Object *o = TheGameLogic->findObjectByID(it->first);
		if (o && !o->isEffectivelyDead())
		{
			++it;
			continue;
		}
		const WatchedBuilding &lost = it->second;
		m_hadWarFactory = m_hadWarFactory || lost.factory == KINDOF_FS_WARFACTORY;
		m_hadBarracks = m_hadBarracks || lost.factory == KINDOF_FS_BARRACKS;
		const Object *attacker = TheGameLogic->findObjectByID(lost.attacker);
		if (!lost.sold && lost.attacker != INVALID_ID)
		{
			const Bool fromTheAir = attacker && attacker->isKindOf(KINDOF_AIRCRAFT);
			m_buildingLosses.push_back({ lost.at, lost.cost, now });
			if (fromTheAir)
				m_airRaid = { lost.at, now };
			else if (!m_lostBuildings.isNear(lost.at.x, lost.at.y, now))
				m_lostBuildings.add(lost.at.x, lost.at.y, lost.at.x, lost.at.y, now, TRUE, lost.attacker);
		}
		m_watchedBuildings.erase(it++);
	}
	m_lostBuildings.forgetWhere([this](const AILostBuilders::Loss &loss) { return isLossOver(loss, 120u); });
	while (!m_buildingLosses.empty() && now > m_buildingLosses.front().when + 300u * LOGICFRAMES_PER_SECOND)
		m_buildingLosses.erase(m_buildingLosses.begin());
	for (const Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || !isBaseBuilding(o))
		{
			if (const auto known = o->testStatus(OBJECT_STATUS_SOLD) ? m_watchedBuildings.find(o->getID()) : m_watchedBuildings.end(); known != m_watchedBuildings.end())
				known->second.sold = TRUE;
			continue;
		}
		WatchedBuilding &known = m_watchedBuildings[o->getID()];
		known.at = *o->getPosition();
		known.cost = costOf(o);
		known.factory = o->isKindOf(KINDOF_FS_WARFACTORY) ? KINDOF_FS_WARFACTORY : o->isKindOf(KINDOF_FS_BARRACKS) ? KINDOF_FS_BARRACKS : KINDOF_INVALID;
		const BodyModuleInterface *body = o->getBodyModule();
		const UnsignedInt *hit = body ? body->getLastDamageTimestamp() : nullptr;
		const DamageInfo *info = body ? body->getLastDamageInfo() : nullptr;
		if (info && hit && *hit + 10u * LOGICFRAMES_PER_SECOND >= now)
			if (const Object *source = TheGameLogic->findObjectByID(info->in.m_sourceID); source && m_player->getRelationship(source->getTeam()) == ENEMIES)
				known.attacker = source->getID();
	}
}

Int AIPlayer::countBuilders() const
{
	Int builders = 0;
	for (const Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		builders += o->getControllingPlayer() == m_player && o->isKindOf(KINDOF_DOZER) && !o->isEffectivelyDead();
	return builders;
}

// Janis: a factory matters more than the Command Center, unless the last builder has to be replaced from there.
Bool AIPlayer::canHqWait() const
{
	return m_mostNeeded && !m_mostNeeded->isKindOf(KINDOF_COMMANDCENTER) && countBuilders() >= 2;
}

// Janis: supplies are only worth a new supply center where it is safe, or where the army at home can take the place.
Bool AIPlayer::canTakeSupplies(const Coord3D &at, const ThingTemplate *center)
{
	const Bool isSafe = isLocationSafe(&at, center);
	if (isSafe && isOnOurSide(at))
		return TRUE;
	// Something stands there that we haven't seen yet.
	const Int theirs = armedValueNear(at, 600.0f, FALSE);
	if (!isSafe && theirs <= 0)
		return FALSE;
	return armedValueNear(m_baseCenter, 2.5f * m_baseRadius, TRUE) >= max(2000, 2 * theirs);
}

Bool AIPlayer::isBuilderWalkingTo(const Coord3D &at) const
{
	return m_expansionWalker != INVALID_ID && TheGameLogic->getFrame() < m_expansionWalkSince + 90u * LOGICFRAMES_PER_SECOND &&
	    wingDist(m_expansionWalkTo, at) < sqr(400.0f);
}

// What the AI needs first of all: a lost War Factory or Barracks, then the way to its first lasting income once no supplies
// are left. Either can start with the buildings missing for it.
const ThingTemplate *AIPlayer::mostNeededBuilding(const CommandSet *menu)
{
	const AsciiString &side = m_player->getSide();
	const auto owns = [this](KindOfType kind) { return m_player->countObjects(MAKE_KINDOF_MASK(kind), KINDOFMASK_NONE) > 0; };
	const KindOfType factory = isWingPocket() ? KINDOF_FS_AIRFIELD : KINDOF_FS_WARFACTORY;
	std::vector<KindOfType> wanted;
	if (isWingPocket() || m_hadWarFactory)
		wanted.push_back(factory);
	if (m_hadBarracks && !isWingPocket())
		wanted.push_back(KINDOF_FS_BARRACKS);
	if (lastingIncomeSources() == 0 && suppliesLeft() == 0 && !hasPlannedSupplyCenter())
		wanted.push_back(side.startsWith("GLA") ? KINDOF_FS_BLACK_MARKET : side.startsWith("China") ? KINDOF_FS_INTERNET_CENTER : KINDOF_FS_SUPPLY_DROPZONE);
	for (const KindOfType kind : wanted)
	{
		const ThingTemplate *goal = owns(kind) ? nullptr : inMenu(menu, nullptr, kind), *next = firstStepTo(goal, menu, m_player);
		const Bool isIncome = kind != factory && kind != KINDOF_FS_BARRACKS;
		// The income itself is bought by investInSecondaryIncome.
		if (!next || (isIncome && next == goal) || (next->isKindOf(KINDOF_FS_SUPPLY_CENTER) && owns(KINDOF_FS_SUPPLY_CENTER)))
			continue;
		if (!side.startsWith("GLA") && !owns(KINDOF_COMMANDCENTER) && countBuilders() < 2)
			if (const ThingTemplate *hq = firstStepTo(inMenu(menu, nullptr, KINDOF_COMMANDCENTER), menu, m_player))
				return hq;
		return next;
	}
	return nullptr;
}

// What is lost and needed goes before all other buildings.
void AIPlayer::buildMostNeeded()
{
	m_mostNeeded = nullptr;
	const UnsignedInt now = TheGameLogic->getFrame(), second = LOGICFRAMES_PER_SECOND;
	if (!TheGameLogic->followsAIRules(AI_RULES_REBUILD_LOST_FACTORIES) || TheGameLogic->isInSinglePlayerGame() || !m_baseCenterSet ||
	    TheGameLogic->isNoRushEconomyPhase() || now < 240u * second)
		return;
	const CommandSet *menu = nullptr;	// a busy builder knows it as well
	for (const Object *o = TheGameLogic->getFirstObject(); o && !menu; o = o->getNextObject())
		if (o->getControllingPlayer() == m_player && o->isKindOf(KINDOF_DOZER) && !o->isEffectivelyDead() && !isForeign(o->getTemplate()))
			menu = TheControlBar->findCommandSet(o->getCommandSetString());
	const ThingTemplate *next = menu ? mostNeededBuilding(menu) : nullptr;
	m_mostNeeded = next;
	if (!next || m_player->getMoney()->countMoney() < UnsignedInt(next->calcCostToBuild(m_player)) || now < m_mostNeededOrdered + 15u * second)
		return;
	const auto isWaiting = [next](BuildListInfo *info) {
		return info->getTemplateName() == next->getName() && info->getObjectID() == INVALID_ID && info->isBuildable() && info->isPriorityBuild();
	};
	Bool hasFailed = FALSE;
	for (BuildListInfo *info = m_player->getBuildList(); info; info = info->getNext())
	{
		if (!isWaiting(info))
			continue;
		if (now < m_mostNeededOrdered + 30u * second || isBuilderWalkingTo(*info->getLocation()))
			return;
		cancelPlan(info);	// it couldn't be built there
		hasFailed = now < m_mostNeededOrdered + 120u * second;
	}
	m_buildDelay = 0;
	m_mostNeededOrdered = now;
	Bool isAtSupplies = FALSE;
	if (next->isKindOf(KINDOF_FS_SUPPLY_CENTER) && !hasFailed)
	{
		queueNextSupplyCenter();
		for (BuildListInfo *info = m_player->getBuildList(); info; info = info->getNext())
			if (isWaiting(info) && !(isAtSupplies = canTakeSupplies(*info->getLocation(), next)))
				cancelPlan(info);
	}
	if (TheGlobalData->m_aiTrace)
		printf("GX_REBUILD_FACTORY %u %d %s %u supplies=%d\n", now, m_player->getPlayerIndex(), next->getName().str(), m_player->getMoney()->countMoney(), isAtSupplies);
	if (isAtSupplies)
		return;
	buildSpecificBuildingNearPosition(next->getName(), &m_baseCenter);
	Coord3D elsewhere;
	for (BuildListInfo *info = m_player->getBuildList(); info; info = info->getNext())
		if (isWaiting(info) && !isLocationSafe(info->getLocation(), next))
		{
			shelterSuperweapon(next, info);
			if (!isLocationSafe(info->getLocation(), next) && findNewHome(&elsewhere))
			{
				elsewhere.z = 0.0f;
				info->setLocation(elsewhere);
			}
		}
}

// TRUE when the enemy has taken down most of the base, and we don't hold what is left.
Bool AIPlayer::isBaseLost() const
{
	const Real range = homeRange();
	Int lost = 0;
	for (const BuildingLoss &loss : m_buildingLosses)
		lost += wingDist(loss.at, m_baseCenter) <= sqr(range) ? loss.cost : 0;
	if (lost < 4000)
		return FALSE;
	const Int left = buildingsNear(m_player, m_baseCenter, range);
	return left < 2000 || (lost > 2 * left && armedValueNear(m_baseCenter, range, FALSE) > 2 * armedValueNear(m_baseCenter, range, TRUE));
}

// Where most of our other buildings and our army are, else beside the nearest teammate.
Bool AIPlayer::findNewHome(Coord3D *home) const
{
	const Real range = homeRange();
	Real best = 0.0f;
	for (const Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		const Player *owner = o->getControllingPlayer();
		if (!owner || !isBaseBuilding(o) || o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) || (owner != m_player && m_player->getRelationship(o->getTeam()) != ALLIES))
			continue;
		const Coord3D &at = *o->getPosition();
		if (wingDist(at, m_baseCenter) <= sqr(range) || m_lostBuildings.isNear(at.x, at.y, TheGameLogic->getFrame()))
			continue;
		Real ours, theirs;
		localGroundPower(m_player, at, 900.0f, &ours, &theirs);
		if (theirs > ours)
			continue;
		const Real way = WWMath::Sqrtf(wingDist(at, m_baseCenter));
		const Real value = (owner == m_player ? 3.0f : 1.0f) * Real(min(10000, buildingsNear(owner, at, 600.0f))) + 0.5f * min(ours, 10000.0f);
		const Real score = value / (1.0f + way / 2500.0f);
		if (score > best)
		{
			best = score;
			*home = at;
		}
	}
	return best > 0.0f;
}

void AIPlayer::moveLostBase()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	if (!TheGameLogic->followsAIRules(AI_RULES_MOVE_LOST_BASE) || TheGameLogic->isInSinglePlayerGame() || !m_baseCenterSet || TheGameLogic->isNoRushActive() ||
	    (now / LOGICFRAMES_PER_SECOND) % 5 != 0 || !isBaseLost())
		return;
	Coord3D home;
	if (!findNewHome(&home))
		return;
	const Real range = homeRange();
	// The plan of the base moves along; supply centers belong to their supplies.
	Region3D map;
	TheTerrainLogic->getMaximumPathfindExtent(&map);
	for (BuildListInfo *info = m_player->getBuildList(); info; info = info->getNext())
	{
		const ThingTemplate *t = TheThingFactory->findTemplate(info->getTemplateName());
		Coord3D at = *info->getLocation();
		if (!t || wingDist(at, m_baseCenter) > sqr(range))
			continue;
		if (t->isKindOf(KINDOF_FS_SUPPLY_CENTER))
		{
			cancelPlan(info);
			continue;
		}
		at.x += home.x - m_baseCenter.x;
		at.y += home.y - m_baseCenter.y;
		if (at.x < map.lo.x + 100.0f || at.y < map.lo.y + 100.0f || at.x > map.hi.x - 100.0f || at.y > map.hi.y - 100.0f)
			at = home;
		info->setLocation(at);
	}
	if (TheGlobalData->m_aiTrace)
		printf("GX_BASE_MOVED %u %d %.0f %.0f to %.0f %.0f\n", now, m_player->getPlayerIndex(), m_baseCenter.x, m_baseCenter.y, home.x, home.y);
	m_baseCenter = home;
	m_baseMoved = TRUE;
	m_expansionWalker = INVALID_ID;
}

// While a builder walks to a place far away, the base has every other turn. A GLA player with $20,000 built next to nothing
// for ten minutes, as five planned tunnels in the middle of the map took turns waiting for one walk.
Bool AIPlayer::waitsForWalker(const Coord3D &at) const
{
	const UnsignedInt now = TheGameLogic->getFrame();
	if (!TheGameLogic->followsAIRules(AI_RULES_BLOCKED_BUILDING_WAITS) || !isMaverickAI() || TheGameLogic->isInSinglePlayerGame() ||
	    m_expansionWalker == INVALID_ID || now >= m_expansionWalkSince + 90u * LOGICFRAMES_PER_SECOND || isInOwnBase(&at))
		return FALSE;
	const Object *walker = TheGameLogic->findObjectByID(m_expansionWalker);
	if (!walker || walker->isEffectivelyDead())
		return FALSE;
	return wingDist(m_expansionWalkTo, at) > sqr(150.0f) || (now / (2 * LOGICFRAMES_PER_SECOND)) % 2 == 0;
}

Bool AIPlayer::wasRefused(const Coord3D &at) const
{
	return wingDist(m_refusedBuilding.spot, at) < sqr(40.0f);
}

// A captured worker of another army knows only its own buildings. One of ours that is free goes instead, else this one
// builds what its army has for it.
const ThingTemplate *AIPlayer::findAbleBuilder(const ThingTemplate *plan, const Coord3D &at, Object **builder) const
{
	if (TheBuildAssistant->isPossibleToMakeUnit(*builder, plan))
		return plan;
	Object *nearest = nullptr;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		if (o->getControllingPlayer() == m_player && o->isKindOf(KINDOF_DOZER) && !o->isEffectivelyDead() && !o->isContained() && o->getAI() &&
		    o->getAI()->getDozerAIInterface() && !o->getAI()->getDozerAIInterface()->isAnyTaskPending() && o->getID() != m_repairDozer && !isFleeing(o) &&
		    TheBuildAssistant->isPossibleToMakeUnit(o, plan) && (!nearest || wingDist(*o->getPosition(), at) < wingDist(*nearest->getPosition(), at)))
			nearest = o;
	if (nearest)
	{
		*builder = nearest;
		return plan;
	}
	const ThingTemplate *own = inMenu(TheControlBar->findCommandSet((*builder)->getCommandSetString()), plan, KINDOF_INVALID);
	return own && TheBuildAssistant->isPossibleToMakeUnit(*builder, own) ? own : nullptr;
}

// Buildings ordered as urgent were built even after they were given up.
void AIPlayer::cancelPlan(BuildListInfo *info) const
{
	info->setNumRebuilds(0);
	if (TheGameLogic->followsAIRules(AI_RULES_BLOCKED_BUILDING_WAITS) && isMaverickAI() && !TheGameLogic->isInSinglePlayerGame())
		info->clearPriorityBuild();
}

// A building that is paid for but can't be placed gives the others their turn.
void AIPlayer::giveTurnAway(const ThingTemplate *plan, BuildListInfo *info)
{
	const UnsignedInt now = TheGameLogic->getFrame(), second = LOGICFRAMES_PER_SECOND;
	if (!TheGameLogic->followsAIRules(AI_RULES_BLOCKED_BUILDING_WAITS) || !isMaverickAI() || TheGameLogic->isInSinglePlayerGame() ||
	    spendableCash() < UnsignedInt(plan->calcCostToBuild(m_player)) || !findDozer(info->getLocation()))
		return;
	const Coord3D &at = *info->getLocation();
	if (wingDist(m_refusedBuilding.at, at) > 1.0f || now > m_refusedBuilding.last + 5u * second)
		m_refusedBuilding = { at, now, now, m_refusedBuilding.spot };
	m_refusedBuilding.last = now;
	if (isBuilderWalkingTo(at) || now < m_refusedBuilding.since + 10u * second)
		return;
	info->setObjectTimestamp(now + 20u * second);
	if (TheGlobalData->m_aiTrace)
		printf("GX_BUILD_GIVES_WAY %u %d %s %.0f %.0f\n", now, m_player->getPlayerIndex(), plan->getName().str(), at.x, at.y);
}
