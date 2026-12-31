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

// AIPlayerRaptorArmyStrikes.cpp ///////////////////////////////////////////////////////////////
// The Raptor wing's strikes on enemy armies: tanks and other vehicles, with the idle anti-air that covers them.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include <bitset>
#include <numeric>
#include "MaverickAI.h"

using namespace MaverickAI;

namespace
{
constexpr Int MAX_UNITS = 128;
typedef std::bitset<MAX_UNITS> UnitSet;

struct EnemyUnit
{
	Object *object;
	Int jets;	// to destroy it; 0 = the wing cannot
	Int price;
	Bool target;	// worth a strike of its own, not only as anti-air
	Bool fighting;	// next to our side's ground forces that shoot
	UnitSet coveredBy;	// idle anti-air that reaches jets on their way to it
};

struct StrikePlan
{
	UnitSet struck;
	UnitSet tolerated;	// idle anti-air left alone
	Int jets = 0;
	Int slots = 0;
	Int targets = 0;
	Int targetValue = 0;

	// A few cheap vehicles that fight nobody are for the usual single strikes.
	Bool isWorthwhile(Bool fighting) const { return targets && (fighting || targets >= 3 || targetValue >= 3000); }
};

struct Place
{
	UnitSet units;
	Real factor = 0.0f;
	Real score = 0.0f;
	Bool fighting = FALSE;
	Int jets = 0;
};

struct EnemyArmy
{
	std::vector<EnemyUnit> units;
	size_t idleGuns = 0;	// the first units
	Int maxSlots = 0;
	Int raptorPrice = 0;

	Int slotsFor(Int unit) const { return (units[unit].jets + 1) / 2; }

	// Adds the best targets for the jets that are left, each with the anti-air that covers it.
	void addBestTargets(StrikePlan *plan, Int available, const UnitSet &candidates) const
	{
		for (;;)
		{
			UnitSet best;
			Real bestScore = 0.0f;
			for (size_t seed = 0; seed < units.size(); ++seed)
			{
				if (!candidates[seed] || plan->struck[seed])
					continue;
				UnitSet group, open;
				open.set(seed);
				Int jets = 0, slots = 0, worth = 0;
				Bool possible = TRUE;
				while (open.any() && possible)
				{
					const UnitSet now = open;
					group |= now;
					open.reset();
					for (size_t i = 0; i < units.size() && possible; ++i)
						if (now[i])
						{
							possible = units[i].jets > 0;
							jets += units[i].jets;
							slots += slotsFor(Int(i));
							worth += units[i].price;
							open |= units[i].coveredBy;
						}
					open &= ~(group | plan->struck | plan->tolerated);
				}
				if (!possible || plan->jets + jets > available || plan->slots + slots > maxSlots)
					continue;
				const Real score = Real(worth) / jets;
				if (score > bestScore)
				{
					best = group;
					bestScore = score;
				}
			}
			if (best.none())
				return;
			plan->struck |= best;
			for (size_t i = 0; i < units.size(); ++i)
				if (best[i])
				{
					plan->jets += units[i].jets;
					plan->slots += slotsFor(Int(i));
					plan->targets += units[i].target;
					plan->targetValue += units[i].target ? units[i].price : 0;
				}
		}
	}

	// One idle gun for every four jets may stay alive, when that brings more targets than the Raptor it could cost.
	StrikePlan bestPlan(Int available, const UnitSet &candidates) const
	{
		StrikePlan plan;
		addBestTargets(&plan, available, candidates);
		UnitSet covering;
		for (size_t i = 0; i < units.size(); ++i)
			if (candidates[i])
				covering |= units[i].coveredBy;
		for (Int i = 0; i < available / 4; ++i)
		{
			StrikePlan best = plan;
			for (size_t gun = 0; gun < idleGuns; ++gun)
			{
				if (!covering[gun] || plan.tolerated[gun])
					continue;
				StrikePlan with;
				with.tolerated = plan.tolerated;
				with.tolerated.set(gun);
				addBestTargets(&with, available, candidates);
				if (4 * Int(with.tolerated.count()) <= with.jets && with.targetValue >= plan.targetValue + raptorPrice && with.targetValue > best.targetValue)
					best = with;
			}
			if (best.tolerated == plan.tolerated)
				break;
			plan = best;
		}
		return plan;
	}

	// Where these jets would destroy most, among the places worth most if no anti-air were there.
	Place bestPlace(Int jets, const UnitSet &candidates, const Coord3D &rally) const
	{
		std::vector<Place> places;
		for (size_t center = 0; center < units.size(); ++center)
		{
			if (!candidates[center])
				continue;
			const Coord3D &at = *units[center].object->getPosition();
			Place place;
			for (size_t i = 0; i < units.size(); ++i)
				place.units[i] = candidates[i] && wingDist(at, *units[i].object->getPosition()) < sqr(350.0f);
			if (std::any_of(places.begin(), places.end(), [&](const Place &known) { return known.units == place.units; }))
				continue;
			StrikePlan unguarded;
			unguarded.tolerated.set();
			addBestTargets(&unguarded, jets, place.units);
			place.fighting = units[center].fighting;
			place.factor = (place.fighting ? 1.25f : 1.0f) / (1.0f + WWMath::Sqrtf(wingDist(at, rally)) / 4000.0f);
			place.score = unguarded.targetValue * place.factor;
			places.push_back(place);
		}
		std::stable_sort(places.begin(), places.end(), [](const Place &a, const Place &b) { return a.score > b.score; });
		Place best;
		for (size_t p = 0; p < places.size() && p < (best.jets ? 4u : 12u) && places[p].score > best.score; ++p)
		{
			const StrikePlan plan = bestPlan(jets, places[p].units);
			const Real score = plan.targetValue * places[p].factor;
			if (score <= best.score || !plan.isWorthwhile(places[p].fighting))
				continue;
			best = places[p];
			best.score = score;
			best.jets = plan.jets;
		}
		return best;
	}
};

Bool isTank(const Object *o)
{
	const char *name = o->getTemplate()->getName().str();
	const char *prefixEnd = strchr(name, '_');	// Tank_ is the Tank General's
	return strstr(prefixEnd ? prefixEnd : name, "Tank") != nullptr;
}
}

// Anti-air we see shooting at our side's ground units. An Avenger's laser is for aircraft only, and an Overlord's Gattling Cannon
// aims on its own.
Bool AIPlayer::shootsAtOurGroundUnits(const Object *gun) const
{
	const Object *victim = gun->getAI() ? gun->getAI()->getCurrentVictim() : nullptr;
	return victim && !victim->isEffectivelyDead() && !victim->isKindOf(KINDOF_AIRCRAFT) &&
	    (victim->getControllingPlayer() == m_player || m_player->getRelationship(victim->getTeam()) == ALLIES) &&
	    !strstr(gun->getTemplate()->getName().str(), "Avenger") && !isHeavyTank(gun->getTemplate()) &&
	    gun->getShroudedStatus(m_player->getPlayerIndex()) <= OBJECTSHROUD_PARTIAL_CLEAR;
}

// Against people one match in three goes without, so they cannot know what to expect.
Bool AIPlayer::makesBigStrikes() const
{
	return TheGameLogic->followsAIRules(AI_RULES_RAPTORS_BIG_STRIKES) && (!facesHuman() || drawForMatch(0x5B1Cu, 3) != 0);
}

Int AIPlayer::armyStrikeJetsLeft() const
{
	Int left = 0;
	for (Int i = 0; i < m_volleySize; ++i)
		for (const ObjectID id : m_volley[i].jet)
		{
			const Object *jet = id != INVALID_ID ? TheGameLogic->findObjectByID(id) : nullptr;
			left += jet && !jet->isEffectivelyDead();
		}
	return left;
}

Bool AIPlayer::isArmyStrikeTarget(const Object *target) const
{
	return m_armyStrikeJets > 0 && isVolleyTarget(target->getID());
}

// Their lasers shoot down missiles, so only guns and lasers count.
Bool AIPlayer::endangersKingRaptors(const Object *o) const
{
	if (!maverickTemplateCanAttackAir(o->getTemplate()) || maverickTemplateMissileAA(o->getTemplate()) ||
	    (TheGameLogic->followsAIRules(AI_RULES_RAPTORS_BACK_GROUND_FIGHT) && isHeavyTankWithoutGattling(o)))
		return FALSE;
	if (!TheGameLogic->followsAIRules(AI_RULES_STRIKE_ALL_DEFENSES) || !isFiringTransport(o))
		return TRUE;
	// Only the Infantry General has passengers that shoot down jets with bullets: Minigunners.
	if (!o->getControllingPlayer() || o->getControllingPlayer()->getSide() != "ChinaInfantryGeneral")
		return FALSE;
	if (!areKnownPassengers(o))
		return TRUE;
	const ContainedItemsList *passengers = o->getContain()->getContainedItemsList();
	return std::any_of(passengers->begin(), passengers->end(), [this](const Object *passenger) { return endangersKingRaptors(passenger); });
}

Bool AIPlayer::toleratesAntiAir(ObjectID gun) const
{
	return std::find(m_toleratedAntiAir.begin(), m_toleratedAntiAir.end(), gun) != m_toleratedAntiAir.end();
}

// Strikes the enemy's vehicles and the idle anti-air that covers them; anti-air busy with our ground forces only gets left-over jets.
// TRUE when the jets left, or gather for it.
Bool AIPlayer::strikeEnemyArmy(Object **flight, Int ready, Int wing, Object *const *aa, Int guns, const ObjectID *missions, Int missionCount)
{
	if (m_volleySize || guns >= 64)
		return FALSE;
	const Coord3D rally = wingRallyPoint();
	Object *jets[32];
	Int assembled = 0;
	for (Int i = 0; i < ready; ++i)
		if (flight[i]->isAirborneTarget() && wingDist(*flight[i]->getPosition(), rally) <= sqr(155.0f))
			jets[assembled++] = flight[i];
	if (assembled < 1)
		return FALSE;

	const Int me = m_player->getPlayerIndex();
	const UnsignedInt now = TheGameLogic->getFrame();
	const Bool bigStrikes = makesBigStrikes();
	const Bool allDefenses = TheGameLogic->followsAIRules(AI_RULES_STRIKE_ALL_DEFENSES);
	std::vector<Coord3D> shooting;	// our side's ground units
	std::vector<std::pair<const Object *, Real>> lasers;	// shoot down missiles in their range
	std::vector<Object *> targets, idleAA, busyAA;
	for (Int i = 0; i < guns; ++i)
	{
		const Bool building = allDefenses && aa[i]->isKindOf(KINDOF_STRUCTURE);
		(!shootsAtOurGroundUnits(aa[i]) ? idleAA : building ? targets : busyAA).push_back(aa[i]);
	}
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		const Bool defense = allDefenses && isMannedDefense(o, m_player);
		if (o->isEffectivelyDead() || o->isContained() || o->isKindOf(KINDOF_AIRCRAFT) || (!defense && (o->isKindOf(KINDOF_STRUCTURE) || !o->isKindOf(KINDOF_CAN_ATTACK))))
			continue;
		if (o->getControllingPlayer() == m_player || m_player->getRelationship(o->getTeam()) == ALLIES)
		{
			if ((o->isKindOf(KINDOF_VEHICLE) || o->isKindOf(KINDOF_INFANTRY)) && o->getAI() && o->getAI()->getCurrentVictim())
				shooting.push_back(*o->getPosition());
			continue;
		}
		if ((!o->isKindOf(KINDOF_VEHICLE) && !defense) || m_player->getRelationship(o->getTeam()) != ENEMIES || !maverickKnowsAbout(o, me))
			continue;
		if (const Real range = wingLaserRange(o->getTemplate()))
			lasers.emplace_back(o, range);
		const Bool wanted = defense || isTank(o) || (bigStrikes && !o->isKindOf(KINDOF_DRONE) && !o->isKindOf(KINDOF_DOZER) && !o->isKindOf(KINDOF_HARVESTER) &&
		                                  o->getTemplate()->calcCostToBuild(m_player) >= 500);
		if (wanted && (isHeavyTank(o->getTemplate()) || !(allDefenses ? endangersKingRaptors(o) : maverickTemplateCanAttackAir(o->getTemplate()))) && !TheGameLogic->isNoRushProtected(o, m_player))
			targets.push_back(o);
	}
	if (targets.empty())
		return FALSE;

	const auto jetsFor = [&](Object *o, Int fewest) -> Int {
		if ((!o->isKindOf(KINDOF_VEHICLE) && !o->isKindOf(KINDOF_STRUCTURE)) || TheGameLogic->isNoRushProtected(o, m_player) ||
		    std::find(missions, missions + missionCount, o->getID()) != missions + missionCount ||
		    jets[0]->getAbleToAttackSpecificObject(ATTACK_NEW_TARGET, o, CMD_FROM_AI) < ATTACKRESULT_POSSIBLE_AFTER_MOVING)
			return 0;
		const Bool covered = std::any_of(lasers.begin(), lasers.end(), [&](const auto &laser) {
			return wingDist(*laser.first->getPosition(), *o->getPosition()) < sqr(laser.second);
		});
		return wingJetsFor(jets[0], o, covered ? 2 : fewest, covered ? 1.6f : 1.05f);
	};
	EnemyArmy army;
	army.maxSlots = maxRaptorPairs;
	army.raptorPrice = jets[0]->getTemplate()->calcCostToBuild(m_player);
	const auto addUnit = [&](Object *o, Int fewest, Bool target) {
		if (army.units.size() >= size_t(MAX_UNITS))
			return;
		EnemyUnit unit;
		unit.object = o;
		unit.jets = jetsFor(o, fewest);
		unit.price = allDefenses ? priceWithPassengers(o, m_player) : o->getTemplate()->calcCostToBuild(m_player);
		unit.target = target;
		unit.fighting = std::count_if(shooting.begin(), shooting.end(), [&](const Coord3D &at) { return wingDist(at, *o->getPosition()) < sqr(400.0f); }) >= 3;
		army.units.push_back(unit);
	};
	for (Object *gun : idleAA)
	{
		const Bool heavy = isHeavyTank(gun->getTemplate());
		addUnit(gun, heavy ? 1 : 2, heavy || (allDefenses && (gun->isKindOf(KINDOF_STRUCTURE) || isFiringTransport(gun))));
	}
	const size_t idleGuns = army.idleGuns = army.units.size();
	for (Object *target : targets)
		if (std::find(idleAA.begin(), idleAA.end(), target) == idleAA.end())
			addUnit(target, 1, TRUE);

	const auto reaches = [&](const Coord3D &gun, Real range, const Coord3D &target) -> Bool {
		if (wingDist(target, gun) < sqr(range + 150.0f))
			return TRUE;
		const Real dx = target.x - rally.x, dy = target.y - rally.y;
		const Real along = max(0.0f, min(1.0f, ((gun.x - rally.x) * dx + (gun.y - rally.y) * dy) / max(1.0f, dx * dx + dy * dy)));
		const Coord3D nearest = { rally.x + along * dx, rally.y + along * dy, 0.0f };
		return wingDist(nearest, gun) < sqr(max(245.0f, range - 60.0f));
	};
	const auto coverFrom = [&](const Coord3D &gun, Real range, const auto &mark) {
		for (EnemyUnit &unit : army.units)
			if (reaches(gun, range, *unit.object->getPosition()))
				mark(unit);
	};
	for (size_t g = 0; g < idleGuns; ++g)
		coverFrom(*army.units[g].object->getPosition(), antiAirRange(army.units[g].object), [g](EnemyUnit &unit) { unit.coveredBy.set(g); });
	// Anti-air out of sight now, but seen in the last minute.
	for (const ArmySighting &s : m_sightings)
	{
		const Object *o = s.id != INVALID_ID && now < s.seen + 60 * LOGICFRAMES_PER_SECOND ? TheGameLogic->findObjectByID(s.id) : nullptr;
		if (o && !(s.kinds & SEEN_AIRCRAFT) && endangersKingRaptors(o) &&
		    !isHeavyTank(o->getTemplate()) && std::find(aa, aa + guns, o) == aa + guns)
			coverFrom(s.pos, antiAirRange(o), [](EnemyUnit &unit) { unit.jets = 0; });
	}

	UnitSet all;
	for (size_t i = 0; i < army.units.size(); ++i)
		all[i] = army.units[i].target && ((bigStrikes && !army.units[i].object->isKindOf(KINDOF_STRUCTURE)) || army.units[i].fighting);
	UnitSet place = all;
	Bool placeFighting = TRUE;
	Int jetsWanted = 0;
	if (bigStrikes)
	{
		const Place best = army.bestPlace(min((3 * wing + 3) / 4, 32), all, rally);
		place = best.units;
		placeFighting = best.fighting;
		jetsWanted = best.jets;
		if (jetsWanted >= 4 && assembled < jetsWanted && !wingBaseAttacked())
		{
			if (!m_bigStrikeGatherFrame || now > m_bigStrikeGatherFrame + 45 * LOGICFRAMES_PER_SECOND)
				m_bigStrikeGatherFrame = now;
			if (now < m_bigStrikeGatherFrame + 20 * LOGICFRAMES_PER_SECOND)
			{
				m_strategy = "Gathering for a big strike";
				return TRUE;
			}
		}
	}

	if (assembled < 2)
		return FALSE;
	StrikePlan plan = army.bestPlan(assembled, place);
	if (!plan.isWorthwhile(placeFighting))
		return FALSE;
	const Int struckTargets = plan.targets;

	Object *slots[maxRaptorPairs];
	Int slotJets[maxRaptorPairs];
	Int count = 0;
	const auto assign = [&](Object *o, Int needed) {
		for (; needed > 0; needed -= 2)
		{
			slots[count] = o;
			slotJets[count++] = min(needed, 2);
		}
	};
	Int used = plan.jets;
	// Jets left over: the busy anti-air there, then other places.
	for (Object *gun : busyAA)
	{
		const Coord3D &at = *gun->getPosition();
		Bool there = FALSE;
		for (size_t i = 0; i < army.units.size() && !there; ++i)
			there = plan.struck[i] && wingDist(at, *army.units[i].object->getPosition()) < sqr(350.0f);
		const Int needed = there ? jetsFor(gun, 2) : 0;
		if (!needed || used + needed > assembled || plan.slots + (needed + 1) / 2 > army.maxSlots)
			continue;
		assign(gun, needed);
		used += needed;
		plan.slots += (needed + 1) / 2;
	}
	army.addBestTargets(&plan, assembled - (used - plan.jets), all);
	for (size_t i = 0; i < army.units.size(); ++i)
		if (plan.struck[i])
			assign(army.units[i].object, army.units[i].jets);
	m_toleratedAntiAir.clear();
	for (size_t gun = 0; gun < idleGuns; ++gun)
		if (plan.tolerated[gun])
			m_toleratedAntiAir.push_back(army.units[gun].object->getID());
	m_armyStrikeJets = std::accumulate(slotJets, slotJets + count, 0);
	m_bigStrikeGatherFrame = 0;
	launchVolley(jets, assembled, slots, slotJets, count);
	if (TheGlobalData->m_aiTrace)
		printf("GX_ARMY_STRIKE %u %d %d %d %d %d %d %d wing=%d known=%d there=%d reachable=%d guns=%d\n", now, me, m_armyStrikeJets, struckTargets, count, int(m_toleratedAntiAir.size()), jetsWanted,
		    int(placeFighting), wing, int(all.count()), int(place.count()),
		    int(std::count_if(army.units.begin(), army.units.end(), [](const EnemyUnit &unit) { return unit.target && unit.jets && unit.coveredBy.none(); })), int(idleGuns));
	m_strategy = bigStrikes ? "Big Raptor strike" : "Backing ground forces";
	return TRUE;
}
