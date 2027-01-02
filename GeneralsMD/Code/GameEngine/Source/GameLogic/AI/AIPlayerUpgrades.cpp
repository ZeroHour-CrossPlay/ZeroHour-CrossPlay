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
#include "GameLogic/Module/HordeUpdate.h"
#include "GameLogic/Module/UpgradeModule.h"
#include "GameLogic/Weapon.h"
#include "GameLogic/WeaponSet.h"
#include <algorithm>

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

// The game reads these two by name; no module of the unit names them.
Bool helpedByName(const ThingTemplate *tmpl, const UpgradeTemplate *upgrade)
{
	const char *name = upgrade->getUpgradeName().str();
	if (!strstr(name, "Nationalism") && !strstr(name, "Fanaticism"))
		return FALSE;
	const ModuleInfo &info = tmpl->getBehaviorModuleInfo();
	for (Int i = 0; i < info.getCount(); ++i)
		if (info.getNthName(i) == "HordeUpdate" && static_cast<const HordeUpdateModuleData *>(info.getNthData(i))->m_allowedNationalism)
			return TRUE;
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
	Bool improved = modulesTriggeredBy(unit, mask) ||
	    (TheGameLogic->followsAIRules(AI_RULES_INFANTRY_GENERAL_UPGRADES) && m_player->getSide() == "ChinaInfantryGeneral" && helpedByName(unit, upgrade));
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
	const UnsignedInt cash = spendableCash();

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
	const UpgradeTemplate *scan = nullptr;	// against units we cannot see
	// The Infantry General's winners buy with an army of 3-5 times the price and few units that use it yet.
	const Bool infantryGeneral = TheGameLogic->followsAIRules(AI_RULES_INFANTRY_GENERAL_UPGRADES) && m_player->getSide() == "ChinaInfantryGeneral";
	const Real armyPerPrice = infantryGeneral ? 4.0f : kArmyPerPrice;
	const Real improvedPerPrice = infantryGeneral ? 0.5f : kImprovedPerPrice;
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
			if (m_invisibleAttacks >= 3 && sciences && strstr(upgrade->getUpgradeName().str(), "GLARadarVanScan") && cash >= UnsignedInt(price))
			{
				if (std::any_of(units.begin(), units.end(), [](const std::pair<const ThingTemplate *, Real> &u) { return isRadarVan(u.first); }))
					scan = upgrade;
				continue;
			}
			if (!sciences || price <= 0.0f || cash < UnsignedInt(price) || army < (wantsStyleUpgrade(upgrade) ? 4.0f : armyPerPrice) * price || notWorthBuying(upgrade))
				continue;
			Real improved = 0.0f, margin = army / (kArmyPerPriceNoUnit * price);
			if (improvesArmy(upgrade))
			{
				for (size_t u = 0; u < units.size(); ++u)
					if (improvedBy(units[u].first, upgrade))
						improved += units[u].second;
				margin = improved / ((wantsStyleUpgrade(upgrade) ? 0.5f : improvedPerPrice) * price);
			}
			if (margin >= bestMargin)
			{
				best = upgrade;
				bestMargin = margin;
				bestImproved = improved;
			}
		}
	}
	if (scan)
		best = scan;
	if (!best || !buildUpgrade(best->getUpgradeName()))
		return;
	if (TheGlobalData->m_aiTrace)
		printf("GX_UPGRADE_PAYS %u %d %s %d %.0f %.0f\n", now, m_player->getPlayerIndex(), best->getUpgradeName().str(),
		       best->calcCostToBuild(m_player), bestImproved, army);
}

Bool AIPlayer::notWorthBuying(const UpgradeTemplate *upgrade) const
{
	// Only the player's button needs this upgrade.
	if (TheGameLogic->followsAIRules(AI_RULES_INFANTRY_GENERAL_UPGRADES) && strstr(upgrade->getUpgradeName().str(), "ChinaNeutronShells"))
		return TRUE;
	return TheGameLogic->followsAIRules(AI_RULES_FLASH_BANGS_VS_INFANTRY) &&
	    strstr(upgrade->getUpgradeName().str(), "AmericaRangerFlashBangGrenade") && !needsFlashBangs();
}

// Flash-Bangs win more against armies of 40% infantry or more, and less against fewer.
Bool AIPlayer::needsFlashBangs() const
{
	const Int me = m_player->getPlayerIndex();
	Bool pathfinder = FALSE;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->isEffectivelyDead())
			continue;
		if (o->getControllingPlayer() == m_player)
			pathfinder |= strstr(o->getTemplate()->getName().str(), "InfantryPathfinder") != nullptr;
		else if (m_player->getRelationship(o->getTeam()) == ENEMIES && maverickOccupiedGarrison(o) && maverickKnowsAbout(o, me))
		{
			if (TheGlobalData->m_aiTrace)
				printf("GX_FLASH_WHY %u %d garrison %s\n", TheGameLogic->getFrame(), me, o->getTemplate()->getName().str());
			return TRUE;
		}
	}
	// A few soldiers, which every opening has, and those of Stinger Sites do not count.
	Real infantry = 0.0f, army = 0.0f;
	for (const ArmySighting &seen : m_sightings)
	{
		const Object *o = seen.id == INVALID_ID ? nullptr : TheGameLogic->findObjectByID(seen.id);
		if (!o || strstr(o->getTemplate()->getName().str(), "StingerSoldier"))
			continue;
		army += seen.value;
		infantry += (seen.kinds & SEEN_INFANTRY) ? seen.value : 0.0f;
	}
	const Bool wanted = !pathfinder && infantry >= 3000.0f && infantry >= 0.4f * army;
	if (wanted && TheGlobalData->m_aiTrace)
		printf("GX_FLASH_WHY %u %d infantry %.0f %.0f\n", TheGameLogic->getFrame(), me, infantry, army);
	return wanted;
}

// Supply gatherers per supply building, as the winners keep them: two for USA and China (the free one included, where
// EA's AI wants the INI's number and one more), about eight workers for each GLA Supply Stash.
Int AIPlayer::winnersGatherers(Int scripted) const
{
	if (!TheGameLogic->followsAIRules(AI_RULES_WORKERS_LIKE_WINNERS) || !isMaverickAI() || TheGameLogic->isInSinglePlayerGame())
		return scripted;
	return m_player->getSide().startsWith("GLA") ? 8 : 2;
}

// The opening workers top players buy (AI_RULES_WORKER_CAP): USA and China one dozer more than the first and two
// gatherers per supply building, GLA 15 workers, during the first three minutes.
Bool AIPlayer::workerCapReached(const ThingTemplate *worker) const
{
	if (!worker || !TheGameLogic->followsAIRules(AI_RULES_WORKER_CAP) || !isMaverickAI() || TheGameLogic->isInSinglePlayerGame() ||
	    TheGameLogic->getFrame() >= 180u * LOGICFRAMES_PER_SECOND || m_player->getMoney()->countMoney() >= 20000)
		return false;	// with high start money a builder costs no army
	const Bool dozer = worker->isKindOf(KINDOF_DOZER);
	const Bool gatherer = worker->isKindOf(KINDOF_HARVESTER);
	if (!dozer && !gatherer)
		return false;
	if (dozer && gatherer)
		return m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_DOZER), KINDOFMASK_NONE) >= 15;
	if (dozer)
		return m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_DOZER), KINDOFMASK_NONE) + (const_cast<AIPlayer *>(this)->dozerInQueue() ? 1 : 0) >= 2;
	const Int supplies = m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_FS_SUPPLY_CENTER), KINDOFMASK_NONE);
	return m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_HARVESTER), MAKE_KINDOF_MASK(KINDOF_DOZER)) >= 2 * max(supplies, 1);
}

// Until the first War Factory stands, only power, supplies, one Barracks and an Airfield go before it.
Bool AIPlayer::holdForFirstFactory(const ThingTemplate *plan) const
{
	if (!plan || !TheGameLogic->followsAIRules(AI_RULES_WORKER_CAP) || !isMaverickAI() || TheGameLogic->isInSinglePlayerGame() ||
	    TheGameLogic->getFrame() >= 180u * LOGICFRAMES_PER_SECOND || plan->isKindOf(KINDOF_FS_WARFACTORY) ||
	    plan->isKindOf(KINDOF_FS_POWER) || plan->isKindOf(KINDOF_FS_SUPPLY_CENTER) || plan->isKindOf(KINDOF_CASH_GENERATOR) ||
	    plan->isKindOf(KINDOF_FS_AIRFIELD) || plan->isKindOf(KINDOF_COMMANDCENTER) ||
	    m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_FS_WARFACTORY), KINDOFMASK_NONE) > 0 ||
	    m_player->getMoney()->countMoney() >= 20000)
		return false;
	return !plan->isKindOf(KINDOF_FS_BARRACKS) || m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_FS_BARRACKS), KINDOFMASK_NONE) > 0;
}

Bool AIPlayer::teamBreaksWorkerCap(const TeamPrototype *proto) const
{
	const TeamTemplateInfo *plan = proto ? proto->getTemplateInfo() : nullptr;
	for (Int i = 0; plan && i < plan->m_numUnitsInfo; ++i)
		if (workerCapReached(TheThingFactory->findTemplate(plan->m_unitsInfo[i].unitThingName)))
			return true;
	return false;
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

// GeneralsX @feature ClaudeCode 24/12/2026 Janis: income as the winners online grow it. The minute, in tenths, by which
// the winners had bought their n-th Supply Drop Zone or Black Market, and their n-th Hacker (medians of the winning
// players of online games that lasted 15 minutes or more).
static const UnsignedInt kIncomeStructureTenths[] = { 71, 82, 93, 104, 112, 120, 128, 136 };
static const UnsignedInt kHackerTenths[] = { 65, 68, 72, 76, 80, 83, 87, 90, 94, 98, 105, 112, 120, 130 };
// Top players in games of 25 minutes or more: minute of the n-th hacker, Supply Drop Zone and Black Market.
static const UnsignedInt kHackerTenthsLong[] = { 60, 63, 67, 71, 76, 79, 83, 86, 91, 95, 97, 100, 103, 106, 108, 110, 113, 116,
	118, 121, 124, 126, 129, 131, 132, 134, 136, 140, 140, 141, 142, 144, 148, 153, 155, 158, 161, 162 };
static const UnsignedInt kDropZoneTenthsLong[] = { 71, 84, 94, 112, 117, 127, 135, 140, 147 };
static const UnsignedInt kBlackMarketTenthsLong[] = { 69, 78, 88, 98, 109, 118, 124, 134, 140, 140, 151, 154, 160, 161, 168 };

// How many of them the winners had bought by now; 0 under older rules.
Int AIPlayer::winnersIncomeDue(Bool hackers) const
{
	if (!TheGameLogic->followsAIRules(AI_RULES_INCOME_LIKE_WINNERS) || !isMaverickAI() || TheGameLogic->isInSinglePlayerGame())
		return 0;
	// Saving is safe behind the defenses, which older rules only built against computers.
	if (TheGameLogic->followsAIRules(AI_RULES_DEFENSE_VS_AI) && !TheGameLogic->followsAIRules(AI_RULES_DEFENSE_VS_PEOPLE) && !facesOnlyComputers())
		return 0;
	const UnsignedInt *at = hackers ? kHackerTenths : kIncomeStructureTenths;
	Int count = hackers ? Int(sizeof(kHackerTenths) / sizeof(kHackerTenths[0])) :
		Int(sizeof(kIncomeStructureTenths) / sizeof(kIncomeStructureTenths[0]));
	if (TheGameLogic->followsAIRules(AI_RULES_LONG_GAME_INCOME))
	{
		if (hackers)
		{
			at = kHackerTenthsLong;
			count = Int(sizeof(kHackerTenthsLong) / sizeof(kHackerTenthsLong[0]));
		}
		else if (m_player->getSide().startsWith("GLA"))
		{
			at = kBlackMarketTenthsLong;
			count = Int(sizeof(kBlackMarketTenthsLong) / sizeof(kBlackMarketTenthsLong[0]));
		}
		else
		{
			at = kDropZoneTenthsLong;
			count = Int(sizeof(kDropZoneTenthsLong) / sizeof(kDropZoneTenthsLong[0]));
		}
	}
	const UnsignedInt now = TheGameLogic->getFrame();
	Int due = 0;
	while (due < count && now >= at[due] * 6u * LOGICFRAMES_PER_SECOND)
		++due;
	// The first Supply Drop Zone follows the Strategy Center, whenever that stands.
	if (due == 0 && !hackers && humveesHold())
		due = m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_FS_STRATEGY_CENTER), KINDOFMASK_NONE) > 0;
	return due;
}

// The money left once the price of the income we are saving for is kept back.
UnsignedInt AIPlayer::spendableCash() const
{
	const UnsignedInt cash = m_player->getMoney()->countMoney();
	const UnsignedInt held = UnsignedInt(max(0, m_winnersIncomeHold) + max(0, m_claimHold) + max(0, m_stolenPlantHold) + max(0, m_tunnelHold) + max(0, m_captureResearchHold) + max(0, m_heavyTankHold) + max(0, m_styleHold));
	return cash > held ? cash - held : 0;
}

// Winners invest while they are not behind: TRUE while our army and our allies' are worth at least the enemy army we
// have seen. A unit seen once is counted until it dies, as a player remembers it after it leaves his sight.
Bool AIPlayer::armyCoversKnownEnemies()
{
	const Int me = m_player->getPlayerIndex();
	Int ours = 0;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		const Player *owner = o->getControllingPlayer();
		if (!owner || o->isEffectivelyDead() || !o->isKindOf(KINDOF_CAN_ATTACK) || o->isKindOf(KINDOF_STRUCTURE) ||
		    o->isKindOf(KINDOF_DOZER) || o->isKindOf(KINDOF_HARVESTER))
			continue;
		if (owner == m_player || m_player->getRelationship(o->getTeam()) == ALLIES)
			ours += o->getTemplate()->calcCostToBuild(owner);
		else if (m_player->getRelationship(o->getTeam()) == ENEMIES && !o->isContained() && maverickKnowsAbout(o, me))
		{
			std::vector<ObjectID>::iterator at = std::lower_bound(m_seenEnemyUnits.begin(), m_seenEnemyUnits.end(), o->getID());
			if (at == m_seenEnemyUnits.end() || *at != o->getID())
				m_seenEnemyUnits.insert(at, o->getID());
		}
	}
	Int theirs = 0;
	std::vector<ObjectID> alive;
	for (ObjectID id : m_seenEnemyUnits)
	{
		const Object *o = TheGameLogic->findObjectByID(id);
		if (!o || o->isEffectivelyDead() || m_player->getRelationship(o->getTeam()) != ENEMIES)
			continue;
		alive.push_back(id);
		theirs += o->getTemplate()->calcCostToBuild(o->getControllingPlayer());
	}
	m_seenEnemyUnits.swap(alive);
	return ours >= theirs;
}

// TRUE when building this has to leave the money kept for income in the bank: everything but income and power.
Bool AIPlayer::keepsIncomeHold(const ThingTemplate *tmpl) const
{
	if (m_styleHeldKind != KINDOF_INVALID && tmpl && tmpl->isKindOf(KindOfType(m_styleHeldKind)))
		return FALSE;
	if (m_mostNeeded && tmpl == m_mostNeeded)
		return FALSE;
	const Bool oilHold = m_captureResearchHold > 0 && tmpl && !tmpl->isKindOf(KINDOF_FS_SUPPLY_CENTER);
	return (m_winnersIncomeHold > 0 || m_claimHold > 0 || m_stolenPlantHold > 0 || m_tunnelHold > 0 || m_heavyTankHold > 0 || m_styleHold > 0 || oilHold) && tmpl && tmpl != m_winnersHeldBuilding && !tmpl->isKindOf(KINDOF_FS_SUPPLY_DROPZONE) && !tmpl->isKindOf(KINDOF_FS_BLACK_MARKET) &&
	    !tmpl->isKindOf(KINDOF_FS_INTERNET_CENTER) && !tmpl->isKindOf(KINDOF_CASH_GENERATOR) && !tmpl->isKindOf(KINDOF_FS_POWER) &&
	    !(tmpl->isKindOf(KINDOF_FS_BASE_DEFENSE) && (defenseBelowShare() || expansionDefenseOrdered()));
}

// TRUE unless training this would spend the money kept for income; workers and Hackers are income themselves.
Bool AIPlayer::trainsBesideIncomeHold(const ThingTemplate *unit) const
{
	if (!unit || unit->isKindOf(KINDOF_DOZER) || unit->isKindOf(KINDOF_HARVESTER) || unit->isKindOf(KINDOF_MONEY_HACKER))
		return TRUE;
	if (m_styleMainUnit && unit != m_styleMainUnit && !unit->isKindOf(KINDOF_INFANTRY) &&
	    !(isRadarVan(unit) && TheGameLogic->followsAIRules(AI_RULES_STYLE_BUILDS_AT_PRICE)) &&
	    !(strstr(unit->getName().str(), "TankAvenger") && TheGameLogic->followsAIRules(AI_RULES_AVENGERS_WITH_ARMY)) &&
	    unit->isKindOf(KINDOF_AIRCRAFT) == m_styleMainUnit->isKindOf(KINDOF_AIRCRAFT))
		return FALSE;
	if (m_oilCapturersFirst && unit->isKindOf(KINDOF_INFANTRY) && !isOilCapturerType(unit))
		return FALSE;
	// Leave the first War Factory's price.
	if (unit->isKindOf(KINDOF_INFANTRY) && factoryComesNext() && !(isOilCapturerType(unit) && oilCapturersMissing() > 0))
	{
		Int factory = 2000;
		for (BuildListInfo *info = m_player->getBuildList(); info; info = info->getNext())
		{
			const ThingTemplate *t = TheThingFactory->findTemplate(info->getTemplateName());
			if (t && t->isKindOf(KINDOF_FS_WARFACTORY))
			{
				factory = t->calcCostToBuild(m_player);
				break;
			}
		}
		if (spendableCash() < UnsignedInt(unit->calcCostToBuild(m_player) + factory))
			return FALSE;
	}
	if (m_captureResearchHold > 0 && isOilCapturerType(unit) && oilCapturersMissing() > 0)
		return TRUE;
	// A defense we planned below the winners' share is bought before more units.
	// It waits a minute at most, should the site never let it be built.
	Int planned = 0;
	if ((m_defenseToppedUpAt && TheGameLogic->getFrame() < m_defenseToppedUpAt + 60u * LOGICFRAMES_PER_SECOND && defenseBelowShare()) ||
	    expansionDefenseOrdered())
		defenseWorth(&planned);
	if (m_winnersIncomeHold <= 0 && m_claimHold <= 0 && m_stolenPlantHold <= 0 && m_tunnelHold <= 0 && m_captureResearchHold <= 0 && m_heavyTankHold <= 0 && m_styleHold <= 0 && planned <= 0)
		return TRUE;
	return spendableCash() >= UnsignedInt(unit->calcCostToBuild(m_player) + planned);
}

// GeneralsX @feature ClaudeCode 25/12/2026 Janis: against computers, people who won built more defenses than against
// people, because the AI attacks into them.
Bool AIPlayer::keepsDefenseShare() const
{
	if (!TheGameLogic->followsAIRules(AI_RULES_DEFENSE_VS_AI) || !isMaverickAI() || TheGameLogic->isInSinglePlayerGame() || !m_baseCenterSet)
		return FALSE;
	if (!TheGameLogic->followsAIRules(AI_RULES_DEFENSE_VS_PEOPLE))
		return !isRushAI() && facesOnlyComputers();
	return !isRushAI() || TheGameLogic->getFrame() >= 360u * LOGICFRAMES_PER_SECOND || rushIsStalled(m_player);
}

Bool AIPlayer::facesOnlyComputers() const
{
	Bool any = FALSE;
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		Player *other = ThePlayerList->getNthPlayer(i);
		if (other == m_player || !other->isPlayableSide() || !other->isPlayerActive() ||
		    m_player->getRelationship(other->getDefaultTeam()) != ENEMIES)
			continue;
		if (other->getPlayerType() != PLAYER_COMPUTER)
			return FALSE;
		any = TRUE;
	}
	return any;
}

// GeneralsX @feature ClaudeCode 27/12/2026 Janis: forward defenses and an earlier first defense held Hard off, in team
// games most; in a fair 1v1 they lost head-to-head 17:22, the money missing in the army.
Bool AIPlayer::forwardDefensesPay() const
{
	Int enemies = 0;
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		Player *other = ThePlayerList->getNthPlayer(i);
		// An empty slot of the map counts as active and as an enemy, but plays no game.
		if (other == m_player || !other->isPlayableSide() || !other->isPlayerActive() || !other->hasAnyObjects())
			continue;
		const Relationship r = m_player->getRelationship(other->getDefaultTeam());
		if (r == ALLIES)
			return TRUE;
		if (r != ENEMIES)
			continue;
		if (other->getPlayerType() == PLAYER_COMPUTER && other->allowsAICheats())
			return TRUE;
		++enemies;
	}
	return enemies > 1;
}

// The price of our base defenses standing or being built; planned, if given, receives the price of one planned and not
// yet started (the skirmish plan lists several ahead, which do not defend yet). A Tunnel Network is a transport first
// and does not count.
Int AIPlayer::defenseWorth(Int *planned) const
{
	Int worth = 0;
	if (planned)
		*planned = 0;
	for (BuildListInfo *info = m_player->getBuildList(); info; info = info->getNext())
	{
		const ThingTemplate *t = TheThingFactory->findTemplate(info->getTemplateName());
		if (!t || !t->isKindOf(KINDOF_FS_BASE_DEFENSE) || maverickTemplateHasModule(t, "TunnelContain"))
			continue;
		const Object *o = info->getObjectID() != INVALID_ID ? TheGameLogic->findObjectByID(info->getObjectID()) : nullptr;
		if (o && !o->isEffectivelyDead())
			worth += t->calcCostToBuild(m_player);
		else if (!o && planned && !*planned && info->isPriorityBuild() && info->isBuildable())
			*planned = t->calcCostToBuild(m_player);
	}
	return worth;
}

// A Black Market, a Supply Drop Zone or a few Hackers: money that goes on when the supplies are gone.
Bool AIPlayer::hasLastingIncome() const
{
	return m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_FS_BLACK_MARKET), KINDOFMASK_NONE) > 0 ||
	    m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_FS_SUPPLY_DROPZONE), KINDOFMASK_NONE) > 0 ||
	    m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_MONEY_HACKER), KINDOFMASK_NONE) >= 4;
}

// Janis: USA saves most easily, as three Humvees with an ambulance hold off a lot more than they cost.
Bool AIPlayer::humveesHold() const
{
	if (!TheGameLogic->followsAIRules(AI_RULES_DEFENSE_VS_PEOPLE) || !isMaverickAI() || isRushAI() || !m_player->getSide().startsWith("America"))
		return FALSE;
	Int humvees = 0;
	for (const Object *o = TheGameLogic->getFirstObject(); o && humvees < 3; o = o->getNextObject())
		humvees += o->getControllingPlayer() == m_player && !o->isEffectivelyDead() && isHumvee(o->getTemplate());
	return humvees >= 3;
}

Bool AIPlayer::expansionDefenseOrdered() const
{
	return m_expansionDefenseAt && TheGameLogic->getFrame() < m_expansionDefenseAt + 60u * LOGICFRAMES_PER_SECOND;
}

Bool AIPlayer::isNextExpansionDefense(const BuildListInfo &planned) const
{
	return expansionDefenseOrdered() && wingDist(*planned.getLocation(), m_expansionDefenseSite) <= sqr(50.0f);
}

// Without lasting income an AI is broke by minute 12 and loses anyway: under pressure, too, it saves for the first three
// sources, and for more once its supplies run low.
Bool AIPlayer::incomeComesFirst() const
{
	if (!TheGameLogic->followsAIRules(AI_RULES_DEFENSE_VS_PEOPLE) || !isMaverickAI() || TheGameLogic->isInSinglePlayerGame() ||
	    TheGameLogic->getFrame() < (humveesHold() ? 150u : 300u) * LOGICFRAMES_PER_SECOND)
		return FALSE;
	return lastingIncomeSources() < 3 || suppliesLeft() < 10000;
}

// Defense share of all spending by minute 8-15 for the winners against Hard AI: USA 9-13%, China 8-9%, GLA 5-6%.
Bool AIPlayer::defenseBelowShare() const
{
	// From AI_RULES_FORWARD_DEFENSES the first goes up at 1.6 min: people who beat EA's AI placed theirs at 1.7.
	const UnsignedInt from = TheGameLogic->followsAIRules(AI_RULES_FORWARD_DEFENSES) && forwardDefensesPay() ? 95u : 120u;
	if (!keepsDefenseShare() || TheGameLogic->getFrame() < from * LOGICFRAMES_PER_SECOND)
		return FALSE;
	const AsciiString &side = m_player->getSide();
	Int percent = side.startsWith("America") ? 11 : side.startsWith("China") ? 9 : 6;
	// Every Patriot lost put the Strategy Center off, up to minute 19: half the share will do until the first income stands.
	if (TheGameLogic->followsAIRules(AI_RULES_DEFENSE_VS_PEOPLE) && TheGameLogic->getFrame() >= 240u * LOGICFRAMES_PER_SECOND && !hasLastingIncome())
		percent = (percent + 1) / 2;
	// The score keeper counts buildings and upgrades; the army is counted as the online army's shares are.
	const Real spent = Real(m_player->getScoreKeeper()->getTotalMoneySpent()) + m_armySpend;
	return Real(defenseWorth()) * 100.0f < spent * Real(percent);
}


// Idle factories train at once; those short of money wait in the list.
Bool AIPlayer::keepsFactoriesBusy() const
{
	return TheGameLogic->followsAIRules(AI_RULES_IDLE_FACTORY_UNITS) && isMaverickAI() && !TheGameLogic->isInSinglePlayerGame() &&
	    !isWingPocket() && m_baseCenterSet && !TheGameLogic->isNoRushEconomyPhase();
}

void AIPlayer::noteIdleFactory(const Object *factory)
{
	if (!factory || !keepsFactoriesBusy() || !(factory->isKindOf(KINDOF_FS_BARRACKS) || factory->isKindOf(KINDOF_FS_WARFACTORY) ||
	    factory->isKindOf(KINDOF_FS_AIRFIELD)))
		return;
	if (std::find(m_idleFactories.begin(), m_idleFactories.end(), factory->getID()) == m_idleFactories.end())
		m_idleFactories.push_back(factory->getID());
	m_idleFactoryAdded = TRUE;
}

// TRUE when the factory trains something now, or a team's order waiting for it takes it; FALSE while it waits for money.
Bool AIPlayer::trainInIdleFactory(Object *factory)
{
	ProductionUpdateInterface *pu = factory->getProductionUpdateInterface();
	if (!pu || pu->getProductionCount() > 0)
		return TRUE;
	for (DLINK_ITERATOR<TeamInQueue> it = iterate_TeamBuildQueue(); !it.done(); it.advance())
		for (WorkOrder *w = it.cur()->m_workOrders; w; w = w->m_next)
			if (w->isWaitingToBuild() && w->m_thing && TheBuildAssistant->isPossibleToMakeUnit(factory, w->m_thing) &&
			    pu->canQueueCreateUnit(w->m_thing) == CANMAKE_OK && trainsBesideIncomeHold(w->m_thing))
				return TRUE;
	const UnsignedInt free = spendableCash();
	if (free < 1000u)
		return FALSE;
	const Bool online = playsOnlineArmy();
	// GeneralsX @bugfix TigerWare 01/01/2027 Janis: after minute 10, nine of ten Rangers came from here, and no money was left for
	// an Aurora. Without a War Factory, or with money for two big units left over, they still help.
	const Bool fewUnits = online && TheGameLogic->followsAIRules(AI_RULES_NO_SPARE_UNITS);
	const Bool onlyMissing = fewUnits && free < 5000u &&
	    m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_FS_WARFACTORY), KINDOFMASK_NONE) > 0;
	const CommandSet *set = TheControlBar->findCommandSet(factory->getCommandSetString());
	const ThingTemplate *best = nullptr;
	Real bestScore = -1.0e9f;
	Bool any = FALSE;
	for (Int i = 0; set && i < MAX_COMMANDS_PER_SET; ++i)
	{
		const CommandButton *button = set->getCommandButton(i);
		const ThingTemplate *unit = button && button->getCommandType() == GUI_COMMAND_UNIT_BUILD ? button->getThingTemplate() : nullptr;
		if (!unit || !isArmy(unit) || !unit->isKindOf(KINDOF_CAN_ATTACK) || unit->isKindOf(KINDOF_MONEY_HACKER) ||
		    !m_player->canBuild(unit) || unwantedUnit(unit) || !TheBuildAssistant->isPossibleToMakeUnit(factory, unit) ||
		    pu->canQueueCreateUnit(unit) != CANMAKE_OK)
			continue;
		any = TRUE;
		const Int cost = unit->calcCostToBuild(m_player);
		if (cost <= 0 || UnsignedInt(cost) + 500u > free || !trainsBesideIncomeHold(unit))
			continue;
		Real score;
		if (online)
		{
			score = onlineArmyGap(unit);
			if ((onlyMissing || unit->isKindOf(KINDOF_AIRCRAFT)) && score <= 0.0f)
				continue;
			if (fewUnits && !onlyMissing && hasNoShare(unit))
				score -= 100.0f;
		}
		else
		{
			Int owned = 0;
			m_player->countObjectsByThingTemplate(1, &unit, TRUE, &owned);
			score = Real(owned) * Real(cost);
		}
		if (score > bestScore)
		{
			best = unit;
			bestScore = score;
		}
	}
	if (!any)
		return TRUE;	// nothing to train, not waiting for money
	if (!best || !queueMaverickDefaultTeamUnit(best, FALSE))
		return FALSE;
	if (TheGlobalData->m_aiTrace)
		printf("GX_IDLE_FILL %u %d %s %s %d %u\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), factory->getTemplate()->getName().str(),
		       best->getName().str(), best->calcCostToBuild(m_player), free);
	return pu->getProductionCount() > 0;
}

void AIPlayer::trainInIdleFactories()
{
	if (!keepsFactoriesBusy())
	{
		m_idleFactories.clear();
		return;
	}
	const UnsignedInt now = TheGameLogic->getFrame();
	Int idleWar = 0, idleBarracks = 0;
	if ((now + 7 * m_player->getPlayerIndex()) % (2 * LOGICFRAMES_PER_SECOND) == 0)
	{
		for (Object *factory = TheGameLogic->getFirstObject(); factory; factory = factory->getNextObject())
		{
			if (factory->getControllingPlayer() != m_player || factory->isEffectivelyDead() || !factory->isKindOf(KINDOF_STRUCTURE) ||
			    !(factory->isKindOf(KINDOF_FS_BARRACKS) || factory->isKindOf(KINDOF_FS_WARFACTORY) || factory->isKindOf(KINDOF_FS_AIRFIELD)) ||
			    factory->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) || factory->testStatus(OBJECT_STATUS_SOLD) || factory->isDisabled())
				continue;
			const ProductionUpdateInterface *pu = factory->getProductionUpdateInterface();
			if (!pu || pu->getProductionCount() > 0)
				continue;
			idleWar += factory->isKindOf(KINDOF_FS_WARFACTORY);
			idleBarracks += factory->isKindOf(KINDOF_FS_BARRACKS);
			noteIdleFactory(factory);
		}
	}
	const UnsignedInt free = spendableCash();
	if (!m_idleFactories.empty() && (m_idleFactoryAdded || free > m_idleFactoriesLastFreeMoney))
	{
		std::vector<ObjectID> waiting;
		for (ObjectID id : m_idleFactories)
		{
			Object *factory = TheGameLogic->findObjectByID(id);
			if (!factory || factory->isEffectivelyDead() || factory->getControllingPlayer() != m_player ||
			    factory->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) || factory->testStatus(OBJECT_STATUS_SOLD) || factory->isDisabled())
				continue;
			if (!trainInIdleFactory(factory))
				waiting.push_back(id);
		}
		m_idleFactories.swap(waiting);
		m_idleFactoryAdded = FALSE;
	}
	m_idleFactoriesLastFreeMoney = spendableCash();
	if ((now + 7 * m_player->getPlayerIndex()) % (2 * LOGICFRAMES_PER_SECOND) == 0)
		expandWithRichBank(idleWar, idleBarracks);
}

// More factories where every one of a kind is busy, and more builders.
void AIPlayer::expandWithRichBank(Int idleWar, Int idleBarracks)
{
	const UnsignedInt now = TheGameLogic->getFrame();
	const UnsignedInt cash = m_player->getMoney()->countMoney();
	// Winners have the factories for their money: ours held $10-17k from minute 5 to 10.
	const Bool sooner = TheGameLogic->followsAIRules(AI_RULES_NO_SPARE_UNITS) && playsOnlineArmy();
	if (cash < (sooner ? 8000u : 15000u) || spendableCash() < (sooner ? 5000u : 8000u) || now < 180u * LOGICFRAMES_PER_SECOND ||
	    (now / (2 * LOGICFRAMES_PER_SECOND)) % 3 != 0 ||
	    armedValueNear(m_baseCenter, max(300.0f, 1.5f * m_baseRadius), FALSE) > 0)
		return;
	const Bool richer = cash >= 25000u;
	const Int wars = m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_FS_WARFACTORY), KINDOFMASK_NONE);
	const Int barracks = m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_FS_BARRACKS), KINDOFMASK_NONE);
	const Int builders = m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_DOZER), KINDOFMASK_NONE);
	if (builders > 0 && builders < (richer ? 4 : 3) && !dozerInQueue())
		queueDozer();
	if (wars > 0 && idleWar == 0 && wars < (richer ? 4 : 3))
		queueRushStructure(KINDOF_FS_WARFACTORY, wars + 1);
	const Int airfields = m_player->countObjects(MAKE_KINDOF_MASK(KINDOF_FS_AIRFIELD), KINDOFMASK_NONE);
	// A full Airfield, four jets each, trains no Aurora.
	if (sooner && airfields > 0 && airfields < 3 && m_styleMainUnit && m_styleMainUnit->isKindOf(KINDOF_AIRCRAFT) &&
	    !m_styleMainUnit->getName().endsWith("VehicleComanche") && ownedAndQueued(m_player, m_styleMainUnit) >= 4 * airfields - 1)
		queueRushStructure(KINDOF_FS_AIRFIELD, airfields + 1);
	if (barracks > 0 && (!sooner || cash >= 15000u) && idleBarracks == 0 && barracks < (richer ? 3 : 2))
		queueRushStructure(KINDOF_FS_BARRACKS, barracks + 1);
	if (TheGlobalData->m_aiTrace)
		printf("GX_RICH_BUILD %u %d %u %d %d %d %d %d\n", now, m_player->getPlayerIndex(), cash, wars, idleWar, barracks, idleBarracks, builders);
}
