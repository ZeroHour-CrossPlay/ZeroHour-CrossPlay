// @feature TigerWare 30/12/2026 Records what the computer players do, and plays it back without them thinking.
#include "PreRTS.h"

#include "GameLogic/AIRecord.h"

#include "Common/Money.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/RandomValue.h"
#include "Common/SpecialPower.h"
#include "Common/Team.h"
#include "Common/ThingFactory.h"
#include "Common/ThingTemplate.h"
#include "Common/Upgrade.h"
#include "Common/XferCRC.h"
#include "Common/BuildAssistant.h"
#include "GameClient/ControlBar.h"
#include "GameLogic/AI.h"
#include "GameLogic/AIPathfind.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/DozerAIUpdate.h"
#include "GameLogic/Module/OverchargeBehavior.h"
#include "GameLogic/Module/ProductionUpdate.h"
#include "GameLogic/Module/SpecialPowerModule.h"
#include "GameLogic/Module/SupplyTruckAIUpdate.h"
#include "GameLogic/Module/UpdateModule.h"
#include "GameLogic/Object.h"
#include "GameLogic/PartitionManager.h"
#include "GameLogic/PolygonTrigger.h"
#include "GameLogic/ScriptEngine.h"
#include "GameLogic/Scripts.h"
#include "GameLogic/TerrainLogic.h"
#include "GameLogic/Weapon.h"
#include "GameLogic/AIPlayer.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

extern void (*TheGameLogicRandomListener)();

namespace AIRecord
{

Mode s_mode = OFF;
Bool s_thinking = FALSE;

static std::vector<UnsignedByte> s_data;	///< recording: not in the replay file yet, playback: all of it
static size_t s_at = 0;
static Thought s_thought = THINK_START;
static Int s_lastDeed = 0;
static Int s_cells = 0;	///< searched by the pathfinder when the computer player started thinking

// A thought that changes nothing and has the same answer as the last one of its kind is only counted.
static UnsignedInt s_same = 0;	///< recording: not written yet, playback: not asked yet
static Bool s_pending = FALSE;	///< recording: the thought isn't written yet
static Bool s_wasSame = FALSE;	///< playback: the thought just asked was only counted
static std::vector<UnsignedByte> s_answers[256];

struct ObjectState
{
	UnsignedInt id;
	UnsignedInt crc;
};
static std::vector<ObjectState> s_strict;
static UnsignedInt s_strictRest[4];

static void writeSame()
{
	if (!s_same)
		return;
	put(SAME_AGAIN);
	put(s_same);
	s_same = 0;
}

static void writePending()
{
	writeSame();
	if (!s_pending)
		return;
	s_pending = FALSE;
	put(THOUGHT);
	put(s_thought);
}

static UnsignedInt crcOf(Snapshot *snapshot)
{
	XferCRC crc;
	crc.open("part");
	crc.xferSnapshot(snapshot);
	crc.close();
	return crc.getCRC();
}

static void drawn()
{
	Act act(DID_DRAW);
}

static void start(Mode mode)
{
	s_mode = mode;
	s_thinking = FALSE;
	s_data.clear();
	s_at = 0;
	s_same = 0;
	s_pending = FALSE;
	s_wasSame = FALSE;
	for (std::vector<UnsignedByte> &answer : s_answers)
		answer.clear();
	TheGameLogicRandomListener = mode == RECORD ? drawn : nullptr;
}

void beginRecording() { start(RECORD); }

void beginPlayback(std::vector<UnsignedByte> &&commands)
{
	start(PLAY);
	s_data = std::move(commands);
}

void end() { start(OFF); }

size_t waitingBytes() { return s_mode == RECORD ? s_data.size() : 0; }

std::vector<UnsignedByte> takeRecorded()
{
	writeSame();
	std::vector<UnsignedByte> data;
	data.swap(s_data);
	return data;
}

// The recording doesn't fit the match. The computer players think for themselves from here on, as in replays without it.
static void giveUp(const char *why)
{
	fprintf(stderr, "[AIRecord] STOPPED frame=%u thought=%d deed=%d: %s\n", TheGameLogic->getFrame(), Int(s_thought), s_lastDeed, why);
	fflush(stderr);
	end();
}
[[noreturn]] static void stop(const char *why) { throw std::runtime_error(why); }

void put(const void *data, size_t size)
{
	const UnsignedByte *bytes = static_cast<const UnsignedByte *>(data);
	s_data.insert(s_data.end(), bytes, bytes + size);
}
void put(const Object *object) { put(object ? object->getID() : INVALID_ID); }
void put(const Team *team) { put(team ? team->getID() : TEAM_ID_INVALID); }
void put(const Player *player) { put(player ? player->getPlayerIndex() : Int(-1)); }
void put(const AsciiString &text) { put(UnsignedShort(text.getLength())); put(text.str(), text.getLength()); }
void put(const ThingTemplate *thing) { put(thing ? thing->getName() : AsciiString::TheEmptyString); }
void put(const UpgradeTemplate *upgrade) { put(upgrade ? upgrade->getUpgradeName() : AsciiString::TheEmptyString); }
void put(const CommandButton *button) { put(button ? button->getName() : AsciiString::TheEmptyString); }
void put(const Waypoint *waypoint) { put(waypoint ? waypoint->getID() : INVALID_WAYPOINT_ID); }
void put(const Coord3D *at) { put(Bool(at != nullptr)); if (at) put(*at); }

void get(void *data, size_t size)
{
	if (size > s_data.size() - s_at)
		stop("the recording ends here");
	if (size)
		memcpy(data, &s_data[s_at], size);
	s_at += size;
}

static AsciiString getText()
{
	char text[256] = {};
	const UnsignedShort length = get<UnsignedShort>();
	if (length >= sizeof(text))
		stop("bad text");
	get(text, length);
	return text;
}
static Object *getObject() { return TheGameLogic->findObjectByID(get<ObjectID>()); }
static Object *needObject()
{
	Object *object = getObject();
	if (!object)
		stop("an object is missing");
	return object;
}
static Team *getTeam() { return TheTeamFactory->findTeamByID(get<TeamID>()); }
static Player *getPlayer() { const Int index = get<Int>(); return index < 0 ? nullptr : ThePlayerList->getNthPlayer(index); }
static const ThingTemplate *getThing() { const AsciiString name = getText(); return name.isEmpty() ? nullptr : TheThingFactory->findTemplate(name); }
static const UpgradeTemplate *getUpgrade() { const AsciiString name = getText(); return name.isEmpty() ? nullptr : TheUpgradeCenter->findUpgrade(name); }
static const CommandButton *getButton() { const AsciiString name = getText(); return name.isEmpty() ? nullptr : TheControlBar->findCommandButton(name); }
static const Waypoint *getWaypoint() { return TheTerrainLogic->getWaypointByID(get<WaypointID>()); }
static const Coord3D *getPlace(Coord3D *place) { if (!get<Bool>()) return nullptr; *place = get<Coord3D>(); return place; }

struct ModuleAccess : public ObjectModule
{
	static Object *unitOf(ObjectModule *module)
	{
		Object *(ObjectModule::*of)() = &ModuleAccess::getObject;
		return module ? (module->*of)() : nullptr;
	}
};

static UnsignedInt mix(UnsignedInt crc, UnsignedInt value) { return (crc ^ value) * 16777619u + (crc >> 15); }

static void takeState(std::vector<ObjectState> &objects, UnsignedInt (&rest)[4])
{
	objects.clear();
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		// Not in the checksum of the game: the team and what the unit is about to do.
		UnsignedInt crc = mix(crcOf(o), o->getTeam() ? o->getTeam()->getID() : 0);
		if (AIUpdateInterface *ai = o->getAI())
		{
			crc = mix(mix(crc, ai->getCurrentStateID()), Int(ai->isRecruitable()) + 2 * Int(ai->getLastCommandSource()));
			if (const Coord3D *goal = ai->getGoalPosition())
				crc = mix(mix(crc, Int(goal->x * 16.0f)), Int(goal->y * 16.0f));
			crc = mix(crc, ai->getGoalObject() ? ai->getGoalObject()->getID() : 0);
		}
		objects.push_back({ UnsignedInt(o->getID()), crc });
	}
	rest[0] = GetGameLogicRandomSeedCRC();
	rest[1] = crcOf(ThePartitionManager);
	rest[2] = crcOf(TheAI);
	rest[3] = 0;
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
		rest[3] = mix(rest[3], ThePlayerList->getNthPlayer(i)->getMoney()->countMoney());
}

// Names the first differences; TRUE if there are none.
static Bool sameState(const char *what, const std::vector<ObjectState> &was, const UnsignedInt (&wasRest)[4],
	const std::vector<ObjectState> &is, const UnsignedInt (&isRest)[4])
{
	Int found = 0;
	auto name = [](UnsignedInt id)
	{
		const Object *o = TheGameLogic->findObjectByID(ObjectID(id));
		return o ? o->getTemplate()->getName().str() : "-";
	};
	for (size_t i = 0; i < was.size() || i < is.size(); ++i)
	{
		const ObjectState a = i < was.size() ? was[i] : ObjectState{ 0, 0 };
		const ObjectState b = i < is.size() ? is[i] : ObjectState{ 0, 0 };
		if (a.id == b.id && a.crc == b.crc)
			continue;
		if (++found <= 6)
			printf("%s frame=%u thought=%d deed=%d object %u %s / %u %s%s\n", what, TheGameLogic->getFrame(), Int(s_thought), s_lastDeed,
			       a.id, name(a.id), b.id, name(b.id), a.id == b.id ? " changed" : "");
		if (a.id != b.id)
			break;
	}
	static const char *const parts[] = { "random", "partition", "ai", "money" };
	for (Int i = 0; i < 4; ++i)
		if (wasRest[i] != isRest[i])
		{
			++found;
			printf("%s frame=%u thought=%d deed=%d %s\n", what, TheGameLogic->getFrame(), Int(s_thought), s_lastDeed, parts[i]);
		}
	return !found;
}

static Bool isStrict()
{
	// From this frame on; checking everything takes long.
	static const char *const from = getenv("GX_AI_STRICT");
	static const UnsignedInt frame = from ? UnsignedInt(atoi(from)) : 0;
	return from && TheGameLogic->getFrame() >= frame;
}

static void beginPart()
{
	s_cells = TheAI->pathfinder()->getCellsAllocated();
	if (isStrict())
		takeState(s_strict, s_strictRest);
}

static void endPart()
{
	// Path searches of a computer player count in the checksum.
	const Int cells = TheAI->pathfinder()->getCellsAllocated();
	if (cells != s_cells)
	{
		writePending();
		put(DID_SEARCH);
		put(cells);
		TheAI->pathfinder()->setCellsAllocated(s_cells);
	}
	if (isStrict())
	{
		std::vector<ObjectState> now;
		UnsignedInt rest[4];
		takeState(now, rest);
		rest[0] = s_strictRest[0];	// drawn() records every random number
		sameState("GX_AI_UNRECORDED", s_strict, s_strictRest, now, rest);
	}
	TheAI->pathfinder()->setCellsAllocated(cells);
}

void Act::start(Deed deed)
{
	endPart();
	m_active = TRUE;
	s_thinking = FALSE;
	s_lastDeed = deed;
	writePending();
	put(deed);
}

void Act::finish()
{
	s_thinking = TRUE;
	beginPart();
}

Order::Order(AICommandInterface *unit, const AICommandParms *parms) :
	Act(DID_ORDER, ModuleAccess::unitOf(dynamic_cast<AIUpdateInterface *>(unit)), parms->m_cmd, parms->m_cmdSource, parms->m_pos, parms->m_obj,
	    parms->m_otherObj, parms->m_team, parms->m_waypoint, parms->m_polygon ? parms->m_polygon->getID() : Int(-1), parms->m_intValue,
	    parms->m_commandButton, UnsignedShort(parms->m_coords.size()))
{
	if (!m_active)
		return;
	for (const Coord3D &at : parms->m_coords)
		put(at);
	if (parms->m_path)
		printf("GX_AI_UNRECORDED path of order %d\n", Int(parms->m_cmd));
}

void lookAtWeapon(const Weapon *weapon)
{
	if (!s_thinking || s_mode != RECORD)
		return;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		for (Int slot = 0; slot < WEAPONSLOT_COUNT; ++slot)
			if (o->getWeaponInWeaponSlot(WeaponSlotType(slot)) == weapon)
			{
				Act act(DID_LOOK_AT_WEAPON, o, WeaponSlotType(slot));
				return;
			}
	printf("GX_AI_UNRECORDED frame=%u a weapon without a unit\n", TheGameLogic->getFrame());
}

void specialPower(SpecialPowerModuleInterface *power, UnsignedInt options)
{
	Act act(DID_POWER, ModuleAccess::unitOf(dynamic_cast<ObjectModule *>(power)), power->getPowerName(), options);
	power->doSpecialPower(options);
}

void specialPowerAtObject(SpecialPowerModuleInterface *power, Object *target, UnsignedInt options)
{
	Act act(DID_POWER_AT_OBJECT, ModuleAccess::unitOf(dynamic_cast<ObjectModule *>(power)), power->getPowerName(), target, options);
	power->doSpecialPowerAtObject(target, options);
}

void specialPowerAtLocation(SpecialPowerModuleInterface *power, const Coord3D *target, Real angle, UnsignedInt options)
{
	Act act(DID_POWER_AT_LOCATION, ModuleAccess::unitOf(dynamic_cast<ObjectModule *>(power)), power->getPowerName(), target, angle, options);
	power->doSpecialPowerAtLocation(target, angle, options);
}

static SpecialPowerModuleInterface *getPower(Object *unit)
{
	SpecialPowerModuleInterface *power = unit->getSpecialPowerModule(TheSpecialPowerStore->findSpecialPowerTemplate(getText()));
	if (!power)
		stop("a special power is missing");
	return power;
}

static void playOrder()
{
	Object *unit = needObject();
	const AICommandType cmd = get<AICommandType>();
	AICommandParms parms(cmd, get<CommandSourceType>());
	parms.m_pos = get<Coord3D>();
	parms.m_obj = getObject();
	parms.m_otherObj = getObject();
	parms.m_team = getTeam();
	parms.m_waypoint = getWaypoint();
	const Int polygon = get<Int>();
	for (PolygonTrigger *area = polygon < 0 ? nullptr : PolygonTrigger::getFirstPolygonTrigger(); area; area = area->getNext())
		if (area->getID() == polygon)
			parms.m_polygon = area;
	parms.m_intValue = get<Int>();
	parms.m_commandButton = getButton();
	for (UnsignedShort left = get<UnsignedShort>(); left; --left)
		parms.m_coords.push_back(get<Coord3D>());
	if (!unit->getAI())
		stop("the unit takes no orders");
	unit->getAI()->giveAiCommand(&parms);
}

static void play(Deed deed)
{
	Coord3D place;
	switch (deed)
	{
	case DID_ORDER: playOrder(); break;
	case DID_QUEUE_UNIT: { Object *o = needObject(); const ThingTemplate *t = getThing(); const ProductionID id = get<ProductionID>();
		o->getProductionUpdateInterface()->queueCreateUnit(t, id); break; }
	case DID_UNIQUE_ID: needObject()->getProductionUpdateInterface()->requestUniqueUnitID(); break;
	case DID_CANCEL_UNIT: { Object *o = needObject(); o->getProductionUpdateInterface()->cancelUnitCreate(get<ProductionID>()); break; }
	case DID_QUEUE_UPGRADE: { Object *o = needObject(); o->getProductionUpdateInterface()->queueUpgrade(getUpgrade()); break; }
	case DID_BUILD: { Object *builder = getObject(); const ThingTemplate *what = getThing(); const Coord3D *at = getPlace(&place);
		const Real angle = get<Real>(); TheBuildAssistant->buildObjectNow(builder, what, at, angle, getPlayer()); break; }
	case DID_SELL: TheBuildAssistant->sellObject(needObject()); break;
	case DID_CANCEL_BUILDING: AIPlayer::cancelConstruction(needObject()); break;
	case DID_SCIENCE: { Player *p = getPlayer(); p->attemptToPurchaseScience(get<ScienceType>()); break; }
	case DID_POWER: { SpecialPowerModuleInterface *power = getPower(needObject()); power->doSpecialPower(get<UnsignedInt>()); break; }
	case DID_POWER_AT_OBJECT: { SpecialPowerModuleInterface *power = getPower(needObject()); Object *target = getObject();
		power->doSpecialPowerAtObject(target, get<UnsignedInt>()); break; }
	case DID_POWER_AT_LOCATION: { SpecialPowerModuleInterface *power = getPower(needObject()); const Coord3D *at = getPlace(&place);
		const Real angle = get<Real>(); power->doSpecialPowerAtLocation(at, angle, get<UnsignedInt>()); break; }
	case DID_RALLY_POINT: { Object *o = needObject(); const Coord3D at = get<Coord3D>(); o->getObjectExitInterface()->setRallyPoint(&at); break; }
	case DID_STATUS: { Object *o = needObject(); ObjectStatusMaskType mask; get(&mask, sizeof(mask)); o->setStatus(mask, get<Bool>()); break; }
	case DID_WEAPON_LOCK: { Object *o = needObject(); const WeaponSlotType slot = get<WeaponSlotType>(); o->setWeaponLock(slot, get<WeaponLockType>()); break; }
	case DID_WEAPON_FLAG: { Object *o = needObject(); o->setWeaponSetFlag(get<WeaponSetType>()); break; }
	case DID_CLEAR_WEAPON_FLAG: { Object *o = needObject(); o->clearWeaponSetFlag(get<WeaponSetType>()); break; }
	case DID_WANTING_STATE: { Object *o = needObject(); o->getAI()->getSupplyTruckAIInterface()->setForceWantingState(get<Bool>()); break; }
	case DID_CANCEL_TASK: { Object *o = needObject(); o->getAI()->getDozerAIInterface()->cancelTask(get<DozerTask>()); break; }
	case DID_JOIN_TEAM: needObject()->getAI()->joinTeam(); break;
	case DID_CREATE_TEAM: TheTeamFactory->createTeam(getText()); break;
	case DID_CREATE_INACTIVE_TEAM: TheTeamFactory->createInactiveTeam(getText()); break;
	case DID_ACTIVATE_TEAM: if (Team *t = getTeam()) t->setActive(); break;
	case DID_SET_TEAM: { Object *o = needObject(); o->setTeam(getTeam()); break; }
	case DID_DELETE_TEAM: if (Team *t = getTeam()) deleteInstance(t); break;
	case DID_MOVE_TEAM: { Team *from = getTeam(); Team *to = getTeam(); if (from) from->transferUnitsTo(to); break; }
	case DID_WITHDRAW: { Player *p = getPlayer(); p->getMoney()->withdraw(get<UnsignedInt>()); break; }
	case DID_DEPOSIT: { Player *p = getPlayer(); p->getMoney()->deposit(get<UnsignedInt>()); break; }
	case DID_TEAM_SCRIPT: { const Script *script = TheScriptEngine->findScriptByName(getText()); Team *t = getTeam();
		if (script) TheScriptEngine->friend_executeAction(script->getAction(), t); break; }
	case DID_BUTTON: { Object *o = needObject(); const CommandButton *b = getButton(); o->doCommandButton(b, get<CommandSourceType>()); break; }
	case DID_BUTTON_AT_OBJECT: { Object *o = needObject(); const CommandButton *b = getButton(); Object *target = getObject();
		o->doCommandButtonAtObject(b, target, get<CommandSourceType>()); break; }
	case DID_BUTTON_AT_POSITION: { Object *o = needObject(); const CommandButton *b = getButton(); const Coord3D *at = getPlace(&place);
		o->doCommandButtonAtPosition(b, at, get<CommandSourceType>()); break; }
	case DID_BUTTON_WAYPOINTS: { Object *o = needObject(); const CommandButton *b = getButton(); const Waypoint *way = getWaypoint();
		o->doCommandButtonUsingWaypoints(b, way, get<CommandSourceType>()); break; }
	case DID_BUILDER: { Object *o = needObject(); o->setBuilder(getObject()); break; }
	case DID_PLACE: { Object *o = needObject(); const Coord3D at = get<Coord3D>(); o->setPosition(&at); break; }
	case DID_REMOVE_START: { Object *o = needObject(); o->getControllingPlayer()->onStructureUndone(o);
		TheAI->pathfinder()->removeObjectFromPathfindMap(o); TheGameLogic->destroyObject(o); break; }
	case DID_GUARD_SUPPLY: { Team *t = getTeam(); const Coord3D at = get<Coord3D>(); AIGroupPtr group = TheAI->createGroup();
#if RETAIL_COMPATIBLE_AIGROUP
		t->getTeamAsAIGroup(group);
#else
		t->getTeamAsAIGroup(group.Peek());
#endif
		group->groupGuardPosition(&at, GUARDMODE_NORMAL, CMD_FROM_SCRIPT); break; }
	case DID_GIVE_UP: getPlayer()->killPlayer(); break;
	case DID_CLEAR_TEAM_FLAGS: TheScriptEngine->clearTeamFlags(); break;
	case DID_RECRUITABLE: { Object *o = needObject(); o->getAI()->setIsRecruitable(get<Bool>()); break; }
	case DID_NAME: TheScriptEngine->addObjectToCache(needObject()); break;
	case DID_LOOK_AT_WEAPON: { Object *o = needObject(); if (const Weapon *weapon = o->getWeaponInWeaponSlot(get<WeaponSlotType>())) weapon->getStatus(); break; }
	case DID_CHOOSE_STRATEGY:
	{
		static std::set<std::string> names;	// the computer player only points to it
		AIPlayer *computer = getPlayer()->getComputerController();
		const char *name = names.insert(getText().str()).first->c_str();
		if (computer)
			computer->showStrategy(name);
		break;
	}
	case DID_REMOVE_BEACON: TheGameLogic->destroyObject(needObject()); TheControlBar->markUIDirty(); break;
	case DID_RELEASE_WEAPON_LOCK: { Object *o = needObject(); o->releaseWeaponLock(get<WeaponLockType>()); break; }
	case DID_STEER_TO: { AIUpdateInterface *ai = needObject()->getAI(); const Coord3D to = get<Coord3D>(); const Bool reverses = get<Bool>();
		const Bool straight = get<Bool>(); ai->steerTo(to, reverses, straight, get<UnsignedInt>()); break; }
	case DID_STEER_STOP: { AIUpdateInterface *ai = needObject()->getAI(); ai->steerStop(get<UnsignedInt>()); break; }
	case DID_STEER_TO_REPAIRS: { AIUpdateInterface *ai = needObject()->getAI(); Object *depot = needObject(); ai->steerToRepairs(depot, get<UnsignedInt>()); break; }
	case DID_KEEP_FOR_PLAYER_ORDERS: { Object *o = needObject(); o->getAI()->keepForPlayerOrders(get<UnsignedInt>()); break; }
	case DID_AIM_TURRET: { AIUpdateInterface *ai = needObject()->getAI(); const WhichTurretType turret = get<WhichTurretType>();
		ai->setTurretTargetObject(turret, needObject()); break; }
	case DID_UPDATE_UPGRADES: needObject()->updateUpgradeModules(); break;
	case DID_OVERCHARGE: { Object *o = needObject(); const Bool on = get<Bool>();
		for (BehaviorModule **module = o->getBehaviorModules(); *module; ++module)
			if (OverchargeBehaviorInterface *overcharge = (*module)->getOverchargeBehaviorInterface())
			{
				overcharge->enable(on);
				break;
			}
		break; }
	case DID_SEARCH: TheAI->pathfinder()->setCellsAllocated(get<Int>()); break;
	case DID_DRAW: GameLogicRandomValue(0, 1); break;
	default: stop("unknown deed");
	}
}

static void playThought(Thought thought)
{
	Deed next = THOUGHT;
	if (!s_same && (next = get<Deed>()) == SAME_AGAIN)
		s_same = get<UnsignedInt>();
	s_wasSame = s_same != 0;
	if (s_wasSame)
	{
		--s_same;
		return;
	}
	if (next != THOUGHT)
		stop("the game asks more than in the recording");
	if (get<Thought>() != thought)
		stop("the game asks something else than in the recording");
	for (;;)
	{
		const Deed deed = get<Deed>();
		if (s_same)
			stop("the game asks less than in the recording");
		if (deed == THOUGHT_END)
		{
			s_wasSame = FALSE;	// a deed can lead to another thought
			return;
		}
		s_thought = thought;
		s_lastDeed = deed;
		play(deed);
		if (s_mode != PLAY)
			return;	// given up in a thought that this deed led to
	}
}

Bool beginThought(Thought thought)
{
	if (s_mode == RECORD)
	{
		s_thought = thought;
		s_pending = TRUE;
		s_thinking = TRUE;
		beginPart();
		return TRUE;
	}
	try
	{
		playThought(thought);
	}
	catch (const std::runtime_error &problem)
	{
		giveUp(problem.what());
	}
	return s_mode != PLAY;
}

void endThought(Thought thought, const void *answer, size_t size)
{
	if (s_mode != RECORD)
		return;
	endPart();
	s_thinking = FALSE;
	const UnsignedByte *bytes = static_cast<const UnsignedByte *>(answer);
	std::vector<UnsignedByte> &last = s_answers[thought];
	if (s_pending && last.size() == size && (!size || !memcmp(last.data(), bytes, size)))
	{
		s_pending = FALSE;
		++s_same;
		return;
	}
	s_thought = thought;
	writePending();
	put(THOUGHT_END);
	put(bytes, size);
	last.assign(bytes, bytes + size);
}

Bool getAnswer(Thought thought, void *answer, size_t size)
{
	std::vector<UnsignedByte> &last = s_answers[thought];
	try
	{
		if (!s_wasSame)
		{
			last.resize(size);
			get(last.data(), size);
		}
		if (last.size() != size)
			stop("an answer is missing");
	}
	catch (const std::runtime_error &problem)
	{
		giveUp(problem.what());
		return FALSE;
	}
	memcpy(answer, last.data(), size);
	return TRUE;
}

}
