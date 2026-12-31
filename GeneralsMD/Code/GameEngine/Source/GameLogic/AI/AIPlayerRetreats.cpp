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

// AIPlayerRetreats.cpp ////////////////////////////////////////////////////////////////////////
// Retreats, healing, captures and hijacks.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"
#include "GameLogic/Locomotor.h"

using namespace MaverickAI;

namespace
{
// A stealthy Hijacker keeps this far from known stealth detectors.
const Real HIJACK_DETECTOR_GAP = 350.0f;
}


void AIPlayer::doRetreats()
{
	if( m_player == nullptr || !m_player->isPlayableSide() || !m_baseCenterSet )
		return;

	if( --m_retreatTimer > 0 )
		return;
	m_retreatTimer = 2 * LOGICFRAMES_PER_SECOND;

	if( !m_influence.isBuilt() )
		rebuildInfluence();

	const Real homeRadiusSqr = sqr( m_baseRadius * 1.3f );
	const Bool baseUnderAttack = m_influence.enemyAt( m_baseCenter.x, m_baseCenter.y ) > m_influence.friendAt( m_baseCenter.x, m_baseCenter.y ) * 0.5f;

	// GeneralsX @feature fbraz3 01/12/2026 Garrison empty defensive bunkers/firebases near base
	for( Object *emptyGarrison = TheGameLogic->getFirstObject(); emptyGarrison; emptyGarrison = emptyGarrison->getNextObject() )
	{
		// GeneralsX @feature Codex 21/12/2026 Occupy useful neutral garrisons rather than destroy them.
		const Bool neutral = TheGameLogic->followsAIRules(AI_RULES_SMART_SORTIES) &&
		    emptyGarrison->getControllingPlayer() != m_player &&
		    m_player->getRelationship(emptyGarrison->getTeam()) == NEUTRAL;
		if( emptyGarrison->isEffectivelyDead() || (emptyGarrison->getControllingPlayer() != m_player && !neutral) )
			continue;
		if( !emptyGarrison->isKindOf( KINDOF_STRUCTURE ) || emptyGarrison->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION ) || emptyGarrison->testStatus( OBJECT_STATUS_SOLD ) )
			continue;
		ContainModuleInterface *contain = emptyGarrison->getContain();
		const Bool rockets = TheGameLogic->usesWingFormation() && m_wingRole == WingFlank &&
		    strstr(emptyGarrison->getTemplate()->getName().str(), "ChinaBunker");
		if( contain == nullptr || contain->isTunnelContain() || contain->getContainMax() <= 0 ||
		    contain->getContainCount() >= (rockets ? min(3, Int(contain->getContainMax())) : 1) )
			continue;
		if (neutral)
		{
			if (!contain->isGarrisonable() || !maverickKnowsAbout(emptyGarrison, m_player->getPlayerIndex())) continue;
			Real ours, theirs;
			localGroundPower(m_player, *emptyGarrison->getPosition(), 500.0f, &ours, &theirs);
			if (ours < max(500.0f, theirs) || (m_wingRole != WingFlank && wingDist(*emptyGarrison->getPosition(), m_baseCenter) > sqr(1200.0f))) continue;
		}
		else if (wingDist(*emptyGarrison->getPosition(), m_baseCenter) > (rockets ? sqr(880.0f) : homeRadiusSqr))
			continue;

		Object *bestInf = nullptr;
		Real bestInfSqr = sqr( rockets ? 820.0f : 450.0f );
		Int availableRockets = 0;
		for( Object *obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject() )
		{
			if( obj->isEffectivelyDead() || obj->isContained() || obj->getControllingPlayer() != m_player )
				continue;
			if( !obj->isKindOf( KINDOF_INFANTRY ) || obj->isKindOf( KINDOF_DOZER ) )
				continue;
			if( obj->getID() == m_capturerID || obj->getID() == m_hijackerID || obj->getID() == m_scoutID[0] || obj->getID() == m_scoutID[1] )
				continue;
			if (TheGameLogic->followsAIRules(AI_RULES_SMART_SORTIES) && (isOilCapturer(obj->getID()) || activeCaptureTarget(obj) != INVALID_ID)) continue;
			if (neutral && (isOilCapturer(obj->getID()) || obj->findSpecialPowerModuleInterface(SPECIAL_BLACKLOTUS_CAPTURE_BUILDING) ||
			    strstr(obj->getTemplate()->getName().str(), "Terrorist"))) continue;
			AIUpdateInterface *infAI = obj->getAI();
			if (rockets)
			{
				if (!strstr(obj->getTemplate()->getName().str(), "InfantryTankHunter"))
					continue;
				++availableRockets;
			}
			if( infAI == nullptr || !infAI->isIdle() || (infAI->getMoodMatrixValue() & MM_Mood_Sleep) != 0 || !contain->isValidContainerFor( obj, TRUE ) )
				continue;
			const Real d = sqr( obj->getPosition()->x - emptyGarrison->getPosition()->x ) + sqr( obj->getPosition()->y - emptyGarrison->getPosition()->y );
			if (neutral)
			{
				Coord3D approach = maverickComputeOffsetToward(*emptyGarrison->getPosition(), *obj->getPosition(), 60.0f);
				if (!TheAI->pathfinder()->clientSafeQuickDoesPathExist(infAI->getLocomotorSet(), obj->getPosition(), &approach)) continue;
			}
			if( d < bestInfSqr )
			{
				bestInf = obj;
				bestInfSqr = d;
			}
		}
		if (rockets && !bestInf && availableRockets < 3 && TheGameLogic->getFrame() >= m_nextBunkerOrder &&
		    m_player->getMoney()->countMoney() >= 1500 && !TheGameLogic->isNoRushEconomyPhase())
		{
			m_nextBunkerOrder = TheGameLogic->getFrame() + 20 * LOGICFRAMES_PER_SECOND;
			queueRushUnit("InfantryTankHunter");
		}
		if( bestInf != nullptr )
		{
			bestInf->getAI()->aiEnter( emptyGarrison, CMD_FROM_AI );
			break;
		}
	}

	// GeneralsX @feature fbraz3 01/12/2026 Mod-safe support-aware retreat routing (Tunnel, Speaker/AutoHeal, War Factory)
	for( Player::PlayerTeamList::const_iterator t = m_player->getPlayerTeams()->begin(); t != m_player->getPlayerTeams()->end(); ++t )
	{
		const TeamTemplateInfo *info = (*t)->getTemplateInfo();
		if( info && (info->m_isBaseDefense || info->m_isPerimeterDefense) )
			continue;

		for( DLINK_ITERATOR<Team> iter = (*t)->iterate_TeamInstanceList(); !iter.done(); iter.advance() )
		{
			Team *team = iter.cur();
			if( team == nullptr )
				continue;

			for( DLINK_ITERATOR<Object> objIter = team->iterate_TeamMemberList(); !objIter.done(); objIter.advance() )
			{
				Object *unit = objIter.cur();
				if( unit == nullptr || unit->isEffectivelyDead() || unit->isContained() || !maverickTakesOrders( unit ) )
					continue;
				if( unit->isKindOf( KINDOF_STRUCTURE ) || unit->isKindOf( KINDOF_DOZER ) || unit->isKindOf( KINDOF_HARVESTER ) || unit->isKindOf( KINDOF_AIRCRAFT ) )
					continue;
				if (reservedDemoRaidUnit(unit->getID())) continue;
				if( unit->getID() == m_capturerID || unit->getID() == m_hijackerID )
					continue;
				// From AI_RULES_FINISH_CAPTURES a hurt soldier capturing a building is not called home (Janis).
				if (TheGameLogic->followsAIRules(AI_RULES_FINISH_CAPTURES) && (isOilCapturer(unit->getID()) || activeCaptureTarget(unit) != INVALID_ID))
					continue;
				if (isBlastTank(unit->getID()) || isAmbushTank(unit->getID()))
					continue;
				AIUpdateInterface *ai = unit->getAI();
				BodyModuleInterface *body = unit->getBodyModule();
				if( ai == nullptr || body == nullptr )
					continue;

				const Real maxHp = body->getMaxHealth();
				if( maxHp <= 0.0f )
					continue;
				const Real hpRatio = WWMath::Div_Safe( body->getHealth(), maxHp, 1.0f );
				const Coord3D *pos = unit->getPosition();

				// Heal-hold hysteresis: keep wounded units resting near a safe healing hub until 70% HP
				if( hpRatio < 0.70f && !baseUnderAttack && m_influence.enemyAt( pos->x, pos->y ) <= 0.0f )
				{
					Bool nearSafeHealer = FALSE;
					for( Object *hub = TheGameLogic->getFirstObject(); hub; hub = hub->getNextObject() )
					{
						if( hub == unit || !maverickIsSafeHub( hub, m_influence ) )
							continue;
						const Relationship rel = m_player->getRelationship( hub->getTeam() );
						if( hub->getControllingPlayer() != m_player && rel != ALLIES )
							continue;
						const Real distSqr = sqr( hub->getPosition()->x - pos->x ) + sqr( hub->getPosition()->y - pos->y );
						Bool inHealRange = FALSE;
						if( maverickCanAutoHealUnit( hub, unit ) )
						{
							static const NameKeyType key_AutoHealBehavior = NAMEKEY( "AutoHealBehavior" );
							const AutoHealBehavior *ahb = (const AutoHealBehavior *)hub->findUpdateModule( key_AutoHealBehavior );
							if( ahb && ahb->getHealModuleData() && distSqr <= sqr( ahb->getHealModuleData()->m_radius ) )
								inHealRange = TRUE;
						}
						if( !inHealRange && maverickHasPropagandaBehavior( hub ) )
						{
							static const NameKeyType key_PropagandaTowerBehavior = NAMEKEY( "PropagandaTowerBehavior" );
							const PropagandaTowerBehavior *ptb = (const PropagandaTowerBehavior *)hub->findUpdateModule( key_PropagandaTowerBehavior );
							if( ptb && ptb->getPropagandaModuleData() && distSqr <= sqr( ptb->getPropagandaModuleData()->m_scanRadius ) )
								inHealRange = TRUE;
						}
						if( !inHealRange && (hub->getControllingPlayer() == m_player) && unit->isKindOf( KINDOF_VEHICLE ) &&
							(hub->isKindOf( KINDOF_FS_WARFACTORY ) || hub->isKindOf( KINDOF_REPAIR_PAD )) &&
							distSqr <= sqr( 160.0f ) )
						{
							inHealRange = TRUE;
						}
						if( inHealRange )
						{
							nearSafeHealer = TRUE;
							break;
						}
					}
					if( nearSafeHealer )
					{
						if( dockForRepairs( unit ) )
							continue;
						if( ai->isMoving() )
							ai->aiIdle( CMD_FROM_AI );
						continue;
					}
				}

				if( sqr( pos->x - m_baseCenter.x ) + sqr( pos->y - m_baseCenter.y ) <= homeRadiusSqr )
					continue;

				const Bool isVeteran = unit->getVeterancyLevel() >= LEVEL_VETERAN;
				const Bool outnumbered = m_influence.enemyAt( pos->x, pos->y ) > m_influence.friendAt( pos->x, pos->y ) * 1.5f;

				const Bool preserve = TheGameLogic->usesTeamStrategy();
				const Bool valuable = isVeteran || (preserve && unit->getTemplate()->calcCostToBuild(m_player) >= 1200);
				if( (valuable && hpRatio < (preserve ? 0.55f : 0.35f)) || (outnumbered && hpRatio < (preserve ? 0.45f : 0.25f)) )
				{
					m_strategy = "Retreating for repairs";
					Object *bestTunnel = nullptr;
					Real bestTunnelSqr = 0.0f;
					Object *bestHeal = nullptr;
					Real bestHealSqr = 0.0f;
					Object *bestFactory = nullptr;
					Real bestFactorySqr = 0.0f;

					for( Object *hub = TheGameLogic->getFirstObject(); hub; hub = hub->getNextObject() )
					{
						if( hub == unit || !maverickIsSafeHub( hub, m_influence ) )
							continue;
						const Bool mine = (hub->getControllingPlayer() == m_player);
						const Relationship rel = m_player->getRelationship( hub->getTeam() );
						if( !mine && rel != ALLIES )
							continue;

						const Real d = sqr( hub->getPosition()->x - pos->x ) + sqr( hub->getPosition()->y - pos->y );
						// An ambulance farther off drives on with the Humvees at the front.
						if( TheGameLogic->followsAIRules( AI_RULES_FIELD_REPAIRS ) && unit->isKindOf( KINDOF_VEHICLE ) && maverickIsMobileHealer( hub ) && d > sqr( 400.0f ) )
							continue;
						if( mine && hub->isKindOf( KINDOF_STRUCTURE ) && hub->getContain() && hub->getContain()->isTunnelContain() &&
							hub->getContain()->isValidContainerFor( unit, TRUE ) )
						{
							if( bestTunnel == nullptr || d < bestTunnelSqr )
							{
								bestTunnel = hub;
								bestTunnelSqr = d;
							}
						}
						else if( maverickHasPropagandaBehavior( hub ) || maverickCanAutoHealUnit( hub, unit ) )
						{
							if( bestHeal == nullptr || d < bestHealSqr )
							{
								bestHeal = hub;
								bestHealSqr = d;
							}
						}
						else if( mine && unit->isKindOf( KINDOF_VEHICLE ) && (hub->isKindOf( KINDOF_FS_WARFACTORY ) || hub->isKindOf( KINDOF_REPAIR_PAD )) )
						{
							if( bestFactory == nullptr || d < bestFactorySqr )
							{
								bestFactory = hub;
								bestFactorySqr = d;
							}
						}
					}

					const Object *dest = bestTunnel ? bestTunnel : bestHeal ? bestHeal : bestFactory;
					if( TheGlobalData->m_aiTrace )
						traceRepairTrip( unit, dest ? *dest->getPosition() : m_baseCenter );
					// GeneralsX @feature ClaudeCode 19/12/2026 Janis: the way back goes round the known guns (AIPlayerSafeRoutes.cpp).
					Coord3D way;
					if( bestTunnel != nullptr && TheGameLogic->followsAIRules( AI_RULES_SAFE_ROUTES ) &&
						detourWaypoint( unit, *bestTunnel->getPosition(), FALSE, &way ) )
						routeMove( unit, *bestTunnel->getPosition() );
					else if( bestTunnel != nullptr )
						ai->aiEnter( bestTunnel, CMD_FROM_AI );
					else if( bestHeal != nullptr )
						routeMove( unit, *bestHeal->getPosition() );
					else if( bestFactory != nullptr )
						routeMove( unit, *bestFactory->getPosition() );
					else
						routeMove( unit, m_baseCenter );
				}
			}
		}
	}
}

// Parked beside the War Factory nothing is repaired: a vehicle has to dock.
Bool AIPlayer::dockForRepairs(Object *unit) const
{
	if (!TheGameLogic->followsAIRules(AI_RULES_FIELD_REPAIRS) || TheGameLogic->isInSinglePlayerGame() || !unit->isKindOf(KINDOF_VEHICLE))
		return FALSE;
	AIUpdateInterface *ai = unit->getAI();
	if (ai->isSteered() || ai->getAIStateType() == AI_DOCK)
		return TRUE;
	Object *depot = repairDepotNear(unit, 200.0f);
	if (!depot)
		return FALSE;
	ai->aiGetRepaired(depot, CMD_FROM_AI);
	if (TheGlobalData->m_aiTrace)
		printf("GX_REPAIR_DOCK %u %d %d %s\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), int(unit->getID()), unit->getTemplate()->getName().str());
	return TRUE;
}

const ThingTemplate *AIPlayer::cheapestCapturerTemplate(Bool evenIfBusy)
{
	if( TheControlBar == nullptr )
		return nullptr;

	const ThingTemplate *best = nullptr;
	Int bestCost = 0;
	for( const ThingTemplate *t = TheThingFactory->firstTemplate(); t; t = t->friend_getNextTemplate() )
	{
		if( !t->isKindOf( KINDOF_INFANTRY ) || t->isKindOf( KINDOF_DOZER ) || !m_player->canBuild( t ) )
			continue;
		const Int cost = t->calcCostToBuild( m_player );
		if( cost <= 0 || (best != nullptr && cost >= bestCost) )
			continue;
		const CommandSet *set = TheControlBar->findCommandSet( t->friend_getCommandSetString() );
		if( set == nullptr )
			continue;
		Bool canCapture = FALSE;
		for( Int i = 0; i < MAX_COMMANDS_PER_SET; ++i )
		{
			const CommandButton *button = set->getCommandButton( i );
			if( button == nullptr || button->getCommandType() != GUI_COMMAND_SPECIAL_POWER )
				continue;
			const SpecialPowerTemplate *power = button->getSpecialPowerTemplate();
			if( power && power->getSpecialPowerType() == SPECIAL_INFANTRY_CAPTURE_BUILDING )
			{
				canCapture = TRUE;
				break;
			}
		}
		if( canCapture && (findMaverickUnitFactory( t ) != nullptr || (evenIfBusy && findFactory( t, TRUE ) != nullptr)) )
		{
			best = t;
			bestCost = cost;
		}
	}
	return best;
}

void AIPlayer::doCapture()
{
	if( m_player == nullptr || !m_player->isPlayableSide() || !m_baseCenterSet )
		return;

	if( --m_captureTimer > 0 )
		return;
	m_captureTimer = (m_wingRole==WingFlank ? 2 : 5) * LOGICFRAMES_PER_SECOND;

	Object *capturer = TheGameLogic->findObjectByID( m_capturerID );
	if( capturer && (capturer->isEffectivelyDead() || capturer->getControllingPlayer() != m_player ||
		(m_wingRole==WingFlank && capturer->isContained())) )
		capturer = nullptr;
	if( capturer == nullptr )
	{
		m_capturerID = INVALID_ID;
		Team *defTeam = m_player->getDefaultTeam();
		if( defTeam )
		{
			for( DLINK_ITERATOR<Object> iter = defTeam->iterate_TeamMemberList(); !iter.done(); iter.advance() )
			{
				Object *obj = iter.cur();
				if( obj && !obj->isEffectivelyDead() && obj->getAI() && !isOilCapturer( obj->getID() ) &&
					(m_wingRole!=WingFlank || !obj->isContained()) &&
					obj->findSpecialPowerModuleInterface( SPECIAL_INFANTRY_CAPTURE_BUILDING ) != nullptr )
				{
					capturer = obj;
					m_capturerID = obj->getID();
					break;
				}
			}
		}
	}

	const Bool secureOil = TheGameLogic->usesWingCoordination() && m_wingRole == WingFlank;
	const Bool smart = TheGameLogic->followsAIRules(AI_RULES_SMART_SORTIES);
	if ((secureOil || smart) && capturer)
	{
		for (auto &id : m_scoutID)
			if (id == capturer->getID())
				id = INVALID_ID;
	}
	// Find nearest visible neutral tech building
	const Int me = m_player->getPlayerIndex();
	Object *target = nullptr;
	Real bestDistSqr = 0.0f;
	for( Object *obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject() )
	{
		if( obj->isEffectivelyDead() || !obj->isKindOf( KINDOF_TECH_BUILDING ) || obj->isKindOf( KINDOF_IMMUNE_TO_CAPTURE ) )
			continue;
		if (smart && (!obj->isKindOf(KINDOF_CAPTURABLE) || captureTargetClaimed(obj, capturer, m_player))) continue;
		if( m_player->getRelationship( obj->getTeam() ) == ALLIES || obj->getControllingPlayer() == m_player )
			continue;
		if( !maverickKnowsAbout( obj, me ) )
			continue;
		if (TheGameLogic->followsAIRules(AI_RULES_CAPTURE_OWN_SIDE) && m_wingRole != WingFlank && !isOnOwnSide(*obj->getPosition()))
			continue;
		if (smart && capturer && capturer->getAI())
		{
			Coord3D approach = maverickComputeOffsetToward(*obj->getPosition(), *capturer->getPosition(), 75.0f);
			if (!TheAI->pathfinder()->clientSafeQuickDoesPathExist(capturer->getAI()->getLocomotorSet(), capturer->getPosition(), &approach)) continue;
		}
		const Bool laneOil=m_wingRole==WingFlank && wingDist(*obj->getPosition(),m_wingOil)<sqr(480.0f);
		if (!smart && secureOil && obj->getTemplate()->getName() != "TechOilDerrick")
			continue;
		// The oil capturers take the derricks.
		if (playsOil() && obj->getTemplate()->getName() == "TechOilDerrick")
			continue;
		if (!smart && TheGameLogic->usesWingSupport() && m_wingRole == WingFlank && !laneOil)
			continue;
		const Real d = m_wingRole==WingFlank ?
			wingDist(*obj->getPosition(),capturer ? *capturer->getPosition() : m_baseCenter) + (laneOil ? 0 : sqr(5000.0f)) :
			sqr( obj->getPosition()->x - m_baseCenter.x ) + sqr( obj->getPosition()->y - m_baseCenter.y );
		if( target == nullptr || d < bestDistSqr )
		{
			target = obj;
			bestDistSqr = d;
		}
	}

	if( target == nullptr )
		return;

	if( capturer == nullptr )
	{
		if( !scoutInQueue() )
		{
			Bool canBuildUnits = m_player->getCanBuildUnits();
			m_player->setCanBuildUnits( true );
			const ThingTemplate *tmpl = cheapestCapturerTemplate();
			if( tmpl && m_player->getMoney()->countMoney() >= 2 * (UnsignedInt)tmpl->calcCostToBuild( m_player ) )
			{
				queueMaverickDefaultTeamUnit( tmpl );
			}
			m_player->setCanBuildUnits( canBuildUnits );
		}
		return;
	}

	AIUpdateInterface *ai = capturer->getAI();
	// GeneralsX @feature Codex 21/12/2026 Capturers may reclaim any reachable tech structure.
	const Bool reclaim = smart || (TheGameLogic->usesWingSupport() && m_wingRole == WingFlank);
	if (!ai || capturer->testStatus(OBJECT_STATUS_IS_USING_ABILITY))
		return;
	// A second order resets the facing and unpack timers, even while the
	// ability has not set IS_USING_ABILITY yet. Let it finish approaching.
	if (secureOil || smart)
	{
		auto capture = capturer->findSpecialAbilityUpdate(SPECIAL_INFANTRY_CAPTURE_BUILDING);
		if (capture && capture->isActive())
			return;
	}
	else if (!ai->isIdle() && (!reclaim || !ai->getCurrentVictim()) && (m_wingRole != WingFlank || ai->isMoving()))
		return;

	static const AsciiString captureUpgradeName( "Upgrade_InfantryCaptureBuilding" );
	const UpgradeTemplate *captureUpgrade = TheUpgradeCenter->findUpgrade( captureUpgradeName );
	SpecialPowerModuleInterface *mod = capturer->findSpecialPowerModuleInterface( SPECIAL_INFANTRY_CAPTURE_BUILDING );
	if( mod && captureUpgrade && mod->getPercentReady() < 1.0f && !m_player->hasUpgradeComplete( captureUpgrade ) )
	{
		buildUpgrade( captureUpgradeName );
		if (secureOil && !ai->isMoving() && wingDist(*capturer->getPosition(), *target->getPosition()) > sqr(180.0f))
			ai->aiMoveToPosition(target->getPosition(), CMD_FROM_AI);
		return;
	}

	if( mod && TheActionManager->canCaptureBuilding( capturer, target, CMD_FROM_AI ) )
	{
		// A completed approach can leave a stale goal while the infantry is idle.
		// Issue the capture at the derrick even if the path already ended there.
		AIRecord::specialPowerAtObject(mod, target, 0);
	}
	else
		ai->aiMoveToObject( target, CMD_FROM_AI );
}

void AIPlayer::doHijack()
{
	if( m_player == nullptr || !m_player->isPlayableSide() || !m_baseCenterSet )
		return;

	if( --m_hijackTimer > 0 )
		return;
	const Bool walking=useWalkingHijack() && TheGameLogic->getFrame()<(TheGameLogic->followsAIRules(AI_RULES_HIJACK_EXPANSION)?300u:210u)*LOGICFRAMES_PER_SECOND;
	// The base raid decides every second.
	m_hijackTimer = (walking || stealthDozerRaid() ? 1 : 5) * LOGICFRAMES_PER_SECOND;
	m_stolenPlantHold = 0;

	// Leave the early opening's Hijacker available for the transport.
	// Once the opening closes, ordinary interception resumes.
	if (!walking && TheGameLogic->followsAIRules(AI_RULES_RAID_MUSTER) &&
	    TheGameLogic->getFrame() <= 180u * LOGICFRAMES_PER_SECOND &&
	    gameOpening() == OPENING_HIJACK_RUSH &&
	    (!TheGameLogic->followsAIRules(AI_RULES_HIJACK_RETREAT) ||
	     TheGameLogic->getFrame() >= m_raidAbortUntil || m_raidAbortRide != INVALID_ID))
	{
		m_hijackerID = INVALID_ID;
		return;
	}

	Object *thief = TheGameLogic->findObjectByID( m_hijackerID );
	if( thief && (thief->isEffectivelyDead() || thief->getControllingPlayer() != m_player) )
		thief = nullptr;
	if( thief == nullptr )
	{
		m_hijackerID = INVALID_ID;
		Team *defTeam = m_player->getDefaultTeam();
		if( defTeam )
		{
			for( DLINK_ITERATOR<Object> iter = defTeam->iterate_TeamMemberList(); !iter.done(); iter.advance() )
			{
				Object *obj = iter.cur();
				if( obj && !obj->isEffectivelyDead() && obj->getAI() && obj->isKindOf( KINDOF_INFANTRY ) &&
					strstr( obj->getTemplate()->getName().str(), "Hijacker" ) != nullptr &&
					!(obj->isContained() && TheGameLogic->followsAIRules( AI_RULES_TECHNICAL_RAIDS )) )
				{
					thief = obj;
					m_hijackerID = obj->getID();
					break;
				}
			}
		}
	}

	if( thief == nullptr )
		return;
	hijackWith( thief, walking );
	if( !TheGameLogic->followsAIRules( AI_RULES_STEALTH_HIJACKERS ) || !isMaverickAI() || m_player->getSide() != "GLAStealthGeneral" )
		return;
	Team *defTeam = m_player->getDefaultTeam();
	for( DLINK_ITERATOR<Object> iter = defTeam->iterate_TeamMemberList(); !iter.done(); iter.advance() )
	{
		Object *obj = iter.cur();
		if( obj && obj != thief && !obj->isEffectivelyDead() && obj->getAI() && obj->isKindOf( KINDOF_INFANTRY ) &&
			strstr( obj->getTemplate()->getName().str(), "Hijacker" ) != nullptr && !obj->isContained() )
			hijackWith( obj, FALSE );
	}
}

void AIPlayer::hijackWith( Object *thief, Bool walking )
{
	// Keep the Power Plant's price while a thief is close to a Dozer.
	const Bool keepPlantPrice = TheGameLogic->followsAIRules( AI_RULES_DOZER_SITES_AT_ONCE ) && isMaverickAI() &&
		!TheGameLogic->isInSinglePlayerGame();
	auto holdForDozer = [&]( const Object *thiefUnit, const Object *dozer )
	{
		if( keepPlantPrice && dozer && dozer->isKindOf( KINDOF_DOZER ) && !dozer->isEffectivelyDead() && isForeign( dozer->getTemplate() ) &&
			wingDist( *dozer->getPosition(), *thiefUnit->getPosition() ) < sqr( 300.0f ) )
		{
			m_stolenPlantHold = max( m_stolenPlantHold, stolenPlantPrice( dozer ) );
			if( TheGlobalData->m_aiTrace && m_stolenPlantHold > 0 )
				printf( "GX_STEAL_HOLD %u %d %d %d %u\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), int(dozer->getID()), m_stolenPlantHold,
					m_player->getMoney()->countMoney() );
		}
	};
	AIUpdateInterface *ai = thief->getAI();
	if( ai )
		holdForDozer( thief, ai->getGoalObject() );
	if (walking && thief->getID()==m_earlyFootHijacker && doOpeningHijack(thief)) return;
	// Drop a Dozer that a gun or detector now covers.
	const Object *goal = ai ? ai->getGoalObject() : nullptr;
	if( goal && goal->isKindOf( KINDOF_DOZER ) && m_player->getRelationship( goal->getTeam() ) == ENEMIES && movesUnseen( thief ) &&
		stealthDozerRaid() && hijackerWouldBeShotAt( thief, *goal->getPosition() ) )
	{
		ai->aiIdle( CMD_FROM_AI );
		if( TheGlobalData->m_aiTrace )
			printf( "GX_HIJACK_ABORT %u %d %d %d\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), int(thief->getID()), int(goal->getID()) );
	}
	// Take a Dozer seen on the way.
	if( ai && !ai->isIdle() && ai->getGoalObject() == nullptr && movesUnseen( thief ) && stealthDozerRaid() )
	{
		const Int me = m_player->getPlayerIndex();
		Object *seen = nullptr;
		Real seenDist = 0.0f;
		for( Object *obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject() )
		{
			if( obj->isEffectivelyDead() || !obj->isKindOf( KINDOF_DOZER ) || m_player->getRelationship( obj->getTeam() ) != ENEMIES ||
				!maverickKnowsAbout( obj, me ) )
				continue;
			const Real d = wingDist( *obj->getPosition(), *thief->getPosition() );
			if( d > sqr( 700.0f ) || (seen && d >= seenDist) || !usefulHijackVehicle( obj ) ||
				!TheActionManager->canHijackVehicle( thief, obj, CMD_FROM_AI ) ||
				hijackerWouldBeShotAt( thief, *obj->getPosition() ) )
				continue;
			seen = obj;
			seenDist = d;
		}
		if( seen )
		{
			ai->aiEnter( seen, CMD_FROM_AI );
			holdForDozer( thief, seen );
			if( TheGlobalData->m_aiTrace )
				printf( "GX_HIJACK %u %d %d %s\n", TheGameLogic->getFrame(), me, int(seen->getID()), seen->getTemplate()->getName().str() );
		}
		return;
	}
	if( ai == nullptr || !ai->isIdle() )
		return;

	const Int me = m_player->getPlayerIndex();
	const Coord3D *from = thief->getPosition();
	const Real reachSqr = sqr( 900.0f );
	Object *target = nullptr;
	Real bestDistSqr = 0.0f;

	// GeneralsX @feature ClaudeCode 19/12/2026 Janis: a hijacker is the easy way to steal a dozer, whose
	// army's buildings the AI can then build (AIPlayerForeignTech.cpp). An unguarded dozer comes first.
	// 20/12/2026 Janis: then an unguarded Overlord or Emperor, worth nearly as much; then any vehicle in reach as before.
	// 20/12/2026 Janis: the Stealth General's Hijacker is hidden on the move, so only detectors give it away. It
	// takes vehicles that attack our base or pass in the open, away from enemy buildings and known detectors, and
	// waits behind our army or at the edge of our base. Tested against hunting hidden anywhere, also for the first
	// 8 or 12 minutes only: those lost more Hijackers than they stole, this stole the most dozers and lost the fewest.
	const Bool unseen = TheGameLogic->followsAIRules( AI_RULES_STEALTH_HUNT ) && movesUnseen( thief );

	// Janis: a Hijacker is also a good first defense, against the first vehicle an enemy war factory sends for
	// our oil or into our base. An enemy vehicle on our ground goes before any hunt, for every Hijacker.
	if( TheGameLogic->followsAIRules( AI_RULES_STEALTH_HUNT ) )
	{
		Object *intruder = nullptr;
		Real intruderDist = 0.0f;
		for( Object *obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject() )
		{
			if( obj->isEffectivelyDead() || !obj->isKindOf( KINDOF_VEHICLE ) || obj->isKindOf( KINDOF_AIRCRAFT ) ||
				m_player->getRelationship( obj->getTeam() ) != ENEMIES || !maverickKnowsAbout( obj, me ) )
				continue;
			const Real d = wingDist( *obj->getPosition(), *from );
			if( d > sqr( 1500.0f ) || (intruder && d >= intruderDist) || !ownGround( *obj->getPosition() ) ||
				!usefulHijackVehicle(obj) || !TheActionManager->canHijackVehicle( thief, obj, CMD_FROM_AI ) )
				continue;
			intruder = obj;
			intruderDist = d;
		}
		if( intruder )
		{
			ai->aiEnter( intruder, CMD_FROM_AI );
			if( TheGlobalData->m_aiTrace )
				printf( "GX_HIJACK_DEFEND %u %d %d %s\n", TheGameLogic->getFrame(), me, int(intruder->getID()), intruder->getTemplate()->getName().str() );
			return;
		}
	}
	const Bool raid = unseen && stealthDozerRaid();
	const Bool hunt = facesDozerArmy() && (TheGameLogic->getFrame() < 300u * LOGICFRAMES_PER_SECOND || raid);
	if( TheGameLogic->followsAIRules( AI_RULES_HIJACK_DOZERS ) )
	{
		Real bestWorth = 0.0f;
		for( Object *obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject() )
		{
			if( obj->isEffectivelyDead() || !obj->isKindOf( KINDOF_VEHICLE ) || obj->isKindOf( KINDOF_AIRCRAFT ) ||
				m_player->getRelationship( obj->getTeam() ) != ENEMIES || !maverickKnowsAbout( obj, me ) )
				continue;
			const Bool dozer = obj->isKindOf( KINDOF_DOZER );
			const Bool giant = strstr( obj->getTemplate()->getName().str(), "Overlord" ) || strstr( obj->getTemplate()->getName().str(), "Emperor" );
			if( !dozer && !giant )
				continue;
			const Real d = wingDist( *obj->getPosition(), *from );
			const Real worth = (dozer ? 3000.0f : 2500.0f) - 0.5f * sqrtf( d );
			if( d > sqr( dozer && hunt ? 2400.0f : 1600.0f ) || (target && worth <= bestWorth) || !usefulHijackVehicle(obj) || !TheActionManager->canHijackVehicle( thief, obj, CMD_FROM_AI ) )
				continue;
			Bool guarded = raid && dozer ? hijackerWouldBeShotAt( thief, *obj->getPosition() ) :
				unseen && (detectorNear( *obj->getPosition(), HIJACK_DETECTOR_GAP ) || !openGround( *obj->getPosition() ));
			for( Object *g = TheGameLogic->getFirstObject(); !unseen && g && !guarded; g = g->getNextObject() )
				guarded = g != obj && !g->isEffectivelyDead() && g->isKindOf( KINDOF_CAN_ATTACK ) && !g->isKindOf( KINDOF_DOZER ) &&
					m_player->getRelationship( g->getTeam() ) == ENEMIES && maverickKnowsAbout( g, me ) &&
					wingDist( *g->getPosition(), *obj->getPosition() ) < sqr( dozer ? 300.0f : 200.0f );
			if( guarded )
				continue;
			target = obj;
			bestDistSqr = d;
			bestWorth = worth;
		}
		if( target )
		{
			ai->aiEnter( target, CMD_FROM_AI );
			holdForDozer( thief, target );
			if( TheGlobalData->m_aiTrace )
				printf( "GX_HIJACK %u %d %d %s\n", TheGameLogic->getFrame(), me, int(target->getID()), target->getTemplate()->getName().str() );
			return;
		}
	}

	for( Object *obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject() )
	{
		if( obj->isEffectivelyDead() || !obj->isKindOf( KINDOF_VEHICLE ) || obj->isKindOf( KINDOF_AIRCRAFT ) )
			continue;
		if( m_player->getRelationship( obj->getTeam() ) != ENEMIES )
			continue;
		if( !maverickKnowsAbout( obj, me ) )
			continue;
		const Real d = sqr( obj->getPosition()->x - from->x ) + sqr( obj->getPosition()->y - from->y );
		if( d > reachSqr )
			continue;
		if( unseen && (detectorNear( *obj->getPosition(), HIJACK_DETECTOR_GAP ) || !openGround( *obj->getPosition() )) )
			continue;
		if( usefulHijackVehicle(obj) && TheActionManager->canHijackVehicle( thief, obj, CMD_FROM_AI ) && (target == nullptr || d < bestDistSqr) )
		{
			target = obj;
			bestDistSqr = d;
		}
	}

	if( target != nullptr )
	{
		ai->aiEnter( target, CMD_FROM_AI );
		return;
	}
	Coord3D lurk;
	if( raid && dozerSearchSpot( thief, &lurk ) )
	{
		ai->aiMoveToPosition( &lurk, CMD_FROM_AI );
		if( TheGlobalData->m_aiTrace )
			printf( "GX_HIJACK_SEARCH %u %d %d %.0f %.0f\n", TheGameLogic->getFrame(), me, int(thief->getID()), lurk.x, lurk.y );
		return;
	}
	// Nowhere left to look: wait in the base while it is safe.
	if( raid && nearestDozerEnemyStart( &lurk ) && wingDist( lurk, *from ) < sqr( 1100.0f ) && !hijackerWouldBeShotAt( thief, *from ) )
		return;
	if( hunt && dozerPileSpot( &lurk ) )
	{
		if( wingDist( lurk, *from ) > sqr( 120.0f ) )
		{
			ai->aiMoveToPosition( &lurk, CMD_FROM_AI );
			if( TheGlobalData->m_aiTrace )
				printf( "GX_HIJACK_PILE %u %d %d %.0f %.0f\n", TheGameLogic->getFrame(), me, int(thief->getID()), lurk.x, lurk.y );
		}
		return;
	}
	if( unseen )
	{
		// Janis: safer in company. With an army of ours out in the field it walks behind it.
		if( hijackerEscortSpot( thief, &lurk ) )
		{
			if( wingDist( lurk, *from ) > sqr( 150.0f ) )
			{
				ai->aiMoveToPosition( &lurk, CMD_FROM_AI );
				if( TheGlobalData->m_aiTrace )
					printf( "GX_HIJACK_ESCORT %u %d %d %.0f %.0f\n", TheGameLogic->getFrame(), me, int(thief->getID()), lurk.x, lurk.y );
			}
			return;
		}
		if( hijackerAmbushSpot( &lurk ) && wingDist( lurk, *from ) > sqr( 150.0f ) )
		{
			ai->aiMoveToPosition( &lurk, CMD_FROM_AI );
			if( TheGlobalData->m_aiTrace )
				printf( "GX_HIJACK_AMBUSH %u %d %d %.0f %.0f\n", TheGameLogic->getFrame(), me, int(thief->getID()), lurk.x, lurk.y );
		}
		return;
	}
	if( TheGameLogic->followsAIRules( AI_RULES_HIJACK_DOZERS ) && soleEnemyHasDozers() && hijackerLurkSpot( &lurk ) && wingDist( lurk, *from ) > sqr( 120.0f ) )
	{
		ai->aiMoveToPosition( &lurk, CMD_FROM_AI );
		if( TheGlobalData->m_aiTrace )
			printf( "GX_HIJACK_LURK %u %d %d %.0f %.0f\n", TheGameLogic->getFrame(), me, int(thief->getID()), lurk.x, lurk.y );
	}
}

// GeneralsX @feature ClaudeCode 27/12/2026 Janis: what a repair trip starts into, for the measurements of trips home.
namespace
{
struct ArmyMember { Object *unit; Real value; Real group; };

Real topSpeed(const Object *o)
{
	const AIUpdateInterface *ai = o->getAI();
	const Locomotor *loco = ai ? ai->getCurLocomotor() : nullptr;
	return loco ? loco->getMaxSpeedForCondition(BODY_PRISTINE) : 0.0f;
}

// Enemy ground units we know of that could chase: armed, not in a building or transport.
Bool isChaser(const Object *o, const Player *player)
{
	return !o->isEffectivelyDead() && !o->isKindOf(KINDOF_STRUCTURE) && !o->isKindOf(KINDOF_AIRCRAFT) &&
	       !o->isKindOf(KINDOF_DOZER) && !o->isKindOf(KINDOF_HARVESTER) && o->isKindOf(KINDOF_CAN_ATTACK) && !o->isContained() &&
	       player->getRelationship(o->getTeam()) == ENEMIES && maverickKnowsAbout(o, player->getPlayerIndex()) &&
	       maverickGroundReach(o) > 0.0f && topSpeed(o) > 0.0f;
}
const Real groupValue = 1500.0f, nearby = 300.0f, groupRadius = 350.0f;

void scanArmy(Player *player, std::vector<ArmyMember> &army)
{
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != player || o->isEffectivelyDead() || o->isContained() || !o->getAI() ||
		    !o->isKindOf(KINDOF_CAN_ATTACK) || o->isKindOf(KINDOF_STRUCTURE) || o->isKindOf(KINDOF_AIRCRAFT) ||
		    o->isKindOf(KINDOF_DOZER) || o->isKindOf(KINDOF_HARVESTER) || o->isKindOf(KINDOF_DRONE) ||
		    o->isKindOf(KINDOF_PROJECTILE) || maverickIsBound(o) || maverickGroundReach(o) <= 0.0f)
			continue;
		const ArmyMember m = { o, Real(o->getTemplate()->calcCostToBuild(player)), -1.0f };
		army.push_back(m);
	}
}

Real friendsNear(const std::vector<ArmyMember> &army, const Object *unit, Real radius)
{
	Real friends = 0.0f;
	for (const ArmyMember &f : army)
		if (f.unit != unit && wingDist(*f.unit->getPosition(), *unit->getPosition()) <= sqr(radius))
			friends += f.value;
	return friends;
}

// The nearest unit within reach with a group of the army around it, nearer to `home` than the unit is.
Object *groupBehind(std::vector<ArmyMember> &army, const Object *unit, const Coord3D &home, Real within)
{
	const Coord3D &at = *unit->getPosition();
	const Real mine = wingDist(at, home);
	Object *anchor = nullptr;
	Real anchorSqr = sqr(within);
	for (ArmyMember &a : army)
	{
		if (a.unit == unit)
			continue;
		const Real d = wingDist(*a.unit->getPosition(), at);
		if (d >= anchorSqr || wingDist(*a.unit->getPosition(), home) >= mine)
			continue;
		if (a.group < 0.0f)
		{
			a.group = a.value;
			for (const ArmyMember &b : army)
				if (b.unit != a.unit && b.unit != unit && wingDist(*b.unit->getPosition(), *a.unit->getPosition()) <= sqr(groupRadius))
					a.group += b.value;
		}
		if (a.group >= groupValue)
		{
			anchor = a.unit;
			anchorSqr = d;
		}
	}
	return anchor;
}
}

// Traces only: a repair trip that starts now (no trip order for the unit in the last 20 s), with what was around it:
// the groups of ours, the enemy units near the way home that we know of and those we do not, and their speeds.

void AIPlayer::traceRepairTrip(Object *unit, const Coord3D &dest)
{
	const UnsignedInt now = TheGameLogic->getFrame();
	std::map<ObjectID, UnsignedInt>::iterator seen = m_repairTripSeen.find(unit->getID());
	const Bool fresh = seen == m_repairTripSeen.end() || now > seen->second + 20u * LOGICFRAMES_PER_SECOND;
	m_repairTripSeen[unit->getID()] = now;
	if (!fresh)
		return;
	const Coord3D &at = *unit->getPosition();
	const Int me = m_player->getPlayerIndex();
	const Real way = sqrtf(wingDist(at, dest));
	const Real look = min(way, 1200.0f);
	Coord3D dir = { dest.x - at.x, dest.y - at.y, 0.0f };
	dir.x /= max(way, 1.0f);
	dir.y /= max(way, 1.0f);
	Real knownValue = 0.0f, hiddenValue = 0.0f, knownFastest = 0.0f, hiddenFastest = 0.0f, nearestKnown = -1.0f, nearestHidden = -1.0f;
	Int known = 0, hidden = 0;
	for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->isEffectivelyDead() || o->isKindOf(KINDOF_STRUCTURE) || o->isKindOf(KINDOF_AIRCRAFT) ||
		    o->isKindOf(KINDOF_DOZER) || o->isKindOf(KINDOF_HARVESTER) || !o->isKindOf(KINDOF_CAN_ATTACK) ||
		    o->isContained() || m_player->getRelationship(o->getTeam()) != ENEMIES || maverickGroundReach(o) <= 0.0f)
			continue;
		const Coord3D &p = *o->getPosition();
		const Real along = max(0.0f, min(look, (p.x - at.x) * dir.x + (p.y - at.y) * dir.y));
		const Real dx = at.x + dir.x * along - p.x, dy = at.y + dir.y * along - p.y;
		if (sqr(dx) + sqr(dy) > sqr(maverickGroundReach(o) + 400.0f))
			continue;
		const Real value = Real(o->getTemplate()->calcCostToBuild(o->getControllingPlayer()));
		const Real d = sqrtf(wingDist(p, at));
		if (maverickKnowsAbout(o, me))
		{
			++known; knownValue += value; knownFastest = max(knownFastest, topSpeed(o));
			nearestKnown = nearestKnown < 0.0f ? d : min(nearestKnown, d);
		}
		else
		{
			++hidden; hiddenValue += value; hiddenFastest = max(hiddenFastest, topSpeed(o));
			nearestHidden = nearestHidden < 0.0f ? d : min(nearestHidden, d);
		}
	}
	std::vector<ArmyMember> army;
	scanArmy(m_player, army);
	const Real friends = friendsNear(army, unit, nearby);
	const Object *behind = groupBehind(army, unit, dest, 3000.0f);
	Real anyGroup = -1.0f;
	for (ArmyMember &a : army)
	{
		if (a.unit == unit)
			continue;
		if (a.group < 0.0f)
		{
			a.group = a.value;
			for (const ArmyMember &b : army)
				if (b.unit != a.unit && b.unit != unit && wingDist(*b.unit->getPosition(), *a.unit->getPosition()) <= sqr(groupRadius))
					a.group += b.value;
		}
		if (a.group >= groupValue)
		{
			const Real d = sqrtf(wingDist(*a.unit->getPosition(), at));
			anyGroup = anyGroup < 0.0f ? d : min(anyGroup, d);
		}
	}
	const BodyModuleInterface *body = unit->getBodyModule();
	printf("GX_REPAIR_TRIP %u %d %d %s hp=%.2f at=%.0f,%.0f way=%.0f speed=%.1f friends=%.0f behind=%.0f group=%.0f "
	       "known=%d,%.0f,%.1f,%.0f hidden=%d,%.0f,%.1f,%.0f\n", now, me, int(unit->getID()), unit->getTemplate()->getName().str(),
	       body && body->getMaxHealth() > 0.0f ? body->getHealth() / body->getMaxHealth() : 1.0f, at.x, at.y, way, topSpeed(unit),
	       friends, behind ? sqrtf(wingDist(*behind->getPosition(), at)) : -1.0f, anyGroup,
	       known, knownValue, knownFastest, nearestKnown, hidden, hiddenValue, hiddenFastest, nearestHidden);
}

// Known enemy vehicles worth taking that no known detector covers.
Int AIPlayer::exposedHijackTargets()
{
	const Int me = m_player->getPlayerIndex();
	Int count = 0;
	for (Object *obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject())
	{
		if (obj->isEffectivelyDead() || !obj->isKindOf(KINDOF_VEHICLE) || obj->isKindOf(KINDOF_AIRCRAFT) ||
		    m_player->getRelationship(obj->getTeam()) != ENEMIES || !maverickKnowsAbout(obj, me) || !usefulHijackVehicle(obj) ||
		    obj->getTemplate()->calcCostToBuild(obj->getControllingPlayer()) < 700 ||
		    detectorNear(*obj->getPosition(), HIJACK_DETECTOR_GAP) || !openGround(*obj->getPosition()))
			continue;
		++count;
	}
	return count;
}
