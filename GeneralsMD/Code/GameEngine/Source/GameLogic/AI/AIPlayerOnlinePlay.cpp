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
#include <algorithm>
#include "MaverickAI.h"
#include "GameNetwork/NetworkInterface.h"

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

// @bugfix TigerWare 30/12/2026 Replays of 1.6.22 and 1.6.23 ran apart: their AI took its build times and army mix from
// all online players, newer ones from the winners.
Bool playsLikeWinners()
{
	return TheGameLogic->followsAIRules(AI_RULES_UPGRADES_THAT_PAY);
}

// Median minute of the first building of each kind online, for the buildings that at least half the players
// of a general had in their first ten minutes; power, Barracks and supplies come first anyway. The winners' minutes
// differ by 0.2 at most, but for the Airfields of the Laser and Tank Generals (3.1 and 3.5).
Int onlineSchedule(const AsciiString &side, DueBuilding *out)
{
	Int n = 0;
	const Bool winners = playsLikeWinners();
	auto add = [&](const char *suffix, Int tenths) { out[n].suffix = suffix; out[n].tenths = tenths; ++n; };
	if (side.startsWith("America"))
	{
		add("WarFactory", 15);
		add("Airfield", side == "AmericaAirForceGeneral" ? 19 : (side == "AmericaLaserGeneral" ? (winners ? 31 : 28) : 25));
		add("FireBase", 30);
		add("StrategyCenter", 42);
		add("SupplyDropZone", 60);
	}
	else if (side.startsWith("China"))
	{
		add("WarFactory", 15);
		add("Airfield", side == "ChinaInfantryGeneral" ? 19 : (side == "ChinaTankGeneral" ? (winners ? 35 : 31) : 26));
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

// Share of all army spending (infantry, vehicles, aircraft; not builders and supply trucks) of the winners of the
// online games, per general, for the general's own units at 2% and more (analysis/winners_tables.py in the replay lab).
const GeneralShares kOnlineArmy[] =
{
	{ "America", { {"AmericaVehicleHumvee", 19}, {"AmericaJetAurora", 16}, {"AmericaVehicleComanche", 14},
		{"AmericaInfantryMissileDefender", 12}, {"AmericaTankAvenger", 11}, {"AmericaTankPaladin", 10},
		{"AmericaVehicleTomahawk", 6}, {"AmericaTankCrusader", 5} } },
	{ "AmericaAirForceGeneral", { {"AmericaVehicleComanche", 29}, {"AmericaVehicleHumvee", 16},
		{"AmericaJetAurora", 15}, {"AmericaInfantryMissileDefender", 13}, {"AmericaVehicleTomahawk", 9},
		{"AmericaTankAvenger", 8}, {"AmericaJetRaptor", 5} } },
	{ "AmericaLaserGeneral", { {"AmericaVehicleHumvee", 24}, {"AmericaTankCrusader", 20}, {"AmericaJetAurora", 16},
		{"AmericaInfantryMissileDefender", 12}, {"AmericaVehicleComanche", 10}, {"AmericaTankAvenger", 10},
		{"AmericaInfantryPathfinder", 2} } },
	{ "AmericaSuperWeaponGeneral", { {"AmericaJetAurora", 39}, {"AmericaVehicleHumvee", 21},
		{"AmericaInfantryMissileDefender", 11}, {"AmericaVehicleComanche", 9}, {"AmericaVehicleTomahawk", 8},
		{"AmericaTankAvenger", 7} } },
	{ "China", { {"ChinaTankOverlord", 26}, {"ChinaInfantryHacker", 14}, {"ChinaJetMIG", 10},
		{"ChinaTankGattling", 10}, {"ChinaVehicleInfernoCannon", 9}, {"ChinaInfantryTankHunter", 7},
		{"ChinaTankBattleMaster", 6}, {"ChinaVehicleHelix", 5}, {"ChinaVehicleNukeLauncher", 3},
		{"ChinaVehicleListeningOutpost", 2} } },
	{ "ChinaInfantryGeneral", { {"ChinaVehicleTroopCrawler", 22}, {"ChinaVehicleListeningOutpost", 20},
		{"ChinaInfantryHacker", 13}, {"ChinaInfantryTankHunter", 10}, {"ChinaVehicleInfernoCannon", 10},
		{"ChinaJetMIG", 9}, {"ChinaVehicleHelix", 5}, {"ChinaInfantryMiniGunner", 5} } },
	{ "ChinaNukeGeneral", { {"ChinaTankOverlord", 23}, {"ChinaJetMIG", 20}, {"ChinaInfantryHacker", 14},
		{"ChinaTankGattling", 11}, {"ChinaTankBattleMaster", 7}, {"ChinaVehicleInfernoCannon", 6},
		{"ChinaInfantryTankHunter", 5}, {"ChinaVehicleHelix", 3}, {"ChinaVehicleListeningOutpost", 3},
		{"ChinaVehicleNukeLauncher", 2} } },
	{ "ChinaTankGeneral", { {"ChinaTankEmperor", 23}, {"ChinaInfantryHacker", 19}, {"ChinaTankGattling", 14},
		{"ChinaTankBattleMaster", 11}, {"ChinaJetMIG", 11}, {"ChinaInfantryTankHunter", 6}, {"ChinaVehicleHelix", 4},
		{"ChinaVehicleListeningOutpost", 3}, {"ChinaInfantryRedguard", 2} } },
	{ "GLA", { {"GLAVehicleQuadCannon", 33}, {"GLAVehicleRocketBuggy", 18}, {"GLATankScorpion", 14},
		{"GLAInfantryTunnelDefender", 11}, {"GLAVehicleScudLauncher", 5}, {"GLATankMarauder", 4},
		{"GLAInfantryStingerSoldier", 2}, {"GLAVehicleBattleBus", 2} } },
	{ "GLADemolitionGeneral", { {"GLAVehicleQuadCannon", 31}, {"GLAVehicleRocketBuggy", 17},
		{"GLAVehicleCombatBike", 14}, {"GLATankScorpion", 10}, {"GLAInfantryTunnelDefender", 8},
		{"GLAVehicleScudLauncher", 4}, {"GLATankMarauder", 3} } },
	{ "GLAStealthGeneral", { {"GLAVehicleQuadCannon", 46}, {"GLAVehicleRocketBuggy", 23},
		{"GLAInfantryTunnelDefender", 14}, {"GLAVehicleBattleBus", 3}, {"GLAInfantryStingerSoldier", 2} } },
	{ "GLAToxinGeneral", { {"GLAVehicleQuadCannon", 31}, {"GLAVehicleRocketBuggy", 17}, {"GLATankScorpion", 15},
		{"GLAInfantryTunnelDefender", 12}, {"GLATankMarauder", 6}, {"GLAVehicleScudLauncher", 6},
		{"GLAVehicleBattleBus", 3}, {"GLAInfantryStingerSoldier", 2} } },
};

const GeneralShares kAllPlayersArmy[] =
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

// Armies top players win with besides their usual one, about as often.
enum ArmyStyle { STYLE_USUAL, STYLE_HEAVY_TANKS, STYLE_MIGS, STYLE_NUKE_CANNONS, STYLE_INFERNOS, STYLE_LIGHT_TANKS,
	STYLE_HUMVEES, STYLE_COMANCHES, STYLE_AURORAS, STYLE_TANKS, STYLE_BUGGIES, STYLE_QUADS,
	STYLE_RAPTORS, STYLE_SCUDS, STYLE_MARAUDERS, STYLE_OUTPOSTS, STYLE_COUNT };

struct StyleShares
{
	Int style;
	GeneralShares army;
};

const StyleShares kArmyStyles[] =
{
	{ STYLE_HEAVY_TANKS, { "China", { {"ChinaTankOverlord", 36}, {"ChinaJetMIG", 14}, {"ChinaInfantryHacker", 14}, {"ChinaTankGattling", 13},
		{"ChinaVehicleInfernoCannon", 8}, {"ChinaTankECM", 5}, {"ChinaInfantryTankHunter", 5} } } },
	{ STYLE_MIGS, { "China", { {"ChinaJetMIG", 38}, {"ChinaInfantryHacker", 14}, {"ChinaTankOverlord", 13}, {"ChinaInfantryTankHunter", 13},
		{"ChinaTankGattling", 10}, {"ChinaTankDragon", 5} } } },
	{ STYLE_LIGHT_TANKS, { "China", { {"ChinaTankGattling", 24}, {"ChinaTankBattleMaster", 20}, {"ChinaInfantryHacker", 14},
		{"ChinaTankOverlord", 12}, {"ChinaJetMIG", 12}, {"ChinaInfantryTankHunter", 8}, {"ChinaVehicleInfernoCannon", 5} } } },

	{ STYLE_HEAVY_TANKS, { "ChinaNukeGeneral", { {"ChinaTankOverlord", 36}, {"ChinaInfantryHacker", 14}, {"ChinaTankGattling", 13},
		{"ChinaJetMIG", 10}, {"ChinaInfantryTankHunter", 10}, {"ChinaVehicleHelix", 6}, {"ChinaTankECM", 5} } } },
	{ STYLE_MIGS, { "ChinaNukeGeneral", { {"ChinaJetMIG", 36}, {"ChinaTankOverlord", 14}, {"ChinaInfantryHacker", 14},
		{"ChinaInfantryTankHunter", 13}, {"ChinaTankGattling", 8}, {"ChinaVehicleNukeLauncher", 6}, {"ChinaTankDragon", 4} } } },
	{ STYLE_LIGHT_TANKS, { "ChinaNukeGeneral", { {"ChinaTankBattleMaster", 22}, {"ChinaTankGattling", 16}, {"ChinaInfantryHacker", 14},
		{"ChinaTankOverlord", 12}, {"ChinaVehicleInfernoCannon", 10}, {"ChinaJetMIG", 10}, {"ChinaTankDragon", 8}, {"ChinaInfantryTankHunter", 6} } } },

	{ STYLE_HEAVY_TANKS, { "ChinaTankGeneral", { {"ChinaTankEmperor", 40}, {"ChinaInfantryHacker", 14}, {"ChinaTankGattling", 10},
		{"ChinaInfantryTankHunter", 8}, {"ChinaVehicleHelix", 7}, {"ChinaTankDragon", 6}, {"ChinaTankECM", 5}, {"ChinaJetMIG", 5} } } },
	{ STYLE_MIGS, { "ChinaTankGeneral", { {"ChinaJetMIG", 36}, {"ChinaTankEmperor", 14}, {"ChinaInfantryHacker", 14}, {"ChinaTankGattling", 12},
		{"ChinaInfantryTankHunter", 11}, {"ChinaTankBattleMaster", 7} } } },
	{ STYLE_LIGHT_TANKS, { "ChinaTankGeneral", { {"ChinaTankGattling", 31}, {"ChinaInfantryHacker", 14}, {"ChinaTankBattleMaster", 14},
		{"ChinaJetMIG", 12}, {"ChinaTankEmperor", 11}, {"ChinaInfantryTankHunter", 9} } } },

	{ STYLE_NUKE_CANNONS, { "China", { {"ChinaTankOverlord", 22}, {"ChinaVehicleNukeLauncher", 16}, {"ChinaInfantryHacker", 13},
		{"ChinaTankGattling", 12}, {"ChinaTankBattleMaster", 10}, {"ChinaInfantryTankHunter", 9}, {"ChinaJetMIG", 8}, {"ChinaVehicleHelix", 4} } } },
	{ STYLE_INFERNOS, { "China", { {"ChinaTankOverlord", 22}, {"ChinaVehicleInfernoCannon", 18}, {"ChinaInfantryHacker", 13},
		{"ChinaTankGattling", 12}, {"ChinaTankBattleMaster", 10}, {"ChinaInfantryTankHunter", 9}, {"ChinaJetMIG", 8}, {"ChinaVehicleHelix", 4} } } },
	{ STYLE_NUKE_CANNONS, { "ChinaNukeGeneral", { {"ChinaTankOverlord", 21}, {"ChinaVehicleNukeLauncher", 18}, {"ChinaInfantryHacker", 13},
		{"ChinaJetMIG", 12}, {"ChinaTankGattling", 12}, {"ChinaTankBattleMaster", 10}, {"ChinaInfantryTankHunter", 8} } } },
	{ STYLE_INFERNOS, { "ChinaNukeGeneral", { {"ChinaTankOverlord", 21}, {"ChinaVehicleInfernoCannon", 18}, {"ChinaInfantryHacker", 13},
		{"ChinaJetMIG", 12}, {"ChinaTankGattling", 12}, {"ChinaTankBattleMaster", 10}, {"ChinaInfantryTankHunter", 8} } } },

	{ STYLE_OUTPOSTS, { "ChinaInfantryGeneral", { {"ChinaVehicleListeningOutpost", 46}, {"ChinaInfantryTankHunter", 12}, {"ChinaVehicleTroopCrawler", 10},
		{"ChinaVehicleInfernoCannon", 10}, {"ChinaInfantryHacker", 10}, {"ChinaInfantryMiniGunner", 5} } } },

	// The same for USA and GLA, for each general the armies that general wins with online.
	{ STYLE_HUMVEES, { "America", { {"AmericaVehicleHumvee", 48}, {"AmericaInfantryMissileDefender", 18}, {"AmericaTankAvenger", 8}, {"AmericaJetAurora", 8},
		{"AmericaVehicleComanche", 5} } } },
	{ STYLE_COMANCHES, { "America", { {"AmericaVehicleComanche", 46}, {"AmericaInfantryMissileDefender", 15}, {"AmericaVehicleHumvee", 14}, {"AmericaTankAvenger", 8},
		{"AmericaJetAurora", 8} } } },
	{ STYLE_AURORAS, { "America", { {"AmericaJetAurora", 44}, {"AmericaInfantryMissileDefender", 15}, {"AmericaVehicleHumvee", 14}, {"AmericaVehicleComanche", 10},
		{"AmericaTankAvenger", 7} } } },
	{ STYLE_TANKS, { "America", { {"AmericaTankPaladin", 20}, {"AmericaTankCrusader", 16}, {"AmericaVehicleComanche", 14}, {"AmericaTankAvenger", 12},
		{"AmericaVehicleTomahawk", 12}, {"AmericaVehicleHumvee", 10}, {"AmericaInfantryMissileDefender", 10} } } },
	{ STYLE_HUMVEES, { "AmericaAirForceGeneral", { {"AmericaVehicleHumvee", 48}, {"AmericaInfantryMissileDefender", 18}, {"AmericaJetRaptor", 8}, {"AmericaJetAurora", 8},
		{"AmericaVehicleComanche", 5}, {"AmericaTankAvenger", 4} } } },
	{ STYLE_COMANCHES, { "AmericaAirForceGeneral", { {"AmericaVehicleComanche", 54}, {"AmericaInfantryMissileDefender", 14}, {"AmericaJetRaptor", 12}, {"AmericaVehicleHumvee", 8},
		{"AmericaJetAurora", 5} } } },
	{ STYLE_AURORAS, { "AmericaAirForceGeneral", { {"AmericaJetAurora", 40}, {"AmericaVehicleComanche", 18}, {"AmericaInfantryMissileDefender", 15}, {"AmericaVehicleHumvee", 14},
		{"AmericaTankAvenger", 5} } } },
	{ STYLE_RAPTORS, { "AmericaAirForceGeneral", { {"AmericaJetRaptor", 36}, {"AmericaVehicleHumvee", 18}, {"AmericaVehicleComanche", 16}, {"AmericaInfantryMissileDefender", 15},
		{"AmericaInfantryRanger", 8}, {"AmericaJetAurora", 4} } } },
	{ STYLE_HUMVEES, { "AmericaLaserGeneral", { {"AmericaVehicleHumvee", 48}, {"AmericaInfantryMissileDefender", 18}, {"AmericaTankAvenger", 8}, {"AmericaJetAurora", 8},
		{"AmericaVehicleComanche", 5} } } },
	{ STYLE_TANKS, { "AmericaLaserGeneral", { {"AmericaTankCrusader", 36}, {"AmericaTankAvenger", 16}, {"AmericaVehicleHumvee", 14}, {"AmericaInfantryMissileDefender", 14},
		{"AmericaVehicleTomahawk", 8}, {"AmericaInfantryPathfinder", 5} } } },
	{ STYLE_HUMVEES, { "AmericaSuperWeaponGeneral", { {"AmericaVehicleHumvee", 48}, {"AmericaInfantryMissileDefender", 18}, {"AmericaTankAvenger", 8}, {"AmericaJetAurora", 8},
		{"AmericaVehicleComanche", 5} } } },
	{ STYLE_AURORAS, { "AmericaSuperWeaponGeneral", { {"AmericaJetAurora", 44}, {"AmericaInfantryMissileDefender", 15}, {"AmericaVehicleHumvee", 14}, {"AmericaVehicleComanche", 10},
		{"AmericaTankAvenger", 7} } } },
	{ STYLE_BUGGIES, { "GLA", { {"GLAVehicleRocketBuggy", 46}, {"GLAVehicleQuadCannon", 20}, {"GLAInfantryTunnelDefender", 17}, {"GLATankScorpion", 7},
		{"GLAVehicleScudLauncher", 5} } } },
	{ STYLE_QUADS, { "GLA", { {"GLAVehicleQuadCannon", 50}, {"GLAInfantryTunnelDefender", 17}, {"GLAVehicleRocketBuggy", 14}, {"GLATankScorpion", 9},
		{"GLAVehicleScudLauncher", 4} } } },
	{ STYLE_TANKS, { "GLA", { {"GLATankScorpion", 42}, {"GLAVehicleQuadCannon", 22}, {"GLAInfantryTunnelDefender", 16}, {"GLAVehicleRocketBuggy", 9},
		{"GLAVehicleScudLauncher", 4} } } },
	{ STYLE_SCUDS, { "GLA", { {"GLAVehicleScudLauncher", 30}, {"GLAVehicleQuadCannon", 30}, {"GLAInfantryTunnelDefender", 18}, {"GLATankScorpion", 12} } } },
	{ STYLE_BUGGIES, { "GLADemolitionGeneral", { {"GLAVehicleRocketBuggy", 46}, {"GLAVehicleQuadCannon", 20}, {"GLAInfantryTunnelDefender", 17}, {"GLATankScorpion", 7},
		{"GLAVehicleScudLauncher", 5} } } },
	{ STYLE_QUADS, { "GLADemolitionGeneral", { {"GLAVehicleQuadCannon", 50}, {"GLAInfantryTunnelDefender", 17}, {"GLAVehicleRocketBuggy", 14}, {"GLATankScorpion", 9},
		{"GLAVehicleScudLauncher", 4} } } },
	{ STYLE_TANKS, { "GLADemolitionGeneral", { {"GLATankScorpion", 42}, {"GLAVehicleQuadCannon", 22}, {"GLAInfantryTunnelDefender", 16}, {"GLAVehicleRocketBuggy", 9},
		{"GLAVehicleScudLauncher", 4} } } },
	{ STYLE_SCUDS, { "GLADemolitionGeneral", { {"GLAVehicleScudLauncher", 32}, {"GLAVehicleQuadCannon", 20}, {"GLAInfantryTunnelDefender", 18}, {"GLAVehicleCombatBike", 16},
		{"GLATankScorpion", 8} } } },
	{ STYLE_QUADS, { "GLAStealthGeneral", { {"GLAVehicleQuadCannon", 50}, {"GLAInfantryTunnelDefender", 17}, {"GLAVehicleRocketBuggy", 14} } } },
	{ STYLE_BUGGIES, { "GLAToxinGeneral", { {"GLAVehicleRocketBuggy", 46}, {"GLAVehicleQuadCannon", 20}, {"GLAInfantryTunnelDefender", 17}, {"GLATankScorpion", 7},
		{"GLAVehicleScudLauncher", 5} } } },
	{ STYLE_QUADS, { "GLAToxinGeneral", { {"GLAVehicleQuadCannon", 50}, {"GLAInfantryTunnelDefender", 17}, {"GLAVehicleRocketBuggy", 14}, {"GLATankScorpion", 9},
		{"GLAVehicleScudLauncher", 4} } } },
	{ STYLE_TANKS, { "GLAToxinGeneral", { {"GLATankScorpion", 42}, {"GLAVehicleQuadCannon", 22}, {"GLAInfantryTunnelDefender", 16}, {"GLAVehicleRocketBuggy", 9},
		{"GLAVehicleScudLauncher", 4} } } },
	{ STYLE_MARAUDERS, { "GLAToxinGeneral", { {"GLAVehicleQuadCannon", 28}, {"GLATankMarauder", 22}, {"GLAVehicleRocketBuggy", 14}, {"GLAInfantryTunnelDefender", 14},
		{"GLATankScorpion", 11}, {"GLAVehicleScudLauncher", 4} } } },
};

const GeneralShares *styleShares(const AsciiString &side, Int style)
{
	for (const StyleShares &shares : kArmyStyles)
		if (shares.style == style && side == shares.army.side)
			return &shares.army;
	return nullptr;
}

const GeneralShares *sharesFor(const AsciiString &side, Int style = STYLE_USUAL)
{
	if (const GeneralShares *shares = styleShares(side, style))
		return shares;
	for (const GeneralShares &general : playsLikeWinners() ? kOnlineArmy : kAllPlayersArmy)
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

// Every known enemy gun that shoots at aircraft, with its reach. 'lasers': without those whose missiles a King Raptor shoots down.
void gatherAirGuns(const Player *player, AirGuns *guns, Bool lasers = FALSE)
{
	const Int me = player->getPlayerIndex();
	for (Object *o = TheGameLogic->getFirstObject(); o && guns->count < MAX_AIR_GUNS; o = o->getNextObject())
	{
		if (o->isEffectivelyDead() || o->isContained() || o->isKindOf(KINDOF_AIRCRAFT) || !o->isKindOf(KINDOF_CAN_ATTACK) ||
		    player->getRelationship(o->getTeam()) != ENEMIES || !maverickTemplateCanAttackAir(o->getTemplate()) ||
		    !maverickKnowsAbout(o, me) || (lasers && maverickTemplateMissileAA(o->getTemplate())))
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

// Known defenses of a player that need power.
Int poweredDefenses(const Player *owner, Int me)
{
	Int count = 0;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		count += o->getControllingPlayer() == owner && !o->isEffectivelyDead() && o->isKindOf(KINDOF_FS_BASE_DEFENSE) &&
		    o->isKindOf(KINDOF_POWERED) && maverickKnowsAbout(o, me);
	return count;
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

// The buildings of the online schedule that are due (late by 'late' frames, or due within 'early' frames) and not yet
// laid out: bit i for the schedule's entry i.
UnsignedInt AIPlayer::onlineBuildingsDue(UnsignedInt late, UnsignedInt early) const
{
	if (!TheGameLogic->followsAIRules(AI_RULES_ONLINE_BUILD_ORDER) || !isMaverickAI() || isRushAI() ||
	    m_wingRole == WingPocket || TheGameLogic->isInSinglePlayerGame() || TheGameLogic->isNoRushEconomyPhase())
		return 0;
	DueBuilding schedule[8];
	const Int count = onlineSchedule(m_player->getSide(), schedule);
	const UnsignedInt now = TheGameLogic->getFrame();
	UnsignedInt due = 0;
	for (Int i = 0; i < count; ++i)
		if (now + early >= UnsignedInt(schedule[i].tenths) * 6u * LOGICFRAMES_PER_SECOND + late)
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

// GeneralsX @feature ClaudeCode 24/12/2026 Janis: without bonus money the AI had its Strategy Center, Palace or
// Propaganda Center by minute 7 in a quarter of the games at best (GLA never), the winners online in three of four, at
// minute 4-5: they hold its price. The earliest building of the schedule that is due, not standing and that a builder
// of ours can put down now, so its price is kept back; null if none, or under older rules.
const ThingTemplate *AIPlayer::winnersBuildingDue()
{
	// The opening (Barracks, supplies, the War Factory) is left as it is.
	if (!TheGameLogic->followsAIRules(AI_RULES_INCOME_LIKE_WINNERS) || TheGameLogic->getFrame() < 120u * LOGICFRAMES_PER_SECOND)
		return nullptr;
	if (isRushAI())
		return rushTechBuildingDue();
	// Older rules only against computers, as the money kept for income.
	if (TheGameLogic->followsAIRules(AI_RULES_DEFENSE_VS_AI) && !TheGameLogic->followsAIRules(AI_RULES_DEFENSE_VS_PEOPLE) && !facesOnlyComputers())
		return nullptr;
	// The schedule's minutes are when the online players' buildings stood: saving and building take a minute and a half.
	const UnsignedInt due = onlineBuildingsDue(0, 90u * LOGICFRAMES_PER_SECOND);
	if (!due)
		return nullptr;
	Object *builder = findDozer(&m_baseCenter);
	const CommandSet *set = builder ? TheControlBar->findCommandSet(builder->getCommandSetString()) : nullptr;
	if (!set)
		return nullptr;
	DueBuilding schedule[8];
	const Int count = onlineSchedule(m_player->getSide(), schedule);
	const ThingTemplate *first = nullptr;
	Int firstTenths = 0;
	for (Int i = 0; i < count; ++i)
	{
		if (!(due & (1u << i)) || (first && schedule[i].tenths >= firstTenths))
			continue;
		for (Int b = 0; b < MAX_COMMANDS_PER_SET; ++b)
		{
			const CommandButton *button = set->getCommandButton(b);
			const ThingTemplate *structure = button ? button->getThingTemplate() : nullptr;
			if (structure && button->getCommandType() == GUI_COMMAND_DOZER_CONSTRUCT &&
			    endsWith(structure->getName(), schedule[i].suffix) && m_player->canBuild(structure) &&
			    std::find(m_winnersGivenUp.begin(), m_winnersGivenUp.end(), structure) == m_winnersGivenUp.end())
			{
				first = structure;
				firstTenths = schedule[i].tenths;
				break;
			}
		}
	}
	return first;
}

// When the Command Center is destroyed, the Rush AI rebuilds it before it runs out of builders.
Bool AIPlayer::needsCommandCenterForBuilders() const
{
	return TheGameLogic->followsAIRules(AI_RULES_RUSH_INCOME) && isRushAI() && !m_player->getSide().startsWith("GLA") &&
	    TheGameLogic->getFrame() >= 150u * LOGICFRAMES_PER_SECOND &&
	    m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_COMMANDCENTER), KINDOFMASK_NONE) == 0 &&
	    m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_DOZER), KINDOFMASK_NONE) < 2;
}

// The Rush AI's tech building, while none stands and a builder can put it down.
const ThingTemplate *AIPlayer::rushTechBuildingDue()
{
	if (!TheGameLogic->followsAIRules(AI_RULES_RUSH_TECH_BUILDING) || !isRushAI() || TheGameLogic->isInSinglePlayerGame())
		return nullptr;
	const Bool needsCenter = needsCommandCenterForBuilders();
	if (TheGameLogic->getFrame() < 240u * LOGICFRAMES_PER_SECOND && !needsCenter)
		return nullptr;
	const AsciiString &side = m_player->getSide();
	// See AI_RULES_RUSH_STRATEGY_CENTER.
	UnsignedInt since = 405;
	if (side.startsWith("America") && TheGameLogic->followsAIRules(AI_RULES_RUSH_STRATEGY_CENTER))
	{
		Int humvees = 0;
		for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
			if (o->getControllingPlayer() == m_player && !o->isEffectivelyDead() && strstr(o->getTemplate()->getName().str(), "VehicleHumvee"))
				++humvees;
		since = humvees >= 3 && m_claimHold <= 0 ? 240 : 330;
	}
	if (TheGameLogic->getFrame() < since * LOGICFRAMES_PER_SECOND && !rushIsOver() && !needsCenter)
		return nullptr;
	const char *suffix = needsCenter ? "CommandCenter" : side.startsWith("America") ? "StrategyCenter" : side.startsWith("China") ? "PropagandaCenter" :
	    side.startsWith("GLA") ? "Palace" : nullptr;
	if (!suffix)
		return nullptr;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		if (o->getControllingPlayer() == m_player && !o->isEffectivelyDead() && o->isKindOf(KINDOF_STRUCTURE) &&
		    endsWith(o->getTemplate()->getName(), suffix))
			return nullptr;
	Object *builder = findDozer(&m_baseCenter);
	const CommandSet *set = builder ? TheControlBar->findCommandSet(builder->getCommandSetString()) : nullptr;
	for (Int b = 0; set && b < MAX_COMMANDS_PER_SET; ++b)
	{
		const CommandButton *button = set->getCommandButton(b);
		const ThingTemplate *structure = button ? button->getThingTemplate() : nullptr;
		if (structure && button->getCommandType() == GUI_COMMAND_DOZER_CONSTRUCT && endsWith(structure->getName(), suffix) &&
		    m_player->canBuild(structure) &&
		    std::find(m_winnersGivenUp.begin(), m_winnersGivenUp.end(), structure) == m_winnersGivenUp.end())
			return structure;
	}
	return nullptr;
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
	// GeneralsX @feature ClaudeCode 24/12/2026 With money kept back for a scheduled building, its price is enough: the
	// AI held $1-2k for a $1000 Fire Base for 16 minutes, never the $2500 this asked for.
	const UnsignedInt enough = m_winnersHeldBuilding ? min(2500u, UnsignedInt(m_winnersHeldBuilding->calcCostToBuild(m_player))) : 2500u;
	if ((!late && !m_winnersHeldBuilding) || cash < enough || now < m_onlineLayoutFrame + minute)
		return;
	// The one saved for goes down as soon as its price is in hand: with $8k in the bank a GLA AI still had no Palace
	// a minute after it was due, as the build list did not bring it.
	if (m_winnersHeldBuilding)
	{
		Object *builder = findDozer(&m_baseCenter);
		if (builder && TheBuildAssistant->canMakeUnit(builder, m_winnersHeldBuilding) == CANMAKE_OK)
		{
			Int givenUp = 0;
			for (BuildListInfo *info = m_player->getBuildList(); info; info = info->getNext())
				if (info->isPriorityBuild() && info->getObjectID() == INVALID_ID && info->isBuildable() &&
				    info->getTemplateName() == m_winnersHeldBuilding->getName())
				{
					info->setNumRebuilds(0);
					++givenUp;
				}
			buildSpecificBuildingNearPosition(m_winnersHeldBuilding->getName(), &m_baseCenter);
			m_buildDelay = 0;
			m_onlineLayoutFrame = now;
			if (TheGlobalData->m_aiTrace)
				printf("GX_ONLINE_LAYOUT %u %d %s %u %d\n", now, m_player->getPlayerIndex(), m_winnersHeldBuilding->getName().str(), cash, givenUp);
			return;
		}
		if (!late)
			return;
	}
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
	// Against computers the winners' first defense stood at minute 2.
	if (keepsDefenseShare() && TheGameLogic->getFrame() >= 120u * LOGICFRAMES_PER_SECOND)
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

// Our living units of a type, riders included, and those of it in our production queues.
static Int ownedAndQueued(const Player *player, const ThingTemplate *unit)
{
	Int count = 0;
	for (Object *o = TheGameLogic->getFirstObject(); unit && o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != player || o->isEffectivelyDead())
			continue;
		if (o->getTemplate()->isEquivalentTo(unit))
			++count;
		if (const ProductionUpdateInterface *production = o->getProductionUpdateInterface())
			count += production->countUnitTypeInQueue(unit);
	}
	return count;
}

// From AI_RULES_AIR_INFANTRY_MIX, a unit of the Air Force or Infantry general that the winners bought much less of
// than we would; instead, if given, receives the end of the name of the unit to train in its place.
Bool AIPlayer::overArmyMix(const ThingTemplate *unit, const char **instead) const
{
	if (instead)
		*instead = nullptr;
	if (!unit || !TheGameLogic->followsAIRules(AI_RULES_AIR_INFANTRY_MIX) || !(isMaverickAI() || isRushAI()) ||
	    TheGameLogic->isInSinglePlayerGame())
		return FALSE;
	const AsciiString &side = m_player->getSide();
	const char *name = unit->getName().str();
	const UnsignedInt now = TheGameLogic->getFrame();
	if (side == "AmericaAirForceGeneral")
	{
		if (strstr(name, "JetStealthFighter"))
		{
			if (instead)
				*instead = "VehicleComanche";
			return now < 600u * LOGICFRAMES_PER_SECOND || ownedAndQueued(m_player, unit) >= 2;
		}
		if (!strstr(name, "JetRaptor") || armyStyle() == STYLE_RAPTORS)
			return FALSE;
		// A 1v1 against China or GLA: anti-air guns and few aircraft to hunt.
		Int enemies = 0;
		for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
		{
			Player *other = ThePlayerList->getNthPlayer(i);
			if (other == m_player || !other->isPlayableSide() || !other->isPlayerActive() || !other->hasAnyObjects())
				continue;
			const Relationship r = m_player->getRelationship(other->getDefaultTeam());
			if (r == ALLIES || (r == ENEMIES && other->getSide().startsWith("America")))
				return FALSE;
			enemies += r == ENEMIES;
		}
		if (instead)
			*instead = "VehicleComanche";
		return enemies == 1 && ownedAndQueued(m_player, unit) >= 2;
	}
	if (side == "ChinaInfantryGeneral" && strstr(name, "InfantryMiniGunner"))
	{
		AsciiString hunter = unit->getName();
		hunter.truncateBy(Int(strlen("MiniGunner")));
		hunter.concat("TankHunter");
		const Int hunters = ownedAndQueued(m_player, TheThingFactory->findTemplate(hunter));
		if (instead)
			*instead = "VehicleListeningOutpost";
		return ownedAndQueued(m_player, unit) >= 2 + hunters / 2;
	}
	return FALSE;
}

Bool AIPlayer::playsOnlineArmy() const
{
	return TheGameLogic->followsAIRules(AI_RULES_ONLINE_ARMY) && isMaverickAI() && !isRushAI() &&
	    !TheGameLogic->isInSinglePlayerGame() && sharesFor(m_player->getSide()) != nullptr;
}

Bool AIPlayer::facesHuman() const
{
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		const Player *p = ThePlayerList->getNthPlayer(i);
		if (p && p != m_player && p->isPlayableSide() && p->getPlayerType() == PLAYER_HUMAN && m_player->getRelationship(p->getDefaultTeam()) == ENEMIES)
			return TRUE;
	}
	return FALSE;
}

// The same for the whole match and on every player's computer.
Int AIPlayer::drawForMatch(UnsignedInt topic, Int choices) const
{
	const UnsignedInt mix = (GetGameLogicRandomSeed() ^ topic ^ (0x7F4A7C15u * UnsignedInt(m_player->getPlayerIndex() + 1))) * 2654435761u;
	return Int((mix >> 16) % UnsignedInt(choices));
}

// Drawn once for the whole match. No MiGs, Comanches or Raptors against GLA, which shoots them down.
Int AIPlayer::armyStyle() const
{
	if (!TheGameLogic->followsAIRules(m_player->getSide().startsWith("China") ? AI_RULES_ARMY_STYLES : AI_RULES_USA_GLA_STYLES) || !playsOnlineArmy())
		return STYLE_USUAL;
	if (TheGlobalData->m_aiTrace && !TheNetwork)
	{
		static const char *forced = getenv("GX_QA_ARMY_STYLE");
		if (forced)
			return atoi(forced);
	}
	// No other army of the Infantry General came close to its Outposts in tests.
	if (m_player->getSide() == "ChinaInfantryGeneral")
		return TheGameLogic->followsAIRules(AI_RULES_INFANTRY_OUTPOSTS) ? STYLE_OUTPOSTS : STYLE_USUAL;
	if (!facesHuman())
		return STYLE_USUAL;
	Bool vsGLA = FALSE, vsLaser = FALSE;
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		const Player *p = ThePlayerList->getNthPlayer(i);
		if (!p || p == m_player || !p->isPlayableSide() || m_player->getRelationship(p->getDefaultTeam()) != ENEMIES)
			continue;
		vsGLA = vsGLA || p->getSide().startsWith("GLA");
		vsLaser = vsLaser || p->getSide() == "AmericaLaserGeneral";
	}
	Int choices[STYLE_COUNT] = { STYLE_USUAL };
	Int count = 1;
	// The Air Force's Raptors only shoot down missiles, not the Laser General's beams: Auroras there.
	const Bool airForce = m_player->getSide() == "AmericaAirForceGeneral";
	for (Int style = STYLE_USUAL + 1; style < STYLE_COUNT; ++style)
	{
		const Bool shotDown = vsGLA && (style == STYLE_MIGS || style == STYLE_COMANCHES || style == STYLE_RAPTORS);
		const Bool wrongJets = airForce && ((style == STYLE_RAPTORS && vsLaser) || (style == STYLE_AURORAS && !vsLaser));
		if (!shotDown && !wrongJets && styleShares(m_player->getSide(), style))
			choices[count++] = style;
	}
	return choices[drawForMatch(0, count)];
}

// The style's main vehicles and aircraft, which cheaper ones would crowd out.
Bool AIPlayer::isStyleMainUnit(const ThingTemplate *unit) const
{
	const GeneralShares *army = styleShares(m_player->getSide(), armyStyle());
	const UnitShare *share = army && !unit->isKindOf(KINDOF_INFANTRY) ? shareOf(army, unit->getName()) : nullptr;
	return share && share->percent >= 14;
}

Bool AIPlayer::wantsStyleUpgrade(const UpgradeTemplate *upgrade) const
{
	static const struct { Int style; const char *upgrade; } kStyleUpgrades[] = { { STYLE_INFERNOS, "ChinaBlackNapalm" },
		{ STYLE_COMANCHES, "ComancheRocketPods" }, { STYLE_COMANCHES, "StealthComanche" }, { STYLE_RAPTORS, "AmericaLaserMissiles" },
		{ STYLE_BUGGIES, "GLABuggyAmmo" } };
	const Int style = armyStyle();
	for (const auto &wanted : kStyleUpgrades)
		if (wanted.style == style && strstr(upgrade->getUpgradeName().str(), wanted.upgrade))
			return TRUE;
	return FALSE;
}

// The general's power that unlocks the style's main unit, or null.
const char *AIPlayer::styleScience() const
{
	static const char *const kUnlocks[][2] = { { "ChinaVehicleNukeLauncher", "SCIENCE_NukeLauncher" },
		{ "GLAVehicleScudLauncher", "SCIENCE_ScudLauncher" }, { "GLATankMarauder", "SCIENCE_MarauderTank" } };
	const GeneralShares *army = styleShares(m_player->getSide(), armyStyle());
	for (const auto &unlock : kUnlocks)
	{
		const UnitShare *share = shareOf(army, unlock[0]);
		if (share && share->percent >= 14)
			return unlock[1];
	}
	return nullptr;
}

// A Marauder grows a second gun with its first two salvage crates.
Bool AIPlayer::needsSalvageForGun(const Object *unit) const
{
	return armyStyle() == STYLE_MARAUDERS && endsWith(unit->getTemplate()->getName(), "GLATankMarauder") &&
	    !unit->testWeaponSetFlag(WEAPONSET_CRATEUPGRADE_TWO);
}

// Builds what the style's units need, then trains the main unit furthest below its share.
void AIPlayer::followArmyStyle()
{
	if (!TheGameLogic->followsAIRules(AI_RULES_ARMY_STYLES) || !playsOnlineArmy() ||
	    (TheGameLogic->getFrame() + 5 * m_player->getPlayerIndex()) % LOGICFRAMES_PER_SECOND != 0)
		return;
	m_styleHold = 0;
	m_styleHeldKind = KINDOF_INVALID;
	m_styleMainUnit = nullptr;
	const Int style = armyStyle();
	if (!styleShares(m_player->getSide(), style))
		return;
	// Under attack USA and GLA still train the style's units, but save for nothing.
	const Bool attacked = armedValueNear(m_baseCenter, max(300.0f, 1.5f * m_baseRadius), FALSE) > 0;
	if (attacked && m_player->getSide().startsWith("China"))
		return;
	const UnsignedInt minute = TheGameLogic->getFrame() / (60u * LOGICFRAMES_PER_SECOND);
	const auto owns = [this](KindOfType kind) { return m_player->countObjects(MAKE_KINDOF_MASK(kind), KINDOFMASK_NONE); };
	// Online the Air Force has its Airfield before the War Factory.
	const Bool airfieldFirst = m_player->getSide() == "AmericaAirForceGeneral" && (style == STYLE_COMANCHES || style == STYLE_RAPTORS) &&
	    minute >= 1 && owns(KINDOF_FS_AIRFIELD) == 0;
	if (!airfieldFirst && (owns(KINDOF_FS_WARFACTORY) == 0 || minute < 3))
		return;
	const Int airfields = style == STYLE_MIGS || style == STYLE_AURORAS || style == STYLE_RAPTORS ? (minute < 6 ? 1 : 2) : (style == STYLE_COMANCHES ? 1 : 0);
	const Bool needsCenter = style == STYLE_NUKE_CANNONS || style == STYLE_AURORAS || style == STYLE_BUGGIES || style == STYLE_SCUDS;
	const Int centers = needsCenter && minute >= 5 ? 1 : 0;
	const struct { KindOfType kind; Int goal; Int price; } buildings[3] = {
		{ KINDOF_FS_AIRFIELD, airfields, 1000 },
		{ KINDOF_FS_ADVANCED_TECH, centers, m_player->getSide().startsWith("China") ? 2000 : 2500 },
		{ KINDOF_FS_BLACK_MARKET, style == STYLE_BUGGIES && minute >= 8 ? 1 : 0, 2500 },
	};
	for (Int i = 0; i < 3 && !attacked; ++i)
	{
		if (owns(buildings[i].kind) >= buildings[i].goal)
		{
			m_styleSavedSeconds[i] = 0;
			continue;
		}
		queueRushStructure(buildings[i].kind, buildings[i].goal);
		// Two minutes at most, should no site let it be built.
		if (++m_styleSavedSeconds[i] <= 120)
		{
			m_styleHold = buildings[i].price;
			if (TheGameLogic->followsAIRules(AI_RULES_STYLE_BUILDS_AT_PRICE))
				m_styleHeldKind = buildings[i].kind;
			return;
		}
	}
	const ThingTemplate *lead = nullptr;
	Real gap = 4.0f;
	Bool idle = FALSE;
	const Bool keepsFactory = !m_player->getSide().startsWith("China");
	for (Object *factory = TheGameLogic->getFirstObject(); factory; factory = factory->getNextObject())
	{
		const ProductionUpdateInterface *production = factory->getProductionUpdateInterface();
		if (factory->getControllingPlayer() != m_player || !production || !wingFinished(factory) || factory->isDisabled() ||
		    !(factory->isKindOf(KINDOF_FS_WARFACTORY) || factory->isKindOf(KINDOF_FS_AIRFIELD)) || (!keepsFactory && production->getProductionCount() > 0))
			continue;
		const CommandSet *set = TheControlBar->findCommandSet(factory->getCommandSetString());
		for (Int i = 0; set && i < MAX_COMMANDS_PER_SET; ++i)
		{
			const CommandButton *button = set->getCommandButton(i);
			const ThingTemplate *unit = button && button->getCommandType() == GUI_COMMAND_UNIT_BUILD ? button->getThingTemplate() : nullptr;
			if (!unit || !isStyleMainUnit(unit) || unwantedUnit(unit) || onlineArmyGap(unit) < gap)
				continue;
			if (unit == lead)
			{
				idle = idle || production->getProductionCount() == 0;
				continue;
			}
			if (onlineArmyGap(unit) <= gap)
				continue;
			const CanMakeType can = TheBuildAssistant->canMakeUnit(factory, unit);
			if (can != CANMAKE_OK && can != CANMAKE_NO_MONEY)
				continue;
			lead = unit;
			gap = onlineArmyGap(unit);
			idle = production->getProductionCount() == 0;
		}
	}
	if (!lead)
		return;
	const Int price = lead->calcCostToBuild(m_player);
	// Other units would take every free slot of a busy factory.
	if (keepsFactory && gap > 10.0f && (!attacked || spendableCash() >= UnsignedInt(price)))
		m_styleMainUnit = lead;
	if (!idle)
		return;
	if (spendableCash() >= UnsignedInt(price) && queueMaverickDefaultTeamUnit(lead, FALSE))
	{
		if (TheGlobalData->m_aiTrace)
			printf("GX_STYLE_UNIT %u %d %d %s %.0f\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), style, lead->getName().str(), gap);
		return;
	}
	if (!attacked && !(isHeavyTank(lead) && heavyTankCanWait()))
		m_styleHold = price;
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
	const UnitShare *share = shareOf(sharesFor(m_player->getSide(), armyStyle()), unit->getName());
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
	const GeneralShares *general = sharesFor(m_player->getSide(), armyStyle());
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

// The turn a jet takes on its way home when the straight way leads past clearly more air defenses.
Bool AIPlayer::turnOnWayHome(const Object *jet, const Coord3D &home, Coord3D *turn) const
{
	if (!TheGameLogic->followsAIRules(AI_RULES_SAFE_FLIGHT_HOME) || !isMaverickAI() || TheGameLogic->isInSinglePlayerGame())
		return FALSE;
	AirGuns guns;
	gatherAirGuns(m_player, &guns, wingLaserRange(jet->getTemplate()) > 0.0f);
	const Coord3D &at = *jet->getPosition();
	if (gunsAt(guns, at.x, at.y) > 0.0f)
		return FALSE;	// out of the fire first, the way it came: a turn would keep it there
	Bool turned = FALSE;
	airWay(guns, at, home, 0.0f, turn, &turned);
	if (turned && TheGlobalData->m_aiTrace)
		printf("GX_WAY_HOME %u %d %d %.0f %.0f\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), int(jet->getID()), turn->x, turn->y);
	return turned;
}

Bool AIPlayer::inAirStrike(ObjectID id) const
{
	for (const AirStrike &strike : m_airStrikes)
		if (strike.target != INVALID_ID)
			for (ObjectID unit : strike.unit)
				if (unit == id)
					return TRUE;
	return FALSE;
}

// Bombs all air defenses that cover one spot at once. TRUE when the Auroras left; waiting ones are taken out of 'ready'.
Bool AIPlayer::strikeAirDefenses(Object **ready, Int *readyCount)
{
	const Int me = m_player->getPlayerIndex();
	const UnsignedInt now = TheGameLogic->getFrame();
	Object *flight[8];
	Int size = 0;
	for (Int i = 0; i < *readyCount && size < 8; ++i)
		if (strstr(ready[i]->getTemplate()->getName().str(), "JetAurora"))
			flight[size++] = ready[i];
	if (!size)
		return FALSE;
	Int owned = 0, otherAircraft = 0;
	std::vector<Object *> guns;
	std::vector<ObjectID> underway;	// what our Auroras already fly at
	const Bool stingerSites = TheGameLogic->followsAIRules(AI_RULES_STRIKE_STINGER_SITES);
	const Bool allDefenses = TheGameLogic->followsAIRules(AI_RULES_STRIKE_ALL_DEFENSES);
	const auto onlyShootsGround = [](const Object *o) { return !isStingerSite(o) && !maverickTemplateCanAttackAir(o->getTemplate()); };
	std::vector<Coord3D> ground;	// where our side's ground forces are
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->isEffectivelyDead() || o->isContained())
			continue;
		if (stingerSites && o->isKindOf(KINDOF_CAN_ATTACK) && (o->isKindOf(KINDOF_VEHICLE) || o->isKindOf(KINDOF_INFANTRY)) &&
		    !o->isKindOf(KINDOF_AIRCRAFT) && (o->getControllingPlayer() == m_player || m_player->getRelationship(o->getTeam()) == ALLIES))
			ground.push_back(*o->getPosition());
		if (o->getControllingPlayer() == m_player)
		{
			const char *name = o->getTemplate()->getName().str();
			const Bool aurora = strstr(name, "JetAurora") != nullptr;
			owned += aurora && healthOf(o) >= 0.7f && o->getTeam() == m_player->getDefaultTeam();
			otherAircraft += strstr(name, "JetRaptor") || strstr(name, "VehicleComanche");
			const Object *target = aurora && o->getAI() ? o->getAI()->getGoalObject() : nullptr;
			if (target)
				underway.push_back(target->getID());
		}
		else if ((o->isKindOf(KINDOF_STRUCTURE) || (o->isKindOf(KINDOF_VEHICLE) && !(o->getAI() && o->getAI()->isMoving()))) &&
		         !o->isKindOf(KINDOF_AIRCRAFT) && !o->isDisabled() && wingFinished(o) && m_player->getRelationship(o->getTeam()) == ENEMIES &&
		         ((o->isKindOf(KINDOF_CAN_ATTACK) && maverickTemplateCanAttackAir(o->getTemplate())) || (stingerSites && isStingerSite(o)) || (allDefenses && isMannedDefense(o, m_player))) &&
		         maverickKnowsAbout(o, me) && !TheGameLogic->isNoRushProtected(o, m_player))
			guns.push_back(o);
	}
	if ((otherAircraft < 2 && ground.empty()) || guns.empty())
	{
		m_auroraWaitFrame = 0;
		return FALSE;
	}

	const Bool fuelBomb = flight[0]->getTemplate()->getName().startsWith("SupW_");
	std::vector<Real> range;
	for (const Object *gun : guns)
		range.push_back(onlyShootsGround(gun) ? 0.0f : isStingerSite(gun) ? stingerSiteRange(gun) : maverickTemplateMaxWeaponRange(gun->getTemplate()));
	std::vector<Int> bombs;
	for (Object *gun : guns)
	{
		const Int needed = fuelBomb ? 1 : wingJetsFor(flight[0], gun, 1, 1.0f);
		bombs.push_back(max(0, needed - Int(std::count(underway.begin(), underway.end(), gun->getID()))));
	}
	size_t best = guns.size();
	Int bestNeeded = 0;
	Real bestScore = 0.0f;
	for (size_t g = 0; g < guns.size(); ++g)
	{
		if (!guns[g]->isKindOf(KINDOF_STRUCTURE) || bombs[g] == 0)
			continue;
		if ((otherAircraft < 2 || onlyShootsGround(guns[g])) && std::count_if(ground.begin(), ground.end(), [&](const Coord3D &at) { return wingDist(at, *guns[g]->getPosition()) < sqr(600.0f); }) < 3)
			continue;
		Int bombsNeeded = 0;
		Real worth = 0.0f;
		for (size_t n = 0; n < guns.size(); ++n)
			if (n == g || wingDist(*guns[n]->getPosition(), *guns[g]->getPosition()) < sqr(range[n]))
			{
				bombsNeeded += bombs[n];
				worth += bombs[n] ? costOf(guns[n]) : 0.0f;
			}
		if (bombsNeeded > min(owned, 8))
			continue;
		const Real score = worth / bombsNeeded / (1.0f + sqrtf(wingDist(*guns[g]->getPosition(), m_baseCenter)) / 4000.0f);
		if (score > bestScore)
		{
			best = g;
			bestNeeded = bombsNeeded;
			bestScore = score;
		}
	}
	if (best == guns.size())
	{
		m_auroraWaitFrame = 0;
		return FALSE;
	}
	if (size < bestNeeded)
	{
		// The others are still reloading: wait for them, half a minute at most, then bomb buildings instead.
		if (m_auroraWaitFrame == 0 || now > m_auroraWaitFrame + 90u * LOGICFRAMES_PER_SECOND)
			m_auroraWaitFrame = now;
		if (now < m_auroraWaitFrame + 30u * LOGICFRAMES_PER_SECOND)
		{
			Int kept = 0;
			for (Int i = 0; i < *readyCount; ++i)
				if (!strstr(ready[i]->getTemplate()->getName().str(), "JetAurora"))
					ready[kept++] = ready[i];
			*readyCount = kept;
		}
		return FALSE;
	}
	m_auroraWaitFrame = 0;
	Int next = 0;
	for (size_t n = 0; n < guns.size(); ++n)
		if (n == best || wingDist(*guns[n]->getPosition(), *guns[best]->getPosition()) < sqr(range[n]))
			for (Int b = 0; b < bombs[n] && next < size; ++b)
				flight[next++]->getAI()->aiAttackObject(guns[n], NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
	if (TheGlobalData->m_aiTrace)
		printf("GX_AURORA_GROUP %u %d %d %s %.0f\n", now, me, next, guns[best]->getTemplate()->getName().str(), bestScore);
	return TRUE;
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
	const Bool auroraGroups = TheGameLogic->followsAIRules(AI_RULES_AURORA_GROUP_STRIKES);
	if (auroraGroups && strikeAirDefenses(ready, &readyCount))
		return;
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
				// Without power its Patriots stop firing, and one bomb destroys a USA power plant.
				if (auroraGroups && structure && e->isKindOf(KINDOF_FS_POWER) && poweredDefenses(e->getControllingPlayer(), me) >= 2)
					worth *= 3.0f;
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
			// Every shot misses an Aurora on its attack run, but not on a flight to a turn.
			const Real exposure = auroraGroups && kind == STRIKE_BUILDINGS ? dwell * gunsAt(guns, candidates[i]->getPosition()->x, candidates[i]->getPosition()->y) :
			    airWay(guns, from, *candidates[i]->getPosition(), dwell, &turn, &turned);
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
