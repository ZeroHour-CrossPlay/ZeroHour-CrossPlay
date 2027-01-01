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

// AIPlayerBeacons.cpp /////////////////////////////////////////////////////////////////////////
// What a computer player does about a teammate's beacon, and the answer it gives.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"
#include "Common/PlayerTemplate.h"
#include "GameClient/ControlBar.h"
#include "GameClient/Drawable.h"
#include "GameClient/GameText.h"
#include "GameClient/InGameUI.h"

using namespace MaverickAI;

Bool MaverickAI::isBeacon(const Object *o)
{
	const Player *owner = o->getControllingPlayer();
	return owner && owner->getPlayerTemplate() && o->getTemplate()->getName() == owner->getPlayerTemplate()->getBeaconTemplate();
}

namespace
{
struct BeaconPower
{
	SpecialPowerType type;
	Bool forHelp;	// precise or quick enough against moving attackers
	const char *label;
	const WideChar *text;
};

// The weaker ones first.
const BeaconPower BEACON_POWERS[] = {
	{ AIRF_SPECIAL_A10_THUNDERBOLT_STRIKE, TRUE, "GUI:AIBeaconA10", L"Attacking with A-10s" },
	{ SPECIAL_A10_THUNDERBOLT_STRIKE, TRUE, "GUI:AIBeaconA10", L"Attacking with A-10s" },
	{ SPECIAL_ARTILLERY_BARRAGE, TRUE, "GUI:AIBeaconArtillery", L"Attacking with artillery barrage" },
	{ AIRF_SPECIAL_CARPET_BOMB, FALSE, "GUI:AIBeaconCarpetBomb", L"Attacking with carpet bomb" },
	{ SPECIAL_CARPET_BOMB, FALSE, "GUI:AIBeaconCarpetBomb", L"Attacking with carpet bomb" },
	{ EARLY_SPECIAL_CHINA_CARPET_BOMB, FALSE, "GUI:AIBeaconCarpetBomb", L"Attacking with carpet bomb" },
	{ SPECIAL_CHINA_CARPET_BOMB, FALSE, "GUI:AIBeaconCarpetBomb", L"Attacking with carpet bomb" },
	{ SPECIAL_NAPALM_STRIKE, FALSE, "GUI:AIBeaconNapalm", L"Attacking with napalm strike" },
	{ AIRF_SPECIAL_SPECTRE_GUNSHIP, TRUE, "GUI:AIBeaconSpectre", L"Attacking with Spectre Gunship" },
	{ SPECIAL_SPECTRE_GUNSHIP, TRUE, "GUI:AIBeaconSpectre", L"Attacking with Spectre Gunship" },
	{ AIRF_SPECIAL_DAISY_CUTTER, FALSE, "GUI:AIBeaconFuelAirBomb", L"Attacking with fuel air bomb" },
	{ SPECIAL_DAISY_CUTTER, FALSE, "GUI:AIBeaconFuelAirBomb", L"Attacking with fuel air bomb" },
};
}

// A known enemy that fights around a teammate's beacon.
Bool MaverickAI::isBeaconAttacker(const Object *o, const Player *player, const Coord3D &at)
{
	return !o->isEffectivelyDead() && !o->isContained() && o->isKindOf(KINDOF_CAN_ATTACK) && !o->isKindOf(KINDOF_AIRCRAFT) && !o->isKindOf(KINDOF_PROJECTILE) &&
	    (o->isKindOf(KINDOF_VEHICLE) || o->isKindOf(KINDOF_INFANTRY) || o->isKindOf(KINDOF_FS_BASE_DEFENSE)) &&
	    wingDist(*o->getPosition(), at) < sqr(500.0f) && player->getRelationship(o->getTeam()) == ENEMIES &&
	    maverickKnowsAbout(o, player->getPlayerIndex()) && !TheGameLogic->isNoRushProtected(o, player);
}

Bool AIPlayer::isKnownDefenseAt(const Object *o, const Coord3D &at) const
{
	return o->isKindOf(KINDOF_FS_BASE_DEFENSE) && !o->isEffectivelyDead() && m_player->getRelationship(o->getTeam()) == ENEMIES &&
	    wingDist(*o->getPosition(), at) < sqr(BEACON_RANGE) && maverickKnowsAbout(o, m_player->getPlayerIndex()) &&
	    !TheGameLogic->isNoRushProtected(o, m_player);
}

Object *AIPlayer::closestBuildingAtBeacon() const
{
	Object *closest = nullptr;
	Real nearest = sqr(BEACON_RANGE);
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		const Real distance = wingDist(*o->getPosition(), m_beaconAt);
		if (distance < nearest && o->isKindOf(KINDOF_STRUCTURE) && !o->isEffectivelyDead() && !isBeacon(o) &&
		    m_player->getRelationship(o->getTeam()) == ENEMIES && maverickKnowsAbout(o, m_player->getPlayerIndex()) &&
		    !TheGameLogic->isNoRushProtected(o, m_player))
		{
			nearest = distance;
			closest = o;
		}
	}
	return closest;
}

// A known enemy defense at the beacon, unless jets of our side already fly at it.
Bool AIPlayer::isBeaconDefense(const Object *o) const
{
	if (!isKnownDefenseAt(o, m_beaconAt))
		return FALSE;
	const std::vector<const AIPlayer *> computers = computersOfOurSide();
	return std::none_of(computers.begin(), computers.end(), [o](const AIPlayer *ai) { return ai->isVolleyTarget(o->getID()); });
}

std::vector<const AIPlayer *> AIPlayer::computersOfOurSide() const
{
	std::vector<const AIPlayer *> computers;
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		const Player *player = ThePlayerList->getNthPlayer(i);
		const Bool ours = player == m_player || (player->getDefaultTeam() && m_player->getRelationship(player->getDefaultTeam()) == ALLIES);
		if (ours && player->getComputerController())
			computers.push_back(player->getComputerController());
	}
	return computers;
}

// Closer to a building of our side than to one of the enemy's it asks for help, otherwise for the defenses there to go.
AIPlayer::BeaconCall AIPlayer::readBeacon(const Object *beacon) const
{
	const Coord3D &at = *beacon->getPosition();
	Real ally = sqr(1000.0f), enemy = 1.0e12f;
	Bool defenses = FALSE, attackers = FALSE;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		attackers = attackers || isBeaconAttacker(o, m_player, at);
		if (!o->isKindOf(KINDOF_STRUCTURE) || o->isEffectivelyDead() || isBeacon(o))
			continue;
		const Real distance = wingDist(*o->getPosition(), at);
		const Relationship side = m_player->getRelationship(o->getTeam());
		if (side == ALLIES || o->getControllingPlayer() == m_player)
			ally = min(ally, distance);
		else if (side == ENEMIES && maverickKnowsAbout(o, m_player->getPlayerIndex()))
		{
			enemy = min(enemy, distance);
			defenses = defenses || (isKnownDefenseAt(o, at) && !isVolleyTarget(o->getID()));
		}
	}
	if (ally < enemy && ally < sqr(1000.0f))
		return attackers ? BeaconHelp : BeaconNone;
	if (defenses)
		return BeaconDefenses;
	return enemy < sqr(BEACON_RANGE) && TheGameLogic->followsAIRules(AI_RULES_BEACON_GROUND) ? BeaconAttack : BeaconNone;
}

// The Raptor wing has 30 seconds to strike marked defenses, then a general's power does it. It starts over after 90 seconds, or 60 when the wing is too small.
void AIPlayer::answerBeacon()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	const UnsignedInt second = LOGICFRAMES_PER_SECOND;
	if (now % second != 0 || !TheGameLogic->followsAIRules(AI_RULES_BEACON_ON_DEFENSE) || !isMaverickAI() || TheGameLogic->isInSinglePlayerGame())
		return;
	removeFinishedBeacon();
	Object *newest = nullptr;
	BeaconCall call = BeaconNone;
	for (Object *beacon = TheGameLogic->getFirstObject(); beacon; beacon = beacon->getNextObject())
	{
		// A beacon cannot be damaged, so the engine counts it as dead.
		if (!isBeacon(beacon) || beacon->isDestroyed() || beacon->getControllingPlayer() == m_player ||
		    m_player->getRelationship(beacon->getTeam()) != ALLIES || (newest && beacon->getID() < newest->getID()))
			continue;
		const BeaconCall asks = readBeacon(beacon);
		if (asks == BeaconNone)
			continue;
		newest = beacon;
		call = asks;
	}
	if (!newest)
	{
		m_beaconCall = BeaconNone;
		return;
	}
	if (m_beaconCall != call || m_beaconID != newest->getID() || now >= m_beaconFrame + 90 * second)
	{
		m_beaconCall = call;
		m_beaconID = newest->getID();
		m_beaconAt = *newest->getPosition();
		m_beaconFrame = now;
		return;
	}
	const auto busy = [&](const AIPlayer *ai) {
		return ai->m_beaconID == m_beaconID && ((ai->m_beaconPowerFrame && now < ai->m_beaconPowerFrame + 40 * second) ||
		    (call == BeaconDefenses && (ai->isWingPocket() || ai->raptorWing()) && ai->m_beaconCall == call && now < ai->m_beaconFrame + 30 * second));
	};
	for (const AIPlayer *ai : computersOfOurSide())
		if (busy(ai))
			return;
	useBeaconPower();
}

// The attackers when a beacon calls for help, otherwise the closest enemy building, for three minutes and only with enough force.
Object *AIPlayer::beaconWaveTarget() const
{
	if (m_beaconCall == BeaconNone || !TheGameLogic->followsAIRules(AI_RULES_BEACON_GROUND))
		return nullptr;
	if (m_beaconCall != BeaconHelp && m_beaconWaveID == m_beaconID && m_beaconWaveFrame &&
	    TheGameLogic->getFrame() > m_beaconWaveFrame + 180 * LOGICFRAMES_PER_SECOND)
		return nullptr;
	Object *target = m_beaconCall == BeaconHelp ? nullptr : closestBuildingAtBeacon();
	Real nearest = 1.0e12f;
	for (Object *o = TheGameLogic->getFirstObject(); o && m_beaconCall == BeaconHelp; o = o->getNextObject())
	{
		const Real distance = wingDist(*o->getPosition(), m_beaconAt);
		if (distance < nearest && isBeaconAttacker(o, m_player, m_beaconAt))
		{
			nearest = distance;
			target = o;
		}
	}
	if (!target || m_beaconCall == BeaconHelp)
		return target;
	Real force = 0.0f;
	for (const AIPlayer *ai : computersOfOurSide())
		if (ai->isMaverickAI())
			force += ai->readyForce(*target->getPosition());
	return force >= 0.6f * attackThreat(target) ? target : nullptr;
}

// One ready general's power where it hits most of what the beacon is about, and nothing of our side.
Bool AIPlayer::useBeaconPower()
{
	const Bool help = m_beaconCall == BeaconHelp;
	std::vector<Object *> targets, friends;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->isEffectivelyDead() || o->isContained() || isBeacon(o))
			continue;
		if (o->getControllingPlayer() == m_player || m_player->getRelationship(o->getTeam()) == ALLIES)
		{
			if ((o->isKindOf(KINDOF_STRUCTURE) || o->isKindOf(KINDOF_VEHICLE) || o->isKindOf(KINDOF_INFANTRY)) && !o->isAirborneTarget())
				friends.push_back(o);
		}
		else if (help ? isBeaconAttacker(o, m_player, m_beaconAt) : isBeaconDefense(o))
			targets.push_back(o);
	}
	Object *best = nullptr;
	Int most = help ? 2 : 0;	// a power is not worth it for one or two attackers
	for (Object *target : targets)
	{
		const Coord3D &at = *target->getPosition();
		if (std::any_of(friends.begin(), friends.end(), [&](const Object *o) { return wingDist(*o->getPosition(), at) < sqr(200.0f); }))
			continue;
		const Int hits = Int(std::count_if(targets.begin(), targets.end(), [&](const Object *o) { return wingDist(*o->getPosition(), at) < sqr(150.0f); }));
		if (hits > most)
		{
			most = hits;
			best = target;
		}
	}
	if (!best)
		return FALSE;
	for (const BeaconPower &choice : BEACON_POWERS)
	{
		if (help && !choice.forHelp)
			continue;
		for (Object *source = TheGameLogic->getFirstObject(); source; source = source->getNextObject())
		{
			if (source->getControllingPlayer() != m_player || !source->isKindOf(KINDOF_STRUCTURE) || !wingFinished(source) || source->isDisabled())
				continue;
			SpecialPowerModuleInterface *power = source->findSpecialPowerModuleInterface(choice.type);
			if (!power || !power->isReady() || !TheSpecialPowerStore->canUseSpecialPower(source, power->getSpecialPowerTemplate()))
				continue;
			const Coord3D at = *best->getPosition();
			AIRecord::specialPowerAtLocation(power, &at, INVALID_ANGLE, COMMAND_FIRED_BY_SCRIPT);
			m_beaconPowerFrame = TheGameLogic->getFrame();
			// Our side's other powers keep away from there for a while.
			m_massStrikePos = at;
			m_massStrikeFrame = m_beaconPowerFrame;
			m_massStrikeRadius = 150.0f;
			if (TheGlobalData->m_aiTrace)
				printf("GX_BEACON_POWER %u %d %d %d %d %s %s\n", m_beaconPowerFrame, m_player->getPlayerIndex(), int(m_beaconID), int(help), most,
				       best->getTemplate()->getName().str(), power->getSpecialPowerTemplate()->getName().str());
			reportAtBeacon(choice.label, choice.text);
			return TRUE;
		}
	}
	return FALSE;
}

void AIPlayer::reportAtBeacon(const char *label, const WideChar *text)
{
	// Our jets flying at the defenses turn the call into an attack; the defenses still count.
	const Bool sameJob = m_answeredCall == m_beaconCall || (m_answeredCall == BeaconDefenses && m_beaconCall == BeaconAttack);
	if (m_answeredBeaconID != m_beaconID || !sameJob)
	{
		m_answeredBeaconID = m_beaconID;
		m_answeredCall = m_beaconCall;
		m_answeredTargets.clear();
		m_noAttackersSince = 0;
		if (const Object *building = m_beaconCall == BeaconAttack ? closestBuildingAtBeacon() : nullptr)
			m_answeredTargets.push_back(building->getID());
	}
	sayAtBeacon(label, text);
}

// A beacon we answered goes once the marked defenses or building are destroyed, or no attacker was left for 10 seconds.
void AIPlayer::removeFinishedBeacon()
{
	Object *beacon = m_answeredBeaconID != INVALID_ID ? TheGameLogic->findObjectByID(m_answeredBeaconID) : nullptr;
	if (!beacon || beacon->isDestroyed())
	{
		m_answeredBeaconID = INVALID_ID;
		return;
	}
	const UnsignedInt now = TheGameLogic->getFrame();
	const Coord3D &at = *beacon->getPosition();
	Bool attackers = FALSE;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (m_answeredCall == BeaconHelp)
			attackers = attackers || isBeaconAttacker(o, m_player, at);
		else if (m_answeredCall == BeaconDefenses && isKnownDefenseAt(o, at) &&
		         std::find(m_answeredTargets.begin(), m_answeredTargets.end(), o->getID()) == m_answeredTargets.end())
			m_answeredTargets.push_back(o->getID());
	}
	if (m_answeredCall == BeaconHelp)
	{
		if (attackers || !m_noAttackersSince)
			m_noAttackersSince = attackers ? 0 : now;
		if (!m_noAttackersSince || now < m_noAttackersSince + 10 * LOGICFRAMES_PER_SECOND)
			return;
	}
	// A defense may be out of sight or camouflaged by now, and a building captured.
	else if (std::any_of(m_answeredTargets.begin(), m_answeredTargets.end(), [this](ObjectID id) {
		const Object *target = TheGameLogic->findObjectByID(id);
		return target && !target->isEffectivelyDead() && m_player->getRelationship(target->getTeam()) == ENEMIES;
	}))
		return;
	if (TheGlobalData->m_aiTrace)
		printf("GX_BEACON_DONE %u %d %d %d\n", now, m_player->getPlayerIndex(), int(m_answeredBeaconID), int(m_answeredCall));
	{
		AIRecord::Act act(AIRecord::DID_REMOVE_BEACON, beacon);
		TheGameLogic->destroyObject(beacon);
		TheControlBar->markUIDirty();	// its owner may place another
	}
	m_answeredBeaconID = INVALID_ID;
}

// The answer, as a message and on the beacon unless its owner wrote on it. Only shown on this screen, so it changes nothing in the match.
void AIPlayer::sayAtBeacon(const char *label, const WideChar *text)
{
	if (m_beaconSaidID != m_beaconID)
		m_beaconSaid.clear();
	m_beaconSaidID = m_beaconID;
	if (std::find(m_beaconSaid.begin(), m_beaconSaid.end(), label) != m_beaconSaid.end())
		return;
	m_beaconSaid.push_back(label);
	if (TheGlobalData->m_aiTrace)
		printf("GX_BEACON_SAY %u %d %d %s\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), int(m_beaconID), label);
	Player *local = ThePlayerList->getLocalPlayer();
	if (TheGlobalData->m_headless || !local || !(local->isPlayerObserver() || m_player->getRelationship(local->getDefaultTeam()) == ALLIES))
		return;
	const UnicodeString name = m_player->getPlayerDisplayName();
	const UnicodeString answer = TheGameText->FETCH_OR_SUBSTITUTE(label, text);
	RGBColor color;
	color.setFromInt(m_player->getPlayerColor());
	TheInGameUI->messageColor(&color, L"[%ls] %ls", name.str(), answer.str());

	Object *beacon = TheGameLogic->findObjectByID(m_beaconID);
	Drawable *sign = beacon ? beacon->getDrawable() : nullptr;
	if (!sign)
		return;
	const UnicodeString written = sign->getCaptionText();
	Bool ours = written.isEmpty();
	for (Int i = 0; i < ThePlayerList->getPlayerCount() && !ours; ++i)
	{
		Player *player = ThePlayerList->getNthPlayer(i);
		UnicodeString start = player->getPlayerDisplayName();
		start.concat(L": ");
		ours = player->getComputerController() && written.startsWith(start);
	}
	if (!ours)
		return;
	UnicodeString note = name;
	note.concat(L": ");
	note.concat(answer);
	sign->setCaptionText(note);
}
