// GeneralsX @feature ClaudeCode 23/12/2026 Janis: players need no waypoints to know where the bases are and how to get
// there, so the AI should not either. Many custom maps carry only the start positions; EA's skirmish scripts then never
// launch their attack teams, never guard the base and build no flank defences.
#pragma once

class PolygonTrigger;

namespace AISkirmishMapData
{
/// Adds the skirmish AI data a map lacks: base perimeters and a combat zone from the start positions, and approach
/// paths along the ways the ground offers. Called once while the map loads, for new games and loaded saves alike (a
/// save counts the areas; waypoints are not saved, so a loaded game lays them again).
void complete();

/// Adds the standard "Skirmish..." players a map made without AI players lacks, so the standard skirmish scripts have
/// someone to run for. Called before the sides are prepared for a skirmish or multiplayer game.
void addSkirmishSides();

/// TRUE for an area complete() added. Game rules (No Rush) and the C++ AI's own base test keep their own fallbacks.
bool isComputed(const PolygonTrigger *area);

/// QA (GX_QA_STRIP_MAP_AI): play a map as if it had only start positions. Called before complete().
void stripForQA();
}
