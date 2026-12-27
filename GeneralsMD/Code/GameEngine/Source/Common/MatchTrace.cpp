// Match trace (see MatchTrace.h). Reads game state only.
#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "Common/MatchTrace.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/PlayerTemplate.h"
#include "Common/Money.h"
#include "Common/ThingTemplate.h"
#include "Common/Upgrade.h"
#include "Common/Energy.h"
#include "Common/Recorder.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/Damage.h"
#include "GameLogic/PartitionManager.h"
#include "GameLogic/TerrainLogic.h"
#include "GameLogic/Module/BodyModule.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <set>
#include <utility>

namespace
{
FILE *s_out = nullptr;
bool s_playersLogged = false;
std::set<std::pair<int, const ThingTemplate *> > s_seen;
bool s_positions = false;
std::set<unsigned> s_named;

// The trace is space separated.
void copyWithoutSpaces(char *buf, size_t size, const char *s)
{
	size_t i = 0;
	for (; s && s[i] && i + 1 < size; ++i)
		buf[i] = (s[i] == ' ' || s[i] == '\t') ? '_' : s[i];
	buf[i] = 0;
	if (i == 0 && size > 1) { buf[0] = '-'; buf[1] = 0; }
}

bool playable(const Player *p)
{
	return p && p->isPlayableSide() && !p->isPlayerObserver();
}

int indexOf(const Player *p)
{
	return p ? p->getPlayerIndex() : -1;
}

void logPlayers()
{
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		Player *p = ThePlayerList->getNthPlayer(i);
		if (!playable(p))
			continue;
		AsciiString name;
		name.translate(p->getPlayerDisplayName());
		char n[64], side[64], base[64], tmpl[64];
		copyWithoutSpaces(n, sizeof(n), name.str());
		copyWithoutSpaces(side, sizeof(side), p->getSide().str());
		copyWithoutSpaces(base, sizeof(base), p->getBaseSide().str());
		copyWithoutSpaces(tmpl, sizeof(tmpl), p->getPlayerTemplate() ? p->getPlayerTemplate()->getName().str() : "");
		fprintf(s_out, "RL_PLAYER %d %d %s %s %s %s %u\n", i, (int)p->getPlayerType(), side, base, tmpl, n,
		    p->getMoney()->countMoney());
	}
	for (Int ai = 0; ai < ThePlayerList->getPlayerCount(); ++ai)
	{
		Player *a = ThePlayerList->getNthPlayer(ai);
		if (!playable(a))
			continue;
		for (Int j = 0; j < ThePlayerList->getPlayerCount(); ++j)
		{
			Player *b = ThePlayerList->getNthPlayer(j);
			if (ai != j && playable(b))
				fprintf(s_out, "RL_REL %d %d %d\n", ai, j, (int)a->getRelationship(b->getDefaultTeam()));
		}
	}
}

bool armyUnit(const Object *o)
{
	return !o->isKindOf(KINDOF_STRUCTURE) && !o->isKindOf(KINDOF_PROJECTILE) && o->isKindOf(KINDOF_CAN_ATTACK);
}

void logState(UnsignedInt frame, const char *tag)
{
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		Player *p = ThePlayerList->getNthPlayer(i);
		if (!playable(p))
			continue;
		int units = 0, structures = 0, workers = 0;
		unsigned army = 0;
		for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		{
			if (o->getControllingPlayer() != p || o->isEffectivelyDead())
				continue;
			if (o->isKindOf(KINDOF_STRUCTURE))
				++structures;
			else if (o->isKindOf(KINDOF_DOZER) || o->isKindOf(KINDOF_HARVESTER))
				++workers;
			else if (armyUnit(o))
			{
				++units;
				army += o->getTemplate()->calcCostToBuild(p);
			}
		}
		fprintf(s_out, "%s %u %d %u %d %d %d %u\n", tag, frame, i, p->getMoney()->countMoney(), units, workers,
		    structures, army);
	}
}

// Each player's base and, every 5 s, where its ground army stands (GX_MATCH_POSITIONS): which ways players take.
void logBases()
{
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		Player *p = ThePlayerList->getNthPlayer(i);
		if (!playable(p))
			continue;
		for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		{
			if (o->getControllingPlayer() == p && o->isKindOf(KINDOF_COMMANDCENTER))
			{
				fprintf(s_out, "RL_BASE %d %d %d\n", i, (int)o->getPosition()->x, (int)o->getPosition()->y);
				break;
			}
		}
	}
}

// Ground army (RL_POS) and aircraft (RL_AIR, apart: they fly over what stops the ground army). RL_UNIT names each unit
// the first time it appears, so anti-air can be told apart.
void logUnits(UnsignedInt frame, Player *p, Int i, bool air)
{
	fprintf(s_out, "%s %u %d", air ? "RL_AIR" : "RL_POS", frame, i);
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != p || o->isEffectivelyDead() || !armyUnit(o) || o->isContained() ||
		    o->isKindOf(KINDOF_AIRCRAFT) != air)
			continue;
		fprintf(s_out, " %u,%d,%d", (unsigned)o->getID(), (int)o->getPosition()->x, (int)o->getPosition()->y);
	}
	fprintf(s_out, "\n");
	// RL_HURT: health in percent of the units of that line below full health.
	bool any = false;
	for (Object *h = TheGameLogic->getFirstObject(); h; h = h->getNextObject())
	{
		if (h->getControllingPlayer() != p || h->isEffectivelyDead() || !armyUnit(h) || h->isContained() ||
		    h->isKindOf(KINDOF_AIRCRAFT) != air || !h->getBodyModule())
			continue;
		const Real maxHp = h->getBodyModule()->getMaxHealth();
		const int pct = maxHp > 0 ? (int)(100.0f * h->getBodyModule()->getHealth() / maxHp) : 100;
		if (pct >= 100)
			continue;
		if (!any)
			fprintf(s_out, "RL_HURT %u %d", frame, i);
		any = true;
		fprintf(s_out, " %u,%d", (unsigned)h->getID(), pct);
	}
	if (any)
		fprintf(s_out, "\n");
}

void nameUnits()
{
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (!playable(o->getControllingPlayer()) || o->isEffectivelyDead() || !armyUnit(o) || s_named.count((unsigned)o->getID()))
			continue;
		s_named.insert((unsigned)o->getID());
		char t[96];
		copyWithoutSpaces(t, sizeof(t), o->getTemplate()->getName().str());
		fprintf(s_out, "RL_UNIT %u %d %s\n", (unsigned)o->getID(), indexOf(o->getControllingPlayer()), t);
	}
}

void logPositions(UnsignedInt frame)
{
	nameUnits();
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		Player *p = ThePlayerList->getNthPlayer(i);
		if (!playable(p) || !p->isPlayerActive())
			continue;
		logUnits(frame, p, i, false);
		logUnits(frame, p, i, true);
	}
}

// First time each player sees an enemy player's kind of unit or building.
void logSightings(UnsignedInt frame)
{
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		const Player *owner = o->getControllingPlayer();
		if (!playable(owner) || o->isEffectivelyDead() || o->isKindOf(KINDOF_PROJECTILE) ||
		    o->isKindOf(KINDOF_IGNORED_IN_GUI) || o->isContained())
			continue;
		if (o->testStatus(OBJECT_STATUS_STEALTHED) && !o->testStatus(OBJECT_STATUS_DETECTED))
			continue;
		for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
		{
			Player *seer = ThePlayerList->getNthPlayer(i);
			// A player who is out sees the whole map, like an observer: that is no sighting.
			if (!playable(seer) || !seer->isPlayerActive() || seer == owner || seer->getRelationship(o->getTeam()) != ENEMIES)
				continue;
			const std::pair<int, const ThingTemplate *> key(i * 64 + indexOf(owner), o->getTemplate());
			if (s_seen.count(key) || ThePartitionManager->getShroudStatusForPlayer(i, o->getPosition()) != CELLSHROUD_CLEAR)
				continue;
			s_seen.insert(key);
			char t[96];
			copyWithoutSpaces(t, sizeof(t), o->getTemplate()->getName().str());
			fprintf(s_out, "RL_SEE %u %d %d %s %d %d\n", frame, i, indexOf(owner), t, (int)o->getPosition()->x,
			    (int)o->getPosition()->y);
		}
	}
}
}

void MatchTrace::onReplayStart(const char *replayFile)
{
	const char *dir = getenv("GX_MATCH_TRACE");
	if (!dir)
		return;
	const char *base = replayFile;
	for (const char *c = replayFile; *c; ++c)
		if (*c == '\\' || *c == '/')
			base = c + 1;
	char path[1024];
	snprintf(path, sizeof(path), "%s/%s.rl", dir, base);
	s_out = fopen(path, "w");
	s_playersLogged = false;
	s_seen.clear();
	s_positions = getenv("GX_MATCH_POSITIONS") != nullptr;
	s_named.clear();
	if (s_out)
	{
		fprintf(s_out, "RL_START %s\n", base);
	}
}

void MatchTrace::onFrame()
{
	if (!s_out)
		return;
	const UnsignedInt frame = TheGameLogic->getFrame();
	if (!s_playersLogged && frame >= 2)
	{
		char map[256];
		copyWithoutSpaces(map, sizeof(map), TheGlobalData->m_mapName.str());
		fprintf(s_out, "RL_MAP %s\n", map);
		logPlayers();
		if (s_positions)
			logBases();
		s_playersLogged = true;
	}
	if (frame == 90 || frame == 900 || frame == 9000)
	{
		// How much of the map each player sees right now (sampled on a 48 x 48 grid).
		Region3D extent;
		TheTerrainLogic->getExtent(&extent);
		for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
		{
			if (!playable(ThePlayerList->getNthPlayer(i)))
				continue;
			int clear = 0, fog = 0, shroud = 0;
			for (int x = 0; x < 48; ++x)
				for (int y = 0; y < 48; ++y)
				{
					Coord3D c;
					c.x = extent.lo.x + (extent.hi.x - extent.lo.x) * (x + 0.5f) / 48.0f;
					c.y = extent.lo.y + (extent.hi.y - extent.lo.y) * (y + 0.5f) / 48.0f;
					c.z = 0;
					const CellShroudStatus st = ThePartitionManager->getShroudStatusForPlayer(i, &c);
					if (st == CELLSHROUD_CLEAR) ++clear; else if (st == CELLSHROUD_FOGGED) ++fog; else ++shroud;
				}
			fprintf(s_out, "RL_VIEW %u %d clear=%d fogged=%d shrouded=%d\n", frame, i, clear, fog, shroud);
		}
	}
	if (frame % 15 == 0)
		logSightings(frame);
	if (s_positions && frame % (5 * LOGICFRAMES_PER_SECOND) == 0)
		logPositions(frame);
	if (frame % (30 * LOGICFRAMES_PER_SECOND) == 0)
		logState(frame, "RL_STATE");
}

void MatchTrace::onReplayEnd()
{
	if (!s_out)
		return;
	logState(TheGameLogic->getFrame(), "RL_END");
	fprintf(s_out, "RL_STATUS %u crc_mismatch=%d\n", TheGameLogic->getFrame(), TheRecorder->sawCRCMismatch() ? 1 : 0);
	fclose(s_out);
	s_out = nullptr;
}

void MatchTrace::onBuilt(const Player *player, const Object *obj, bool structure)
{
	if (!s_out || !obj)
		return;
	char t[96];
	copyWithoutSpaces(t, sizeof(t), obj->getTemplate()->getName().str());
	fprintf(s_out, "RL_BUILT %u %d %s %d %c\n", TheGameLogic->getFrame(), indexOf(player), t,
	    obj->getTemplate()->calcCostToBuild(player), structure ? 'S' : 'U');
	// Where buildings stand: expansions, base defences.
	if (s_positions && structure)
		fprintf(s_out, "RL_PLACE %u %d %s %d %d\n", TheGameLogic->getFrame(), indexOf(player), t, (int)obj->getPosition()->x,
		    (int)obj->getPosition()->y);
}

void MatchTrace::onUpgrade(const Player *player, const UpgradeTemplate *upgrade)
{
	if (!s_out || !upgrade)
		return;
	char t[96];
	copyWithoutSpaces(t, sizeof(t), upgrade->getUpgradeName().str());
	fprintf(s_out, "RL_UPGRADE %u %d %s\n", TheGameLogic->getFrame(), indexOf(player), t);
}

void MatchTrace::onDie(const Object *victim, const DamageInfo *damage)
{
	if (!s_out || !victim || victim->isKindOf(KINDOF_PROJECTILE) || !playable(victim->getControllingPlayer()))
		return;
	const Object *killer = damage ? TheGameLogic->findObjectByID(damage->in.m_sourceID) : nullptr;
	char v[96], k[96];
	copyWithoutSpaces(v, sizeof(v), victim->getTemplate()->getName().str());
	copyWithoutSpaces(k, sizeof(k), killer ? killer->getTemplate()->getName().str() : "");
	fprintf(s_out, "RL_DIE %u %d %s %d %s %d\n", TheGameLogic->getFrame(), indexOf(victim->getControllingPlayer()), v,
	    killer ? indexOf(killer->getControllingPlayer()) : -1, k,
	    victim->getTemplate()->calcCostToBuild(victim->getControllingPlayer()));
	// Where it died and where its killer stood, with both ids.
	if (s_positions)
		fprintf(s_out, "RL_DIEAT %u %u %d %d %d %d %d\n", TheGameLogic->getFrame(), (unsigned)victim->getID(),
		    (int)victim->getPosition()->x, (int)victim->getPosition()->y, killer ? (int)killer->getID() : -1,
		    killer ? (int)killer->getPosition()->x : 0, killer ? (int)killer->getPosition()->y : 0);
}
