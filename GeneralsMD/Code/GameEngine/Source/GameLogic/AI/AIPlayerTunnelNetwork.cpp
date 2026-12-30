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

// AIPlayerTunnelNetwork.cpp ///////////////////////////////////////////////////////////////////
// GLA tunnels as one transport network for the defense of outlying tunnels.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"

using namespace MaverickAI;

// Build cost of the armed ground units of our allies near a point.
Int MaverickAI::alliedArmyNear(const Player *player, const Coord3D &pos, Real range)
{
	Int value = 0;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		const Player *owner = o->getControllingPlayer();
		if (!owner || owner == player || o->isEffectivelyDead() || o->isContained() || !o->isKindOf(KINDOF_CAN_ATTACK) ||
		    o->isKindOf(KINDOF_AIRCRAFT) || player->getRelationship(o->getTeam()) != ALLIES || wingDist(*o->getPosition(), pos) > sqr(range))
			continue;
		value += o->getTemplate()->calcCostToBuild(owner);
	}
	return value;
}

// GeneralsX @feature TigerWare 18/12/2026 Like a GLA player: idle units at home ride the network
// to an outlying tunnel under attack instead of walking, and only healthy fighters leave there.
void AIPlayer::reinforceThroughTunnels()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	const UnsignedInt second = LOGICFRAMES_PER_SECOND;
	TunnelTracker *network = m_player->getTunnelSystem();
	// The Sneak Attack has the network while it loads, flies and raids.
	if (now % (2 * second) != 0 || !network || m_sneakLoading || now < m_sneakOrders ||
	    (m_sneakExit != INVALID_ID && now < m_sneakWave + 30 * second))
		return;

	const Bool allyAware = TheGameLogic->followsAIRules(AI_RULES_HIT_AND_RUN);
	Object *home = nullptr, *besieged = nullptr;
	Int worst = 0;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || !wingFinished(o) || !o->isKindOf(KINDOF_STRUCTURE) ||
		    !o->getContain() || !o->getContain()->isTunnelContain() || isSneakAttackTunnel(o))
			continue;
		const Coord3D &pos = *o->getPosition();
		if (isInOwnBase(&pos))
		{
			if (!home || wingDist(pos, m_baseCenter) < wingDist(*home->getPosition(), m_baseCenter))
				home = o;
			continue;
		}
		Int threat = armedValueNear(pos, 450.0f, FALSE) - armedValueNear(pos, 450.0f, TRUE);
		// From 183 a teammate's own army counts too: help only where he is losing.
		if (allyAware && threat > 0)
			threat -= alliedArmyNear(m_player, pos, 450.0f);
		if (threat > worst)
		{
			worst = threat;
			besieged = o;
		}
	}
	if (!besieged || !home || worst < 300)
		return;

	auto fighter = [](const Object *o) {
		return o->isKindOf(KINDOF_CAN_ATTACK) && !o->isKindOf(KINDOF_DOZER) && !o->isKindOf(KINDOF_HARVESTER) &&
		       !o->isKindOf(KINDOF_AIRCRAFT) && o->getAI();
	};
	// Units healing in the network stay inside.
	Object *riders[64];
	Int exits = 0;
	// From 183 Scud Launchers wait in the network for their next shot from a firing tunnel.
	const Bool keepScuds = TheGameLogic->followsAIRules(AI_RULES_HIT_AND_RUN);
	Int sent = 0;
	for (Object *o : *network->getContainedItemsList())
	{
		// From 183 no more than the fight needs.
		if (allyAware && sent >= worst * 3 / 2)
			break;
		const BodyModuleInterface *body = o->getBodyModule();
		if (keepScuds && strstr(o->getTemplate()->getName().str(), "ScudLauncher"))
			continue;
		if (exits < 64 && fighter(o) && body && body->getHealth() >= 0.7f * body->getMaxHealth())
		{
			riders[exits++] = o;
			sent += o->getTemplate()->calcCostToBuild(m_player);
		}
	}
	Int value = 0;
	for (Int i = 0; i < exits; ++i)
	{
		riders[i]->getAI()->aiExit(besieged, CMD_FROM_AI);
		value += riders[i]->getTemplate()->calcCostToBuild(m_player);
	}

	Int entering = 0;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || o->isEffectivelyDead() || o->isContained() || !fighter(o))
			continue;
		const Object *destination = o->getAI()->getEnterTarget();
		if (destination && destination->getContain() && destination->getContain()->isTunnelContain())
			value += o->getTemplate()->calcCostToBuild(m_player);
	}
	for (Object *o = TheGameLogic->getFirstObject(); o && value < worst * 3 / 2; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || o->isEffectivelyDead() || o->isContained() || !fighter(o) ||
		    !o->getAI()->isIdle() || !isInOwnBase(o->getPosition()) || !network->isValidContainerFor(o, FALSE) || isTakingOil(o) ||
		    (TheGameLogic->followsAIRules(AI_RULES_BOUND_UNITS) && maverickIsBound(o)))
			continue;
		o->getAI()->aiEnter(home, CMD_FROM_AI);
		value += o->getTemplate()->calcCostToBuild(m_player);
		++entering;
	}
	if (!exits && !entering)
		return;
	if (TheGlobalData->m_aiTrace)
		printf("GX_TUNNEL_RELIEF %u %d %d %d %d %d\n", now, m_player->getPlayerIndex(), int(besieged->getID()), worst, exits, entering);
	m_strategy = "Tunnel relief";
}

// The tunnel this worker can dig, if any.
const ThingTemplate *AIPlayer::tunnelTemplateOf(const Object *worker) const
{
	const CommandSet *set = TheControlBar->findCommandSet(worker->getCommandSetString());
	for (Int i = 0; set && i < MAX_COMMANDS_PER_SET; ++i)
	{
		const CommandButton *button = set->getCommandButton(i);
		const ThingTemplate *structure = button ? button->getThingTemplate() : nullptr;
		if (structure && button->getCommandType() == GUI_COMMAND_DOZER_CONSTRUCT &&
		    maverickTemplateHasModule(structure, "TunnelContain") &&
		    TheBuildAssistant->canMakeUnit(const_cast<Object *>(worker), structure) == CANMAKE_OK)
			return structure;
	}
	return nullptr;
}

// GeneralsX @feature ClaudeCode 19/12/2026 Janis's tactic for most maps: a GLA player digs a tunnel in each
// distant teammate's base, so the network brings help there in seconds instead of a long drive. The
// relief above sends it once enemies press that tunnel.
void AIPlayer::digAllyTunnels()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	const UnsignedInt second = LOGICFRAMES_PER_SECOND;
	if (!TheGameLogic->followsAIRules(AI_RULES_HIT_AND_RUN) || now < 360 * second ||
	    (now + 7 * m_player->getPlayerIndex()) % (10 * second) != 0 || m_player->getMoney()->countMoney() < 1500)
		return;
	Coord3D tunnels[24];
	Int count = 0;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || o->isEffectivelyDead() || !o->isKindOf(KINDOF_STRUCTURE) ||
		    !o->getContain() || !o->getContain()->isTunnelContain() || isSneakAttackTunnel(o))
			continue;
		// One at a time: the worker is still on its way or digging.
		if (!wingFinished(o))
			return;
		if (count < 24)
			tunnels[count++] = *o->getPosition();
	}
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		Player *ally = ThePlayerList->getNthPlayer(i);
		Coord3D home;
		if (!ally || ally == m_player || !ally->isPlayerActive() || !ally->isPlayableSide() ||
		    m_player->getRelationship(ally->getDefaultTeam()) != ALLIES || !maverickStartPositionLoc(ally->getMpStartIndex(), &home))
			continue;
		// A neighbour is reached on foot. AI teammates defend themselves: in tests the tunnels and the
		// relief through them cost the GLA more than they saved. A human teammate gets the help.
		if (wingDist(home, m_baseCenter) < sqr(1000.0f) || ally->getPlayerType() != PLAYER_HUMAN)
			continue;
		Bool covered = FALSE;
		for (Int t = 0; t < count && !covered; ++t)
			covered = wingDist(tunnels[t], home) < sqr(600.0f);
		Bool standing = FALSE;
		for (Object *o = TheGameLogic->getFirstObject(); o && !standing; o = o->getNextObject())
			standing = o->getControllingPlayer() == ally && o->isKindOf(KINDOF_STRUCTURE) && !o->isEffectivelyDead() &&
			           wingDist(*o->getPosition(), home) < sqr(500.0f);
		if (covered || !standing)
			continue;
		// On our side of the ally's base, where the worker arrives and help comes out.
		const Coord3D spot = maverickComputeOffsetToward(home, m_baseCenter, 200.0f);
		// Not while the ally's base is a battlefield: the site would die before it opens.
		if (armedValueNear(spot, 500.0f, FALSE) > 0)
			continue;
		Object *worker = findDozer(&spot);
		const ThingTemplate *tunnel = worker ? tunnelTemplateOf(worker) : nullptr;
		if (tunnel && digTunnelNear(worker, tunnel, spot, 0.0f, 240.0f))
		{
			if (TheGlobalData->m_aiTrace)
				printf("GX_ALLY_TUNNEL %u %d %d\n", now, m_player->getPlayerIndex(), ally->getPlayerIndex());
			m_strategy = "Tunnel at ally";
		}
		return;
	}
}

// GeneralsX @feature ClaudeCode 26/12/2026 Janis: every healthy anti-air unit waiting in the network comes out of the
// tunnel an enemy aircraft in sight is near (within 350), to destroy as much of it as possible, unless that aircraft
// is shooting at this tunnel. Only the anti-air units leave; the rest stay safe inside. They shoot at the aircraft and
// go back in once no enemy aircraft has been within 450 for 5 s.
void AIPlayer::tunnelAntiAir()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	const UnsignedInt second = LOGICFRAMES_PER_SECOND;
	const Int me = m_player->getPlayerIndex();
	TunnelTracker *network = m_player->getTunnelSystem();
	const auto enemyAirNear = [this, me](const Coord3D &at, Real range, const Object *notOn) -> Object * {
		Object *best = nullptr;
		Real bestSqr = sqr(range);
		for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		{
			// Planes a power calls in (strikes, drops, barrages) pass on a fixed path and are gone before units are out.
			if (!o->isKindOf(KINDOF_AIRCRAFT) || o->isKindOf(KINDOF_IGNORED_IN_GUI) || o->isKindOf(KINDOF_UNATTACKABLE) ||
			    !o->isAirborneTarget() || o->isEffectivelyDead() || m_player->getRelationship(o->getTeam()) != ENEMIES || !maverickKnowsAbout(o, me))
				continue;
			const Real d = wingDist(*o->getPosition(), at);
			if (d >= bestSqr)
				continue;
			if (notOn && o->getAI() && o->getAI()->getCurrentVictim() == notOn)
				continue;
			bestSqr = d;
			best = o;
		}
		return best;
	};

	// Those out: keep them on an aircraft, or send them home once the sky is clear.
	for (size_t i = 0; i < m_tunnelSorties.size();)
	{
		TunnelSortie &s = m_tunnelSorties[i];
		Object *unit = TheGameLogic->findObjectByID(s.unit);
		Object *tunnel = TheGameLogic->findObjectByID(s.tunnel);
		if (!unit || unit->isEffectivelyDead() || !unit->getAI() || !tunnel || !wingFinished(tunnel) ||
		    now - s.frame > 90 * second || (unit->isContained() && now - s.frame > 15 * second))
		{
			m_tunnelSorties.erase(m_tunnelSorties.begin() + i);
			continue;
		}
		++i;
		if (unit->isContained())
			continue;
		Object *air = enemyAirNear(*unit->getPosition(), 450.0f, nullptr);
		if (air)
		{
			s.quiet = 0;
			if (unit->getAI()->getCurrentVictim() != air && unit->getAI()->getCurrentVictim() == nullptr &&
			    unit->getAbleToAttackSpecificObject(ATTACK_NEW_TARGET, air, CMD_FROM_AI) >= ATTACKRESULT_POSSIBLE_AFTER_MOVING)
				unit->getAI()->aiAttackObject(air, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
		}
		else if (!s.quiet)
			s.quiet = now;
		else if (now - s.quiet >= 5 * second && network && network->isValidContainerFor(unit, FALSE))
		{
			unit->getAI()->aiEnter(tunnel, CMD_FROM_AI);
			s.frame = now;	// counted as back in once contained
		}
	}

	if (!network || m_sneakLoading || now < m_sneakOrders || (m_sneakExit != INVALID_ID && now < m_sneakWave + 30 * second))
		return;
	Object *riders[16];
	Int ready = 0;
	for (Object *o : *network->getContainedItemsList())
	{
		const BodyModuleInterface *body = o->getBodyModule();
		if (ready < 16 && o->getAI() && o->isKindOf(KINDOF_CAN_ATTACK) && !o->isKindOf(KINDOF_AIRCRAFT) &&
		    maverickTemplateCanAttackAir(o->getTemplate()) && body && body->getHealth() >= 0.5f * body->getMaxHealth())
			riders[ready++] = o;
	}
	if (!ready)
		return;
	for (Object *tunnel = TheGameLogic->getFirstObject(); tunnel && ready; tunnel = tunnel->getNextObject())
	{
		if (tunnel->getControllingPlayer() != m_player || !wingFinished(tunnel) || !tunnel->isKindOf(KINDOF_STRUCTURE) ||
		    !tunnel->getContain() || !tunnel->getContain()->isTunnelContain() || isSneakAttackTunnel(tunnel))
			continue;
		// An aircraft shooting at this tunnel would kill the units as they come out.
		Object *anyAir = enemyAirNear(*tunnel->getPosition(), 350.0f, nullptr);
		Object *air = enemyAirNear(*tunnel->getPosition(), 350.0f, tunnel);
		if (!air || anyAir != air)
			continue;
		while (ready)
		{
			Object *unit = riders[--ready];
			unit->getAI()->aiExit(tunnel, CMD_FROM_AI);
			TunnelSortie s = { unit->getID(), tunnel->getID(), air->getID(), now, 0 };
			m_tunnelSorties.push_back(s);
			if (TheGlobalData->m_aiTrace)
				printf("GX_TUNNEL_AA %u %d %d %s %d %d %s\n", now, me, int(unit->getID()), unit->getTemplate()->getName().str(),
				       int(tunnel->getID()), int(air->getID()), air->getTemplate()->getName().str());
		}
	}
}
