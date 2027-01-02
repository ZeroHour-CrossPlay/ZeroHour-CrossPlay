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

// AIPlayerHeavyTanks.cpp ///////////////////////////////////////////////////////////////////////
// Overlords and Emperors: saving for them, and the tower or cannon each can carry.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"
#include "Common/Upgrade.h"

using namespace MaverickAI;

// Top players' first one joins an army of about $12,000, for only a quarter one below $7,000.
Bool AIPlayer::heavyTankCanWait() const
{
	return TheGameLogic->followsAIRules(AI_RULES_ARMY_OR_INCOME) && (!isRushAI() || rushIsOver()) && (m_moneyMode.mode == AIMoneyMode::Income || ownArmyValue() < 7000);
}

// Cheaper units took every dollar before the price of one was together: top players put 15-32% into these tanks, we 1-2%.
void AIPlayer::saveForHeavyTank()
{
	if (!TheGameLogic->followsAIRules(AI_RULES_SAVE_FOR_HEAVY_TANKS) || !playsOnlineArmy() || !m_player->getSide().startsWith("China"))
		return;
	if ((TheGameLogic->getFrame() + 5 * m_player->getPlayerIndex()) % LOGICFRAMES_PER_SECOND != 0)
		return;
	m_heavyTankHold = 0;
	if (armyStyle() != 0 || TheGameLogic->followsAIRules(AI_RULES_SAVE_FOR_MAIN_UNITS))
		return;	// followArmyStyle() saves for the army's main units
	const ThingTemplate *tank = nullptr;
	Bool idle = FALSE;
	for (Object *factory = TheGameLogic->getFirstObject(); factory; factory = factory->getNextObject())
	{
		ProductionUpdateInterface *production = factory->getProductionUpdateInterface();
		if (factory->getControllingPlayer() != m_player || !production || factory->isEffectivelyDead() || !factory->isKindOf(KINDOF_FS_WARFACTORY) ||
		    factory->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) || factory->testStatus(OBJECT_STATUS_SOLD) || factory->isDisabled())
			continue;
		const CommandSet *set = TheControlBar->findCommandSet(factory->getCommandSetString());
		for (Int i = 0; set && i < MAX_COMMANDS_PER_SET; ++i)
		{
			const CommandButton *button = set->getCommandButton(i);
			const ThingTemplate *unit = button && button->getCommandType() == GUI_COMMAND_UNIT_BUILD ? button->getThingTemplate() : nullptr;
			if (!unit || !isHeavyTank(unit) || !m_player->canBuild(unit))
				continue;
			if (production->countUnitTypeInQueue(unit) > 0)
				return;
			tank = unit;
			idle = idle || production->getProductionCount() == 0;
		}
	}
	if (!tank || onlineArmyGap(tank) < 4.0f || armedValueNear(m_baseCenter, max(300.0f, 1.5f * m_baseRadius), FALSE) > 0)
		return;
	const Int price = tank->calcCostToBuild(m_player);
	if (idle && spendableCash() >= UnsignedInt(price) && queueMaverickDefaultTeamUnit(tank, FALSE))
	{
		if (TheGlobalData->m_aiTrace)
			printf("GX_HEAVY_TANK %u %d %s %.0f\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), tank->getName().str(), onlineArmyGap(tank));
		return;
	}
	if (!heavyTankCanWait())
		m_heavyTankHold = price;
}

// Top players buy as many towers as Gattling cannons, the tower first a little more often. A tank carries one of them.
void AIPlayer::fitTankAddons()
{
	if (!TheGameLogic->followsAIRules(AI_RULES_TANK_ADDONS) || !isMaverickAI() || !m_player->getSide().startsWith("China") ||
	    TheGameLogic->isInSinglePlayerGame() || (TheGameLogic->getFrame() + 11 * m_player->getPlayerIndex()) % (2 * LOGICFRAMES_PER_SECOND) != 0)
		return;
	const UpgradeTemplate *tower = TheUpgradeCenter->findUpgrade("Upgrade_ChinaOverlordPropagandaTower");
	const UpgradeTemplate *cannon = TheUpgradeCenter->findUpgrade("Upgrade_ChinaOverlordGattlingCannon");
	if (!tower || !cannon)
		return;
	Int towers = 0, cannons = 0;
	std::vector<Object *> bare;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || o->isEffectivelyDead() || !isHeavyTank(o->getTemplate()))
			continue;
		const ProductionUpdateInterface *production = o->getProductionUpdateInterface();
		const Bool ownTower = maverickTemplateHasPropagandaBehavior(o->getTemplate());
		if (o->hasUpgrade(cannon) || (production && production->isUpgradeInQueue(cannon)))
			cannons += !ownTower;
		else if (o->hasUpgrade(tower) || (production && production->isUpgradeInQueue(tower)))
			++towers;
		else if (production && production->getProductionCount() == 0)
			bare.push_back(o);
	}
	// Kept money too: an add-on comes before the next tank.
	for (Object *tank : bare)
	{
		const Bool ownTower = maverickTemplateHasPropagandaBehavior(tank->getTemplate());
		const Bool wantsCannon = ownTower || cannons < towers;
		const UpgradeTemplate *addon = wantsCannon ? cannon : tower;
		if (m_player->getMoney()->countMoney() < UnsignedInt(addon->calcCostToBuild(m_player)))
			continue;
		if (!tank->getProductionUpdateInterface()->queueUpgrade(addon))
			continue;
		if (!ownTower)
			(wantsCannon ? cannons : towers) += 1;
		if (TheGlobalData->m_aiTrace)
			printf("GX_TANK_ADDON %u %d %d %s\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), int(tank->getID()), addon->getUpgradeName().str());
	}
}
