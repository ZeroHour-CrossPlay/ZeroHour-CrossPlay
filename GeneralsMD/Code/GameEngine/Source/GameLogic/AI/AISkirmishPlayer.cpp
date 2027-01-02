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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// AISkirmishPlayer.cpp
// Computerized opponent
// Author: Michael S. Booth, January 2002

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include <algorithm>
#include <vector>

#include "Common/GameMemory.h"
#include "Common/GlobalData.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/Recorder.h"
#include "Common/Team.h"
#include "Common/ThingFactory.h"
#include "Common/BuildAssistant.h"
#include "Common/SpecialPower.h"
#include "Common/ThingTemplate.h"
#include "Common/WellKnownKeys.h"
#include "Common/Xfer.h"
#include "GameClient/ControlBar.h"
#include "GameClient/InGameUI.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/AISkirmishPlayer.h"
#include "GameLogic/SidesList.h"
#include "GameLogic/AI.h"
#include "GameLogic/AIPathfind.h"
#include "GameLogic/TerrainLogic.h"
#include "GameLogic/VictoryConditions.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/DozerAIUpdate.h"
#include "GameLogic/Module/RebuildHoleBehavior.h"
#include "GameLogic/Module/UpdateModule.h"
#include "GameLogic/PartitionManager.h"
#include "GameLogic/ScriptEngine.h"
#include "GameLogic/Module/ProductionUpdate.h"
#include "GameClient/TerrainVisual.h"
#include "GameLogic/AISkirmishMapData.h"


#define USE_DOZER 1



///////////////////////////////////////////////////////////////////////////////////////////////////
// PRIVATE DATA ///////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////////////////////////

AISkirmishPlayer::AISkirmishPlayer( Player *p ) :	AIPlayer(p),
m_curFlankBaseDefense(0),
m_curFrontBaseDefense(0),
m_curFrontLeftDefenseAngle(0),
m_curFrontRightDefenseAngle(0),
m_curLeftFlankLeftDefenseAngle(0),
m_curLeftFlankRightDefenseAngle(0),
m_curRightFlankLeftDefenseAngle(0),
m_curRightFlankRightDefenseAngle(0),
m_frameToCheckEnemy(0),
m_currentEnemy(nullptr),
m_hopelessSinceFrame(0),
m_surrenderFrame(0)

{
	m_frameLastBuildingBuilt = TheGameLogic->getFrame();
	p->setCanBuildUnits(true); // turn on ai production by default.
}

AISkirmishPlayer::~AISkirmishPlayer()
{
	clearTeamsInQueue();
}


static void findSupplyCenterTemplate(Object *obj, void *userData)
{
	const ThingTemplate **found = (const ThingTemplate **)userData;
	if (*found || obj->isEffectivelyDead() || !obj->isKindOf(KINDOF_DOZER))
		return;

	const CommandSet *commandSet = TheControlBar->findCommandSet(obj->getCommandSetString());
	for (Int i = 0; commandSet && i < MAX_COMMANDS_PER_SET && !*found; ++i) {
		const CommandButton *button = commandSet->getCommandButton(i);
		if (button && button->getCommandType() == GUI_COMMAND_DOZER_CONSTRUCT &&
				button->getThingTemplate() && button->getThingTemplate()->isKindOf(KINDOF_FS_SUPPLY_CENTER))
			*found = button->getThingTemplate();
	}
}

// GeneralsX @feature TigerWare 16/12/2026 Supply center as early as possible, then barracks, then a second one for more supplies in the base.
void AISkirmishPlayer::queueOpeningSupplyCenter()
{
	if (hasPlannedSupplyCenter())
		return;

	const Int supplyCenters = m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_FS_SUPPLY_CENTER), KINDOFMASK_NONE);
	const Bool secondFirst = isMaverickAI() && TheGameLogic->followsAIRules(AI_RULES_SECOND_SUPPLY_FIRST);
	if (supplyCenters > 1 || (supplyCenters == 1 && !(TheGameLogic->usesWingRoutes() && isWingPocket()) && !secondFirst &&
	    m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_FS_BARRACKS), KINDOFMASK_NONE) == 0))
		return;

	const ThingTemplate *supplyCenter = nullptr;
	m_player->iterateObjects(findSupplyCenterTemplate, &supplyCenter);
	if (supplyCenter == nullptr || !m_player->canBuild(supplyCenter))
		return;

	const Int MINIMUM_CASH = 1000;
	buildBySupplies(MINIMUM_CASH, supplyCenter->getName(), supplyCenters != 0);
}

/**
 * Build our base.
 */
void AISkirmishPlayer::processBaseBuilding()
{
	//
	// Refresh base buildings. Scan through list, if a building is missing,
	// rebuild it, unless it's rebuild count is zero.
	//
	if (m_readyToBuildStructure)
	{
		const Bool isOpening = !TheGameLogic->isInSinglePlayerGame() && TheGameLogic->getFrame() < 60u*LOGICFRAMES_PER_SECOND;
		if (isOpening) {
			queueOpeningSupplyCenter();
			preWalkSecondSupply();
		}
		const Bool limitRushFactories = isRushAI() && TheGameLogic->getFrame() < 150u*LOGICFRAMES_PER_SECOND &&
			m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_FS_WARFACTORY), KINDOFMASK_NONE) >= rushWarFactoryLimit();
		const ThingTemplate *bldgPlan=nullptr;
		BuildListInfo	*bldgInfo = nullptr;
		Bool isPriority = false;
		Object *bldg = nullptr;
		const ThingTemplate *powerPlan=nullptr;
		BuildListInfo	*powerInfo = nullptr;
		Bool isUnderPowered = !m_player->getEnergy()->hasSufficientPower();
		Bool powerUnderConstruction = false;
		// GeneralsX @feature Codex 21/12/2026 Predict the deficit before starting new powered buildings.
		const Bool forecastPower = TheGameLogic->followsAIRules(AI_RULES_SMART_SORTIES) && !isOpening &&
		    !TheGameLogic->isInSinglePlayerGame();
		Int pendingProduction = 0, pendingConsumption = 0, reserve = 0, powerCount = 0;
		if (forecastPower)
		{
			// GeneralsX @feature ClaudeCode 22/12/2026 Janis: short power slows production and switches off defenses and
			// superweapons. In his Defcon 6 games the AIs ran short only later on, poorer than the $5000 that the spare
			// plant waited for; from the steady economy rules on it is kept whenever a plant can be paid.
			const Bool steady = TheGameLogic->followsAIRules(AI_RULES_STEADY_ECONOMY);
			for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
			{
				if (o->getControllingPlayer() != m_player || o->isEffectivelyDead() || !o->isKindOf(KINDOF_STRUCTURE))
					continue;
				const Int energy = o->getTemplate()->getEnergyProduction();
				if (energy > 0)
				{
					++powerCount;
					const UnsignedInt spareFrom = steady && !o->isKindOf(KINDOF_CASH_GENERATOR) ?
					    UnsignedInt(o->getTemplate()->calcCostToBuild(m_player)) + 500 : 5000;
					if (m_player->getMoney()->countMoney() >= spareFrom && m_player->getEnergy()->getConsumption() >= 10)
						reserve = max(reserve, energy + o->getTemplate()->getEnergyBonus());
				}
				if (o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))
				{
					if (energy > 0) pendingProduction += energy;
					else pendingConsumption -= energy;
				}
			}
			const Int projected = m_player->getEnergy()->getProduction() + pendingProduction -
			    m_player->getEnergy()->getConsumption() - pendingConsumption;
			if (powerCount && projected < reserve && !pendingProduction)
				queueRushStructure(KINDOF_FS_POWER, powerCount + 1);
			isUnderPowered = isUnderPowered || (powerCount && projected < reserve);
		}
		// GeneralsX @tweak TigerWare 16/12/2026 The scripts want barracks first, but the supply center has to wait for the first power plant.
		const Bool needsFirstPowerPlant = !TheGameLogic->isInSinglePlayerGame() &&
			m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_FS_POWER), KINDOFMASK_NONE) == 0;
		// The buildings the online players had by now go before the rest of the list, the earliest first.
		const UnsignedInt onlineDue = onlineBuildingsDue();
		Int bldgRank = -1;
		const Object *walker = m_expansionWalker != INVALID_ID ? TheGameLogic->findObjectByID(m_expansionWalker) : nullptr;
		const Bool walkFirst = TheGameLogic->followsAIRules(AI_RULES_SUPPLY_WALK_FIRST) && isMaverickAI() &&
		    !TheGameLogic->isInSinglePlayerGame() && walker && !walker->isEffectivelyDead() &&
		    TheGameLogic->getFrame() < m_expansionWalkSince + 90u * LOGICFRAMES_PER_SECOND;
		Bool pickedWalkTarget = false;
		// A Supply Center out of reach kept the builders from a building that was paid for until it was given up.
		const ThingTemplate *paidPlan = TheGameLogic->followsAIRules(AI_RULES_PAID_BUILDING_FIRST) && m_winnersHeldBuilding &&
		    m_player->getMoney()->countMoney() >= UnsignedInt(m_winnersHeldBuilding->calcCostToBuild(m_player)) ? m_winnersHeldBuilding : nullptr;
		const ThingTemplate *orderedPowerPlan = nullptr;
		BuildListInfo *orderedPowerInfo = nullptr;
		for( BuildListInfo *info = m_player->getBuildList(); info; info = info->getNext() )
		{
			AsciiString name = info->getTemplateName();
			if (name.isEmpty()) continue;
			const ThingTemplate *curPlan = TheThingFactory->findTemplate( name );
			if (!curPlan) {
				DEBUG_LOG(("*** ERROR - Build list building '%s' doesn't exist.", name.str()));
				continue;
			}
			bldg = TheGameLogic->findObjectByID( info->getObjectID() );
			// check for hole.
			if (info->getObjectID() != INVALID_ID) {
				// used to have a building.
				Object *bldg = TheGameLogic->findObjectByID( info->getObjectID() );
				if (bldg==nullptr) {
					// got destroyed.
					ObjectID priorID;
					priorID = info->getObjectID();
					info->setObjectID(INVALID_ID);
					info->setObjectTimestamp(TheGameLogic->getFrame()+1);
					// Scan for a GLA hole.	KINDOF_REBUILD_HOLE
					Object *obj;
					for( obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject() ) {
						if (!obj->isKindOf(KINDOF_REBUILD_HOLE)) continue;
						RebuildHoleBehaviorInterface *rhbi = RebuildHoleBehavior::getRebuildHoleBehaviorInterfaceFromObject( obj );
						if( rhbi ) {
							ObjectID spawnerID = rhbi->getSpawnerID();
							if (priorID == spawnerID) {
								DEBUG_LOG(("AI Found hole to rebuild %s", curPlan->getName().str()));
								info->setObjectID(obj->getID());
							}
						}
 					}
				}	else {
					if (bldg->getControllingPlayer() == m_player) {
						// Check for built or dozer missing.
						if( bldg->getStatusBits().test( OBJECT_STATUS_UNDER_CONSTRUCTION ) )
						{
							if (bldg->isKindOf(KINDOF_FS_POWER) && !bldg->isKindOf(KINDOF_CASH_GENERATOR))
							{
								powerUnderConstruction = true;
							}
							// make sure dozer is working on him.
							ObjectID builder = bldg->getBuilderID();
							Object* myDozer = TheGameLogic->findObjectByID(builder);

              if (myDozer && ( myDozer->getControllingPlayer() != m_player || myDozer->isDisabledByType( DISABLED_UNMANNED ) ) )
              {
                //I don't expect this dozer to work well with me.
                myDozer = nullptr;
                bldg->setBuilder( nullptr );
              }

							if (myDozer==nullptr) {
								DEBUG_LOG(("AI's Dozer got killed (or captured).  Find another dozer."));
								// Janis: the next one went straight to where the last had died.
								if (TheGameLogic->followsAIRules(AI_RULES_REMEMBER_LOST_BUILDERS) && isMaverickAI() && !isLocationSafe(bldg->getPosition(), curPlan))
									continue;
								queueDozer();
 								myDozer = findDozer(bldg->getPosition());
								if (myDozer==nullptr || myDozer->getAI()==nullptr) {
									continue;
								}
								myDozer->getAI()->aiResumeConstruction(bldg, CMD_FROM_AI);
							}	else if (!TheGameLogic->followsAIRules(AI_RULES_BUILDERS_NEED_SAFE_WAY) ||
							    (!isFleeing(myDozer) && !isBuildersWayBlocked(myDozer, *bldg->getPosition()))) {
								// make sure he is building.
								myDozer->getAI()->aiResumeConstruction(bldg, CMD_FROM_AI);
							}
						}
					} else {
						// oops, got captured.
						info->setObjectID(INVALID_ID);
						info->setObjectTimestamp(TheGameLogic->getFrame()+1);
					}
				}
			}
			if (info->getObjectID()==INVALID_ID && info->getObjectTimestamp()>0) {
				// this object was built at some time, and got destroyed at or near objectTimestamp.
				// Wait a few seconds before initiating a rebuild.
				if (info->getObjectTimestamp()+TheAI->getAiData()->m_rebuildDelaySeconds*LOGICFRAMES_PER_SECOND > TheGameLogic->getFrame()) {
					continue;
				}	else {
					DEBUG_LOG(("Enabling rebuild for %s", info->getTemplateName().str()));
					info->setObjectTimestamp(0); // ready to build.
				}
			}
			if (bldg) {
				continue; // already built.
			}
			if ((isWingPocket() && ((curPlan->isKindOf(KINDOF_FS_WARFACTORY) && !pocketHasSurplus()) || (TheGameLogic->usesWingRoutes() && curPlan->isKindOf(KINDOF_FS_BARRACKS)))) || deferBaseDefense(curPlan) || (limitRushFactories && curPlan->isKindOf(KINDOF_FS_WARFACTORY)) || (curPlan->isKindOf(KINDOF_FS_BARRACKS) && nuclearTankRush() && !wantsOilBarracks()) ||
			    airRaidHoldsBuilding(curPlan) || holdDefenseForFactory(curPlan) || holdExtraFactory(curPlan) || holdForFirstFactory(curPlan) ||
			    openingHoldsBuilding(curPlan))
				continue;
			// Held money does not cover it: give up the turn.
			if (TheGameLogic->followsAIRules(AI_RULES_HELD_MONEY_BUILDS) && isMaverickAI() && !TheGameLogic->isInSinglePlayerGame() &&
			    keepsIncomeHold(curPlan) && spendableCash() < UnsignedInt(curPlan->calcCostToBuild(m_player)))
				continue;
			if (curPlan->isKindOf(KINDOF_FS_BASE_DEFENSE) && !m_player->getSide().startsWith("GLA") &&
			    !wingDefenseSite(*info->getLocation()))
				continue;
			if (findsNoSupplies(curPlan, *info->getLocation()) || waitsForWalker(*info->getLocation()))
				continue;
			if (curPlan->isKindOf(KINDOF_COMMANDCENTER) && canHqWait() &&
			    m_player->getMoney()->countMoney() < UnsignedInt(curPlan->calcCostToBuild(m_player) + m_mostNeeded->calcCostToBuild(m_player)))
				continue;
			// Make sure it is safe to build here.
			if (!isLocationSafe(info->getLocation(), curPlan)) {
				// A lost Command Center whose old site is held by the enemy goes behind the base instead of waiting.
				// GeneralsX @bugfix ClaudeCode 23/12/2026 Janis: a Rush AI's opening building planned where enemies came
				// waited there for good, and nothing else of its kind was planned: an Air Force rush had no War Factory.
				// A second supply center has no use there without supplies.
				const Bool rushOpening = TheGameLogic->followsAIRules(AI_RULES_GUNSHIP_RUSH) && isRushAI() && info->isPriorityBuild() &&
				    !(TheGameLogic->followsAIRules(AI_RULES_SELL_EMPTY_SUPPLY_CENTERS) && curPlan->isKindOf(KINDOF_FS_SUPPLY_CENTER) &&
				      m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_FS_SUPPLY_CENTER), KINDOFMASK_NONE) > 0);
				if (!rushOpening && (!TheGameLogic->followsAIRules(AI_RULES_HQ_BEHIND_BASE) || !isMaverickAI() || !curPlan->isKindOf(KINDOF_COMMANDCENTER) ||
				    m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_COMMANDCENTER), KINDOFMASK_NONE) != 0))
					continue;
				shelterSuperweapon(curPlan, info);
				if (!isLocationSafe(info->getLocation(), curPlan))
					continue;
			}
			// The front can move between the decision for new supplies and the construction.
			if (info->isPriorityBuild() && curPlan->isKindOf(KINDOF_CASH_GENERATOR) && isCloserToEnemy(info->getLocation())) {
				continue;
			}
			// One of the base's own plan will do as well: in a crowded base no other could be ordered, and the Strategy Center
			// waited for its power for eight minutes.
			if (!orderedPowerPlan && curPlan->isKindOf(KINDOF_FS_POWER) && !curPlan->isKindOf(KINDOF_CASH_GENERATOR) &&
			    (info->isPriorityBuild() || TheGameLogic->followsAIRules(AI_RULES_BLOCKED_BUILDING_WAITS))) {
				orderedPowerPlan = curPlan;
				orderedPowerInfo = info;
			}
			if (info->isPriorityBuild()) {
				// Always take priority build, unless we already have priority build.
				const Bool isUrgentSupplyCenter = isOpening && curPlan->isKindOf(KINDOF_FS_SUPPLY_CENTER) && !(isPriority && bldgPlan->isKindOf(KINDOF_FS_SUPPLY_CENTER));
				const Bool walkTarget = walkFirst && curPlan->isKindOf(KINDOF_CASH_GENERATOR) &&
				    (!isPriority || bldgPlan->isKindOf(KINDOF_CASH_GENERATOR)) &&
				    sqr(info->getLocation()->x - m_expansionWalkTo.x) + sqr(info->getLocation()->y - m_expansionWalkTo.y) <= sqr(150.0f);
				const Bool isPaid = paidPlan && curPlan == paidPlan;
				if (isPaid || (!(paidPlan && bldgPlan == paidPlan) && !pickedWalkTarget && (!isPriority || isUrgentSupplyCenter || walkTarget || isNextExpansionDefense(*info)))) {
					bldgPlan = curPlan;
					bldgInfo = info;
					isPriority = true;
					pickedWalkTarget = walkTarget;
				}
			}
			if (curPlan->isKindOf(KINDOF_FS_POWER)) {
				if (powerPlan==nullptr && !curPlan->isKindOf(KINDOF_CASH_GENERATOR)) {
					if (isUnderPowered || info->isAutomaticBuild() || needsFirstPowerPlant) {
						powerPlan = curPlan;
						powerInfo = info;
					}
				}
			}
			if (!info->isAutomaticBuild()) {
				continue; // marked to not build automatically.
			}
			Object *dozer = findDozer(info->getLocation());
			if (dozer==nullptr) {
				if (isUnderPowered) {
					queueDozer();
				}
				continue;
			}
			const ThingTemplate *templateToCheck = isMaverickAI() ? curPlan : bldgPlan;
			if (TheBuildAssistant->canMakeUnit(dozer, templateToCheck)!=CANMAKE_OK) {
				if (info->isBuildable()) {
					AsciiString bldgName = info->getTemplateName();
					bldgName.concat(" - Dozer unable to build - money or technology missing.");
					TheScriptEngine->AppendDebugMessage(bldgName, false);
				}
				continue;
			}
			// check if this building has any "rebuilds" left
			if (info->isBuildable())
			{
				const Int rank = onlineDueRank(curPlan, onlineDue);
				if (bldgPlan == nullptr || (rank >= 0 && !isPriority && (bldgRank < 0 || rank < bldgRank))) {
					bldgPlan = curPlan;
					bldgInfo = info;
					bldgRank = rank;
				}
			}
		}
		if (forecastPower && bldgPlan && bldgPlan->getEnergyProduction() < 0 && (powerCount || !m_player->getSide().startsWith("GLA")))
		{
			const Int projected = m_player->getEnergy()->getProduction() + pendingProduction -
			    m_player->getEnergy()->getConsumption() - pendingConsumption + bldgPlan->getEnergyProduction();
			if (projected < 0)
			{
				if (!pendingProduction && !powerPlan)
					queueRushStructure(KINDOF_FS_POWER, powerCount + 1);
				// The ordered plant stands behind the building that needs it, where neither was ever built.
				if (!powerPlan && TheGameLogic->followsAIRules(AI_RULES_PAID_BUILDING_FIRST))
				{
					powerPlan = orderedPowerPlan;
					powerInfo = orderedPowerInfo;
				}
				// Allow a producer now; do not start additional consumers until their power is accounted for.
				bldgPlan = powerPlan;
				bldgInfo = powerInfo;
				if (pendingProduction) { bldgPlan = nullptr; bldgInfo = nullptr; }
			}
		}
		if (powerInfo && powerPlan && !powerPlan->isEquivalentTo(bldgPlan)) {
			const Bool isCommandCenterFirst = needsFirstPowerPlant && bldgPlan && bldgPlan->isKindOf(KINDOF_COMMANDCENTER);
			if (!powerUnderConstruction && !isCommandCenterFirst) {
				bldgPlan = powerPlan;
				bldgInfo = powerInfo;
				DEBUG_LOG(("Forcing build of power plant."));
			}
		}
		// Which building takes the turn while a supply center waits.
		if (TheGlobalData->m_aiTrace && hasPlannedSupplyCenter() && TheGameLogic->getFrame() % (15 * LOGICFRAMES_PER_SECOND) == 0)
			printf("GX_BUILD_PICK %u %d %s %d %s\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), bldgPlan ? bldgPlan->getName().str() : "-",
			       int(isPriority), powerPlan ? powerPlan->getName().str() : "-");
		// What goes before a building that is paid for.
		if (TheGlobalData->m_aiTrace && paidPlan && bldgPlan != paidPlan && TheGameLogic->getFrame() % (5 * LOGICFRAMES_PER_SECOND) == 0)
			printf("GX_PAID_WAITS %u %d %s %s %d\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), paidPlan->getName().str(),
			       bldgPlan ? bldgPlan->getName().str() : "-", int(powerPlan != nullptr));
		// What takes the builders' turn in the opening.
		if (TheGlobalData->m_aiTrace && TheGameLogic->getFrame() < 180u * LOGICFRAMES_PER_SECOND && m_player->getMoney()->countMoney() >= 2000)
			printf("GX_TURN %u %d %s %d %u\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), bldgPlan ? bldgPlan->getName().str() : "-",
			       int(isPriority), m_player->getMoney()->countMoney());
		if (bldgPlan && bldgInfo) {
#ifdef USE_DOZER
			// dozer-construct the building
			if (TheGameLogic->followsAIRules(AI_RULES_SHELTERED_SUPERWEAPONS) && (bldgPlan->isKindOf(KINDOF_FS_SUPERWEAPON) ||
			    (TheGameLogic->followsAIRules(AI_RULES_DEFCON_NOTES) && bldgPlan->isKindOf(KINDOF_FS_STRATEGY_CENTER))))
				shelterSuperweapon(bldgPlan, bldgInfo);
			bldg = buildStructureWithDozer(bldgPlan, bldgInfo);
			// store the object with the build order
			if (bldg)
			{
				bldgInfo->setObjectID( bldg->getID() );
				bldgInfo->decrementNumRebuilds();

				m_readyToBuildStructure = false;
				m_structureTimer = TheAI->getAiData()->m_structureSeconds*static_cast<float>(LOGICFRAMES_PER_SECOND);
				if (m_player->getMoney()->countMoney() < TheAI->getAiData()->m_resourcesPoor) {
					m_structureTimer = m_structureTimer/TheAI->getAiData()->m_structuresPoorMod;
				}	else if (m_player->getMoney()->countMoney() > TheAI->getAiData()->m_resourcesWealthy) {
					m_structureTimer = m_structureTimer/TheAI->getAiData()->m_structuresWealthyMod;
				}
				m_frameLastBuildingBuilt = TheGameLogic->getFrame();
				// only build one building per delay loop
			}
			else
				giveTurnAway(bldgPlan, bldgInfo);

#else
			// force delay between rebuilds
			Int framesToBuild = bldgPlan->calcTimeToBuild(m_player);
			if (TheGameLogic->getFrame() - m_frameLastBuildingBuilt < framesToBuild)
			{
				m_buildDelay = framesToBuild - (TheGameLogic->getFrame() - m_frameLastBuildingBuilt);
				return;
			}	else {
				// building is missing, (re)build it
				// deduct money to build, if we have it
				Int cost = bldgPlan->calcCostToBuild( m_player );
				if (m_player->getMoney()->countMoney() >= cost)
				{
					// we have the money, deduct it
					{
						AIRecord::Act act(AIRecord::DID_WITHDRAW, m_player, UnsignedInt(cost));
						m_player->getMoney()->withdraw( cost );
					}

					// inst-construct the building
					bldg = buildStructureNow(bldgPlan, bldgInfo);
					// store the object with the build order
					if (bldg)
					{
						bldgInfo->setObjectID( bldg->getID() );
						bldgInfo->decrementNumRebuilds();

						m_readyToBuildStructure = false;
						m_structureTimer = TheAI->getAiData()->m_structureSeconds*LOGICFRAMES_PER_SECOND;
						if (m_player->getMoney()->countMoney() < TheAI->getAiData()->m_resourcesPoor) {
							m_structureTimer = m_structureTimer/TheAI->getAiData()->m_structuresPoorMod;
						}	else if (m_player->getMoney()->countMoney() > TheAI->getAiData()->m_resourcesWealthy) {
							m_structureTimer = m_structureTimer/TheAI->getAiData()->m_structuresWealthyMod;
						}
						m_frameLastBuildingBuilt = TheGameLogic->getFrame();
					}
				}
			}
#endif
		}
	}
}

/**
 * Invoked when a unit I am training comes into existence
 */
void AISkirmishPlayer::onUnitProduced( Object *factory, Object *unit )
{
	AIPlayer::onUnitProduced(factory, unit);
}

/**
 * Search the computer player's buildings for one that can build the given request
 * and start training the unit.
 * If busyOK is true, it will queue a unit even if one is building.  This lets
 * script invoked teams "push" to the front of the queue.
 */
Bool AISkirmishPlayer::startTraining( WorkOrder *order, Bool busyOK, AsciiString teamName)
{
	// Give the first opening Hijacker the first available barracks slot.
	// Do not delay economy, vehicles, or infantry beyond the short window.
	if (TheGameLogic->followsAIRules(AI_RULES_WALK_HIJACK_PRIORITY) &&
	    TheGameLogic->getFrame()<65u*LOGICFRAMES_PER_SECOND && m_earlyFootOrderFrame==0 &&
	    m_earlyFootHijacker==INVALID_ID && useWalkingHijack() &&
	    order->m_thing && order->m_thing->isKindOf(KINDOF_INFANTRY) &&
	    !order->m_thing->isKindOf(KINDOF_DOZER) &&
	    !strstr(order->m_thing->getName().str(),"InfantryHijacker"))
		return FALSE;
	if (enoughWingAA(order->m_thing) || unwantedUnit(order->m_thing))
	{
		order->m_numRequired = order->m_numCompleted;
		const char *instead = nullptr;
		if (TheGameLogic->followsAIRules(AI_RULES_SENTRY_DRONE_DETECTORS) && strstr(order->m_thing->getName().str(), "SentryDrone"))
			queueRushUnit("VehicleHumvee");
		else if (overArmyMix(order->m_thing, &instead) && instead && !queueRushUnit(instead) &&
		         strstr(order->m_thing->getName().str(), "MiniGunner"))
			queueRushUnit("InfantryTankHunter");
		return FALSE;
	}
	if (preferGattling(order->m_thing))
	{
		order->m_numRequired = order->m_numCompleted;
		queueRushUnit("TankGattling");
		return FALSE;
	}
	if (swapForOnlineArmy(order->m_thing))
	{
		order->m_numRequired = order->m_numCompleted;
		return FALSE;
	}
	// GeneralsX @feature ClaudeCode 23/12/2026 Janis: the Nuke tank rush trains Battlemasters only.
	if (order->m_thing && !order->m_thing->isKindOf(KINDOF_DOZER) && !order->m_thing->isKindOf(KINDOF_HARVESTER) &&
	    !strstr(order->m_thing->getName().str(), "TankBattleMaster") && nuclearTankRush() &&
	    !(strstr(order->m_thing->getName().str(), "TankGattling") && supplyAmbushWanted()) &&
	    !(m_homeOilLeftToTake && m_oilCapturerType && isOilCapturerType(order->m_thing) && oilCapturersMissing() > 0))
	{
		order->m_numRequired = order->m_numCompleted;
		if (order->m_thing->isKindOf(KINDOF_CAN_ATTACK))
			queueRushUnit("TankBattleMaster");
		return FALSE;
	}
	if (hasRadarVanOrOrder(order->m_thing))
	{
		// Retire the duplicate request instead of blocking the scripted team.
		order->m_numRequired = order->m_numCompleted;
		queueRushUnit("VehicleQuadCannon");
		return FALSE;
	}
	// GeneralsX @feature ClaudeCode 24/12/2026 A team waits while its unit would spend the money kept for income.
	if (!trainsBesideIncomeHold(order->m_thing))
		return FALSE;
	Object *factory = trainingFactory(order->m_thing, busyOK);
	if( factory )
	{
		ProductionUpdateInterface *pu = factory->getProductionUpdateInterface();
		if (pu && pu->queueCreateUnit( order->m_thing, pu->requestUniqueUnitID() )) {
			order->m_factoryID = factory->getID();
			if (TheGlobalData->m_debugAI) {
				AsciiString teamStr = "Queuing ";
				teamStr.concat(order->m_thing->getName());
				teamStr.concat(" for ");
				teamStr.concat(teamName);
				TheScriptEngine->AppendDebugMessage(teamStr, false);
			}
			return true;
		}
	}

	return FALSE;

}


/**
 * See if any existing teams need reinforcements, and have higher priority.
 */
Bool AISkirmishPlayer::selectTeamToReinforce( Int minPriority )
{
	return AIPlayer::selectTeamToReinforce(minPriority);
}

/**
 * Determine the next team to build.  Return true if one was selected.
 */
Bool AISkirmishPlayer::selectTeamToBuild()
{
	return AIPlayer::selectTeamToBuild();
}

/**
	Build a specific building.
	*/
void AISkirmishPlayer::buildSpecificAIBuilding(const AsciiString &thingName)
{
	// processBaseBuilding starts the first power plant without waiting for this request. A second one would only delay the supply center.
	const ThingTemplate *requested = TheThingFactory->findTemplate(thingName);
	if (requested && requested->isKindOf(KINDOF_FS_POWER) && !TheGameLogic->isInSinglePlayerGame() && m_player->getEnergy()->getConsumption() == 0 &&
			m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_FS_POWER), KINDOFMASK_NONE) > 0) {
		return;
	}
	Bool found = false;
	Bool foundUnbuilt = false;
	for( BuildListInfo *info = m_player->getBuildList(); info; info = info->getNext() )
	{
		if (info->getTemplateName()==thingName)
		{
			AsciiString name = info->getTemplateName();
			if (name.isEmpty()) continue;
			const ThingTemplate *bldgPlan = TheThingFactory->findTemplate( name );
			if (!bldgPlan) {
				DEBUG_LOG(("*** ERROR - Build list building '%s' doesn't exist.", name.str()));
				continue;
			}
			Object *bldg = TheGameLogic->findObjectByID( info->getObjectID() );
			found = true;
			if (bldg) {
				continue; // already built.
			}
			if (info->isPriorityBuild()) {
				continue; // already marked for priority build.
			}
			foundUnbuilt = true;
			info->markPriorityBuild();
			break;
		}
	}
	if (foundUnbuilt) {
		m_buildDelay = 0;
		AsciiString buildingStr = "Queueing building '";
		buildingStr.concat(thingName);
		buildingStr.concat("' for construction.");
		TheScriptEngine->AppendDebugMessage(buildingStr, false);
	}	else if (found) {
		AsciiString buildingStr = "Warning - all instances of building '";
		buildingStr.concat(thingName);
		buildingStr.concat("' are already built or queued for build, not queueing.");
		TheScriptEngine->AppendDebugMessage(buildingStr, false);
	}	else {
		AsciiString buildingStr = "Error - could not find building '";
		buildingStr.concat(thingName);
		buildingStr.concat("' in the building template list.");
		TheScriptEngine->AppendDebugMessage(buildingStr, false);
	}
}



/**
	Gets the player index of my enemy.
	*/
Int AISkirmishPlayer::getMyEnemyPlayerIndex() {
	Int playerNdx;
	if (m_currentEnemy) {
		return m_currentEnemy->getPlayerIndex();
	}
	// For now, return first human player, as there should only be one. jba
	for (playerNdx=0; playerNdx<ThePlayerList->getPlayerCount(); playerNdx++) {
		if (ThePlayerList->getNthPlayer(playerNdx)->getPlayerType() == PLAYER_HUMAN) {
			break;
		}
	}
	return playerNdx;
}

/**
	Get the AI's enemy.  Recalc if it has been a while (5 seconds.)
*/
void AISkirmishPlayer::acquireEnemy()
{
	Player *bestEnemy = nullptr;
	Real bestDistanceSqr = HUGE_DIST*HUGE_DIST;

	if (m_currentEnemy) {
		Bool inBadShape = !m_currentEnemy->hasAnyUnits() || !m_currentEnemy->hasAnyBuildFacility();
		if (!inBadShape) return;
	}

	// look for the closest enemy.
	Int i;
	for (i=0; i<ThePlayerList->getPlayerCount(); i++) {
		Player *curPlayer = ThePlayerList->getNthPlayer(i);
		if (m_player->getRelationship(curPlayer->getDefaultTeam()) == ENEMIES) {
			if (curPlayer->hasAnyObjects()==false) continue; // not much of an enemy.
			// ok, we got an enemy;
			// If a player is out of units, or out of build facilities, we can lower his priority.
			Bool inBadShape = !curPlayer->hasAnyUnits() || !curPlayer->hasAnyBuildFacility();

			Coord3D enemyPos = m_baseCenter;
			Region2D bounds;
			getPlayerStructureBounds(&bounds, i);
			enemyPos.x = bounds.lo.x + bounds.width()/2;
			enemyPos.y = bounds.lo.y + bounds.height()/2;
			Real curDistSqr = sqr(enemyPos.x-m_baseCenter.x) + sqr(enemyPos.y-m_baseCenter.y);

			// GeneralsX @bugfix fbraz3 28/11/2026 Preserve exact retail acquireEnemy scoring for non-Maverick AIs (fixes 6p replay CRC regression from #463)
			if (isMaverickAI()) {
				Bool alreadyTargeted = FALSE;
				const Bool attackingMe = curPlayer->isSkirmishAIPlayer() && (curPlayer->getCurrentEnemy() == m_player);
				Int k;
				for (k=0; k<ThePlayerList->getPlayerCount(); k++) {
					if (k==i) continue;  // don't count self.
					Player *somePlayer = ThePlayerList->getNthPlayer(k);
					if (somePlayer->isSkirmishAIPlayer() && (somePlayer->getCurrentEnemy()==curPlayer)) {
						if (m_player->getRelationship(somePlayer->getDefaultTeam()) == ALLIES) {
							alreadyTargeted = TRUE;
						}
					}
				}
				// GeneralsX @feature fbraz3 25/11/2026 Maverick Army converges on allied targets and finishes crippled foes
				curDistSqr = aiEnemyCost(curDistSqr, inBadShape, alreadyTargeted, attackingMe, TRUE);
			} else {
				//Fudge for in bad shape.	 If an enemy is crippled, concentrate on the other ones.
				if (inBadShape) {
					curDistSqr = HUGE_DIST*HUGE_DIST*0.5f;
				}
				// See if other ai's are attacking this target.
				// We don't want the ai's to gang up on one enemy.
				Int k;
				for (k=0; k<ThePlayerList->getPlayerCount(); k++) {
					if (k==i) continue;  // don't count self.
					Player *somePlayer = ThePlayerList->getNthPlayer(k);
					if (somePlayer->isSkirmishAIPlayer() && (somePlayer->getCurrentEnemy()==curPlayer)) {
						// Some ai is already targeting this guy.  Add a distance penalty.
						curDistSqr += (500*500);
					}
					if (somePlayer->isSkirmishAIPlayer() && (somePlayer->getCurrentEnemy()==m_player)) {
						// he is attacking me.  So I will (gently) prefer to attack him.
						curDistSqr -= (25*25);
						if (curDistSqr<0) curDistSqr = 0;
					}
				}
			}

			// Ai enemy - will take if we don't get a better offer.
			if (curDistSqr<bestDistanceSqr) {
				bestEnemy = curPlayer;
				bestDistanceSqr = curDistSqr;
			}
		}
	}
	if (bestEnemy!=nullptr && (bestEnemy!=m_currentEnemy)) {
		m_currentEnemy = bestEnemy;
		AsciiString msg = TheNameKeyGenerator->keyToName(m_player->getPlayerNameKey());
		msg.concat(" acquiring target enemy player: ");
		msg.concat(TheNameKeyGenerator->keyToName(m_currentEnemy->getPlayerNameKey()));
		TheScriptEngine->AppendDebugMessage( msg, false);
	}
}



/**
	Get the AI's enemy.  Recalc if it has been a while (20 seconds.)
*/
Player *AISkirmishPlayer::getAiEnemy()
{
	if (TheGameLogic->getFrame()>=m_frameToCheckEnemy) {
		m_frameToCheckEnemy = TheGameLogic->getFrame() + 5*LOGICFRAMES_PER_SECOND;
		acquireEnemy();
	}
	return m_currentEnemy;
}

/**
	Build base defense structures on the front or flank of the base.
*/
void AISkirmishPlayer::buildAIBaseDefense(Bool flank)
{
	const AISideInfo *resInfo = TheAI->getAiData()->m_sideInfo;
	AsciiString defenseTemplateName;
	while (resInfo) {
		if (resInfo->m_side == m_player->getSide()) {
			defenseTemplateName = resInfo->m_baseDefenseStructure1;
			break;
		}
		resInfo = resInfo->m_next;
	}
	if (resInfo) {
		buildAIBaseDefenseStructure(resInfo->m_baseDefenseStructure1, flank);
	}
}

// GeneralsX @feature TigerWare 16/12/2026 Many maps have no path waypoints for the AI, and those never point to the closest enemy.
Bool AISkirmishPlayer::findBaseEntrance(Player *enemy, Coord3D *entrance, Coord3D *outside) const
{
	AsciiString name;
	name.format("Player_%d_Start", enemy->getMpStartIndex()+1);
	const Waypoint *enemyStart = TheTerrainLogic->getWaypointByName(name);
	if (enemyStart == nullptr)
		return FALSE;

	// GeneralsX @bugfix ClaudeCode 23/12/2026 The pathfinder's clear-cell check answers 2 for a width of 3, so a width
	// of 3 never found a path and the entrance below always fell back. Even widths work.
	const Int PATH_DIAMETER = TheGameLogic->followsAIRules(AI_RULES_COMPUTED_MAP_DATA) ? 2 : 3;
	std::vector<Coord3D> points;
	Path *path = TheAI->pathfinder()->findGroundPath(enemyStart->getLocation(), &m_baseCenter, PATH_DIAMETER, false);
	// GeneralsX @bugfix ClaudeCode 20/12/2026 Janis: both ends lie under a Command Center, and with no path the
	// straight line to the enemy crossed a ridge on Twilight Flame. The ends move out onto open ground, and with no
	// path at all there is no entrance to guess.
	const Bool fieldFixes = TheGameLogic->followsAIRules(AI_RULES_FIELD_FIXES);
	const auto toward = [](const Coord3D &a, const Coord3D &b, Real distance) {
		Coord3D p = a;
		const Real length = WWMath::Sqrt(sqr(b.x-a.x) + sqr(b.y-a.y));
		if (length > distance) {
			p.x += (b.x-a.x)*distance/length;
			p.y += (b.y-a.y)*distance/length;
		}
		p.z = TheTerrainLogic->getGroundHeight(p.x, p.y);
		return p;
	};
	for (Int step = 1; fieldFixes && !path && step <= 3; ++step) {
		const Coord3D from = toward(*enemyStart->getLocation(), m_baseCenter, 90.0f*step);
		const Coord3D to = toward(m_baseCenter, *enemyStart->getLocation(), 90.0f*step);
		path = TheAI->pathfinder()->findGroundPath(&from, &to, PATH_DIAMETER, false);
	}
	if (path) {
		for (PathNode *node = path->getFirstNode(); node; node = node->getNext())
			points.push_back(*node->getPosition());
		deleteInstance(path);
	} else if (fieldFixes) {
		return FALSE;
	} else {
		points.push_back(*enemyStart->getLocation());
	}
	points.push_back(m_baseCenter);

	const Real maxDistance = m_baseRadius + TheAI->getAiData()->m_skirmishBaseDefenseExtraDistance;
	// GeneralsX @bugfix ClaudeCode 20/12/2026 Janis: on Twilight Flame the way in passes a valley beside the
	// base, behind a cliff, before it turns in. Walked from the enemy, the first point near the base was in that
	// valley, and the defenses went to the cliff edge. Walked out from the base, the entrance is where the way
	// leaves it.
	if (TheGameLogic->followsAIRules(AI_RULES_FIELD_FIXES)) {
		Coord3D inside = points.back();
		for (size_t i = points.size() - 1; i > 0; --i) {
			const Coord3D &from = points[i];
			Coord2D step;
			step.x = points[i-1].x - from.x;
			step.y = points[i-1].y - from.y;
			const Int count = REAL_TO_INT_CEIL(step.length()/(2*PATHFIND_CELL_SIZE_F));
			for (Int k = 0; k < count; ++k) {
				Coord3D pos = from;
				pos.x += step.x*k/count;
				pos.y += step.y*k/count;
				if (sqr(pos.x-m_baseCenter.x) + sqr(pos.y-m_baseCenter.y) > sqr(maxDistance) || !isOnBaseLevel(&pos)) {
					*entrance = inside;
					*outside = pos;
					return sqr(inside.x-m_baseCenter.x) + sqr(inside.y-m_baseCenter.y) > sqr(m_baseRadius*0.5f);
				}
				inside = pos;
			}
		}
		return FALSE;
	}
	*outside = points.front();
	for (size_t i = 1; i < points.size(); ++i) {
		const Coord3D &from = points[i-1];
		Coord2D step;
		step.x = points[i].x - from.x;
		step.y = points[i].y - from.y;
		const Int count = REAL_TO_INT_CEIL(step.length()/(2*PATHFIND_CELL_SIZE_F));
		for (Int k = 0; k < count; ++k) {
			Coord3D pos = from;
			pos.x += step.x*k/count;
			pos.y += step.y*k/count;
			if (sqr(pos.x-m_baseCenter.x) + sqr(pos.y-m_baseCenter.y) <= sqr(maxDistance) && isOnBaseLevel(&pos)) {
				*entrance = pos;
				return TRUE;
			}
			*outside = pos;
		}
	}
	return FALSE;
}

Bool AISkirmishPlayer::nearestEnemyEntrance(Coord3D *entrance) const
{
	Player *nearest = nullptr;
	Real best = 0.0f;
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i) {
		Player *player = ThePlayerList->getNthPlayer(i);
		AsciiString name;
		name.format("Player_%d_Start", player->getMpStartIndex()+1);
		const Waypoint *start = TheTerrainLogic->getWaypointByName(name);
		if (!start || !player->isPlayerActive() || m_player->getRelationship(player->getDefaultTeam()) != ENEMIES)
			continue;
		const Real d = sqr(start->getLocation()->x-m_baseCenter.x) + sqr(start->getLocation()->y-m_baseCenter.y);
		if (!nearest || d < best) {
			nearest = player;
			best = d;
		}
	}
	Coord3D outside;
	return nearest && findBaseEntrance(nearest, entrance, &outside);
}

Int AISkirmishPlayer::countBaseDefensesNear(const Coord3D *pos, Real radius) const
{
	Int count = 0;
	for (BuildListInfo *info = m_player->getBuildList(); info; info = info->getNext()) {
		const ThingTemplate *tTemplate = TheThingFactory->findTemplate(info->getTemplateName());
		const Bool isWanted = info->isPriorityBuild() && info->isBuildable();
		if (tTemplate && tTemplate->isKindOf(KINDOF_FS_BASE_DEFENSE) && (isWanted || TheGameLogic->findObjectByID(info->getObjectID())) &&
				sqr(info->getLocation()->x-pos->x) + sqr(info->getLocation()->y-pos->y) <= sqr(radius))
			++count;
	}
	return count;
}

// GeneralsX @feature ClaudeCode 26/12/2026 Janis (AI_RULES_FORWARD_DEFENSES): people who beat EA's AI put their
// defenses where the ground narrows on the way in, so that a few close it and none can be walked around (820-930 from
// their base, against our 520 at the base edge). The gaps that together close every way in from the nearest enemy, from
// just past the base to 45% of the way (the fewest ground to close, the nearer of alike), take the first defenses:
// each spread across its gap, one for every 220 of width, at most three; then the entrance as before.
Bool AISkirmishPlayer::buildBaseDefenseForward(const ThingTemplate *defense)
{
	if (!TheGameLogic->followsAIRules(AI_RULES_FORWARD_DEFENSES) || !isMaverickAI() || TheGameLogic->isInSinglePlayerGame() ||
	    !m_baseCenterSet || TheGameLogic->usesWingCoordination() || strstr(defense->getName().str(), "Tunnel") ||
	    !forwardDefensesPay())
		return FALSE;
	// The first defense stands at the base edge: the opening asks for it before there is money for a far one.
	if (defenseWorth() <= 0)
		return FALSE;
	if (m_chokeState == 0) {
		m_chokeState = 2;
		const Waypoint *enemyStart = nullptr;
		Real best = 0.0f;
		for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i) {
			Player *player = ThePlayerList->getNthPlayer(i);
			AsciiString name;
			name.format("Player_%d_Start", player->getMpStartIndex()+1);
			const Waypoint *start = TheTerrainLogic->getWaypointByName(name);
			if (!start || !player->isPlayerActive() || m_player->getRelationship(player->getDefaultTeam()) != ENEMIES)
				continue;
			const Real d = sqr(start->getLocation()->x-m_baseCenter.x) + sqr(start->getLocation()->y-m_baseCenter.y);
			if (!enemyStart || d < best) {
				enemyStart = start;
				best = d;
			}
		}
		// No farther than people build theirs (820-930): beyond, the gap is the enemy's way and the army is not there.
		if (enemyStart && AISkirmishMapData::findChokepoints(m_baseCenter, *enemyStart->getLocation(), m_baseRadius + 60.0f,
		    min(950.0f, 0.45f*WWMath::Sqrt(best)), m_chokes))
			m_chokeState = 1;
		m_chokeGivenUp.assign(m_chokes.size(), 0u);
		if (TheGlobalData->m_aiTrace) {
			printf("GX_CHOKE %u %d %d", TheGameLogic->getFrame(), m_player->getPlayerIndex(), (Int)m_chokes.size());
			for (size_t i = 0; i < m_chokes.size(); ++i)
				printf(" %.0f,%.0f,%.0f,%.0f", m_chokes[i].at.x, m_chokes[i].at.y, m_chokes[i].width,
				       WWMath::Sqrt(sqr(m_chokes[i].at.x-m_baseCenter.x) + sqr(m_chokes[i].at.y-m_baseCenter.y)));
			printf("\n");
		}
	}
	if (m_chokeState != 1)
		return FALSE;

	const Real angle = defense->getPlacementViewAngle();
	const Real radius = defense->getTemplateGeometryInfo().getBoundingCircleRadius();
	for (size_t g = 0; g < m_chokes.size(); ++g) {
		const AISkirmishMapData::Chokepoint &gap = m_chokes[g];
		if (m_chokeGivenUp[g] && TheGameLogic->getFrame() < m_chokeGivenUp[g] + 180u*LOGICFRAMES_PER_SECOND)
			continue;
		const Int wanted = min<Int>(3, max<Int>(1, (Int)REAL_TO_INT_CEIL(gap.width/220.0f)));
		if (countBaseDefensesNear(&gap.at, 0.5f*gap.width + 150.0f) >= wanted)
			continue;
		Coord2D inward;
		inward.x = -gap.outward.x;
		inward.y = -gap.outward.y;
		inward.normalize();
		// The slots along the gap, middle first; each takes one defense, a little behind the gap.
		for (Int n = 0; n < wanted; ++n) {
			const Int slot = (wanted - 1)/2 + ((n & 1) ? -(n + 1)/2 : (n + 1)/2);
			if (slot < 0 || slot >= wanted)
				continue;
			const Real t = (slot + 0.5f)/wanted;
			Coord3D target;
			target.x = gap.end1.x + (gap.end2.x - gap.end1.x)*t + inward.x*(radius + 20.0f);
			target.y = gap.end1.y + (gap.end2.y - gap.end1.y)*t + inward.y*(radius + 20.0f);
			if (countBaseDefensesNear(&target, max(2.0f*radius, 0.4f*gap.width/wanted)) > 0)
				continue;
			for (Int k = 0; k < 9; ++k) {
				Coord3D pos = target;
				const Real wiggle = 2*PATHFIND_CELL_SIZE_F*((k + 1)/2)*((k & 1) ? -1.0f : 1.0f);
				pos.x += -inward.y*wiggle + inward.x*(k >= 5 ? 2*PATHFIND_CELL_SIZE_F : 0.0f);
				pos.y += inward.x*wiggle + inward.y*(k >= 5 ? 2*PATHFIND_CELL_SIZE_F : 0.0f);
				pos.z = TheTerrainLogic->getGroundHeight(pos.x, pos.y);
				if (TheBuildAssistant->isLocationLegalToBuild(&pos, defense, angle,
						BuildAssistant::TERRAIN_RESTRICTIONS|BuildAssistant::NO_OBJECT_OVERLAP, nullptr, m_player) != LBC_OK)
					continue;
				TheTerrainVisual->removeAllBibs();
				if (TheGlobalData->m_aiTrace)
					printf("GX_FORWARD_DEFENSE %u %d %s %.0f %.0f %d %d %d\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(),
					       defense->getName().str(), pos.x, pos.y, (Int)g, slot, wanted);
				pos.z = 0;
				m_player->addToPriorityBuildList(defense->getName(), &pos, angle);
				ForwardSite site = { pos, TheGameLogic->getFrame(), (Int)g };
				m_forwardSites.push_back(site);
				return TRUE;
			}
		}
	}
	TheTerrainVisual->removeAllBibs();
	return FALSE;
}

// GeneralsX @feature ClaudeCode 27/12/2026 Janis (AI_RULES_FORWARD_DEFENSES): a defense planned at a gap where
// enemies stand, or not started 45 s after it was planned, is given up and its gap left alone for three minutes; one
// given up for enemies goes to the base entrance at once. Half
// of them were never built (the enemy's army walks through the gap), and while one waited the next defense waited a
// minute and its price was kept from the units.
void AISkirmishPlayer::giveUpContestedForwardSites()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	for (size_t i = 0; i < m_forwardSites.size(); ) {
		const ForwardSite site = m_forwardSites[i];
		BuildListInfo *found = nullptr;
		for (BuildListInfo *info = m_player->getBuildList(); info && !found; info = info->getNext())
			if (info->isPriorityBuild() && sqr(info->getLocation()->x - site.at.x) + sqr(info->getLocation()->y - site.at.y) < 1.0f)
				found = info;
		const ThingTemplate *plan = found ? TheThingFactory->findTemplate(found->getTemplateName()) : nullptr;
		if (!plan || found->getObjectID() != INVALID_ID || found->getObjectTimestamp() != 0 || !found->isBuildable()) {
			m_forwardSites.erase(m_forwardSites.begin() + i);	// started, or gone
			continue;
		}
		const Bool contested = !isLocationSafe(found->getLocation(), plan);
		if (!contested && now < site.planned + 45u*LOGICFRAMES_PER_SECOND) {
			++i;
			continue;
		}
		cancelPlan(found);
		if (site.gap >= 0 && site.gap < (Int)m_chokeGivenUp.size())
			m_chokeGivenUp[site.gap] = now;
		if (TheGlobalData->m_aiTrace)
			printf("GX_FORWARD_GIVEN_UP %u %d %s %.0f %.0f %d %s\n", now, m_player->getPlayerIndex(), plan->getName().str(), site.at.x, site.at.y,
			       site.gap, contested ? "enemies" : "waited");
		m_forwardSites.erase(m_forwardSites.begin() + i);
		// Enemies at the gap: the same defense nearer home instead, now, where the army fights beside it (Janis): on
		// that gap's way in from the base edge out, else at the base entrance. It takes the given-up one's turn, so the
		// next one waits as usual.
		if (contested) {
			const Bool behind = buildBaseDefenseBehind(plan, site.at);
			const Bool entrance = !behind && buildBaseDefenseAtEntrance(plan);
			if (behind || entrance)
				m_defenseToppedUpAt = now;
			if (TheGlobalData->m_aiTrace)
				printf("GX_FORWARD_FALLBACK %u %d %s %s\n", now, m_player->getPlayerIndex(), plan->getName().str(),
				       behind ? "behind" : entrance ? "entrance" : "none");
		}
	}
}

// On the way in through a gap, nearer home: from just inside the base edge out toward the gap, the first spot on the
// base's level where the defense fits, no enemy stands and fewer than two defenses stand already.
Bool AISkirmishPlayer::buildBaseDefenseBehind(const ThingTemplate *defense, const Coord3D &gapAt)
{
	const Real dx = gapAt.x - m_baseCenter.x, dy = gapAt.y - m_baseCenter.y;
	const Real dist = WWMath::Sqrt(sqr(dx) + sqr(dy));
	if (dist < 1.0f)
		return FALSE;
	const Real ux = dx/dist, uy = dy/dist;
	const Real angle = defense->getPlacementViewAngle();
	const Real radius = defense->getTemplateGeometryInfo().getBoundingCircleRadius();
	for (Real d = 0.8f*m_baseRadius; d <= dist - 150.0f; d += 2*PATHFIND_CELL_SIZE_F) {
		for (Int k = 0; k < 5; ++k) {
			const Real across = ((k + 1)/2)*(radius + 2*PATHFIND_CELL_SIZE_F)*((k & 1) ? -1.0f : 1.0f);
			Coord3D pos;
			pos.x = m_baseCenter.x + ux*d - uy*across;
			pos.y = m_baseCenter.y + uy*d + ux*across;
			pos.z = TheTerrainLogic->getGroundHeight(pos.x, pos.y);
			if (!isOnBaseLevel(&pos) || countBaseDefensesNear(&pos, 2.5f*radius) >= 2 || !isLocationSafe(&pos, defense) ||
			    TheBuildAssistant->isLocationLegalToBuild(&pos, defense, angle,
			        BuildAssistant::TERRAIN_RESTRICTIONS|BuildAssistant::NO_OBJECT_OVERLAP, nullptr, m_player) != LBC_OK)
				continue;
			TheTerrainVisual->removeAllBibs();
			pos.z = 0;
			m_player->addToPriorityBuildList(defense->getName(), &pos, angle);
			return TRUE;
		}
	}
	TheTerrainVisual->removeAllBibs();
	return FALSE;
}

Bool AISkirmishPlayer::buildBaseDefenseAtEntrance(const ThingTemplate *defense)
{
	if (TheGameLogic->isInSinglePlayerGame() || !m_baseCenterSet)
		return FALSE;

	std::vector<std::pair<Real, Player *>> enemies;
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i) {
		Player *player = ThePlayerList->getNthPlayer(i);
		AsciiString name;
		name.format("Player_%d_Start", player->getMpStartIndex()+1);
		const Waypoint *start = TheTerrainLogic->getWaypointByName(name);
		if (start && player->isPlayerActive() && m_player->getRelationship(player->getDefaultTeam()) == ENEMIES)
			enemies.push_back(std::make_pair((Real)WWMath::Sqrt(sqr(start->getLocation()->x-m_baseCenter.x) + sqr(start->getLocation()->y-m_baseCenter.y)), player));
	}
	std::sort(enemies.begin(), enemies.end(), [](const std::pair<Real, Player *> &a, const std::pair<Real, Player *> &b) {
		return a.first != b.first ? a.first < b.first : a.second->getPlayerIndex() < b.second->getPlayerIndex();
	});

	const Int DEFENSES_PER_ENTRANCE = 3;
	const Real COVERED_RADIUS = 250.0f;
	const Real angle = defense->getPlacementViewAngle();
	const Real radius = defense->getTemplateGeometryInfo().getBoundingCircleRadius();
	for (size_t i = 0; i < enemies.size() && enemies[i].first <= enemies[0].first*1.4f; ++i) {
		Coord3D entrance, outside;
		if (!findBaseEntrance(enemies[i].second, &entrance, &outside) || countBaseDefensesNear(&entrance, COVERED_RADIUS) >= DEFENSES_PER_ENTRANCE)
			continue;

		Coord2D inward;
		inward.x = entrance.x - outside.x;
		inward.y = entrance.y - outside.y;
		inward.normalize();
		// Next to the way and a bit behind the entrance, so that the own units still get through.
		for (Real side = radius + 4*PATHFIND_CELL_SIZE_F; side <= COVERED_RADIUS*0.8f; side += 2*PATHFIND_CELL_SIZE_F) {
			for (Int k = 0; k < 6; ++k) {
				const Real behind = (k/2)*(radius + 2*PATHFIND_CELL_SIZE_F);
				const Real across = (k&1) ? -side : side;
				Coord3D pos = entrance;
				pos.x += inward.x*behind - inward.y*across;
				pos.y += inward.y*behind + inward.x*across;
				if (!wingDefenseSite(pos) || !isOnBaseLevel(&pos) || TheBuildAssistant->isLocationLegalToBuild(&pos, defense, angle,
						BuildAssistant::TERRAIN_RESTRICTIONS|BuildAssistant::NO_OBJECT_OVERLAP, nullptr, m_player) != LBC_OK)
					continue;
				TheTerrainVisual->removeAllBibs();
				pos.z = 0;
				m_player->addToPriorityBuildList(defense->getName(), &pos, angle);
				return TRUE;
			}
		}
		TheTerrainVisual->removeAllBibs();
	}
	return FALSE;
}

/**
	Build base defense structures on the front or flank of the base.
	Base defenses are placed as follows:
	m_baseCenter and m_baseRadius are calculated on map load.
	Defenses are placed along the this circle.
	Front defenses (!flank) are placed starting at the "Center" approach path.
	The first front defense is placed towards th Center path.  Number 2 is placed
	to the left of #1, #3 is placed to the right of #1, #4 is placed to the left of
	#2 and so on.  So it looks like:

												#1
									 #2 			#3
					#6  #4								 #5	  #7
		  #8																	#9

	The flank base defenses cover the "Flank" approach, and the "Backdoor" approach.
	They alternate between these two, so the first flank defense covers flank, and the second
	covers backdoor, and continue to alternate.  They cover the approach using the same
	pattern as front above.
	John A.

	*/
void AISkirmishPlayer::buildAIBaseDefenseStructure(const AsciiString &thingName, Bool flank)
{
	const ThingTemplate *tTemplate = TheThingFactory->findTemplate(thingName);
	if (tTemplate && deferBaseDefense(tTemplate))
		return;
	if (tTemplate==nullptr) {
		DEBUG_CRASH(("Couldn't find base defense structure '%s' for side %s", thingName.str(), m_player->getSide().str()));
		return;
	}
	// Without path waypoints there were no flank defenses. They may not delay the economy at the start of a match.
	if (flank && TheGameLogic->getFrame() < 3*60*LOGICFRAMES_PER_SECOND) {
		AsciiString pathLabel;
		pathLabel.format("%s%d", (m_curFlankBaseDefense&1) ? SKIRMISH_FLANK : SKIRMISH_BACKDOOR, m_player->getMpStartIndex()+1);
		if (TheTerrainLogic->getClosestWaypointOnPath(&m_baseCenter, pathLabel) == nullptr) {
			return;
		}
	}
	if ((!flank && buildBaseDefenseForward(tTemplate)) || buildBaseDefenseAtEntrance(tTemplate) || (TheGameLogic->usesWingCoordination() &&
	    (m_wingRole == WingFlank || isWingPocket()) && !m_player->getSide().startsWith("GLA"))) {
		return;
	}
	Coord3D entrance;
	const Bool atEntrance = !flank && TheGameLogic->followsAIRules(AI_RULES_FIELD_FIXES) && !TheGameLogic->isInSinglePlayerGame() &&
	    nearestEnemyEntrance(&entrance);
	do {
		AsciiString pathLabel;
		if (flank) {
			if (m_curFlankBaseDefense&1) {
				pathLabel.format("%s%d", SKIRMISH_FLANK, m_player->getMpStartIndex()+1);
			}	else {
				pathLabel.format("%s%d", SKIRMISH_BACKDOOR, m_player->getMpStartIndex()+1);
			}
		}	else {
			pathLabel.format("%s%d", SKIRMISH_CENTER, m_player->getMpStartIndex()+1);
		}

		Coord3D goalPos = m_baseCenter;
		Waypoint *way = TheTerrainLogic->getClosestWaypointOnPath( &goalPos, pathLabel );
		// GeneralsX @bugfix ClaudeCode 20/12/2026 Janis: past the first three at the entrance, the front defenses
		// faced the enemy across a cliff. They go round the way the enemy comes in.
		if (atEntrance) {
			goalPos = entrance;
		} else if (way) {
			goalPos = *way->getLocation();
		} else {
			if (flank) return;
			Region2D bounds;
			getPlayerStructureBounds(&bounds, getMyEnemyPlayerIndex());
			goalPos.x = bounds.lo.x + bounds.width()/2;
			goalPos.y = bounds.lo.y + bounds.height()/2;
		}
		Coord2D offset;
		offset.x = goalPos.x-m_baseCenter.x;
		offset.y = goalPos.y-m_baseCenter.y;
		offset.normalize();
		Real defenseDistance = m_baseRadius;
		defenseDistance += TheAI->getAiData()->m_skirmishBaseDefenseExtraDistance;
		offset.x *= defenseDistance;
		offset.y *= defenseDistance;

		Real structureRadius = tTemplate->getTemplateGeometryInfo().getBoundingCircleRadius();
		Real baseCircumference = 2*PI*defenseDistance;
		Real angleOffset = 2*PI*WWMath::Div_Safe(structureRadius*4, baseCircumference);

		Int selector;
		Real angle;
		if (flank) {
			selector = m_curFlankBaseDefense>>1;
			if (m_curFlankBaseDefense&1) {
				if (selector&1) {
					m_curLeftFlankRightDefenseAngle -= angleOffset;
					angle = m_curLeftFlankRightDefenseAngle;
				}	else {
					angle = m_curLeftFlankLeftDefenseAngle;
					m_curLeftFlankLeftDefenseAngle += angleOffset;
				}
			}	else {
				if (selector&1) {
					m_curRightFlankRightDefenseAngle -= angleOffset;
					angle = m_curRightFlankRightDefenseAngle;
				}	else {
					angle = m_curRightFlankLeftDefenseAngle;
					m_curRightFlankLeftDefenseAngle += angleOffset;
				}
			}

		} else {
			selector = m_curFrontBaseDefense;
			if (selector&1) {
				m_curFrontRightDefenseAngle -= angleOffset;
				angle = m_curFrontRightDefenseAngle;
			}	else {
				angle = m_curFrontLeftDefenseAngle;
				m_curFrontLeftDefenseAngle += angleOffset;
			}
		}

		if (angle > PI/3) break;
		Real s = WWMath::Sin(angle);
		Real c = WWMath::Cos(angle);

// TheSuperHackers @info helmutbuhler 21/04/2025 This debug mutates the code to become CRC incompatible
#if defined(RTS_DEBUG) || !RETAIL_COMPATIBLE_CRC
		DEBUG_LOG(("buildAIBaseDefenseStructure -- Angle is %f sin %f, cos %f", 180*angle/PI, s, c));
		DEBUG_LOG(("buildAIBaseDefenseStructure -- Offset is %f  %f, Final Position is %f, %f",
			offset.x, offset.y,
			offset.x*c - offset.y*s,
			offset.y*c + offset.x*s
			));
#endif
		Coord3D buildPos = m_baseCenter;
		buildPos.x += offset.x*c - offset.y*s;
		buildPos.y += offset.y*c + offset.x*s;

		/* See if we can build there. */
		Bool canBuild;
		Real placeAngle = tTemplate->getPlacementViewAngle();
		const auto isLegal = [&](const Coord3D &pos) -> Bool {
			return LBC_OK == TheBuildAssistant->isLocationLegalToBuild(&pos, tTemplate, placeAngle,
				BuildAssistant::TERRAIN_RESTRICTIONS|BuildAssistant::NO_OBJECT_OVERLAP, nullptr, m_player);
		};
		canBuild = isLegal(buildPos);
		// GeneralsX @bugfix TigerWare 16/12/2026 Around a small base, this circle is down in the open.
		if (!TheGameLogic->isInSinglePlayerGame() && !isOnBaseLevel(&buildPos)) {
			for (Real scale = 0.9f; scale > 0.35f; scale -= 0.1f) {
				Coord3D closerPos = m_baseCenter;
				closerPos.x += (buildPos.x - m_baseCenter.x)*scale;
				closerPos.y += (buildPos.y - m_baseCenter.y)*scale;
				if (isOnBaseLevel(&closerPos) && isLegal(closerPos)) {
					buildPos = closerPos;
					canBuild = true;
					break;
				}
			}
		}
		TheTerrainVisual->removeAllBibs();	// isLocationLegalToBuild adds bib feedback, turn it off.  jba.
		if (flank) {
			m_curFlankBaseDefense++;
		} else {
			m_curFrontBaseDefense++;
		}
		if (canBuild) {
			m_player->addToPriorityBuildList(thingName, &buildPos, placeAngle);
			break;
		}
	}	while (true);

}


/**
	Checks bridges along a waypoint path.  If any are destroyed, sends a dozer to fix, and returns true.
	If there is no bridge problem, returns false.
	*/
Bool AISkirmishPlayer::checkBridges(Object *unit, Waypoint *way)
{
	Coord3D unitPos = *unit->getPosition();
	AIUpdateInterface *ai = unit->getAI();
	if (!ai) return false; // no ai
	const LocomotorSet& locoSet = ai->getLocomotorSet();
	Waypoint *curWay;
	for (curWay = way; curWay; curWay = curWay->getNext()) {
		if (TheAI->pathfinder()->clientSafeQuickDoesPathExist(locoSet, &unitPos, curWay->getLocation())) {
			continue;
		}
		ObjectID brokenBridge = INVALID_ID;
		if (TheAI->pathfinder()->findBrokenBridge(locoSet, &unitPos, curWay->getLocation(), &brokenBridge)) {
			repairStructure(brokenBridge);
			return true;
		}
	}
	return false;

}


/**
	Build a specific team.  If priorityBuild, put at front of queue with priority set.
	*/
void AISkirmishPlayer::buildSpecificAITeam( TeamPrototype *teamProto, Bool priorityBuild)
{
	AIPlayer::buildSpecificAITeam(teamProto, priorityBuild);
}


/**
	Recruit a specific team, within the specific radius of the home position.
	*/
void AISkirmishPlayer::recruitSpecificAITeam(TeamPrototype *teamProto, Real recruitRadius)
{
	if (recruitRadius < 1) recruitRadius = 99999.0f;
	//
	// Create "Team in queue" based on team population
	//
	if (teamProto)
	{
		if (teamProto->getIsSingleton()) {
			Team *singletonTeam = TheTeamFactory->findTeam( teamProto->getName() );
			if (singletonTeam && singletonTeam->hasAnyObjects()) {
				AsciiString teamStr = "Unable to recruit singleton team '";
				teamStr.concat("' because team already exists.");
				TheScriptEngine->AppendDebugMessage(teamStr, false);
				return;
			}
		}
		if (!teamProto->getTemplateInfo()->m_hasHomeLocation)
		{
			AsciiString teamStr = "Error : team '";
			teamStr.concat(teamProto->getName());
			teamStr.concat("' has no Home Position (or Origin).");
			TheScriptEngine->AppendDebugMessage(teamStr, false);
		}
		// create inactive team to place members into as they are built
		// when team is complete, the team is activated
		Team *theTeam = TheTeamFactory->createInactiveTeam( teamProto->getName() );
		AsciiString teamName = teamProto->getName();
		teamName.concat(" - Recruiting.");
		TheScriptEngine->AppendDebugMessage(teamName, false);
		const TCreateUnitsInfo *unitInfo = &teamProto->getTemplateInfo()->m_unitsInfo[0];
//		WorkOrder *orders = nullptr;
		Int i;
		Int unitsRecruited = 0;
		// Recruit.
		for( i=0; i<teamProto->getTemplateInfo()->m_numUnitsInfo; i++ )
		{
			const ThingTemplate *thing = TheThingFactory->findTemplate( unitInfo[i].unitThingName );
			if (thing)
			{
				int count = unitInfo[i].maxUnits;
				while (count>0) {
					Object *unit = theTeam->tryToRecruit(thing, &teamProto->getTemplateInfo()->m_homeLocation, recruitRadius);
					if (unit)
					{
						unitsRecruited++;

						AsciiString teamStr = "Team '";
						teamStr.concat(theTeam->getPrototype()->getName());
						teamStr.concat("' recruits ");
						teamStr.concat(thing->getName());
						teamStr.concat(" from team '");
						teamStr.concat(unit->getTeam()->getPrototype()->getName());
						teamStr.concat("'");
						TheScriptEngine->AppendDebugMessage(teamStr, false);

						unit->setTeam(theTeam);

						AIUpdateInterface *ai = unit->getAIUpdateInterface();
						if (ai)
						{
#ifdef DEBUG_LOGGING
							Coord3D pos = *unit->getPosition();
							Coord3D to = teamProto->getTemplateInfo()->m_homeLocation;
							DEBUG_LOG(("Moving unit from %f,%f to %f,%f", pos.x, pos.y , to.x, to.y ));
#endif
							ai->aiMoveToPosition( &teamProto->getTemplateInfo()->m_homeLocation, CMD_FROM_AI);
						}
					} else {
						break;
					}
					count--;
				}
			}
		}
		if (unitsRecruited>0)
		{
			/* We have something to build. */
			TeamInQueue *team = newInstance(TeamInQueue);
			// Put in front of queue.
			prependTo_TeamReadyQueue(team);
			team->m_priorityBuild = false;
			team->m_workOrders = nullptr;
			team->m_frameStarted = TheGameLogic->getFrame();
			team->m_team = theTeam;
			AsciiString teamName = teamProto->getName();
			teamName.concat(" - Finished recruiting.");
			TheScriptEngine->AppendDebugMessage(teamName, false);
		}	else {
			//disband.
			if (!theTeam->getPrototype()->getIsSingleton()) {
				AIRecord::Act act(AIRecord::DID_DELETE_TEAM, theTeam);
				deleteInstance(theTeam);
				theTeam = nullptr;
			}
			AsciiString teamName = teamProto->getName();
			teamName.concat(" - Recruited 0 units, disbanding.");
			TheScriptEngine->AppendDebugMessage(teamName, false);
		}
	}
}




/**
 * Train our teams.
 */
void AISkirmishPlayer::processTeamBuilding()
{
	// select a new team
	if (selectTeamToBuild()) {
		queueUnits();
	}
}

//----------------------------------------------------------------------------------------------------------
/**
 * See if it's time to build another base building.
 */
void AISkirmishPlayer::doBaseBuilding()
{
	if (m_player->getCanBuildBase()) {
		// See if we are ready to start trying a structure.
		if (!m_readyToBuildStructure) {
			m_structureTimer--;
			if (m_structureTimer<=0) {
				m_readyToBuildStructure = true;
				m_buildDelay = 0;
			}
			if (m_structureTimer > 3*LOGICFRAMES_PER_SECOND) {
				m_structureTimer = 3*LOGICFRAMES_PER_SECOND;
			}
		}
		// This timer is to keep from banging on the logic each frame.  If something interesting
		// happens, like a building is added or a unit finished, the timers are shortcut.
		m_buildDelay--;
		if (m_buildDelay<1) {
			// GeneralsX @feature ClaudeCode 25/12/2026 Against computers one more defense at the entrance while ours are
			// worth less than the winners' share of our spending, one at a time: a planned one waits a minute at most.
			if (!m_forwardSites.empty())
				giveUpContestedForwardSites();
			if (defenseBelowShare()) {
				Int planned = 0;
				const Int worth = defenseWorth(&planned);
				if (planned <= 0 || TheGameLogic->getFrame() >= m_defenseToppedUpAt + 60u * LOGICFRAMES_PER_SECOND) {
					buildAIBaseDefense(FALSE);
					m_defenseToppedUpAt = TheGameLogic->getFrame();
					if (TheGlobalData->m_aiTrace)
						printf("GX_DEFENSE_VS_AI %u %d %d %d\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(),
						       worth, m_player->getScoreKeeper()->getTotalMoneySpent() + Int(m_armySpend));
				}
			}
			if (m_readyToBuildStructure) {
				processBaseBuilding();
			}
			if (m_buildDelay<1) {
				// processBaseBuilding may reset m_buildDelay.
				m_buildDelay = 2*LOGICFRAMES_PER_SECOND; // check again in 2 seconds.
			}
			// Note that this timer gets shortcut when a building is completed.
		}
	}
}

//----------------------------------------------------------------------------------------------------------
/**
 * See if any ready teams have finished moving to the rally point.
 */
void AISkirmishPlayer::checkReadyTeams()
{
	AIPlayer::checkReadyTeams();
}

//----------------------------------------------------------------------------------------------------------
/**
 * See if any queued teams have finished building, or have run out of time.
 */
void AISkirmishPlayer::checkQueuedTeams()
{
	AIPlayer::checkQueuedTeams();
}

//----------------------------------------------------------------------------------------------------------
/**
 * See if it is time to start another ai team building.
 */
void AISkirmishPlayer::doTeamBuilding()
{
	// See if any teams are expired.
	if (m_player->getCanBuildUnits()) {
		// See if we are ready to start trying a team.
		if (!m_readyToBuildTeam) {
			m_teamTimer--;
			if (m_teamTimer<=0) {
				m_readyToBuildTeam = true;
				m_teamDelay = 0;
			}
			if (m_teamTimer > 3*LOGICFRAMES_PER_SECOND) {
				m_teamTimer = 3*LOGICFRAMES_PER_SECOND;
			}
			// GeneralsX @feature fbraz3 01/12/2026 Spend surplus cash into combat blobs faster in Skirmish
			if (isMaverickAI() && m_player->getMoney()->countMoney() >= 3000 && m_teamTimer > LOGICFRAMES_PER_SECOND) {
				m_teamTimer = LOGICFRAMES_PER_SECOND;
			}
		}

		// This timer is to keep from banging on the logic each frame.  If something interesting
		// happens, like a building is added or a unit finished, the timers are shortcut.
		m_teamDelay--;
		if (m_teamDelay<1) {
			queueUnits(); // update the queues.
			if (m_readyToBuildTeam && !isSavingForSupplyCenter()) {
				processTeamBuilding();
			}
			m_teamDelay = 2*LOGICFRAMES_PER_SECOND; // check again in 5 seconds.
			// Note that this timer gets shortcut when a unit or building is completed.
		}
	}
}

//----------------------------------------------------------------------------------------------------------
/**
 * Perform computer-controlled player AI
 */
void AISkirmishPlayer::update()
{
	AIPlayer::update();
	if (isMaverickAI())
	{
		doSurrender();
	}
}

struct MaverickSurrenderTally
{
	Int64 value;
	Int builders;
};

static void tallyMaverickSurrender( Object *obj, void *userData )
{
	if (!obj || obj->isEffectivelyDead())
		return;
	MaverickSurrenderTally *tally = (MaverickSurrenderTally *)userData;
	tally->value += obj->getTemplate()->friend_getBuildCost();
	if (obj->isKindOf(KINDOF_DOZER))
		++tally->builders;
}

static Int64 bankForMaverickSurrender( Player *player )
{
	const Money *money = player->getMoney();
	return money->countMoney();
}

static Bool isMaverickHopeless( Player *player )
{
	MaverickSurrenderTally mine = { 0, 0 };
	player->iterateObjects(tallyMaverickSurrender, &mine);
	mine.value += bankForMaverickSurrender(player);

	Int64 strongestEnemy = 0;
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		Player *other = ThePlayerList->getNthPlayer(i);
		if (other == player || !other->isPlayableSide() || other->isPlayerObserver())
			continue;
		// A weak flank can still screen its pocket or rebuild with allied help.
		if (TheGameLogic->usesWingSupport() && player->getRelationship(other->getDefaultTeam()) == ALLIES &&
		    !other->isPlayerDead() && !TheVictoryConditions->hasSinglePlayerBeenDefeated(other))
			return FALSE;
		if (player->getRelationship(other->getDefaultTeam()) != ENEMIES)
			continue;
		if (TheVictoryConditions->hasSinglePlayerBeenDefeated(other))
			continue;
		MaverickSurrenderTally theirs = { 0, 0 };
		other->iterateObjects(tallyMaverickSurrender, &theirs);
		theirs.value += bankForMaverickSurrender(other);
		if (theirs.value > strongestEnemy)
			strongestEnemy = theirs.value;
	}

	const Bool cannotRebuild = !player->hasAnyBuildFacility() && mine.builders == 0 && mine.value < strongestEnemy;
	const Bool outweighed = mine.value * 100 < strongestEnemy * 8;
	return cannotRebuild || outweighed;
}

//----------------------------------------------------------------------------------------------------------
/**
 * GeneralsX @feature fbraz3 25/11/2026 Maverick Army types GG and surrenders when hopeless in multiplayer,
 * handing remaining funds to a living ally (adapted from CnCGeneralsZH-Reforged).
 */
void AISkirmishPlayer::doSurrender()
{
	if (m_player->isPlayerDead())
		return;

	const UnsignedInt now = TheGameLogic->getFrame();
	if (m_surrenderFrame != 0)
	{
		if (now >= m_surrenderFrame)
		{
			if (!isMaverickHopeless(m_player))
			{
				m_hopelessSinceFrame = 0;
				m_surrenderFrame = 0;
				return;
			}
			// Transfer remaining funds to a living ally before surrendering
			const UnsignedInt cash = m_player->getMoney()->countMoney();
			if (cash > 0)
			{
				for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
				{
					Player *other = ThePlayerList->getNthPlayer(i);
					if (other != m_player && other->isPlayableSide() && !other->isPlayerDead() &&
						m_player->getRelationship(other->getDefaultTeam()) == ALLIES)
					{
						{
							AIRecord::Act act(AIRecord::DID_WITHDRAW, m_player, UnsignedInt(cash));
							m_player->getMoney()->withdraw(cash);
						}
						{
							AIRecord::Act act(AIRecord::DID_DEPOSIT, other, UnsignedInt(cash));
							other->getMoney()->deposit(cash);
						}
						break;
					}
				}
			}
			m_player->killPlayer();
		}
		return;
	}

	const UnsignedInt CHECK_FRAMES = 5 * LOGICFRAMES_PER_SECOND;
	if ((now + 7 * (UnsignedInt)m_player->getPlayerIndex()) % CHECK_FRAMES != 0)
		return;
	if (!TheRecorder->isMultiplayer() || !m_player->isPlayableSide())
		return;

	const UnsignedInt EARLIEST_FRAMES = 10 * 60 * LOGICFRAMES_PER_SECOND;
	if (now < EARLIEST_FRAMES)
		return;

	if (!isMaverickHopeless(m_player))
	{
		m_hopelessSinceFrame = 0;
		return;
	}
	if (m_hopelessSinceFrame == 0)
	{
		m_hopelessSinceFrame = now;
		return;
	}
	if (now - m_hopelessSinceFrame < 60 * LOGICFRAMES_PER_SECOND)
		return;

	UnicodeString ggMsg;
	ggMsg.format(L"%s: GG", m_player->getPlayerDisplayName().str());
	TheInGameUI->message(ggMsg);
	m_surrenderFrame = now + 2 * LOGICFRAMES_PER_SECOND;
}

//----------------------------------------------------------------------------------------------------------
/**
 * Adjusts the build list to match the starting position.
 */
void AISkirmishPlayer::adjustBuildList(BuildListInfo *list)
{
	Bool foundStart = false;
	Coord3D startPos;

	// Find our command center location.
	Object *obj;
	for( obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject() )
	{

		Player *owner = obj->getControllingPlayer();
		if (owner==m_player) {
			// See if it's a command center.
			if (obj->isKindOf(KINDOF_COMMANDCENTER)) {
				foundStart = true;
				startPos = *obj->getPosition();
				AIRecord::Act act(AIRecord::DID_REMOVE_START, obj);
				m_player->onStructureUndone(obj);
				TheAI->pathfinder()->removeObjectFromPathfindMap(obj);
				TheGameLogic->destroyObject(obj);
				break;
			}
		}
	}
	if (!foundStart) {
		DEBUG_LOG(("Couldn't find starting command center for ai player."));
		return;
	}
	// Find the location of the command center in the build list.
	// GeneralsX @bugfix Codex 16/12/2026 Anchor the layout even when the Command Center is not listed first.
	BuildListInfo *commandCenter = list;
	while (commandCenter) {
		const ThingTemplate *tTemplate = TheThingFactory->findTemplate(commandCenter->getTemplateName());
		if (tTemplate && tTemplate->isKindOf(KINDOF_COMMANDCENTER)) {
			break;
		}
		commandCenter = commandCenter->getNext();
	}
	if (!commandCenter) {
		return;
	}
	const Coord3D buildPos = *commandCenter->getLocation();
	commandCenter->setInitiallyBuilt(true);
	Region3D bounds;
	TheTerrainLogic->getMaximumPathfindExtent(&bounds);
	/* calculate section of 3x3 grid:
		6 7 8
		3 4 5
		0 1 2 */

	Int gridIndex = 0;
	if (startPos.x > bounds.lo.x + bounds.width()/3) {
		gridIndex++;
	}
	if (startPos.x > bounds.lo.x + 2*bounds.width()/3) {
		gridIndex++;
	}

	if (startPos.y > bounds.lo.y + bounds.height()/3) {
		gridIndex+=3;
	}
	if (startPos.y > bounds.lo.y + 2*bounds.height()/3) {
		gridIndex+=3;
	}

	Real angle = 0;
	if (TheAI->getAiData()->m_rotateSkirmishBases) {
		switch (gridIndex) {
			case 0 : angle = 0; break;
			case 1 : angle = PI/4; break;// 45 degrees.
			case 2 : angle = PI/2; break; // 90 degrees;
			case 3 : angle = -PI/4; break; // -45 degrees.
			case 4 : angle = 0; break;
			case 5 : angle = 3*PI/4; break; // 135 degrees.
			case 6 : angle = -PI/2; break; // -90 degrees;
			case 7 : angle = -3*PI/4; break; // -135 degrees.
			case 8 : angle = PI; break; // 180 degrees.
		}
	}

	angle += 3*PI/4;

	Real s = WWMath::Sin(angle);
	Real c = WWMath::Cos(angle);

	for (BuildListInfo *cur = list; cur; cur = cur->getNext()) {
		Coord3D curPos = *cur->getLocation();
		const Real dx = curPos.x - buildPos.x;
		const Real dy = curPos.y - buildPos.y;
		curPos.x = dx*c - dy*s + startPos.x;
		curPos.y = dy*c + dx*s + startPos.y;
		cur->setLocation(curPos);
	}

}



//----------------------------------------------------------------------------------------------------------
/**
 * Find any things that build stuff & add them to the build list.  Then build any initially built
 * buildings.
 */
void AISkirmishPlayer::newMap()
{

	/* Get our proper build list. */
	AsciiString mySide = m_player->getSide();
	DEBUG_LOG(("AI Player side is %s", mySide.str()));
	const AISideBuildList *build = TheAI->getAiData()->m_sideBuildLists;
	while (build) {
		if (build->m_side == mySide) {
			BuildListInfo *buildList = build->m_buildList->duplicate();
			adjustBuildList(buildList); // adjust to  our start position.
			m_player->setBuildList(buildList);
			computeCenterAndRadiusOfBase(&m_baseCenter, &m_baseRadius);
			break;
		}
		build = build->m_next;
	}
	DEBUG_ASSERTLOG(build!=nullptr, ("Couldn't find build list for skirmish player."));

	// Build any with the initially built flag.
	for( BuildListInfo *info = m_player->getBuildList(); info; info = info->getNext() )
	{
		AsciiString name = info->getTemplateName();
		if (name.isEmpty()) continue;
		const ThingTemplate *bldgPlan = TheThingFactory->findTemplate( name );
		if (!bldgPlan) {
			DEBUG_LOG(("*** ERROR - Build list building '%s' doesn't exist.", name.str()));
			continue;
		}
		if (info->isInitiallyBuilt()) {
			buildStructureNow(bldgPlan, info);
		} else {
			info->incrementNumRebuilds(); // the initial build in the normal build list consumes a rebuild, so add one.
		}
	}
}

//----------------------------------------------------------------------------------------------------------
/**
 * Queues up a dozer.
 */
void AISkirmishPlayer::queueDozer()
{
	AIPlayer::queueDozer();
}

//----------------------------------------------------------------------------------------------------------
/**
 * Finds a dozer that isn't building or collecting resources.
 */
Object * AISkirmishPlayer::findDozer( const Coord3D *pos )
{
	return AIPlayer::findDozer(pos);
}


//----------------------------------------------------------------------------------------------------------
/**
 * Find a good spot to fire a superweapon.
 */
Bool AISkirmishPlayer::computeSuperweaponTarget(const SpecialPowerTemplate *power, Coord3D *retPos, Int playerNdx, Real weaponRadius)
{
	if (power->getSpecialPowerType() == SPECIAL_AMBUSH && keepsAmbushForKell())
		return FALSE;

	Region2D bounds;
	getPlayerStructureBounds(&bounds, playerNdx);

	if( power->getSpecialPowerType() == SPECIAL_CLUSTER_MINES || power->getSpecialPowerType() == NUKE_SPECIAL_CLUSTER_MINES )
	{
		// hackus brutus - mine the entrances to our base.
		AsciiString pathLabel;
		Int mode = GameLogicRandomValue(0, 2);
		if (mode==1) {
				pathLabel.format("%s%d", SKIRMISH_FLANK, m_player->getMpStartIndex()+1);
		}	else if (mode==2) {
				pathLabel.format("%s%d", SKIRMISH_BACKDOOR, m_player->getMpStartIndex()+1);
		}	else {
			pathLabel.format("%s%d", SKIRMISH_CENTER, m_player->getMpStartIndex()+1);
		}

		Coord3D goalPos = m_baseCenter;
		Waypoint *way = TheTerrainLogic->getClosestWaypointOnPath( &goalPos, pathLabel );
		if (way) {
			goalPos = *way->getLocation();
		} else {
			Region2D bounds;
			getPlayerStructureBounds(&bounds, getMyEnemyPlayerIndex());
			goalPos.x = bounds.lo.x + bounds.width()/2;
			goalPos.y = bounds.lo.y + bounds.height()/2;
		}
		Coord2D offset;
		offset.x = goalPos.x-m_baseCenter.x;
		offset.y = goalPos.y-m_baseCenter.y;
		offset.normalize();
		offset.x *= m_baseRadius;
		offset.y *= m_baseRadius;
		*retPos = m_baseCenter;
		retPos->x += offset.x;
		retPos->y += offset.y;
		retPos->z = TheTerrainLogic->getGroundHeight(retPos->x, retPos->y);
		return TRUE;
	}

	return AIPlayer::computeSuperweaponTarget(power, retPos, playerNdx, weaponRadius);

}

// ------------------------------------------------------------------------------------------------
/** CRC */
// ------------------------------------------------------------------------------------------------
void AISkirmishPlayer::crc( Xfer *xfer )
{

}

// ------------------------------------------------------------------------------------------------
/** Xfer method
	* Version Info;
	* 1: Initial version */
// ------------------------------------------------------------------------------------------------
void AISkirmishPlayer::xfer( Xfer *xfer )
{

	// version
	XferVersion currentVersion = 2;
	XferVersion version = currentVersion;
	xfer->xferVersion( &version, currentVersion );

	// xfer base class info
	AIPlayer::xfer( xfer );

	if( version >= 2 )
	{
		xfer->xferUnsignedInt( &m_hopelessSinceFrame );
		xfer->xferUnsignedInt( &m_surrenderFrame );
	}

	// front base defense
	xfer->xferInt( &m_curFrontBaseDefense );

	// flank base defense
	xfer->xferInt( &m_curFlankBaseDefense );

	// front left defense angle
	xfer->xferReal( &m_curFrontLeftDefenseAngle );

	// front right defense angle
	xfer->xferReal( &m_curFrontRightDefenseAngle );

	// left flank left defense angle
	xfer->xferReal( &m_curLeftFlankLeftDefenseAngle );

	// left flank right defense angle
	xfer->xferReal( &m_curLeftFlankRightDefenseAngle );

	// right flank left defense angle
	xfer->xferReal( &m_curRightFlankLeftDefenseAngle );

	// right flank right defense angle
	xfer->xferReal( &m_curRightFlankRightDefenseAngle );

}

// ------------------------------------------------------------------------------------------------
/** Load post process */
// ------------------------------------------------------------------------------------------------
void AISkirmishPlayer::loadPostProcess()
{

}

