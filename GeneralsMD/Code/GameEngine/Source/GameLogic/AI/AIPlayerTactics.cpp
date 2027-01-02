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

// AIPlayerTactics.cpp /////////////////////////////////////////////////////////////////////////
// Tactics pass of the adaptive AI: threat scan, team orders and attack waves.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"

using namespace MaverickAI;


void AIPlayer::rebuildInfluence()
{
	static const Real INFLUENCE_CELL_SIZE = 100.0f;
	if( !m_influence.isSized() )
	{
		Region3D extent;
		TheTerrainLogic->getExtent( &extent );
		m_influence.reset( extent.lo.x, extent.lo.y, extent.hi.x - extent.lo.x, extent.hi.y - extent.lo.y, INFLUENCE_CELL_SIZE );
		for( Int row = 0; row < m_influence.getRows(); ++row )
		{
			for( Int col = 0; col < m_influence.getCols(); ++col )
			{
				Real x, y;
				m_influence.cellCenter( col, row, &x, &y );
				m_influence.setCellHeight( col, row, TheTerrainLogic->getGroundHeight( x, y ) );
			}
		}
	}

	m_influence.clear();
	const Int me = m_player->getPlayerIndex();
	for( Object *obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject() )
	{
		if( obj->isEffectivelyDead() || obj->isKindOf( KINDOF_PROJECTILE ) )
			continue;
		const Bool mine = obj->getControllingPlayer() == m_player;
		const Relationship relation = m_player->getRelationship( obj->getTeam() );
		if( !mine && relation != ENEMIES && relation != ALLIES )
			continue;
		const Real power = maverickCombatPower( obj );
		if( power <= 0.0f )
			continue;
		const Real range = maverickAttackRange( obj );
		if( range <= 0.0f )
			continue;
		const Coord3D *pos = obj->getPosition();
		if( mine || relation == ALLIES )
			m_influence.stampFriend( pos->x, pos->y, pos->z, range, power );
		else if( maverickKnowsAbout( obj, me ) )
			m_influence.stampEnemy( pos->x, pos->y, pos->z, range, power );
	}
	m_influence.markBuilt( TheGameLogic->getFrame() );
}

// Construct the same objective from allied scouting, without sharing state between AI updates.
static OffensivePlan planOffensive(Player *player, UnsignedInt now)
{
	OffensivePlan plan;
	Player *allies[MAX_PLAYER_COUNT];
	Int count = 0, commanders = 0;
	Coord3D center{};
	Bool allRush = TRUE;
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		Player *ally = ThePlayerList->getNthPlayer(i);
		if (!ally || !ally->isPlayerActive() || !ally->isPlayableSide() ||
			(ally != player && player->getRelationship(ally->getDefaultTeam()) != ALLIES))
			continue;
		Coord3D start;
		if (!maverickStartPositionLoc(ally->getMpStartIndex(), &start))
			continue;
		allies[count++] = ally;
		center.x += start.x;
		center.y += start.y;
		const AIPlayer *controller = ally->getComputerController();
		if (controller && controller->isMaverickAI())
		{
			++commanders;
			allRush = allRush && controller->isRushAI() && !rushIsStalled(ally);
		}
	}
	if (!count)
		return plan;
	center.x /= count;
	center.y /= count;
	plan.shared = commanders >= 2;
	const UnsignedInt second = LOGICFRAMES_PER_SECOND;
	const UnsignedInt end = TheGameLogic->getNoRushEndFrame();
	const UnsignedInt first = end ? end : (allRush ? 42u : 90u) * second;
	const UnsignedInt interval = (allRush && !end && now < 180u * second ? 30u : 60u) * second;
	const UnsignedInt phase = now < first ? 0 : (now - first) % interval;
	plan.staging = now < first ? first - now <= 15u * second : phase >= interval - 15u * second;
	plan.launch = now >= first && phase < 10u * second;
	// GeneralsX @feature Codex 21/12/2026 Reassess an exposed lane instead of fixating on the same shared target.
	const Bool adaptiveAxes = TheGameLogic->followsAIRules(AI_RULES_SMART_SORTIES) && now >= max(first, 360u * second);
	Coord3D axis = center;
	Object *front = nullptr;
	Real force = 0.0f;
	if (adaptiveAxes)
	{
		maverickStartPositionLoc(player->getMpStartIndex(), &axis);
		Coord3D sum{};
		Int units = 0;
		for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		{
			if (o->getControllingPlayer() != player || o->isEffectivelyDead() || o->isContained() ||
			    !o->getAI() || o->isKindOf(KINDOF_STRUCTURE) || o->isKindOf(KINDOF_AIRCRAFT) ||
			    maverickCombatPower(o) <= 0.0f || maverickGroundReach(o) <= 0.0f) continue;
			const BodyModuleInterface *body = o->getBodyModule();
			const Real hp = body && body->getMaxHealth() > 0 ? min(1.0f, max(0.0f, body->getHealth() / body->getMaxHealth())) : 1.0f;
			force += maverickCombatPower(o) * hp;
			sum.x += o->getPosition()->x; sum.y += o->getPosition()->y; ++units;
			if (!front && o->isKindOf(KINDOF_VEHICLE)) front = o;
		}
		if (units >= 6) { axis.x = (axis.x + sum.x / units) * 0.5f; axis.y = (axis.y + sum.y / units) * 0.5f; }
	}
	// From the whole-army weighing on, our side's army counts against the target's defences and the enemy's army.
	const Bool weighed = TheGameLogic->followsAIRules(AI_RULES_WEIGH_WHOLE_ARMY);
	const AIPlayer *self = player->getComputerController();
	Real teamForce = 0.0f;
	if (weighed && self)
		for (Int i = 0; i < count; ++i)
		{
			const AIPlayer *controller = allies[i]->getComputerController();
			if (allies[i] == player || (plan.shared && controller && controller->isMaverickAI()))
				teamForce += controller ? controller->groundForce() : 0.0f;
		}
	if (!plan.launch && !plan.staging && !(adaptiveAxes && (weighed ? teamForce >= 3000.0f : force >= 6500.0f)))
		return plan;
	const auto teamReady = [&](const Coord3D &at) {
		Real ready = 0.0f;
		for (Int i = 0; i < count; ++i)
		{
			const AIPlayer *controller = allies[i]->getComputerController();
			if (controller && (allies[i] == player || (plan.shared && controller->isMaverickAI())))
				ready += controller->readyForce(at);
		}
		return ready;
	};

	// Defended approaches cost more. Group scouts only share targets their side has actually seen.
	Object *guards[64];
	Int guardCount = 0;
	Object *targets[128];
	Int targetCount = 0;
	for (Object *obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject())
	{
		if (obj->isEffectivelyDead() || obj->isContained() || player->getRelationship(obj->getTeam()) != ENEMIES ||
			(!obj->isKindOf(KINDOF_STRUCTURE) && !obj->isKindOf(KINDOF_HARVESTER) &&
			 !obj->isKindOf(KINDOF_DOZER) && !obj->isKindOf(KINDOF_MONEY_HACKER)))
			continue;
		Bool known = FALSE;
		for (Int i = 0; i < count && !known; ++i)
			known = maverickKnowsAbout(obj, allies[i]->getPlayerIndex());
		if (!known)
			continue;
		if (obj->isKindOf(KINDOF_FS_BASE_DEFENSE) && !maverickTemplateHasModule(obj->getTemplate(), "TunnelContain"))
		{
			if (guardCount < 64) guards[guardCount++] = obj;
		}
		else if (targetCount < 128)
			targets[targetCount++] = obj;
	}
	Real best = -FLT_MAX;
	const Bool learns = self && TheGameLogic->followsAIRules(AI_RULES_LEARN_FROM_LOST_ATTACKS);
	for (Int i = 0; i < targetCount; ++i)
	{
		Object *target = targets[i];
		const Coord3D &p = *target->getPosition();
		const Bool income = target->isKindOf(KINDOF_CASH_GENERATOR) || target->isKindOf(KINDOF_FS_SUPPLY_CENTER) ||
			target->isKindOf(KINDOF_MONEY_HACKER) || target->isKindOf(KINDOF_FS_BLACK_MARKET) ||
			target->isKindOf(KINDOF_FS_SUPPLY_DROPZONE);
		const Bool factory = target->isKindOf(KINDOF_FS_WARFACTORY) || target->isKindOf(KINDOF_FS_AIRFIELD) ||
			maverickTemplateHasModule(target->getTemplate(), "TunnelContain");
		Real value = income ? 1500.0f : factory ? 1250.0f :
			(target->isKindOf(KINDOF_HARVESTER) || target->isKindOf(KINDOF_DOZER)) ? 1100.0f : 500.0f;
		if (TheGameLogic->followsAIRules(AI_RULES_SIEGE_FOCUS) && target->isKindOf(KINDOF_STRUCTURE) &&
			maverickSiegeValue(target) == 90)
			value = 1400.0f;
		value -= WWMath::Sqrtf(wingDist(p, adaptiveAxes ? axis : center)) * (adaptiveAxes ? 0.60f : 0.35f);
		if (adaptiveAxes)
		{
			Real ours, theirs;
			localGroundPower(player, p, 750.0f, &ours, &theirs);
			value -= min(1400.0f, theirs * 0.18f);
			if (target->isKindOf(KINDOF_FS_AIRFIELD) || target->isKindOf(KINDOF_FS_WARFACTORY)) value += 350.0f;
			if (force > 2.0f * theirs && force >= 6500.0f) value += 250.0f;
			if (!plan.launch && !plan.staging && (weighed ? value < 450.0f || (value > best && self &&
			    teamReady(p) < 1.3f * self->attackThreat(target)) : force <= 1.7f * theirs || value < 450.0f)) continue;
			if (front && value > best)
			{
				const Coord3D approach = maverickComputeOffsetToward(p, *front->getPosition(), 140.0f);
				if (!TheAI->pathfinder()->clientSafeQuickDoesPathExist(front->getAI()->getLocomotorSet(), front->getPosition(), &approach)) continue;
			}
		}
		for (Int j = 0; j < guardCount; ++j)
		{
			const Coord3D &g = *guards[j]->getPosition();
			if (sqr(p.x - g.x) + sqr(p.y - g.y) < sqr(350.0f))
				value -= 450.0f;
		}
		// Rather elsewhere than where an attack was lost, unless we now bring enough.
		const Real need = learns && value > best ? self->lostAttacks().needAt(p.x, p.y, now) : 0.0f;
		const Bool barred = need > 0.0f && teamReady(p) < need;
		if (barred)
			value -= 3000.0f;
		if (value > best)
		{
			best = value;
			plan.target = target;
			plan.barred = barred;
		}
	}
	if (plan.target)
	{
		const Coord3D &target = *plan.target->getPosition();
		if (adaptiveAxes && !plan.launch && !plan.staging)
			plan.launch = plan.early = TRUE;
		if (weighed && self)
		{
			plan.force = teamReady(target);
			plan.threat = self->attackThreat(plan.target);
		}
		plan.rally = maverickComputeOffsetToward(adaptiveAxes ? axis : center, target, 220.0f);
		plan.rally.z = TheTerrainLogic->getGroundHeight(plan.rally.x, plan.rally.y);
	}
	return plan;
}


// GeneralsX @feature ClaudeCode 19/12/2026 An ally that does not plan with us (a human, or EA's AI) attacking
// a base with a group: the enemy building closest to its fighting units. Allied Maverick AIs share their
// plan instead. A skirmish in the field is not an attack to join.
static Object *allyPush(Player *player, UnsignedInt now, const Coord3D &base)
{
	const Int me = player->getPlayerIndex();
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i)
	{
		Player *ally = ThePlayerList->getNthPlayer(i);
		if (!ally || ally == player || !ally->isPlayerActive() || !ally->isPlayableSide() ||
		    player->getRelationship(ally->getDefaultTeam()) != ALLIES)
			continue;
		const AIPlayer *controller = ally->getComputerController();
		Coord3D home;
		if ((controller && controller->isMaverickAI()) || !maverickStartPositionLoc(ally->getMpStartIndex(), &home))
			continue;
		Coord3D sum{};
		Int fighting = 0;
		for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		{
			if (o->getControllingPlayer() != ally || o->isEffectivelyDead() || o->isContained() || !o->getAI() ||
			    o->isKindOf(KINDOF_STRUCTURE) || o->isKindOf(KINDOF_DOZER) || o->isKindOf(KINDOF_HARVESTER) ||
			    o->isKindOf(KINDOF_AIRCRAFT) || !o->isKindOf(KINDOF_CAN_ATTACK))
				continue;
			const Object *victim = o->getAI()->getCurrentVictim();
			// Fighting away from its own base: its defence is the base-threat code's job.
			if (!victim || player->getRelationship(victim->getTeam()) != ENEMIES ||
			    wingDist(*o->getPosition(), home) < sqr(900.0f))
				continue;
			sum.x += o->getPosition()->x;
			sum.y += o->getPosition()->y;
			++fighting;
		}
		if (fighting < 6)
			continue;
		sum.x /= fighting;
		sum.y /= fighting;
		Object *target = nullptr;
		Real best = sqr(600.0f);
		for (Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
		{
			if (o->isEffectivelyDead() || !o->isKindOf(KINDOF_STRUCTURE) || player->getRelationship(o->getTeam()) != ENEMIES ||
			    (!maverickKnowsAbout(o, me) && !maverickKnowsAbout(o, ally->getPlayerIndex())))
				continue;
			const Real d = wingDist(*o->getPosition(), sum);
			if (d < best)
			{
				best = d;
				target = o;
			}
		}
		// From 183 only an attack within reach: on Hostile Dawn the far teammate arrived after the fight.
		if (target && TheGameLogic->followsAIRules(AI_RULES_HIT_AND_RUN))
		{
			const Real ours = wingDist(base, *target->getPosition());
			if (ours > sqr(1500.0f) && ours > sqr(1.3f) * wingDist(home, *target->getPosition()))
				continue;
		}
		if (target)
		{
			if (TheGlobalData->m_aiTrace && now / 150 != (now - LOGICFRAMES_PER_SECOND / 2) / 150)
				printf("GX_JOIN %u %d %d %d %.0f %.0f %d %s\n", now, me, ally->getPlayerIndex(), fighting, sum.x, sum.y,
				       int(target->getID()), target->getTemplate()->getName().str());
			return target;
		}
	}
	return nullptr;
}

void AIPlayer::doTactics()
{
	if( m_player == nullptr || !m_player->isPlayableSide() || !m_baseCenterSet )
		return;

	const UnsignedInt now = TheGameLogic->getFrame();
	if( !m_influence.isBuilt() || now - m_influence.getBuiltFrame() >= (UnsignedInt)LOGICFRAMES_PER_SECOND )
		rebuildInfluence();

	if( --m_tacticsTimer > 0 )
		return;
	m_tacticsTimer = LOGICFRAMES_PER_SECOND / 2;
	rememberEnemyArmy( now );
	driveNuclearTanks( now );
	keepOutOfMines( now );
	clearMines( now );
	ambushSupplies( now );
	digForwardTunnel( now );
	digSupplyTunnels( now );
	driveTunnelRides( now );
	buyMinesForExposedBuildings( now );

	const Real homeRadiusSqr = sqr( m_baseRadius * 1.25f );
	const Int me = m_player->getPlayerIndex();
	const Bool baseUnderAttack = m_influence.enemyAt( m_baseCenter.x, m_baseCenter.y ) > m_influence.friendAt( m_baseCenter.x, m_baseCenter.y ) * 0.5f;


	const Team *assemblingTeams[64];
	Int numAssembling = 0;
	for( DLINK_ITERATOR<TeamInQueue> qIt = iterate_TeamBuildQueue(); !qIt.done() && numAssembling < 64; qIt.advance() )
	{
		if( qIt.cur() && qIt.cur()->m_team != nullptr && qIt.cur()->m_team != m_player->getDefaultTeam() )
			assemblingTeams[ numAssembling++ ] = qIt.cur()->m_team;
	}
	for( DLINK_ITERATOR<TeamInQueue> qIt = iterate_TeamReadyQueue(); !qIt.done() && numAssembling < 64; qIt.advance() )
	{
		if( qIt.cur() && qIt.cur()->m_team != nullptr && qIt.cur()->m_team != m_player->getDefaultTeam() &&
			!maverickInTeamArray( qIt.cur()->m_team, assemblingTeams, numAssembling ) )
		{
			assemblingTeams[ numAssembling++ ] = qIt.cur()->m_team;
		}
	}

	// GeneralsX @feature fbraz3 01/12/2026 Identify threatened eco/base assets for dynamic mobile defense, exposed supplies for guards, and enemy harvesters for flank raids
	Coord3D threatenedAssetPos = m_baseCenter;
	Real highestAssetThreat = 0.0f;
	Object *flankHarvester = nullptr;
	Real bestHarvesterDistSqr = 0.0f;
	Int totalGroundCombat = 0;
	Coord3D exposedSupplies[8];
	Int numExposedSupplies = 0;
	for( Object *obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject() )
	{
		if( obj->isEffectivelyDead() )
			continue;
		const Coord3D *oPos = obj->getPosition();
		if( obj->getControllingPlayer() == m_player )
		{
			if( !obj->isContained() && !obj->isKindOf( KINDOF_STRUCTURE ) && !obj->isKindOf( KINDOF_AIRCRAFT ) &&
				!obj->isKindOf( KINDOF_DOZER ) && !obj->isKindOf( KINDOF_HARVESTER ) && !maverickIsPureAASupport( obj ) &&
				obj->isKindOf( KINDOF_CAN_ATTACK ) )
			{
				++totalGroundCombat;
			}
			if( obj->isKindOf( KINDOF_CASH_GENERATOR ) && !obj->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION ) && !obj->testStatus( OBJECT_STATUS_SOLD ) )
			{
				Bool hasStaticDef = FALSE;
				for( Object *def = TheGameLogic->getFirstObject(); def; def = def->getNextObject() )
				{
					if( def->isEffectivelyDead() || def->getControllingPlayer() != m_player || !def->isKindOf( KINDOF_STRUCTURE ) || def->testStatus( OBJECT_STATUS_SOLD ) )
						continue;
					if( !def->isKindOf( KINDOF_FS_BASE_DEFENSE ) && !(def->getContain() != nullptr && def->getContain()->isTunnelContain()) )
						continue;
					if( sqr( def->getPosition()->x - oPos->x ) + sqr( def->getPosition()->y - oPos->y ) <= sqr( 380.0f ) )
					{
						hasStaticDef = TRUE;
						break;
					}
				}
				if( !hasStaticDef && numExposedSupplies < 8 )
					exposedSupplies[ numExposedSupplies++ ] = *oPos;
			}
			if( obj->isKindOf( KINDOF_CASH_GENERATOR ) || obj->isKindOf( KINDOF_DOZER ) || obj->isKindOf( KINDOF_HARVESTER ) )
			{
				const Real eThreat = m_influence.enemyAt( oPos->x, oPos->y );
				const Real fPower = m_influence.friendAt( oPos->x, oPos->y );
				if( eThreat > fPower * 0.75f && eThreat > highestAssetThreat )
				{
					highestAssetThreat = eThreat;
					threatenedAssetPos = *oPos;
				}
			}
		}
		else if (TheGameLogic->usesTeamStrategy() && obj->isKindOf(KINDOF_STRUCTURE) &&
			(obj->isKindOf(KINDOF_COMMANDCENTER) || obj->isKindOf(KINDOF_FS_SUPPLY_CENTER) || obj->isKindOf(KINDOF_FS_WARFACTORY)) &&
			m_player->getRelationship(obj->getTeam()) == ALLIES)
		{
			const Real pressure = m_influence.enemyAt(oPos->x, oPos->y);
			if (pressure > highestAssetThreat * 2.0f && pressure > m_influence.friendAt(oPos->x, oPos->y))
			{
				highestAssetThreat = pressure * 0.5f;
				threatenedAssetPos = *oPos;
			}
		}
		else if( m_player->getRelationship( obj->getTeam() ) == ENEMIES && maverickKnowsAbout( obj, me ) )
		{
			if( (obj->isKindOf( KINDOF_HARVESTER ) || obj->isKindOf( KINDOF_DOZER )) && m_influence.enemyAt( oPos->x, oPos->y ) <= 300.0f )
			{
				const Real d = sqr( oPos->x - m_baseCenter.x ) + sqr( oPos->y - m_baseCenter.y );
				if( flankHarvester == nullptr || d < bestHarvesterDistSqr )
				{
					flankHarvester = obj;
					bestHarvesterDistSqr = d;
				}
			}
		}
	}

	Coord3D exposedSupplyPos = m_baseCenter;
	Bool hasExposedSupply = FALSE;
	for( Int s = 0; s < numExposedSupplies; ++s )
	{
		Bool hasMobileGuard = FALSE;
		for( Object *ally = TheGameLogic->getFirstObject(); ally; ally = ally->getNextObject() )
		{
			if( ally->isEffectivelyDead() || ally->isContained() || ally->getControllingPlayer() != m_player )
				continue;
			if( ally->isKindOf( KINDOF_STRUCTURE ) || ally->isKindOf( KINDOF_AIRCRAFT ) ||
				ally->isKindOf( KINDOF_DOZER ) || ally->isKindOf( KINDOF_HARVESTER ) || maverickIsPureAASupport( ally ) )
				continue;
			if( !ally->isKindOf( KINDOF_CAN_ATTACK ) )
				continue;
			if( sqr( ally->getPosition()->x - exposedSupplies[ s ].x ) + sqr( ally->getPosition()->y - exposedSupplies[ s ].y ) <= sqr( 360.0f ) )
			{
				hasMobileGuard = TRUE;
				break;
			}
		}
		if( !hasMobileGuard )
		{
			exposedSupplyPos = exposedSupplies[ s ];
			hasExposedSupply = TRUE;
			break;
		}
	}

	// Find any frontline long-range siege/artillery unit lacking a heavy frontline screen
	Object *exposedArtillery = nullptr;
	for( Object *obj = TheGameLogic->getFirstObject(); obj; obj = obj->getNextObject() )
	{
		if( obj->isEffectivelyDead() || obj->isContained() || obj->getControllingPlayer() != m_player )
			continue;
		if( !maverickIsLongRangeSiege( obj ) )
			continue;
		const Coord3D *aPos = obj->getPosition();
		const Real artDistHomeSqr = sqr( aPos->x - m_baseCenter.x ) + sqr( aPos->y - m_baseCenter.y );
		if( artDistHomeSqr <= homeRadiusSqr )
			continue;
		Int frontScreens = 0;
		for( Object *ally = TheGameLogic->getFirstObject(); ally; ally = ally->getNextObject() )
		{
			if( ally == obj || ally->isEffectivelyDead() || ally->isContained() || ally->getControllingPlayer() != m_player )
				continue;
			if( !maverickIsHeavyFrontliner( ally ) )
				continue;
			const Coord3D *fPos = ally->getPosition();
			if( sqr( fPos->x - aPos->x ) + sqr( fPos->y - aPos->y ) > sqr( 350.0f ) )
				continue;
			const Real allyDistHome = WWMath::Sqrtf( sqr( fPos->x - m_baseCenter.x ) + sqr( fPos->y - m_baseCenter.y ) );
			const Real artDistHome = WWMath::Sqrtf( artDistHomeSqr );
			if( allyDistHome >= artDistHome - 80.0f )
			{
				++frontScreens;
				if( frontScreens >= 2 )
					break;
			}
		}
		if( frontScreens < 2 )
		{
			exposedArtillery = obj;
			break;
		}
	}

	Object *threatenedRaider = nullptr;
	if( highestAssetThreat > 0.0f )
	{
		Real bestRaiderDistSqr = sqr( 900.0f );
		for( Object *enemy = TheGameLogic->getFirstObject(); enemy; enemy = enemy->getNextObject() )
		{
			if( enemy->isEffectivelyDead() || m_player->getRelationship( enemy->getTeam() ) != ENEMIES || !maverickKnowsAbout( enemy, me ) )
				continue;
			const Real d = sqr( enemy->getPosition()->x - threatenedAssetPos.x ) + sqr( enemy->getPosition()->y - threatenedAssetPos.y );
			if( d < bestRaiderDistSqr )
			{
				bestRaiderDistSqr = d;
				threatenedRaider = enemy;
			}
		}
	}

	const Bool defendingHome = (baseUnderAttack || threatenedRaider != nullptr);
	const Bool adaptive = TheGameLogic->usesTeamStrategy();
	OffensivePlan plan = adaptive && !defendingHome ? planOffensive(m_player, now) : OffensivePlan{};
	Object *beaconTarget = adaptive && !defendingHome ? beaconWaveTarget() : nullptr;
	Object *push = beaconTarget ? beaconTarget : adaptive && !defendingHome && !plan.launch && TheGameLogic->followsAIRules(AI_RULES_ALLY_ATTACKS) ?
	    allyPush(m_player, now, m_baseCenter) : nullptr;
	if (push)
	{
		plan.target = push;
		plan.launch = TRUE;
		plan.shared = TRUE;
		plan.staging = FALSE;
		plan.rally = maverickComputeOffsetToward(m_baseCenter, *push->getPosition(), 220.0f);
		plan.rally.z = TheTerrainLogic->getGroundHeight(plan.rally.x, plan.rally.y);
	}
	const Bool assemble = plan.target && plan.staging && (plan.shared || TheGameLogic->isNoRushActive());
	if (defendingHome)
		m_strategy = "Defending base";
	// Every 5 seconds: the wave's objective, and what the units are shooting at.
	if (TheGlobalData->m_aiTrace && now / 150 != (now - LOGICFRAMES_PER_SECOND / 2) / 150)
	{
		if (plan.target)
			printf("GX_PLAN %u %d %d %d %.0f %.0f %s\n", now, me, int(plan.launch), int(plan.target->getID()),
			       plan.target->getPosition()->x, plan.target->getPosition()->y, plan.target->getTemplate()->getName().str());
		for (Object *unit = TheGameLogic->getFirstObject(); unit; unit = unit->getNextObject())
		{
			const Object *victim = unit->getControllingPlayer() == m_player && unit->getAI() && !unit->isKindOf(KINDOF_STRUCTURE) ?
			    unit->getAI()->getCurrentVictim() : nullptr;
			if (victim && victim->isKindOf(KINDOF_STRUCTURE))
				printf("GX_FIRE %u %d %d %d %s\n", now, me, int(unit->getID()), int(victim->getID()), victim->getTemplate()->getName().str());
		}
	}

	const TacticsScan scan = {
		.now = now,
		.homeRadiusSqr = homeRadiusSqr,
		.me = me,
		.baseUnderAttack = baseUnderAttack,
		.assemblingTeams = assemblingTeams,
		.numAssembling = numAssembling,
		.flankHarvester = flankHarvester,
		.totalGroundCombat = totalGroundCombat,
		.exposedSupplyPos = exposedSupplyPos,
		.hasExposedSupply = hasExposedSupply,
		.exposedArtillery = exposedArtillery,
		.threatenedRaider = threatenedRaider,
		.defendingHome = defendingHome,
		.adaptive = adaptive,
		.plan = plan,
		.assemble = assemble,
	};
	commandTeams(scan);
	if (TheGameLogic->followsAIRules(AI_RULES_PROTECT_WORKERS) && (now / (LOGICFRAMES_PER_SECOND / 2)) % 2 == 0)
	{
		protectWorkers();
		watchBuilders();
		watchBuildings();
		moveLostBase();
		buildMostNeeded();
		sellEmptySupplyCenters();
		secureSupplies(scan);
	}
	if (TheGameLogic->followsAIRules(AI_RULES_CANCEL_DOOMED_BUILDINGS))
		giveUpDoomedBuildings();
	if (TheGameLogic->followsAIRules(AI_RULES_SELL_BEFORE_CAPTURE))
		sellBeforeCapture();
	if (TheGameLogic->followsAIRules(AI_RULES_DEFEND_BUILDINGS))
		defendBuildings();
	if (TheGameLogic->followsAIRules(AI_RULES_INCOME_RAIDS))
		doIncomeRaids(defendingHome);
	if (TheGameLogic->followsAIRules(AI_RULES_HUMVEE_CREWS) && (now / (LOGICFRAMES_PER_SECOND / 2)) % 4 == 0)
	{
		crewTransports();
		rallyAtBarracks();
	}
	if (TheGameLogic->followsAIRules(AI_RULES_GARRISON_INFANTRY) && (now / (LOGICFRAMES_PER_SECOND / 2)) % 4 == 0)
	{
		manBunkers();
		garrisonInfantry();
	}
	if (TheGameLogic->followsAIRules(AI_RULES_GARRISON_HOPS) && (now / (LOGICFRAMES_PER_SECOND / 2)) % 2 == 1)
		leaveCivilianBuildings();
	if (TheGameLogic->followsAIRules(AI_RULES_CLAIM_SUPPLIES) && (now / (LOGICFRAMES_PER_SECOND / 2)) % 6 == 1)
		claimSupplies(m_player->getMoney()->countMoney());
	if (TheGameLogic->followsAIRules(AI_RULES_TARGET_CHOICE))
		chooseTargets();
	if (TheGameLogic->followsAIRules(AI_RULES_WAVES_FROM_RESULTS))
		judgeWave(now);

	// GeneralsX @feature fbraz3 01/12/2026 Coordinated early rush & 70/30 balanced attack waves keeping home defense reserve
	const Bool rushOpening = isRushAI() && now < 180u*LOGICFRAMES_PER_SECOND &&
		(!adaptive || (!TheGameLogic->getNoRushMinutes() && !rushIsStalled(m_player)));
	const UnsignedInt waveStart = (rushOpening ? 42u : 90u)*LOGICFRAMES_PER_SECOND;
	const Bool joint = plan.shared;
	const UnsignedInt waveDelay = (push ? 45u : joint ? 20u : rushOpening ? 20u :
		adaptive ? 54u + 6u * openingStyle(m_player) : 75u) * LOGICFRAMES_PER_SECOND;
	Bool waveDue = (!joint || plan.launch) && (m_maverickLastRushFrame == 0 || now - m_maverickLastRushFrame >= waveDelay);
	if (beaconTarget && m_beaconWaveID != m_beaconID)
		waveDue = TRUE;
	// GeneralsX @feature ClaudeCode 23/12/2026 Janis: the clock gathers one big wave, but it should not throw one away
	// or wait while our side is far stronger. A wave goes early with 1.3x what it has to beat; a clock wave with less
	// than 0.6x of it waits, twice at most, so the AI still attacks against a much stronger enemy.
	if (adaptive && !rushOpening && !push && plan.target && TheGameLogic->followsAIRules(AI_RULES_WEIGH_WHOLE_ARMY) &&
	    !TheGameLogic->isNoRushActive() && !defendingHome && now >= waveStart)
	{
		const UnsignedInt second = LOGICFRAMES_PER_SECOND;
		if (plan.early)
			waveDue = m_maverickLastRushFrame == 0 || now - m_maverickLastRushFrame >= 25u * second;
		else if (waveDue && now >= 360u * second && plan.force < 0.6f * plan.threat)
		{
			const Bool holding = m_waveHeldFrame && now - m_waveHeldFrame < 50u * second;
			if (!holding && m_wavesHeld < 2)
			{
				++m_wavesHeld;
				m_waveHeldFrame = now;
				if (TheGlobalData->m_aiTrace)
					printf("GX_WAVE_HOLD %u %d %d %.0f %.0f\n", now, me, m_wavesHeld, plan.force, plan.threat);
			}
			if (holding || m_waveHeldFrame == now)
			{
				waveDue = FALSE;
				m_strategy = "Gathering strength";
			}
		}
		if (waveDue && TheGlobalData->m_aiTrace)
			printf("GX_WAVE_WEIGH %u %d %d %.0f %.0f\n", now, me, int(plan.early), plan.force, plan.threat);
	}
	const Object *atSupplies = waveDue && !push && !rushOpening && !defendingHome ? enemyAtSupplySite() : nullptr;
	if (atSupplies)
		plan.barred = FALSE;
	if (plan.barred && waveDue && !push)
	{
		waveDue = FALSE;
		m_strategy = "Gathering strength";
	}
	if( !TheGameLogic->isNoRushActive() && !defendingHome && now >= waveStart && waveDue )
	{
		Coord3D rushTarget;
		Bool hasRushTarget = FALSE;
		Real bestEcoSqr = 0.0f;
		Object *ecoTarget = nullptr;
		Real bestStructSqr = 0.0f;
		Object *structTarget = nullptr;
		for( Object *enemy = TheGameLogic->getFirstObject(); enemy; enemy = enemy->getNextObject() )
		{
			if( enemy->isEffectivelyDead() || m_player->getRelationship( enemy->getTeam() ) != ENEMIES || !maverickKnowsAbout( enemy, me ) )
				continue;
			const Real d = sqr( enemy->getPosition()->x - m_baseCenter.x ) + sqr( enemy->getPosition()->y - m_baseCenter.y );
			if( enemy->isKindOf( KINDOF_CASH_GENERATOR ) || enemy->isKindOf( KINDOF_DOZER ) || enemy->isKindOf( KINDOF_HARVESTER ) )
			{
				if( ecoTarget == nullptr || d < bestEcoSqr )
				{
					ecoTarget = enemy;
					bestEcoSqr = d;
				}
			}
			else if( enemy->isKindOf( KINDOF_STRUCTURE ) )
			{
				if( structTarget == nullptr || d < bestStructSqr )
				{
					structTarget = enemy;
					bestStructSqr = d;
				}
			}
		}
		if (plan.target)
		{
			rushTarget = *plan.target->getPosition();
			hasRushTarget = TRUE;
		}
		else if( ecoTarget != nullptr )
		{
			rushTarget = *ecoTarget->getPosition();
			hasRushTarget = TRUE;
		}
		else if( structTarget != nullptr )
		{
			rushTarget = *structTarget->getPosition();
			hasRushTarget = TRUE;
		}
		else if( m_maverickLastEnemyFrame > 0 && (now - m_maverickLastEnemyFrame) <= (UnsignedInt)(90 * LOGICFRAMES_PER_SECOND) )
		{
			rushTarget = m_maverickLastEnemyPos;
			hasRushTarget = TRUE;
		}
		else
		{
			for( Int s = 0; s < MAX_PLAYER_COUNT; ++s )
			{
				Coord3D there;
				if( m_startOccupied[ s ] && maverickStartPositionLoc( s, &there ) )
				{
					rushTarget = there;
					hasRushTarget = TRUE;
					break;
				}
			}
		}

		// @feature TigerWare 31/12/2026 Janis: the army clears the next supplies before a builder goes there.
		if (atSupplies)
		{
			rushTarget = *atSupplies->getPosition();
			hasRushTarget = TRUE;
		}

		if( hasRushTarget )
		{
			// Where the Rush AI's ground army is when a wave is due in the opening, by value.
			if (TheGlobalData->m_aiTrace && isRushAI() && now < 360u * LOGICFRAMES_PER_SECOND &&
			    now % (5u * LOGICFRAMES_PER_SECOND) < 15u)
			{
				Real v[12] = {}, w[10] = {};
				for (Object *u = TheGameLogic->getFirstObject(); u; u = u->getNextObject())
				{
					if (u->isEffectivelyDead() || u->getControllingPlayer() != m_player || u->isKindOf(KINDOF_STRUCTURE) ||
					    u->isKindOf(KINDOF_AIRCRAFT) || u->isKindOf(KINDOF_DOZER) || u->isKindOf(KINDOF_HARVESTER) ||
					    !u->isKindOf(KINDOF_CAN_ATTACK) || maverickIsPureAASupport(u))
						continue;
					const Real c = (Real)u->getTemplate()->calcCostToBuild(m_player);
					v[0] += c;
					AIUpdateInterface *uAI = u->getAI();
					const BodyModuleInterface *uBody = u->getBodyModule();
					const Real hp = uBody && uBody->getMaxHealth() > 0.0f ? uBody->getHealth() / uBody->getMaxHealth() : 1.0f;
					Bool guard = FALSE;
					for (Int s = 0; s < numExposedSupplies && !guard; ++s)
						guard = sqr(u->getPosition()->x - exposedSupplies[s].x) + sqr(u->getPosition()->y - exposedSupplies[s].y) <= sqr(360.0f);
					const Int st = uAI ? Int(uAI->getAIStateType()) : -1;
					if (u->isContained()) { v[1] += c; w[u->getContainedBy()->isKindOf(KINDOF_STRUCTURE) ? 0 : 1] += c; }
					else if (maverickInTeamArray(u->getTeam(), assemblingTeams, numAssembling))
					{
						v[2] += c;
						w[2 + (!uAI ? 3 : uAI->isIdle() ? 0 : st == AI_GUARD ? 1 : st == AI_MOVE_TO ? 2 : 3)] += c;
						if (now % (30u * LOGICFRAMES_PER_SECOND) < 15u)
							printf("GX_RUSH_GATHER %u %d %s %s %d\n", now, me, u->getTeam()->getPrototype()->getName().str(),
							       u->getTemplate()->getName().str(), st);
					}
					else if (u->getID() == m_capturerID || u->getID() == m_hijackerID || u->getID() == m_scoutID[0] ||
					         u->getID() == m_scoutID[1] || isOilCapturer(u->getID()) || activeCaptureTarget(u) != INVALID_ID ||
					         wingGuardAssigned(u->getID()) || reservedTechnicalSafety(u->getID()))
					{
						v[3] += c;
						w[u->getID() == m_scoutID[0] || u->getID() == m_scoutID[1] ? 6 : u->getID() == m_capturerID ||
						  isOilCapturer(u->getID()) || activeCaptureTarget(u) != INVALID_ID ? 7 : wingGuardAssigned(u->getID()) ? 8 : 9] += c;
					}
					else if (uAI && !uAI->isIdle()) v[st == AI_ENTER ? 4 : st == AI_GUARD ? 5 : (st == AI_ATTACK_OBJECT || st == AI_ATTACK_MOVE_TO ? 6 : (st == AI_MOVE_TO ? 7 : 8))] += c;
					else if (hp < 0.70f) v[9] += c;
					else if (guard) v[10] += c;
					else v[11] += c;
				}
				printf("GX_RUSH_POOL %u %d total %.0f inside %.0f gathering %.0f mission %.0f entering %.0f guard %.0f fighting %.0f moving %.0f busy %.0f hurt %.0f supply %.0f free %.0f\n",
				       now, me, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], v[11]);
				printf("GX_RUSH_POOL2 %u %d inBuilding %.0f inVehicle %.0f gIdle %.0f gGuard %.0f gMove %.0f gOther %.0f scout %.0f capture %.0f wing %.0f other %.0f\n",
				       now, me, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9]);
			}
			Object *availUnits[64];
			Real availDistHomeSqr[64];
			Int numAvail = 0;
			const Bool wholeArmy = TheGameLogic->followsAIRules( AI_RULES_RUSH_WHOLE_ARMY ) && isRushAI() &&
				now < 300u * LOGICFRAMES_PER_SECOND && !rushIsStalled( m_player );
			for( Object *ally = TheGameLogic->getFirstObject(); ally && numAvail < 64; ally = ally->getNextObject() )
			{
				if( ally->isEffectivelyDead() || ally->isContained() || ally->getControllingPlayer() != m_player || !maverickTakesOrders( ally ) )
					continue;
				const Bool gathering = maverickInTeamArray( ally->getTeam(), assemblingTeams, numAssembling );
				if( gathering && !wholeArmy )
					continue;
				if( ally->isKindOf( KINDOF_STRUCTURE ) || ally->isKindOf( KINDOF_AIRCRAFT ) || ally->isKindOf( KINDOF_DOZER ) || ally->isKindOf( KINDOF_HARVESTER ) )
					continue;
				if( maverickIsPureAASupport( ally ) || !ally->isKindOf( KINDOF_CAN_ATTACK ) )
					continue;
				if( ally->getID() == m_capturerID || ally->getID() == m_hijackerID ||
				    (!wholeArmy && (ally->getID() == m_scoutID[0] || ally->getID() == m_scoutID[1])) )
					continue;
				if (TheGameLogic->followsAIRules(AI_RULES_SMART_SORTIES) &&
				    (isOilCapturer(ally->getID()) || activeCaptureTarget(ally) != INVALID_ID)) continue;
				AIUpdateInterface *aAI = ally->getAI();
				if (!aAI)
					continue;
				if (wingGuardAssigned(ally->getID()) || reservedTechnicalSafety(ally->getID())) continue;
				const Coord3D *goal = aAI->isMoving() ? aAI->getGoalPosition() : nullptr;
				const Bool joining = plan.launch && plan.target && goal &&
					sqr(goal->x - plan.rally.x) + sqr(goal->y - plan.rally.y) < sqr(120.0f);
				const Bool guardingHome = wholeArmy && aAI->getAIStateType() == AI_GUARD &&
					wingDist( *ally->getPosition(), m_baseCenter ) <= sqr( m_baseRadius * 2.5f );
				// Members of a team still forming are free, except capture teams.
				const Int state = Int(aAI->getAIStateType());
				const Bool gatheringFree = gathering && !strstr(ally->getTeam()->getPrototype()->getName().str(), "Capture") &&
					(aAI->isIdle() || state == AI_MOVE_TO || state == AI_ATTACK_MOVE_TO || guardingHome);
				if (gathering && !gatheringFree)
					continue;
				const Bool rushScout = wholeArmy && (ally->getID() == m_scoutID[0] || ally->getID() == m_scoutID[1]);
				if (!aAI->isIdle() && !joining && !guardingHome && !rushScout && !gatheringFree)
					continue;
				const BodyModuleInterface *aBody = ally->getBodyModule();
				const Real aMaxHp = (aBody != nullptr) ? aBody->getMaxHealth() : 0.0f;
				const Real aHp = (aBody != nullptr && aMaxHp > 0.0f) ? WWMath::Div_Safe( aBody->getHealth(), aMaxHp, 1.0f ) : 1.0f;
				if( aHp < 0.70f )
					continue;
				Bool guardingExposedSupply = FALSE;
				for( Int s = 0; s < numExposedSupplies; ++s )
				{
					if( sqr( ally->getPosition()->x - exposedSupplies[ s ].x ) + sqr( ally->getPosition()->y - exposedSupplies[ s ].y ) <= sqr( 360.0f ) )
					{
						guardingExposedSupply = TRUE;
						break;
					}
				}
				if( guardingExposedSupply && !wholeArmy )
					continue;

				availUnits[ numAvail ] = ally;
				availDistHomeSqr[ numAvail ] = sqr( ally->getPosition()->x - m_baseCenter.x ) + sqr( ally->getPosition()->y - m_baseCenter.y );
				// GeneralsX @feature ClaudeCode 23/12/2026 Janis: later the artillery goes with the wave, for the defences,
				// rather than staying home as the reserve.
				if( TheGameLogic->followsAIRules( AI_RULES_LATE_ARTILLERY ) && now >= 600u * LOGICFRAMES_PER_SECOND &&
				    maverickIsLongRangeSiege( ally ) )
					availDistHomeSqr[ numAvail ] += sqr( 100000.0f );
				++numAvail;
			}

			const Bool earlyRush = (now < (UnsignedInt)(300 * LOGICFRAMES_PER_SECOND));
			const Int minWave = push ? 4 : (joint || rushOpening) ? 2 : (earlyRush ? 3 : 5);
			const Int reserveCount = wholeArmy ? 0 : joint ? numAvail / 4 : earlyRush ? ((numAvail >= 4) ? 1 : 0) : max<Int>( 2, (numAvail * 3) / 10 );
			// From the waves-from-results rule on, a wave after a bad one waits until it is bigger (see AIPlayerWaves.cpp).
			if( numAvail - reserveCount >= minWave && (push || joint || !TheGameLogic->followsAIRules( AI_RULES_WAVES_FROM_RESULTS ) ||
			    waveBigEnough( availUnits, reserveCount, numAvail, now )) )
			{
				for( Int i = 1; i < numAvail; ++i )
				{
					Object *keyObj = availUnits[ i ];
					Real keyDist = availDistHomeSqr[ i ];
					Int j = i - 1;
					while( j >= 0 && availDistHomeSqr[ j ] > keyDist )
					{
						availUnits[ j + 1 ] = availUnits[ j ];
						availDistHomeSqr[ j + 1 ] = availDistHomeSqr[ j ];
						--j;
					}
					availUnits[ j + 1 ] = keyObj;
					availDistHomeSqr[ j + 1 ] = keyDist;
				}
				Coord3D waveMoveTarget = rushTarget;
				const Real directDx = rushTarget.x - m_baseCenter.x;
				const Real directDy = rushTarget.y - m_baseCenter.y;
				const Real directDist = WWMath::Sqrtf( directDx * directDx + directDy * directDy );
				const Int launchCount = numAvail - reserveCount;
				Real sumWaveDistSqr = 0.0f;
				for( Int i = reserveCount; i < numAvail; ++i )
				{
					const Coord3D *uPos = availUnits[ i ]->getPosition();
					sumWaveDistSqr += sqr( uPos->x - rushTarget.x ) + sqr( uPos->y - rushTarget.y );
				}
				const Real avgWaveDistSqr = WWMath::Div_Safe( sumWaveDistSqr, (Real)launchCount, 0.0f );
				Coord3D mid;
				mid.x = (m_baseCenter.x + rushTarget.x) * 0.5f;
				mid.y = (m_baseCenter.y + rushTarget.y) * 0.5f;
				mid.z = TheTerrainLogic->getGroundHeight( mid.x, mid.y );

				if( !push && !atSupplies && directDist > 900.0f && avgWaveDistSqr > sqr( 900.0f ) && (earlyRush || (adaptive && rushIsStalled(m_player)) || m_influence.enemyAt( mid.x, mid.y ) > 0.0f) )
				{
					const Real perpX = -WWMath::Div_Safe( directDy, directDist, 0.0f );
					const Real perpY = WWMath::Div_Safe( directDx, directDist, 0.0f );
					const Real lat = min<Real>( 700.0f, directDist * 0.35f );
					Region3D extent;
					TheTerrainLogic->getExtent( &extent );
					const Real minX = extent.lo.x + 120.0f;
					const Real maxX = max<Real>( minX, extent.hi.x - 120.0f );
					const Real minY = extent.lo.y + 120.0f;
					const Real maxY = max<Real>( minY, extent.hi.y - 120.0f );

					Coord3D leftFlank;
					leftFlank.x = clamp( minX, mid.x + perpX * lat, maxX );
					leftFlank.y = clamp( minY, mid.y + perpY * lat, maxY );
					leftFlank.z = TheTerrainLogic->getGroundHeight( leftFlank.x, leftFlank.y );

					Coord3D rightFlank;
					rightFlank.x = clamp( minX, mid.x - perpX * lat, maxX );
					rightFlank.y = clamp( minY, mid.y - perpY * lat, maxY );
					rightFlank.z = TheTerrainLogic->getGroundHeight( rightFlank.x, rightFlank.y );

					const Real leftThreat = m_influence.enemyAt( leftFlank.x, leftFlank.y );
					const Real rightThreat = m_influence.enemyAt( rightFlank.x, rightFlank.y );
					if( WWMath::Fabs( leftThreat - rightThreat ) <= 1.0f )
						waveMoveTarget = (((now / ((adaptive ? 60u : 75u) * LOGICFRAMES_PER_SECOND)) % 2) == 0) ? leftFlank : rightFlank;
					else
						waveMoveTarget = (leftThreat < rightThreat) ? leftFlank : rightFlank;
				}

				Coord3D waveSiegePos = maverickComputeOffsetToward( waveMoveTarget, m_baseCenter, 260.0f );
				// GeneralsX @feature ClaudeCode 23/12/2026 Janis: the Nuke tank rush hits two supply spots at once.
				Coord3D secondTarget;
				Bool split = FALSE;
				if( launchCount >= 4 && nuclearTankRush() && !m_lostAttacks.any( now ) )
				{
					Real bestSecond = 0.0f;
					for( Object *enemy = TheGameLogic->getFirstObject(); enemy; enemy = enemy->getNextObject() )
					{
						if( enemy->isEffectivelyDead() || m_player->getRelationship( enemy->getTeam() ) != ENEMIES ||
						    !(enemy->isKindOf( KINDOF_CASH_GENERATOR ) || enemy->isKindOf( KINDOF_HARVESTER )) ||
						    !maverickKnowsAbout( enemy, me ) || wingDist( *enemy->getPosition(), rushTarget ) < sqr( 700.0f ) )
							continue;
						const Real d = wingDist( *enemy->getPosition(), m_baseCenter );
						if( !split || d < bestSecond )
						{
							bestSecond = d;
							secondTarget = *enemy->getPosition();
							split = TRUE;
						}
					}
					// No second supply spot seen yet: another enemy start, where its Supply Center stands.
					for( Int s = 0; !split && s < MAX_PLAYER_COUNT; ++s )
					{
						Coord3D there;
						if( m_startOccupied[ s ] && maverickStartPositionLoc( s, &there ) &&
						    wingDist( there, rushTarget ) >= sqr( 700.0f ) && wingDist( there, m_baseCenter ) >= sqr( 1500.0f ) )
						{
							secondTarget = there;
							split = TRUE;
						}
					}
					if( TheGlobalData->m_aiTrace )
						printf( "GX_NUKE_WAVE %u %d %d %d\n", now, me, launchCount, int( split ) );
					if( split && TheGlobalData->m_aiTrace )
						printf( "GX_NUKE_SPLIT %u %d %d %.0f %.0f %.0f %.0f\n", now, me, launchCount, rushTarget.x, rushTarget.y, secondTarget.x, secondTarget.y );
				}
				for( Int i = reserveCount; i < numAvail; ++i )
				{
					const Coord3D *dest = maverickIsLongRangeSiege( availUnits[ i ] ) ? &waveSiegePos : &waveMoveTarget;
					if( split && (i - reserveCount) % 2 == 1 )
						dest = &secondTarget;
					// Out of a script team, whose orders would call it back.
					if( wholeArmy && availUnits[ i ]->getTeam() != m_player->getDefaultTeam() )
						availUnits[ i ]->setTeam( m_player->getDefaultTeam() );
					for( Int s = 0; wholeArmy && s < MAX_AI_SCOUTS; ++s )
						if( m_scoutID[ s ] == availUnits[ i ]->getID() )
						{
							m_scoutID[ s ] = INVALID_ID;
							m_scoutsJoinedRushAt = now;
						}
					// GLA: the long way through the tunnel network, where a forward tunnel stands.
					if( TheGameLogic->followsAIRules( AI_RULES_TUNNEL_WAVES ) && sendThroughTunnel( availUnits[ i ], *dest ) )
						continue;
					availUnits[ i ]->getAI()->aiAttackMoveToPosition( dest, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI );
				}
				// GeneralsX @tweak ClaudeCode 20/12/2026 Janis: anti-air vehicles idle at home cover the wave against
				// aircraft, one for every three attackers.
				if( TheGameLogic->followsAIRules( AI_RULES_FIELD_FIXES ) )
				{
					Int escorts = launchCount / 3;
					for( Object *aa = TheGameLogic->getFirstObject(); aa && escorts > 0; aa = aa->getNextObject() )
					{
						if( aa->isEffectivelyDead() || aa->isContained() || aa->getControllingPlayer() != m_player || !maverickIsMobileAA( aa ) ||
						    !aa->getAI() || !aa->getAI()->isIdle() || aa->isKindOf( KINDOF_AIRCRAFT ) || aa->isKindOf( KINDOF_STRUCTURE ) ||
						    maverickInTeamArray( aa->getTeam(), assemblingTeams, numAssembling ) || wingGuardAssigned( aa->getID() ) )
							continue;
						aa->getAI()->aiAttackMoveToPosition( &waveSiegePos, NO_MAX_SHOTS_LIMIT, CMD_FROM_AI );
						--escorts;
						if( TheGlobalData->m_aiTrace )
							printf( "GX_AA_ESCORT %u %d %d %s\n", now, me, int( aa->getID() ), aa->getTemplate()->getName().str() );
					}
				}
				if( beaconTarget )
				{
					if (m_beaconWaveID != m_beaconID)
						m_beaconWaveFrame = 0;
					if (!m_beaconWaveFrame && m_beaconCall != BeaconHelp)
						m_beaconWaveFrame = now;
					m_beaconWaveID = m_beaconID;
					if (TheGlobalData->m_aiTrace)
						printf("GX_BEACON_WAVE %u %d %d %d %d %s\n", now, me, int(m_beaconID), int(m_beaconCall), launchCount, beaconTarget->getTemplate()->getName().str());
					if (m_beaconCall == BeaconHelp)
						reportAtBeacon("GUI:AIBeaconHelpGround", L"Helping with ground forces");
					else
						reportAtBeacon("GUI:AIBeaconGround", L"Attacking with ground forces");
				}
				m_strategy = beaconTarget ? "Ally's beacon" : push ? "Joining ally" : joint ? "Joint attack" : (rushOpening ? "Raiding economy" : "Attacking");
				m_maverickLastRushFrame = now;
				if( atSupplies )
				{
					m_strategy = "Securing supplies";
					m_supplyClearedAt = now;
					if( TheGlobalData->m_aiTrace )
						printf( "GX_SUPPLY_CLEAR %u %d %s %d %.0f %.0f\n", now, me, atSupplies->getTemplate()->getName().str(), launchCount, rushTarget.x, rushTarget.y );
				}
				m_wavesHeld = 0;
				if( !push && !joint && TheGameLogic->followsAIRules( AI_RULES_WAVES_FROM_RESULTS ) )
					recordWave( availUnits, reserveCount, numAvail );
			}
		}
	}
	useIdleArmy(scan);
}
