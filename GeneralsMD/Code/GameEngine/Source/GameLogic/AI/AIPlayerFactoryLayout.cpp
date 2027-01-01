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

// AIPlayerFactoryLayout.cpp ///////////////////////////////////////////////////////////////////
// War Factory and Barracks as players place them for Humvees: beside each other, both fronts toward the same open ground.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "MaverickAI.h"
#include "Common/BuildAssistant.h"
#include "Common/ThingFactory.h"
#include "GameClient/TerrainVisual.h"
#include "GameLogic/AIRecord.h"

using namespace MaverickAI;

namespace
{
const Real OPEN_GROUND = 60.0f;	// from a front to the middle of the ground between them

Coord3D ahead(const Coord3D &from, Real direction, Real length)
{
	Coord3D at = {from.x + length * Cos(direction), from.y + length * Sin(direction), 0.0f};
	at.z = TheTerrainLogic->getGroundHeight(at.x, at.y);
	return at;
}

Real frontOf(const ThingTemplate *building)
{
	return building->getTemplateGeometryInfo().getMajorRadius();
}
}

Bool MaverickAI::isHumvee(const ThingTemplate *vehicle)
{
	return vehicle->isKindOf(KINDOF_VEHICLE) && strstr(vehicle->getName().str(), "VehicleHumvee") != nullptr;
}

// The building the planned one belongs beside: the first Barracks for the War Factory and the other way round.
const Object *AIPlayer::factoryPartner(const ThingTemplate *plan) const
{
	if (!TheGameLogic->followsAIRules(AI_RULES_FACTORY_BESIDE_BARRACKS) || !isMaverickAI() || TheGameLogic->isInSinglePlayerGame() || !m_baseCenterSet ||
	    !m_player->getSide().startsWith("America"))
		return nullptr;
	const Bool factory = plan->isKindOf(KINDOF_FS_WARFACTORY);
	if (!factory && !plan->isKindOf(KINDOF_FS_BARRACKS))
		return nullptr;
	const Object *partner = nullptr;
	for (const Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
	{
		if (o->getControllingPlayer() != m_player || o->isEffectivelyDead() || o->testStatus(OBJECT_STATUS_SOLD))
			continue;
		if (o->isKindOf(factory ? KINDOF_FS_WARFACTORY : KINDOF_FS_BARRACKS))
			return nullptr;	// further ones go where the plan has them
		if (o->isKindOf(factory ? KINDOF_FS_BARRACKS : KINDOF_FS_WARFACTORY) && wingDist(*o->getPosition(), m_baseCenter) < sqr(m_baseRadius * 1.5f) &&
		    (!partner || o->getID() < partner->getID()))
			partner = o;
	}
	return partner;
}

// Turned a quarter from its partner where that fits, else facing it; else the place stays as planned.
void AIPlayer::placeBesidePartner(const ThingTemplate *plan, const Object *dozer, Coord3D *pos, Real *angle)
{
	const Object *partner = factoryPartner(plan);
	if (!partner)
		return;
	static const Real TURNS[] = { 0.5f, -0.5f, 0.35f, -0.35f, 0.65f, -0.65f, 1.0f };	// of a half turn
	const Real faces = partner->getOrientation();
	Coord3D best = *pos;
	Real bestAngle = *angle, bestDist = 0.0f;
	Bool found = FALSE;
	for (Int gap = 0; gap < 4 && !found; ++gap)
	{
		const Coord3D ground = ahead(*partner->getPosition(), faces, frontOf(partner->getTemplate()) + OPEN_GROUND + 20.0f * gap);
		for (Int turn = 0; turn < 7; ++turn)
		{
			if (found && turn % 2 == 0)
				break;	// left and right are compared, then the next turn is tried
			const Real a = normalizeAngle(faces + TURNS[turn] * PI);
			const Coord3D at = ahead(ground, a + PI, frontOf(plan) + OPEN_GROUND + 20.0f * gap);
			if (!isOnBaseLevel(&at) || TheBuildAssistant->isLocationLegalToBuild(&at, plan, a, BuildAssistant::CLEAR_PATH | BuildAssistant::TERRAIN_RESTRICTIONS |
			    BuildAssistant::NO_OBJECT_OVERLAP | BuildAssistant::NO_ENEMY_OBJECT_OVERLAP, dozer, m_player) != LBC_OK)
				continue;
			const Real dist = wingDist(at, m_baseCenter);
			if (found && dist >= bestDist)
				continue;
			best = at;
			bestAngle = a;
			bestDist = dist;
			found = TRUE;
		}
	}
	TheTerrainVisual->removeAllBibs();
	if (TheGlobalData->m_aiTrace)
		printf("GX_FACTORY_PLACE %u %d %s %s %.0f\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), plan->getName().str(), found ? "beside" : "as_planned",
		       sqrtf(wingDist(best, *partner->getPosition())));
	*pos = best;
	*angle = bestAngle;
}

// New Humvees drive to the front of the nearest Barracks, where their soldiers come out.
void AIPlayer::rallyAtBarracks()
{
	if (!TheGameLogic->followsAIRules(AI_RULES_FACTORY_BESIDE_BARRACKS) || !isMaverickAI() || TheGameLogic->isInSinglePlayerGame())
		return;
	std::vector<const ThingTemplate *> humvees;
	for (const ThingTemplate *t = TheThingFactory->firstTemplate(); t; t = t->friend_getNextTemplate())
		if (isHumvee(t) && m_player->canBuild(t))
			humvees.push_back(t);
	for (Object *factory = humvees.empty() ? nullptr : TheGameLogic->getFirstObject(); factory; factory = factory->getNextObject())
	{
		ExitInterface *exit = factory->getControllingPlayer() == m_player && factory->isKindOf(KINDOF_FS_WARFACTORY) && !factory->isEffectivelyDead() &&
		    !factory->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) ? factory->getObjectExitInterface() : nullptr;
		if (!exit || std::none_of(humvees.begin(), humvees.end(), [&](const ThingTemplate *humvee) { return TheBuildAssistant->isPossibleToMakeUnit(factory, humvee); }))
			continue;
		const Object *barracks = nullptr;
		for (const Object *o = TheGameLogic->getFirstObject(); o; o = o->getNextObject())
			if (o->getControllingPlayer() == m_player && o->isKindOf(KINDOF_FS_BARRACKS) && !o->isEffectivelyDead() && !o->testStatus(OBJECT_STATUS_UNDER_CONSTRUCTION) &&
			    wingDist(*o->getPosition(), *factory->getPosition()) < sqr(1000.0f) &&
			    (!barracks || wingDist(*o->getPosition(), *factory->getPosition()) < wingDist(*barracks->getPosition(), *factory->getPosition())))
				barracks = o;
		if (!barracks)
			continue;
		const Coord3D front = ahead(*barracks->getPosition(), barracks->getOrientation(), frontOf(barracks->getTemplate()) + OPEN_GROUND);
		const Coord3D *now = exit->getRallyPoint();
		if (now && wingDist(*now, front) < sqr(10.0f))
			continue;
		{
			AIRecord::Act act(AIRecord::DID_RALLY_POINT, factory, front);
			exit->setRallyPoint(&front);
		}
		if (TheGlobalData->m_aiTrace)
			printf("GX_RALLY %u %d %d %.0f\n", TheGameLogic->getFrame(), m_player->getPlayerIndex(), int(factory->getID()), sqrtf(wingDist(front, *factory->getPosition())));
	}
}
