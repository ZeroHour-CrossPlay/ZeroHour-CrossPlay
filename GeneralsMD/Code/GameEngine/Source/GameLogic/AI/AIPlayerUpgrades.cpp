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

// AIPlayerUpgrades.cpp ////////////////////////////////////////////////////////////////////////////
// GeneralsX @feature ClaudeCode 24/12/2026 Upgrades and workers as the winners of online games have them, measured in
// the replay lab (GeneralsReplayLab analysis/winners.md and upgrade_value.md: the winning team of 2428 online games).
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"
#include "Common/Upgrade.h"
#include "GameLogic/Module/UpgradeModule.h"
#include "GameLogic/Weapon.h"
#include "GameLogic/WeaponSet.h"

using namespace MaverickAI;

namespace
{
// When winners buy an upgrade, the units it improves are worth about twice its price (median of their purchases)
// and the whole army at least six times (lower quartile). One that improves no unit (Nationalism, Supply Lines,
// Fortified Structure, Satellite Hack) they buy with an army of 10-18 times its price (median of all purchases: 12).
const Real kImprovedPerPrice = 2.0f;
const Real kArmyPerPrice = 6.0f;
const Real kArmyPerPriceNoUnit = 12.0f;

// The engine's upgrade modules. Their module data all derive from UpgradeModuleData; other behaviours that react to
// upgrades keep theirs differently and are left out.
const char *const kUpgradeModules[] = {
	"ActiveShroudUpgrade", "ArmorUpgrade", "CommandSetUpgrade", "CostModifierUpgrade", "ExperienceScalarUpgrade",
	"GrantScienceUpgrade", "LocomotorSetUpgrade", "MaxHealthUpgrade", "ModelConditionUpgrade", "ObjectCreationUpgrade",
	"PassengersFireUpgrade", "PowerPlantUpgrade", "RadarUpgrade", "ReplaceObjectUpgrade", "StatusBitsUpgrade",
	"StealthUpgrade", "SubObjectsUpgrade", "UnpauseSpecialPowerUpgrade", "WeaponBonusUpgrade", "WeaponSetUpgrade",
};

Bool modulesTriggeredBy(const ThingTemplate *tmpl, const UpgradeMaskType &mask)
{
	const ModuleInfo &info = tmpl->getBehaviorModuleInfo();
	for (Int i = 0; i < info.getCount(); ++i)
	{
		const AsciiString name = info.getNthName(i);
		Bool upgradeModule = FALSE;
		for (size_t k = 0; k < ARRAY_SIZE(kUpgradeModules) && !upgradeModule; ++k)
			upgradeModule = name == kUpgradeModules[k];
		const ModuleData *data = upgradeModule ? info.getNthData(i) : nullptr;
		if (!data)
			continue;
		UpgradeMaskType activation, conflicting;
		static_cast<const UpgradeModuleData *>(data)->m_upgradeMuxData.getUpgradeActivationMasks(activation, conflicting);
		if (activation.testForAny(mask))
			return TRUE;
	}
	return FALSE;
}

// Infantry, vehicles and aircraft that fight: not buildings, builders or supply gatherers.
Bool isArmy(const ThingTemplate *tmpl)
{
	return !tmpl->isKindOf(KINDOF_STRUCTURE) && !tmpl->isKindOf(KINDOF_DOZER) && !tmpl->isKindOf(KINDOF_HARVESTER) &&
	    (tmpl->isKindOf(KINDOF_INFANTRY) || tmpl->isKindOf(KINDOF_VEHICLE) || tmpl->isKindOf(KINDOF_AIRCRAFT));
}
}

Bool AIPlayer::plansOwnUpgrades() const
{
	return TheGameLogic->followsAIRules(AI_RULES_UPGRADES_THAT_PAY) && isMaverickAI() && !TheGameLogic->isInSinglePlayerGame();
}

// An upgrade improves a unit when one of its own upgrade modules, or one of the shots its weapons fire (Laser Guided
// Missiles, AP Rockets: the missile is upgraded, not the Raptor), reacts to it.
Bool AIPlayer::improvedBy(const ThingTemplate *unit, const UpgradeTemplate *upgrade)
{
	const std::pair<const ThingTemplate *, const UpgradeTemplate *> key(unit, upgrade);
	std::map<std::pair<const ThingTemplate *, const UpgradeTemplate *>, Bool>::const_iterator known = m_improvedBy.find(key);
	if (known != m_improvedBy.end())
		return known->second;
	const UpgradeMaskType &mask = upgrade->getUpgradeMask();
	Bool improved = modulesTriggeredBy(unit, mask);
	const WeaponTemplateSetVector &sets = unit->getWeaponTemplateSets();
	for (size_t s = 0; s < sets.size() && !improved; ++s)
		for (Int slot = 0; slot < WEAPONSLOT_COUNT && !improved; ++slot)
		{
			const WeaponTemplate *weapon = sets[s].getNth(WeaponSlotType(slot));
			const ThingTemplate *shot = weapon ? weapon->getProjectileTemplate() : nullptr;
			improved = shot && modulesTriggeredBy(shot, mask);
		}
	m_improvedBy[key] = improved;
	return improved;
}

// Whether an upgrade is for some unit of our army at all; if not (Supply Lines, Nationalism, Fortified Structure,
// Worker Shoes), only the army's size decides. Our units are those on the menus of the buildings our own builders can
// put down: a unit's declared side cannot tell (the Infantry General's Gattling Tank says Tank General).
Bool AIPlayer::improvesArmy(const UpgradeTemplate *upgrade)
{
	std::map<const UpgradeTemplate *, Bool>::const_iterator known = m_improvesArmy.find(upgrade);
	if (known != m_improvesArmy.end())
		return known->second;
	if (m_factionUnits.empty())
	{
		const Object *builder = nullptr;
		for (const Object *o = TheGameLogic->getFirstObject(); o && !builder; o = o->getNextObject())
			if (o->getControllingPlayer() == m_player && !o->isEffectivelyDead() && o->isKindOf(KINDOF_DOZER) && !isForeign(o->getTemplate()))
				builder = o;
		const CommandSet *menu = builder ? TheControlBar->findCommandSet(builder->getCommandSetString()) : nullptr;
		for (Int i = 0; menu && i < MAX_COMMANDS_PER_SET; ++i)
		{
			const CommandButton *button = menu->getCommandButton(i);
			const ThingTemplate *building = button && button->getCommandType() == GUI_COMMAND_DOZER_CONSTRUCT ? button->getThingTemplate() : nullptr;
			const CommandSet *training = building ? TheControlBar->findCommandSet(building->friend_getCommandSetString()) : nullptr;
			for (Int k = 0; training && k < MAX_COMMANDS_PER_SET; ++k)
			{
				const CommandButton *train = training->getCommandButton(k);
				const ThingTemplate *unit = train && train->getCommandType() == GUI_COMMAND_UNIT_BUILD ? train->getThingTemplate() : nullptr;
				if (unit && isArmy(unit) && std::find(m_factionUnits.begin(), m_factionUnits.end(), unit) == m_factionUnits.end())
					m_factionUnits.push_back(unit);
			}
		}
		if (m_factionUnits.empty())
			return TRUE;	// no builder to ask: the improved units decide, as for any unit upgrade
	}
	Bool any = FALSE;
	for (size_t i = 0; i < m_factionUnits.size() && !any; ++i)
		any = improvedBy(m_factionUnits[i], upgrade);
	m_improvesArmy[upgrade] = any;
	return any;
}

// Every three seconds, of the upgrades our finished buildings offer, the one the winners' measure favours most.
void AIPlayer::buyUpgradesThatPay()
{
	if (!plansOwnUpgrades())
		return;
	const UnsignedInt now = TheGameLogic->getFrame();
	if ((now + 13 * m_player->getPlayerIndex()) % (3 * LOGICFRAMES_PER_SECOND) != 0)
		return;
	const UnsignedInt cash = m_player->getMoney()->countMoney();

	// Our army by money, per unit type.
	std::vector<std::pair<const ThingTemplate *, Real> > units;
	Real army = 0.0f;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || o->isEffectivelyDead() || !isArmy(o->getTemplate()) ||
		    o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))
			continue;
		const Real value = (Real)o->getTemplate()->calcCostToBuild(m_player);
		army += value;
		size_t i = 0;
		while (i < units.size() && units[i].first != o->getTemplate())
			++i;
		if (i == units.size())
			units.push_back(std::make_pair(o->getTemplate(), 0.0f));
		units[i].second += value;
	}

	const UpgradeTemplate *best = nullptr;
	Real bestMargin = 1.0f, bestImproved = 0.0f;
	for (Object *b = TheGameLogic->getFirstObject(); b; b = b->getNextObject())
	{
		if (b->getControllingPlayer() != m_player || b->isEffectivelyDead() || !b->isKindOf(KINDOF_STRUCTURE) ||
		    b->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) || b->testStatus(OBJECT_STATUS_SOLD) || b->isDisabled() ||
		    !b->getProductionUpdateInterface())
			continue;
		const CommandSet *set = TheControlBar->findCommandSet(b->getCommandSetString());
		for (Int i = 0; set && i < MAX_COMMANDS_PER_SET; ++i)
		{
			const CommandButton *button = set->getCommandButton(i);
			const UpgradeTemplate *upgrade = button && button->getCommandType() == GUI_COMMAND_PLAYER_UPGRADE ? button->getUpgradeTemplate() : nullptr;
			if (!upgrade || upgrade->getUpgradeType() != UPGRADE_TYPE_PLAYER || m_player->hasUpgradeComplete(upgrade) ||
			    m_player->hasUpgradeInProduction(upgrade))
				continue;
			Bool sciences = TRUE;
			for (size_t s = 0; s < button->getScienceVec().size() && sciences; ++s)
				sciences = m_player->hasScience(button->getScienceVec()[s]);
			const Real price = (Real)upgrade->calcCostToBuild(m_player);
			if (!sciences || price <= 0.0f || cash < UnsignedInt(price) || army < kArmyPerPrice * price)
				continue;
			Real improved = 0.0f, margin = army / (kArmyPerPriceNoUnit * price);
			if (improvesArmy(upgrade))
			{
				for (size_t u = 0; u < units.size(); ++u)
					if (improvedBy(units[u].first, upgrade))
						improved += units[u].second;
				margin = improved / (kImprovedPerPrice * price);
			}
			if (margin >= bestMargin)
			{
				best = upgrade;
				bestMargin = margin;
				bestImproved = improved;
			}
		}
	}
	if (!best || !buildUpgrade(best->getUpgradeName()))
		return;
	if (TheGlobalData->m_aiTrace)
		printf("GX_UPGRADE_PAYS %u %d %s %d %.0f %.0f\n", now, m_player->getPlayerIndex(), best->getUpgradeName().str(),
		       best->calcCostToBuild(m_player), bestImproved, army);
}

// Supply gatherers per supply building, as the winners keep them: two for USA and China (the free one included, where
// EA's AI wants the INI's number and one more), about eight workers for each GLA Supply Stash.
Int AIPlayer::winnersGatherers(Int scripted) const
{
	if (!TheGameLogic->followsAIRules(AI_RULES_WORKERS_LIKE_WINNERS) || !isMaverickAI() || TheGameLogic->isInSinglePlayerGame())
		return scripted;
	return m_player->getSide().startsWith("GLA") ? 8 : 2;
}

// Winners with GLA put a second Supply Stash down at minute 1.8 (92% of games) and a third at 7.5 (63%).
void AIPlayer::addWinnersSupplyStash(UnsignedInt cash)
{
	if (!TheGameLogic->followsAIRules(AI_RULES_WORKERS_LIKE_WINNERS) || !isMaverickAI() || TheGameLogic->isInSinglePlayerGame() ||
	    !m_player->getSide().startsWith("GLA") || m_wingRole == WingPocket || TheGameLogic->isNoRushEconomyPhase() ||
	    hasPlannedSupplyCenter())
		return;
	const UnsignedInt now = TheGameLogic->getFrame();
	const Int wanted = now >= 450u * LOGICFRAMES_PER_SECOND ? 3 : (now >= 108u * LOGICFRAMES_PER_SECOND ? 2 : 1);
	const Int have = m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_FS_SUPPLY_CENTER), KINDOFMASK_NONE);
	if (have == 0 || have >= wanted)
		return;
	for (BuildListInfo *info = m_player->getBuildList(); info; info = info->getNext())
	{
		const ThingTemplate *tmpl = info->isSupplyBuilding() ? TheThingFactory->findTemplate(info->getTemplateName()) : nullptr;
		if (!tmpl || !tmpl->isKindOf(KINDOF_CASH_GENERATOR))
			continue;
		if (cash < UnsignedInt(tmpl->calcCostToBuild(m_player)))
			return;
		queueNextSupplyCenter();
		if (TheGlobalData->m_aiTrace)
			printf("GX_WINNERS_STASH %u %d %d %d %u %d\n", now, m_player->getPlayerIndex(), have, wanted, cash, int(hasPlannedSupplyCenter()));
		return;
	}
}
