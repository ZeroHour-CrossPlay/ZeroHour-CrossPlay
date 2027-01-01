// @feature TigerWare 30/12/2026 Replays contain what the computer players did, so a later version can play them back
// although its computer players think differently.
#pragma once

#include <type_traits>
#include <vector>

#include "Common/AsciiString.h"
#include "Lib/BaseType.h"

class AICommandInterface;
class Object;
class Player;
class ScriptAction;
class SpecialPowerModuleInterface;
class Team;
class ThingTemplate;
class UpgradeTemplate;
class CommandButton;
class Waypoint;
class Weapon;
struct AICommandParms;

// think() wraps every question and call to a computer player, Act marks each change it makes to the match. Playing back,
// the recorded acts run and the recorded answer is returned, without the computer player.
// A new way for a computer player to change the match needs a Deed. To find one that is missing, record a match with
// -addComputerCommands and GX_AI_STRICT=1 (or a later frame): it names what changed without one.
// Replays store these numbers: add new thoughts and deeds at the end.
namespace AIRecord
{
	// The game asks a computer player something or lets it think.
	enum Thought : UnsignedByte
	{
		THINK_START, THINK_UPDATE, THINK_UNIT_PRODUCED, THINK_STRUCTURE_PRODUCED, THINK_REPAIR, THINK_TEAM_DELAY, THINK_GUARD_SUPPLY,
		THINK_TEAM_DESTROYED, THINK_SKILLSET, THINK_BUILD_TEAM, THINK_BUILD_DEFENSE, THINK_BUILD_DEFENSE_STRUCTURE, THINK_BUILD_BUILDING,
		THINK_BUILD_SUPPLIES, THINK_BUILD_NEAREST, THINK_BUILD_UPGRADE, THINK_RECRUIT, THINK_BRIDGES, THINK_SUPERWEAPON, THINK_ENEMY,
		THINK_BASE_CENTER, THINK_SUPPLY_SAFE, THINK_SUPPLY_ATTACKED, THINK_SUPPLY_ALLY, THINK_BUILD_ZONE, THINK_LEAVES_OIL,
		THINK_PULLED_BACK, THINK_END_PULL_BACK, THINK_BUSTER_SURVIVORS, THINK_BUSTER_IMPACT, THINK_BUILDING_HIT, THINK_ENEMY_KILLED,
		THINK_WING_POCKET, THINK_IDLE_FACTORY, THINK_SENTRY_DRONE, THINK_HOLDS_FIRE, THINK_GARRISON, THINK_SATELLITE, THINK_SNEAK_ATTACK,
		THINK_REFUSES_ATTACK, THINK_INVISIBLE_ATTACK, THINK_WAY_HOME
	};

	// A computer player changes the game.
	enum Deed : UnsignedByte
	{
		DID_ORDER = 1, DID_QUEUE_UNIT, DID_QUEUE_UPGRADE, DID_BUILD, DID_SELL, DID_SCIENCE, DID_POWER_AT_OBJECT, DID_POWER_AT_LOCATION,
		DID_RALLY_POINT, DID_STATUS, DID_WEAPON_LOCK, DID_WEAPON_FLAG, DID_CLEAR_WEAPON_FLAG, DID_WANTING_STATE, DID_CANCEL_TASK,
		DID_JOIN_TEAM, DID_CREATE_TEAM, DID_CREATE_INACTIVE_TEAM, DID_ACTIVATE_TEAM, DID_SET_TEAM, DID_DELETE_TEAM, DID_MOVE_TEAM,
		DID_WITHDRAW, DID_DEPOSIT, DID_TEAM_SCRIPT, DID_BUTTON, DID_BUTTON_AT_OBJECT, DID_BUTTON_AT_POSITION, DID_BUTTON_WAYPOINTS,
		DID_BUILDER, DID_PLACE, DID_REMOVE_START, DID_GUARD_SUPPLY, DID_DRAW, DID_UNIQUE_ID, DID_CANCEL_UNIT, DID_POWER, DID_SEARCH,
		DID_GIVE_UP, DID_CLEAR_TEAM_FLAGS, DID_RECRUITABLE, DID_NAME, DID_OVERCHARGE, DID_UPDATE_UPGRADES, DID_LOOK_AT_WEAPON,
		DID_CHOOSE_STRATEGY, DID_REMOVE_BEACON, DID_RELEASE_WEAPON_LOCK, DID_STEER_TO, DID_STEER_STOP, DID_STEER_TO_REPAIRS, DID_AIM_TURRET,
		DID_KEEP_FOR_PLAYER_ORDERS, DID_CANCEL_BUILDING,
		THOUGHT = 200, THOUGHT_END, SAME_AGAIN
	};

	enum Mode { OFF, RECORD, PLAY };
	extern Mode s_mode;
	extern Bool s_thinking;

	void beginRecording();
	void beginPlayback(std::vector<UnsignedByte> &&commands);
	void end();
	size_t waitingBytes();	///< recorded and not taken yet
	std::vector<UnsignedByte> takeRecorded();	///< not while a computer player thinks

	void put(const void *data, size_t size);
	void put(const Object *object);
	void put(const Team *team);
	void put(const Player *player);
	void put(const ThingTemplate *thing);
	void put(const UpgradeTemplate *upgrade);
	void put(const CommandButton *button);
	void put(const Waypoint *waypoint);
	void put(const Coord3D *at);
	void put(const AsciiString &text);
	template <class T, std::enable_if_t<!std::is_pointer_v<T>, int> = 0>
	void put(const T &value) { static_assert(std::is_trivially_copyable_v<T>); put(&value, sizeof(value)); }
	void get(void *data, size_t size);
	template <class T> T get() { T value; get(&value, sizeof(value)); return value; }

	// Changes the game: during playback, and in what follows from it, the game itself runs.
	class Act
	{
	public:
		template <class... Args>
		explicit Act(Deed deed, const Args &... args)
		{
			if (!s_thinking || s_mode != RECORD)
				return;
			start(deed);
			(put(args), ...);
		}
		~Act() { if (m_active) finish(); }
		Act(const Act &) = delete;
		Act &operator=(const Act &) = delete;
	protected:
		Bool m_active = FALSE;
	private:
		void start(Deed deed);
		void finish();
	};

	void lookAtWeapon(const Weapon *weapon);	///< the look changes what the weapon has stored

	class Order : private Act
	{
	public:
		Order(AICommandInterface *unit, const AICommandParms *parms);
	};

	Bool beginThought(Thought thought);	///< FALSE if the recorded acts ran instead
	void endThought(Thought thought, const void *answer = nullptr, size_t size = 0);
	Bool getAnswer(Thought thought, void *answer, size_t size);	///< FALSE if the recording doesn't fit

	// Lets the computer player think, or runs what it did in the recording and returns its answer.
	template <class F>
	auto think(Thought thought, F f) -> decltype(f())
	{
		using Answer = decltype(f());
		if (s_mode == OFF || s_thinking)
			return f();
		const Bool live = beginThought(thought);
		if constexpr (std::is_void_v<Answer>)
		{
			if (!live)
				return;
			f();
			endThought(thought);
		}
		else
		{
			static_assert(std::is_trivially_copyable_v<Answer> && !std::is_pointer_v<Answer>);
			Answer answer = {};
			if (!live && getAnswer(thought, &answer, sizeof(answer)))
				return answer;
			answer = f();
			endThought(thought, &answer, sizeof(answer));
			return answer;
		}
	}

	template <class F>
	Bool thinkOfPlace(Thought thought, Coord3D *place, F f)
	{
		struct Found { Coord3D place; Int found; };
		const Found found = think(thought, [&]
		{
			const Bool is = f();
			return Found{ *place, Int(is) };
		});
		*place = found.place;
		return found.found != 0;
	}

	void specialPower(SpecialPowerModuleInterface *power, UnsignedInt options);
	void specialPowerAtObject(SpecialPowerModuleInterface *power, Object *target, UnsignedInt options);
	void specialPowerAtLocation(SpecialPowerModuleInterface *power, const Coord3D *target, Real angle, UnsignedInt options);
}
