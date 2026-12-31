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

// AIPlayerScouting.cpp ////////////////////////////////////////////////////////////////////////
// Scouts and start-position intel.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"

using namespace MaverickAI;


Object *AIPlayer::findMaverickUnitFactory( const ThingTemplate *thing )
{
	if( thing == nullptr )
		return nullptr;

	Object *busyFactory = nullptr;
	for( BuildListInfo *info = m_player->getBuildList(); info; info = info->getNext() )
	{
		Object *factory = TheGameLogic->findObjectByID( info->getObjectID() );
		if( factory == nullptr )
			continue;
		if( factory->getControllingPlayer() != m_player )
		{
			info->setObjectID( INVALID_ID );
			continue;
		}
		if( factory->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION ) || factory->testStatus( OBJECT_STATUS_SOLD ) )
			continue;
		ProductionUpdateInterface *pu = factory->getProductionUpdateInterface();
		if( !pu || TheBuildAssistant->isPossibleToMakeUnit( factory, thing ) == FALSE )
			continue;
		if( pu->canQueueCreateUnit( thing ) != CANMAKE_OK )
			continue;

		// Avoid queuing behind an active order for the same factory and template so
		// completion matching by (factory, template) cannot steal a scripted team's unit.
		Bool hasConcurrentOrder = FALSE;
		for( DLINK_ITERATOR<TeamInQueue> iter = iterate_TeamBuildQueue(); !iter.done(); iter.advance() )
		{
			TeamInQueue *team = iter.cur();
			if( team == nullptr )
				continue;
			for( WorkOrder *order = team->m_workOrders; order; order = order->m_next )
			{
				if( order->m_factoryID == factory->getID() &&
					order->m_numCompleted < order->m_numRequired &&
					order->m_thing && thing->isEquivalentTo( order->m_thing ) )
				{
					hasConcurrentOrder = TRUE;
					break;
				}
			}
			if( hasConcurrentOrder )
				break;
		}
		if( hasConcurrentOrder )
			continue;

		if( pu->getProductionCount() == 0 )
			return factory;
		if( busyFactory == nullptr && !queuesOneUnit() )
			busyFactory = factory;
	}
	return busyFactory;
}

// An order of ours for this unit still has units no factory has taken.
Bool AIPlayer::waitsForFactory(const ThingTemplate *unit, Bool isScout) const
{
	for (DLINK_ITERATOR<TeamInQueue> it = iterate_TeamBuildQueue(); !it.done(); it.advance())
	{
		const TeamInQueue *team = it.cur();
		if (!team || !team->m_priorityBuild || team->m_team != m_player->getDefaultTeam())
			continue;
		for (const WorkOrder *order = team->m_workOrders; order; order = order->m_next)
			if (order->m_thing && order->m_isScout == isScout && unit->isEquivalentTo(order->m_thing) &&
			    order->m_numCompleted + (order->m_factoryID != INVALID_ID ? 1 : 0) < order->m_numRequired)
				return TRUE;
	}
	return FALSE;
}

Bool AIPlayer::queueMaverickDefaultTeamUnit( const ThingTemplate *tmpl, Bool isScout, Int count, Bool extendRaidBatch )
{
	// GeneralsX @feature ClaudeCode 24/12/2026 Nothing is trained with the money kept for income.
	if (!trainsBesideIncomeHold(tmpl))
		return FALSE;
	if (TheGameLogic->followsAIRules(AI_RULES_RAID_PROFILE) &&
	    !TheGameLogic->followsAIRules(AI_RULES_VALIDATED_RAID_PROFILE) &&
	    TheGameLogic->getFrame()<65u*LOGICFRAMES_PER_SECOND && m_earlyFootOrderFrame==0 &&
	    m_earlyFootHijacker==INVALID_ID && useWalkingHijack() && tmpl &&
	    tmpl->isKindOf(KINDOF_INFANTRY) && !tmpl->isKindOf(KINDOF_DOZER) &&
	    !strstr(tmpl->getName().str(),"InfantryHijacker")) return FALSE;
	if (enoughWingAA(tmpl))
		return queueRushUnit(m_player->getSide().startsWith("GLA") ? "TankScorpion" : "TankBattleMaster");
	if (preferGattling(tmpl))
		return queueRushUnit("TankGattling");
	if (hasRadarVanOrOrder(tmpl))
		return queueRushUnit("VehicleQuadCannon");
	const char *instead = nullptr;
	if (overArmyMix(tmpl, &instead))
		return instead && queueRushUnit(instead);
	if (unwantedUnit(tmpl))
		return FALSE;
	Object *factory = findMaverickUnitFactory( tmpl );
	const Int wanted = max(count, 1);
	if (queuesOneUnit() && !m_queuesOilCapturersTogether)
		count = min(count, 1);
	if (!factory && extendRaidBatch && count>0)
	{
		// Extend a matching default-team work order instead of competing
		// with it, so a second affordable crew member can immediately
		// enter the same production queue after capacity becomes free.
		for (DLINK_ITERATOR<TeamInQueue> it=iterate_TeamBuildQueue();!it.done();it.advance())
		{
			TeamInQueue *team=it.cur();
			if (!team || !team->m_priorityBuild || team->m_team!=m_player->getDefaultTeam()) continue;
			for (WorkOrder *order=team->m_workOrders;order;order=order->m_next)
			{
				if (order->m_isScout || !order->m_thing || order->m_numCompleted>=order->m_numRequired ||
				    !tmpl->isEquivalentTo(order->m_thing)) continue;
				Object *f=TheGameLogic->findObjectByID(order->m_factoryID);
				ProductionUpdateInterface *p=f && f->getControllingPlayer()==m_player && !f->isEffectivelyDead() ? f->getProductionUpdateInterface():nullptr;
				if (!p || (queuesOneUnit() && p->getProductionCount() > 0)) continue;
				Int accepted=0;
				while (accepted<count && p->queueCreateUnit(tmpl,p->requestUniqueUnitID())) ++accepted;
				if (accepted)
				{
					order->m_numRequired+=accepted;
					if (TheGlobalData->m_aiTrace)
						printf("GX_RAID_BATCH_EXTEND %u %d %d %s %d\n",TheGameLogic->getFrame(),m_player->getPlayerIndex(),int(f->getID()),tmpl->getName().str(),accepted);
					return TRUE;
				}
			}
		}
	}
	// Every factory busy: the order waits unpaid for the first one free.
	if( factory == nullptr && queuesOneUnit() && findFactory( tmpl, TRUE ) )
	{
		if (waitsForFactory(tmpl, isScout))
			return TRUE;
		WorkOrder *order = newInstance(WorkOrder);
		order->m_thing = tmpl;
		order->m_factoryID = INVALID_ID;
		order->m_numRequired = wanted;
		order->m_required = true;
		order->m_isResourceGatherer = FALSE;
		order->m_isScout = isScout;
		order->m_next = nullptr;
		TeamInQueue *team = newInstance(TeamInQueue);
		prependTo_TeamBuildQueue( team );
		team->m_priorityBuild = true;
		team->m_workOrders = order;
		team->m_frameStarted = TheGameLogic->getFrame();
		team->m_team = m_player->getDefaultTeam();
		if (TheGlobalData->m_aiTrace)
			printf("GX_QUEUE_WAIT %u %d %s %d\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), tmpl->getName().str(), wanted);
		return TRUE;
	}
	if( factory == nullptr )
		return FALSE;

	ProductionUpdateInterface *pu = factory->getProductionUpdateInterface();
	if (!pu) return FALSE;
	// A batch shares one work order, preventing identical completions from
	// stealing another team's units. Count only actually accepted orders.
	Int accepted = 0;
	while (accepted < count && pu->queueCreateUnit(tmpl, pu->requestUniqueUnitID())) ++accepted;
	if (!accepted) return FALSE;

	WorkOrder *order = newInstance(WorkOrder);
	order->m_thing = tmpl;
	order->m_factoryID = factory->getID();
	order->m_numRequired = queuesOneUnit() ? max(accepted, wanted) : accepted;
	order->m_required = true;
	order->m_isResourceGatherer = FALSE;
	order->m_isScout = isScout;
	order->m_next = nullptr;

	TeamInQueue *team = newInstance(TeamInQueue);
	prependTo_TeamBuildQueue( team );
	team->m_priorityBuild = true;
	team->m_workOrders = order;
	team->m_frameStarted = TheGameLogic->getFrame();
	team->m_team = m_player->getDefaultTeam();
	m_teamDelay = 0;
	return TRUE;
}

const ThingTemplate *AIPlayer::cheapestScoutTemplate()
{
	const ThingTemplate *best = nullptr;
	Int bestCost = 0;

	for( const ThingTemplate *t = TheThingFactory->firstTemplate(); t; t = t->friend_getNextTemplate() )
	{
		if( !t->isKindOf( KINDOF_INFANTRY ) && !t->isKindOf( KINDOF_VEHICLE ) )
			continue;
		if( t->isKindOf( KINDOF_DOZER ) || t->isKindOf( KINDOF_HARVESTER ) || isRadarVan(t) )
			continue;
		if( t->isKindOf( KINDOF_AIRCRAFT ) || t->isKindOf( KINDOF_IMMOBILE ) )
			continue;
		if( !m_player->canBuild( t ) )
			continue;

		const Int cost = t->calcCostToBuild( m_player );
		if( cost <= 0 || (best != nullptr && cost >= bestCost) )
			continue;
		if( findMaverickUnitFactory( t ) == nullptr )
			continue;
		best = t;
		bestCost = cost;
	}
	return best;
}

Bool AIPlayer::scoutInQueue()
{
	DLINK_ITERATOR<TeamInQueue> iter = iterate_TeamBuildQueue();
	while( !iter.done() )
	{
		TeamInQueue *team = iter.cur();
		iter.advance();
		if( team == nullptr )
			continue;
		Bool hasScoutOrder = FALSE;
		Bool stillQueued = FALSE;
		for( WorkOrder *order = team->m_workOrders; order; order = order->m_next )
		{
			if( !order->m_isScout )
				continue;
			hasScoutOrder = TRUE;
			Object *factory = TheGameLogic->findObjectByID( order->m_factoryID );
			ProductionUpdateInterface *pu = (factory && !factory->isEffectivelyDead() && factory->getControllingPlayer() == m_player)
				? factory->getProductionUpdateInterface() : nullptr;
			if( pu && order->m_thing && pu->countUnitTypeInQueue( order->m_thing ) > 0 )
			{
				stillQueued = TRUE;
				break;
			}
		}
		if( hasScoutOrder )
		{
			if( stillQueued )
				return true;
			removeFrom_TeamBuildQueue( team );
			deleteInstance( team );
		}
	}
	return false;
}

Object *AIPlayer::findScout()
{
	Team *team = m_player->getDefaultTeam();
	if( team == nullptr )
		return nullptr;

	for( DLINK_ITERATOR<Object> iter = team->iterate_TeamMemberList(); !iter.done(); iter.advance() )
	{
		Object *obj = iter.cur();
		if( obj == nullptr || obj->isEffectivelyDead() || !maverickTakesOrders( obj ) )
			continue;
		if( !obj->isKindOf( KINDOF_INFANTRY ) && !obj->isKindOf( KINDOF_VEHICLE ) )
			continue;
		if( obj->isKindOf( KINDOF_PROJECTILE ) || obj->isKindOf( KINDOF_IMMOBILE ) )
			continue;
		if( obj->isKindOf( KINDOF_DOZER ) || obj->isKindOf( KINDOF_HARVESTER ) || obj->isKindOf( KINDOF_AIRCRAFT ) )
			continue;
		if ((TheGameLogic->usesWingCoordination() || TheGameLogic->followsAIRules(AI_RULES_SMART_SORTIES)) && obj->getID() == m_capturerID)
			continue;
		if (TheGameLogic->followsAIRules(AI_RULES_SMART_SORTIES))
		{
			if (isOilCapturer(obj->getID()) || activeCaptureTarget(obj) != INVALID_ID) continue;
			const Object *capturer = TheGameLogic->findObjectByID(m_capturerID);
			if (capturer && obj->findSpecialPowerModuleInterface(SPECIAL_INFANTRY_CAPTURE_BUILDING) &&
			    TheGameLogic->getFrame() < 180u * LOGICFRAMES_PER_SECOND &&
			    wingDist(*capturer->getPosition(), *obj->getPosition()) < sqr(450.0f))
				continue;
		}
		if( obj->getAI() == nullptr || isRadarVan(obj->getTemplate()) )
			continue;
		// GeneralsX @bugfix Codex 21/12/2026 Do not conscript a dedicated
		// early raid's transport or crew as a scout while it is mustering.
		if (TheGameLogic->followsAIRules(AI_RULES_RAID_WITHDRAWAL))
		{
			if (obj->isContained() || obj->getAI()->getEnterTarget()) continue;
			if (reservedDemoRaidUnit(obj->getID()) || reservedTechnicalSafety(obj->getID())) continue;
			if (m_player->getSide().startsWith("GLA") &&
			    TheGameLogic->getFrame()<180u*LOGICFRAMES_PER_SECOND)
			{
				const Opening opening=gameOpening();
				const char *name=obj->getTemplate()->getName().str();
				if (opening!=OPENING_NORMAL &&
				    (strstr(name,"VehicleTechnical") ||
				     (opening==OPENING_DEMOLITION_RUSH && strstr(name,"InfantryTerrorist")) ||
				     ((opening==OPENING_ROCKET_RUSH || opening==OPENING_HIJACK_RUSH) && strstr(name,"InfantryTunnelDefender")) ||
				     (opening==OPENING_HIJACK_RUSH && strstr(name,"InfantryHijacker"))))
					continue;
			}
		}

		Bool alreadyScouting = FALSE;
		for( Int slot = 0; slot < MAX_AI_SCOUTS; ++slot )
			if( m_scoutID[ slot ] == obj->getID() )
				alreadyScouting = TRUE;
		if( alreadyScouting )
			continue;

		return obj;
	}
	return nullptr;
}

void AIPlayer::queueScout()
{
	if( scoutInQueue() )
		return;

	Bool canBuildUnits = m_player->getCanBuildUnits();
	m_player->setCanBuildUnits( true );
	const ThingTemplate *tTemplate = cheapestScoutTemplate();
	if( tTemplate != nullptr && m_player->getMoney()->countMoney() >= 2 * (UnsignedInt)tTemplate->calcCostToBuild( m_player ) )
	{
		queueMaverickDefaultTeamUnit( tTemplate );
	}

	m_player->setCanBuildUnits( canBuildUnits );
}

void AIPlayer::countStartIntel( Int *enemies, Int *occupied, Int *unchecked ) const
{
	*enemies = *occupied = *unchecked = 0;
	if( ThePlayerList == nullptr )
		return;

	const Int playerCount = ThePlayerList->getPlayerCount();
	for( Int i = 0; i < playerCount && i < MAX_PLAYER_COUNT; ++i )
	{
		Player *p = ThePlayerList->getNthPlayer( i );
		if( p == nullptr || p == m_player || !p->isPlayerActive() )
			continue;
		if( m_player->getRelationship( p->getDefaultTeam() ) == ENEMIES )
			++(*enemies);
	}

	for( Int startNdx = 0; startNdx < MAX_PLAYER_COUNT; ++startNdx )
	{
		Coord3D there;
		if( !maverickStartPositionLoc( startNdx, &there ) )
			continue;
		if( m_startOccupied[ startNdx ] )
			++(*occupied);
		else if( !m_startChecked[ startNdx ] )
			++(*unchecked);
	}
}

void AIPlayer::updateStartIntel()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	if( m_startIntelFrame != 0 && now < m_startIntelFrame + LOGICFRAMES_PER_SECOND )
		return;
	m_startIntelFrame = now;

	if( ThePlayerList == nullptr )
		return;

	const Int playerCount = ThePlayerList->getPlayerCount();

	for( Int i = 0; i < playerCount && i < MAX_PLAYER_COUNT; ++i )
	{
		Player *p = ThePlayerList->getNthPlayer( i );
		if( p == nullptr || m_playerStartNdx[ i ] >= 0 )
			continue;
		if( p != m_player && m_player->getRelationship( p->getDefaultTeam() ) != ALLIES )
			continue;

		const Int startNdx = p->getMpStartIndex();
		if( startNdx >= 0 && startNdx < MAX_PLAYER_COUNT )
		{
			m_playerStartNdx[ i ] = startNdx;
			m_startChecked[ startNdx ] = TRUE;
		}
	}

	for( Int slot = 0; slot < MAX_AI_SCOUTS; ++slot )
	{
		Object *scout = TheGameLogic->findObjectByID( m_scoutID[ slot ] );
		if( scout == nullptr || scout->isEffectivelyDead() || scout->getControllingPlayer() != m_player )
			continue;

		const Coord3D *at = scout->getPosition();
		Real see = scout->getVisionRange();
		if( see < 1.0f )
			see = 1.0f;

		for( Int startNdx = 0; startNdx < MAX_PLAYER_COUNT; ++startNdx )
		{
			Bool pinned = FALSE;
			for( Int i = 0; i < MAX_PLAYER_COUNT; ++i )
				if( m_playerStartNdx[ i ] == startNdx )
					pinned = TRUE;
			if( m_startChecked[ startNdx ] && (pinned || !m_startOccupied[ startNdx ]) )
				continue;

			Coord3D there;
			if( !maverickStartPositionLoc( startNdx, &there ) )
				continue;

			const Real dx = there.x - at->x;
			const Real dy = there.y - at->y;
			if( dx*dx + dy*dy > see*see )
				continue;

			m_startChecked[ startNdx ] = TRUE;
			m_scoutSeenFrame[ startNdx ] = now;

			for( Int i = 0; i < playerCount && i < MAX_PLAYER_COUNT; ++i )
			{
				Player *p = ThePlayerList->getNthPlayer( i );
				if( p == nullptr || p == m_player || p->getMpStartIndex() != startNdx )
					continue;
				if( m_player->getRelationship( p->getDefaultTeam() ) != ENEMIES )
					continue;

				m_startOccupied[ startNdx ] = TRUE;
				m_playerStartNdx[ i ] = startNdx;
			}
		}
	}

	Int enemies = 0, occupied = 0, unchecked = 0;
	countStartIntel( &enemies, &occupied, &unchecked );
	if( aiStartOccupiedOdds( enemies - occupied, unchecked ) < 1.0f )
		return;

	for( Int startNdx = 0; startNdx < MAX_PLAYER_COUNT; ++startNdx )
	{
		Coord3D there;
		if( m_startChecked[ startNdx ] || !maverickStartPositionLoc( startNdx, &there ) )
			continue;
		m_startChecked[ startNdx ] = TRUE;
		m_startOccupied[ startNdx ] = TRUE;
	}
}

Bool AIPlayer::nextScoutTarget( Int slot, const Coord3D *from, Coord3D *pos )
{
	if( slot < 0 || slot >= MAX_AI_SCOUTS || from == nullptr )
		return FALSE;

	const UnsignedInt now = TheGameLogic->getFrame();

	const UnsignedInt fresh = 25 * LOGICFRAMES_PER_SECOND;
	Int bestNdx = -1;
	Real bestScore = 0.0f;
	Bool bestSearching = FALSE;
	Coord3D bestPos;

	for( Int startNdx = 0; startNdx < MAX_PLAYER_COUNT; ++startNdx )
	{
		Coord3D there;
		if( !maverickStartPositionLoc( startNdx, &there ) )
			continue;

		const Bool searching = !m_startChecked[ startNdx ];
		if( !searching && !m_startOccupied[ startNdx ] )
			continue;
		// GeneralsX @feature ClaudeCode 26/12/2026 Janis (AI_RULES_SAFE_SCOUTS): a known enemy base whose defenses a
		// scout has seen is watched from where it turned back.
		if( !searching && TheGameLogic->followsAIRules( AI_RULES_SAFE_SCOUTS ) )
		{
			if( m_scoutLookoutSet[ startNdx ] )
				there = m_scoutLookout[ startNdx ];
			else if( m_scoutBaseSeen[ startNdx ] )
				continue;
		}

		Bool taken = FALSE;
		for( Int other = 0; other < MAX_AI_SCOUTS; ++other )
			if( other != slot && m_scoutID[ other ] != INVALID_ID && m_scoutTargetFor[ other ] == startNdx )
				taken = TRUE;
		if( taken )
			continue;

		const Real dx = there.x - from->x;
		const Real dy = there.y - from->y;
		const Real dist = WWMath::Sqrtf( dx*dx + dy*dy );

		const Real score = aiScoutScore( now, m_scoutSeenFrame[ startNdx ], dist, fresh );
		if( score <= 0.0f )
			continue;

		if( bestNdx < 0 || (searching && !bestSearching) ||
				(searching == bestSearching && score > bestScore) )
		{
			bestNdx = startNdx;
			bestScore = score;
			bestSearching = searching;
			bestPos = there;
		}
	}

	if( bestNdx < 0 )
		return FALSE;

	m_scoutTargetFor[ slot ] = bestNdx;
	*pos = bestPos;
	return TRUE;
}

void AIPlayer::doScouting()
{
	if( m_player == nullptr || !m_player->isPlayableSide() )
		return;

	updateStartIntel();

	if( --m_scoutTimer > 0 )
		return;
	m_scoutTimer = 2 * LOGICFRAMES_PER_SECOND;

	const UnsignedInt now = TheGameLogic->getFrame();
	const Int me = m_player->getPlayerIndex();

	// GeneralsX @feature fbraz3 01/12/2026 Remember last seen enemy position across Fog of War & trigger ready recon powers
	const Bool hasFoggedSighting = (m_maverickLastEnemyFrame > 0) &&
		(now - m_maverickLastEnemyFrame) <= (UnsignedInt)(90 * LOGICFRAMES_PER_SECOND) &&
		ThePartitionManager->getShroudStatusForPlayer( me, &m_maverickLastEnemyPos ) != CELLSHROUD_CLEAR;
	if( !hasFoggedSighting )
	{
		for( Object *obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject() )
		{
			if( obj->isEffectivelyDead() || obj->isKindOf( KINDOF_PROJECTILE ) )
				continue;
			if( m_player->getRelationship( obj->getTeam() ) == ENEMIES &&
				obj->getShroudedStatus( me ) <= OBJECTSHROUD_PARTIAL_CLEAR && maverickKnowsAbout( obj, me ) )
			{
				if( obj->isKindOf( KINDOF_STRUCTURE ) || obj->isKindOf( KINDOF_CAN_ATTACK ) )
				{
					m_maverickLastEnemyPos = *obj->getPosition();
					m_maverickLastEnemyFrame = now;
					if( obj->isKindOf( KINDOF_CAN_ATTACK ) )
						break;
				}
			}
		}
	}

	// Fire ready map-reveal powers (Spy Satellite, Spy Drone, Radar Van Scan) on fogged threats or unsearched starts
	static const SpecialPowerType kReconPowers[] = { SPECIAL_SPY_SATELLITE, SPECIAL_SPY_DRONE, SPECIAL_RADAR_VAN_SCAN };
	for( Object *obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject() )
	{
		if( obj->isEffectivelyDead() || obj->getControllingPlayer() != m_player )
			continue;
		for( Int p = 0; p < 3; ++p )
		{
			// Keep the satellite available for the Stealth Fighter's approach.
			if (kReconPowers[p] == SPECIAL_SPY_SATELLITE && reservesSatellite(now))
				continue;
			SpecialPowerModuleInterface *mod = obj->findSpecialPowerModuleInterface( kReconPowers[p] );
			if( mod == nullptr || !mod->isReady() )
				continue;
			if (kReconPowers[p] == SPECIAL_RADAR_VAN_SCAN && isMaverickAI() && TheGameLogic->followsAIRules(AI_RULES_SCAN_INVISIBLE_ATTACKERS))
				continue;

			Coord3D reconTarget;
			Bool hasReconTarget = FALSE;
			if( m_maverickLastEnemyFrame > 0 && (now - m_maverickLastEnemyFrame) <= (UnsignedInt)(90 * LOGICFRAMES_PER_SECOND) &&
				ThePartitionManager->getShroudStatusForPlayer( me, &m_maverickLastEnemyPos ) != CELLSHROUD_CLEAR )
			{
				reconTarget = m_maverickLastEnemyPos;
				hasReconTarget = TRUE;
			}
			else
			{
				UnsignedInt oldestSeen = now;
				for( Int startNdx = 0; startNdx < MAX_PLAYER_COUNT; ++startNdx )
				{
					Coord3D there;
					if( !maverickStartPositionLoc( startNdx, &there ) )
						continue;
					if( !m_startChecked[startNdx] || m_startOccupied[startNdx] )
					{
						if( ThePartitionManager->getShroudStatusForPlayer( me, &there ) != CELLSHROUD_CLEAR &&
							(!hasReconTarget || m_scoutSeenFrame[startNdx] < oldestSeen) )
						{
							oldestSeen = m_scoutSeenFrame[startNdx];
							reconTarget = there;
							hasReconTarget = TRUE;
						}
					}
				}
			}
			if( !hasReconTarget )
			{
				for( Object *sup = TheGameLogic->getFirstObject(); sup; sup = sup->getNextObject() )
				{
					if( sup->isEffectivelyDead() )
						continue;
					if( sup->isKindOf( KINDOF_SUPPLY_SOURCE ) &&
						ThePartitionManager->getShroudStatusForPlayer( me, sup->getPosition() ) != CELLSHROUD_CLEAR )
					{
						reconTarget = *sup->getPosition();
						hasReconTarget = TRUE;
						break;
					}
				}
			}
			if( hasReconTarget )
			{
				AIRecord::specialPowerAtLocation(mod, &reconTarget, 0.0f, CMD_FROM_AI );
			}
		}
	}

	Bool ordered = FALSE;
	Bool needScout = FALSE;

	for( Int slot = 0; slot < MAX_AI_SCOUTS; ++slot )
	{
		Object *scout = TheGameLogic->findObjectByID( m_scoutID[ slot ] );
		if (scout && ((TheGameLogic->usesWingCoordination() && scout->getID() == m_capturerID) ||
		    (TheGameLogic->followsAIRules(AI_RULES_SMART_SORTIES) &&
		     (scout->getID() == m_capturerID || isOilCapturer(scout->getID()) || activeCaptureTarget(scout) != INVALID_ID))))
			scout = nullptr;
		if( scout && (scout->isEffectivelyDead() || scout->getControllingPlayer() != m_player || isRadarVan(scout->getTemplate())) )
			scout = nullptr;

		// The scouts are with the rush.
		if( scout == nullptr && m_scoutsJoinedRushAt && !rushIsStalled( m_player ) &&
		    TheGameLogic->followsAIRules( AI_RULES_RUSH_WHOLE_ARMY ) )
			continue;
		if( scout == nullptr )
		{
			m_scoutID[ slot ] = INVALID_ID;
			scout = findScout();
			if( scout )
				m_scoutID[ slot ] = scout->getID();
		}

		if( scout == nullptr )
		{
			needScout = TRUE;
			continue;
		}

		AIUpdateInterface *ai = scout->getAI();
		if( ai == nullptr )
			continue;
		if( TheGameLogic->followsAIRules( AI_RULES_SAFE_SCOUTS ) )
		{
			// A look-out in a building stays there.
			if( scout->isContained() )
				continue;
			if( scoutTurnsBack( scout, slot ) )
			{
				ordered = TRUE;
				continue;
			}
		}
		if( !ai->isIdle() )
			continue;

		Coord3D goal;
		if( nextScoutTarget( slot, scout->getPosition(), &goal ) )
		{
			if( TheGlobalData->m_aiTrace )
				printf( "GX_SCOUT_GO %u %d %d %s %d %d\n", now, me, int( scout->getID() ), scout->getTemplate()->getName().str(),
						int( goal.x ), int( goal.y ) );
			ai->aiMoveToPosition( &goal, CMD_FROM_AI );
			ordered = TRUE;
		}
		else
		{
			// Explore shrouded supply expansions or neutral tech buildings once start positions are checked
			Object *bestExplore = nullptr;
			Real bestDistSqr = 0.0f;
			const Coord3D *sPos = scout->getPosition();
			for( Object *sup = TheGameLogic->getFirstObject(); sup; sup = sup->getNextObject() )
			{
				if( sup->isEffectivelyDead() )
					continue;
				if( !sup->isKindOf( KINDOF_SUPPLY_SOURCE ) && !sup->isKindOf( KINDOF_TECH_BUILDING ) )
					continue;
				if( ThePartitionManager->getShroudStatusForPlayer( me, sup->getPosition() ) != CELLSHROUD_SHROUDED )
					continue;
				const Real d = sqr( sup->getPosition()->x - sPos->x ) + sqr( sup->getPosition()->y - sPos->y );
				if( bestExplore == nullptr || d < bestDistSqr )
				{
					bestExplore = sup;
					bestDistSqr = d;
				}
			}
			if( bestExplore != nullptr )
			{
				goal = *bestExplore->getPosition();
				ai->aiMoveToPosition( &goal, CMD_FROM_AI );
				ordered = TRUE;
			}
		}
	}

	if( needScout )
		queueScout();

	if( ordered )
		m_scoutTimer = 12 * LOGICFRAMES_PER_SECOND;
}

// GeneralsX @feature ClaudeCode 26/12/2026 Janis (AI_RULES_SAFE_SCOUTS): the first Tank Hunter on Tournament Desert
// walked on into the Stinger site it could see. A ground scout that sees an enemy defense that could reach it soon
// turns back: into an empty civilian building close by, one it can shoot the defense from first, else home. The
// building is remembered as the look-out for the start it was sent to.
Bool AIPlayer::scoutTurnsBack( Object *scout, Int slot )
{
	if( scout->isKindOf( KINDOF_AIRCRAFT ) )
		return FALSE;
	const Int me = m_player->getPlayerIndex();
	const Coord3D &at = *scout->getPosition();
	const Object *defense = nullptr;
	Real reach = 0.0f, nearest = 0.0f;
	for( Object *e = TheGameLogic->getFirstObject(); e; e = e->getNextObject() )
	{
		if( e->isEffectivelyDead() || !e->isKindOf( KINDOF_STRUCTURE ) || m_player->getRelationship( e->getTeam() ) != ENEMIES ||
				!maverickKnowsAbout( e, me ) )
			continue;
		const Real r = maverickThreatReach( e, at );
		const Real d = WWMath::Sqrtf( sqr( e->getPosition()->x - at.x ) + sqr( e->getPosition()->y - at.y ) );
		if( r <= 0.0f || d > r + 150.0f || (defense && d - r >= nearest - reach) )
			continue;
		defense = e;
		reach = r;
		nearest = d;
	}
	if( defense == nullptr )
		return FALSE;

	// An empty civilian building nearby: best one the scout can hit the defense from (Janis: inside, a rocket soldier
	// has the better of a Stinger Site), else one out of the defense's reach to watch from.
	const Coord3D &from = *defense->getPosition();
	const Bool canHit = scout->getAbleToAttackSpecificObject( ATTACK_NEW_TARGET, defense, CMD_FROM_AI ) == ATTACKRESULT_POSSIBLE;
	const Real scoutRange = maverickAttackRange( scout );
	Object *shelter = nullptr;
	Bool shelterFires = FALSE;
	Real shelterDist = 0.0f;
	for( Object *b = TheGameLogic->getFirstObject(); b; b = b->getNextObject() )
	{
		ContainModuleInterface *contain = b->getContain();
		if( !contain || !contain->isGarrisonable() || !b->isKindOf( KINDOF_STRUCTURE ) || b->isEffectivelyDead() ||
				contain->getContainCount() > 0 || !contain->isValidContainerFor( scout, TRUE ) )
			continue;
		const AsciiString &side = b->getTemplate()->getDefaultOwningSide();
		if( !side.isEmpty() && side.compareNoCase( "Civilian" ) )
			continue;
		const Coord3D &p = *b->getPosition();
		const Real d = sqr( p.x - at.x ) + sqr( p.y - at.y );
		if( d > sqr( 450.0f ) )
			continue;
		const Real toDefense = sqr( p.x - from.x ) + sqr( p.y - from.y );
		const Bool fires = canHit && toDefense <= sqr( scoutRange + b->getGeometryInfo().getBoundingCircleRadius() );
		if( !fires && toDefense <= sqr( reach + 60.0f ) )
			continue;
		if( shelter == nullptr || (fires && !shelterFires) || (fires == shelterFires && d < shelterDist) )
		{
			shelter = b;
			shelterFires = fires;
			shelterDist = d;
		}
	}

	// No building: home, and no more trips to this base (Janis).
	const Int target = m_scoutTargetFor[ slot ];
	Coord3D lookout = m_baseCenter;
	if( shelter )
	{
		lookout = *shelter->getPosition();
		scout->getAI()->aiEnter( shelter, CMD_FROM_AI );
		if( target >= 0 && target < MAX_PLAYER_COUNT && !m_scoutLookoutSet[ target ] )
		{
			m_scoutLookout[ target ] = lookout;
			m_scoutLookoutSet[ target ] = TRUE;
		}
	}
	else
	{
		scout->getAI()->aiMoveToPosition( &lookout, CMD_FROM_AI );
		if( target >= 0 && target < MAX_PLAYER_COUNT && !m_scoutLookoutSet[ target ] )
			m_scoutBaseSeen[ target ] = TRUE;
	}
	if( TheGlobalData->m_aiTrace )
		printf( "GX_SCOUT_TURN %u %d %d %s %s %d %d %s%s\n", TheGameLogic->getFrame(), me, int( scout->getID() ),
				scout->getTemplate()->getName().str(), defense->getTemplate()->getName().str(), int( lookout.x ), int( lookout.y ),
				shelter ? shelter->getTemplate()->getName().str() : "home", shelterFires ? " fires" : "" );
	return TRUE;
}

// Pathfinders stay invisible while they shoot. A player sees where the shots come from.
void AIPlayer::noteInvisibleAttack(const Object *victim, ObjectID attacker)
{
	if (!TheGameLogic->followsAIRules(AI_RULES_SCAN_INVISIBLE_ATTACKERS) || !victim || !m_player->getSide().startsWith("GLA"))
		return;
	const Object *enemy = TheGameLogic->findObjectByID(attacker);
	if (!enemy || enemy->isEffectivelyDead() || enemy->isKindOf(KINDOF_STRUCTURE) || enemy->isKindOf(KINDOF_AIRCRAFT) ||
	    m_player->getRelationship(enemy->getTeam()) != ENEMIES || !enemy->testStatus(OBJECT_STATUS_STEALTHED) ||
	    enemy->testStatus(OBJECT_STATUS_DETECTED))
		return;
	const UnsignedInt now = TheGameLogic->getFrame();
	if (m_invisibleShotFrame == 0 || now >= m_invisibleShotFrame + LOGICFRAMES_PER_SECOND)
		++m_invisibleAttacks;
	m_invisibleShotFrom = *enemy->getPosition();
	m_invisibleShotFrame = now;
}

// Scans the spot an invisible enemy shot from in the last seconds, and sends idle units near it at what shows up.
void AIPlayer::scanInvisibleAttackers()
{
	const UnsignedInt now = TheGameLogic->getFrame();
	const Int me = m_player->getPlayerIndex();
	if (!TheGameLogic->followsAIRules(AI_RULES_SCAN_INVISIBLE_ATTACKERS) || !isMaverickAI() || !m_player->getSide().startsWith("GLA") ||
	    TheGameLogic->isInSinglePlayerGame() || (now + 5 * me) % LOGICFRAMES_PER_SECOND != 11)
		return;
	if (m_invisibleAttacks > 0 && now % (60u * LOGICFRAMES_PER_SECOND) < LOGICFRAMES_PER_SECOND)
		--m_invisibleAttacks;
	Object *van = nullptr;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || o->isEffectivelyDead())
			continue;
		const BodyModuleInterface *body = o->getBodyModule();
		const DamageInfo *hit = body ? body->getLastDamageInfo() : nullptr;
		if (hit && body->getLastDamageTimestamp() && *body->getLastDamageTimestamp() + LOGICFRAMES_PER_SECOND > now)
			noteInvisibleAttack(o, hit->in.m_sourceID);
		SpecialPowerModuleInterface *scan = van ? nullptr : o->findSpecialPowerModuleInterface(SPECIAL_RADAR_VAN_SCAN);
		if (scan && scan->isReady())
			van = o;
	}
	if (m_invisibleShotFrame == 0 || now > m_invisibleShotFrame + 12u * LOGICFRAMES_PER_SECOND)
		return;
	if (van && now <= m_invisibleShotFrame + 4u * LOGICFRAMES_PER_SECOND)
	{
		AIRecord::specialPowerAtLocation(van->findSpecialPowerModuleInterface(SPECIAL_RADAR_VAN_SCAN), &m_invisibleShotFrom, 0.0f, CMD_FROM_AI);
		m_invisibleScanFrame = now;
		if (TheGlobalData->m_aiTrace)
			printf("GX_STEALTH_SCAN %u %d %.0f %.0f %d\n", now, me, m_invisibleShotFrom.x, m_invisibleShotFrom.y, m_invisibleAttacks);
	}
	// Only what a scan shows, for the 10 seconds it lasts.
	if (m_invisibleScanFrame == 0 || now > m_invisibleScanFrame + 10u * LOGICFRAMES_PER_SECOND)
		return;
	Object *shown = nullptr;
	for (Object *o = TheGameLogic->getFirstObject(); o && !shown; o = o->getNextObject())
		if (!o->isEffectivelyDead() && o->testStatus(OBJECT_STATUS_STEALTHED) && o->testStatus(OBJECT_STATUS_DETECTED) &&
		    m_player->getRelationship(o->getTeam()) == ENEMIES && wingDist(*o->getPosition(), m_invisibleShotFrom) < sqr(150.0f))
			shown = o;
	Int sent = 0;
	for (Object *o = TheGameLogic->getFirstObject(); shown && o && sent < 6; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || o->isEffectivelyDead() || o->isContained() || o->isKindOf(KINDOF_STRUCTURE) ||
		    !o->isKindOf(KINDOF_CAN_ATTACK) || !maverickTakesOrders(o) || !o->getAI() || !o->getAI()->isIdle() || o->isKindOf(KINDOF_DOZER) ||
		    o->isKindOf(KINDOF_HARVESTER) || wingDist(*o->getPosition(), *shown->getPosition()) > sqr(500.0f) ||
		    o->getAbleToAttackSpecificObject(ATTACK_NEW_TARGET, shown, CMD_FROM_AI) < ATTACKRESULT_POSSIBLE_AFTER_MOVING)
			continue;
		o->getAI()->aiAttackObject(shown, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI);
		++sent;
	}
	if (sent > 0 && TheGlobalData->m_aiTrace)
		printf("GX_STEALTH_SHOWN %u %d %s %d\n", now, me, shown->getTemplate()->getName().str(), sent);
}
