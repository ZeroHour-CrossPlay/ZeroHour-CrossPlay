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


// AIPlayerClaimSupplies.cpp ///////////////////////////////////////////////////////////////////////
// New supply centers on the schedule of people who beat the Hard AI.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include <algorithm>
#include <set>
#include "MaverickAI.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "GameLogic/Module/SupplyWarehouseDockUpdate.h"
#include "Common/ThingFactory.h"
#include "Common/ThingTemplate.h"
#include "GameLogic/GameLogic.h"
#include "Common/BuildAssistant.h"
#include "GameClient/TerrainVisual.h"
#include "GameLogic/TerrainLogic.h"

using namespace MaverickAI;

namespace
{
// Gap between the edges of pile and supply center (bounding circles) per side, from AI_RULES_SUPPLY_SPOT. Measured
// on 12 setups, 8 minutes, trips to the first supply center: China trucks 13.0 s at 0 (EA's spot 14.9 s, 16.1 s at
// 30); GLA workers 11.3 s at 30 and the Chinooks 26.8 s at 30, both nearly the same at any gap.
const Real SUPPLY_GAP_CHINA = 0.0f;
const Real SUPPLY_GAP_GLA = 30.0f;
const Real SUPPLY_GAP_USA = 30.0f;
const Real SUPPLY_GAP_GLA_CLOSER = 15.0f;	// AI_RULES_GLA_STASH_CLOSER
}

Bool AIPlayer::opensWithNearPile() const
{
	return TheGameLogic->followsAIRules(AI_RULES_OPENING_SUPPLIES) && isMaverickAI() &&
	    (!isRushAI() || TheGameLogic->followsAIRules(AI_RULES_RUSH_SECOND_SUPPLY));
}

// GeneralsX @feature ClaudeCode 26/12/2026 Janis: see AI_RULES_CLAIM_SUPPLIES. People who beat EA's Hard AI put
// their second supply center down at minute 1.9 (most of them, at the nearest pile just outside the base), a third at
// 3.3 to 3.5 and a fourth at 5.5 to 6.5, on every side (medians of 544 winners). Only a center with supplies left
// counts, so a drained one is replaced. While one is due, a pile is free and a builder stands, its price stays in the
// bank for a minute at most, and not while the enemy is in the base. Every three seconds, beside the tactics.
void AIPlayer::claimSupplies(UnsignedInt cash)
{
	const UnsignedInt now = TheGameLogic->getFrame();
	m_claimHold = 0;
	if (!TheGameLogic->followsAIRules(AI_RULES_CLAIM_SUPPLIES) || !isMaverickAI() || TheGameLogic->isInSinglePlayerGame() ||
	    m_wingRole == WingPocket || TheGameLogic->isNoRushEconomyPhase() || !m_baseCenterSet || secondSupplyWaits())
		return;
	// The Rush AI holds the price only once the center is planned.
	const Bool savesBeforePlanning = !isRushAI() || !TheGameLogic->followsAIRules(AI_RULES_RUSH_SECOND_SUPPLY);
	const Real nearRange = savesBeforePlanning ? 1000.0f : 1200.0f;
	const UnsignedInt second = now / LOGICFRAMES_PER_SECOND;
	Int wanted = second >= 360 ? 4 : (second >= 210 ? 3 : (second >= 114 ? 2 : 1));
	// China's top rushers take their third at minute 5.
	if (wanted == 3 && second < 300 && isRushAI() && TheGameLogic->followsAIRules(AI_RULES_RUSH_TECH_BUILDING) &&
	    m_player->getSide().startsWith("China"))
		wanted = 2;
	// USA's Rush AI puts its third down after the Strategy Center.
	if (wanted > 2 && isRushAI() && TheGameLogic->followsAIRules(AI_RULES_RUSH_STRATEGY_CENTER) && m_player->getSide().startsWith("America") &&
	    second < 420)
	{
		Bool hasStrategyCenter = FALSE;
		for (Object *o = TheGameLogic->getFirstObject(); o && !hasStrategyCenter; o = o->getNextObject())
			hasStrategyCenter = o->getControllingPlayer() == m_player && !o->isEffectivelyDead() && o->isKindOf(KINDOF_FS_STRATEGY_CENTER);
		if (!hasStrategyCenter)
			wanted = 2;
	}
	// From AI_RULES_OPENING_SUPPLIES a near pile on our own half is claimed from second 30, so its price is in the bank
	// when people on Tournament Desert put their second center on their own side pile (minute 1.1); a minute was too
	// late, the opening's money was in the build queues by then.
	if (wanted == 1 && second >= 30 && opensWithNearPile())
	{
		const Object *nearPile = hasPlannedSupplyCenter() ? nullptr : findSupplyCenter(1000);
		const Bool nearOwnPile = nearPile && wingDist(*nearPile->getPosition(), m_baseCenter) <= sqr(nearRange) &&
		    shareTowardEnemy(*nearPile->getPosition()) <= 0.4f;
		if (nearOwnPile)
			wanted = 2;
		if (!savesBeforePlanning && !hasPlannedSupplyCenter() && m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_FS_SUPPLY_CENTER), KINDOFMASK_NONE) > 0)
			m_rushNearPile = nearOwnPile ? 1 : 0;
		// A second center planned by the opening keeps its price too.
		if (isRushAI() && hasPlannedSupplyCenter() && TheGameLogic->followsAIRules(AI_RULES_RUSH_SECOND_SUPPLY))
			wanted = 2;
	}
	Int working = 0;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		if (o->getControllingPlayer() == m_player && o->isKindOf(KINDOF_FS_SUPPLY_CENTER) && !o->isEffectivelyDead() &&
		    (o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) || hasSuppliesNearby(o)))
			++working;
	if (working == 0 || working >= wanted || m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_DOZER), KINDOFMASK_NONE) == 0)
		return;
	const ThingTemplate *center = nullptr;
	for (BuildListInfo *info = m_player->getBuildList(); info && !center; info = info->getNext())
	{
		const ThingTemplate *t = info->isSupplyBuilding() ? TheThingFactory->findTemplate(info->getTemplateName()) : nullptr;
		if (t && t->isKindOf(KINDOF_STRUCTURE) && t->isKindOf(KINDOF_CASH_GENERATOR))
			center = t;
	}
	if (!center)
		return;
	const UnsignedInt cost = UnsignedInt(center->calcCostToBuild(m_player));
	const Bool planned = hasPlannedSupplyCenter();
	const Object *pile = planned ? nullptr : findSupplyCenter(1000);
	if (!planned && !pile)
	{
		// Why no pile: how many hold supplies, how many we or an ally serve, how many lie nearer the enemy.
		if (TheGlobalData->m_aiTrace && (now / (LOGICFRAMES_PER_SECOND / 2)) % 60 == 1)
		{
			Int piles = 0, served = 0, enemySide = 0, theirs = 0;
			for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
			{
				if (!o->isKindOf(KINDOF_STRUCTURE) || !o->isKindOf(KINDOF_SUPPLY_SOURCE) || o->isEffectivelyDead())
					continue;
				static const NameKeyType key = NAMEKEY("SupplyWarehouseDockUpdate");
				const SupplyWarehouseDockUpdate *dock = (const SupplyWarehouseDockUpdate *)o->findUpdateModule(key);
				if (!dock || dock->getBoxesStored() * TheGlobalData->m_baseValuePerSupplyBox < 1000)
					continue;
				++piles;
				Bool oursNear = FALSE, enemyNear = FALSE;
				for (Object *c = TheGameLogic->getFirstObject(); c; c = c->getNextObject())
					if (c->isKindOf(KINDOF_FS_SUPPLY_CENTER) && !c->isEffectivelyDead() &&
					    wingDist(*c->getPosition(), *o->getPosition()) < sqr(400.0f))
					{
						if (m_player->getRelationship(c->getTeam()) == ENEMIES)
							enemyNear = TRUE;
						else
							oursNear = TRUE;
					}
				if (oursNear)
					++served;
				else if (enemyNear)
					++theirs;
				else if (isCloserToEnemy(o->getPosition()))
					++enemySide;
			}
			printf("GX_CLAIM_NOPILE %u %d %d %d piles=%d served=%d theirs=%d enemyside=%d\n", now, m_player->getPlayerIndex(), working,
			       wanted, piles, served, theirs, enemySide);
		}
		return;
	}
	// From AI_RULES_OPENING_SUPPLIES a planned center keeps its price in the bank until it stands: the money otherwise
	// went into units while the builder waited at home for it, and the center never came.
	Bool keepForPlanned = planned && opensWithNearPile();
	// Only a site the builders would go to holds money.
	if (keepForPlanned && TheGameLogic->followsAIRules(AI_RULES_HELD_MONEY_BUILDS))
	{
		Bool buildable = FALSE;
		for (BuildListInfo *info = m_player->getBuildList(); info && !buildable; info = info->getNext())
		{
			const ThingTemplate *t = TheThingFactory->findTemplate(info->getTemplateName());
			buildable = t && t->isKindOf(KINDOF_FS_SUPPLY_CENTER) && info->isPriorityBuild() && info->isBuildable() &&
			    info->getObjectID() == INVALID_ID && isLocationSafe(info->getLocation(), t) && !isCloserToEnemy(info->getLocation());
		}
		keepForPlanned = buildable;
	}
	// Why a planned center is not built: its site, the front and the builders.
	if (planned && TheGlobalData->m_aiTrace && (now / (LOGICFRAMES_PER_SECOND / 2)) % 30 == 1)
		for (BuildListInfo *info = m_player->getBuildList(); info; info = info->getNext())
		{
			const ThingTemplate *t = TheThingFactory->findTemplate(info->getTemplateName());
			if (!t || !t->isKindOf(KINDOF_FS_SUPPLY_CENTER) || !info->isPriorityBuild() || !info->isBuildable() || info->getObjectID() != INVALID_ID)
				continue;
			Object *dozer = findDozer(info->getLocation());
			printf("GX_CLAIM_STUCK %u %d %.0f %.0f cash=%u cost=%u safe=%d closer=%d auto=%d dozer=%d canmake=%d stamp=%u\n", now,
			       m_player->getPlayerIndex(), info->getLocation()->x, info->getLocation()->y, cash, cost,
			       int(isLocationSafe(info->getLocation(), t)), int(isCloserToEnemy(info->getLocation())), int(info->isAutomaticBuild()),
			       dozer ? int(dozer->getID()) : -1, dozer ? int(TheBuildAssistant->canMakeUnit(dozer, t)) : -1, info->getObjectTimestamp());
		}
	if (cash >= cost)
	{
		if (keepForPlanned)
			m_claimHold = Int(cost);
		if (planned)
			return;
		queueNextSupplyCenter();
		m_claimDueSince = 0;
		if (TheGlobalData->m_aiTrace)
			printf("GX_CLAIM_SUPPLIES %u %d %d %d %.0f %.0f %d\n", now, m_player->getPlayerIndex(), working, wanted,
			       pile->getPosition()->x, pile->getPosition()->y, int(hasPlannedSupplyCenter()));
		return;
	}
	// Short of its price: it stays in the bank, planned or not, unless the enemy is in the base.
	if (armedValueNear(m_baseCenter, max(300.0f, 1.5f * m_baseRadius), FALSE) > 0)
		return;
	if (m_claimDueLevel != wanted)
	{
		m_claimDueLevel = wanted;
		m_claimDueSince = now;
	}
	if (keepForPlanned || (savesBeforePlanning && now < m_claimDueSince + 60u * LOGICFRAMES_PER_SECOND))
	{
		m_claimHold = Int(cost);
		if (TheGlobalData->m_aiTrace && (now / (LOGICFRAMES_PER_SECOND / 2)) % 30 == 1)
			printf("GX_CLAIM_HOLD %u %d %d %d %u %d\n", now, m_player->getPlayerIndex(), working, wanted, cash, int(planned));
	}
}

// How far along the way from our base to the enemy's a point lies: 0 at home, 1 at theirs; 0 with no enemy base. The
// enemy is the chosen one, else (in the first seconds, before one is chosen) the enemy base nearest to ours.
Real AIPlayer::shareTowardEnemy(const Coord3D &pos)
{
	if (!m_baseCenterSet || !ThePlayerList)
		return 0.0f;
	const Player *chosen = getAiEnemy();
	Real best = -1.0f;
	Coord3D enemyBase;
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		const Player *p = ThePlayerList->getNthPlayer(i);
		if (!p || p == m_player || (chosen && p != chosen) || !p->isPlayerActive() ||
		    m_player->getRelationship(p->getDefaultTeam()) != ENEMIES)
			continue;
		Region2D bounds;
		getPlayerStructureBounds(&bounds, p->getPlayerIndex());
		if (bounds.hi.x < bounds.lo.x || bounds.hi.y < bounds.lo.y)
			continue;
		Coord3D c;
		c.set((bounds.lo.x + bounds.hi.x) * 0.5f, (bounds.lo.y + bounds.hi.y) * 0.5f, 0.0f);
		const Real d = wingDist(c, m_baseCenter);
		if (best < 0.0f || d < best)
		{
			best = d;
			enemyBase = c;
		}
	}
	if (best < 0.0f)
		return 0.0f;
	const Real own = sqrtf(wingDist(pos, m_baseCenter));
	const Real theirs = sqrtf(wingDist(pos, enemyBase));
	return own + theirs > 0.0f ? own / (own + theirs) : 0.0f;
}

// GeneralsX @feature ClaudeCode 26/12/2026 Janis: one builder puts up a supply center and then the War Factory, the
// other the second supply center and then the second War Factory. Before minute 6 a War Factory waits while there
// are as many as working supply centers (a center under construction counts), unless the bank is rich.
Bool AIPlayer::holdExtraFactory(const ThingTemplate *plan)
{
	if (!plan || !plan->isKindOf(KINDOF_FS_WARFACTORY) || !TheGameLogic->followsAIRules(AI_RULES_OPENING_SUPPLIES) ||
	    !isMaverickAI() || isRushAI() || TheGameLogic->isInSinglePlayerGame() || m_wingRole == WingPocket ||
	    TheGameLogic->getFrame() >= 360u * LOGICFRAMES_PER_SECOND || m_player->getMoney()->countMoney() >= 15000)
		return FALSE;
	if (buildsTwoArmsDealersEarly())
		return FALSE;
	Int factories = 0, centers = 0;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || o->isEffectivelyDead())
			continue;
		if (o->isKindOf(KINDOF_FS_WARFACTORY))
			++factories;
		else if (o->isKindOf(KINDOF_FS_SUPPLY_CENTER) && (o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) || hasSuppliesNearby(o)))
			++centers;
	}
	const Bool hold = factories > 0 && (factories >= centers || tunnelBeforeFactory());
	if (hold && TheGlobalData->m_aiTrace && TheGameLogic->getFrame() % (10u * LOGICFRAMES_PER_SECOND) == 0)
		printf("GX_FACTORY_HOLD %u %d %s %d %d\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), plan->getName().str(),
		       factories, centers);
	return hold;
}

// GeneralsX @feature ClaudeCode 26/12/2026 See AI_RULES_SUPPLY_SPOT. Trucks dock at the near edge of a China supply
// center and a GLA stash, and at one point beside the middle of an American one; the gap between pile and building
// decides how far they drive. A circle round the pile at that gap, from the side facing the base outward in steps of
// 15 degrees, a cell further out where nothing fits.
Bool AIPlayer::supplyCenterSpot(const Object *pile, const ThingTemplate *center, Real towardBase, Bool ownBaseOnly, Coord3D *spot)
{
	const AsciiString &side = m_player->getSide();
	const Real glaGap = TheGameLogic->followsAIRules(AI_RULES_GLA_STASH_CLOSER) ? SUPPLY_GAP_GLA_CLOSER : SUPPLY_GAP_GLA;
	const Real gap = side.startsWith("GLA") ? glaGap : (side.startsWith("China") ? SUPPLY_GAP_CHINA : SUPPLY_GAP_USA);
	const Real want = pile->getGeometryInfo().getBoundingCircleRadius() + center->getTemplateGeometryInfo().getBoundingCircleRadius() + gap;
	const Real angle = center->getPlacementViewAngle();
	const Coord3D &at = *pile->getPosition();
	Bool found = FALSE;
	for (Int step = 0; step <= 24 && !found; ++step)
	{
		const Real a = towardBase + (step % 2 ? 1.0f : -1.0f) * Real((step + 1) / 2) * (PI / 12.0f);
		for (Int extra = 0; extra <= 2 && !found; ++extra)
		{
			Coord3D p = at;
			p.x += Cos(a) * (want + extra * PATHFIND_CELL_SIZE_F);
			p.y += Sin(a) * (want + extra * PATHFIND_CELL_SIZE_F);
			// At ground height: the engine's distance to the supplies compares the shapes in 3D, and at height 0 a spot
			// too close to the pile passed here and was refused when the builder came.
			p.z = TheTerrainLogic->getGroundHeight(p.x, p.y);
			if ((!ownBaseOnly || (isInOwnBase(&p) && isLocationSafe(&p, center))) &&
			    TheBuildAssistant->isLocationLegalToBuild(&p, center, angle, BuildAssistant::CLEAR_PATH |
			        BuildAssistant::TERRAIN_RESTRICTIONS | BuildAssistant::NO_OBJECT_OVERLAP, nullptr, m_player) == LBC_OK)
			{
				*spot = p;
				spot->z = 0.0f;	// build list locations are ground relative
				found = TRUE;
			}
		}
	}
	TheTerrainVisual->removeAllBibs();	// isLocationLegalToBuild adds bib feedback
	return found;
}

namespace
{
std::vector<Coord3D> fullSupplyPiles()
{
	static const NameKeyType warehouseKey = NAMEKEY("SupplyWarehouseDockUpdate");
	std::vector<Coord3D> piles;
	for (Object *pile = TheGameLogic->getFirstObject(); pile; pile = pile->getNextObject())
		if (pile->isKindOf(KINDOF_SUPPLY_SOURCE) && !pile->isEffectivelyDead())
			if (const SupplyWarehouseDockUpdate *dock = (const SupplyWarehouseDockUpdate *)pile->findUpdateModule(warehouseKey); dock && dock->getBoxesStored() > 0)
				piles.push_back(*pile->getPosition());
	return piles;
}

Bool isNearOne(const std::vector<Coord3D> &piles, const Coord3D &at)
{
	return std::any_of(piles.begin(), piles.end(), [&at](const Coord3D &pile) { return wingDist(pile, at) <= sqr(600.0f); });
}
}

// TRUE for a planned supply center that would be sold again.
Bool AIPlayer::findsNoSupplies(const ThingTemplate *plan, const Coord3D &at) const
{
	return plan->isKindOf(KINDOF_FS_SUPPLY_CENTER) && TheGameLogic->followsAIRules(AI_RULES_SELL_EMPTY_SUPPLY_CENTERS) && isMaverickAI() &&
	    !TheGameLogic->isInSinglePlayerGame() && m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_FS_SUPPLY_CENTER), KINDOFMASK_NONE) > 0 &&
	    !isNearOne(fullSupplyPiles(), at);
}

// @feature TigerWare 02/01/2027 Janis: a supply center whose supplies have run out is worth more sold. The one nearest to
// the base stays, as factories and everything after them need it.
void AIPlayer::sellEmptySupplyCenters()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	if (!TheGameLogic->followsAIRules(AI_RULES_SELL_EMPTY_SUPPLY_CENTERS) || !isMaverickAI() || TheGameLogic->isInSinglePlayerGame() || !m_baseCenterSet ||
	    (now / LOGICFRAMES_PER_SECOND) % 15 != 0)
		return;
	std::vector<Object *> centers;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		if (o->getControllingPlayer() == m_player && o->isKindOf(KINDOF_FS_SUPPLY_CENTER) && !o->isEffectivelyDead() &&
		    !o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) && !o->testStatus(OBJECT_STATUS_SOLD))
			centers.push_back(o);
	if (centers.size() < 2)
		return;
	const auto nearest = [&centers](const Coord3D &to) {
		return *std::min_element(centers.begin(), centers.end(), [&to](const Object *a, const Object *b) { return wingDist(*a->getPosition(), to) < wingDist(*b->getPosition(), to); });
	};
	const std::vector<Coord3D> piles = fullSupplyPiles();
	std::set<ObjectID> needed = { nearest(m_baseCenter)->getID() };
	for (const Coord3D &pile : piles)
		if (const Object *center = nearest(pile); wingDist(*center->getPosition(), pile) <= sqr(1500.0f))
			needed.insert(center->getID());
	for (Object *center : centers)
	{
		if (needed.count(center->getID()) || isNearOne(piles, *center->getPosition()) || !canBeSold(center))
			continue;
		for (BuildListInfo *info = m_player->getBuildList(); info; info = info->getNext())
			if (info->getObjectID() == center->getID())
				cancelPlan(info);
		if (TheGlobalData->m_aiTrace)
			printf("GX_SELLS_EMPTY %u %d %d %s %u\n", now, m_player->getPlayerIndex(), int(center->getID()), center->getTemplate()->getName().str(), UnsignedInt(centers.size()));
		TheBuildAssistant->sellObject(center);
		return;
	}
}
