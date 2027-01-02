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

// AIPlayer.h
// Computerized opponent
// Author: Michael S. Booth, January 2002

#pragma once

#include "Common/GameMemory.h"
#include "GameLogic/AILostAttacks.h"
#include "GameLogic/AIDoomedBuilding.h"
#include "GameLogic/AILostBuilders.h"
#include "GameLogic/AIMoneyMode.h"
#include "GameLogic/AIInfluenceMap.h"
#include "Common/Snapshot.h"

enum { INVALID_SKILLSET_SELECTION = -1 };

#include <map>

struct AICommandParms;
struct NearbyEnemy;
class BuildListInfo;
class SpecialPowerModuleInterface;
class ThingTemplate;
class UpgradeTemplate;
namespace MaverickAI { struct TacticsScan; }

/**
 * When a team is selected for training, a list of these
 * "work orders" are created, one for each member of the team.
 * This pairs team members with production buildings to keep
 * track of who is building what, and allows us to track if
 * a building was destroyed while in the process of training a unit.
 */
class WorkOrder : public MemoryPoolObject,
									public Snapshot
{

	MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE( WorkOrder, "WorkOrder" )

public:

	WorkOrder():m_thing(nullptr), m_factoryID(INVALID_ID), m_isResourceGatherer(false), m_isScout(false), m_numCompleted(0), m_numRequired(1), m_next(nullptr) {};

	Bool isWaitingToBuild();		///< return true if nothing is yet building this unit
	void validateFactory( Player *thisPlayer );			///< verify factoryID still refers to an active object

public:

	const ThingTemplate *m_thing;			///< thing to build
	ObjectID m_factoryID;							///< ID of object that is building this, or zero if no-one is
	WorkOrder *m_next;
	Int			m_numCompleted;					  ///< Number built.
	Int			m_numRequired;					  ///< Number needed.
	Bool		m_required;								///< True if part of minimum requirement.
	Bool		m_isResourceGatherer;			///< True if resource gatherer.
	Bool		m_isScout;								///< True if unit is queued for scouting.

protected:

	// snapshot methods
	virtual void crc( Xfer *xfer ) override;
	virtual void xfer( Xfer *xfer ) override;
	virtual void loadPostProcess() override;

};

inline Bool WorkOrder::isWaitingToBuild()
{
	if (m_factoryID!=INVALID_ID)
		return false;
	if (m_numCompleted >= m_numRequired)
		return false;
	return true;
}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------
class TeamInQueue : public MemoryPoolObject,
										public Snapshot
{

	MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE( TeamInQueue, "TeamInQueue"  )

private:

	MAKE_DLINK(TeamInQueue, TeamBuildQueue)				///< the instances of our prototype
	MAKE_DLINK(TeamInQueue, TeamReadyQueue)				///< the instances of our prototype

protected:

	// snapshot methods
	virtual void crc( Xfer *xfer ) override;
	virtual void xfer( Xfer *xfer ) override;
	virtual void loadPostProcess() override;

public:

	TeamInQueue() :
		m_workOrders(nullptr),
		m_team(nullptr),
		m_nextTeamInQueue(nullptr),
		m_sentToStartLocation(false),
		m_reinforcement(false),
		m_stopQueueing(false),
		m_reinforcementID(INVALID_ID),
		m_frameStarted(0),
		m_priorityBuild(FALSE)
	{
	}

	Bool isAllBuilt();				///< Returns true if the team is finished building.
	Bool isBuildTimeExpired();///< Returns true if the team has run out of build time.
	Bool isMinimumBuilt();		///< Returns true if the team has started building at least the minimum number of units.
	Bool includesADozer();		///< Returns true if the team includes a dozer unit.
	Bool areBuildsComplete();	///< Returns true if all units in factories have finished building.
	void disband();						///< Disbands the team (moves units into the default team).
	void stopQueueing() {m_stopQueueing=true;} ///< Stops building new units, just finishes current.

public:

	WorkOrder *m_workOrders;				///< list of work orders
	Bool m_priorityBuild;						///< True if the team is specifically requested.
	Team *m_team;										///< the team that units built by the m_workOrders go into
	TeamInQueue *m_nextTeamInQueue; ///< next
	Int	m_frameStarted;							///< Frame we started building.
	Bool m_sentToStartLocation;			///< Has it been sent to it's start location?
	Bool m_stopQueueing;						///< True if we are to quit queueing units (usually because we ran out of build time.)
	Bool m_reinforcement;						///< True if it is a unit to reinforce an existing team.
	ObjectID m_reinforcementID;			///< True if it is a unit to reinforce an existing team.

};


/**
 * The computer-controlled opponent.
 */
class AIPlayer : public MemoryPoolObject,
								 public Snapshot
{
	MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE( AIPlayer, "AIPlayer"  )

public:

	AIPlayer( Player *p );							///< constructor

	virtual Bool computeSuperweaponTarget(const SpecialPowerTemplate *power, Coord3D *pos, Int playerNdx, Real weaponRadius); ///< Calculates best pos for weapon given radius.

public: // AIPlayer interface, may be overridden by AISkirmishPlayer.  jba.

	virtual void update();											///< simulates the behavior of a player
	void think();	///< update(), or what it did in the replay
	Bool isThinking() const { return m_thinking; }	///< orders given now come from the computer player

	virtual void newMap();											///< New map loaded call.

	/// Invoked when a unit I am training comes into existence
	virtual void onUnitProduced( Object *factory, Object *unit );

	/// Invoked when a structure I am building comes into existence
	virtual void onStructureProduced( Object *factory, Object *structure );

	virtual void buildSpecificAITeam(TeamPrototype *teamProto, Bool priorityBuild); ///< Builds this team immediately.

	virtual void buildAIBaseDefense(Bool flank); ///< Builds base defense on front or flank of base.

	virtual void buildAIBaseDefenseStructure(const AsciiString &thingName, Bool flank); ///< Builds base defense on front or flank of base.

	virtual void buildSpecificAIBuilding(const AsciiString &thingName); ///< Builds this building as soon as possible.


	virtual void recruitSpecificAITeam(TeamPrototype *teamProto, Real recruitRadius); ///< Builds this team immediately.

	virtual Bool isSkirmishAI() {return false;}
	virtual Player *getAiEnemy() {return nullptr;}	///< Solo AI attacks based on scripting.  Only skirmish auto-acquires an enemy at this point.  jba.
	virtual Bool checkBridges(Object *unit, Waypoint *way) {return false;}
	virtual void repairStructure(ObjectID structure);

	virtual void selectSkillset(Int skillset);

public:
	Bool getBaseCenter(Coord3D *pos) const {*pos = m_baseCenter; return m_baseCenterSet;}
	/// Difficulty level for this player.
	GameDifficulty getAIDifficulty() const;
	void setAIDifficulty(GameDifficulty difficulty) {m_difficulty = difficulty;}
	const char *getStrategy() const { return m_strategy; }
	void showStrategy(const char *strategy) { m_strategy = strategy; }	///< of the replay
	Bool holdsSneakAttack() const { return m_sneakLoading; }
	Bool reservesSatellite(UnsignedInt frame) const { return (isWingPocket() || raptorWing()) && (frame < m_wingReserveUntil || frame < m_wingScanUntil); }
	Bool isWingPocket() const { return m_wingRole == WingPocket; }
	Bool turnOnWayHome(const Object *jet, const Coord3D &home, Coord3D *turn) const;
	// A pocket Air Force with money its Raptor wing cannot use also builds ground units.
	Bool pocketHasSurplus() const;
	// A Sentry Drone beyond the stealth detectors the AI wants, also when a skirmish script orders it.
	Bool spareSentryDrone(const ThingTemplate *unit) const;
	// AI_RULES_OPENING_SUPPLIES applies: a Maverick AI, the Rush AI too from AI_RULES_RUSH_SECOND_SUPPLY.
	Bool opensWithNearPile() const;
	Bool dockForRepairs(Object *unit) const;
	void pullBack(Object *unit, const Coord3D &to);
	std::map<ObjectID, Coord3D> m_pulledBack;	///< where to, until their next command
	Bool workerCapReached(const ThingTemplate *worker) const;	///< opening worker limit (AI_RULES_WORKER_CAP)
	Bool teamBreaksWorkerCap(const TeamPrototype *proto) const;
	Bool holdForFirstFactory(const ThingTemplate *plan) const;	///< opening order with capped builders (AI_RULES_WORKER_CAP)
	// A skirmish script's garrison team may take this building (AI_RULES_GARRISON_HOPS).
	Bool scriptGarrisonAllowed(const Object *leader, const Object *building) const;
	Bool raptorWing() const { return m_wingRole == WingRaptors; }
	Bool isRushAI() const { return m_isRushAI; }
	const AILostAttacks &lostAttacks() const { return m_lostAttacks; }
	void setRushAI(Bool isRush) { m_isRushAI = isRush; }
	// GeneralsX @feature ClaudeCode 22/12/2026 Off for an AI set up in the lobby to play without cheats.
	Bool hasAICheats() const { return m_aiCheats; }
	Real attackThreat(const Object *target) const;	///< defences and remembered enemy army a wave on it must beat
	Real groundForce() const;	///< our ground army by cost and health
	Real readyForce(const Coord3D &target) const;	///< what would fight there: idle healthy units, and those near it
	void setAICheats(Bool aiCheats) { m_aiCheats = aiCheats; }
	void noteBunkerBusterImpact(ObjectID target, ObjectID launcher);
	void followBunkerBusterSurvivors(ObjectID target, ObjectID launcher, const ObjectID *survivors, Int count);
	Bool isMaverickAI() const { return m_isMaverickAI; }
	void setMaverickAI(Bool isMaverick) { m_isMaverickAI = isMaverick; }
	void buildBySupplies(Int minimumCash, const AsciiString &thingName, Bool ownBaseOnly = FALSE ); ///< Builds a building by supplies.
	void buildSpecificBuildingNearestTeam( const AsciiString &thingName, const Team *team );
	Bool buildUpgrade(const AsciiString &upgrade ); ///< Builds an upgrade.
	// GeneralsX @feature ClaudeCode 24/12/2026 The AI picks its own upgrades (AIPlayerUpgrades.cpp) instead of the scripts.
	Bool plansOwnUpgrades() const;
	/// A team is about to be destroyed.
	void aiPreTeamDestroy( const Team *team );
	/// Is the nearest supply source safe?
 	Bool isSupplySourceSafe( Int minSupplies );
	/// Is a supply source attacked?
	Bool isSupplySourceAttacked();
	/// Does an ally use this supply source, or is it in the base of an ally who can still build there?
	Bool isSupplySourceOfAlly( const Object *supplySource ) const;
	/// Is this place clearly closer to an enemy than to our team?
	Bool isCloserToEnemy( const Coord3D *pos ) const;
	Bool isOnBaseLevel( const Coord3D *pos ) const; ///< Bases can be on a plateau or in a valley.
	Bool isInOwnBase( const Coord3D *pos ) const;
	Bool hasPlannedSupplyCenter() const;
	/// Is there no supply center left with supplies to collect?
	Bool isOutOfSupplies() const;
	/// Without income, the next supply center comes before new units.
	Bool isSavingForSupplyCenter();

	Bool deferBaseDefense(const ThingTemplate *plan) const;
	Bool enoughWingAA(const ThingTemplate *unit) const;
	Bool preferGattling(const ThingTemplate *unit) const;
	Bool wingGuardAssigned(ObjectID id) const;
	Bool holdsDemoRaidFire(ObjectID id) const;
	Bool hasRadarVanOrOrder(const ThingTemplate *unit) const;
	Bool wingDefenseSite(const Coord3D &pos) const;
	Bool isLocationSafe( const Coord3D *pos, const ThingTemplate *tthing);

	/// Have the team guard a supply center.
	void guardSupplyCenter( Team *team, Int minSupplies );

	void setTeamDelaySeconds(Int delay) {m_teamSeconds = delay;}

	/// Calculates the closest construction zone location based on a template.
	Bool calcClosestConstructionZoneLocation( const ThingTemplate *constructTemplate, Coord3D *location );

protected:

	// snapshot methods
	virtual void crc( Xfer *xfer ) override;
	virtual void xfer( Xfer *xfer ) override;
	virtual void loadPostProcess() override;

	virtual void doBaseBuilding();
	virtual void checkReadyTeams();
	virtual void checkQueuedTeams();
	virtual void doTeamBuilding();
	virtual void doUpgradesAndSkills();
	virtual Object *findDozer(const Coord3D *pos);
	virtual void queueDozer();
	virtual Bool selectTeamToBuild();			///< determine the next team to build
	virtual Bool selectTeamToReinforce( Int minPriority );			///< determine the next team to reinforce
	virtual Bool startTraining( WorkOrder *order, Bool busyOK, AsciiString teamName);	///< find a production building that can handle the order, and start building
	virtual Bool isAGoodIdeaToBuildTeam( TeamPrototype *proto );		///< return true if team should be built
	virtual void processBaseBuilding();		///< do base-building behaviors
	virtual void processTeamBuilding();		///< do team-building behaviors
 	static Int getPlayerSuperweaponValue( Coord3D *center, Int playerNdx, Real radius, Bool includeMilitaryUnits = TRUE, Bool maverickFogFilter = FALSE, Int observerNdx = -1 );
// End of aiplayer interface.

protected:

	MAKE_DLINK_HEAD(TeamInQueue, TeamBuildQueue);		///< List of teams being build
	MAKE_DLINK_HEAD(TeamInQueue, TeamReadyQueue);		///< List of teams built, waiting to reach rally point.

protected:
	Bool isPossibleToBuildTeam( TeamPrototype *proto, Bool requireIdleFactory, Bool &needMoney );		///< return true if team can be considered for building
	Object *buildStructureNow(const ThingTemplate *bldgPlan, BuildListInfo *info );		///< Build a base buiding.
	Object *buildStructureWithDozer(const ThingTemplate *bldgPlan, BuildListInfo *info );		///< Build a base buiding.
	void shelterSuperweapon(const ThingTemplate *plan, BuildListInfo *info);	///< Move a superweapon's spot behind the base.
	void clearTeamsInQueue();			///< Delete all teams in the build queue.
	void computeCenterAndRadiusOfBase(Coord3D *center, Real *radius);
	Object *findFactory(const ThingTemplate *thing, Bool busyOK); ///< Find a factory to build a unit.  If force is true, may return a busy factory.
	Object *findMaverickUnitFactory(const ThingTemplate *thing);
	const ThingTemplate *cheapestCapturerTemplate(Bool evenIfBusy = FALSE);
	Bool queueMaverickDefaultTeamUnit(const ThingTemplate *tmpl, Bool isScout = TRUE, Int count = 1, Bool extendRaidBatch = FALSE);
	void queueUnits();						///< Check the team build list, & queue up units at any idle factories.
	void checkForSupplyCenter( BuildListInfo *info, Object *bldg);
 	void queueSupplyTruck();
	void updateBridgeRepair();
	Bool dozerInQueue();
	Object *findSupplyCenter(Int minSupplies, Bool ownBaseOnly = FALSE, const Object *skip = nullptr);
	void queueNextSupplyCenter();
	static void getPlayerStructureBounds(Region2D *bounds, Int playerNdx, Bool conservative = FALSE );
	void doScouting();
	void updateStartIntel();
	void countStartIntel( Int *enemies, Int *occupied, Int *unchecked ) const;
	Bool nextScoutTarget( Int slot, const Coord3D *from, Coord3D *pos );
	Object *findScout();
	Bool scoutInQueue();
	void queueScout();
	const ThingTemplate *cheapestScoutTemplate();
	void doAdaptiveEconomy();
	void trainCounters(UnsignedInt held = 0);
	void doRushOpening();
	void updateWing();
	void prepareSneakAttack();
	void reinforceThroughTunnels();
	Bool digTunnelNear(Object *worker, const ThingTemplate *tunnel, const Coord3D &center, Real nearest = 60.0f, Real farthest = 240.0f);
	const ThingTemplate *tunnelTemplateOf(const Object *worker) const;
	void digAllyTunnels();
	void doHitAndRun();
	void doCombatTransports();
	// @feature TigerWare 31/12/2026 Orders a player could give, see AI_RULES_HUMVEES_PLAYER_ORDERS.
	struct TransportOrder { Object *vehicle; Coord3D way; Bool moves; Object *target; Object *depot; Int clicks; };
	void giveTransportOrders();
	std::vector<TransportOrder> m_transportOrders;	///< not saved: wanted now, most urgent first
	void orderTransport(Object *vehicle, const Coord3D *to, Object *target, UnsignedInt until);
	void orderTransportRepairs(Object *vehicle, Object *depot, UnsignedInt until);
	std::map<ObjectID, UnsignedInt> m_transportOrdered;	///< not saved: when each was given its last order
	Int m_transportOrdersLeft = 0;	///< not saved
	void steerCombatTransport(Object *transport, const std::vector<NearbyEnemy> &seenEnemies, const std::vector<Object *> &ambulances, UnsignedInt until);
	Object *repairDepotNear(const Object *vehicle, Real distance) const;
	void steerAmbulances(const std::vector<Object *> &transports, const std::vector<Object *> &ambulances, const std::vector<NearbyEnemy> &enemies, UnsignedInt until);
	void trainAmbulance(size_t transports, size_t ambulances);
	void doScudTunnels();
	void digScudTunnel();
	void walkScudWorker();
	Bool teamHoldsGround(const Coord3D &pos) const;
	void doLotusMissions();
	void doForeignTech();
	void trainHijacker();
	Bool soleEnemyHasDozers() const;
	Bool hijackerLurkSpot(Coord3D *spot) const;
	Bool facesDozerArmy() const;	///< AI_RULES_EARLY_DOZER_HIJACK
	Bool nearestDozerEnemyStart(Coord3D *base) const;	///< USA and China start with vehicle Dozers
	Bool dozerPileSpot(Coord3D *spot) const;	///< where the early Hijacker waits
	Bool stealthDozerRaid() const;	///< AI_RULES_STEALTH_HIJACKERS: the early unseen Hijacker goes into the enemy base
	Bool dozerSearchSpot(const Object *thief, Coord3D *spot);	///< AI_RULES_STEALTH_HIJACKERS: where it looks for a Dozer next
	Bool hijackerWouldBeShotAt(const Object *thief, const Coord3D &at) const;	///< AI_RULES_STEALTH_HIJACKERS: it would be shot there
	struct SearchedSpot { Coord3D pos; UnsignedInt frame; };
	std::vector<SearchedSpot> m_searchedSpots;	///< not saved: spots the raid looked at for Dozers
	Bool hijackerAmbushSpot(Coord3D *spot) const;
	Bool openGround(const Coord3D &at) const;
	Bool ownGround(const Coord3D &at) const;
	Bool hijackerEscortSpot(const Object *thief, Coord3D *spot) const;
	Real threatAlong(const Coord3D &from, const Coord3D &to, Bool detectors) const;
	Bool detourWaypoint(const Object *unit, const Coord3D &to, Bool detectors, Coord3D *way) const;
	Bool fallbackPoint(const Object *unit, const Coord3D &home, Coord3D *out) const;
	void routeMove(Object *unit, const Coord3D &to);
	Bool detectorNear(const Coord3D &at, Real radius) const;
	Bool sneakTo(Object *unit, const Coord3D &to);
	void fixUnreachableGoals();
	Bool unwantedUnit(const ThingTemplate *unit) const;
	Bool overArmyMix(const ThingTemplate *unit, const char **instead = nullptr) const;
	void stalkPrize(Object *kell);
	static Bool movesUnseen(const Object *unit);
	void doBattlePlans();
	void doBattleBuses(Bool focused = FALSE);
	Bool runFocusedScenario();
	void doTechnicalRaids();
	Bool useWalkingHijack() const;
	Bool doOpeningHijack(Object *thief);
	Bool safeSneakPath(const Object *unit, const Coord3D &from, const Coord3D &to) const;
	void doTechnicalSafety();
	Bool reservedTechnicalSafety(ObjectID id) const;
	Bool reservedDemoRaidUnit(ObjectID id) const;
	void doSalvage();
	void fetchCrates();
	void unloadDoomedTransports();
	void handleGarrisons();
	void holdFlashBangs();
	Object *demolitionTarget(const Coord3D &from) const;
public:
	enum Opening { OPENING_NORMAL, OPENING_HIJACK_RUSH, OPENING_ROCKET_RUSH, OPENING_DEMOLITION_RUSH };
protected:
	Opening gameOpening() const;
	Bool raidDropPoint(Opening opening, const Coord3D &from, Coord3D *drop, Bool *prey, Bool *searching) const;
	Bool loadsOwnBus(const Object *unit) const;
	void manEmptyVehicles();
	const ThingTemplate *buildableUnit(const char *namePart, Int *queued, Bool *offered = nullptr) const;
	Bool isForeign(const ThingTemplate *tmpl) const;
	void fireSneakAttack(SpecialPowerModuleInterface *power);
	Int armedValueNear(const Coord3D &pos, Real range, Bool own) const;
	Bool sneakFrontHolds(const Object *front) const;
	void raidFromTunnel(const Object *front, const ThingTemplate *tunnelType);
	Bool playsOil() const;
	Bool isOnOwnSide(const Coord3D &pos) const;
public:
	Bool isTeammatesOil(const Object *derrick) const;
protected:
	Bool isHomeOil(const Object *derrick) const;
	Bool sendsCapturersForOil() const;
	Bool isOilCapturerType(const ThingTemplate *unit) const;	///< the kind trained for the derricks
	Bool isTakingOil(const Object *unit) const;
	Int oilCapturersMissing() const;
	Bool researchWaitsForOilCapturers() const;
	UnsignedInt oilOpeningEnd() const;
	Bool wantsOilBarracks() const;
	Bool opensWithBarracks() const;	///< Rush AI: the Barracks before the War Factory (AI_RULES_RUSH_BARRACKS_FIRST)
	Bool factoryComesNext() const;	///< and that War Factory is still to be put down
	Bool secondSupplyWaits() const;	///< for that War Factory, where the base has one supply
	void surveyHomeResources() const;
	void captureOil();
	Bool isOilCapturer(ObjectID id) const;
	void digOilTunnels();
	static constexpr Int maxOilCapturers = 4;
	ObjectID m_oilCapturers[maxOilCapturers] = {};
	UnsignedInt m_oilRecruited = 0;
	Bool m_oilCapturersFirst = FALSE;	///< not saved: the Barracks takes no other infantry yet (AI_RULES_REBELS_FOR_OIL)
	Bool m_oilLeftToTake = FALSE;	///< not saved: a derrick on our side is still to be taken
	const ThingTemplate *m_oilCapturerType = nullptr;	///< the cheapest infantry that captures (AI_RULES_OIL_EVERY_ARMY)
	Bool m_homeOilLeftToTake = FALSE;	///< not saved: one of them at our base
	UnsignedInt m_oilBarracksAt = 0;	///< not saved: when our first Barracks stood (AI_RULES_OIL_EVERY_ARMY)
	Bool m_queuesOilCapturersTogether = FALSE;	///< not saved: both Rebels go into the queue at once
	Int m_captureResearchHold = 0;	///< not saved: price of the capture research, kept until it is ordered (AI_RULES_REBELS_FOR_OIL)
	Coord3D m_sneakFront{};
	UnsignedInt m_sneakWave = 0;
	UnsignedInt m_tunnelUseSeen = 0;
	Bool findMassStrikeTarget(Coord3D *retPos, Real weaponRadius, const SpecialPowerTemplate *power);
	ObjectID m_sneakExit = INVALID_ID;
	UnsignedInt m_sneakOrders = 0;
	UnsignedInt m_sneakLoadStart = 0;
	Bool m_sneakLoading = FALSE;
	Bool m_sneakWorkerDug = FALSE;
	void assignWing();
	void assignRaptorWing();
	Bool shieldedStart() const;
	void wingSorties();
	Bool wingEmergency();
	void wingChinookScreen();
	void wingTargetSortie(Object **flight, Int ready, Object *bomber, Int fighters, Object **aa, Int guns,
	                      const ObjectID *groundTargets, Int engaged, const ObjectID *missions, Int missionCount,
	                      Bool watching);
	void followTunnelStrike();
	Bool followStagedTunnelStrike();
	Coord3D wingRallyPoint() const;
	Coord3D chooseWingRally(const Coord3D &target, Object **aa, Int guns, Bool routes) const;
	Coord3D wingEntrance() const;
	Real wingNearestEnemy() const;
	void rememberGun(const Object *gun, UnsignedInt now);
	void wingFlank();
	void wingSupply();
	enum WingRole { WingPending, WingPocket, WingFlank, WingNone, WingRaptors };
	WingRole m_wingRole = WingPending;
	ObjectID m_wingBomber = INVALID_ID;
	ObjectID m_wingScanTarget = INVALID_ID;
	Coord3D m_wingScanPos{};
	UnsignedInt m_wingScanUntil = 0;
	UnsignedInt m_wingReserveUntil = 0;
	// Briefly remember an observed open runway and the focus of an allied attack.
	ObjectID m_openRunway = INVALID_ID;
	UnsignedInt m_runwaySeen = 0;
	UnsignedInt m_lastRaid = 0;
	ObjectID m_wingPartner = INVALID_ID;
	ObjectID m_wingTarget = INVALID_ID;
	UnsignedInt m_wingLaunch = 0;
	Coord3D m_wingPocket{};
	Coord3D m_wingOil{};
	UnsignedInt m_wingNext = 0;
	ObjectID m_wingTunnel = INVALID_ID;
	UnsignedInt m_wingImpact = 0;
	Coord3D m_wingRally{};
	UnsignedInt m_wingRallyUntil = 0;
	Coord3D m_busterStage{};
	UnsignedInt m_busterLaunch = 0;
	ObjectID m_busterReserveJet = INVALID_ID;
	ObjectID m_busterReserveTarget = INVALID_ID;
	ObjectID m_busterReserveLead = INVALID_ID;
	UnsignedInt m_busterReserveUntil = 0;
	// The actual demolition delivery has exclusive control until the car
	// clears the blast area and the crew receives its objective.
	ObjectID m_demoRaidRide = INVALID_ID;
	ObjectID m_demoRaidTarget = INVALID_ID;
	ObjectID m_demoRaidCrew[5] = { INVALID_ID, INVALID_ID, INVALID_ID, INVALID_ID, INVALID_ID };
	Coord3D m_demoRaidDrop{};
	Coord3D m_demoRaidExit{};
	UnsignedInt m_demoRaidStart = 0;
	Bool m_demoRaidReleased = FALSE;
	// Detect a boarding stall by actual occupancy, not repeated enter orders.
	ObjectID m_raidMusterRide = INVALID_ID;
	Int m_raidMusterAboard = 0;
	UnsignedInt m_raidMusterProgress = 0;
	UnsignedInt m_raidMusterMovingUntil = 0;
	ObjectID m_raidAbortRide = INVALID_ID;
	UnsignedInt m_raidAbortUntil = 0;
	ObjectID m_earlyFootHijacker = INVALID_ID;
	UnsignedInt m_earlyFootOrderFrame = 0;
	UnsignedInt m_earlyFootProgressFrame = 0;
	Coord3D m_earlyFootGoal{};
	Coord3D m_earlyFootProgressPos{};
	ObjectID m_compactRaidRide = INVALID_ID;
	// Expansion ambush and a second demolition delivery are serialized.
	ObjectID m_earlyFootAmbushSupply = INVALID_ID;
	UnsignedInt m_earlyFootAmbushUntil = 0;
	Coord3D m_earlyFootAmbushPoint{};
	ObjectID m_earlyFootTrackActor = INVALID_ID;
	ObjectID m_earlyFootTrackTarget = INVALID_ID;
	UnsignedInt m_earlyFootSeenFrame = 0;
	Coord3D m_earlyFootLastSeen{};
	Coord3D m_earlyFootTrackGoal{};
	// Observed construction progress and recently visited reconnaissance tiles.
	struct FootSiteMemory { ObjectID id=INVALID_ID; Real percent=0; UnsignedInt seen=0, progress=0; };
	FootSiteMemory m_earlyFootSites[4]{};
	struct FootVisit { Coord3D point{}; UnsignedInt frame=0; };
	FootVisit m_earlyFootVisits[4]{};
	ObjectID m_earlyFootReconActor=INVALID_ID;
	// Where the walking Hijacker was revealed with enemies near, and how long it keeps backing off.
	ObjectID m_earlyFootRevealActor=INVALID_ID;
	UnsignedInt m_earlyFootRetreatUntil=0;
	UnsignedInt m_garrisonClearerOrdered=0;	///< last clearer trained for a garrison (not saved: every PC resets it alike)
	// A Chinook combat drop on a garrison in progress (not saved either: a loaded game just starts a new one).
	ObjectID m_dropChinook=INVALID_ID, m_dropTarget=INVALID_ID;
	UnsignedInt m_dropStart=0, m_dropUntil=0;
	Bool m_dropLaunched=FALSE;
	void clearGarrisonsFromAir(Object **garrisons, Int count, const Bool *threatening);
	// Dying nuclear tanks sent into enemies (not saved: the order itself is in the unit's AI).
	ObjectID m_blastTank[8] = {};
	UnsignedInt m_blastUntil[8] = {};
	void driveNuclearTanks(UnsignedInt now);
public:
	Bool nuclearTankRush();
protected:
	Bool isBlastTank(ObjectID id) const;
	// Mined buildings learnt from blasts, and units kept out of their rings (not saved: the next blast teaches it again).
	struct MinedRing { ObjectID building = INVALID_ID; Int owner = -1; Coord3D center{}; Real radius = 0; UnsignedInt seen = 0, gone = 0;
		UnsignedInt firstBlast = 0; Int blasts = 0; UnsignedInt clearedAt = 0; };
	MinedRing m_minedRings[16]{};
	ObjectID m_rushChinook = INVALID_ID;	///< the Air Force rush's Combat Chinook (not saved, like the Helix's orders)
	Int m_rushNearPile = -1;	///< AI_RULES_RUSH_SECOND_SUPPLY: -1 not known yet, 0 none, 1 a near pile for the second center
	Int m_airRaidOpening = 0;	///< 1 a Helix raid, 2 a Combat Chinook raid opens this Rush AI's game
public:
	Bool airRaidHoldsBuilding(const ThingTemplate *plan) const;
	void preWalkSecondSupply();	///< AI_RULES_SECOND_SUPPLY_FIRST
	Bool openingHoldsBuilding(const ThingTemplate *plan) const;	///< AI_RULES_RUSH_SECOND_SUPPLY, AI_RULES_SECOND_SUPPLY_FIRST
	Bool waitsForFactory(const ThingTemplate *unit, Bool isScout) const;
	Bool queuesOneUnit() const;	///< a factory takes a unit only while it trains nothing (AI_RULES_ONE_UNIT_QUEUED)
	Object *trainingFactory(const ThingTemplate *thing, Bool busyOK);	///< findFactory, within the queue limit
	Bool airRaidRider(const Object *unit) const;
	Bool isAmbushTank(ObjectID id) const;
	Bool supplyAmbushWanted();
protected:
	ObjectID m_ambushTank[2] = {};	///< Gattlings waiting at an enemy supply pile (not saved: picked again after a load)
	UnsignedInt m_ambushOrderedAt[2] = {};
	void ambushSupplies(UnsignedInt now);
public:
protected:
	UnsignedInt m_mineLayers = 0;	///< a bit per player seen to mine
	ObjectID m_mineFree[16] = {};	///< suspect buildings fired at without a blast
	Int m_mineFreeNext = 0;
	ObjectID m_mineProbeBuilding = INVALID_ID;
	UnsignedInt m_mineProbeUntil = 0;
	struct MineDodge { ObjectID unit = INVALID_ID; UnsignedInt until = 0; Coord3D way{}, resume{}; Bool resumeSet = FALSE, resumeAttack = FALSE; };
	MineDodge m_mineDodge[32]{};
	UnsignedInt m_mineBuyCheck = 0, m_mineBoughtAt = 0;
	void learnMinedBuilding(const Object *mine);
	void keepOutOfMines(UnsignedInt now);
	void buyMinesForExposedBuildings(UnsignedInt now);
	// The one builder sent to clear a minefield (not saved).
	ObjectID m_mineClearer = INVALID_ID;
	ObjectID m_mineClearExit = INVALID_ID;	///< the tunnel a GLA worker comes out of
	ObjectID m_mineClearBuilding = INVALID_ID;	///< INVALID_ID for a field of no building's
	Int m_mineClearRing = -1;
	Int m_mineClearRounds = 0;	///< clear orders given; each takes the mine nearest its spot
	Coord3D m_mineClearAt{};
	UnsignedInt m_mineClearUntil = 0, m_mineClearCheck = 0;
	Bool m_mineClearing = FALSE;
	void clearMines(UnsignedInt now);
	void endMineClearing();
	// The GLA rush's hidden tunnel (not saved: a loaded game starts the search again).
	ObjectID m_hiddenWorker = INVALID_ID;
	ObjectID m_hiddenTunnel = INVALID_ID;
	Coord3D m_hiddenSpot{};
	UnsignedInt m_hiddenGiveUp = 0, m_hiddenNext = 0;
	Int m_hiddenTries = 0;
	Bool m_hiddenUsed = FALSE;
	void digHiddenTunnel(UnsignedInt now);
	// Attack waves through a forward tunnel (not saved: riders left in the network are picked up by the tunnel relief).
	struct TunnelRide { ObjectID unit = INVALID_ID, exit = INVALID_ID, entry = INVALID_ID; Coord3D dest{}; UnsignedInt until = 0; };
	TunnelRide m_tunnelRide[24]{};
	ObjectID m_forwardTunnel = INVALID_ID, m_forwardWorker = INVALID_ID;
	Coord3D m_forwardSpot{};
	UnsignedInt m_forwardGiveUp = 0, m_forwardNext = 0, m_forwardCheck = 0;
	Int m_forwardPrice = 0;
	UnsignedInt m_supplyTunnelCheck = 0;
	mutable Int m_homeSupplies = -1;	///< not saved: big supplies in our base; -1 before they were counted
	mutable Int m_homeDerricks = 0;	///< not saved: oil derricks in our base, whoever owns them
	ObjectID m_unrecruitableDigger = INVALID_ID;	///< kept out of the script teams until its tunnel stands
	Bool wantsTunnelWaves() const;
	void digForwardTunnel(UnsignedInt now);
	Bool earlyForwardSpot(const Object *worker, Coord3D *spot) const;	///< AI_RULES_EARLY_FORWARD_TUNNEL
	Bool walksToForwardTunnel(const Object *worker) const;	///< AI_RULES_EARLY_FORWARD_TUNNEL: takes no other work
	Bool buildsTwoArmsDealersEarly() const;	///< AI_RULES_TUNNEL_BEFORE_FACTORY: Defcon
	Bool tunnelBeforeFactory() const;	///< AI_RULES_TUNNEL_BEFORE_FACTORY
	void digSupplyTunnels(UnsignedInt now);	///< AI_RULES_SUPPLY_TUNNELS
	Bool nearestEnemyStart(const Coord3D &from, Coord3D *start) const;
	Bool sendThroughTunnel(Object *unit, const Coord3D &dest);
	void driveTunnelRides(UnsignedInt now);
	Bool hiddenTunnelDigging() const;
	Bool isHiddenTunnel(const Object *o) const;
public:
	static void mineWentOff(const Object *mine, const Object *trigger);
protected:
	FootVisit m_earlyFootRevealed[4]{};
	// Where raid cars were shot at, kept clear of for a while.
	FootVisit m_raidHitSpots[6]{};

	ObjectID m_demoContinueRide = INVALID_ID;
	ObjectID m_demoPreviousTarget = INVALID_ID;
	ObjectID m_demoPreviousCrew[5] = { INVALID_ID, INVALID_ID, INVALID_ID, INVALID_ID, INVALID_ID };
	UnsignedInt m_demoPreviousUntil = 0;
	ObjectID m_techSafetyID[8] = { INVALID_ID, INVALID_ID, INVALID_ID, INVALID_ID, INVALID_ID, INVALID_ID, INVALID_ID, INVALID_ID };
	UnsignedInt m_techSafetyUntil[8] = {};
	struct RaptorPair
	{
		ObjectID jet[2];
		ObjectID target;
		UnsignedInt launch;
	};
	static constexpr Int maxRaptorPairs = 16;
	RaptorPair m_volley[maxRaptorPairs] = {};
	Int m_volleySize = 0;
	UnsignedInt m_volleyEnd = 0;
	Bool planRaptorVolley(Object **flight, Int ready, Object **aa, Int guns, const ObjectID *missions, Int missionCount,
	                      const std::vector<Object *> &harmlessDefenses, const Coord3D *beaconAt, Int wing);
	Int pickDefenseGroups(const std::vector<Object *> &guns, const std::vector<Int> &pairs, Int harmfulCount, const Coord3D *beaconAt, Int available,
	                    Object **targets, Int *fewestPairs) const;
	void launchVolley(Object **jets, Int assembled, Object *const *targets, const Int *jetsFor, Int count);
	Bool strikeEnemyArmy(Object **flight, Int ready, Int wing, Object *const *aa, Int guns, const ObjectID *missions, Int missionCount);
	Bool shootsAtOurGroundUnits(const Object *gun) const;
	Bool isArmyStrikeTarget(const Object *target) const;
	Int armyStrikeJetsLeft() const;
	Bool toleratesAntiAir(ObjectID gun) const;
	Bool endangersKingRaptors(const Object *o) const;
	Int m_armyStrikeJets = 0;	///< not saved, like the next two: jets of the strike on an enemy army under way
	std::vector<ObjectID> m_toleratedAntiAir;	///< idle anti-air that strike leaves alone
	UnsignedInt m_bigStrikeGatherFrame = 0;	///< since when the wing gathers for the next one; 0 = it does not
	Bool wingBaseAttacked() const;
	Bool gatherForDefenseGroup(Int pairs, Int wing);
	UnsignedInt m_gatherFrame = 0;	///< not saved: since when the Raptors gather for a group of air defenses
	enum BeaconCall { BeaconNone, BeaconDefenses, BeaconHelp, BeaconAttack };
	BeaconCall readBeacon(const Object *beacon) const;
	void answerBeacon();
	Bool useBeaconPower();
	Object *beaconWaveTarget() const;
	ObjectID m_beaconWaveID = INVALID_ID;	///< not saved: the beacon our last ground wave went to
	Bool isBeaconDefense(const Object *o) const;
	std::vector<const AIPlayer *> computersOfOurSide() const;
	void reportAtBeacon(const char *label, const WideChar *text);
	void sayAtBeacon(const char *label, const WideChar *text);
	void removeFinishedBeacon();
	Bool isKnownDefenseAt(const Object *o, const Coord3D &at) const;
	Object *closestBuildingAtBeacon() const;
	ObjectID m_answeredBeaconID = INVALID_ID;	///< not saved: the beacon we answered last
	BeaconCall m_answeredCall = BeaconNone;
	std::vector<ObjectID> m_answeredTargets;	///< the defenses or the building it marks
	UnsignedInt m_noAttackersSince = 0;	///< at a beacon that calls for help; 0 = there are some
	UnsignedInt m_beaconWaveFrame = 0;	///< not saved: our first ground wave that attacks at m_beaconWaveID; 0 = none yet
	BeaconCall m_beaconCall = BeaconNone;	///< not saved, like the rest: what a teammate's beacon asks for
	ObjectID m_beaconID = INVALID_ID;
	Coord3D m_beaconAt = { 0.0f, 0.0f, 0.0f };
	UnsignedInt m_beaconFrame = 0;	///< since when the Raptor wing has time for it
	UnsignedInt m_beaconPowerFrame = 0;	///< our last general's power on one; 0 = never
	ObjectID m_beaconSaidID = INVALID_ID;	///< the beacon the answers below are about
	std::vector<AsciiString> m_beaconSaid;	///< answers given, so none is repeated
	void launchDueRaptorPairs();
	Bool waitsForVolley(ObjectID jet) const;
	Bool isVolleyTarget(ObjectID target) const;
	static constexpr Int wingPosts = 32;
	ObjectID m_routeTarget = INVALID_ID;
	ObjectID m_routeJet[2] = {};
	Coord3D m_routeTurn = {};
	UnsignedInt m_routeDeadline = 0;
	ObjectID m_wingGuard[wingPosts] = {};
	UnsignedInt m_nextBunkerOrder = 0;
	// Guns that turned a sortie back: they still count while the fog hides them again.
	struct HiddenGun
	{
		ObjectID gun = INVALID_ID;
		Coord3D pos = {};
		UnsignedInt until = 0;
	};
	enum { hiddenGunSlots = 6 };
	HiddenGun m_hiddenGuns[hiddenGunSlots] = {};
	Coord3D m_massStrikePos = {};
	UnsignedInt m_massStrikeFrame = 0;
	Real m_massStrikeRadius = 0;
	Bool rushHasKnownOpponent(const char *faction);
	Int rushWarFactoryLimit();
	void queueRushStructure(KindOfType kind, Int goal);
	Bool queueRushUnit(const char *unitSuffix);
	Bool investInSecondaryIncome(Int *hold = nullptr);
	void placeHackers();
	Int suppliesLeft() const;
	Bool rearSpot(Real behind, Real side, Coord3D *spot) const;
	void addBusyBuilder();
	void bringStolenDozersHome();
	Bool layHomeSites(Object *dozer);
	Bool idleBuilder() const;
	Int powerPlantHold() const;
	void tendPowerPlants();
	Int m_incomeHold = 0;	///< money units leave for the next income building or power plant
	// Playing like the people online (AIPlayerOnlinePlay.cpp): build order, army mix, air strikes.
	UnsignedInt onlineBuildingsDue(UnsignedInt late = 0, UnsignedInt early = 0) const;
	void layOutOnlineBuildings(UnsignedInt cash);
	Int onlineDueRank(const ThingTemplate *plan, UnsignedInt due) const;
	Bool holdDefenseForFactory(const ThingTemplate *plan) const;
	Bool playsOnlineArmy() const;
	Int armyStyle() const;
	Bool facesHuman() const;
	Int drawForMatch(UnsignedInt topic, Int choices) const;
	Bool makesBigStrikes() const;
	Bool isStyleMainUnit(const ThingTemplate *unit) const;
	Bool hasNoShare(const ThingTemplate *unit) const;
	void fadeArmySpending();
	Int enemyAircraft(Bool *airForce = nullptr) const;
	Int avengersWanted() const;
	void doAvengers();
	Bool tanksAround(const Coord3D &at, Real range, Coord3D *middle) const;
	const Object *aircraftNear(const Coord3D &at, Real range) const;
	Bool avengerCover(const Coord3D &from, Coord3D *to) const;
	std::vector<Coord3D> m_avengerCover;	///< not saved: our Avengers in the field with enemy aircraft near, each second anew
	Object *armyAwayFromHome(const Coord3D &front) const;
	Int battleBusGoal() const;
	void leaveBusWrecks();
	Bool steersLikeHumvee(const Object *bus) const;
	Bool wantsMicrowaveTank() const;
	void doMicrowaveTank();
	Object *capturerNear(const Coord3D &at) const;
	Object *buildingToCapture(const Coord3D &armyAt) const;
	Bool captureWithMicrowave(Object *tank, const Object *army);
	struct MicrowaveCapture { ObjectID building = INVALID_ID; ObjectID soldier = INVALID_ID; };
	MicrowaveCapture m_microwaveCapture;	///< not saved: the tank switches the building off, the soldier waits for that
	void doCycleRaids();
	Object *cycleRaidTarget(Object *cycle, const Coord3D &from, Int cycles, Coord3D *spot, Int *needed);
	Bool startCycleRaid();
	void endCycleRaid(const char *why);
	Bool isCycleRaider(ObjectID id) const;
	Bool wayRoundGuns(Object *unit, const Coord3D &to, Bool onlyDefenses, Coord3D *next) const;
	struct CycleRaid
	{
		ObjectID members[3] = {};
		Coord3D way[3] = {};	///< the point each drives to now
		Int count = 0;
		ObjectID target = INVALID_ID;
		Coord3D spot = {};	///< beside the target
		Int looks = 0;	///< one target a look, as searching ways takes long
		UnsignedInt found = 0;	///< frames: last target with a way, the first cycle came home, they set out, guns closed the way
		UnsignedInt waiting = 0;
		UnsignedInt started = 0;
		UnsignedInt blocked = 0;
	};
	CycleRaid m_cycleRaid;	///< not saved: the Combat Cycles kept for a raid, or out on one (started)
	UnsignedInt m_lastCycleRaid = 0;
	UnsignedInt m_cyclesWithArmyUntil = 0;
	Bool wantsStyleUpgrade(const UpgradeTemplate *upgrade) const;
	const char *styleScience() const;
	Bool needsSalvageForGun(const Object *unit) const;
	void followArmyStyle();
	Int m_styleHold = 0;	///< not saved: price of the next building or main unit of the army style
	Int m_styleHeldKind = KINDOF_INVALID;	///< the building that money is for
	Int m_styleSavedSeconds[3] = {};	///< how long we saved for its Airfield, tech building and Black Market
	const ThingTemplate *m_styleMainUnit = nullptr;	///< the style unit that gets the next free factory
	UnsignedInt m_auroraWaitFrame = 0;	///< not saved: since when Auroras wait for the rest of their group
	Coord3D m_invisibleShotFrom = { 0.0f, 0.0f, 0.0f };	///< not saved: where an invisible enemy last shot from
	UnsignedInt m_invisibleShotFrame = 0;	///< not saved: when; 0 = never
	UnsignedInt m_invisibleScanFrame = 0;	///< not saved: last Radar Van Scan there; 0 = never
	Int m_invisibleAttacks = 0;	///< not saved: seconds under such fire, fading by one a minute
	void noteArmySpending(const Object *unit);
	Real onlineArmyGap(const ThingTemplate *unit) const;
	Int onlineArmyPoints(const ThingTemplate *unit) const;
	Bool swapForOnlineArmy(const ThingTemplate *asked);
	Bool inAirStrike(ObjectID id) const;
	void doAirStrikes();
	void scanInvisibleAttackers();
	Bool strikeAirDefenses(Object **ready, Int *readyCount);
	struct UnitSpend
	{
		AsciiString name;
		Real money = 0;
	};
	enum { MAX_UNIT_SPEND = 48 };
	std::vector<UnitSpend> m_unitSpend;	///< money spent on each army unit trained, in the order first trained; fades from AI_RULES_ARMY_BY_MINUTE
	Real m_armySpend = 0;	///< the same for all units, never fading
	Real armyMixSpend() const;
	struct AirStrike
	{
		ObjectID unit[4] = { INVALID_ID, INVALID_ID, INVALID_ID, INVALID_ID };
		ObjectID target = INVALID_ID;	///< INVALID_ID: slot free
		Coord3D turn = {};
		UnsignedInt deadline = 0;
	};
	AirStrike m_airStrikes[4];	///< strikes on their way to a turn round the anti-air
	UnsignedInt m_onlineLayoutFrame = 0;	///< when a late building of the online schedule was last laid out
	// Upgrades and workers like the winners online (AIPlayerUpgrades.cpp).
	void buyUpgradesThatPay();
	Bool improvedBy(const ThingTemplate *unit, const UpgradeTemplate *upgrade);
	Bool improvesArmy(const UpgradeTemplate *upgrade);
	Bool notWorthBuying(const UpgradeTemplate *upgrade) const;
	Bool needsFlashBangs() const;
	void saveForHeavyTank();
	Bool heavyTankCanWait() const;
	void chooseMoneyMode();
	Bool rushIsOver() const;	///< AI_RULES_RUSH_INCOME
	Int ownArmyValue() const;
	Int lastingIncomeSources() const;
	AIMoneyMode m_moneyMode;	///< see AI_RULES_ARMY_OR_INCOME
	void fitTankAddons();
	Int m_heavyTankHold = 0;	///< not saved: price of the next Overlord or Emperor (AI_RULES_SAVE_FOR_HEAVY_TANKS)
	Int winnersGatherers(Int scripted) const;
	Int winnersIncomeDue(Bool hackers) const;
	UnsignedInt spendableCash() const;
	Bool keepsIncomeHold(const ThingTemplate *tmpl) const;
	Bool trainsBesideIncomeHold(const ThingTemplate *unit) const;
	Int m_winnersIncomeHold = 0;	///< price of the next income the winners would own by now (not saved: set every economy pass)
	const ThingTemplate *m_winnersHeldBuilding = nullptr;	///< the scheduled building that money is kept for, if any
	const ThingTemplate *winnersBuildingDue();
	const ThingTemplate *m_winnersHeldLast = nullptr;	///< the building last saved for, and since when (not saved)
	UnsignedInt m_winnersHeldSince = 0;
	std::vector<const ThingTemplate *> m_winnersGivenUp;	///< buildings saved for two minutes that never went up
	UnsignedInt m_winnersGivenUpAt = 0;	///< frame of the last one
	Bool armyCoversKnownEnemies();
	std::vector<ObjectID> m_seenEnemyUnits;	///< enemy armed units seen so far, sorted (not saved)
	Bool facesOnlyComputers() const;	///< every enemy still playing is a computer
	Bool forwardDefensesPay() const;	///< a team game, or an enemy computer with bonus money
	Bool keepsDefenseShare() const;	///< we keep our defenses at a share of our spending
	Int defenseWorth(Int *planned = nullptr) const;	///< price of our base defenses standing
	Bool hasLastingIncome() const;
	void defendExpansions();
	UnsignedInt m_expansionDefenseAt = 0;	///< not saved: since when a defense beside a supply center outside the base goes first
	Coord3D m_expansionDefenseSite = {};	///< not saved
	Bool expansionDefenseOrdered() const;	///< less than a minute ago
	Bool isNextExpansionDefense(const BuildListInfo &planned) const;
	Bool humveesHold() const;	///< USA with three Humvees
	Bool incomeComesFirst() const;	///< too few sources of lasting income, or the supplies run low
	Bool defenseBelowShare() const;	///< our defenses are worth less than the share of our spending wanted against AIs
	UnsignedInt m_defenseToppedUpAt = 0;	///< frame we last planned a defense for that share (not saved)
	void addWinnersSupplyStash(UnsignedInt cash);
	void claimSupplies(UnsignedInt cash);
	Real shareTowardEnemy(const Coord3D &pos);
	Bool isOnOurSide(const Coord3D &pos) const;	///< closer to our base than to any enemy base
	Bool isDeadlyForWorkers(const Coord3D &pos) const;	///< the enemy fighters there outweigh ours
	Bool isFleeing(const Object *worker) const;
	Bool holdExtraFactory(const ThingTemplate *plan);
	Bool supplyCenterSpot(const Object *pile, const ThingTemplate *center, Real towardBase, Bool ownBaseOnly, Coord3D *spot);
	ObjectID m_expansionWalker = INVALID_ID;	///< not saved: builder on its way to a far supply pile
	Coord3D m_expansionWalkTo = {};
	UnsignedInt m_expansionWalkSince = 0;
	Int m_claimHold = 0;	///< not saved: price of a supply center due by the winners' schedule, kept in the bank
	Int m_tunnelHold = 0;	///< not saved: price of the forward tunnel a worker is about to dig (AI_RULES_EARLY_FORWARD_TUNNEL)
	Int m_stolenPlantHold = 0;	///< not saved: price of the Power Plant a Dozer our Hijacker is about to take lays out (AI_RULES_DOZER_SITES_AT_ONCE)
	Int m_traceTeamPoor = 0, m_traceTeamPoorCost = 0;	///< not saved: teams refused for money since the last idle trace
	Int stolenPlantPrice(const Object *dozer) const;	///< price of the Power Plant a Dozer of another army can lay out
public:
	Bool isPulledBack(ObjectID unit) const;	///< its move stays a move (AI_RULES_PLAIN_RETREATS)
	void endPullBack(ObjectID unit, const AICommandParms &command);
	Bool refusesAttackWhileReloading(const Object *unit, const AICommandParms &command) const;	///< a Rocket Buggy pulling back takes no attack order yet
	void noteIdleFactory(const Object *factory);	///< AI_RULES_IDLE_FACTORY_UNITS: an event left this factory with nothing to train
	void noteInvisibleAttack(const Object *victim, ObjectID attacker);	///< an attack by an enemy we cannot see
protected:
	void expandWithRichBank(Int idleWar, Int idleBarracks);
	void trainInIdleFactories();	///< AI_RULES_IDLE_FACTORY_UNITS
	Bool keepsFactoriesBusy() const;
	Bool trainInIdleFactory(Object *factory);
	std::vector<ObjectID> m_idleFactories;	///< not saved: factories with nothing to train, waiting for money
	UnsignedInt m_idleFactoriesLastFreeMoney = 0;	///< not saved: the free money at the last try
	Bool m_idleFactoryAdded = FALSE;	///< not saved: a factory was added since the last try
	Int m_earlyHijackers = 0;	///< Hijackers trained for the early Dozer hunt
	void hijackWith(Object *thief, Bool walking);	///< one Hijacker's hunt (doHijack)
	Int exposedHijackTargets();	///< AI_RULES_STEALTH_HIJACKERS
	Bool keepsAmbushForKell() const;	///< AI_RULES_DOZER_AMBUSH
	Bool needsCommandCenterForBuilders() const;	///< AI_RULES_RUSH_INCOME
	const ThingTemplate *rushTechBuildingDue();	///< AI_RULES_RUSH_TECH_BUILDING
	Bool baseQuietToSave() const;
	Int m_claimDueLevel = 0;	///< not saved: supply centers wanted when the hold began
	UnsignedInt m_claimDueSince = 0;	///< not saved
	std::map<std::pair<const ThingTemplate *, const UpgradeTemplate *>, Bool> m_improvedBy;	///< not saved: game data
	std::map<const UpgradeTemplate *, Bool> m_improvesArmy;	///< not saved: game data
	std::vector<const ThingTemplate *> m_factionUnits;	///< not saved: the units our buildings train
	void buildSpecificBuildingNearPosition(const AsciiString &thingName, const Coord3D *location);
	void rebuildInfluence();
	void doTactics();
	void commandTeams(const MaverickAI::TacticsScan &scan);
	void chooseTargets();
public:
	static void cancelConstruction(Object *building);	///< the Cancel button of an unfinished building
	void onBuildingHit(Object *building, ObjectID attacker);	///< called by the building's body when it loses health
protected:
	void defendBuildings();
	void protectWorkers();
	struct BuilderTrip { ObjectID builder = INVALID_ID; Coord3D site = {}, at = {}; ObjectID attacker = INVALID_ID; };
	BuilderTrip m_builderTrips[8];	///< not saved: builders on their way out of the base
	void watchBuildings();
	Bool canTakeSupplies(const Coord3D &at, const ThingTemplate *center);
	Bool isBuilderWalkingTo(const Coord3D &at) const;
	const ThingTemplate *mostNeededBuilding(const class CommandSet *menu);
	void buildMostNeeded();
	Real homeRange() const;
	Bool isBaseLost() const;
	Bool findNewHome(Coord3D *home) const;
	void moveLostBase();
	void sellEmptySupplyCenters();
	Bool findsNoSupplies(const ThingTemplate *plan, const Coord3D &at) const;
	Bool canHqWait() const;
	Bool waitsForWalker(const Coord3D &at) const;
	Int countBuilders() const;
	Bool wasRefused(const Coord3D &at) const;
	const ThingTemplate *findAbleBuilder(const ThingTemplate *plan, const Coord3D &at, Object **builder) const;
	void cancelPlan(BuildListInfo *info) const;
	void giveTurnAway(const ThingTemplate *plan, BuildListInfo *info);
	struct WatchedBuilding { Coord3D at = {}; Int cost = 0; ObjectID attacker = INVALID_ID; Bool sold = FALSE; KindOfType factory = KINDOF_INVALID; };
	std::map<ObjectID, WatchedBuilding> m_watchedBuildings;	///< not saved
	struct BuildingLoss { Coord3D at; Int cost; UnsignedInt when; };
	std::vector<BuildingLoss> m_buildingLosses;	///< not saved: of the last five minutes
	AILostBuilders m_lostBuildings;	///< not saved: where the enemy that destroyed a building may still be
	struct AirRaid { Coord3D at = {}; UnsignedInt when = 0; };
	AirRaid m_airRaid;	///< not saved: the last building that aircraft destroyed
	const ThingTemplate *m_mostNeeded = nullptr;	///< not saved: what goes before the money kept for income
	UnsignedInt m_mostNeededOrdered = 0;	///< not saved
	Bool m_baseMoved = FALSE;	///< not saved
	Bool m_hadWarFactory = FALSE, m_hadBarracks = FALSE;	///< not saved: one of ours is gone
	struct RefusedBuilding { Coord3D at = {}; UnsignedInt since = 0; UnsignedInt last = 0; Coord3D spot = {}; };
	RefusedBuilding m_refusedBuilding;	///< not saved: a planned building that couldn't be placed
	AILostBuilders m_lostBuilders;	///< not saved
	void watchBuilders();
	Bool isLossOver(const AILostBuilders::Loss &loss, UnsignedInt forgetSeconds = 300u) const;	///< AI_RULES_BUILDERS_NEED_SAFE_WAY
	Bool isBuildersWayBlocked(const Object *builder, const Coord3D &site, Coord3D *at = nullptr) const;	///< AI_RULES_BUILDERS_NEED_SAFE_WAY
	Bool findShelter(const Object *worker, const Object *threat, Coord3D *at) const;	///< AI_RULES_BUILDERS_NEED_SAFE_WAY
	Bool findEnemyOnTheWay(const Coord3D &from, const Coord3D &to, Coord3D *at = nullptr) const;	///< AI_RULES_BUILDERS_NEED_SAFE_WAY
	Bool rushSellsCommandCenter() const;	///< AI_RULES_RUSH_SELLS_WHEN_NEAR
	Bool getsNextBuilder(const Object *building) const;	///< when its builder dies
	void giveUpDoomedBuildings();	///< AI_RULES_CANCEL_DOOMED_BUILDINGS
	void sellBeforeCapture();	///< AI_RULES_SELL_BEFORE_CAPTURE
	std::map<ObjectID, AIDoomedBuilding> m_shakyBuildings;	///< not saved: unfinished or under fire
	UnsignedInt m_noForeignSitesBefore = 0;	///< not saved: a captured Dozer laid one building after the other into a poison cloud
	void secureSupplies(const MaverickAI::TacticsScan &scan);
	const Object *enemyAtSupplySite();
	UnsignedInt m_supplyClearedAt = 0;	///< not saved: frame our last attack on such an enemy left
	Real expansionDistance() const { return min(1.2f * m_baseRadius, 600.0f); }	///< farther from the base center the defenses of the base do not reach
	Bool armyHolds(const Coord3D &site) const;	///< enough of our units there for a builder to work
	Bool isSupplyGuard(ObjectID id) const;
	struct SupplyGuard { Coord3D site = {}; ObjectID building = INVALID_ID; ObjectID members[8] = {}; Int count = 0; UnsignedInt centerSince = 0; };
	SupplyGuard m_supplyGuard;	///< not saved: units that clear and hold the next supply site (count 0: none)
	UnsignedInt m_supplyGuardWait = 0;	///< not saved: no new one before this frame
	UnsignedInt m_supplyUnsafeSince = 0;	///< not saved: since when the planned supply center cannot be built
	void evadeGarrisonClearers();
	struct GarrisonSiege { ObjectID building = INVALID_ID; UnsignedInt since = 0; UnsignedInt last = 0; };
	GarrisonSiege m_garrisonSieges[4];	///< not saved: garrisons one of our units has been trying to clear
	struct GarrisonEvade { ObjectID building = INVALID_ID; ObjectID threat = INVALID_ID; ObjectID men[10] = {}; Int count = 0; UnsignedInt leftAt = 0; UnsignedInt backFrom = 0; Bool returning = FALSE; };
	GarrisonEvade m_garrisonEvades[8];	///< not saved: soldiers out of their building for a moment
	struct GarrisonAlarm { UnsignedInt since = 0; UnsignedInt last = 0; UnsignedInt calmUntil = 0; };
	std::map<ObjectID, GarrisonAlarm> m_garrisonAlarms;	///< not saved: what was coming at a building, and when its soldiers went back in
	ObjectID m_heldBuildings[16] = {};	///< not saved: our garrisons that can be cleared
	void garrisonInfantry();
	void crewTransports();
	Int finishedBarracks() const;
	Int crewStyle() const;
	Bool wantsSecondBarracks() const;
	void fetchCrew(Object *car);
	const Object *factoryPartner(const ThingTemplate *plan) const;
	void placeBesidePartner(const ThingTemplate *plan, const Object *dozer, Coord3D *pos, Real *angle);
	void rallyAtBarracks();
	void leaveCivilianBuildings();
	enum { MAX_GARRISON_STAYS = 24 };
	struct GarrisonStay { ObjectID unit = INVALID_ID; UnsignedInt since = 0; };
	GarrisonStay m_garrisonStays[MAX_GARRISON_STAYS];	///< not saved: script garrison infantry inside a civilian building, and since when
	UnsignedInt m_garrisonerOrdered = 0;	///< not saved: last rocket soldier trained for an empty building
	const ThingTemplate *m_garrisonTraineeType = nullptr;	///< not saved: rocket soldier trained for a seat, on its way
	ObjectID m_garrisonTraineeFloor = INVALID_ID;	///< not saved: it has this id or a higher one
	UnsignedInt m_frontAttacked[3] = {};	///< not saved: when enemies last came into the base by each way in
	Int garrisonFront(const Coord3D &at, Real reach) const;
	void manBunkers();
	void trainGarrisonSoldier(Int wanted, Int inside);
	enum { GARRISON_MEMORY = 16 };
	struct GarrisonSent { ObjectID unit = INVALID_ID; ObjectID building = INVALID_ID; UnsignedInt at = 0; };
	struct GarrisonRefused { ObjectID building = INVALID_ID; UnsignedInt until = 0; };
	GarrisonSent m_garrisonSent[GARRISON_MEMORY];	///< not saved: infantry sent into buildings lately
	Int m_garrisonSentNext = 0;
	GarrisonRefused m_garrisonRefused[GARRISON_MEMORY];	///< not saved: buildings infantry could not get into
	Int m_garrisonRefusedNext = 0;
	Coord3D m_scoutLookout[MAX_PLAYER_COUNT] = {};	///< not saved: where a scout turned back from an enemy start's defenses
	Bool m_scoutLookoutSet[MAX_PLAYER_COUNT] = {};
	std::map<ObjectID, UnsignedInt> m_crewWaits;	///< not saved: Humvees at home and since when they wait for rocket soldiers
	Int m_crewlessRides = 0;	///< not saved: Humvees at home with fewer than two rocket soldiers
	UnsignedInt m_crewOrdered = 0;	///< not saved: when the last Humvee passenger was ordered
	const ThingTemplate *m_crewTraineeType = nullptr;	///< not saved: what was ordered for a Humvee
	ObjectID m_crewTraineeFloor = INVALID_ID;	///< not saved: units from this id on can be that trainee
	Bool m_scoutBaseSeen[MAX_PLAYER_COUNT] = {};	///< not saved: a scout met this start's defenses and had no building to watch from
	Bool scoutTurnsBack(Object *scout, Int slot);
	void doIncomeRaids(Bool defendingHome);
	Object *incomeRaidTarget(const Coord3D &from, Real within, Real power, Bool piles, Bool antiAir) const;
	void endIncomeRaid(const char *why);
	Bool startIncomeRaid(Object **pick, Int picks);
	void raidFromTeam(Team *team);
	struct IncomeRaid { ObjectID members[4] = {}; Int count = 0; ObjectID target = INVALID_ID; ObjectID pile = INVALID_ID; UnsignedInt started = 0; UnsignedInt arrived = 0; };
	IncomeRaid m_incomeRaid;	///< not saved: the income raid out now (count 0: none)
	UnsignedInt m_lastIncomeRaid = 0;
public:
	Bool isOnOwnJob(ObjectID id) const;
protected:
	void traceRepairTrip(Object *unit, const Coord3D &dest);
	std::map<ObjectID, UnsignedInt> m_repairTripSeen;	///< not saved, traces only: last frame a unit was sent for repairs
	struct WorkerAway { UnsignedInt threatened; Coord3D spot; ObjectID threats[3]; };
	std::map<ObjectID, WorkerAway> m_workersAway;	///< not saved: workers moved out of a threat: when last threatened, where they worked
	void rememberHit(const Object *target, ObjectID attacker);
	void tunnelAntiAir();
	struct TunnelSortie { ObjectID unit; ObjectID tunnel; ObjectID aircraft; UnsignedInt frame; UnsignedInt quiet; };
	std::vector<TunnelSortie> m_tunnelSorties;	///< not saved: anti-air units out of a tunnel against aircraft
	struct BuildingHit { ObjectID attacker; ObjectID building; UnsignedInt frame; };
	std::vector<BuildingHit> m_buildingHits;	///< not saved: hits of the last seconds, one per attacker
	std::map<ObjectID, UnsignedInt> m_defenderSent;	///< not saved: when each unit was last sent to defend
	std::map<ObjectID, UnsignedInt> m_targetSwitched;	///< not saved: when each unit last changed its target
	void useIdleArmy(const MaverickAI::TacticsScan &scan);
	// The enemy army as last seen: units out of sight still count until they die or five minutes pass.
	enum SightingKind { SEEN_VEHICLE = 1, SEEN_INFANTRY = 2, SEEN_AIRCRAFT = 4, SEEN_ARTILLERY = 8, SEEN_ANTI_AIR_ONLY = 16 };
	struct ArmySighting
	{
		ObjectID id = INVALID_ID;
		Int owner = -1;
		Real value = 0;
		Coord3D pos = {};
		UnsignedInt seen = 0;
		UnsignedInt kinds = 0;
	};
	enum { armySightings = 96 };
	ArmySighting m_sightings[armySightings] = {};
	void rememberEnemyArmy(UnsignedInt now);
	Real rememberedArmy(Int owner, const Coord3D *nearPos, Real radius, UnsignedInt kinds) const;
	struct CounterNeeds { Real armor = 0, infantry = 0, air = 0; Int siege = 0, vehicles = 0, foot = 0, aircraft = 0; };
	CounterNeeds counterNeeds() const;
	Int m_wavesHeld = 0;	///< clock waves held back in a row for being too weak
	UnsignedInt m_waveHeldFrame = 0;
	// Not saved: the last attack wave and what it achieved, for the size of the next.
	struct WaveRecord { UnsignedInt frame = 0; UnsignedInt contact = 0; Real sent = 0.0f; Real killed = 0.0f; Int count = 0; ObjectID members[64] = {}; Bool judged = TRUE; Coord3D fight = {}; UnsignedInt lastHit = 0; };
	WaveRecord m_lastWave;
	AILostAttacks m_lostAttacks;	///< not saved, like the wave
	void turnBackFrom(const Coord3D &fight);
	Real m_waveNeed = 0.0f;	///< value the next wave waits for, until m_waveNeedUntil
	UnsignedInt m_waveNeedUntil = 0;
	void recordWave(Object *const *units, Int from, Int to);
	void addToWave(const Object *unit, UnsignedInt now);
	void judgeWave(UnsignedInt now);
	Bool waveBigEnough(Object *const *units, Int from, Int to, UnsignedInt now);
	Bool isAttackTeam(Team *team) const;
	Bool holdAttackTeam(Team *team);
	void startedAttackTeam(Team *team);
public:
	void onEnemyKilled(const Object *killer, const Object *victim);	///< called when one of our units kills an enemy
protected:
	void doRetreats();
	void doCapture();
	void doHijack();
	void leaveNoRushBases();
	void doUnitAbilities();

protected:

	Player *m_player;									///< the Player we represent
	Bool m_thinking = FALSE;	///< inside update()

	Bool		m_readyToBuildTeam;				///< True if the team select timer has expired.
	Bool		m_readyToBuildStructure;	///< True if the buildDelay timer has expired.
	Int			m_teamTimer;							///< Counts out the time between teams, as specified by ini.
	Int			m_structureTimer;					///< Counts out the time between structures, as specified by ini.
	Int			m_teamSeconds;						///< How many seconds to delay between teams.

	Int			m_buildDelay;							///< Delay for building in case we are resource or prereq. limited.
	Int			m_teamDelay;							///< Delay for teams in case we are resource or factory prereq. limited.

	Int			m_frameLastBuildingBuilt;	///< When we built the last building.

	GameDifficulty m_difficulty;
	Bool m_isMaverickAI;
	Bool m_isRushAI;
	Bool m_aiCheats = TRUE;
	const char *m_strategy = "Opening";

	enum { MAX_AI_SCOUTS = 2 };
	ObjectID	m_scoutID[MAX_AI_SCOUTS];
	UnsignedInt m_scoutsJoinedRushAt = 0;	///< the scouts went with the first Rush wave (AI_RULES_RUSH_WHOLE_ARMY)
	Int				m_scoutTargetFor[MAX_AI_SCOUTS];
	Int				m_scoutTimer;
	UnsignedInt m_scoutSeenFrame[MAX_PLAYER_COUNT];
	UnsignedInt m_startIntelFrame;
	Coord3D			m_maverickLastEnemyPos;
	UnsignedInt m_maverickLastEnemyFrame;
	UnsignedInt m_maverickLastRushFrame;
	Bool			m_startChecked[MAX_PLAYER_COUNT];
	Bool			m_startOccupied[MAX_PLAYER_COUNT];
	Int				m_playerStartNdx[MAX_PLAYER_COUNT];
	Int				m_expansionTimer;
	AIInfluenceMap m_influence;
	ObjectID	m_capturerID;
	ObjectID	m_hijackerID;
	// The worker walking to a Scud tunnel spot. Not saved: after loading, the next dig just comes later.
	ObjectID	m_scudWorker;
	Coord3D		m_scudSpot;
	UnsignedInt	m_scudWalkUntil;
	// Black Lotus going round a detector: the waypoint and until when she keeps to it. Not saved either.
	Coord3D		m_lotusWay;
	UnsignedInt	m_lotusWayUntil;
	Int				m_tacticsTimer;
	Int				m_retreatTimer;
	Int				m_captureTimer;
	Int				m_hijackTimer;

	Int			m_skillsetSelector;

	Coord3D m_baseCenter; // Center of the initial build list of structures.
	Bool		m_baseCenterSet; // True if baseCenter is valid.
	Real m_baseRadius; // Radius of the initial build list of structures.

	// Bridge repair info.
	enum {MAX_STRUCTURES_TO_REPAIR = 2};
	ObjectID m_structuresToRepair[MAX_STRUCTURES_TO_REPAIR];
	ObjectID m_repairDozer;
	Coord3D  m_repairDozerOrigin;
	Int			 m_structuresInQueue;
	Bool		 m_dozerQueuedForRepair;
	Bool		 m_dozerIsRepairing;			///< the repair dozer is trying to repair the bridge.
	Int			 m_bridgeTimer;

	UnsignedInt	m_supplySourceAttackCheckFrame;
	ObjectID m_attackedSupplyCenter;

	ObjectID m_curWarehouseID;
};
