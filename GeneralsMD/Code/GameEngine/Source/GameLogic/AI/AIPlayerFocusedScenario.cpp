// GeneralsX: opt-in, headless-only synthetic QA scenario; never part of ordinary play.
#include "PreRTS.h"
#include "MaverickAI.h"
#include "GameLogic/Damage.h"
#include "GameLogic/Module/SupplyWarehouseDockUpdate.h"
#include <algorithm>
#include <cstdlib>

using namespace MaverickAI;

namespace
{
struct FocusedState
{
	UnsignedInt start = 0, end = 0;
	Int trial = -1;
	ObjectID tunnel = INVALID_ID, lead = INVALID_ID, jets[2] = {INVALID_ID, INVALID_ID}, bus = INVALID_ID;
	std::vector<ObjectID> objects;
	std::vector<ObjectID> baseline;
	Coord3D center{}, home{};
};

Object *get(ObjectID id)
{
	return TheGameLogic->findObjectByID(id);
}

Coord3D ground(Coord3D p)
{
	p.z = TheTerrainLogic->getGroundHeight(p.x, p.y);
	return p;
}

Object *spawn(FocusedState &s, Player *p, const char *name, Coord3D pos, Real heading = 0)
{
	const ThingTemplate *type = TheThingFactory->findTemplate(name);
	if (!type)
	{
		printf("GX_QA_ERROR %u missing-template %s\n", TheGameLogic->getFrame(), name);
		return nullptr;
	}
	Object *o = TheThingFactory->newObject(type, p->getDefaultTeam());
	o->setPosition(&pos);
	o->setOrientation(heading);
	s.objects.push_back(o->getID());
	return o;
}

void clear(FocusedState &s)
{
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		if (std::find(s.baseline.begin(),s.baseline.end(),o->getID()) == s.baseline.end())
			if (!o->isEffectivelyDead())
			{
				if (Object *container = o->getContainedBy())
					if (container->getContain()) container->getContain()->removeFromContain(o, TRUE);
				TheGameLogic->destroyObject(o);
			}
	s.objects.clear();
}

// Two Humvees shoot the workers at a supply stash one by one for 90 seconds; a lost Humvee is replaced.
void huntWorkers(FocusedState &s, Player *gla, Player *enemy)
{
	const UnsignedInt now = TheGameLogic->getFrame(), from = 150 * LOGICFRAMES_PER_SECOND, second = LOGICFRAMES_PER_SECOND;
	if (now < from || now > from + 90 * second || now % (second / 2))
		return;
	const auto isWorker = [gla](const Object *o) {
		return o->getControllingPlayer() == gla && !o->isEffectivelyDead() && !o->isContained() && o->isKindOf(KINDOF_HARVESTER);
	};
	if (s.objects.empty())
	{
		Object *stash = nullptr;
		for (Object *o = TheGameLogic->getFirstObject(); o && !stash; o = o->getNextObject())
			if (o->getControllingPlayer() == gla && o->isKindOf(KINDOF_FS_SUPPLY_CENTER) && wingFinished(o))
				stash = o;
		if (!stash) { printf("GX_QA_ERROR %u no-supply-stash\n", now); return; }
		s.center = *stash->getPosition();
		Int count = 0;
		for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
			count += isWorker(o) && wingDist(*o->getPosition(), s.center) < sqr(450.0f);
		printf("GX_QA_WORKERS %u %d %d\n", now, gla->getPlayerIndex(), count);
		s.jets[0] = stash->getID();
		maverickStartPositionLoc(gla->getMpStartIndex(), &s.home);
	}
	s.objects.erase(std::remove_if(s.objects.begin(), s.objects.end(), [](ObjectID id) { return !get(id) || get(id)->isEffectivelyDead(); }), s.objects.end());
	// They come from the side away from the base.
	while (s.objects.size() < 2)
	{
		Coord3D at = maverickComputeOffsetToward(s.center, s.home, -450.0f);
		at.y += s.objects.size() * 60.0f;
		if (!spawn(s, enemy, "AmericaVehicleHumvee", ground(at)))
			return;
	}
	for (ObjectID id : s.objects)
	{
		Object *humvee = get(id), *nearest = nullptr;
		const Object *victim = humvee->getAI()->getCurrentVictim();
		if (victim && isWorker(victim))
			continue;
		for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
			if (isWorker(o) && wingDist(*o->getPosition(), s.center) < sqr(450.0f) &&
			    (!nearest || wingDist(*o->getPosition(), *humvee->getPosition()) < wingDist(*nearest->getPosition(), *humvee->getPosition())))
				nearest = o;
		if (nearest)
			humvee->getAI()->aiAttackObject(nearest, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
		else if (victim)
			humvee->getAI()->aiIdle(CMD_FROM_AI);	// not the stash
	}
	if (now == from + 90 * second)
		printf("GX_QA_END %u %d 0 %d\n", now, gla->getPlayerIndex(), int(get(s.jets[0]) && !get(s.jets[0])->isEffectivelyDead()));
}

// Three tanks shoot at the first larger building under construction.
void attackSite(FocusedState &s, const Player *builder, Player *enemy)
{
	const UnsignedInt now = TheGameLogic->getFrame();
	if (s.start)
	{
		Object *site = get(s.jets[0]);
		const Bool gone = !site || site->isEffectivelyDead() || !site->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION);
		if (now == s.end || (gone && now < s.end))
		{
			printf("GX_QA_END %u %d 0 %d\n", now, builder->getPlayerIndex(), int(site && !site->isEffectivelyDead()));
			s.end = 0;
		}
		return;
	}
	for (Object *o = TheGameLogic->getFirstObject(); o && !s.start; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != builder || !o->isKindOf(KINDOF_STRUCTURE) || !o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) ||
		    o->getConstructionPercent() < 20.0f || o->getConstructionPercent() > 50.0f || o->getTemplate()->calcCostToBuild(builder) < 1000)
			continue;
		s.start = now;
		s.end = now + 40 * LOGICFRAMES_PER_SECOND;
		s.jets[0] = o->getID();
		printf("GX_QA_SITE %u %d %d %d %s\n", now, builder->getPlayerIndex(), int(o->getID()), o->getTemplate()->calcCostToBuild(builder),
		       o->getTemplate()->getName().str());
		for (Int i = 0; i < 3; ++i)
		{
			Coord3D at = *o->getPosition();
			at.x += 200.0f;
			at.y += (i - 1) * 60.0f;
			if (Object *tank = spawn(s, enemy, "AmericaTankCrusader", ground(at)))
				tank->getAI()->aiAttackObject(o, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
		}
	}
}

// Nobody of this player disturbs the scenario.
void removeFighters(const Player *player)
{
	std::vector<Object *> fighters;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		if (o->getControllingPlayer() == player && o->isKindOf(KINDOF_CAN_ATTACK) && !o->isKindOf(KINDOF_STRUCTURE) && !o->isKindOf(KINDOF_DOZER) && !o->isContained())
			fighters.push_back(o);
	for (Object *fighter : fighters)
		TheGameLogic->destroyObject(fighter);
}

// An enemy soldier that cannot die captures a finished building, which a Microwave Tank may have switched off.
void captureBuilding(FocusedState &s, const Player *owner, Player *enemy, Bool microwaved)
{
	const UnsignedInt now = TheGameLogic->getFrame(), from = 100 * LOGICFRAMES_PER_SECOND;
	if (now == from)
	{
		if (const UpgradeTemplate *u = TheUpgradeCenter->findUpgrade("Upgrade_InfantryCaptureBuilding"))
			enemy->addUpgrade(u, UPGRADE_STATUS_COMPLETE);
		for (Object *o = TheGameLogic->getFirstObject(); o && s.lead == INVALID_ID; o = o->getNextObject())
			if (o->getControllingPlayer() == owner && o->isKindOf(KINDOF_STRUCTURE) && !o->isKindOf(KINDOF_COMMANDCENTER) &&
			    !o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) && o->getTemplate()->calcCostToBuild(owner) >= 500)
				s.lead = o->getID();
		if (Object *building = get(s.lead))
		{
			if (microwaved)
				building->setDisabled(DISABLED_SUBDUED);
			Coord3D at = *building->getPosition();
			at.x += 90.0f;
			if (Object *soldier = spawn(s, enemy, "AmericaInfantryRanger", ground(at)))
			{
				soldier->getBodyModule()->setIndestructible(TRUE);
				s.jets[0] = soldier->getID();
			}
			printf("GX_QA_CAPTURE %u %d %d %d %s\n", now, owner->getPlayerIndex(), int(s.lead), building->getTemplate()->calcCostToBuild(owner),
			       building->getTemplate()->getName().str());
		}
	}
	if (now >= from && now % 15 == 0)
		removeFighters(owner);
	Object *soldier = get(s.jets[0]), *building = get(s.lead);
	if (now > from && now % 15 == 0 && soldier && building && activeCaptureTarget(soldier) != s.lead)
		if (SpecialPowerModuleInterface *power = soldier->findSpecialPowerModuleInterface(SPECIAL_INFANTRY_CAPTURE_BUILDING))
			if (TheActionManager->canCaptureBuilding(soldier, building, CMD_FROM_AI))
				AIRecord::specialPowerAtObject(power, building, 0);
	if (now == from + 45 * LOGICFRAMES_PER_SECOND)
		printf("GX_QA_END %u %d 0 %d\n", now, owner->getPlayerIndex(), int(building != nullptr));
}

// An army with Rangers and a Microwave Tank stands beside an enemy building that its computer sells before a capture.
void offerMicrowaveCapture(FocusedState &s, Player *player, Player *enemy)
{
	const UnsignedInt now = TheGameLogic->getFrame(), from = 100 * LOGICFRAMES_PER_SECOND;
	Coord3D home{}, other{};
	if (now == from && maverickStartPositionLoc(player->getMpStartIndex(), &home) && maverickStartPositionLoc(enemy->getMpStartIndex(), &other))
	{
		if (const UpgradeTemplate *u = TheUpgradeCenter->findUpgrade("Upgrade_InfantryCaptureBuilding"))
			player->addUpgrade(u, UPGRADE_STATUS_COMPLETE);
		// Away from both bases.
		Coord3D spot = maverickComputeOffsetToward(home, other, 650.0f);
		spot.x += 600.0f;
		if (const Object *building = spawn(s, enemy, "GLAArmsDealer", ground(spot)))
			printf("GX_QA_CAPTURE %u %d %d %d %s\n", now, enemy->getPlayerIndex(), int(building->getID()), building->getTemplate()->calcCostToBuild(enemy),
			       building->getTemplate()->getName().str());
		spot.x -= 300.0f;
		spot.y -= 120.0f;
		for (const char *unit : { "AmericaTankPaladin", "AmericaTankPaladin", "AmericaTankPaladin", "AmericaTankMicrowave", "AmericaInfantryRanger", "AmericaInfantryRanger", "AmericaInfantryRanger" })
		{
			spawn(s, player, unit, ground(spot));
			spot.y += 60.0f;
		}
	}
	if (now >= from && now % 15 == 0)
		removeFighters(enemy);
	if (now == from + 90 * LOGICFRAMES_PER_SECOND)
		printf("GX_QA_END %u %d 0 0\n", now, player->getPlayerIndex());
}

// A new bunker outside the base, and 75 seconds later three tanks near it that wait.
void approachBunker(FocusedState &s, Player *owner, Player *enemy)
{
	const UnsignedInt now = TheGameLogic->getFrame(), from = 100 * LOGICFRAMES_PER_SECOND, attack = from + 75 * LOGICFRAMES_PER_SECOND;
	if (now != from && now != attack)
		return;
	Coord3D home{}, other{};
	if (!maverickStartPositionLoc(owner->getMpStartIndex(), &home) || !maverickStartPositionLoc(enemy->getMpStartIndex(), &other))
		return;
	if (now == from)
	{
		if (const Object *bunker = spawn(s, owner, "ChinaBunker", ground(maverickComputeOffsetToward(home, other, 600.0f))))
			printf("GX_QA_BUNKER %u %d %d\n", now, owner->getPlayerIndex(), int(bunker->getID()));
		return;
	}
	printf("GX_QA_TANKS %u %d\n", now, owner->getPlayerIndex());
	for (Int i = 0; i < 3; ++i)
	{
		Coord3D at = maverickComputeOffsetToward(home, other, 1400.0f);
		at.y += (i - 1) * 60.0f;
		spawn(s, enemy, "GLATankScorpion", ground(at));
	}
}

void report(const char *what, Bool passed, const char *details, Int a, Int b)
{
	printf("GX_QA_RESULT %u %s %d %s %d %d\n", TheGameLogic->getFrame(), what, int(passed), details, a, b);
}

// A builder is sent away from its work, the supplies run out, the factories fall and then the whole base.
void loseBuildings(FocusedState &s, Player *owner, Player *enemy)
{
	const UnsignedInt now = TheGameLogic->getFrame(), second = LOGICFRAMES_PER_SECOND, from = 100 * second, baseFalls = from + 390 * second;
	static UnsignedInt sentAway = 0, rebuilt = 0;
	static Real percent = 0.0f;
	static Int builtAlone = 0, there = 0, old = 0;
	static ObjectID site = INVALID_ID;
	static Coord3D home{}, other{}, refuge{}, supplies{};
	static std::vector<ObjectID> holders;
	const auto isOurs = [&](const Object *o) { return o->getControllingPlayer() == owner && o->isKindOf(KINDOF_STRUCTURE) && !o->isEffectivelyDead() && !o->testStatus(OBJECT_STATUS_SOLD); };
	const auto count = [&](KindOfType kind) {
		Int found = 0;
		for (const Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
			found += isOurs(o) && o->isKindOf(kind);
		return found;
	};
	const auto hit = [&](KindOfType kind, Real amount) {
		for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
			if (isOurs(o) && o->isKindOf(kind) && wingDist(*o->getPosition(), refuge) > sqr(700.0f))
			{
				DamageInfo damage;
				damage.in.m_damageType = DAMAGE_UNRESISTABLE;
				damage.in.m_amount = amount;
				damage.in.m_sourceID = s.lead;
				damage.in.m_sourcePlayerMask = enemy->getPlayerMask();
				o->attemptDamage(&damage);
			}
	};
	// The pile closest to a start position, but outside the base there.
	const auto fillPile = [&](const Coord3D &start) {
		static const NameKeyType warehouse = NAMEKEY("SupplyWarehouseDockUpdate");
		SupplyWarehouseDockUpdate *best = nullptr;
		for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		{
			SupplyWarehouseDockUpdate *pile = o->isKindOf(KINDOF_SUPPLY_SOURCE) ? (SupplyWarehouseDockUpdate *)o->findUpdateModule(warehouse) : nullptr;
			if (!pile)
				continue;
			pile->setCashValue(0);
			if (const Real way = wingDist(*o->getPosition(), start); way > sqr(900.0f) && (!best || way < wingDist(supplies, start)))
			{
				best = pile;
				supplies = *o->getPosition();
			}
		}
		if (best)
			best->setCashValue(30000);
		printf("GX_QA_SUPPLIES %u %d %.0f %.0f\n", now, best != nullptr, supplies.x, supplies.y);
	};
	const auto hasCenterAtSupplies = [&]() {
		for (const Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
			if (isOurs(o) && o->isKindOf(KINDOF_FS_SUPPLY_CENTER) && wingDist(*o->getPosition(), supplies) < sqr(600.0f))
				return TRUE;
		return FALSE;
	};
	if (now == from)
	{
		if (!maverickStartPositionLoc(owner->getMpStartIndex(), &home) || !maverickStartPositionLoc(enemy->getMpStartIndex(), &other))
			return;
		owner->getMoney()->deposit(20000);
		static const NameKeyType warehouse = NAMEKEY("SupplyWarehouseDockUpdate");
		for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
			if (o->isKindOf(KINDOF_SUPPLY_SOURCE))
				if (SupplyWarehouseDockUpdate *pile = (SupplyWarehouseDockUpdate *)o->findUpdateModule(warehouse))
					pile->setCashValue(0);
		if (const Object *center = spawn(s, owner, "ChinaSupplyCenter", ground(maverickComputeOffsetToward(home, other, 700.0f))))
			s.tunnel = center->getID();
	}
	if (now == from + 50 * second)
	{
		const Object *center = get(s.tunnel);
		report("empty-supply-center-sold", !center || center->testStatus(OBJECT_STATUS_SOLD), "centers", count(KINDOF_FS_SUPPLY_CENTER), 0);
	}
	for (Object *o = now > from && !sentAway ? TheGameLogic->getFirstObject() : nullptr; o && !sentAway; o = o->getNextObject())
		if (Object *builder = isOurs(o) && o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) && o->getConstructionPercent() > 10.0f && o->getConstructionPercent() < 50.0f ? get(o->getBuilderID()) : nullptr)
			if (builder->getAI())
			{
				sentAway = now;
				site = o->getID();
				Coord3D away = ground(maverickComputeOffsetToward(home, other, -500.0f));
				builder->getAI()->aiMoveToPosition(&away, CMD_FROM_AI);
			}
	if (sentAway && now == sentAway + 2 * second)
		percent = get(site) ? get(site)->getConstructionPercent() : 0.0f;
	if (sentAway && now > sentAway + 2 * second && now <= sentAway + 6 * second && get(site))
	{
		// Another builder may go on with it.
		Bool built = FALSE;
		for (const Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
			built = built || (o->getControllingPlayer() == owner && o->isKindOf(KINDOF_DOZER) && wingDist(*o->getPosition(), *get(site)->getPosition()) < sqr(150.0f));
		const Real grown = get(site)->getConstructionPercent();
		builtAlone += !built && grown > percent;
		percent = grown;
	}
	if (sentAway && now == sentAway + 6 * second)
		report("builder-sent-away", builtAlone == 0, "frames-built-alone", builtAlone, Int(percent));
	if (now == from + 149 * second)
		if (const Object *tank = spawn(s, enemy, "GLATankScorpion", ground(maverickComputeOffsetToward(home, other, 1200.0f))))
		{
			tank->getBodyModule()->setIndestructible(TRUE);
			s.lead = tank->getID();
		}
	if (now == from + 150 * second)
	{
		// Tanks hold the only supplies: waiting for those would take the War Factory another 40 seconds.
		fillPile(other);
		for (Int i = 0; i < 12; ++i)
			if (const Object *tank = spawn(s, enemy, "GLATankMarauder", ground({ supplies.x + 60.0f * Real(i % 4), supplies.y + 60.0f * Real(i / 4), 0.0f })))
			{
				tank->getBodyModule()->setIndestructible(TRUE);
				holders.push_back(tank->getID());
			}
		hit(KINDOF_FS_SUPPLY_CENTER, 99999.0f);
		hit(KINDOF_FS_WARFACTORY, 99999.0f);
	}
	if (now > from + 151 * second && now < from + 290 * second && !rebuilt && count(KINDOF_FS_WARFACTORY) > 0)
		rebuilt = now - from - 150 * second;
	if (now == from + 290 * second)
	{
		report("factory-rebuilt", rebuilt && rebuilt < 60 * second, "factories-seconds", count(KINDOF_FS_WARFACTORY), Int(rebuilt / second));
		for (const ObjectID holder : holders)
			if (Object *tank = get(holder))
				TheGameLogic->destroyObject(tank);
		fillPile(home);
		hit(KINDOF_FS_SUPPLY_CENTER, 99999.0f);
		hit(KINDOF_FS_WARFACTORY, 99999.0f);
	}
	if (now == from + 380 * second)
		report("center-at-safe-supplies", hasCenterAtSupplies(), "centers", count(KINDOF_FS_SUPPLY_CENTER), 0);
	if (now == baseFalls)
	{
		// The free start position farthest from both.
		Coord3D at;
		Real farthest = 0.0f;
		for (Int i = 0; i < MAX_SLOTS; ++i)
			if (const Real away = maverickStartPositionLoc(i, &at) ? min(wingDist(at, home), wingDist(at, other)) : 0.0f; away > farthest)
			{
				farthest = away;
				refuge = ground(at);
			}
		printf("GX_QA_REFUGE %.0f %.0f home %.0f %.0f enemy %.0f %.0f\n", refuge.x, refuge.y, home.x, home.y, other.x, other.y);
		at = refuge;
		AsciiString dozer = "ChinaVehicleDozer";
		for (const Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
			if (o->getControllingPlayer() == owner && o->isKindOf(KINDOF_DOZER))
				dozer = o->getTemplate()->getName();
		for (const char *building : { "ChinaBarracks", "ChinaWarFactory", "ChinaPowerPlant" })
		{
			spawn(s, owner, building, ground(at));
			at.x += 200.0f;
		}
		spawn(s, owner, dozer.str(), ground({ at.x, at.y + 150.0f, 0.0f }));
		owner->getMoney()->deposit(10000);
	}
	if (now == baseFalls + 2 * second)
		hit(KINDOF_STRUCTURE, 10.0f);
	if (now == baseFalls + 5 * second)
	{
		hit(KINDOF_STRUCTURE, 99999.0f);
		for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
			if (isOurs(o))
				s.baseline.push_back(o->getID());
	}
	if (now > baseFalls + 5 * second && now % second == 0)
		for (const Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
			if (isOurs(o) && o->isFactionStructure() && std::find(s.baseline.begin(), s.baseline.end(), o->getID()) == s.baseline.end())
			{
				s.baseline.push_back(o->getID());
				++(wingDist(*o->getPosition(), refuge) < wingDist(*o->getPosition(), home) ? there : old);
				printf("GX_QA_NEW %u %s %.0f %.0f\n", now, o->getTemplate()->getName().str(), o->getPosition()->x, o->getPosition()->y);
			}
	if (now == baseFalls + 100 * second)
	{
		report("lost-base-moved", there > old, "there-old", there, old);
		printf("GX_QA_END %u %d 0 0\n", now, owner->getPlayerIndex());
	}
}

// A Toxin Tractor that can't die keeps clearing a building with four of our soldiers in it.
void clearBuilding(FocusedState &s, Player *owner, Player *enemy)
{
	const UnsignedInt now = TheGameLogic->getFrame(), from = 100 * LOGICFRAMES_PER_SECOND;
	static Bool inside = TRUE;
	static UnsignedInt changed = 0, shortest = 99999;
	static Int changes = 0;
	Coord3D home{};
	if (now == from && maverickStartPositionLoc(owner->getMpStartIndex(), &home))
	{
		Object *held = nullptr;
		for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
			if (o->isKindOf(KINDOF_STRUCTURE) && !o->isEffectivelyDead() && o->getContain() && o->getContain()->isGarrisonable() && o->getContain()->getContainCount() == 0 &&
			    !o->getContain()->isImmuneToClearBuildingAttacks() && o->getControllingPlayer() && !o->getControllingPlayer()->isPlayableSide() &&
			    (!held || wingDist(*o->getPosition(), home) < wingDist(*held->getPosition(), home)))
				held = o;
		if (!held)
			return;
		held->getBodyModule()->setIndestructible(TRUE);
		s.tunnel = held->getID();
		s.center = *held->getPosition();
		for (Int i = 0; i < 4; ++i)
			if (Object *man = spawn(s, owner, "ChinaInfantryTankHunter", s.center))
			{
				man->getBodyModule()->setIndestructible(TRUE);
				held->getContain()->addToContain(man);
			}
		if (Object *tractor = spawn(s, enemy, "GLAVehicleToxinTruck", ground({ s.center.x + 250.0f, s.center.y, 0.0f })))
		{
			tractor->getBodyModule()->setIndestructible(TRUE);
			s.lead = tractor->getID();
		}
		changed = now;
	}
	Object *held = get(s.tunnel), *tractor = get(s.lead);
	if (now <= from || !held || !tractor)
		return;
	// As for a person, its attack ends once nobody is inside.
	if (held->getContain()->getContainCount() == 0)
		tractor->getAI()->aiIdle(CMD_FROM_AI);
	else if (now % 15 == 0 && tractor->getAI()->getCurrentVictim() != held)
		tractor->getAI()->aiAttackObject(held, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
	if ((held->getContain()->getContainCount() > 0) != inside)
	{
		inside = !inside;
		if (changes++ > 0)
			shortest = min(shortest, now - changed);
		changed = now;
	}
	if (now == from + 60 * LOGICFRAMES_PER_SECOND)
	{
		report("garrison-pace", changes >= 3 && shortest >= 45, "changes-shortest", changes, Int(shortest));
		printf("GX_QA_END %u %d 0 0\n", now, owner->getPlayerIndex());
	}
}
}

Bool AIPlayer::runFocusedScenario()
{
	static const char *mode = std::getenv("GENERALSX_QA_SCENARIO");
	if (!mode || !TheGlobalData->m_headless || !TheGlobalData->m_aiTraceDamage ||
	    !TheGameLogic->isInReplayGame() || !TheGameLogic->followsAIRules(AI_RULES_FAST_RAID_CREWS))
		return FALSE;
	const Bool preferredStage = strcmp(mode, "buster-preferred-stage") == 0;
	const Bool adaptive = strcmp(mode, "buster-adaptive") == 0;
	const Bool confirm = strcmp(mode, "buster-confirm") == 0 || adaptive || preferredStage;
	const Bool split = strcmp(mode, "buster-split") == 0;
	const Bool buster = strcmp(mode, "buster") == 0 || split || confirm;
	const Bool bus = strcmp(mode, "bus") == 0;
	const Bool salvage = strcmp(mode, "demo-salvage") == 0;
	const Bool demo = strcmp(mode, "demo") == 0 || salvage;
	const Bool oil = strcmp(mode, "oil") == 0;
	const Bool workers = strcmp(mode, "workers") == 0;
	const Bool site = strcmp(mode, "site") == 0;
	const Bool microwaved = strcmp(mode, "capture-microwaved") == 0;
	const Bool capture = strcmp(mode, "capture") == 0 || microwaved;
	const Bool bunker = strcmp(mode, "bunker") == 0;
	const Bool microwaveCapture = strcmp(mode, "microwave-capture") == 0;
	const Bool losses = strcmp(mode, "lost-buildings") == 0;
	const Bool garrison = strcmp(mode, "garrison") == 0;
	const Bool hijackDetector = strcmp(mode, "hijack-detector") == 0;
	const Bool hijackInBase = strcmp(mode, "hijack-base") == 0;
	const Bool hijack = strcmp(mode, "hijack") == 0 || hijackDetector || hijackInBase;
	if (!buster && !bus && !demo && !oil && !hijack && !workers && !site && !capture && !bunker && !microwaveCapture && !losses && !garrison) return FALSE;
	if (!m_player->getSide().startsWith(buster || microwaveCapture ? "America" : oil || bunker || losses || garrison ? "China" : "GLA")) return !microwaveCapture;
	Player *enemy = nullptr;
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		Player *p = ThePlayerList->getNthPlayer(i);
		if (p && p->isPlayableSide() && (hijack ? (p->getSide().startsWith("China") || p->getSide().startsWith("America")) : demo ? p->getSide().startsWith("China") : p->getSide().startsWith(buster || oil || bunker || microwaveCapture || losses || garrison ? "GLA" : "America")) &&
		    m_player->getRelationship(p->getDefaultTeam()) == ENEMIES) { enemy = p; break; }
	}
	if (!enemy) return TRUE;
	static FocusedState s;
	const UnsignedInt now = TheGameLogic->getFrame();
	// The attacked computer plays on as usual.
	if (workers || site || capture || bunker || microwaveCapture || losses || garrison)
	{
		if (workers)
			huntWorkers(s, m_player, enemy);
		else if (site)
			attackSite(s, m_player, enemy);
		else if (losses)
			loseBuildings(s, m_player, enemy);
		else if (garrison)
			clearBuilding(s, m_player, enemy);
		else if (bunker)
			approachBunker(s, m_player, enemy);
		else if (microwaveCapture)
			offerMicrowaveCapture(s, m_player, enemy);
		else
			captureBuilding(s, m_player, enemy, microwaved);
		return FALSE;
	}
	if (now < 90) return TRUE;
	if (!s.start)
	{
		Coord3D other{};
		if (!maverickStartPositionLoc(m_player->getMpStartIndex(), &s.home) || !maverickStartPositionLoc(enemy->getMpStartIndex(), &other))
		{ printf("GX_QA_ERROR %u no-start-position\n", now); return TRUE; }
		s.center = ground(maverickComputeOffsetToward(other, s.home, buster ? 250.0f : 900.0f));
		s.start = now;
		for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject()) s.baseline.push_back(o->getID());
		m_baseCenter = s.home;
		m_baseCenterSet = TRUE;
		m_baseRadius = 450.0f;
		if (buster)
		{
			if (const UpgradeTemplate *u = TheUpgradeCenter->findUpgrade("Upgrade_AmericaBunkerBusters"))
				m_player->addUpgrade(u, UPGRADE_STATUS_COMPLETE);
		}
	}
	const UnsignedInt elapsed = now - s.start;
	const Int me = m_player->getPlayerIndex();
	if (hijack)
	{
		// 5 trajectories x 4 initial distances x 2 approach sides, with
		// the real Dozer and Hijacker locomotors and capture collision.
		// Construction uses the same BuildAssistant path as a playable AI.
		const UnsignedInt period=hijackDetector?1830u:1800u;
		const Int trial=Int(elapsed/period), tick=Int(elapsed%period)-(hijackDetector?30:0);
		// Let destroyed structures release their pathfinder footprints before
		// the next detector trial. This prevents the last outcome changing
		// the next canonical setup's legality.
		if (hijackDetector && tick<0)
		{
			if (tick==-30)
			{
				clear(s);
				if (s.trial<0)
					for (ObjectID id:s.baseline)
						if (Object *o=get(id))
							if (o->getControllingPlayer()==enemy && o->isKindOf(KINDOF_DOZER)) TheGameLogic->destroyObject(o);
			}
			return TRUE;
		}
		const Int lastTick=hijackDetector?1798:Int(period)-2;
		if (trial>=(hijackDetector?12:40)) return TRUE;
		const Int defenseKind=trial%3;
		const Int motion=hijackDetector?0:trial%5;
		const Int distance=hijackDetector?(defenseKind==0?360:defenseKind==1?550:160)+20*((trial/3)%2):120+120*((trial/5)%4);
		const Int flank=hijackDetector?(trial/6?1:-1):(trial/20?1:-1);
		const Bool china=enemy->getSide().startsWith("China");
		Coord3D other;
		if (!maverickStartPositionLoc(enemy->getMpStartIndex(),&other)) return TRUE;
		const Real length=max(1.0f,WWMath::Sqrtf(wingDist(s.home,other)));
		const Real dx=(other.x-s.home.x)/length,dy=(other.y-s.home.y)/length;
		// GeneralsX @feature TigerWare 28/12/2026 Next to the enemy's start position, where No Rush protects the Dozer.
		const Real start=hijackInBase?length-150.0f:850.0f;
		const Coord3D at=ground({s.home.x+dx*start,s.home.y+dy*start,0});
		auto offset = [&](Real forward,Real lateral) {
			return ground({at.x+dx*forward-dy*lateral,at.y+dy*forward+dx*lateral,0});
		};
		if (s.trial!=trial)
		{
			clear(s);
			if (s.trial<0)
				for (ObjectID id:s.baseline)
					if (Object *o=get(id))
						if (o->getControllingPlayer()==enemy && o->isKindOf(KINDOF_DOZER)) TheGameLogic->destroyObject(o);
			s.trial=trial;
			m_earlyFootProgressFrame=0;m_earlyFootGoal={};m_earlyFootProgressPos={};
			m_earlyFootAmbushSupply=INVALID_ID;m_earlyFootAmbushUntil=0;m_earlyFootAmbushPoint={};
			m_earlyFootTrackActor=INVALID_ID;m_earlyFootTrackTarget=INVALID_ID;m_earlyFootSeenFrame=0;
			Object *thief=spawn(s,m_player,"Slth_GLAInfantryHijacker",at);
			Object *dozer=spawn(s,enemy,china?"Tank_ChinaVehicleDozer":"AirF_AmericaVehicleDozer",
			                   offset(Real(distance),Real(flank)*70.0f),WWMath::Atan2f(dy,dx));
			if (!thief || !dozer || !dozer->getAI()) {printf("GX_QA_ERROR %u hijack-spawn\n",now);return TRUE;}
			s.lead=thief->getID();s.bus=dozer->getID();s.tunnel=INVALID_ID;
			if (hijackDetector)
			{
				if (!china) {printf("GX_QA_ERROR %u hijack-detector-needs-china\n",now);return TRUE;}
				const ThingTemplate *power=TheThingFactory->findTemplate("Tank_ChinaPowerPlant");
				Object *plant=nullptr;
				for (Real side:{220.0f,-220.0f,320.0f,-320.0f})
				{
					Coord3D pos=ground({other.x-dx*220.0f-dy*side,other.y-dy*220.0f+dx*side,0});
					if (!power || TheBuildAssistant->isLocationLegalToBuild(&pos,power,0.0f,BuildAssistant::NO_OBJECT_OVERLAP,dozer,enemy)!=LBC_OK) continue;
					plant=spawn(s,enemy,"Tank_ChinaPowerPlant",pos);if (plant) break;
				}
				if (!plant) printf("GX_QA_ERROR %u hijack-detector-power-%d\n",now,trial);
				const Real forward=defenseKind==0?distance*0.5f:defenseKind==1?distance*0.5f:Real(distance);
				const Real side=defenseKind==0?320.0f:defenseKind==1?70.0f:250.0f;
				const ThingTemplate *type=TheThingFactory->findTemplate("Tank_ChinaGattlingCannon");
				Object *detector=nullptr;
				for (Real delta:{0.0f,15.0f,-15.0f})
				{
					Coord3D pos=offset(forward,(side+delta)*flank);
					if (!type || TheBuildAssistant->isLocationLegalToBuild(&pos,type,0.0f,BuildAssistant::NO_OBJECT_OVERLAP,dozer,enemy)!=LBC_OK) continue;
					detector=spawn(s,enemy,"Tank_ChinaGattlingCannon",pos);if (detector) break;
				}
				if (!detector) printf("GX_QA_ERROR %u hijack-detector-spawn-%d\n",now,trial);
				else printf("GX_QA_HIJACK_DEFENSE %u %d %d %d %d %.1f %.1f\n",now,me,trial,defenseKind,int(detector->getID()),detector->getPosition()->x,detector->getPosition()->y);
			}
			if (motion==4)
			{
				const ThingTemplate *type=TheThingFactory->findTemplate(china?"Tank_ChinaPowerPlant":"AirF_AmericaPowerPlant");
				Object *site=nullptr;
				if (type)
					for (Real side:{180.0f,280.0f,-200.0f})
					{
						Coord3D p=offset(Real(distance)+250.0f,side*flank);
						if (TheBuildAssistant->isLocationLegalToBuild(&p,type,0.0f,BuildAssistant::NO_OBJECT_OVERLAP,dozer,enemy)!=LBC_OK) continue;
						enemy->getMoney()->deposit(type->calcCostToBuild(enemy));
						site=TheBuildAssistant->buildObjectNow(dozer,type,&p,0.0f,enemy);
						if (site) break;
					}
				if (!site) printf("GX_QA_ERROR %u hijack-construction-%d\n",now,trial);
				else {s.tunnel=site->getID();s.objects.push_back(site->getID());}
			}
			printf("GX_QA_HIJACK_CASE %u %d %d %d %d %d %d %d %d\n",now,me,trial,motion,distance,flank,int(s.lead),int(s.bus),int(s.tunnel));
		}
		Object *thief=get(s.lead),*dozer=get(s.bus),*site=get(s.tunnel);
		const Bool alive=thief && !thief->isEffectivelyDead();
		const Bool targetAlive=dozer && !dozer->isEffectivelyDead();
		const Bool captured=targetAlive && dozer->getControllingPlayer()==m_player;
		if (tick==1 && targetAlive && !captured && motion>0 && motion<4)
		{
			Coord3D destination=motion==1?offset(-250.0f,Real(flank)*70.0f):
			                    motion==2?offset(Real(distance),Real(-flank)*400.0f):
			                    offset(Real(distance)+420.0f,Real(flank)*70.0f);
			dozer->getAI()->aiMoveToPosition(&destination,CMD_FROM_AI);
		}
		if (hijackDetector && tick==30)
			printf("GX_QA_HIJACK_DEFENSE_POWER %u %d %d %d %d\n",now,me,trial,int(enemy->getEnergy()->getProduction()),int(enemy->getEnergy()->getConsumption()));
		if (alive && targetAlive && !captured && tick%30==15)
		{
			// The AI keeps out of a protected base by itself. Here a player gives the order.
			if (hijackInBase) thief->getAI()->aiEnter(dozer,CMD_FROM_PLAYER);
			else doOpeningHijack(thief);
		}
		if ((tick%15==10 || tick==lastTick) && targetAlive)
		{
			AIUpdateInterface *ai=alive?thief->getAI():nullptr;
			const Coord3D tp=alive?*thief->getPosition():at, dp=*dozer->getPosition();
			printf("GX_QA_HIJACK_STATE %u %d %d %d %d %d %d %d %d %d %.1f %.1f %.1f %.1f %d %d %d\n",
			       now,me,trial,int(alive),int(captured),int(targetAlive),
			       int(alive && maverickKnowsAbout(dozer,me)),int(alive && TheActionManager->canHijackVehicle(thief,dozer,CMD_FROM_AI)),
			       int(ai && ai->getEnterTarget()==dozer),int(ai && ai->isMoving()),tp.x,tp.y,dp.x,dp.y,
			       int(dozer->getAI() && dozer->getAI()->isMoving()),int(alive && detectorNear(tp,350.0f)),
			       int(site && !site->isEffectivelyDead() && site->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION)));
		}
		if (tick==lastTick)
			printf("GX_QA_HIJACK_END %u %d %d %d %d %d\n",now,me,trial,int(captured),int(alive),int(targetAlive));
		return TRUE;
	}
	if (demo)
	{
		// A controlled delivery with four real passengers, two power
		// plants and two economic vehicles. No scripted dismounts, kills
		// or weapon upgrades: the regular raid controller must do them.
		if (s.trial<0)
		{
			s.trial=0;
			Coord3D enemyStart;
			if (!maverickStartPositionLoc(enemy->getMpStartIndex(),&enemyStart)) return TRUE;
			const Real length=max(1.0f,WWMath::Sqrtf(wingDist(s.home,enemyStart)));
			const Real dx=(enemyStart.x-s.home.x)/length,dy=(enemyStart.y-s.home.y)/length;
			Coord3D at=ground({s.home.x+dx*850.0f,s.home.y+dy*850.0f,0});
			Object *car=spawn(s,m_player,"Slth_GLAVehicleTechnical",at,WWMath::Atan2f(dy,dx));
			if (!car || !car->getContain()) return TRUE;
			s.bus=car->getID();
			for (Int i=0;i<(salvage?0:4);++i)
			{
				Coord3D p=at;p.x+=30.0f+i*15.0f;
				Object *r=spawn(s,m_player,"Slth_GLAInfantryTerrorist",ground(p));
				if (r) car->getContain()->addToContain(r);
			}
			Coord3D p1=ground({at.x+dx*230.0f,at.y+dy*230.0f,0});
			Coord3D p2=ground({p1.x+dx*350.0f-dy*350.0f,p1.y+dy*350.0f+dx*350.0f,0});
			Object *first=salvage?nullptr:spawn(s,enemy,"AirF_AmericaPowerPlant",p1);
			Object *next=salvage?nullptr:spawn(s,enemy,"AirF_AmericaPowerPlant",p2);
			if (salvage)
			{
				m_demoRaidRide=car->getID();
				m_demoRaidDrop=s.home;
				m_demoRaidStart=now;
				m_demoRaidReleased=TRUE;
			}
			s.lead=first?first->getID():INVALID_ID;s.tunnel=next?next->getID():INVALID_ID;
			for (Int i=0;i<2;++i)
			{
				Coord3D p=ground({p2.x-dx*200.0f-dy*(180.0f+80.0f*i),p2.y-dy*200.0f+dx*(180.0f+80.0f*i),0});
				if (salvage) p=ground({at.x+dx*(130.0f+220.0f*i)-dy*60.0f,at.y+dy*(130.0f+220.0f*i)+dx*60.0f,0});
				Object *truck=spawn(s,enemy,"Tank_ChinaVehicleSupplyTruck",p);
				if (truck) s.jets[i]=truck->getID();
			}
			printf("GX_QA_DEMO_SETUP %u %d %d %d %d %d %d %d\n",now,me,int(s.bus),int(s.lead),int(s.tunnel),int(s.jets[0]),int(s.jets[1]),int(car->getContain()->getContainCount()));
		}
		doTechnicalRaids();
		doSalvage();
		if (elapsed%LOGICFRAMES_PER_SECOND==0)
		{
			Object *car=get(s.bus);
			Object *a=get(s.lead),*b=get(s.tunnel);
			Bool alive=car && !car->isEffectivelyDead();
			printf("GX_QA_DEMO_STATE %u %d %d %d %d %d %d %d\n",now,me,int(s.bus),int(alive),
			    alive?car->getContain()->getContainCount():0,int(a && !a->isEffectivelyDead()),int(b && !b->isEffectivelyDead()),
			    alive?(car->testWeaponSetFlag(WEAPONSET_CRATEUPGRADE_TWO)?2:car->testWeaponSetFlag(WEAPONSET_CRATEUPGRADE_ONE)?1:0):0);
		}
		return TRUE;
	}
	if (oil)
	{
		// Janis's Defcon 6 game (21/12/2026): four of our infantry beside two enemy-held oil derricks. From 5 s
		// one is sent to capture the far derrick and one the near one, repeated every half second like the
		// AI's recapture loop; the other two only stand there. At 20 s an enemy Rebel walks in. Units, weapons,
		// capturing and target acquisition are real; nothing is ordered to attack.
		if (s.trial < 0)
		{
			s.trial = 0;
			if (const UpgradeTemplate *u = TheUpgradeCenter->findUpgrade("Upgrade_InfantryCaptureBuilding"))
				m_player->addUpgrade(u, UPGRADE_STATUS_COMPLETE);
			Coord3D other;
			if (!maverickStartPositionLoc(enemy->getMpStartIndex(), &other)) return TRUE;
			const Real length = max(1.0f, WWMath::Sqrtf(wingDist(s.home, other)));
			const Real dx = (other.x - s.home.x) / length, dy = (other.y - s.home.y) / length;
			Object *a = spawn(s, enemy, "TechOilDerrick", ground({s.home.x + dx * 450.0f, s.home.y + dy * 450.0f, 0}));
			Object *b = spawn(s, enemy, "TechOilDerrick", ground({s.home.x + dx * 450.0f - dy * 220.0f, s.home.y + dy * 450.0f + dx * 220.0f, 0}));
			s.lead = a ? a->getID() : INVALID_ID;
			s.tunnel = b ? b->getID() : INVALID_ID;
			ObjectID crew[4] = {INVALID_ID, INVALID_ID, INVALID_ID, INVALID_ID};
			for (Int i = 0; i < 4; ++i)
			{
				Object *o = spawn(s, m_player, "ChinaInfantryRedguard",
				    ground({s.home.x + dx * 340.0f + dy * (30.0f * i - 45.0f), s.home.y + dy * 340.0f - dx * (30.0f * i - 45.0f), 0}));
				if (o) crew[i] = o->getID();
			}
			s.jets[0] = crew[0];
			s.jets[1] = crew[1];
			printf("GX_QA_OIL_SETUP %u %d %d %d %d %d %d %d\n", now, me, int(s.lead), int(s.tunnel),
			       int(crew[0]), int(crew[1]), int(crew[2]), int(crew[3]));
		}
		if (elapsed >= 150 && elapsed % 15 == 0)
			for (Int k = 0; k < 2; ++k)
			{
				Object *unit = get(s.jets[k]);
				Object *target = get(k == 0 ? s.tunnel : s.lead);
				if (!unit || unit->isEffectivelyDead() || !target || target->isEffectivelyDead() || target->getControllingPlayer() == m_player)
					continue;
				const SpecialAbilityUpdate *active = unit->findSpecialAbilityUpdate(SPECIAL_INFANTRY_CAPTURE_BUILDING);
				if (active && active->getActiveTargetID() == target->getID())
					continue;
				SpecialPowerModuleInterface *power = unit->findSpecialPowerModuleInterface(SPECIAL_INFANTRY_CAPTURE_BUILDING);
				if (power && TheActionManager->canCaptureBuilding(unit, target, CMD_FROM_AI))
				{
					AIRecord::specialPowerAtObject(power, target, 0);
					printf("GX_QA_OIL_ORDER %u %d %d %d\n", now, me, int(unit->getID()), int(target->getID()));
				}
			}
		if (elapsed == 600)
			if (Object *a = get(s.lead))
			{
				Object *rebel = spawn(s, enemy, "GLAInfantryRebel", ground(maverickComputeOffsetToward(*a->getPosition(), s.home, -160.0f)));
				s.bus = rebel ? rebel->getID() : INVALID_ID;
				printf("GX_QA_OIL_ENEMY %u %d %d\n", now, me, int(s.bus));
			}
		if (elapsed % 30 == 0)
		{
			const Object *a = get(s.lead), *b = get(s.tunnel), *r = get(s.bus);
			printf("GX_QA_OIL_STATE %u %d %d %d %d %d %d\n", now, me,
			       a && !a->isEffectivelyDead() ? a->getControllingPlayer()->getPlayerIndex() : -1, int(a && !a->isEffectivelyDead()),
			       b && !b->isEffectivelyDead() ? b->getControllingPlayer()->getPlayerIndex() : -1, int(b && !b->isEffectivelyDead()),
			       int(r && !r->isEffectivelyDead()));
		}
		return TRUE;
	}
	if (buster)
	{
		// Five order delays x three distances x two cargo mixes x three formations. Fresh objects
		// on each trial; the physics, weapon damage and bunker ejection are real.
		const UnsignedInt period = 900;
		const Int trial = Int(elapsed / period);
		const UnsignedInt tick = elapsed % period;
		if (trial >= 90) return TRUE;
		const Int delays[] = {15, 30, 39, 48, 60};
		const Int distances[] = {500, 850, 1200};
		const Int firstSplit[] = {30, 39, 39, 48, 48};
		const Int secondSplit[] = {60, 60, 72, 72, 84};
		const Int delay = confirm ? (adaptive && trial % 5 < 2 ? 48 : 39) : split ? firstSplit[trial % 5] : delays[trial % 5];
		const Int secondDelay = confirm ? 72 : split ? secondSplit[trial % 5] : delay;
		const Int confirmDistances[] = {400, 600, 850, 1100, 1400};
		const Int preferredDistances[] = {850, 950, 1100, 1250, 1400};
		const Int distance = preferredStage ? preferredDistances[trial % 5] : confirm ? confirmDistances[trial % 5] : distances[(trial / 5) % 3];
		const Int mix = confirm ? (trial / 5) % 3 : (trial / 15) % 2;
		const Int variant = confirm ? trial / 15 : trial / 30;
		const UnsignedInt release = confirm ? 75 + variant * 9 : 90 + variant * 15;
		if (s.trial != trial)
		{
			clear(s);
			s.trial = trial;
			Coord3D target = s.center;
			Object *tunnel = spawn(s, enemy, "GLATunnelNetwork", target);
			if (!tunnel || !tunnel->getContain()) return TRUE;
			s.tunnel = tunnel->getID();
			for (Int i = 0; i < (mix == 2 ? 6 : 4); ++i)
			{
				Coord3D p = target; p.x += 45.0f + 20.0f * i;
				Object *unit = spawn(s, enemy, mix && i >= 2 ? "GLAVehicleQuadCannon" : "GLATankScorpion", ground(p));
				if (unit) tunnel->getContain()->addToContain(unit);
			}
			// Exact approach distances, bounded to the map. The generic offset
			// helper caps movement at 80% of the distance to its second point.
			// Confirmation mirrors production's minimum 650-unit rally rule.
			const Real length = max(1.0f, WWMath::Sqrtf(wingDist(target, s.home)));
			const Real stageDistance = confirm ? max(650.0f, Real(distance)) : Real(distance);
			Coord3D stage = {target.x + (s.home.x-target.x)*stageDistance/length,
			                 target.y + (s.home.y-target.y)*stageDistance/length,0};
			Region3D extent; TheTerrainLogic->getExtent(&extent);
			stage.x = max(extent.lo.x+100.0f,min(extent.hi.x-100.0f,stage.x));
			stage.y = max(extent.lo.y+100.0f,min(extent.hi.y-100.0f,stage.y));
			stage = ground(stage);
			Coord3D field = ground(maverickComputeOffsetToward(stage, s.home, 250.0f));
			spawn(s, m_player, "AirF_AmericaAirfield", field);
			const Real heading = WWMath::Atan2f(target.y - stage.y, target.x - stage.x);
			for (Int j = 0; j < 3; ++j)
			{
				Coord3D p = stage; p.x += (30.0f + variant * (confirm ? 6.0f : 20.0f)) * (j - 1); p.y += (25.0f + variant * (confirm ? 3.0f : 12.0f)) * (1 - j); p.z += 80.0f;
				Object *jet = spawn(s, m_player, j == 0 ? "AirF_AmericaJetStealthFighter" : "AirF_AmericaJetRaptor", p, heading);
				if (!jet || !jet->getAI()) continue;
				if (!j) s.lead = jet->getID(); else s.jets[j-1] = jet->getID();
				Coord3D hold = stage;
				jet->getAI()->aiMoveToPosition(&hold, CMD_FROM_AI);
			}
			printf("GX_QA_CASE %u %d %d %d %d %d %d %d %d %d\n", now, me, trial, delay, distance, mix, int(s.tunnel), int(tunnel->getContain()->getContainCount()), variant, secondDelay);
		}
		Object *target = get(s.tunnel);
		if (tick == release && wingFinished(target))
			if (Object *jet = get(s.lead))
			{
				jet->getAI()->aiAttackObject(target, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
				printf("GX_BUSTER_LEAD %u %d %d %d %.0f %.0f %.0f\n", now, me, int(s.lead), int(s.tunnel), jet->getPosition()->x, jet->getPosition()->y, WWMath::Sqrtf(wingDist(*jet->getPosition(),*target->getPosition())));
			}
		if (wingFinished(target))
			for (Int j = 0; j < 2; ++j)
				if (tick == release + UnsignedInt(j ? secondDelay : delay))
				if (Object *jet = get(s.jets[j]))
				{
					jet->getAI()->aiAttackObject(target, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
					printf("GX_BUSTER_FOLLOW %u %d %d %d %u\n", now, me, int(s.jets[j]), int(s.tunnel), now);
				}
		if (tick == period-2)
			printf("GX_QA_END %u %d %d %d\n", now, me, trial, int(target && !target->isEffectivelyDead()));
	}
	else
	{
		// Start a fresh bus with a nearby crew; later simulate a reclaimed
		// sniped bus using the actual KILLPILOT damage path (no sniper aiming fixture).
		if (s.trial < 0)
		{
			s.trial = 0;
			Coord3D at = ground(maverickComputeOffsetToward(s.home, s.center, 850.0f));
			Object *b = spawn(s, m_player, "Slth_GLAVehicleBattleBus", at);
			if (!b) return TRUE;
			s.bus = b->getID();
			for (Int j = 0; j < 8; ++j)
			{
				Coord3D p = at; p.x += (j % 4) * 35.0f - 50.0f; p.y += 90.0f + (j / 4) * 35.0f;
				spawn(s,m_player,"Slth_GLAInfantryTunnelDefender",ground(p));
			}
			printf("GX_QA_BUS %u %d initial %d\n",now,me,int(s.bus));
		}
		if (elapsed == 600)
		{
			Object *b = get(s.bus);
			if (!b || b->isEffectivelyDead()) { printf("GX_QA_ERROR %u bus-lost-before-combat\n",now); return TRUE; }
			Coord3D at = ground(*b->getPosition());
			for (Int j = 0; j < 4; ++j)
			{
				Coord3D p = at; p.x += 65.0f + j*45.0f;
				spawn(s,m_player,"GLATankScorpion",ground(p));
			}
			for (Int j = 0; j < 2; ++j)
			{
				Coord3D p = maverickComputeOffsetToward(at,s.center,325.0f); p.y += j*70.0f;
				spawn(s,enemy,"AirF_AmericaVehicleHumvee",ground(p));
			}
			printf("GX_QA_BUS %u %d combat %d\n",now,me,int(s.bus));
		}
		if (elapsed == 1500)
			if (Object *b = get(s.bus))
				if (!b->isEffectivelyDead() && b->getContain())
				{
					DamageInfo damage;
					damage.in.m_damageType = DAMAGE_KILLPILOT;
					damage.in.m_amount = 1.0f;
					damage.in.m_sourcePlayerMask = enemy->getPlayerMask();
					b->attemptDamage(&damage);
					printf("GX_QA_BUS %u %d sniped %d\n",now,me,int(s.bus));
					printf("GX_QA_SNIPED %u %d %d %d %d\n",now,me,int(s.bus),int(b->isDisabledByType(DISABLED_UNMANNED)),int(b->getContain()->getContainCount()));
				}
		if (elapsed >= 1500)
		{
			manEmptyVehicles();
			if (Object *b = get(s.bus))
				if (s.trial == 0 && b->getControllingPlayer() == m_player && !b->isDisabledByType(DISABLED_UNMANNED))
				{
					s.trial = 1;
					printf("GX_QA_BUS %u %d reclaimed %d\n",now,me,int(s.bus));
				}
		}
		// After the actual pilot kill/recrew, supply a second mobile fight.
		if (elapsed == 2100)
			if (Object *b = get(s.bus))
				if (!b->isEffectivelyDead())
				{
					for (Int j = 0; j < 2; ++j)
					{
						Coord3D p = maverickComputeOffsetToward(*b->getPosition(), s.center, 325.0f);
						p.y += j * 70.0f;
						spawn(s, enemy, "AirF_AmericaVehicleHumvee", ground(p));
					}
					printf("GX_QA_BUS %u %d second-combat %d\n", now, me, int(s.bus));
				}
		doBattleBuses(TRUE);
	}
	return TRUE;
}
