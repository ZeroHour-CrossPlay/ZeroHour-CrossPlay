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

// AIPlayerTunnelWaves.cpp ////////////////////////////////////////////////////////////////////////
// GeneralsX @feature ClaudeCode 23/12/2026 Janis: GLA players move their army across the map through tunnels. Where the
// enemy base is far, the AI digs a forward tunnel on the way there, short of the enemy's base and away from what it
// knows of the enemy; an attack wave then goes into the network at home and comes out at the forward tunnel instead
// of walking the whole way.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"
#include "Common/TunnelTracker.h"

using namespace MaverickAI;

namespace
{
Bool usableTunnel(const Object *o, const Player *player)
{
	return o && o->getControllingPlayer() == player && !o->isEffectivelyDead() && o->isKindOf(KINDOF_STRUCTURE) &&
	       o->getContain() && o->getContain()->isTunnelContain() && !isSneakAttackTunnel(o) && wingFinished(o);
}
}

Bool AIPlayer::wantsTunnelWaves() const
{
	return TheGameLogic->followsAIRules(AI_RULES_TUNNEL_WAVES) && m_baseCenterSet && m_player->getSide().startsWith("GLA") &&
	       (isMaverickAI() || isRushAI());
}

Bool AIPlayer::walksToForwardTunnel(const Object *worker) const
{
	if (!worker || !TheGameLogic->followsAIRules(AI_RULES_EARLY_FORWARD_TUNNEL) || TheGameLogic->isInSinglePlayerGame())
		return FALSE;
	return m_forwardWorker != INVALID_ID && worker->getID() == m_forwardWorker;
}

// Several enemies and one of them close, as on Defcon (2195; the next larger map, Twilight Flame, has 2828).
Bool AIPlayer::wantsEarlyArmsDealers() const
{
	if (!TheGameLogic->followsAIRules(AI_RULES_TUNNEL_BEFORE_FACTORY) || !m_player->getSide().startsWith("GLA") || !m_baseCenterSet)
		return FALSE;
	Int enemies = 0;
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		Player *p = ThePlayerList->getNthPlayer(i);
		if (p && p != m_player && p->isPlayableSide() && p->isPlayerActive() && p->getDefaultTeam() &&
		    m_player->getRelationship(p->getDefaultTeam()) == ENEMIES)
			++enemies;
	}
	return enemies > 1 && wingNearestEnemy() < 2500.0f;
}

// While the first forward tunnel is still to be put down.
Bool AIPlayer::tunnelBeforeFactory() const
{
	return TheGameLogic->followsAIRules(AI_RULES_TUNNEL_BEFORE_FACTORY) && wantsTunnelWaves() && m_forwardTunnel == INVALID_ID &&
	       TheGameLogic->getFrame() < 120u * LOGICFRAMES_PER_SECOND && (m_forwardWorker != INVALID_ID || m_forwardNext == 0);
}

Bool AIPlayer::nearestEnemyStart(const Coord3D &from, Coord3D *start) const
{
	Real best = 1.0e18f;
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		Player *p = ThePlayerList->getNthPlayer(i);
		Coord3D at;
		if (!p || p == m_player || !p->isPlayableSide() || !p->isPlayerActive() || !p->hasAnyObjects() || !p->getDefaultTeam() ||
		    m_player->getRelationship(p->getDefaultTeam()) != ENEMIES || !maverickStartPositionLoc(p->getMpStartIndex(), &at) ||
		    wingDist(at, from) >= best)
			continue;
		best = wingDist(at, from);
		*start = at;
	}
	return best < 1.0e18f;
}

// A tunnel beside our own Supply Stash, on the enemy's side of it: the stash nearest to an enemy first.
void AIPlayer::digSupplyTunnels(UnsignedInt now)
{
	const UnsignedInt second = LOGICFRAMES_PER_SECOND;
	if (!TheGameLogic->followsAIRules(AI_RULES_SUPPLY_TUNNELS) || !wantsTunnelWaves() || TheGameLogic->isInSinglePlayerGame() ||
	    TheGameLogic->isNoRushActive() || now < 30u * second || now > 360u * second || now < m_supplyTunnelCheck)
		return;
	m_supplyTunnelCheck = now + 2u * second;
	std::vector<const Object *> stashes, tunnels;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || o->isEffectivelyDead() || !o->isKindOf(KINDOF_STRUCTURE))
			continue;
		if (o->isKindOf(KINDOF_FS_SUPPLY_CENTER) && (o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) || hasSuppliesNearby(o)))
			stashes.push_back(o);
		else if (o->getContain() && o->getContain()->isTunnelContain() && !isSneakAttackTunnel(o))
			tunnels.push_back(o);
	}
	const Object *stash = nullptr;
	Coord3D enemy{};
	Real nearest = 1.0e18f;
	Int covered = 0;
	for (const Object *s : stashes)
	{
		Bool has = FALSE;
		for (const Object *t : tunnels)
		{
			const Bool near_ = wingDist(*t->getPosition(), *s->getPosition()) < sqr(350.0f);
			// One at a time.
			if (near_ && t->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))
				return;
			has = has || near_;
		}
		covered += has;
		Coord3D start;
		if (has || !nearestEnemyStart(*s->getPosition(), &start) || wingDist(start, *s->getPosition()) >= nearest)
			continue;
		nearest = wingDist(start, *s->getPosition());
		stash = s;
		enemy = start;
	}
	if (!stash || covered >= (now < 180u * second ? 1 : 2))
		return;
	const Coord3D &at = *stash->getPosition();
	if (armedValueNear(at, 450.0f, FALSE) > armedValueNear(at, 450.0f, TRUE))
		return;
	Object *worker = findDozer(&at);
	const ThingTemplate *tunnel = worker ? tunnelTemplateOf(worker) : nullptr;
	if (!tunnel || Int(m_player->getMoney()->countMoney()) < tunnel->calcCostToBuild(m_player) + max(0, m_tunnelHold))
		return;
	// Not on the way between the stash and its pile.
	const Object *pile = nullptr;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		if (o->isKindOf(KINDOF_STRUCTURE) && o->isKindOf(KINDOF_SUPPLY_SOURCE) && !o->isEffectivelyDead() &&
		    (!pile || wingDist(*o->getPosition(), at) < wingDist(*pile->getPosition(), at)))
			pile = o;
	const Real out = stash->getGeometryInfo().getBoundingCircleRadius() + 80.0f;
	const Real len = max(1.0f, sqrtf(nearest));
	const Real ux = (enemy.x - at.x) / len, uy = (enemy.y - at.y) / len;
	for (Real turn : {0.0f, 1.0f, -1.0f, 1.8f, -1.8f})
	{
		Coord3D spot = {at.x + (ux * Cos(turn) - uy * Sin(turn)) * out, at.y + (uy * Cos(turn) + ux * Sin(turn)) * out, 0.0f};
		spot.z = TheTerrainLogic->getGroundHeight(spot.x, spot.y);
		if (pile && wingDist(*pile->getPosition(), spot) < sqr(pile->getGeometryInfo().getBoundingCircleRadius() + 70.0f))
			continue;
		if (!digTunnelNear(worker, tunnel, spot, 0.0f, 60.0f))
			continue;
		if (TheGlobalData->m_aiTrace)
			printf("GX_SUPPLY_TUNNEL %u %d %d %.0f %.0f\n", now, m_player->getPlayerIndex(), int(stash->getID()), spot.x, spot.y);
		m_strategy = "Tunnel at supply";
		return;
	}
	m_supplyTunnelCheck = now + 15u * second;
}

// Where top players dig their first tunnel out of the base: 38 to 55% of the way to the nearest enemy, beside a derrick
// or a big pile there, else on the line between the bases. Not where enemies are known to stand, nor in a base.
Bool AIPlayer::earlyForwardSpot(const Object *worker, Coord3D *spot) const
{
	const Int me = m_player->getPlayerIndex();
	Coord3D enemyAt{};
	Real way = 1.0e9f;
	std::vector<Coord3D> bases;
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		Player *p = ThePlayerList->getNthPlayer(i);
		Coord3D start;
		if (!p || p == m_player || !p->isPlayableSide() || !p->isPlayerActive() || !p->hasAnyObjects() || !p->getDefaultTeam() ||
		    !maverickStartPositionLoc(p->getMpStartIndex(), &start))
			continue;
		bases.push_back(start);
		const Real d = sqrtf(wingDist(start, m_baseCenter));
		if (m_player->getRelationship(p->getDefaultTeam()) == ENEMIES && d < way)
		{
			way = d;
			enemyAt = start;
		}
	}
	// A neighbour close by is reached on foot.
	if (way > 1.0e8f || way < 900.0f)
		return FALSE;
	struct Place { Coord3D at; Real worth; };
	std::vector<Place> places;
	static const NameKeyType warehouseKey = NAMEKEY("SupplyWarehouseDockUpdate");
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (!o->isKindOf(KINDOF_STRUCTURE) || o->isEffectivelyDead())
			continue;
		Real worth = 0.0f;
		if (strstr(o->getTemplate()->getName().str(), "OilDerrick"))
			worth = 1.0f;
		else if (o->isKindOf(KINDOF_SUPPLY_SOURCE))
		{
			SupplyWarehouseDockUpdate *pile = (SupplyWarehouseDockUpdate *)o->findUpdateModule(warehouseKey);
			if (pile && pile->getBoxesStored() * TheGlobalData->m_baseValuePerSupplyBox >= 15000)
				worth = 0.6f;
		}
		if (worth > 0.0f)
			places.push_back({maverickComputeOffsetToward(*o->getPosition(), m_baseCenter,
			    o->getGeometryInfo().getBoundingCircleRadius() + 60.0f), worth});
	}
	const Real ux = (enemyAt.x - m_baseCenter.x) / way, uy = (enemyAt.y - m_baseCenter.y) / way;
	for (Real side : {0.0f, 0.15f, -0.15f, 0.3f, -0.3f})
		places.push_back({{m_baseCenter.x + (0.45f * ux - side * uy) * way, m_baseCenter.y + (0.45f * uy + side * ux) * way, 0.0f}, 0.2f});
	Region3D extent;
	TheTerrainLogic->getExtent(&extent);
	Real best = -1.0e9f;
	for (Place &p : places)
	{
		const Real home = sqrtf(wingDist(p.at, m_baseCenter)), away = sqrtf(wingDist(p.at, enemyAt));
		const Real share = home / (home + away);
		if (share < 0.38f || share > 0.55f || p.at.x < extent.lo.x + 60.0f || p.at.x > extent.hi.x - 60.0f ||
		    p.at.y < extent.lo.y + 60.0f || p.at.y > extent.hi.y - 60.0f)
			continue;
		const Real score = p.worth - 4.0f * fabsf(share - 0.45f) - ((home + away) / way - 1.0f);
		if (score <= best)
			continue;
		Bool taken = FALSE;
		for (const Coord3D &b : bases)
			taken = taken || wingDist(b, p.at) < sqr(500.0f);
		if (taken || armedValueNear(p.at, 500.0f, FALSE) > 0)
			continue;
		for (Object *o = TheGameLogic->getFirstObject(); o && !taken; o = o->getNextObject())
			taken = o->isKindOf(KINDOF_STRUCTURE) && !o->isEffectivelyDead() && m_player->getRelationship(o->getTeam()) == ENEMIES &&
			        maverickKnowsAbout(o, me) && wingDist(*o->getPosition(), p.at) < sqr(400.0f);
		p.at.z = TheTerrainLogic->getGroundHeight(p.at.x, p.at.y);
		if (taken || !TheAI->pathfinder()->clientSafeQuickDoesPathExist(worker->getAI()->getLocomotorSet(), worker->getPosition(), &p.at))
			continue;
		best = score;
		*spot = p.at;
	}
	return best > -1.0e8f;
}

void AIPlayer::digForwardTunnel(UnsignedInt now)
{
	const UnsignedInt second = LOGICFRAMES_PER_SECOND;
	// Called every half second by the tactics, on a timer of its own: no frame arithmetic.
	const Bool early = TheGameLogic->followsAIRules(AI_RULES_EARLY_FORWARD_TUNNEL) && !TheGameLogic->isInSinglePlayerGame();
	m_tunnelHold = 0;
	if (!wantsTunnelWaves() || now < (early ? 15u : 240u) * second || TheGameLogic->isNoRushActive())
		return;
	const Int me = m_player->getPlayerIndex();

	Object *forward = TheGameLogic->findObjectByID(m_forwardTunnel);
	if (m_forwardDigger != INVALID_ID && m_forwardWorker == INVALID_ID && (!forward || forward->isEffectivelyDead() || wingFinished(forward)))
	{
		Object *digger = TheGameLogic->findObjectByID(m_forwardDigger);
		if (digger && digger->getAI())
			digger->getAI()->setIsRecruitable(TRUE);
		m_forwardDigger = INVALID_ID;
	}
	// At least a third of the way to an enemy's start, as counted for the players.
	const auto onTheWay = [this](const Coord3D *at) {
		for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
		{
			Player *p = ThePlayerList->getNthPlayer(i);
			Coord3D start;
			if (p && p != m_player && p->isPlayableSide() && p->isPlayerActive() && p->getDefaultTeam() &&
			    m_player->getRelationship(p->getDefaultTeam()) == ENEMIES && maverickStartPositionLoc(p->getMpStartIndex(), &start) &&
			    2.0f * sqrtf(wingDist(*at, m_baseCenter)) >= sqrtf(wingDist(*at, start)))
				return TRUE;
		}
		return FALSE;
	};
	if (m_forwardTunnel != INVALID_ID && (!forward || forward->isEffectivelyDead()))
	{
		if (TheGlobalData->m_aiTrace)
			printf("GX_FORWARD_TUNNEL_LOST %u %d %d\n", now, me, int(m_forwardTunnel));
		m_forwardTunnel = INVALID_ID;
		m_forwardNext = now + 120u * second;
		return;
	}

	// The worker on its way: dig on arrival.
	if (m_forwardWorker != INVALID_ID)
	{
		Object *w = TheGameLogic->findObjectByID(m_forwardWorker);
		if (!w || w->isEffectivelyDead() || !w->getAI() || now >= m_forwardGiveUp)
		{
			if (TheGlobalData->m_aiTrace)
				printf("GX_FORWARD_TUNNEL_FAIL %u %d %s\n", now, me, !w || w->isEffectivelyDead() ? "worker" : "late");
			m_forwardWorker = INVALID_ID;
			m_forwardNext = now + 120u * second;
			return;
		}
		if (early && TheGlobalData->m_aiTrace)
		{
			const Coord3D *goal = w->getAI()->getGoalPosition();
			SupplyTruckAIInterface *gather = w->getAI()->getSupplyTruckAIInterface();
			printf("GX_FORWARD_WALK %u %d %d %.0f idle %d moving %d goal %.0f %.0f gather %d %d money %u barracks %d\n", now, me, int(w->getID()),
			       sqrtf(wingDist(*w->getPosition(), m_forwardSpot)), int(w->getAI()->isIdle()), int(w->getAI()->isMoving()),
			       goal ? goal->x : 0.0f, goal ? goal->y : 0.0f, gather ? int(gather->isCurrentlyFerryingSupplies()) : -1,
			       gather ? int(gather->isForcedIntoWantingState()) : -1, m_player->getMoney()->countMoney(), int(tunnelTemplateOf(w) != nullptr));
		}
		// Janis: the money comes in while it walks. Only the last 10 s before it can dig keep the price in the bank.
		if (early && wingDist(*w->getPosition(), m_forwardSpot) <= sqr(410.0f))
			for (Object *o = TheGameLogic->getFirstObject(); o && !m_tunnelHold; o = o->getNextObject())
				if (o->getControllingPlayer() == m_player && !o->isEffectivelyDead() && o->isKindOf(KINDOF_FS_BARRACKS) &&
				    (!o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) || o->getConstructionPercent() >= 50.0f))
					m_tunnelHold = m_forwardPrice;
		if (wingDist(*w->getPosition(), m_forwardSpot) > sqr(160.0f))
		{
			if (w->getAI()->isIdle())
				routeMove(w, m_forwardSpot);
			return;
		}
		const ThingTemplate *tunnel = tunnelTemplateOf(w);
		if (!tunnel || !digTunnelNear(w, tunnel, m_forwardSpot, 0.0f, 240.0f))
			return;
		for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
			if (o->getControllingPlayer() == m_player && o->isKindOf(KINDOF_STRUCTURE) && o->getContain() &&
			    o->getContain()->isTunnelContain() && !o->isEffectivelyDead() && wingDist(*o->getPosition(), m_forwardSpot) < sqr(300.0f) &&
			    o->getID() > m_forwardTunnel)
				m_forwardTunnel = o->getID();
		m_forwardWorker = INVALID_ID;
		if (TheGlobalData->m_aiTrace)
			printf("GX_FORWARD_TUNNEL_DIG %u %d %d %.0f %.0f\n", now, me, int(m_forwardTunnel), m_forwardSpot.x, m_forwardSpot.y);
		return;
	}
	if (forward || now < m_forwardNext || now < m_forwardCheck)
		return;
	m_forwardCheck = now + (early ? 2u : 10u) * second;

	if (early)
	{
		// A tunnel of ours on the way already serves (one dug for the Sneak Attack's raid, at oil or beside an ally).
		Int workers = 0;
		for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		{
			if (o->getControllingPlayer() != m_player || o->isEffectivelyDead())
				continue;
			workers += o->isKindOf(KINDOF_DOZER);
			if (usableTunnel(o, m_player) && !isInOwnBase(o->getPosition()) && onTheWay(o->getPosition()))
			{
				m_forwardTunnel = o->getID();
				return;
			}
		}
		Object *digger = workers >= 3 ? findDozer(&m_baseCenter) : nullptr;
		Coord3D at;
		if (!digger || !digger->getAI() || !earlyForwardSpot(digger, &at))
			return;
		// Its price: the tunnel cannot be bought before the Barracks stands, so it is looked up without that.
		m_forwardPrice = 0;
		const CommandSet *set = TheControlBar->findCommandSet(digger->getCommandSetString());
		for (Int i = 0; set && i < MAX_COMMANDS_PER_SET && !m_forwardPrice; ++i)
		{
			const CommandButton *button = set->getCommandButton(i);
			const ThingTemplate *structure = button ? button->getThingTemplate() : nullptr;
			if (structure && button->getCommandType() == GUI_COMMAND_DOZER_CONSTRUCT && maverickTemplateHasModule(structure, "TunnelContain"))
				m_forwardPrice = structure->calcCostToBuild(m_player);
		}
		if (!m_forwardPrice)
			return;
		m_forwardSpot = at;
		m_forwardWorker = digger->getID();
		// The scripts' worker teams took it on its way and called it back to their gathering point.
		m_forwardDigger = digger->getID();
		digger->getAI()->setIsRecruitable(FALSE);
		m_forwardGiveUp = now + 150u * second;
		// A move ordered by the AI to a unit that is not idle lasts 20 s, then the unit goes back to what it did before: fresh
		// from the Command Center it walked back to finish leaving that.
		digger->getAI()->aiIdle(CMD_FROM_AI);
		routeMove(digger, at);
		if (TheGlobalData->m_aiTrace)
			printf("GX_FORWARD_TUNNEL_GO %u %d %d %.0f %.0f\n", now, me, int(digger->getID()), at.x, at.y);
		return;
	}

	// Only where the enemy base is far.
	Player *enemy = getAiEnemy();
	Coord3D start;
	if (!enemy || !maverickStartPositionLoc(enemy->getMpStartIndex(), &start))
		return;
	const Real dx = m_baseCenter.x - start.x, dy = m_baseCenter.y - start.y;
	const Real dist = sqrtf(dx * dx + dy * dy);
	if (dist < 2000.0f)
		return;
	// A tunnel of ours there already (one dug for the Sneak Attack's raid or beside an ally) serves.
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		if (usableTunnel(o, m_player) && !isInOwnBase(o->getPosition()) && wingDist(*o->getPosition(), start) < sqr(1500.0f))
		{
			m_forwardTunnel = o->getID();
			return;
		}
	Object *home = nullptr;
	for (Object *o = TheGameLogic->getFirstObject(); o && !home; o = o->getNextObject())
		if (usableTunnel(o, m_player) && isInOwnBase(o->getPosition()))
			home = o;
	Object *worker = home ? findDozer(&m_baseCenter) : nullptr;
	const ThingTemplate *tunnel = worker ? tunnelTemplateOf(worker) : nullptr;
	if (!tunnel || m_player->getMoney()->countMoney() < tunnel->calcCostToBuild(m_player) + 1000)
		return;
	Int workers = 0;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		workers += o->getControllingPlayer() == m_player && o->isKindOf(KINDOF_DOZER) && !o->isEffectivelyDead();
	if (workers < 3)
		return;

	// On the way, 1000 to 1400 short of their base, a little to either side; nothing of theirs known near.
	const Real ux = dx / dist, uy = dy / dist;
	for (Real back = 1000.0f; back <= 1400.0f; back += 200.0f)
		for (Real side : {0.0f, 300.0f, -300.0f})
		{
			Coord3D at = {start.x + ux * back - uy * side, start.y + uy * back + ux * side, 0.0f};
			at.z = TheTerrainLogic->getGroundHeight(at.x, at.y);
			if (armedValueNear(at, 650.0f, FALSE) > 0 || m_influence.enemyAt(at.x, at.y) > 0.5f ||
			    !TheAI->pathfinder()->clientSafeQuickDoesPathExist(worker->getAI()->getLocomotorSet(), worker->getPosition(), &at))
				continue;
			Bool seen = FALSE;
			for (Object *o = TheGameLogic->getFirstObject(); o && !seen; o = o->getNextObject())
				seen = o->isKindOf(KINDOF_STRUCTURE) && !o->isEffectivelyDead() && m_player->getRelationship(o->getTeam()) == ENEMIES &&
				       maverickKnowsAbout(o, me) && wingDist(*o->getPosition(), at) < sqr(500.0f);
			if (seen)
				continue;
			m_forwardSpot = at;
			m_forwardWorker = worker->getID();
			m_forwardGiveUp = now + 90u * second;
			routeMove(worker, at);
			if (TheGlobalData->m_aiTrace)
				printf("GX_FORWARD_TUNNEL_GO %u %d %d %.0f %.0f\n", now, me, int(worker->getID()), at.x, at.y);
			return;
		}
}

// A wave unit whose target is far nearer the forward tunnel goes in by the home tunnel near it.
Bool AIPlayer::sendThroughTunnel(Object *unit, const Coord3D &dest)
{
	if (!wantsTunnelWaves())
		return FALSE;
	Object *forward = TheGameLogic->findObjectByID(m_forwardTunnel);
	TunnelTracker *network = m_player->getTunnelSystem();
	if (!usableTunnel(forward, m_player) || !network || !network->isValidContainerFor(unit, TRUE) || unit->isKindOf(KINDOF_DOZER) ||
	    isTakingOil(unit))
		return FALSE;
	const Coord3D &pos = *unit->getPosition();
	if (wingDist(pos, dest) < sqr(sqrtf(wingDist(*forward->getPosition(), dest)) + 1200.0f))
		return FALSE;
	// The exit must not be a fight we are losing.
	if (armedValueNear(*forward->getPosition(), 450.0f, FALSE) > armedValueNear(*forward->getPosition(), 450.0f, TRUE) + 600)
		return FALSE;
	Object *entry = nullptr;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		if (o != forward && usableTunnel(o, m_player) && wingDist(*o->getPosition(), pos) < sqr(500.0f) &&
		    (!entry || wingDist(*o->getPosition(), pos) < wingDist(*entry->getPosition(), pos)))
			entry = o;
	if (!entry)
		return FALSE;
	Int slot = -1;
	Int riding = 0;
	for (Int i = 0; i < 24; ++i)
	{
		if (m_tunnelRide[i].unit == INVALID_ID)
		{
			if (slot < 0)
				slot = i;
		}
		else
			++riding;
	}
	if (slot < 0 || Int(network->getContainCount()) + riding >= network->getContainMax())
		return FALSE;
	m_tunnelRide[slot] = {unit->getID(), forward->getID(), entry->getID(), dest, TheGameLogic->getFrame() + 60u * LOGICFRAMES_PER_SECOND};
	unit->getAI()->aiEnter(entry, CMD_FROM_AI);
	return TRUE;
}

// Riders come out at the forward tunnel and go on to the wave's target.
void AIPlayer::driveTunnelRides(UnsignedInt now)
{
	if (!TheGameLogic->followsAIRules(AI_RULES_TUNNEL_WAVES))
		return;
	Int sent = 0, out = 0;
	for (TunnelRide &r : m_tunnelRide)
	{
		if (r.unit == INVALID_ID)
			continue;
		Object *u = TheGameLogic->findObjectByID(r.unit);
		Object *exit = TheGameLogic->findObjectByID(r.exit);
		if (!u || u->isEffectivelyDead() || !u->getAI() || now >= r.until)
		{
			r = TunnelRide();
			continue;
		}
		if (u->isContained())
		{
			if (!exit || exit->isEffectivelyDead())
			{
				// The forward tunnel fell: out where it went in, and on foot from there.
				Object *entry = TheGameLogic->findObjectByID(r.entry);
				if (entry && !entry->isEffectivelyDead())
				{
					u->getAI()->aiExit(entry, CMD_FROM_AI);
					r.exit = r.entry;
				}
				else
					r = TunnelRide();
				continue;
			}
			u->getAI()->aiExit(exit, CMD_FROM_AI);
			++sent;
			continue;
		}
		// Out of the network (or never got in): on to the target.
		if (!u->getAI()->getEnterTarget())
		{
			u->getAI()->aiAttackMoveToPosition(&r.dest, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
			r = TunnelRide();
			++out;
		}
	}
	if (TheGlobalData->m_aiTrace && (sent || out))
		printf("GX_TUNNEL_RIDE %u %d %d %d\n", now, m_player->getPlayerIndex(), sent, out);
}
