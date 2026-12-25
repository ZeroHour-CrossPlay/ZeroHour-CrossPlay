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

// AIPlayerOnlinePlay.cpp ///////////////////////////////////////////////////////////////////////
// GeneralsX @feature ClaudeCode 24/12/2026 Janis: the AI plays more like the people online. Measured in 3756
// online games of Oct-Dec 2026 (GenTool uploads) played back in the replay lab, and in 354 of them played again
// with a Maverick AI in every seat. The AI put its defences up a minute early and its War Factory, Fire Base and
// tech buildings late, hardly used aircraft, and spent its bonus money on whichever vehicle came first in the
// unit list. Three rules: the online build order, the online army mix, and air strikes round the known anti-air.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"

using namespace MaverickAI;

namespace
{
Bool endsWith(const AsciiString &name, const char *suffix)
{
	const Int length = Int(strlen(suffix));
	return name.getLength() >= length && strcmp(name.str() + name.getLength() - length, suffix) == 0;
}

// ---- Build order --------------------------------------------------------------------------------

struct DueBuilding
{
	const char *suffix;
	Int tenths;	///< minute of the first one, in tenths
};

// Median minute of the first building of each kind online, for the buildings that at least half the players
// of a general had in their first ten minutes; power, Barracks and supplies come first anyway.
Int onlineSchedule(const AsciiString &side, DueBuilding *out)
{
	Int n = 0;
	auto add = [&](const char *suffix, Int tenths) { out[n].suffix = suffix; out[n].tenths = tenths; ++n; };
	if (side.startsWith("America"))
	{
		add("WarFactory", 15);
		add("Airfield", side == "AmericaAirForceGeneral" ? 19 : (side == "AmericaLaserGeneral" ? 28 : 25));
		add("FireBase", 30);
		add("StrategyCenter", 42);
		add("SupplyDropZone", 60);
	}
	else if (side.startsWith("China"))
	{
		add("WarFactory", 15);
		add("Airfield", side == "ChinaInfantryGeneral" ? 19 : (side == "ChinaTankGeneral" ? 31 : 26));
		add("PropagandaCenter", 41);
		add("InternetCenter", 44);
	}
	else if (side.startsWith("GLA"))
	{
		add("ArmsDealer", 14);
		add("Palace", 48);
		add("BlackMarket", 64);
	}
	return n;
}

// ---- Army mix -----------------------------------------------------------------------------------

const Int MAX_SHARES = 12;

struct UnitShare
{
	const char *unit;	///< end of the template name, so every general's variant counts
	Int percent;
};

struct GeneralShares
{
	const char *side;
	UnitShare units[MAX_SHARES];
};

// Share of all army spending (infantry, vehicles, aircraft; not builders and supply trucks) in the online games,
// per general, for the units at 2% and more.
const GeneralShares kOnlineArmy[] =
{
	{ "America", { {"AmericaVehicleHumvee", 18}, {"AmericaJetAurora", 13}, {"AmericaTankAvenger", 13},
		{"AmericaTankPaladin", 13}, {"AmericaInfantryMissileDefender", 12}, {"AmericaVehicleComanche", 11},
		{"AmericaVehicleTomahawk", 8}, {"AmericaTankCrusader", 5}, {"AmericaInfantryPathfinder", 2}, {"AmericaJetRaptor", 2} } },
	{ "AmericaAirForceGeneral", { {"AmericaVehicleComanche", 25}, {"AmericaVehicleHumvee", 19},
		{"AmericaInfantryMissileDefender", 15}, {"AmericaJetAurora", 12}, {"AmericaTankAvenger", 9},
		{"AmericaVehicleTomahawk", 8}, {"AmericaJetRaptor", 7} } },
	{ "AmericaLaserGeneral", { {"AmericaVehicleHumvee", 21}, {"AmericaTankCrusader", 19}, {"AmericaJetAurora", 15},
		{"AmericaInfantryMissileDefender", 13}, {"AmericaTankAvenger", 13}, {"AmericaVehicleComanche", 10},
		{"AmericaInfantryPathfinder", 2} } },
	{ "AmericaSuperWeaponGeneral", { {"AmericaJetAurora", 31}, {"AmericaVehicleHumvee", 23},
		{"AmericaInfantryMissileDefender", 11}, {"AmericaVehicleComanche", 11}, {"AmericaTankAvenger", 10},
		{"AmericaVehicleTomahawk", 8} } },
	{ "China", { {"ChinaTankOverlord", 21}, {"ChinaInfantryHacker", 15}, {"ChinaTankGattling", 12}, {"ChinaJetMIG", 11},
		{"ChinaVehicleInfernoCannon", 9}, {"ChinaTankBattleMaster", 7}, {"ChinaInfantryTankHunter", 7},
		{"ChinaVehicleHelix", 5}, {"ChinaVehicleNukeLauncher", 2}, {"ChinaVehicleListeningOutpost", 2},
		{"ChinaInfantryRedguard", 2} } },
	{ "ChinaInfantryGeneral", { {"ChinaVehicleListeningOutpost", 20}, {"ChinaVehicleTroopCrawler", 19},
		{"ChinaInfantryHacker", 14}, {"ChinaInfantryTankHunter", 11}, {"ChinaJetMIG", 10}, {"ChinaVehicleInfernoCannon", 9},
		{"ChinaInfantryMiniGunner", 5}, {"ChinaVehicleHelix", 5}, {"ChinaVehicleNukeLauncher", 2} } },
	{ "ChinaNukeGeneral", { {"ChinaTankOverlord", 19}, {"ChinaJetMIG", 19}, {"ChinaInfantryHacker", 16},
		{"ChinaTankGattling", 12}, {"ChinaTankBattleMaster", 9}, {"ChinaInfantryTankHunter", 6},
		{"ChinaVehicleInfernoCannon", 5}, {"ChinaVehicleHelix", 3}, {"ChinaVehicleListeningOutpost", 2},
		{"ChinaVehicleNukeLauncher", 2}, {"ChinaInfantryRedguard", 2} } },
	{ "ChinaTankGeneral", { {"ChinaTankEmperor", 23}, {"ChinaInfantryHacker", 18}, {"ChinaTankGattling", 14},
		{"ChinaTankBattleMaster", 11}, {"ChinaJetMIG", 11}, {"ChinaInfantryTankHunter", 7}, {"ChinaVehicleHelix", 4},
		{"ChinaVehicleListeningOutpost", 3}, {"ChinaInfantryRedguard", 2}, {"ChinaTankDragon", 2} } },
	{ "GLA", { {"GLAVehicleQuadCannon", 33}, {"GLAVehicleRocketBuggy", 19}, {"GLATankScorpion", 13},
		{"GLAInfantryTunnelDefender", 12}, {"GLAVehicleScudLauncher", 5}, {"GLATankMarauder", 4},
		{"GLAInfantryStingerSoldier", 2}, {"GLAVehicleBattleBus", 2} } },
	{ "GLADemolitionGeneral", { {"GLAVehicleQuadCannon", 32}, {"GLAVehicleRocketBuggy", 15}, {"GLAVehicleCombatBike", 13},
		{"GLATankScorpion", 12}, {"GLAInfantryTunnelDefender", 10}, {"GLAVehicleScudLauncher", 4},
		{"GLAVehicleBattleBus", 2}, {"GLAInfantryStingerSoldier", 2}, {"GLATankMarauder", 2} } },
	{ "GLAStealthGeneral", { {"GLAVehicleQuadCannon", 42}, {"GLAVehicleRocketBuggy", 23}, {"GLAInfantryTunnelDefender", 15},
		{"GLAVehicleBattleBus", 4}, {"GLAInfantryStingerSoldier", 2} } },
	{ "GLAToxinGeneral", { {"GLAVehicleQuadCannon", 32}, {"GLAVehicleRocketBuggy", 17}, {"GLATankScorpion", 15},
		{"GLAInfantryTunnelDefender", 12}, {"GLAVehicleScudLauncher", 5}, {"GLATankMarauder", 4},
		{"GLAInfantryStingerSoldier", 3}, {"GLAVehicleBattleBus", 3} } },
};

const GeneralShares *sharesFor(const AsciiString &side)
{
	for (const GeneralShares &general : kOnlineArmy)
		if (side == general.side)
			return &general;
	return nullptr;
}

const UnitShare *shareOf(const GeneralShares *general, const AsciiString &name)
{
	for (Int i = 0; general && i < MAX_SHARES && general->units[i].unit; ++i)
		if (endsWith(name, general->units[i].unit))
			return &general->units[i];
	return nullptr;
}

// ---- Air strikes --------------------------------------------------------------------------------

const Int MAX_AIR_GUNS = 96;
const Real AIR_STEP = 60.0f;

struct AirGuns
{
	Coord3D at[MAX_AIR_GUNS];
	Real reach[MAX_AIR_GUNS];
	Int count = 0;
};

// Every known enemy gun that shoots at aircraft, with its reach.
void gatherAirGuns(const Player *player, AirGuns *guns)
{
	const Int me = player->getPlayerIndex();
	for (Object *o = TheGameLogic->getFirstObject(); o && guns->count < MAX_AIR_GUNS; o = o->getNextObject())
	{
		if (o->isEffectivelyDead() || o->isContained() || o->isKindOf(KINDOF_AIRCRAFT) || !o->isKindOf(KINDOF_CAN_ATTACK) ||
		    player->getRelationship(o->getTeam()) != ENEMIES || !maverickTemplateCanAttackAir(o->getTemplate()) ||
		    !maverickKnowsAbout(o, me))
			continue;
		guns->at[guns->count] = *o->getPosition();
		guns->reach[guns->count] = maverickTemplateMaxWeaponRange(o->getTemplate()) + 40.0f;
		++guns->count;
	}
}

Real gunsAt(const AirGuns &guns, Real x, Real y)
{
	Real sum = 0.0f;
	for (Int g = 0; g < guns.count; ++g)
		if (sqr(x - guns.at[g].x) + sqr(y - guns.at[g].y) < sqr(guns.reach[g]))
			sum += 1.0f;
	return sum;
}

// Guns in reach, summed every AIR_STEP along the leg; the start, where the aircraft already is, not.
Real exposureAlong(const AirGuns &guns, const Coord3D &from, const Coord3D &to)
{
	const Real dx = to.x - from.x;
	const Real dy = to.y - from.y;
	const Int samples = max(1, Int(sqrtf(dx * dx + dy * dy) / AIR_STEP + 0.5f));
	Real sum = 0.0f;
	for (Int i = 1; i <= samples; ++i)
		sum += gunsAt(guns, from.x + dx * i / samples, from.y + dy * i / samples);
	return sum;
}

Bool insideMap(const Coord3D &p)
{
	Region3D extent;
	TheTerrainLogic->getExtent(&extent);
	return p.x > extent.lo.x + 60.0f && p.y > extent.lo.y + 60.0f && p.x < extent.hi.x - 60.0f && p.y < extent.hi.y - 60.0f;
}

// The way to 'to' with the fewest guns along it: straight, or by a turn square to the line at its hottest point,
// or beside the target, so the attack comes from the side. A turn is only taken when it saves a third of the fire and
// costs at most 80% more flight.
Real airWay(const AirGuns &guns, const Coord3D &from, const Coord3D &to, Real dwell, Coord3D *turn, Bool *turned)
{
	const Real atTarget = dwell * gunsAt(guns, to.x, to.y);
	const Real straight = exposureAlong(guns, from, to);
	*turned = FALSE;
	const Real dx = to.x - from.x;
	const Real dy = to.y - from.y;
	const Real length = sqrtf(dx * dx + dy * dy);
	if (straight <= 0.0f || length < 4.0f * AIR_STEP)
		return straight + atTarget;
	const Real ux = dx / length;
	const Real uy = dy / length;
	const Int samples = Int(length / AIR_STEP + 0.5f);
	Int hottest = 1;
	Real hottestGuns = -1.0f;
	for (Int i = 1; i <= samples; ++i)
	{
		const Real here = gunsAt(guns, from.x + dx * i / samples, from.y + dy * i / samples);
		if (here > hottestGuns)
		{
			hottest = i;
			hottestGuns = here;
		}
	}
	Coord3D options[10];
	Int count = 0;
	static const Real kAside[] = { 300.0f, 600.0f, 900.0f, 1200.0f };
	for (Real aside : kAside)
		for (Int side = 1; side >= -1; side -= 2)
		{
			Coord3D &way = options[count++];
			way.x = from.x + dx * hottest / samples - uy * side * aside;
			way.y = from.y + dy * hottest / samples + ux * side * aside;
			way.z = 0.0f;
		}
	for (Int side = 1; side >= -1; side -= 2)
	{
		Coord3D &way = options[count++];
		way.x = to.x - ux * 150.0f - uy * side * 450.0f;
		way.y = to.y - uy * 150.0f + ux * side * 450.0f;
		way.z = 0.0f;
	}
	Real best = straight;
	for (Int i = 0; i < count; ++i)
	{
		const Coord3D &way = options[i];
		if (!insideMap(way))
			continue;
		const Real flight = sqrtf(sqr(way.x - from.x) + sqr(way.y - from.y)) + sqrtf(sqr(to.x - way.x) + sqr(to.y - way.y));
		if (flight > 1.8f * length)
			continue;
		const Real exposure = exposureAlong(guns, from, way) + exposureAlong(guns, way, to);
		if (exposure < best && exposure <= 0.67f * straight)
		{
			best = exposure;
			*turn = way;
			turn->z = TheTerrainLogic->getGroundHeight(way.x, way.y);
			*turned = TRUE;
		}
	}
	return best + atTarget;
}

enum StrikeKind { STRIKE_BUILDINGS, STRIKE_ARMY, STRIKE_ECONOMY };

// Online, Auroras did a ninth of all building kills, MiGs and Raptors fought armies, helicopters went for both.
StrikeKind strikeKindOf(const Object *aircraft)
{
	const char *name = aircraft->getTemplate()->getName().str();
	if (strstr(name, "JetAurora"))
		return STRIKE_BUILDINGS;
	if (wingIsHelicopter(aircraft))
		return STRIKE_ECONOMY;
	return STRIKE_ARMY;
}

// How many go together: the Aurora alone, other jets in pairs, Comanches in threes, as many as there are.
Int strikeSize(const Object *aircraft)
{
	const char *name = aircraft->getTemplate()->getName().str();
	if (strstr(name, "JetAurora") || strstr(name, "Helix"))
		return 1;
	return strstr(name, "Comanche") ? 3 : 2;
}

Real healthOf(const Object *o)
{
	const BodyModuleInterface *body = o->getBodyModule();
	return body && body->getMaxHealth() > 0.0f ? body->getHealth() / body->getMaxHealth() : 1.0f;
}

Real costOf(const Object *o)
{
	return Real(o->getTemplate()->calcCostToBuild(o->getControllingPlayer()));
}
}

// ---- Build order --------------------------------------------------------------------------------

// The buildings of the online schedule that are due (late by 'late' frames) and not yet laid out: bit i for the
// schedule's entry i.
UnsignedInt AIPlayer::onlineBuildingsDue(UnsignedInt late) const
{
	if (!TheGameLogic->followsAIRules(AI_RULES_ONLINE_BUILD_ORDER) || !isMaverickAI() || isRushAI() ||
	    m_wingRole == WingPocket || TheGameLogic->isInSinglePlayerGame() || TheGameLogic->isNoRushEconomyPhase())
		return 0;
	DueBuilding schedule[8];
	const Int count = onlineSchedule(m_player->getSide(), schedule);
	const UnsignedInt now = TheGameLogic->getFrame();
	UnsignedInt due = 0;
	for (Int i = 0; i < count; ++i)
		if (now >= UnsignedInt(schedule[i].tenths) * 6u * LOGICFRAMES_PER_SECOND + late)
			due |= 1u << i;
	for (Object *o = TheGameLogic->getFirstObject(); o && due; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || o->isEffectivelyDead() || !o->isKindOf(KINDOF_STRUCTURE))
			continue;
		for (Int i = 0; i < count; ++i)
			if ((due & (1u << i)) && endsWith(o->getTemplate()->getName(), schedule[i].suffix))
				due &= ~(1u << i);
	}
	return due;
}

// Where a planned building stands in the online schedule when it is due (the earlier, the lower), else -1.
Int AIPlayer::onlineDueRank(const ThingTemplate *plan, UnsignedInt due) const
{
	if (!due || !plan)
		return -1;
	DueBuilding schedule[8];
	const Int count = onlineSchedule(m_player->getSide(), schedule);
	for (Int i = 0; i < count; ++i)
		if ((due & (1u << i)) && endsWith(plan->getName(), schedule[i].suffix))
			return i;
	return -1;
}

// A building of the schedule a minute late that the build list does not bring is laid out near the base center, one
// a minute. On Twilight Flame the Superweapon General banked $80k all game: its Airfield, planned in the list, never
// went up. A planned one that has not gone up in that minute is given up for the new one.
void AIPlayer::layOutOnlineBuildings(UnsignedInt cash)
{
	const UnsignedInt now = TheGameLogic->getFrame();
	const UnsignedInt minute = 60u * LOGICFRAMES_PER_SECOND;
	const UnsignedInt late = onlineBuildingsDue(minute);
	if (!late || cash < 2500 || now < m_onlineLayoutFrame + minute)
		return;
	DueBuilding schedule[8];
	const Int count = onlineSchedule(m_player->getSide(), schedule);
	for (Int i = 0; i < count; ++i)
	{
		if (!(late & (1u << i)))
			continue;
		Object *builder = findDozer(&m_baseCenter);
		const CommandSet *set = builder ? TheControlBar->findCommandSet(builder->getCommandSetString()) : nullptr;
		for (Int b = 0; set && b < MAX_COMMANDS_PER_SET; ++b)
		{
			const CommandButton *button = set->getCommandButton(b);
			const ThingTemplate *structure = button ? button->getThingTemplate() : nullptr;
			if (!structure || button->getCommandType() != GUI_COMMAND_DOZER_CONSTRUCT ||
			    !endsWith(structure->getName(), schedule[i].suffix) || TheBuildAssistant->canMakeUnit(builder, structure) != CANMAKE_OK)
				continue;
			Int givenUp = 0;
			for (BuildListInfo *info = m_player->getBuildList(); info; info = info->getNext())
				if (info->isPriorityBuild() && info->getObjectID() == INVALID_ID && info->isBuildable() &&
				    endsWith(info->getTemplateName(), schedule[i].suffix))
				{
					info->setNumRebuilds(0);
					++givenUp;
				}
			buildSpecificBuildingNearPosition(structure->getName(), &m_baseCenter);
			m_buildDelay = 0;
			m_onlineLayoutFrame = now;
			if (TheGlobalData->m_aiTrace)
				printf("GX_ONLINE_LAYOUT %u %d %s %u %d\n", now, m_player->getPlayerIndex(), structure->getName().str(), cash, givenUp);
			return;
		}
	}
}

// Online players put their first defence up once their War Factory or Arms Dealer was standing, in the third
// minute; the AI built it at 1:20. It waits for that, for minute 3, or for an enemy unit near the base.
Bool AIPlayer::holdDefenseForFactory(const ThingTemplate *plan) const
{
	if (!plan || !plan->isKindOf(KINDOF_FS_BASE_DEFENSE) || !TheGameLogic->followsAIRules(AI_RULES_ONLINE_BUILD_ORDER) ||
	    !isMaverickAI() || isRushAI() || !m_baseCenterSet || TheGameLogic->isInSinglePlayerGame() ||
	    TheGameLogic->getFrame() >= 180u * LOGICFRAMES_PER_SECOND || maverickTemplateHasModule(plan, "TunnelContain"))
		return FALSE;
	const Int me = m_player->getPlayerIndex();
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->isEffectivelyDead())
			continue;
		if (o->getControllingPlayer() == m_player)
		{
			if (o->isKindOf(KINDOF_FS_WARFACTORY) && !o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))
				return FALSE;
		}
		else if (o->isKindOf(KINDOF_CAN_ATTACK) && !o->isKindOf(KINDOF_STRUCTURE) &&
		         m_player->getRelationship(o->getTeam()) == ENEMIES && maverickKnowsAbout(o, me) &&
		         wingDist(*o->getPosition(), m_baseCenter) < sqr(900.0f))
			return FALSE;
	}
	return TRUE;
}

// ---- Army mix -----------------------------------------------------------------------------------

Bool AIPlayer::playsOnlineArmy() const
{
	return TheGameLogic->followsAIRules(AI_RULES_ONLINE_ARMY) && isMaverickAI() && !isRushAI() &&
	    !TheGameLogic->isInSinglePlayerGame() && sharesFor(m_player->getSide()) != nullptr;
}

// What we spent on each army unit, kept as the online shares were measured: money for units we trained.
void AIPlayer::noteArmySpending(const Object *unit)
{
	if (!unit || !playsOnlineArmy() || unit->isKindOf(KINDOF_STRUCTURE) || unit->isKindOf(KINDOF_DOZER) ||
	    unit->isKindOf(KINDOF_HARVESTER) || unit->isKindOf(KINDOF_PROJECTILE) ||
	    !(unit->isKindOf(KINDOF_INFANTRY) || unit->isKindOf(KINDOF_VEHICLE) || unit->isKindOf(KINDOF_AIRCRAFT)))
		return;
	const Real cost = Real(unit->getTemplate()->calcCostToBuild(m_player));
	if (cost <= 0.0f)
		return;
	m_armySpend += cost;
	const AsciiString &name = unit->getTemplate()->getName();
	for (UnitSpend &spend : m_unitSpend)
		if (spend.name == name)
		{
			spend.money += cost;
			return;
		}
	if (m_unitSpend.size() < MAX_UNIT_SPEND)
	{
		UnitSpend spend;
		spend.name = name;
		spend.money = cost;
		m_unitSpend.push_back(spend);
	}
}

// The online share of a unit minus ours, in percentage points: above 0 the online players spend more on it.
Real AIPlayer::onlineArmyGap(const ThingTemplate *unit) const
{
	const UnitShare *share = shareOf(sharesFor(m_player->getSide()), unit->getName());
	const Real target = share ? Real(share->percent) : 0.0f;
	// The first few units say little about a mix: until $3k the online shares alone decide.
	if (m_armySpend < 3000.0f)
		return target;
	Real money = 0.0f;
	for (const UnitSpend &spend : m_unitSpend)
		if (share ? endsWith(spend.name, share->unit) : spend.name == unit->getName())
			money += spend.money;
	return target - 100.0f * money / m_armySpend;
}

// The gap as score steps: one per 4 points, eight at most either way.
Int AIPlayer::onlineArmyPoints(const ThingTemplate *unit) const
{
	const Real steps = onlineArmyGap(unit) / 4.0f;
	return max(-8, min(8, Int(floorf(steps + 0.5f))));
}

// A team asks for a unit we already have 10 points more of than online players: the unit furthest below its
// online share is trained instead, for the default team (the Sentry Drone rule does the same with Humvees).
Bool AIPlayer::swapForOnlineArmy(const ThingTemplate *asked)
{
	if (!asked || !playsOnlineArmy() || m_armySpend < 5000.0f || !asked->isKindOf(KINDOF_CAN_ATTACK) ||
	    asked->isKindOf(KINDOF_DOZER) || asked->isKindOf(KINDOF_HARVESTER) || onlineArmyGap(asked) > -10.0f)
		return FALSE;
	const GeneralShares *general = sharesFor(m_player->getSide());
	const ThingTemplate *best = nullptr;
	Real bestGap = 5.0f;
	for (const ThingTemplate *t = TheThingFactory->firstTemplate(); t; t = t->friend_getNextTemplate())
	{
		if (!t->isKindOf(KINDOF_CAN_ATTACK) || t->isKindOf(KINDOF_STRUCTURE) || t->isKindOf(KINDOF_DOZER) ||
		    t->isKindOf(KINDOF_HARVESTER) || !shareOf(general, t->getName()) || !m_player->canBuild(t) || unwantedUnit(t))
			continue;
		const Real gap = onlineArmyGap(t);
		if (gap <= bestGap || !findMaverickUnitFactory(t))
			continue;
		best = t;
		bestGap = gap;
	}
	if (!best || !queueMaverickDefaultTeamUnit(best, FALSE))
		return FALSE;
	if (TheGlobalData->m_aiTrace)
		printf("GX_ONLINE_SWAP %u %d %s %s %.0f %.0f\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(),
		       asked->getName().str(), best->getName().str(), onlineArmyGap(asked), bestGap);
	return TRUE;
}

// ---- Air strikes --------------------------------------------------------------------------------

Bool AIPlayer::inAirStrike(ObjectID id) const
{
	for (const AirStrike &strike : m_airStrikes)
		if (strike.target != INVALID_ID)
			for (ObjectID unit : strike.unit)
				if (unit == id)
					return TRUE;
	return FALSE;
}

// Aircraft of the default team (trained for the army mix; the skirmish scripts' teams fly their own missions) strike
// known targets on the way with the fewest known anti-air guns, and helicopters below 40% health fly home round them.
void AIPlayer::doAirStrikes()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	const Int me = m_player->getPlayerIndex();
	if (!TheGameLogic->followsAIRules(AI_RULES_AIR_STRIKES) || !isMaverickAI() || isRushAI() || !m_baseCenterSet ||
	    TheGameLogic->isInSinglePlayerGame() || (now + 3 * me) % LOGICFRAMES_PER_SECOND != 7)
		return;

	// Strikes on their way to the turn: attack once the first aircraft is there, or after the deadline.
	for (AirStrike &strike : m_airStrikes)
	{
		if (strike.target == INVALID_ID)
			continue;
		Object *target = TheGameLogic->findObjectByID(strike.target);
		const Bool valid = target && !target->isEffectivelyDead() && !target->isContained() &&
		    m_player->getRelationship(target->getTeam()) == ENEMIES && maverickKnowsAbout(target, me);
		Bool there = now >= strike.deadline;
		for (ObjectID id : strike.unit)
		{
			const Object *unit = TheGameLogic->findObjectByID(id);
			if (unit && !unit->isEffectivelyDead() && wingDist(*unit->getPosition(), strike.turn) < sqr(130.0f))
				there = TRUE;
		}
		if (valid && !there)
			continue;
		for (ObjectID &id : strike.unit)
		{
			Object *unit = TheGameLogic->findObjectByID(id);
			if (valid && unit && !unit->isEffectivelyDead() && unit->getControllingPlayer() == m_player && unit->getAI())
				unit->getAI()->aiAttackObject(target, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
			id = INVALID_ID;
		}
		strike.target = INVALID_ID;
	}

	Object *ready[32];
	Int readyCount = 0;
	AirGuns guns;
	Bool gunsKnown = FALSE;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || o->isEffectivelyDead() || o->isContained() || !o->isKindOf(KINDOF_AIRCRAFT) ||
		    !o->isKindOf(KINDOF_CAN_ATTACK) || !o->getAI() || o->getTeam() != m_player->getDefaultTeam() || inAirStrike(o->getID()))
			continue;
		const char *name = o->getTemplate()->getName().str();
		// The Air Force wing flies its own Raptors and Stealth Fighters; the Bunker Buster rule has the Stealth Fighters.
		if (strstr(name, "JetStealthFighter") || (m_wingRole != WingNone && strstr(name, "JetRaptor")))
			continue;
		const Bool helicopter = wingIsHelicopter(o);
		const Real health = healthOf(o);
		const Real home = wingDist(*o->getPosition(), m_baseCenter);
		if (helicopter && health < 0.4f && home > sqr(500.0f))
		{
			const Coord3D *goal = o->getAI()->getGoalPosition();
			if (!goal || wingDist(*goal, m_baseCenter) > sqr(200.0f))
			{
				if (!gunsKnown)
					gatherAirGuns(m_player, &guns), gunsKnown = TRUE;
				Coord3D turn;
				Bool turned = FALSE;
				airWay(guns, *o->getPosition(), m_baseCenter, 0.0f, &turn, &turned);
				o->getAI()->aiMoveToPosition(turned ? &turn : &m_baseCenter, CMD_FROM_AI);
				if (TheGlobalData->m_aiTrace)
					printf("GX_AIR_HOME %u %d %d %s %d\n", now, me, int(o->getID()), name, int(turned));
			}
			continue;
		}
		if (!o->getAI()->isIdle() || readyCount >= 32)
			continue;
		if (!helicopter)
		{
			const Weapon *weapon = o->getCurrentWeapon();
			if (o->isAirborneTarget() || health < 0.7f || !weapon ||
			    (weapon->getClipSize() > 0 && weapon->getRemainingAmmo() < UnsignedInt(weapon->getClipSize())))
				continue;
		}
		else if (health < 0.5f)
			continue;
		ready[readyCount++] = o;
	}
	if (!readyCount)
		return;

	// The enemy units, whose groups are worth a strike.
	std::vector<Object *> armies;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		if (!o->isEffectivelyDead() && !o->isContained() && !o->isKindOf(KINDOF_STRUCTURE) && !o->isKindOf(KINDOF_AIRCRAFT) &&
		    m_player->getRelationship(o->getTeam()) == ENEMIES)
			armies.push_back(o);

	// One strike a second: the first type with enough aircraft ready.
	std::vector<const ThingTemplate *> tried;
	for (Int lead = 0; lead < readyCount; ++lead)
	{
		const ThingTemplate *type = ready[lead]->getTemplate();
		if (std::find(tried.begin(), tried.end(), type) != tried.end())
			continue;
		tried.push_back(type);
		Object *flight[4];
		Int size = 0;
		for (Int i = lead; i < readyCount && size < 4; ++i)
			if (ready[i]->getTemplate() == type)
				flight[size++] = ready[i];
		Int owned = 0;
		for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
			if (o->getControllingPlayer() == m_player && o->getTemplate() == type && !o->isEffectivelyDead())
				++owned;
		const Int wanted = min(strikeSize(ready[lead]), owned);
		if (size < wanted)
		{
			// Helicopters left on their own far out wait at home for the others.
			for (Int i = 0; i < size; ++i)
				if (wingIsHelicopter(flight[i]) && wingDist(*flight[i]->getPosition(), m_baseCenter) > sqr(700.0f))
					flight[i]->getAI()->aiMoveToPosition(&m_baseCenter, CMD_FROM_AI);
			continue;
		}
		size = min(size, max(wanted, 1));
		const StrikeKind kind = strikeKindOf(ready[lead]);
		const Bool helicopter = wingIsHelicopter(ready[lead]);
		const Coord3D &from = *flight[0]->getPosition();

		// Candidates by worth and distance first; the ways are only worked out for the best few.
		Object *candidates[8];
		Real worths[8];
		Int candidateCount = 0;
		for (Object *e = TheGameLogic->getFirstObject(); e; e = e->getNextObject())
		{
			if (e->isEffectivelyDead() || e->isContained() || e->isKindOf(KINDOF_AIRCRAFT) || e->isKindOf(KINDOF_PROJECTILE) ||
			    m_player->getRelationship(e->getTeam()) != ENEMIES || !maverickKnowsAbout(e, me) ||
			    TheGameLogic->isNoRushProtected(e, m_player))
				continue;
			Real worth = 0.0f;
			const Bool structure = e->isKindOf(KINDOF_STRUCTURE);
			if (kind == STRIKE_BUILDINGS)
			{
				if (structure && !e->isKindOf(KINDOF_FS_BASE_DEFENSE))
					worth = costOf(e) * (e->isKindOf(KINDOF_FS_SUPERWEAPON) ? 3.0f :
					    (e->isKindOf(KINDOF_FS_WARFACTORY) || e->isKindOf(KINDOF_FS_AIRFIELD) || e->isKindOf(KINDOF_FS_STRATEGY_CENTER) ||
					     e->isKindOf(KINDOF_FS_SUPPLY_CENTER)) ? 1.5f : 1.0f);
				else if (!structure && maverickIsArtilleryTemplate(e->getTemplate()))
					worth = 1.5f * costOf(e);
			}
			else if (!structure && (e->isKindOf(KINDOF_VEHICLE) || e->isKindOf(KINDOF_INFANTRY)))
			{
				if (kind == STRIKE_ECONOMY && (e->isKindOf(KINDOF_HARVESTER) || e->isKindOf(KINDOF_DOZER)))
					worth = 3.0f * costOf(e);
				else if (e->isKindOf(KINDOF_CAN_ATTACK))
				{
					// The group it stands in, as online MiG and Comanche players went for armies, not single units.
					for (Object *n : armies)
						if (n->getControllingPlayer() == e->getControllingPlayer() && wingDist(*n->getPosition(), *e->getPosition()) < sqr(150.0f))
							worth += costOf(n);
					if (kind == STRIKE_ECONOMY)
						worth *= 0.5f;
				}
			}
			if (worth < 400.0f)
				continue;
			worth /= 1.0f + sqrtf(wingDist(from, *e->getPosition())) / 4000.0f;
			Int slot = candidateCount < 8 ? candidateCount++ : -1;
			if (slot < 0)
			{
				slot = 0;
				for (Int i = 1; i < 8; ++i)
					if (worths[i] < worths[slot])
						slot = i;
				if (worths[slot] >= worth)
					continue;
			}
			candidates[slot] = e;
			worths[slot] = worth;
		}
		if (!candidateCount)
			continue;
		if (!gunsKnown)
			gatherAirGuns(m_player, &guns), gunsKnown = TRUE;
		// Jets pass a gun in a moment; a helicopter hovers over its target.
		const Real dwell = helicopter ? 8.0f : 2.0f;
		const Real perAircraftLimit = helicopter ? 6.0f : 18.0f;
		Object *best = nullptr;
		Real bestScore = 0.0f, bestExposure = 0.0f;
		Coord3D bestTurn = from;
		Bool bestTurned = FALSE;
		for (Int i = 0; i < candidateCount; ++i)
		{
			if (flight[0]->getAbleToAttackSpecificObject(ATTACK_NEW_TARGET, candidates[i], CMD_FROM_AI) < ATTACKRESULT_POSSIBLE_AFTER_MOVING)
				continue;
			Coord3D turn = from;
			Bool turned = FALSE;
			const Real exposure = airWay(guns, from, *candidates[i]->getPosition(), dwell, &turn, &turned);
			if (exposure / size > perAircraftLimit)
				continue;
			const Real score = worths[i] / (1.0f + (helicopter ? 0.5f : 0.15f) * exposure / size);
			if (score > bestScore)
			{
				best = candidates[i];
				bestScore = score;
				bestExposure = exposure;
				bestTurn = turn;
				bestTurned = turned;
			}
		}
		if (!best)
			continue;
		AirStrike *slot = nullptr;
		for (AirStrike &strike : m_airStrikes)
			if (strike.target == INVALID_ID)
				slot = &strike;
		if (bestTurned && !slot)
			continue; // The fire was only acceptable on the way with the turn.
		for (Int i = 0; i < size; ++i)
		{
			if (bestTurned && slot)
			{
				flight[i]->getAI()->aiMoveToPosition(&bestTurn, CMD_FROM_AI);
				slot->unit[i] = flight[i]->getID();
			}
			else
				flight[i]->getAI()->aiAttackObject(best, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
		}
		if (bestTurned && slot)
		{
			slot->target = best->getID();
			slot->turn = bestTurn;
			slot->deadline = now + 20u * LOGICFRAMES_PER_SECOND;
		}
		if (TheGlobalData->m_aiTrace)
			printf("GX_AIR_STRIKE %u %d %s %d %s %.0f %.0f %d\n", now, me, type->getName().str(), size,
			       best->getTemplate()->getName().str(), bestScore, bestExposure, int(bestTurned && slot));
		return;
	}
}
