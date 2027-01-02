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

// AIPlayerArmyShares.cpp //////////////////////////////////////////////////////////////////////////
// What each general spends its army money on online.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "AIArmyShares.h"
#include "MaverickAI.h"

namespace
{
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

	// Armies of the winners of 2409 online games, by the unit that took most of their money after minute 5.
	{ STYLE_BUSES, { "GLA", { {"GLAInfantryTunnelDefender", 40}, {"GLAVehicleBattleBus", 20}, {"GLAVehicleQuadCannon", 17}, {"GLAVehicleRocketBuggy", 8},
		{"GLATankScorpion", 4}, {"GLAVehicleScudLauncher", 3} } } },
	{ STYLE_BUSES, { "GLADemolitionGeneral", { {"GLAInfantryTunnelDefender", 35}, {"GLAVehicleBattleBus", 21}, {"GLAVehicleQuadCannon", 16}, {"GLAVehicleRocketBuggy", 11},
		{"GLATankScorpion", 5}, {"GLAVehicleCombatBike", 3} } } },
	{ STYLE_BUSES, { "GLAStealthGeneral", { {"GLAInfantryTunnelDefender", 41}, {"GLAVehicleBattleBus", 20}, {"GLAVehicleQuadCannon", 18}, {"GLAVehicleRocketBuggy", 9} } } },
	{ STYLE_BUSES, { "GLAToxinGeneral", { {"GLAInfantryTunnelDefender", 40}, {"GLAVehicleBattleBus", 22}, {"GLAVehicleQuadCannon", 13}, {"GLAVehicleRocketBuggy", 9},
		{"GLATankScorpion", 4} } } },
	{ STYLE_HELIXES, { "ChinaInfantryGeneral", { {"ChinaInfantryTankHunter", 38}, {"ChinaVehicleHelix", 18}, {"ChinaInfantryHacker", 11}, {"ChinaVehicleListeningOutpost", 10},
		{"ChinaInfantryMiniGunner", 10}, {"ChinaVehicleTroopCrawler", 4} } } },
	{ STYLE_HELIXES, { "China", { {"ChinaVehicleHelix", 36}, {"ChinaInfantryTankHunter", 22}, {"ChinaInfantryHacker", 14}, {"ChinaTankGattling", 8},
		{"ChinaTankOverlord", 5}, {"ChinaJetMIG", 3} } } },
};

// The winners' shares in minutes 0-5, 5-15 and after 15 (three rows a general), of 1.5% and more (analysis/phase_tables.py).
const GeneralShares kWinnersByMinute[] =
{
	{ "America", { {"AmericaVehicleHumvee", 32}, {"AmericaInfantryMissileDefender", 28}, {"AmericaTankAvenger", 9},
		{"AmericaTankPaladin", 7}, {"AmericaVehicleComanche", 7}, {"AmericaInfantryRanger", 5}, {"AmericaJetAurora", 4},
		{"AmericaTankCrusader", 2} } },
	{ "America", { {"AmericaVehicleHumvee", 23}, {"AmericaJetAurora", 16}, {"AmericaInfantryMissileDefender", 14},
		{"AmericaTankAvenger", 11}, {"AmericaTankPaladin", 9}, {"AmericaVehicleComanche", 8}, {"AmericaVehicleTomahawk", 6},
		{"AmericaTankCrusader", 5} } },
	{ "America", { {"AmericaVehicleComanche", 19}, {"AmericaJetAurora", 18}, {"AmericaVehicleHumvee", 14},
		{"AmericaTankAvenger", 12}, {"AmericaTankPaladin", 11}, {"AmericaInfantryMissileDefender", 8},
		{"AmericaVehicleTomahawk", 6}, {"AmericaTankCrusader", 5}, {"AmericaInfantryPathfinder", 2} } },
	{ "AmericaAirForceGeneral", { {"AmericaInfantryMissileDefender", 27}, {"AmericaVehicleComanche", 22},
		{"AmericaVehicleHumvee", 21}, {"AmericaJetRaptor", 16}, {"AmericaInfantryRanger", 6}, {"AmericaTankAvenger", 3},
		{"AmericaJetAurora", 2} } },
	{ "AmericaAirForceGeneral", { {"AmericaVehicleComanche", 27}, {"AmericaVehicleHumvee", 19},
		{"AmericaInfantryMissileDefender", 17}, {"AmericaJetAurora", 12}, {"AmericaTankAvenger", 9},
		{"AmericaJetRaptor", 7}, {"AmericaVehicleTomahawk", 4} } },
	{ "AmericaAirForceGeneral", { {"AmericaVehicleComanche", 32}, {"AmericaJetAurora", 19}, {"AmericaVehicleTomahawk", 13},
		{"AmericaVehicleHumvee", 12}, {"AmericaTankAvenger", 10}, {"AmericaInfantryMissileDefender", 8},
		{"AmericaJetRaptor", 2}, {"AmericaInfantryPathfinder", 2} } },
	{ "AmericaLaserGeneral", { {"AmericaVehicleHumvee", 34}, {"AmericaInfantryMissileDefender", 29},
		{"AmericaTankAvenger", 10}, {"AmericaTankCrusader", 8}, {"AmericaVehicleComanche", 7}, {"AmericaInfantryRanger", 5},
		{"AmericaJetAurora", 3} } },
	{ "AmericaLaserGeneral", { {"AmericaVehicleHumvee", 29}, {"AmericaInfantryMissileDefender", 17},
		{"AmericaJetAurora", 16}, {"AmericaTankCrusader", 13}, {"AmericaTankAvenger", 10}, {"AmericaVehicleComanche", 6},
		{"AmericaInfantryPathfinder", 2}, {"AmericaJetRaptor", 2} } },
	{ "AmericaLaserGeneral", { {"AmericaTankCrusader", 27}, {"AmericaVehicleHumvee", 19}, {"AmericaJetAurora", 19},
		{"AmericaVehicleComanche", 13}, {"AmericaTankAvenger", 10}, {"AmericaInfantryMissileDefender", 6},
		{"AmericaInfantryPathfinder", 3} } },
	{ "AmericaSuperWeaponGeneral", { {"AmericaVehicleHumvee", 32}, {"AmericaInfantryMissileDefender", 26},
		{"AmericaJetAurora", 15}, {"AmericaTankAvenger", 9}, {"AmericaInfantryRanger", 6}, {"AmericaVehicleComanche", 6} } },
	{ "AmericaSuperWeaponGeneral", { {"AmericaJetAurora", 40}, {"AmericaVehicleHumvee", 24},
		{"AmericaInfantryMissileDefender", 13}, {"AmericaTankAvenger", 8}, {"AmericaVehicleComanche", 6},
		{"AmericaVehicleTomahawk", 4} } },
	{ "AmericaSuperWeaponGeneral", { {"AmericaJetAurora", 42}, {"AmericaVehicleHumvee", 17}, {"AmericaVehicleTomahawk", 12},
		{"AmericaVehicleComanche", 12}, {"AmericaInfantryMissileDefender", 7}, {"AmericaTankAvenger", 6},
		{"AmericaInfantryPathfinder", 2} } },
	{ "China", { {"ChinaInfantryTankHunter", 20}, {"ChinaTankGattling", 19}, {"ChinaJetMIG", 12},
		{"ChinaInfantryRedguard", 9}, {"ChinaVehicleHelix", 8}, {"ChinaInfantryHacker", 8}, {"ChinaTankBattleMaster", 7},
		{"ChinaTankDragon", 5}, {"ChinaVehicleListeningOutpost", 3}, {"ChinaTankOverlord", 3} } },
	{ "China", { {"ChinaInfantryHacker", 27}, {"ChinaTankOverlord", 16}, {"ChinaTankGattling", 12}, {"ChinaJetMIG", 10},
		{"ChinaInfantryTankHunter", 7}, {"ChinaVehicleInfernoCannon", 7}, {"ChinaTankBattleMaster", 6},
		{"ChinaVehicleHelix", 4}, {"ChinaVehicleListeningOutpost", 3}, {"ChinaVehicleNukeLauncher", 2} } },
	{ "China", { {"ChinaTankOverlord", 34}, {"ChinaVehicleInfernoCannon", 11}, {"ChinaJetMIG", 11},
		{"ChinaInfantryHacker", 9}, {"ChinaTankGattling", 8}, {"ChinaTankBattleMaster", 6}, {"ChinaVehicleHelix", 6},
		{"ChinaInfantryTankHunter", 4}, {"ChinaVehicleNukeLauncher", 3}, {"ChinaVehicleListeningOutpost", 2} } },
	{ "ChinaInfantryGeneral", { {"ChinaInfantryTankHunter", 19}, {"ChinaVehicleListeningOutpost", 18},
		{"ChinaVehicleTroopCrawler", 18}, {"ChinaInfantryMiniGunner", 16}, {"ChinaVehicleHelix", 10}, {"ChinaJetMIG", 8},
		{"ChinaInfantryHacker", 5}, {"ChinaTankDragon", 2} } },
	{ "ChinaInfantryGeneral", { {"ChinaVehicleListeningOutpost", 21}, {"ChinaInfantryHacker", 20},
		{"ChinaVehicleTroopCrawler", 16}, {"ChinaInfantryTankHunter", 11}, {"ChinaJetMIG", 9},
		{"ChinaVehicleInfernoCannon", 8}, {"ChinaVehicleHelix", 5}, {"ChinaInfantryMiniGunner", 5} } },
	{ "ChinaInfantryGeneral", { {"ChinaVehicleTroopCrawler", 26}, {"ChinaVehicleListeningOutpost", 20},
		{"ChinaVehicleInfernoCannon", 13}, {"ChinaInfantryHacker", 10}, {"ChinaJetMIG", 9}, {"ChinaInfantryTankHunter", 8},
		{"ChinaVehicleHelix", 4}, {"ChinaVehicleNukeLauncher", 2}, {"ChinaInfantryMiniGunner", 2} } },
	{ "ChinaNukeGeneral", { {"ChinaTankGattling", 19}, {"ChinaJetMIG", 13}, {"ChinaInfantryTankHunter", 13},
		{"ChinaTankBattleMaster", 11}, {"ChinaInfantryRedguard", 10}, {"ChinaInfantryHacker", 8}, {"ChinaTankOverlord", 8},
		{"ChinaVehicleHelix", 5}, {"ChinaVehicleListeningOutpost", 3}, {"ChinaTankDragon", 3},
		{"ChinaVehicleInfernoCannon", 2} } },
	{ "ChinaNukeGeneral", { {"ChinaInfantryHacker", 21}, {"ChinaTankOverlord", 20}, {"ChinaJetMIG", 18},
		{"ChinaTankGattling", 11}, {"ChinaTankBattleMaster", 6}, {"ChinaInfantryTankHunter", 6},
		{"ChinaVehicleInfernoCannon", 5}, {"ChinaVehicleHelix", 3}, {"ChinaVehicleNukeLauncher", 3},
		{"ChinaVehicleListeningOutpost", 2} } },
	{ "ChinaNukeGeneral", { {"ChinaTankOverlord", 28}, {"ChinaJetMIG", 22}, {"ChinaInfantryHacker", 11},
		{"ChinaTankGattling", 9}, {"ChinaTankBattleMaster", 7}, {"ChinaVehicleInfernoCannon", 7}, {"ChinaVehicleHelix", 3},
		{"ChinaInfantryTankHunter", 3}, {"ChinaVehicleNukeLauncher", 3}, {"ChinaVehicleListeningOutpost", 2} } },
	{ "ChinaTankGeneral", { {"ChinaTankGattling", 24}, {"ChinaInfantryRedguard", 12}, {"ChinaTankBattleMaster", 12},
		{"ChinaInfantryTankHunter", 11}, {"ChinaJetMIG", 10}, {"ChinaInfantryHacker", 8}, {"ChinaTankEmperor", 7},
		{"ChinaTankDragon", 5}, {"ChinaVehicleHelix", 3}, {"ChinaVehicleListeningOutpost", 3} } },
	{ "ChinaTankGeneral", { {"ChinaInfantryHacker", 28}, {"ChinaTankEmperor", 21}, {"ChinaTankGattling", 13},
		{"ChinaJetMIG", 11}, {"ChinaTankBattleMaster", 8}, {"ChinaInfantryTankHunter", 5}, {"ChinaVehicleHelix", 3},
		{"ChinaVehicleListeningOutpost", 2}, {"ChinaTankECM", 2} } },
	{ "ChinaTankGeneral", { {"ChinaTankEmperor", 29}, {"ChinaInfantryHacker", 15}, {"ChinaTankBattleMaster", 13},
		{"ChinaTankGattling", 11}, {"ChinaJetMIG", 10}, {"ChinaVehicleHelix", 5}, {"ChinaInfantryTankHunter", 4},
		{"ChinaVehicleListeningOutpost", 2}, {"ChinaVehicleTroopCrawler", 2} } },
	{ "GLA", { {"GLAVehicleQuadCannon", 40}, {"GLAInfantryTunnelDefender", 28}, {"GLATankScorpion", 14},
		{"GLAInfantryStingerSoldier", 5}, {"GLAInfantryRebel", 3} } },
	{ "GLA", { {"GLAVehicleQuadCannon", 31}, {"GLAVehicleRocketBuggy", 17}, {"GLAInfantryTunnelDefender", 16},
		{"GLATankScorpion", 13}, {"GLAVehicleScudLauncher", 6}, {"GLAVehicleBattleBus", 3},
		{"GLAInfantryStingerSoldier", 3}, {"GLATankMarauder", 2} } },
	{ "GLA", { {"GLAVehicleQuadCannon", 32}, {"GLAVehicleRocketBuggy", 22}, {"GLATankScorpion", 15}, {"GLATankMarauder", 6},
		{"GLAInfantryTunnelDefender", 6}, {"GLAVehicleScudLauncher", 6}, {"GLAVehicleBattleBus", 2},
		{"GLAInfantryAngryMobNexus", 2} } },
	{ "GLADemolitionGeneral", { {"GLAVehicleQuadCannon", 38}, {"GLAInfantryTunnelDefender", 25}, {"GLATankScorpion", 11},
		{"GLAVehicleCombatBike", 10}, {"GLAInfantryStingerSoldier", 4}, {"GLAInfantryRebel", 3},
		{"GLAVehicleRocketBuggy", 2}, {"GLATankMarauder", 2} } },
	{ "GLADemolitionGeneral", { {"GLAVehicleQuadCannon", 33}, {"GLAVehicleRocketBuggy", 16}, {"GLAVehicleCombatBike", 13},
		{"GLAInfantryTunnelDefender", 12}, {"GLATankScorpion", 11}, {"GLAVehicleScudLauncher", 4},
		{"GLAVehicleBattleBus", 2}, {"GLAInfantryStingerSoldier", 2}, {"GLATankMarauder", 2} } },
	{ "GLADemolitionGeneral", { {"GLAVehicleQuadCannon", 30}, {"GLAVehicleRocketBuggy", 20}, {"GLAVehicleCombatBike", 15},
		{"GLATankScorpion", 9}, {"GLAVehicleScudLauncher", 5}, {"GLAInfantryTunnelDefender", 5}, {"GLATankMarauder", 3},
		{"GLAVehicleBattleBus", 2} } },
	{ "GLAStealthGeneral", { {"GLAVehicleQuadCannon", 54}, {"GLAInfantryTunnelDefender", 26}, {"GLAInfantryRebel", 4},
		{"GLAInfantryStingerSoldier", 3}, {"GLAVehicleCombatBike", 3}, {"GLAVehicleRocketBuggy", 2} } },
	{ "GLAStealthGeneral", { {"GLAVehicleQuadCannon", 44}, {"GLAVehicleRocketBuggy", 21}, {"GLAInfantryTunnelDefender", 16},
		{"GLAVehicleBattleBus", 4}, {"GLAInfantryStingerSoldier", 3} } },
	{ "GLAStealthGeneral", { {"GLAVehicleQuadCannon", 45}, {"GLAVehicleRocketBuggy", 29}, {"GLAInfantryTunnelDefender", 10},
		{"GLAVehicleBattleBus", 4}, {"GLAInfantryStingerSoldier", 2} } },
	{ "GLAToxinGeneral", { {"GLAVehicleQuadCannon", 39}, {"GLAInfantryTunnelDefender", 27}, {"GLATankScorpion", 16},
		{"GLAInfantryRebel", 5}, {"GLAInfantryStingerSoldier", 4} } },
	{ "GLAToxinGeneral", { {"GLAVehicleQuadCannon", 33}, {"GLATankScorpion", 16}, {"GLAInfantryTunnelDefender", 15},
		{"GLAVehicleRocketBuggy", 15}, {"GLAVehicleScudLauncher", 4}, {"GLAVehicleBattleBus", 4},
		{"GLAInfantryStingerSoldier", 3} } },
	{ "GLAToxinGeneral", { {"GLAVehicleQuadCannon", 28}, {"GLAVehicleRocketBuggy", 21}, {"GLATankScorpion", 13},
		{"GLATankMarauder", 10}, {"GLAVehicleScudLauncher", 8}, {"GLAInfantryTunnelDefender", 7},
		{"GLAVehicleBattleBus", 3}, {"GLAInfantryStingerSoldier", 2} } },
};
}

namespace MaverickAI
{
Bool endsWith(const AsciiString &name, const char *suffix)
{
	const Int length = Int(strlen(suffix));
	return name.getLength() >= length && strcmp(name.str() + name.getLength() - length, suffix) == 0;
}

// @bugfix TigerWare 30/12/2026 Replays of 1.6.22 and 1.6.23 ran apart: their AI took its build times and army mix from
// all online players, newer ones from the winners.
Bool playsLikeWinners()
{
	return TheGameLogic->followsAIRules(AI_RULES_UPGRADES_THAT_PAY);
}

const GeneralShares *styleShares(const AsciiString &side, Int style)
{
	for (const StyleShares &shares : kArmyStyles)
		if (shares.style == style && side == shares.army.side)
			return &shares.army;
	return nullptr;
}

const GeneralShares *sharesFor(const AsciiString &side, Int style)
{
	if (const GeneralShares *shares = styleShares(side, style))
		return shares;
	if (TheGameLogic->followsAIRules(AI_RULES_ARMY_BY_MINUTE))
	{
		const UnsignedInt minute = TheGameLogic->getFrame() / (60u * LOGICFRAMES_PER_SECOND);
		Int part = minute < 5 ? 0 : minute < 15 ? 1 : 2;
		for (const GeneralShares &general : kWinnersByMinute)
			if (side == general.side && part-- == 0)
				return &general;
	}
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
}
