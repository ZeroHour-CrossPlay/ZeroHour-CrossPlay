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

// AIPlayerForeignTech.cpp /////////////////////////////////////////////////////////////////////
// Stolen technology: crew empty vehicles, train a dozer at a captured Command Center or Supply
// Stash, build the other army's buildings with it and train its units there.
///////////////////////////////////////////////////////////////////////////////////////////////////

// GeneralsX @feature ClaudeCode 19/12/2026 Janis's tricks: Jarmen Kell snipes a dozer and an infantry
// takes it over, or Black Lotus captures a building that trains dozers. That dozer plants its own army's
// buildings in our base. A power plant comes first for GLA: without any power the engine builds at half
// speed (getEnergySupplyRatio is 0 with neither production nor consumption), so one power plant doubles
// GLA production. Nothing here keeps state, so saved games keep their format.

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"
#include "Common/ActionManager.h"
#include "GameLogic/Module/BattlePlanUpdate.h"

using namespace MaverickAI;

namespace
{
// America, China or GLA: the generals share most of their army's buildings and units.
Int armyOf(const AsciiString &side)
{
	return side.startsWith("America") ? 1 : side.startsWith("China") ? 2 : side.startsWith("GLA") ? 3 : 0;
}
}

Bool AIPlayer::isForeign(const ThingTemplate *tmpl) const
{
	const Int army = armyOf(tmpl->getDefaultOwningSide());
	return army && army != armyOf(m_player->getSide());
}

// A unit one of our factories can train now whose name contains namePart, how many are queued, and
// whether any of our buildings offers it at all.
const ThingTemplate *AIPlayer::buildableUnit(const char *namePart, Int *queued, Bool *offered) const
{
	const ThingTemplate *found = nullptr;
	for (Object *f = TheGameLogic->getFirstObject(); f; f = f->getNextObject())
	{
		if (f->getControllingPlayer() != m_player || f->isEffectivelyDead() || f->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))
			continue;
		ProductionUpdateInterface *pu = f->getProductionUpdateInterface();
		const CommandSet *set = pu ? TheControlBar->findCommandSet(f->getCommandSetString()) : nullptr;
		for (Int i = 0; set && i < MAX_COMMANDS_PER_SET; ++i)
		{
			const CommandButton *button = set->getCommandButton(i);
			const ThingTemplate *unit = button ? button->getThingTemplate() : nullptr;
			if (!unit || button->getCommandType() != GUI_COMMAND_UNIT_BUILD || !strstr(unit->getName().str(), namePart))
				continue;
			if (offered)
				*offered = TRUE;
			if (queued)
				*queued += pu->countUnitTypeInQueue(unit);
			if (TheBuildAssistant->canMakeUnit(f, unit) == CANMAKE_OK)
				found = unit;
		}
	}
	return found;
}

// A vehicle whose crew Jarmen Kell shot belongs to nobody until an infantry climbs in.
void AIPlayer::manEmptyVehicles()
{
	if (!TheGameLogic->followsAIRules(AI_RULES_HIT_AND_RUN) || !m_baseCenterSet)
		return;
	const UnsignedInt now = TheGameLogic->getFrame();
	if ((now + 17 * m_player->getPlayerIndex()) % (2 * LOGICFRAMES_PER_SECOND) != 0)
		return;
	const Int me = m_player->getPlayerIndex();
	// GeneralsX @bugfix ClaudeCode 20/12/2026 Janis: a crewed vehicle joins the team of the soldier who climbed in,
	// often a team of one, and drove alone into an enemy base. In the default team it joins the next attack wave.
	if (TheGameLogic->followsAIRules(AI_RULES_FIELD_FIXES))
		for (Object *v = TheGameLogic->getFirstObject(); v; v = v->getNextObject())
		{
			Team *team = v->getTeam();
			if (v->isEffectivelyDead() || v->getControllingPlayer() != m_player || !v->isKindOf(KINDOF_VEHICLE) ||
			    v->isKindOf(KINDOF_AIRCRAFT) || v->isKindOf(KINDOF_DOZER) || !v->getAI() || !team ||
			    team == m_player->getDefaultTeam() || !isForeign(v->getTemplate()))
				continue;
			Int others = 0;
			for (DLINK_ITERATOR<Object> it = team->iterate_TeamMemberList(); !it.done(); it.advance())
				others += it.cur() != v && !it.cur()->isEffectivelyDead();
			if (others)
				continue;
			// GeneralsX @tweak Codex 20/12/2026 Preserve a successful attack by a surviving captured vehicle.
			if (TheGameLogic->followsAIRules(AI_RULES_SMART_SORTIES) && v->getAI()->getCurrentVictim())
			{
				Real ours, theirs;
				localGroundPower(m_player, *v->getPosition(), 500.0f, &ours, &theirs);
				if (theirs <= ours)
					continue;
			}
			v->setTeam(m_player->getDefaultTeam());
			v->getAI()->aiIdle(CMD_FROM_AI);
			if (TheGlobalData->m_aiTrace)
				printf("GX_CREWTEAM %u %d %d %s\n", now, me, int(v->getID()), v->getTemplate()->getName().str());
		}
	for (Object *v = TheGameLogic->getFirstObject(); v; v = v->getNextObject())
	{
		// Drones of a dead owner count as unmanned too, but nobody can crew them.
		if (v->isEffectivelyDead() || !v->isKindOf(KINDOF_VEHICLE) || v->isKindOf(KINDOF_DRONE) ||
		    !v->isDisabledByType(DISABLED_UNMANNED) || !maverickKnowsAbout(v, me))
			continue;
		const Bool recoverBus = TheGameLogic->followsAIRules(AI_RULES_FAST_RAID_CREWS) &&
		    m_player->getSide().startsWith("GLA") && strstr(v->getTemplate()->getName().str(), "BattleBus");
		if (recoverBus)
		{
			Real ours, theirs;
			localGroundPower(m_player, *v->getPosition(), 400.0f, &ours, &theirs);
			if (ours < theirs * 1.25f) continue;
		}
		else if (armedValueNear(*v->getPosition(), 300.0f, FALSE) > 0) continue;
		Bool claimed = FALSE;
		Object *crew = nullptr;
		Real nearest = sqr(600.0f);
		for (Object *o = TheGameLogic->getFirstObject(); o && !claimed; o = o->getNextObject())
		{
			if (o->getControllingPlayer() != m_player || o->isEffectivelyDead() || o->isContained() || !o->getAI() ||
			    !o->isKindOf(KINDOF_INFANTRY))
				continue;
			if (o->getAI()->getEnterTarget() == v)
			{
				claimed = TRUE;
				break;
			}
			// Heroes, capturers and thieves have their own jobs.
			if ((!o->getAI()->isIdle() && !(recoverBus && wingDist(*o->getPosition(), *v->getPosition()) < sqr(250.0f))) || o->isKindOf(KINDOF_HERO) || o->isKindOf(KINDOF_REJECT_UNMANNED) || o->getID() == m_capturerID ||
			    o->getID() == m_hijackerID || isOilCapturer(o->getID()) || o->testStatus(OBJECT_STATUS_IS_USING_ABILITY))
				continue;
			const Real d = wingDist(*o->getPosition(), *v->getPosition());
			if (d < nearest && TheActionManager->canEnterObject(o, v, CMD_FROM_AI, CHECK_CAPACITY))
			{
				nearest = d;
				crew = o;
			}
		}
		// From AI_RULES_DOZER_AMBUSH a Dozer, Overlord or Emperor no soldier of ours is near: the rebels of the Rebel
		// Ambush come down beside it and climb in.
		if (!claimed && (!crew || nearest > sqr(350.0f)) && TheGameLogic->followsAIRules(AI_RULES_DOZER_AMBUSH) && isMaverickAI() &&
		    !TheGameLogic->isInSinglePlayerGame() && (v->isKindOf(KINDOF_DOZER) || strstr(v->getTemplate()->getName().str(), "Overlord") ||
		    strstr(v->getTemplate()->getName().str(), "Emperor")))
		{
			SpecialPowerModuleInterface *ambush = nullptr;
			for (Object *o = TheGameLogic->getFirstObject(); o && !ambush; o = o->getNextObject())
				if (o->getControllingPlayer() == m_player && !o->isEffectivelyDead())
				{
					SpecialPowerModuleInterface *mod = o->findSpecialPowerModuleInterface(SPECIAL_AMBUSH);
					if (mod && mod->isReady())
						ambush = mod;
				}
			if (ambush)
			{
				ambush->doSpecialPowerAtLocation(v->getPosition(), INVALID_ANGLE, CMD_FROM_AI);
				if (TheGlobalData->m_aiTrace)
					printf("GX_DOZER_AMBUSH %u %d %d %s\n", now, me, int(v->getID()), v->getTemplate()->getName().str());
				continue;
			}
		}
		if (claimed || !crew)
			continue;
		crew->getAI()->aiEnter(v, CMD_FROM_AI);
		if (TheGlobalData->m_aiTrace)
			printf("GX_CREW %u %d %d %d %s\n", now, me, int(crew->getID()), int(v->getID()), v->getTemplate()->getName().str());
	}
}

// GeneralsX @feature ClaudeCode 22/12/2026 Janis: another army's Command Center opens all of its technology, worth its
// price only with plenty of money to spare. On maps of four players and more, where captures come more often, a
// little less is enough.
static Bool spareForHq(const Player *me, const ThingTemplate *hq)
{
	Int players = 0;
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		const Player *p = ThePlayerList->getNthPlayer(i);
		if (p->isPlayableSide() && p->isPlayerActive())
			++players;
	}
	return Int(me->getMoney()->countMoney()) >= hq->calcCostToBuild(me) + (players >= 4 ? 3000 : 6000);
}

void AIPlayer::doForeignTech()
{
	if (!TheGameLogic->followsAIRules(AI_RULES_HIT_AND_RUN) || !m_baseCenterSet)
		return;
	const UnsignedInt now = TheGameLogic->getFrame();
	if ((now + 19 * m_player->getPlayerIndex()) % (3 * LOGICFRAMES_PER_SECOND) != 0)
		return;
	const Int me = m_player->getPlayerIndex();
	const Int cash = m_player->getMoney()->countMoney();
	// GLA has no power at all and builds at half speed; others only care once they run short.
	const Energy *energy = m_player->getEnergy();
	const Bool forecast = TheGameLogic->followsAIRules(AI_RULES_SMART_SORTIES);
	Int pendingPower = 0, pendingDemand = 0, reserve = 0;
	if (forecast)
		for (Object *site = TheGameLogic->getFirstObject(); site; site = site->getNextObject())
		{
			if (site->getControllingPlayer() != m_player || site->isEffectivelyDead() || !site->isKindOf(KINDOF_STRUCTURE)) continue;
			const Int power = site->getTemplate()->getEnergyProduction();
			if (site->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION))
			{
				if (power > 0) pendingPower += power;
				else pendingDemand -= power;
			}
			if (power > 0 && cash >= 5000 && energy->getConsumption() >= 10)
				reserve = max(reserve, power + site->getTemplate()->getEnergyBonus());
		}
	auto projectedPower = [&]() { return energy->getProduction() + pendingPower - energy->getConsumption() - pendingDemand; };

	// Janis: the foreign worker only puts the sites down, which takes money and a moment, and moves on;
	// our own workers at home finish them (any worker of ours may finish another army's building).
	const Bool sites = TheGameLogic->followsAIRules(AI_RULES_FOREIGN_SITES);
	const Bool homeSites = TheGameLogic->followsAIRules(AI_RULES_STOLEN_DOZER_SITES);
	Int ownWorkers = 0;
	if (homeSites)
		for (Object *d = TheGameLogic->getFirstObject(); d; d = d->getNextObject())
			ownWorkers += d->getControllingPlayer() == m_player && !d->isEffectivelyDead() && d->isKindOf(KINDOF_DOZER) &&
			    !isForeign(d->getTemplate());
	Int unfinished = 0;
	if (sites)
	{
		auto beingBuilt = [this](const Object *site) {
			for (Object *d = TheGameLogic->getFirstObject(); d; d = d->getNextObject())
			{
				DozerAIInterface *dz = d->getControllingPlayer() == m_player && !d->isEffectivelyDead() && d->getAI() ?
				    d->getAI()->getDozerAIInterface() : nullptr;
				if (dz && dz->getCurrentTask() == DOZER_TASK_BUILD && dz->getTaskTarget(DOZER_TASK_BUILD) == site->getID())
					return TRUE;
			}
			return FALSE;
		};
		for (Object *site = TheGameLogic->getFirstObject(); site; site = site->getNextObject())
		{
			if (site->getControllingPlayer() != m_player || site->isEffectivelyDead() || !site->isKindOf(KINDOF_STRUCTURE) ||
			    !site->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) || !isForeign(site->getTemplate()))
				continue;
			++unfinished;
			if (beingBuilt(site))
				continue;
			Object *finisher = nullptr;
			for (Object *d = TheGameLogic->getFirstObject(); d; d = d->getNextObject())
			{
				DozerAIInterface *dz = d->getControllingPlayer() == m_player && !d->isEffectivelyDead() && !d->isDisabled() &&
				    d->getID() != m_scudWorker && !walksToForwardTunnel(d) && (!isForeign(d->getTemplate()) || (homeSites && !ownWorkers)) && d->getAI() ?
				    d->getAI()->getDozerAIInterface() : nullptr;
				if (dz && d->getAI()->isIdle() && !dz->isAnyTaskPending() &&
				    (!finisher || wingDist(*d->getPosition(), *site->getPosition()) < wingDist(*finisher->getPosition(), *site->getPosition())))
					finisher = d;
			}
			// GeneralsX @feature ClaudeCode 22/12/2026 Janis: a worker always finishes what the foreign Dozer laid out.
			// With none idle, the nearest one that is not building takes it (one repairing or on its way somewhere).
			if (!finisher && homeSites)
				for (Object *d = TheGameLogic->getFirstObject(); d; d = d->getNextObject())
				{
					DozerAIInterface *dz = d->getControllingPlayer() == m_player && !d->isEffectivelyDead() && !d->isDisabled() &&
					    d->getID() != m_scudWorker && !walksToForwardTunnel(d) && !isForeign(d->getTemplate()) && !d->isKindOf(KINDOF_HARVESTER) && d->getAI() ?
					    d->getAI()->getDozerAIInterface() : nullptr;
					if (dz && dz->getCurrentTask() != DOZER_TASK_BUILD && dz->getTaskTarget(DOZER_TASK_BUILD) == INVALID_ID &&
					    (!finisher || wingDist(*d->getPosition(), *site->getPosition()) < wingDist(*finisher->getPosition(), *site->getPosition())))
						finisher = d;
				}
			if (finisher && TheActionManager->canResumeConstructionOf(finisher, site, CMD_FROM_AI))
			{
				finisher->getAI()->aiResumeConstruction(site, CMD_FROM_AI);
				if (TheGlobalData->m_aiTrace)
					printf("GX_FOREIGN_FINISH %u %d %d %s %d\n", now, me, int(finisher->getID()), site->getTemplate()->getName().str(), int(site->getID()));
			}
		}
	}

	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || o->isEffectivelyDead() || o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) ||
		    o->isDisabled() || !isForeign(o->getTemplate()))
			continue;
		const CommandSet *set = TheControlBar->findCommandSet(o->getCommandSetString());
		if (!set)
			continue;

		// A foreign dozer that has nothing to do builds what its army has and we do not.
		AIUpdateInterface *ai = o->getAI();
		DozerAIInterface *dozer = ai ? ai->getDozerAIInterface() : nullptr;
		if (dozer)
		{
			// From the sites rules it also leaves a site it is building for the next one, two at most at a time.
			const Bool placing = sites && dozer->getCurrentTask() == DOZER_TASK_BUILD && unfinished < 2;
			if (!placing && (dozer->isAnyTaskPending() || !ai->isIdle()))
				continue;
			// It no longer waits at its own site, so the two at a time count for the idle Dozer too.
			if (homeSites && ownWorkers && unfinished >= 2)
				continue;
			const ThingTemplate *best = nullptr;
			Int bestRank = 0;
			for (Int i = 0; i < MAX_COMMANDS_PER_SET; ++i)
			{
				const CommandButton *button = set->getCommandButton(i);
				const ThingTemplate *s = button ? button->getThingTemplate() : nullptr;
				if (!s || button->getCommandType() != GUI_COMMAND_DOZER_CONSTRUCT || s->calcCostToBuild(m_player) + 300 > cash ||
				    TheBuildAssistant->canMakeUnit(o, s) != CANMAKE_OK)
					continue;
				Int own = 0;
				m_player->countObjectsByThingTemplate(1, &s, TRUE, &own, FALSE);
				// Janis: the later technology first. The army's own power plant opens its Supply Center, that the
				// War Factory, that the Strategy Center; barracks and base defenses only later, when money is plentiful.
				const Bool later = s->calcCostToBuild(m_player) + 2500 <= cash;
				// The Air Force Supply Center is also a power plant: count it as supply.
				const Bool supply = s->isKindOf(KINDOF_FS_SUPPLY_CENTER) || s->isKindOf(KINDOF_CASH_GENERATOR);
				const Bool wantPower = forecast ? projectedPower() <= 0 || projectedPower() < reserve :
				    energy->getProduction() <= energy->getConsumption();
				// Captured builders may replenish an existing power plant type, not just unlock it once.
				const Int p = s->getEnergyProduction();
				if (forecast && p < 0 && projectedPower() + p < 0) continue;
				const Bool morePower = forecast && p > 0 && !supply && wantPower && !pendingPower;
				const Int rank = morePower ? 11 : own ? 0 :
				    s->isKindOf(KINDOF_FS_POWER) && !supply && wantPower ? 8 :
				    s->isKindOf(KINDOF_FS_WARFACTORY) ? 7 :
				    s->isKindOf(KINDOF_FS_STRATEGY_CENTER) || s->isKindOf(KINDOF_FS_TECHNOLOGY) ? 6 :
				    supply ? 5 :
				    !sites ? (s->isKindOf(KINDOF_FS_POWER) && !supply ? 0 : s->isKindOf(KINDOF_FS_AIRFIELD) ? 4 : s->isKindOf(KINDOF_FS_BARRACKS) ? 3 :
				              s->isKindOf(KINDOF_COMMANDCENTER) || !later ? 0 : 1) :	// 1.6.6
				    s->isKindOf(KINDOF_FS_POWER) && !supply ? 4 :	// even with power enough: it opens the Supply Center
				    s->isKindOf(KINDOF_FS_AIRFIELD) ? 3 :
				    !later ? 0 :
				    s->isKindOf(KINDOF_FS_BARRACKS) ? 2 : 1;
				// Janis: first that army's Command Center, then its power plant. With the home sites rules the Command
				// Center only with money to spare, the power plant first.
				const Int siteRank = !sites || own ? rank :
				    s->isKindOf(KINDOF_COMMANDCENTER) ? (homeSites && !spareForHq(m_player, s) ? rank : 10) :
				    s->isKindOf(KINDOF_FS_POWER) && !supply ? 9 :
				    s->isKindOf(KINDOF_FS_BASE_DEFENSE) ? (later ? 1 : 0) :	// Patriot and Firebase also count as technology
				    rank;
				if (siteRank > bestRank)
				{
					best = s;
					bestRank = siteRank;
				}
			}
			if (best && digTunnelNear(o, best, m_baseCenter, 220.0f, 520.0f))
			{
				// GeneralsX @feature ClaudeCode 22/12/2026 Janis: the foreign Dozer does not drive to its site; a worker of
				// ours finishes it, and the Dozer is free for the next one. Without a worker of our own it builds itself.
				if (homeSites && ownWorkers)
					dozer->cancelTask(DOZER_TASK_BUILD);
				if (TheGlobalData->m_aiTrace)
					printf("GX_FOREIGN_BUILD %u %d %d %s\n", now, me, int(o->getID()), best->getName().str());
				m_strategy = "Foreign tech";
				if (forecast)
				{
					const Int p = best->getEnergyProduction();
					if (p > 0) pendingPower += p;
					else pendingDemand -= p;
				}
				++unfinished;
			}
			continue;
		}

		// A US Strategy Center of ours: Search and Destroy, the range plan (Janis: what usually worked best).
		if (o->isKindOf(KINDOF_FS_STRATEGY_CENTER) && !TheGameLogic->followsAIRules(AI_RULES_BATTLE_PLANS) &&
		    !m_player->getBattlePlansActiveSpecific(PLANSTATUS_SEARCHANDDESTROY))
		{
			for (Int i = 0; i < MAX_COMMANDS_PER_SET; ++i)
			{
				const CommandButton *button = set->getCommandButton(i);
				if (button && button->getCommandType() == GUI_COMMAND_SPECIAL_POWER && button->getSpecialPowerTemplate() &&
				    button->getSpecialPowerTemplate()->getSpecialPowerType() == SPECIAL_CHANGE_BATTLE_PLANS &&
				    BitIsSet(button->getOptions(), OPTION_THREE))
				{
					o->doCommandButton(button, CMD_FROM_AI);
					if (TheGlobalData->m_aiTrace)
						printf("GX_FOREIGN_PLAN %u %d %d search-and-destroy\n", now, me, int(o->getID()));
					break;
				}
			}
		}

		ProductionUpdateInterface *pu = o->getProductionUpdateInterface();
		if (!pu || pu->getProductionCount() > 0)
			continue;
		// A captured Command Center or Supply Stash trains one dozer of its army.
		const ThingTemplate *dozerType = nullptr;
		const ThingTemplate *bestUnit = nullptr;
		Int bestCost = 0;
		for (Int i = 0; i < MAX_COMMANDS_PER_SET; ++i)
		{
			const CommandButton *button = set->getCommandButton(i);
			const ThingTemplate *u = button ? button->getThingTemplate() : nullptr;
			if (!u || button->getCommandType() != GUI_COMMAND_UNIT_BUILD || TheBuildAssistant->canMakeUnit(o, u) != CANMAKE_OK)
				continue;
			const Int cost = u->calcCostToBuild(m_player);
			if (u->isKindOf(KINDOF_DOZER))
			{
				Int own = 0;
				m_player->countObjectsByThingTemplate(1, &u, TRUE, &own, FALSE);
				if (!own && cash >= cost + 300)
					dozerType = u;
				continue;
			}
			// Then its best fighters while the money lasts.
			if (!u->isKindOf(KINDOF_CAN_ATTACK) || u->isKindOf(KINDOF_HARVESTER) || u->isKindOf(KINDOF_AIRCRAFT) ||
			    u->isKindOf(KINDOF_HERO) || cash < cost + 1500 || cost <= bestCost)
				continue;
			bestUnit = u;
			bestCost = cost;
		}
		const ThingTemplate *train = dozerType ? dozerType : bestUnit;
		if (train && pu->queueCreateUnit(train, pu->requestUniqueUnitID()) && TheGlobalData->m_aiTrace)
			printf("GX_FOREIGN_TRAIN %u %d %d %s %s\n", now, me, int(o->getID()), o->getTemplate()->getName().str(), train->getName().str());
	}
}

// GeneralsX @feature ClaudeCode 22/12/2026 Codex's 24 paired Hijacker games: 7 of 16 stolen Dozers were destroyed
// again, all five on Tournament Desert against USA. A stolen Dozer stops where it was taken, usually in the enemy
// base, and waited there until doForeignTech had money for a building. Now it leaves at once: out of reach of the
// known guns first, then home round them. At home doForeignTech gives it work as before.
void AIPlayer::bringStolenDozersHome()
{
	if (!TheGameLogic->followsAIRules(AI_RULES_HIJACK_KEEP_DOZER) || !m_baseCenterSet)
		return;
	const UnsignedInt now = TheGameLogic->getFrame();
	if ((now + 7 * m_player->getPlayerIndex()) % (LOGICFRAMES_PER_SECOND / 2) != 0)
		return;
	// From the home sites rules home is the base itself: beside a forward building of ours the Dozer sat idle at the
	// front until money came for its next building, and was killed there.
	const Bool baseOnly = TheGameLogic->followsAIRules(AI_RULES_STOLEN_DOZER_SITES);
	const Bool atOnce = TheGameLogic->followsAIRules(AI_RULES_DOZER_SITES_AT_ONCE);
	for (Object *d = TheGameLogic->getFirstObject(); d; d = d->getNextObject())
	{
		AIUpdateInterface *ai = d->getAI();
		// From AI_RULES_DOZER_SITES_AT_ONCE the sites go down the moment the Dozer is ours, wherever it is and whatever
		// it is doing; layHomeSites counts the sites laid out already.
		if (atOnce && ai && d->getControllingPlayer() == m_player && !d->isEffectivelyDead() && d->isKindOf(KINDOF_DOZER) &&
		    !d->isDisabled() && isForeign(d->getTemplate()) && layHomeSites(d))
			continue;
		if (d->getControllingPlayer() != m_player || d->isEffectivelyDead() || !d->isKindOf(KINDOF_DOZER) || !ai || d->isDisabled() ||
		    !isForeign(d->getTemplate()) || !ai->isIdle() ||
		    (baseOnly ? wingDist(*d->getPosition(), m_baseCenter) < sqr(1.5f * m_baseRadius) : ownGround(*d->getPosition())))
			continue;
		const Coord3D &at = *d->getPosition();
		layHomeSites(d);
		Coord3D out;
		if ((m_influence.enemyAt(at.x, at.y) > 0.0f || armedValueNear(at, 400.0f, FALSE) > 0) && fallbackPoint(d, m_baseCenter, &out))
		{
			ai->aiMoveToPosition(&out, CMD_FROM_AI);
			if (TheGlobalData->m_aiTrace)
				printf("GX_STOLEN_DOZER_OUT %u %d %d %.0f %.0f\n", now, m_player->getPlayerIndex(), int(d->getID()), out.x, out.y);
			continue;
		}
		routeMove(d, m_baseCenter);
		if (TheGlobalData->m_aiTrace)
			printf("GX_STOLEN_DOZER_HOME %u %d %d %.0f %.0f\n", now, m_player->getPlayerIndex(), int(d->getID()), at.x, at.y);
	}
}

// GeneralsX @feature ClaudeCode 22/12/2026 Janis: a stolen Dozer lays out its army's power plant at home before it
// leaves, and with money to spare its Command Center too. A site exists from the moment it is laid out, so our own
// workers finish it whether the Dozer gets home or is destroyed on the way. The Dozer then drops the build order and
// takes the safe way home instead of driving straight to the site.
Bool AIPlayer::layHomeSites(Object *dozer)
{
	if (!TheGameLogic->followsAIRules(AI_RULES_STOLEN_DOZER_SITES))
		return FALSE;
	const CommandSet *set = TheControlBar->findCommandSet(dozer->getCommandSetString());
	DozerAIInterface *dz = dozer->getAI() ? dozer->getAI()->getDozerAIInterface() : nullptr;
	if (!set || !dz)
		return FALSE;
	const ThingTemplate *plant = nullptr, *hq = nullptr;
	for (Int i = 0; i < MAX_COMMANDS_PER_SET; ++i)
	{
		const CommandButton *button = set->getCommandButton(i);
		const ThingTemplate *s = button ? button->getThingTemplate() : nullptr;
		if (!s || button->getCommandType() != GUI_COMMAND_DOZER_CONSTRUCT || TheBuildAssistant->canMakeUnit(dozer, s) != CANMAKE_OK)
			continue;
		if (s->isKindOf(KINDOF_COMMANDCENTER))
			hq = s;
		else if (s->isKindOf(KINDOF_FS_POWER) && !s->isKindOf(KINDOF_FS_SUPPLY_CENTER) && !s->isKindOf(KINDOF_CASH_GENERATOR) &&
		         s->getEnergyProduction() > 0)
			plant = s;
	}
	const Bool atOnce = TheGameLogic->followsAIRules(AI_RULES_DOZER_SITES_AT_ONCE);
	auto owned = [this, atOnce](const ThingTemplate *t) {
		Int count = 0;
		m_player->countObjectsByThingTemplate(1, &t, TRUE, &count, !atOnce);
		return count;
	};
	const UnsignedInt now = TheGameLogic->getFrame();
	Bool placed = FALSE;
	for (const ThingTemplate *site : { plant, hq })
	{
		if (!site || owned(site) || (site == hq && !atOnce && !spareForHq(m_player, hq)) ||
		    Int(m_player->getMoney()->countMoney()) < site->calcCostToBuild(m_player) + (atOnce ? 0 : 300) ||
		    !digTunnelNear(dozer, site, m_baseCenter, 220.0f, 520.0f))
			continue;
		placed = TRUE;
		if (TheGlobalData->m_aiTrace)
			printf("GX_STOLEN_DOZER_SITE %u %d %d %s %u\n", now, m_player->getPlayerIndex(), int(dozer->getID()),
			       site->getName().str(), m_player->getMoney()->countMoney());
	}
	if (placed)
		dz->cancelTask(DOZER_TASK_BUILD);
	return placed;
}

// GeneralsX @feature ClaudeCode 19/12/2026 Janis: GLA steals dozers with a Hijacker from the barracks, easier
// than with Jarmen Kell. One at a time, once an enemy dozer is known; doHijack sends it.
Bool AIPlayer::useWalkingHijack() const
{
	if (!TheGameLogic->followsAIRules(AI_RULES_WALK_HIJACK) || m_player->getSide()!="GLAStealthGeneral" ||
	    gameOpening()!=OPENING_HIJACK_RUSH || !soleEnemyHasDozers()) return FALSE;
	if (!TheGameLogic->followsAIRules(AI_RULES_RAID_PROFILE))
		return !TheGameLogic->followsAIRules(AI_RULES_TEST_TRANSPORT_SAFETY);
	// Nearby enemies can be reached before the opportunity disappears.
	// Longer starts still use a properly supported Technical.
	for (Int i=0;i<ThePlayerList->getPlayerCount();++i)
	{
		Player *p=ThePlayerList->getNthPlayer(i);
		Coord3D start;
		if (p && p!=m_player && p->isPlayableSide() && p->isPlayerActive() &&
		    m_player->getRelationship(p->getDefaultTeam())==ENEMIES &&
		    maverickStartPositionLoc(p->getMpStartIndex(),&start))
			return wingDist(start,m_baseCenter)<sqr(2200.0f);
	}
	return FALSE;
}

void AIPlayer::trainHijacker()
{
	if (!TheGameLogic->followsAIRules(AI_RULES_HIJACK_DOZERS) || !m_baseCenterSet || !m_player->getSide().startsWith("GLA"))
		return;
	const UnsignedInt now = TheGameLogic->getFrame();
	const UnsignedInt second = LOGICFRAMES_PER_SECOND;
	// GeneralsX @feature ClaudeCode 20/12/2026 Janis: America and China start with vehicle dozers, so against one of them
	// alone a hijacker is trained early and waits outside its base. Tested: in 1v1 it cost the AI far fewer command centers;
	// in team games the early 400 rarely found a dozer, so there it still waits until one has been seen.
	const Bool hunt = earlyDozerHunt();
	const Bool early = soleEnemyHasDozers() || hunt;
	if (useWalkingHijack() && now<180u*second) return; // the dedicated opening owns this order
	// Two for the early hunt at most, until minute 5 (Janis): 41 trained by minute 10 in 60 games lost 23 and took no
	// more Dozers, and by minute 10 the enemy has defenses. After it one goes again only for a Dozer seen, as before.
	if (hunt && now < (stealthDozerRaid() ? 360u : 300u) * second && m_earlyHijackers >= 2)
		return;
	// From AI_RULES_STEALTH_HIJACKERS the Stealth General, whose Hijackers walk unseen without a promotion, has one for
	// each enemy vehicle we know of that no detector covers, three at most.
	const Bool stealth = TheGameLogic->followsAIRules(AI_RULES_STEALTH_HIJACKERS) && isMaverickAI() && !TheGameLogic->isInSinglePlayerGame() &&
	    m_player->getSide() == "GLAStealthGeneral" && now >= 240u * second;
	const Int wantedThieves = stealth ? min(3, exposedHijackTargets()) : 1;
	if (now < (hunt ? 60u : early ? 90u : 240u) * second || (now + 23 * m_player->getPlayerIndex()) % (15 * second) != 0 ||
	    m_player->getMoney()->countMoney() < (early ? 600 : 1200))
		return;
	const Int me = m_player->getPlayerIndex();
	Int thievesLeft = max(1, wantedThieves);
	Bool dozerKnown = early || (stealth && wantedThieves > 0);
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->isEffectivelyDead())
			continue;
		if (o->getControllingPlayer() == m_player && o->isKindOf(KINDOF_INFANTRY) && strstr(o->getTemplate()->getName().str(), "Hijacker") &&
		    --thievesLeft <= 0)
			return;
		dozerKnown = dozerKnown || (o->isKindOf(KINDOF_DOZER) && o->isKindOf(KINDOF_VEHICLE) &&
		    m_player->getRelationship(o->getTeam()) == ENEMIES && maverickKnowsAbout(o, me));
	}
	Int queued = 0;
	const ThingTemplate *hijacker = dozerKnown ? buildableUnit("Hijacker", &queued) : nullptr;
	if (hijacker && !queued && queueMaverickDefaultTeamUnit(hijacker, FALSE))
	{
		m_earlyHijackers += hunt && now < (stealthDozerRaid() ? 360u : 300u) * second;
		if (TheGlobalData->m_aiTrace)
			printf("GX_HIJACK_TRAIN %u %d\n", now, me);
	}
}

// From AI_RULES_DOZER_AMBUSH the Rebel Ambush waits while our Jarmen Kell is out hunting, for the vehicle he empties.
Bool AIPlayer::keepsAmbushForKell() const
{
	if (!TheGameLogic->followsAIRules(AI_RULES_DOZER_AMBUSH) || !isMaverickAI() || !m_baseCenterSet)
		return FALSE;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		if (o->getControllingPlayer() == m_player && !o->isEffectivelyDead() && !o->isContained() &&
		    strstr(o->getTemplate()->getName().str(), "JarmenKell") && wingDist(*o->getPosition(), m_baseCenter) > sqr(700.0f))
			return TRUE;
	return FALSE;
}

// The price of the Power Plant a Dozer of another army lays out for us, 0 if it has none.
Int AIPlayer::stolenPlantPrice(const Object *dozer) const
{
	const CommandSet *set = TheControlBar->findCommandSet(dozer->getCommandSetString());
	for (Int i = 0; set && i < MAX_COMMANDS_PER_SET; ++i)
	{
		const CommandButton *button = set->getCommandButton(i);
		const ThingTemplate *s = button ? button->getThingTemplate() : nullptr;
		if (s && button->getCommandType() == GUI_COMMAND_DOZER_CONSTRUCT && s->isKindOf(KINDOF_FS_POWER) &&
		    !s->isKindOf(KINDOF_FS_SUPPLY_CENTER) && !s->isKindOf(KINDOF_CASH_GENERATOR) && s->getEnergyProduction() > 0)
			return s->calcCostToBuild(m_player);
	}
	return 0;
}

// GeneralsX @feature ClaudeCode 29/12/2026 Janis: the Stealth General's dozer thefts should come more often and earlier.
// In 60 games against Hard its early Hijackers waited at the enemy's next supply pile and took no Dozer before minute 8:
// Hard's Dozers worked inside its base, which an unseen Hijacker treated as guarded. For the first 6 minutes, before
// detectors are about, it waits beside the enemy's Command Center and takes a Dozer anywhere no known detector covers.
Bool AIPlayer::stealthDozerRaid() const
{
	return TheGameLogic->followsAIRules(AI_RULES_STEALTH_HIJACKERS) && isMaverickAI() && !TheGameLogic->isInSinglePlayerGame() &&
	    m_player->getSide() == "GLAStealthGeneral" && TheGameLogic->getFrame() < 360u * LOGICFRAMES_PER_SECOND && earlyDozerHunt();
}

// Janis: the Dozers work somewhere in the base, so the Hijacker looks for them rather than waiting at one spot. It walks
// from one enemy building it knows to the next, around their start position while it knows none, and goes first where
// it has not looked for the longest; a spot where it would be shot is left out. A Dozer it sees is then its target.
Bool AIPlayer::dozerSearchSpot(const Object *thief, Coord3D *spot)
{
	Coord3D base;
	if (!thief || !dozerPileSpot(&base, TRUE))
		return FALSE;
	const UnsignedInt now = TheGameLogic->getFrame();
	const Coord3D &at = *thief->getPosition();
	for (LookedAt &l : m_dozerLooks)
		if (wingDist(l.pos, at) < sqr(150.0f))
			l.frame = now;
	auto lookedAt = [&](const Coord3D &p) -> UnsignedInt
	{
		UnsignedInt last = 0;
		for (const LookedAt &l : m_dozerLooks)
			if (wingDist(l.pos, p) < sqr(200.0f) && l.frame > last)
				last = l.frame;
		return last;
	};
	std::vector<Coord3D> spots;
	const Int me = m_player->getPlayerIndex();
	for (Object *obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject())
		if (!obj->isEffectivelyDead() && obj->isKindOf(KINDOF_STRUCTURE) && m_player->getRelationship(obj->getTeam()) == ENEMIES &&
		    wingDist(*obj->getPosition(), base) < sqr(1100.0f) && MaverickAI::maverickKnowsAbout(obj, me))
			spots.push_back(*obj->getPosition());
	if (spots.size() < 3)
		for (Int i = 0; i < 6; ++i)
		{
			Coord3D p = base;
			p.x += 350.0f * Cos(i * PI / 3.0f);
			p.y += 350.0f * Sin(i * PI / 3.0f);
			spots.push_back(p);
		}
	const Coord3D *best = nullptr;
	Real bestScore = 0.0f;
	Int here = 0, danger = 0, recent = 0;
	for (const Coord3D &p : spots)
	{
		if (wingDist(p, at) < sqr(150.0f) ? ++here : raidDanger(thief, p) ? ++danger : 0)
			continue;
		const UnsignedInt last = lookedAt(p);
		if (last && now - last < 20u * LOGICFRAMES_PER_SECOND && ++recent)
			continue;
		// Longest unseen first, by 30 s steps; then the nearest.
		const Real score = (last ? Real((now - last) / (30u * LOGICFRAMES_PER_SECOND)) : 100.0f) * 10000.0f - sqrtf(wingDist(p, at));
		if (!best || score > bestScore)
		{
			best = &p;
			bestScore = score;
		}
	}
	if (!best)
	{
		if (TheGlobalData->m_aiTrace)
			printf("GX_HIJACK_NOSEARCH %u %d %d spots=%d here=%d danger=%d recent=%d\n", now, me, int(thief->getID()),
			    int(spots.size()), here, danger, recent);
		return FALSE;
	}
	*spot = *best;
	if (lookedAt(*best) == 0 && m_dozerLooks.size() < 40)
		m_dozerLooks.push_back({*best, 0u});
	return TRUE;
}

// Whether the early Hijacker would be shot at 'at' when it gets there. A base defense counts when it covers the spot and
// stands, or will by then: in the first games of the search a Gattling Cannon shot the Hijacker just as it reached the
// Dozer that had built it. Janis: Patriots are poor against infantry and only show it to others, so a detector counts
// where an armed enemy reaches the spot too.
Bool AIPlayer::raidDanger(const Object *thief, const Coord3D &at) const
{
	const Int me = m_player->getPlayerIndex();
	const Real speed = thief->getAI() ? thief->getAI()->getCurLocomotorSpeed() : 0.0f;
	const Real walk = sqrtf(wingDist(*thief->getPosition(), at)) / max(speed, 0.3f) + 3.0f * LOGICFRAMES_PER_SECOND;
	const Bool seen = detectorNear(at, 350.0f);	// HIJACK_DETECTOR_GAP in AIPlayerRetreats.cpp
	for (Object *obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject())
	{
		if (obj->isEffectivelyDead() || !obj->isKindOf(KINDOF_CAN_ATTACK) || obj->isKindOf(KINDOF_DOZER) ||
		    m_player->getRelationship(obj->getTeam()) != ENEMIES || strstr(obj->getTemplate()->getName().str(), "Patriot"))
			continue;
		const Bool building = obj->isKindOf(KINDOF_STRUCTURE);
		if ((!building && !seen) || !MaverickAI::maverickKnowsAbout(obj, me) ||
		    wingDist(*obj->getPosition(), at) >= sqr(MaverickAI::maverickAttackRange(obj) + 75.0f))
			continue;
		if (building && obj->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) &&
		    (100.0f - obj->getConstructionPercent()) * 0.01f * obj->getTemplate()->calcTimeToBuild(obj->getControllingPlayer()) > walk)
			continue;
		return TRUE;
	}
	return FALSE;
}

// From AI_RULES_EARLY_DOZER_HIJACK: GLA against any USA or China enemy, which start with vehicle Dozers.
Bool AIPlayer::earlyDozerHunt() const
{
	if (!TheGameLogic->followsAIRules(AI_RULES_EARLY_DOZER_HIJACK) || !isMaverickAI() || TheGameLogic->isInSinglePlayerGame() ||
	    !m_player->getSide().startsWith("GLA"))
		return FALSE;
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		Player *p = ThePlayerList->getNthPlayer(i);
		if (p && p != m_player && p->isPlayerActive() && p->isPlayableSide() && m_player->getRelationship(p->getDefaultTeam()) == ENEMIES &&
		    (p->getSide().startsWith("America") || p->getSide().startsWith("China")))
			return TRUE;
	}
	return FALSE;
}

// Where the early Dozer hunter waits: beside the pile nearest the nearest USA or China base, outside it, with no known
// supply building of theirs on it yet, on our side of it.
Bool AIPlayer::dozerPileSpot(Coord3D *spot, Bool atBase) const
{
	const Int me = m_player->getPlayerIndex();
	Coord3D base;
	Bool haveBase = FALSE;
	Real nearestBase = 0.0f;
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		Player *p = ThePlayerList->getNthPlayer(i);
		Coord3D start;
		if (!p || p == m_player || !p->isPlayerActive() || !p->isPlayableSide() || m_player->getRelationship(p->getDefaultTeam()) != ENEMIES ||
		    !(p->getSide().startsWith("America") || p->getSide().startsWith("China")) || !maverickStartPositionLoc(p->getMpStartIndex(), &start))
			continue;
		const Real d = wingDist(start, m_baseCenter);
		if (haveBase && d >= nearestBase)
			continue;
		haveBase = TRUE;
		nearestBase = d;
		base = start;
	}
	if (!haveBase)
		return FALSE;
	if (atBase)
	{
		*spot = base;
		return TRUE;
	}
	static const NameKeyType warehouseKey = NAMEKEY("SupplyWarehouseDockUpdate");
	const Object *best = nullptr;
	Real bestDist = 0.0f;
	for (Object *pile = TheGameLogic->getFirstObject(); pile; pile = pile->getNextObject())
	{
		if (pile->isEffectivelyDead() || !pile->isKindOf(KINDOF_SUPPLY_SOURCE) || !pile->findUpdateModule(warehouseKey))
			continue;
		const Real d = wingDist(*pile->getPosition(), base);
		if (d < sqr(400.0f) || d > sqr(1600.0f) || (best && d >= bestDist) ||
		    wingDist(*pile->getPosition(), m_baseCenter) < wingDist(*pile->getPosition(), base))
			continue;
		Bool taken = FALSE;
		for (Object *c = TheGameLogic->getFirstObject(); c && !taken; c = c->getNextObject())
			taken = c->isKindOf(KINDOF_FS_SUPPLY_CENTER) && !c->isEffectivelyDead() && m_player->getRelationship(c->getTeam()) == ENEMIES &&
			    maverickKnowsAbout(c, me) && wingDist(*c->getPosition(), *pile->getPosition()) < sqr(350.0f);
		if (taken)
			continue;
		best = pile;
		bestDist = d;
	}
	if (!best)
		return FALSE;
	*spot = maverickComputeOffsetToward(*best->getPosition(), m_baseCenter, 200.0f);
	spot->z = TheTerrainLogic->getGroundHeight(spot->x, spot->y);
	return TRUE;
}

// TRUE when the only enemy army left is America or China, which start with vehicle dozers.
Bool AIPlayer::soleEnemyHasDozers() const
{
	Int enemies = 0;
	Bool dozers = FALSE;
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		Player *p = ThePlayerList->getNthPlayer(i);
		if (!p || p == m_player || !p->isPlayerActive() || !p->isPlayableSide() || m_player->getRelationship(p->getDefaultTeam()) != ENEMIES)
			continue;
		++enemies;
		dozers = p->getSide().startsWith("America") || p->getSide().startsWith("China");
	}
	return enemies == 1 && dozers;
}

// Where an idle hijacker waits in a 1v1: outside the enemy base, on our side of it.
Bool AIPlayer::hijackerLurkSpot(Coord3D *spot) const
{
	Bool found = FALSE;
	Real best = 0.0f;
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		Player *p = ThePlayerList->getNthPlayer(i);
		Coord3D start;
		if (!p || p == m_player || !p->isPlayerActive() || !p->isPlayableSide() || m_player->getRelationship(p->getDefaultTeam()) != ENEMIES ||
		    !(p->getSide().startsWith("America") || p->getSide().startsWith("China")) || !maverickStartPositionLoc(p->getMpStartIndex(), &start))
			continue;
		const Real d = wingDist(start, m_baseCenter);
		if (found && d >= best)
			continue;
		found = TRUE;
		best = d;
		*spot = maverickComputeOffsetToward(start, m_baseCenter, 550.0f);
		spot->z = TheTerrainLogic->getGroundHeight(spot->x, spot->y);
	}
	return found;
}

// Where a hidden Hijacker waits while our army is home: at the edge of our base, toward the nearest enemy, where
// attackers and passing vehicles come by.
Bool AIPlayer::hijackerAmbushSpot(Coord3D *spot) const
{
	Bool found = FALSE;
	Real best = 0.0f;
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		Player *p = ThePlayerList->getNthPlayer(i);
		Coord3D start;
		if (!p || p == m_player || !p->isPlayerActive() || !p->isPlayableSide() || m_player->getRelationship(p->getDefaultTeam()) != ENEMIES ||
		    !maverickStartPositionLoc(p->getMpStartIndex(), &start))
			continue;
		const Real d = wingDist(start, m_baseCenter);
		if (found && d >= best)
			continue;
		found = TRUE;
		best = d;
		*spot = maverickComputeOffsetToward(m_baseCenter, start, min(m_baseRadius + 300.0f, 0.4f * sqrtf(d)));
		spot->z = TheTerrainLogic->getGroundHeight(spot->x, spot->y);
	}
	return found;
}

// Ground a hidden Hijacker may cross later in the game: our own base under attack, or open land with no known
// enemy building near.
Bool AIPlayer::openGround(const Coord3D &at) const
{
	if (ownGround(at))
		return TRUE;
	const Int me = m_player->getPlayerIndex();
	// Beside an army of ours the guards are busy with it.
	Int company = 0;
	for (Object *o = TheGameLogic->getFirstObject(); o && company < 3; o = o->getNextObject())
		if (o->getControllingPlayer() == m_player && !o->isEffectivelyDead() && o->isKindOf(KINDOF_CAN_ATTACK) && !o->isKindOf(KINDOF_STRUCTURE) &&
		    !o->isKindOf(KINDOF_AIRCRAFT) && !o->isKindOf(KINDOF_DOZER) && wingDist(*o->getPosition(), at) < sqr(350.0f))
			++company;
	if (company >= 3)
		return TRUE;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		if (o->isKindOf(KINDOF_STRUCTURE) && !o->isEffectivelyDead() && m_player->getRelationship(o->getTeam()) == ENEMIES &&
		    maverickKnowsAbout(o, me) && wingDist(*o->getPosition(), at) < sqr(450.0f))
			return FALSE;
	return TRUE;
}

// Our base, or the ground beside one of our buildings out in the field, such as an oil derrick.
Bool AIPlayer::ownGround(const Coord3D &at) const
{
	if (wingDist(at, m_baseCenter) < sqr(m_baseRadius * 1.5f))
		return TRUE;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		if (o->getControllingPlayer() == m_player && o->isKindOf(KINDOF_STRUCTURE) && !o->isEffectivelyDead() &&
		    wingDist(*o->getPosition(), at) < sqr(350.0f))
			return TRUE;
	return FALSE;
}

// Behind the biggest group of our combat units out in the field, four at least: on their side toward home.
Bool AIPlayer::hijackerEscortSpot(const Object *thief, Coord3D *spot) const
{
	Object *units[64];
	Int count = 0;
	for (Object *o = TheGameLogic->getFirstObject(); o && count < 64; o = o->getNextObject())
		if (o != thief && o->getControllingPlayer() == m_player && !o->isEffectivelyDead() && !o->isContained() && o->isKindOf(KINDOF_CAN_ATTACK) &&
		    !o->isKindOf(KINDOF_STRUCTURE) && !o->isKindOf(KINDOF_AIRCRAFT) && !o->isKindOf(KINDOF_DOZER) &&
		    wingDist(*o->getPosition(), m_baseCenter) > sqr(m_baseRadius * 2.0f))
			units[count++] = o;
	Int bestGroup = 0;
	const Object *lead = nullptr;
	for (Int i = 0; i < count; ++i)
	{
		Int group = 0;
		for (Int j = 0; j < count; ++j)
			if (wingDist(*units[i]->getPosition(), *units[j]->getPosition()) < sqr(300.0f))
				++group;
		if (group > bestGroup)
		{
			bestGroup = group;
			lead = units[i];
		}
	}
	if (!lead || bestGroup < 4)
		return FALSE;
	*spot = maverickComputeOffsetToward(*lead->getPosition(), m_baseCenter, 120.0f);
	spot->z = TheTerrainLogic->getGroundHeight(spot->x, spot->y);
	return TRUE;
}
