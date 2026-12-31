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


// AIPlayerWaves.cpp ///////////////////////////////////////////////////////////////////////////////
// Attack waves sized by how the last one went, as the people who beat EA's Hard AI size them.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"

using namespace MaverickAI;

namespace
{
// A unit's price, scaled by the health it has left.
Real healthValue(const Object *unit)
{
	const BodyModuleInterface *body = unit->getBodyModule();
	const Real share = body && body->getMaxHealth() > 0.0f ? body->getHealth() / body->getMaxHealth() : 1.0f;
	return Real(max(100, unit->getTemplate()->friend_getBuildCost())) * max(0.0f, min(1.0f, share));
}

Real valueOf(Object *const *units, Int from, Int to)
{
	Real value = 0.0f;
	for (Int i = from; i < to; ++i)
		value += healthValue(units[i]);
	return value;
}
}

// Called from the victim's body when one of our units kills it: counts what the last wave's units destroyed.
void AIPlayer::onEnemyKilled(const Object *killer, const Object *victim)
{
	if (!isMaverickAI() || m_lastWave.judged || !TheGameLogic->followsAIRules(AI_RULES_WAVES_FROM_RESULTS) ||
	    victim->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) || m_player->getRelationship(victim->getTeam()) != ENEMIES)
		return;
	const ObjectID id = killer->getID();
	for (Int i = 0; i < m_lastWave.count; ++i)
		if (m_lastWave.members[i] == id)
		{
			m_lastWave.killed += Real(victim->getTemplate()->friend_getBuildCost());
			return;
		}
}

// Units leaving while a wave is out join it; once it is judged, the next units leaving start a new one.
void AIPlayer::addToWave(const Object *unit, UnsignedInt now)
{
	if (m_lastWave.judged)
	{
		m_lastWave = WaveRecord();
		m_lastWave.judged = FALSE;
		m_lastWave.frame = now;
		m_waveNeed = 0.0f;
	}
	if (m_lastWave.count < 64)
	{
		m_lastWave.members[m_lastWave.count++] = unit->getID();
		m_lastWave.sent += healthValue(unit);
	}
}

void AIPlayer::recordWave(Object *const *units, Int from, Int to)
{
	const UnsignedInt now = TheGameLogic->getFrame();
	for (Int i = from; i < to; ++i)
		addToWave(units[i], now);
	if (TheGlobalData->m_aiTrace)
		printf("GX_WAVE_SENT %u %d %d %.0f\n", now, m_player->getPlayerIndex(), m_lastWave.count, m_lastWave.sent);
}

namespace
{
Bool isAttacker(const Object *o)
{
	return !o->isEffectivelyDead() && o->isKindOf(KINDOF_CAN_ATTACK) && !o->isKindOf(KINDOF_STRUCTURE) &&
	    !o->isKindOf(KINDOF_AIRCRAFT) && !o->isKindOf(KINDOF_DOZER) && !o->isKindOf(KINDOF_HARVESTER) &&
	    !o->isKindOf(KINDOF_IMMOBILE) && maverickGroundReach(o) > 0.0f;
}
}

// An attack team: two or more armed ground units, not the default team nor one of EA's defence, capture, Hacker
// or builder teams.
Bool AIPlayer::isAttackTeam(Team *team) const
{
	if (team == m_player->getDefaultTeam())	// the standing army, not a team leaving
		return FALSE;
	const AsciiString &name = team->getPrototype()->getName();
	if (strstr(name.str(), "Def") || strstr(name.str(), "Capture") || strstr(name.str(), "Hacker") || strstr(name.str(), "Dozer"))
		return FALSE;
	Int armed = 0;
	for (DLINK_ITERATOR<Object> it = team->iterate_TeamMemberList(); !it.done(); it.advance())
	{
		if (isAttacker(it.cur()))
			++armed;
	}
	return armed >= 2;
}

// A gathered attack team waits while the attack teams ready together are worth less than the last result asks for.
Bool AIPlayer::holdAttackTeam(Team *team)
{
	const UnsignedInt now = TheGameLogic->getFrame();
	judgeWave(now);
	if (m_waveNeed <= 0.0f || now >= m_waveNeedUntil || !isAttackTeam(team))
		return FALSE;
	Real ready = 0.0f;
	for (DLINK_ITERATOR<TeamInQueue> q = iterate_TeamReadyQueue(); !q.done(); q.advance())
	{
		if (q.cur()->m_reinforcement || !isAttackTeam(q.cur()->m_team))
			continue;
		for (DLINK_ITERATOR<Object> it = q.cur()->m_team->iterate_TeamMemberList(); !it.done(); it.advance())
			if (isAttacker(it.cur()))
				ready += healthValue(it.cur());
	}
	if (ready >= m_waveNeed)
		return FALSE;
	m_strategy = "Gathering strength";
	if (TheGlobalData->m_aiTrace && now % (5u * LOGICFRAMES_PER_SECOND) == 0)
		printf("GX_WAVE_GATHER %u %d %s %.0f %.0f\n", now, m_player->getPlayerIndex(), team->getPrototype()->getName().str(),
		       ready, m_waveNeed);
	return TRUE;
}

void AIPlayer::startedAttackTeam(Team *team)
{
	if (!isAttackTeam(team))
		return;
	const UnsignedInt now = TheGameLogic->getFrame();
	for (DLINK_ITERATOR<Object> it = team->iterate_TeamMemberList(); !it.done(); it.advance())
		if (isAttacker(it.cur()))
			addToWave(it.cur(), now);
	if (TheGlobalData->m_aiTrace)
		printf("GX_WAVE_SENT %u %d %d %.0f\n", now, m_player->getPlayerIndex(), m_lastWave.count, m_lastWave.sent);
}

// GeneralsX @feature ClaudeCode 26/12/2026 Janis: a wave (EA's attack teams leaving while it is out, or our own clock
// wave) is judged 40 s after its first fight, once two thirds of its value is gone, or after 180 s without a fight: well when its units destroyed more than they lost (health included), badly when
// they lost more, and not at all when it met nothing. The next wave waits for 1.2 or 1.5 times its value.
void AIPlayer::judgeWave(UnsignedInt now)
{
	if (m_lastWave.judged || !isMaverickAI())
		return;
	Real alive = 0.0f;
	const Bool learns = TheGameLogic->followsAIRules(AI_RULES_LEARN_FROM_LOST_ATTACKS);
	for (Int i = 0; i < m_lastWave.count; ++i)
	{
		const Object *unit = TheGameLogic->findObjectByID(m_lastWave.members[i]);
		if (!unit || unit->isEffectivelyDead() || unit->getControllingPlayer() != m_player)
			continue;
		alive += healthValue(unit);
		// The fight is where one of them was hit last.
		const BodyModuleInterface *body = learns ? unit->getBodyModule() : nullptr;
		const UnsignedInt *hit = body ? body->getLastDamageTimestamp() : nullptr;
		if (hit && *hit >= m_lastWave.frame && *hit <= TheGameLogic->getFrame() && *hit > m_lastWave.lastHit)
		{
			m_lastWave.lastHit = *hit;
			m_lastWave.fight = *unit->getPosition();
		}
	}
	const UnsignedInt second = LOGICFRAMES_PER_SECOND;
	const UnsignedInt at = TheGameLogic->getFrame();
	const Real lost = max(0.0f, m_lastWave.sent - alive);
	const Bool contact = m_lastWave.killed + lost >= 0.1f * m_lastWave.sent;
	if (contact && !m_lastWave.contact)
		m_lastWave.contact = at;
	// A fight at our own base is no attack.
	const Bool away = learns && m_lastWave.lastHit && wingDist(m_lastWave.fight, m_baseCenter) > sqr(max(900.0f, 2.5f * m_baseRadius));
	const Bool beaten = away && AILostAttacks::isLost(m_lastWave.sent, lost, m_lastWave.killed);
	// Beaten early only with more than half of it gone: it may still get its shots in.
	if (!(beaten && lost > 0.55f * m_lastWave.sent) && alive >= m_lastWave.sent / 3.0f && now - m_lastWave.frame < 180u * second &&
	    !(m_lastWave.contact && now - m_lastWave.contact >= 40u * second))
		return;
	m_lastWave.judged = TRUE;
	const Bool well = m_lastWave.killed > lost;
	if (contact)
	{
		m_waveNeed = m_lastWave.sent * (well ? 1.2f : 1.5f);
		m_waveNeedUntil = at + (well ? 60u : 150u) * second;
	}
	if (TheGlobalData->m_aiTrace)
		printf("GX_WAVE_RESULT %u %d %.0f %.0f %.0f %d %.0f\n", at, m_player->getPlayerIndex(), m_lastWave.sent, lost,
		       m_lastWave.killed, contact ? int(well) : -1, contact ? m_waveNeed : 0.0f);
	if (!beaten)
		return;
	m_lostAttacks.add(m_lastWave.fight.x, m_lastWave.fight.y, m_lastWave.sent, at);
	if (TheGlobalData->m_aiTrace)
		printf("GX_ATTACK_LOST %u %d %.0f %.0f %.0f %.0f %.0f\n", at, m_player->getPlayerIndex(), m_lastWave.fight.x, m_lastWave.fight.y,
		       m_lastWave.sent, lost, m_lastWave.killed);
	turnBackFrom(m_lastWave.fight);
}

// Those of the beaten wave not in the fight yet go home, out of a script team that would send them again.
void AIPlayer::turnBackFrom(const Coord3D &fight)
{
	for (Int i = 0; i < m_lastWave.count; ++i)
	{
		Object *unit = TheGameLogic->findObjectByID(m_lastWave.members[i]);
		if (!unit || unit->isEffectivelyDead() || unit->getControllingPlayer() != m_player || unit->isContained() || !unit->getAI() ||
		    !maverickTakesOrders(unit) || isBlastTank(unit->getID()) || isOilCapturer(unit->getID()) || activeCaptureTarget(unit) != INVALID_ID ||
		    wingDist(*unit->getPosition(), fight) <= sqr(500.0f) || wingDist(*unit->getPosition(), m_baseCenter) <= sqr(m_baseRadius * 1.5f))
			continue;
		if (unit->getTeam() != m_player->getDefaultTeam())
			unit->setTeam(m_player->getDefaultTeam());
		routeMove(unit, m_baseCenter);
		if (TheGlobalData->m_aiTrace)
			printf("GX_ATTACK_TURN_BACK %u %d %d %s\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), int(unit->getID()),
			       unit->getTemplate()->getName().str());
	}
}

Bool AIPlayer::waveBigEnough(Object *const *units, Int from, Int to, UnsignedInt now)
{
	if (m_waveNeed <= 0.0f || now >= m_waveNeedUntil)
		return TRUE;
	const Real ready = valueOf(units, from, to);
	if (ready >= m_waveNeed)
		return TRUE;
	m_strategy = "Gathering strength";
	return FALSE;
}
