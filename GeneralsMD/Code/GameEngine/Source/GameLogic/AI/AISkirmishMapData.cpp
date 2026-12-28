// GeneralsX @feature ClaudeCode 23/12/2026 Skirmish AI data for maps that lack it (see AISkirmishMapData.h).
#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <algorithm>
#include <functional>
#include <queue>
#include <vector>

#include "Common/GameCommon.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/PlayerTemplate.h"
#include "Common/WellKnownKeys.h"
#include "GameLogic/SidesList.h"
#include "GameNetwork/GameInfo.h"
#include "GameLogic/AISkirmishMapData.h"
#include "GameLogic/AI.h"
#include "GameLogic/AIPathfind.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/PolygonTrigger.h"
#include "GameLogic/Scripts.h"
#include "GameLogic/TerrainLogic.h"
#include "GameLogic/Pathfinder/PathfindCell.h"

namespace
{
const Int MAX_STARTS = 8;
const char *const COMBAT_ZONE = "CombatZone";
const char *const APPROACHES[] = { SKIRMISH_CENTER, SKIRMISH_FLANK, SKIRMISH_BACKDOOR };
// Ways in: the shortest, then each found by keeping away from the ways before. The ground decides how many there are:
// one into a base on a plateau with one ramp, several across an open map.
const Real BASE_EXIT = 150.0f;      // ways start this far out of the Command Center, toward the other base
const Real BASE_SHARE = 0.2f;       // near the bases, within this share of their distance, ways may share the ground
const Int MOST_ROUTES = 5;
const Int ROUTE_ATTEMPTS = 10;
const Int ROUTE_PENALTY = 60;       // per coarse cell near a way already found, against 10 for a step
// Longest way worth attacking by, base to base against the shortest. On 30 official maps the map makers' Flank and
// Backdoor paths run a median 1.14 times their Center path, 9 in 10 within 1.9 times, and Tournament Desert's way
// round the outside 2.36 times.
const Real MOST_DETOUR = 2.4f;
// Two ways, not one: of its middle, a new way runs at least OWN_SHARE further than the gap from each way found, and
// at least OBSTACLE_CELLS closed coarse cells lie between them.
const Real OWN_SHARE = 0.5f;
const Real ROUTE_GAP_SHARE = 0.1f;  // the gap, as a share of the base distance, within the bounds below
const Real ROUTE_GAP_LEAST = 150.0f;
const Real ROUTE_GAP_MOST = 400.0f;
const Int OBSTACLE_CELLS = 12;
// No needless detour: the stretch of a way, this share of its length either side of where it runs furthest from the
// shortest, can be cut short by no more than a fifth.
const Real LOCAL_WINDOW = 0.25f;
const Real LOCAL_SHORTEST = 0.8f;
const Real ARRIVAL_RING = 0.35f;    // where a way's direction of arrival is read, as a share of the base distance
const Real WAYPOINT_SPACING = 120.0f;
// Measured on 30 official maps (113 bases): the inner perimeter reaches 0.43 and the outer one 0.54 of the way to
// the nearest other base (medians 685 and 825), and the combat zone covers the middle out to about the bases.
const Real INNER_PERIMETER_SHARE = 0.43f;
const Real OUTER_PERIMETER_SHARE = 0.54f;
const Real INNER_PERIMETER_MOST = 800.0f;
const Real OUTER_PERIMETER_MOST = 1000.0f;
const Real COMBAT_ZONE_SHARE = 1.2f;
const UnsignedInt FIRST_COMPUTED_WAYPOINT = TerrainLogic::FIRST_COMPUTED_WAYPOINT;

std::vector<const PolygonTrigger *> s_computed;
Bool s_missing[MAX_STARTS + 1][3];
Int s_searches = 0;
UnsignedInt s_nextWaypoint = FIRST_COMPUTED_WAYPOINT;

const Waypoint *startOf(Int start)
{
	AsciiString name;
	name.format("Player_%d_Start", start);
	return TheTerrainLogic->getWaypointByName(name);
}

Real distance(const Coord3D &a, const Coord3D &b)
{
	return WWMath::Sqrt(sqr(a.x - b.x) + sqr(a.y - b.y));
}

Coord3D toward(const Coord3D &from, const Coord3D &to, Real step)
{
	Coord3D p = from;
	const Real d = distance(from, to);
	if (d > step) {
		p.x += (to.x - from.x) * step / d;
		p.y += (to.y - from.y) * step / d;
	}
	p.z = TheTerrainLogic->getGroundHeight(p.x, p.y);
	return p;
}

Bool hasPath(const AsciiString &label)
{
	Coord3D origin;
	origin.zero();
	return TheTerrainLogic->getClosestWaypointOnPath(&origin, label) != nullptr;
}

void addCircle(const char *name, const Coord3D &center, Real radius)
{
	Region3D extent;
	TheTerrainLogic->getExtent(&extent);
	const Int CORNERS = 16;
	PolygonTrigger *area = newInstance(PolygonTrigger)(CORNERS);
	for (Int i = 0; i < CORNERS; ++i) {
		const Real a = 2.0f * PI * i / CORNERS;
		ICoord3D p;
		p.x = REAL_TO_INT(clamp(extent.lo.x, center.x + radius * Cos(a), extent.hi.x));
		p.y = REAL_TO_INT(clamp(extent.lo.y, center.y + radius * Sin(a), extent.hi.y));
		p.z = 0;
		area->addPoint(p);
	}
	area->setTriggerName(name);
	// Last in the list: an object remembers only a few of the areas it is in, and the map's own scripts need theirs.
	PolygonTrigger *last = PolygonTrigger::getFirstPolygonTrigger();
	while (last && last->getNext())
		last = last->getNext();
	if (last)
		last->setNextPoly(area);
	else
		PolygonTrigger::addPolygonTrigger(area);
	s_computed.push_back(area);
}

// The ways between bases are found on a coarse copy of the pathfinder's map, COARSE_CELLS cells on a side per coarse
// cell: a search over the whole map then costs a few milliseconds where the pathfinder's own takes up to a twentieth
// of a second on a big map, and it can be told to keep away from ways already found.
const Int COARSE_CELLS = 4;
const Real COARSE_SIZE = PATHFIND_CELL_SIZE_F * COARSE_CELLS;
const Int OPEN_CELLS = 9;	// of the 16 pathfinder cells, so a gap a tank cannot pass stays closed
const Int STEP = 10, DIAGONAL = 14;
const Int UNREACHED = 0x7fffffff;

struct CoarseMap
{
	Real left, bottom;
	Int width, height;
	std::vector<unsigned char> open;
	std::vector<Coord3D> spot; // a clear point in each open cell, where a waypoint can stand
};
CoarseMap s_map;

/// Ground a tank can stand on: clear ground, or the deck of a bridge.
Bool openGround(const Coord3D &at)
{
	Coord3D above = at;
	above.z = TheTerrainLogic->getGroundHeight(at.x, at.y) + 1000.0f;
	PathfindLayerEnum layer = TheTerrainLogic->getHighestLayerForDestination(&above, TRUE);
	if (layer == LAYER_WALL)
		layer = LAYER_GROUND;
	const PathfindCell *cell = TheAI->pathfinder()->getCell(layer, &above);
	return cell && cell->getType() == PathfindCell::CELL_CLEAR;
}

void buildCoarseMap()
{
	Region3D extent;
	TheTerrainLogic->getExtent(&extent);
	s_map.left = extent.lo.x;
	s_map.bottom = extent.lo.y;
	s_map.width = max(1, (Int)REAL_TO_INT_CEIL((extent.hi.x - extent.lo.x) / COARSE_SIZE));
	s_map.height = max(1, (Int)REAL_TO_INT_CEIL((extent.hi.y - extent.lo.y) / COARSE_SIZE));
	s_map.open.assign(s_map.width * s_map.height, 0);
	s_map.spot.assign(s_map.width * s_map.height, Coord3D());
	for (Int cy = 0; cy < s_map.height; ++cy) {
		for (Int cx = 0; cx < s_map.width; ++cx) {
			const Int index = cy * s_map.width + cx;
			Coord3D centre;
			centre.x = s_map.left + (cx + 0.5f) * COARSE_SIZE;
			centre.y = s_map.bottom + (cy + 0.5f) * COARSE_SIZE;
			Int count = 0;
			Real best = 0.0f;
			for (Int j = 0; j < COARSE_CELLS; ++j) {
				for (Int i = 0; i < COARSE_CELLS; ++i) {
					Coord3D p;
					p.x = s_map.left + (cx * COARSE_CELLS + i + 0.5f) * PATHFIND_CELL_SIZE_F;
					p.y = s_map.bottom + (cy * COARSE_CELLS + j + 0.5f) * PATHFIND_CELL_SIZE_F;
					if (!openGround(p))
						continue;
					const Real d = distance(p, centre);
					if (count == 0 || d < best) {
						best = d;
						s_map.spot[index] = p;
					}
					++count;
				}
			}
			s_map.open[index] = count >= OPEN_CELLS;
		}
	}
}

/// The open coarse cell nearest a point, or -1.
Int nearestOpenCell(const Coord3D &at)
{
	const Int x = clamp(0, (Int)REAL_TO_INT_FLOOR((at.x - s_map.left) / COARSE_SIZE), s_map.width - 1);
	const Int y = clamp(0, (Int)REAL_TO_INT_FLOOR((at.y - s_map.bottom) / COARSE_SIZE), s_map.height - 1);
	for (Int ring = 0; ring < 16; ++ring) {
		Int best = -1;
		Real bestDistance = 0.0f;
		for (Int cy = y - ring; cy <= y + ring; ++cy) {
			for (Int cx = x - ring; cx <= x + ring; ++cx) {
				if (cx < 0 || cy < 0 || cx >= s_map.width || cy >= s_map.height)
					continue;
				if (max(abs(cx - x), abs(cy - y)) != ring || !s_map.open[cy * s_map.width + cx])
					continue;
				const Real d = distance(s_map.spot[cy * s_map.width + cx], at);
				if (best < 0 || d < bestDistance) {
					best = cy * s_map.width + cx;
					bestDistance = d;
				}
			}
		}
		if (best >= 0)
			return best;
	}
	return -1;
}

/// Cheapest way over the coarse map, each cell costing its step plus its penalty, if any. Integer costs, and the
/// search order fixed by cost and then cell, so every machine finds the same way.
Bool coarseSearch(Int from, Int to, const std::vector<Int> *penalty, std::vector<Int> &cells)
{
	static const Int DX[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
	static const Int DY[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
	++s_searches;
	const Int count = s_map.width * s_map.height;
	std::vector<Int> cost(count, UNREACHED), parent(count, -1);
	typedef std::pair<Int, Int> Entry;
	std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry> > frontier;
	cost[from] = 0;
	frontier.push(Entry(0, from));
	while (!frontier.empty()) {
		const Entry e = frontier.top();
		frontier.pop();
		if (e.first != cost[e.second])
			continue;
		if (e.second == to)
			break;
		const Int x = e.second % s_map.width, y = e.second / s_map.width;
		for (Int d = 0; d < 8; ++d) {
			const Int nx = x + DX[d], ny = y + DY[d];
			if (nx < 0 || ny < 0 || nx >= s_map.width || ny >= s_map.height)
				continue;
			const Int next = ny * s_map.width + nx;
			if (!s_map.open[next])
				continue;
			// No squeezing between two closed cells that touch at a corner.
			if (d >= 4 && (!s_map.open[y * s_map.width + nx] || !s_map.open[ny * s_map.width + x]))
				continue;
			const Int c = e.first + (d >= 4 ? DIAGONAL : STEP) + (penalty ? (*penalty)[next] : 0);
			if (c < cost[next]) {
				cost[next] = c;
				parent[next] = e.second;
				frontier.push(Entry(c, next));
			}
		}
	}
	if (cost[to] == UNREACHED)
		return FALSE;
	cells.clear();
	for (Int c = to; c != -1; c = parent[c])
		cells.push_back(c);
	std::reverse(cells.begin(), cells.end());
	return TRUE;
}

void toPoints(const std::vector<Int> &cells, std::vector<Coord3D> &points)
{
	points.clear();
	for (size_t i = 0; i < cells.size(); ++i)
		points.push_back(s_map.spot[cells[i]]);
}

Real lengthOf(const std::vector<Coord3D> &points, size_t first, size_t last)
{
	Real sum = 0.0f;
	for (size_t i = first + 1; i <= last && i < points.size(); ++i)
		sum += distance(points[i - 1], points[i]);
	return sum;
}

Real lengthOf(const std::vector<Coord3D> &points)
{
	return points.empty() ? 0.0f : lengthOf(points, 0, points.size() - 1);
}

Real distanceToWay(const Coord3D &p, const std::vector<Coord3D> &way)
{
	Real best = -1.0f;
	for (size_t i = 0; i < way.size(); ++i) {
		const Coord3D &a = way[i];
		const Coord3D &b = i + 1 < way.size() ? way[i + 1] : way[i];
		const Real dx = b.x - a.x, dy = b.y - a.y;
		const Real lengthSqr = dx * dx + dy * dy;
		Real t = lengthSqr > 0.0f ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / lengthSqr : 0.0f;
		t = clamp(0.0f, t, 1.0f);
		const Real d = WWMath::Sqrt(sqr(a.x + t * dx - p.x) + sqr(a.y + t * dy - p.y));
		if (best < 0.0f || d < best)
			best = d;
	}
	return best;
}

/// Whether a point lies in the middle of the way between two bases, away from both, where ways are told apart.
Bool inMiddle(const Coord3D &p, const Coord3D &home, const Coord3D &target)
{
	const Real away = distance(home, target) * BASE_SHARE;
	return distance(p, home) >= away && distance(p, target) >= away;
}

/// Share of the middle of one way that runs further than the gap from the other.
Real shareApart(const std::vector<Coord3D> &way, const std::vector<Coord3D> &other, const Coord3D &home, const Coord3D &target, Real gap)
{
	Int middle = 0, apart = 0;
	for (size_t i = 0; i < way.size(); ++i) {
		if (!inMiddle(way[i], home, target))
			continue;
		++middle;
		if (distanceToWay(way[i], other) > gap)
			++apart;
	}
	return middle > 0 ? (Real)apart / middle : 0.0f;
}

/// A way that keeps away from those found before is a real way only if no stretch of it could be cut short: a detour
/// into a pocket of the map fails, the way round the other side of a hill passes. The stretch is centred where the
/// way runs furthest from the shortest one.
Bool locallyShortest(const std::vector<Int> &cells, const std::vector<Coord3D> &way, const std::vector<Coord3D> &shortest)
{
	size_t mid = 0;
	Real furthest = -1.0f;
	for (size_t i = 0; i < way.size(); ++i) {
		const Real d = distanceToWay(way[i], shortest);
		if (d > furthest) {
			furthest = d;
			mid = i;
		}
	}
	const Real window = lengthOf(way) * LOCAL_WINDOW;
	size_t first = mid, last = mid;
	for (Real run = 0.0f; first > 0 && run < window; --first)
		run += distance(way[first - 1], way[first]);
	for (Real run = 0.0f; last + 1 < way.size() && run < window; ++last)
		run += distance(way[last], way[last + 1]);
	std::vector<Int> cut;
	std::vector<Coord3D> points;
	if (first == last || !coarseSearch(cells[first], cells[last], nullptr, cut))
		return FALSE;
	toPoints(cut, points);
	return lengthOf(points) >= LOCAL_SHORTEST * lengthOf(way, first, last);
}

/// How many closed coarse cells lie between two ways that leave and reach the same cells: the ways are two sides of
/// one ring, and a row of the map is inside it between every other crossing.
Int closedBetween(const std::vector<Int> &one, const std::vector<Int> &other)
{
	std::vector<Int> ring(one);
	ring.insert(ring.end(), other.rbegin(), other.rend());
	Int lowest = s_map.height, highest = -1;
	for (size_t i = 0; i < ring.size(); ++i) {
		lowest = min(lowest, ring[i] / s_map.width);
		highest = max(highest, ring[i] / s_map.width);
	}
	Int closed = 0;
	std::vector<Real> crossings;
	for (Int y = lowest; y <= highest; ++y) {
		crossings.clear();
		for (size_t i = 0; i < ring.size(); ++i) {
			const Int a = ring[i], b = ring[(i + 1) % ring.size()];
			const Int ay = a / s_map.width, by = b / s_map.width;
			if ((ay <= y) == (by <= y))
				continue;
			const Real ax = (Real)(a % s_map.width), bx = (Real)(b % s_map.width);
			crossings.push_back(ax + (bx - ax) * (y - ay) / (Real)(by - ay));
		}
		std::sort(crossings.begin(), crossings.end());
		for (size_t i = 0; i + 1 < crossings.size(); i += 2)
			for (Int x = (Int)REAL_TO_INT_CEIL(crossings[i]); x < crossings[i + 1]; ++x)
				if (x >= 0 && x < s_map.width && !s_map.open[y * s_map.width + x])
					++closed;
	}
	return closed;
}

struct Route
{
	std::vector<Int> cells;
	std::vector<Coord3D> points;
	Real length;
};

/// The ways from one base to another that the ground offers: the shortest, then each way found by keeping away from
/// those before it, as long as it goes round ground no tank can cross and makes no needless detour. A base with one way in
/// gets one; an open map gets several.
void findRoutes(const Coord3D &home, const Coord3D &target, std::vector<Route> &routes)
{
	routes.clear();
	const Int from = nearestOpenCell(toward(home, target, BASE_EXIT));
	const Int to = nearestOpenCell(toward(target, home, BASE_EXIT));
	std::vector<Int> cells;
	if (from < 0 || to < 0 || from == to || !coarseSearch(from, to, nullptr, cells))
		return;
	Route shortest;
	shortest.cells = cells;
	toPoints(cells, shortest.points);
	shortest.length = lengthOf(shortest.points);
	routes.push_back(shortest);

	const Real gap = clamp(ROUTE_GAP_LEAST, distance(home, target) * ROUTE_GAP_SHARE, ROUTE_GAP_MOST);
	const Int reach = (Int)REAL_TO_INT_CEIL(gap / COARSE_SIZE);
	std::vector<Int> penalty(s_map.width * s_map.height, 0);
	std::vector<Coord3D> last = shortest.points;
	for (Int attempt = 0; attempt < ROUTE_ATTEMPTS && (Int)routes.size() < MOST_ROUTES; ++attempt) {
		// Keep away from the last way found, except near the bases, which every way has to leave and reach.
		for (size_t i = 0; i < last.size(); ++i) {
			if (!inMiddle(last[i], home, target))
				continue;
			const Int x = (Int)REAL_TO_INT_FLOOR((last[i].x - s_map.left) / COARSE_SIZE);
			const Int y = (Int)REAL_TO_INT_FLOOR((last[i].y - s_map.bottom) / COARSE_SIZE);
			for (Int cy = max(0, y - reach); cy <= min(s_map.height - 1, y + reach); ++cy)
				for (Int cx = max(0, x - reach); cx <= min(s_map.width - 1, x + reach); ++cx)
					if (sqr(cx - x) + sqr(cy - y) <= sqr(reach))
						penalty[cy * s_map.width + cx] = ROUTE_PENALTY;
		}
		if (!coarseSearch(from, to, &penalty, cells))
			break;
		Route route;
		route.cells = cells;
		toPoints(cells, route.points);
		route.length = lengthOf(route.points);
		// Base to base, as the map makers' paths were measured.
		if (route.length + 2.0f * BASE_EXIT > (shortest.length + 2.0f * BASE_EXIT) * MOST_DETOUR)
			break;
		last = route.points;
		// A way of its own runs apart from each way found, with ground no tank can cross between them: a lane beside
		// another in the same open field is the same way.
		Bool own = TRUE;
		for (size_t r = 0; r < routes.size() && own; ++r)
			own = shareApart(route.points, routes[r].points, home, target, gap) >= OWN_SHARE
				&& closedBetween(route.cells, routes[r].cells) >= OBSTACLE_CELLS;
		if (own && locallyShortest(cells, route.points, shortest.points))
			routes.push_back(route);
	}
}

/// How far round a way comes in to its target: the cosine between where it arrives from and where the attacker sits.
/// 1 is head on, -1 from right behind.
Real arrival(const std::vector<Coord3D> &way, const Coord3D &home, const Coord3D &target)
{
	const Real ring = distance(home, target) * ARRIVAL_RING;
	Coord3D p = way.back();
	for (size_t i = way.size(); i > 0; --i) {
		p = way[i - 1];
		if (distance(p, target) > ring)
			break;
	}
	const Real ax = p.x - target.x, ay = p.y - target.y, hx = home.x - target.x, hy = home.y - target.y;
	const Real norms = WWMath::Sqrt((ax * ax + ay * ay) * (hx * hx + hy * hy));
	return norms > 0.0f ? (ax * hx + ay * hy) / norms : 1.0f;
}

void addWay(const std::vector<Coord3D> &points, const AsciiString labels[3])
{
	Waypoint *previous = nullptr;
	Coord3D last = points.front();
	for (size_t i = 0; i < points.size(); ++i) {
		const Bool end = i + 1 == points.size();
		if (i > 0 && !end && distance(last, points[i]) < WAYPOINT_SPACING)
			continue;
		Coord3D p = points[i];
		p.z = TheTerrainLogic->getGroundHeight(p.x, p.y);
		AsciiString name;
		name.format("GX_%s_%u", labels[0].str(), (unsigned)s_nextWaypoint);
		Waypoint *way = newInstance(Waypoint)((WaypointID)s_nextWaypoint++, name, &p, labels[0], labels[1], labels[2], false);
		TheTerrainLogic->addComputedWaypoint(way);
		if (previous)
			previous->addLink(way);
		previous = way;
		last = p;
	}
}

/// Which side of the shortest way a way runs, seen from the attacker: where it is furthest from it.
Int sideOf(const std::vector<Coord3D> &way, const std::vector<Coord3D> &shortest, const Coord3D &home, const Coord3D &target)
{
	size_t widest = 0;
	Real furthest = -1.0f;
	for (size_t i = 0; i < way.size(); ++i) {
		const Real d = distanceToWay(way[i], shortest);
		if (d > furthest) {
			furthest = d;
			widest = i;
		}
	}
	const Real cross = (target.x - home.x) * (way[widest].y - home.y) - (target.y - home.y) * (way[widest].x - home.x);
	return cross >= 0.0f ? 1 : -1;
}

const char *qaRouteTag(Bool center, Bool flank, Bool backdoor)
{
	static const char *const TAGS[] = { "-", "B", "F", "FB", "C", "CB", "CF", "CFB" };
	return TAGS[(center ? 4 : 0) + (flank ? 2 : 0) + (backdoor ? 1 : 0)];
}

/// Gives the attack labels the map lacks for one base to the ways in from one attacker: Center the shortest, Backdoor
/// the one that comes round furthest, Flank the shortest other. With fewer ways, labels share one.
void labelRoutes(const std::vector<Route> &routes, Bool reversed, const Coord3D &home, const Coord3D &target, Int targetStart)
{
	if (routes.empty())
		return;
	std::vector<std::vector<Coord3D> > ways(routes.size());
	for (size_t r = 0; r < routes.size(); ++r) {
		ways[r] = routes[r].points;
		if (reversed)
			std::reverse(ways[r].begin(), ways[r].end());
	}
	size_t chosen[3] = { 0, 0, 0 };
	if (routes.size() > 1) {
		size_t backdoor = 1;
		for (size_t r = 2; r < routes.size(); ++r)
			if (arrival(ways[r], home, target) < arrival(ways[backdoor], home, target))
				backdoor = r;
		chosen[2] = backdoor;
		// Flank: the shortest way on the other side from the backdoor, so the attacks spread out; else the shortest other.
		chosen[1] = routes.size();
		for (size_t r = 1; r < routes.size(); ++r)
			if (r != backdoor && sideOf(ways[r], ways[0], home, target) != sideOf(ways[backdoor], ways[0], home, target))
				if (chosen[1] == routes.size())
					chosen[1] = r;
		for (size_t r = 1; r < routes.size() && chosen[1] == routes.size(); ++r)
			if (r != backdoor)
				chosen[1] = r;
		if (chosen[1] == routes.size())
			chosen[1] = backdoor;
	}
	for (size_t r = 0; r < routes.size(); ++r) {
		AsciiString labels[3];
		Int count = 0;
		for (Int k = 0; k < 3; ++k) {
			if (chosen[k] != r || !s_missing[targetStart][k])
				continue;
			labels[count++].format("%s%d", APPROACHES[k], targetStart);
		}
		if (count > 0)
			addWay(ways[r], labels);
	}
	if (getenv("GX_QA_MAP_AI_STATS")) {
		printf("GX_MAPAI routes to=%d ways=%d", targetStart, (Int)routes.size());
		for (size_t r = 0; r < routes.size(); ++r)
			printf(" %.0f/%.2f%s", routes[r].length, arrival(ways[r], home, target),
				qaRouteTag(r == chosen[0], r == chosen[1], r == chosen[2]));
		printf("\n");
	}
}

void qaReport(const char *when)
{
	if (!getenv("GX_QA_MAP_AI_STATS"))
		return;
	if (getenv("GX_QA_MAP_AI_WAYPOINTS") && !strcmp(when, "map")) {
		for (Waypoint *w = TheTerrainLogic->getFirstWaypoint(); w; w = w->getNext()) {
			if (w->getPathLabel1().isEmpty() && w->getPathLabel2().isEmpty() && w->getPathLabel3().isEmpty())
				continue;
			printf("GX_MAPAI wp %u %.0f %.0f %s|%s|%s links=", (unsigned)w->getID(), w->getLocation()->x, w->getLocation()->y,
				w->getPathLabel1().str(), w->getPathLabel2().str(), w->getPathLabel3().str());
			for (Int i = 0; i < w->getNumLinks(); ++i)
				printf("%u,", (unsigned)w->getLink(i)->getID());
			printf("\n");
		}
	}
	for (Int start = 1; start <= MAX_STARTS; ++start) {
		const Waypoint *home = startOf(start);
		if (!home)
			continue;
		Real nearest = 0.0f;
		for (Int other = 1; other <= MAX_STARTS; ++other) {
			const Waypoint *o = startOf(other);
			if (o && other != start && (nearest == 0.0f || distance(*home->getLocation(), *o->getLocation()) < nearest))
				nearest = distance(*home->getLocation(), *o->getLocation());
		}
		printf("GX_MAPAI %s start=%d at=%.0f,%.0f nearest=%.0f", when, start, home->getLocation()->x, home->getLocation()->y, nearest);
		const char *perimeters[] = { INNER_PERIMETER, OUTER_PERIMETER };
		for (Int k = 0; k < 2; ++k) {
			AsciiString name;
			name.format("%s%d", perimeters[k], start);
			const PolygonTrigger *area = TheTerrainLogic->getTriggerAreaByName(name);
			Real sum = 0.0f, most = 0.0f;
			for (Int i = 0; area && i < area->getNumPoints(); ++i) {
				Coord3D p;
				p.x = (Real)area->getPoint(i)->x;
				p.y = (Real)area->getPoint(i)->y;
				const Real r = distance(p, *home->getLocation());
				sum += r;
				most = r > most ? r : most;
			}
			if (area)
				printf(" %s=%.0f/%.0f%s", perimeters[k], sum / area->getNumPoints(), most, AISkirmishMapData::isComputed(area) ? "c" : "");
			else
				printf(" %s=-", perimeters[k]);
		}
		for (Int k = 0; k < 3; ++k) {
			AsciiString label;
			label.format("%s%d", APPROACHES[k], start);
			Int count = 0;
			Real closest = 0.0f, farthest = 0.0f;
			for (Waypoint *w = TheTerrainLogic->getFirstWaypoint(); w; w = w->getNext()) {
				if (label.compareNoCase(w->getPathLabel1()) && label.compareNoCase(w->getPathLabel2()) && label.compareNoCase(w->getPathLabel3()))
					continue;
				const Real r = distance(*w->getLocation(), *home->getLocation());
				closest = count == 0 || r < closest ? r : closest;
				farthest = r > farthest ? r : farthest;
				++count;
			}
			printf(" %s=%d:%.0f-%.0f", APPROACHES[k], count, closest, farthest);
		}
		printf("\n");
	}
	for (const PolygonTrigger *area = PolygonTrigger::getFirstPolygonTrigger(); area; area = area->getNext()) {
		Coord3D c;
		area->getCenterPoint(&c);
		printf("GX_MAPAI %s area=%s at=%.0f,%.0f radius=%.0f\n", when, area->getTriggerName().str(), c.x, c.y, area->getRadius());
	}
	fflush(stdout);
}

/// The approach paths each base lacks, along the ways the ground offers. While the map loads: in a new game the
/// pathfinder's map already holds the terrain, the bridges and every building, start ones included. A loaded game
/// gets the ways of its save instead (TerrainLogic::xferComputedWaypoints).
void layApproachPaths(const Coord3D starts[])
{
	const clock_t began = clock();
	std::vector<std::pair<Int, Int> > pairs;
	// Only the bases someone starts in get ways in: an eight-player map played one on one needs two.
	Bool taken[MAX_STARTS + 1] = {};
	for (Int i = 0; i < ThePlayerList->getPlayerCount(); ++i) {
		Player *player = ThePlayerList->getNthPlayer(i);
		const Int start = player && player->isPlayableSide() ? player->getMpStartIndex() + 1 : 0;
		if (start >= 1 && start <= MAX_STARTS && startOf(start))
			taken[start] = TRUE;
	}
	for (Int s = 1; s <= MAX_STARTS; ++s) {
		for (Int k = 0; k < 3; ++k) {
			AsciiString label;
			label.format("%s%d", APPROACHES[k], s);
			s_missing[s][k] = taken[s] && !hasPath(label);
		}
	}
	for (Int a = 1; a <= MAX_STARTS; ++a)
		for (Int b = a + 1; b <= MAX_STARTS; ++b)
			if (taken[a] && taken[b] && (s_missing[a][0] || s_missing[a][1] || s_missing[a][2] || s_missing[b][0] || s_missing[b][1] || s_missing[b][2]))
				pairs.push_back(std::make_pair(a, b));
	if (pairs.empty())
		return;
	buildCoarseMap();
	for (size_t p = 0; p < pairs.size(); ++p) {
		// One search serves both directions: the ways from a to b, walked backwards, lead from b to a.
		const Int a = pairs[p].first, b = pairs[p].second;
		std::vector<Route> routes;
		findRoutes(starts[a], starts[b], routes);
		if (const char *dump = getenv("GX_QA_MAP_AI_DUMP")) {
			if (FILE *out = fopen(dump, "a")) {
				if (p == 0) {
					fprintf(out, "grid %d %d %.0f %.0f %.0f\n", s_map.width, s_map.height, s_map.left, s_map.bottom, COARSE_SIZE);
					for (Int y = 0; y < s_map.height; ++y) {
						for (Int x = 0; x < s_map.width; ++x)
							fputc(s_map.open[y * s_map.width + x] ? '1' : '0', out);
						fputc('\n', out);
					}
				}
				for (size_t r = 0; r < routes.size(); ++r) {
					fprintf(out, "route %d %d %d", a, b, (Int)r);
					for (size_t i = 0; i < routes[r].points.size(); ++i)
						fprintf(out, " %.0f,%.0f", routes[r].points[i].x, routes[r].points[i].y);
					fputc('\n', out);
				}
				fclose(out);
			}
		}
		labelRoutes(routes, FALSE, starts[a], starts[b], b);
		labelRoutes(routes, TRUE, starts[b], starts[a], a);
	}
	if (getenv("GX_QA_MAP_AI_STATS"))
		printf("GX_MAPAI pairs=%d ms=%ld searches=%d grid=%dx%d\n", (Int)pairs.size(), (long)((clock() - began) * 1000 / CLOCKS_PER_SEC),
			s_searches, s_map.width, s_map.height);
	qaReport("paths");
}
}

void AISkirmishMapData::addSkirmishSides()
{
	if (!TheGameLogic->followsAIRules(AI_RULES_STANDARD_SKIRMISH_SIDES) || !TheGameInfo)
		return;
	Bool ai = FALSE;
	for (Int i = 0; i < MAX_SLOTS; ++i)
		if (TheGameInfo->getConstSlot(i) && TheGameInfo->getConstSlot(i)->isAI())
			ai = TRUE;
	if (!ai)
		return;
	for (Int i = 0; i < TheSidesList->getNumSides(); ++i) {
		SidesInfo *side = TheSidesList->getSideInfo(i);
		if (side->getDict()->getAsciiString(TheKey_playerName).startsWith("Skirmish"))
			return;
		// A map with AI scripts of its own keeps them: the standard ones only load when no side has any.
		ScriptList *scripts = side->getScriptList();
		if (side->getDict()->getAsciiString(TheKey_playerFaction) != "FactionCivilian" && scripts && (scripts->getScript() || scripts->getScriptGroup()))
			return;
	}
	std::vector<const PlayerTemplate *> factions;
	for (Int t = 0; t < ThePlayerTemplateStore->getPlayerTemplateCount(); ++t) {
		const PlayerTemplate *faction = ThePlayerTemplateStore->getNthPlayerTemplate(t);
		if (faction && faction->isPlayableSide() && faction->getName().startsWith("Faction"))
			factions.push_back(faction);
	}
	if (TheSidesList->getNumSides() + (Int)factions.size() > MAX_PLAYER_COUNT) {
		// No room for all beside the map's own sides: the ones AI players use go first.
		std::stable_partition(factions.begin(), factions.end(), [](const PlayerTemplate *faction) {
			for (Int i = 0; i < MAX_SLOTS; ++i) {
				const GameSlot *slot = TheGameInfo->getConstSlot(i);
				if (slot && slot->isAI() && ThePlayerTemplateStore->getNthPlayerTemplate(slot->getPlayerTemplate()) == faction)
					return true;
			}
			return false;
		});
	}
	// As a map made for skirmish carries them: SkirmishAmerica for FactionAmerica, each with its default team.
	for (const PlayerTemplate *faction : factions) {
		if (TheSidesList->getNumSides() >= MAX_PLAYER_COUNT)
			break;
		AsciiString name("Skirmish");
		name.concat(faction->getName().str() + 7);
		UnicodeString display;
		display.translate(name);
		Dict side;
		side.setAsciiString(TheKey_playerName, name);
		side.setBool(TheKey_playerIsHuman, false);
		side.setUnicodeString(TheKey_playerDisplayName, display);
		side.setAsciiString(TheKey_playerFaction, faction->getName());
		side.setAsciiString(TheKey_playerAllies, AsciiString::TheEmptyString);
		side.setAsciiString(TheKey_playerEnemies, AsciiString::TheEmptyString);
		TheSidesList->addSide(&side);
		AsciiString teamName("team");
		teamName.concat(name);
		Dict team;
		team.setAsciiString(TheKey_teamName, teamName);
		team.setAsciiString(TheKey_teamOwner, name);
		team.setBool(TheKey_teamIsSingleton, true);
		TheSidesList->addTeam(&team);
	}
}

bool AISkirmishMapData::isComputed(const PolygonTrigger *area)
{
	for (size_t i = 0; i < s_computed.size(); ++i)
		if (s_computed[i] == area)
			return true;
	return false;
}

Int AISkirmishMapData::getComputedAreaCount()
{
	return (Int)s_computed.size();
}

void AISkirmishMapData::stripForQA()
{
	if (!getenv("GX_QA_STRIP_MAP_AI"))
		return;
	// Renamed, not removed: a save counts the map's areas.
	for (PolygonTrigger *area = PolygonTrigger::getFirstPolygonTrigger(); area; area = area->getNext()) {
		const AsciiString &name = area->getTriggerName();
		if (name.startsWith(INNER_PERIMETER) || name.startsWith(OUTER_PERIMETER) || name.startsWith(COMBAT_ZONE)) {
			AsciiString hidden = "GX_QA_hidden_";
			hidden.concat(name);
			area->setTriggerName(hidden);
		}
	}
	for (Waypoint *w = TheTerrainLogic->getFirstWaypoint(); w; w = w->getNext())
		if (!w->getPathLabel1().isEmpty() || !w->getPathLabel2().isEmpty() || !w->getPathLabel3().isEmpty())
			w->setPathLabels(AsciiString::TheEmptyString, AsciiString::TheEmptyString, AsciiString::TheEmptyString);
}

void AISkirmishMapData::complete()
{
	s_computed.clear();
	s_nextWaypoint = FIRST_COMPUTED_WAYPOINT;
	s_searches = 0;
	s_map = CoarseMap();
	qaReport("map");
	if (!TheGameLogic->followsAIRules(AI_RULES_COMPUTED_MAP_DATA))
		return;

	Coord3D starts[MAX_STARTS + 1];
	Bool used[MAX_STARTS + 1];
	Int count = 0;
	Coord3D middle;
	middle.zero();
	for (Int s = 1; s <= MAX_STARTS; ++s) {
		const Waypoint *w = startOf(s);
		used[s] = w != nullptr;
		if (!w)
			continue;
		starts[s] = *w->getLocation();
		middle.x += starts[s].x;
		middle.y += starts[s].y;
		++count;
	}
	if (count < 2)
		return;
	middle.x /= count;
	middle.y /= count;

	Real meanSpread = 0.0f;
	for (Int s = 1; s <= MAX_STARTS; ++s) {
		if (!used[s])
			continue;
		meanSpread += distance(starts[s], middle) / count;
		Real nearest = 0.0f;
		for (Int o = 1; o <= MAX_STARTS; ++o)
			if (used[o] && o != s && (nearest == 0.0f || distance(starts[s], starts[o]) < nearest))
				nearest = distance(starts[s], starts[o]);
		AsciiString name;
		name.format("%s%d", INNER_PERIMETER, s);
		if (!TheTerrainLogic->getTriggerAreaByName(name))
			addCircle(name.str(), starts[s], min(INNER_PERIMETER_MOST, nearest * INNER_PERIMETER_SHARE));
		name.format("%s%d", OUTER_PERIMETER, s);
		if (!TheTerrainLogic->getTriggerAreaByName(name))
			addCircle(name.str(), starts[s], min(OUTER_PERIMETER_MOST, nearest * OUTER_PERIMETER_SHARE));
	}
	if (!TheTerrainLogic->getTriggerAreaByName(COMBAT_ZONE)) {
		middle.z = TheTerrainLogic->getGroundHeight(middle.x, middle.y);
		addCircle(COMBAT_ZONE, middle, meanSpread * COMBAT_ZONE_SHARE);
	}

	qaReport("computed");
	layApproachPaths(starts);
}


namespace
{
// Max flow over the coarse map (Dinic): each open cell is a node pair joined by its capacity, neighbours joined freely.
struct FlowEdge { Int to; Int cap; };
struct Flow
{
	std::vector<FlowEdge> edges;
	std::vector<std::vector<Int> > out;
	std::vector<Int> level, next;
	explicit Flow(Int nodes) : out(nodes), level(nodes), next(nodes) {}
	void add(Int a, Int b, Int cap)
	{
		out[a].push_back((Int)edges.size());
		edges.push_back(FlowEdge{ b, cap });
		out[b].push_back((Int)edges.size());
		edges.push_back(FlowEdge{ a, 0 });
	}
	Bool levels(Int s, Int t)
	{
		std::fill(level.begin(), level.end(), -1);
		std::vector<Int> queue(1, s);
		level[s] = 0;
		for (size_t q = 0; q < queue.size(); ++q)
			for (size_t k = 0; k < out[queue[q]].size(); ++k) {
				const FlowEdge &e = edges[out[queue[q]][k]];
				if (e.cap > 0 && level[e.to] < 0) {
					level[e.to] = level[queue[q]] + 1;
					queue.push_back(e.to);
				}
			}
		return level[t] >= 0;
	}
	Int push(Int v, Int t, Int f)
	{
		if (v == t)
			return f;
		for (; next[v] < (Int)out[v].size(); ++next[v]) {
			const Int id = out[v][next[v]];
			FlowEdge &e = edges[id];
			if (e.cap <= 0 || level[e.to] != level[v] + 1)
				continue;
			const Int got = push(e.to, t, min(f, e.cap));
			if (got > 0) {
				e.cap -= got;
				edges[id ^ 1].cap += got;
				return got;
			}
		}
		return 0;
	}
	Int run(Int s, Int t, Int limit)
	{
		Int total = 0;
		while (total < limit && levels(s, t)) {
			std::fill(next.begin(), next.end(), 0);
			while (total < limit) {
				const Int f = push(s, t, limit);
				if (f == 0)
					break;
				total += f;
			}
		}
		return total;
	}
};
}

// GeneralsX @feature ClaudeCode 26/12/2026 Janis: players put their defenses where the ground narrows, so a few close
// the way in and none can be walked around; a share of the way to the enemy means something else on every map. The
// fewest coarse cells between nearest and farthest from home that, closed together, part home from the enemy: a minimum
// cut, each cell costing a little more the farther out it lies, so the nearer of two alike gaps wins. Each connected
// piece of the cut is one gap.
Bool AISkirmishMapData::findChokepoints(const Coord3D &home, const Coord3D &enemy, Real nearest, Real farthest,
	std::vector<Chokepoint> &gaps)
{
	gaps.clear();
	buildCoarseMap();
	const Int from = nearestOpenCell(home), to = nearestOpenCell(enemy);
	if (from < 0 || to < 0 || from == to)
		return FALSE;
	static const Int DX[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
	static const Int DY[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
	const Int INF = 1 << 28;
	const Int cells = s_map.width * s_map.height;
	const Int source = 2 * cells, sink = 2 * cells + 1;
	Flow flow(2 * cells + 2);
	for (Int c = 0; c < cells; ++c) {
		if (!s_map.open[c])
			continue;
		const Real d = distance(s_map.spot[c], home);
		const Bool cuttable = d >= nearest && d <= farthest && c != from && c != to;
		flow.add(2 * c, 2 * c + 1, cuttable ? 20 + (Int)((d - nearest) / 100.0f) : INF);
		const Int x = c % s_map.width, y = c / s_map.width;
		for (Int k = 0; k < 8; ++k) {
			const Int nx = x + DX[k], ny = y + DY[k];
			if (nx < 0 || ny < 0 || nx >= s_map.width || ny >= s_map.height)
				continue;
			const Int n = ny * s_map.width + nx;
			if (!s_map.open[n] || (k >= 4 && (!s_map.open[y * s_map.width + nx] || !s_map.open[ny * s_map.width + x])))
				continue;
			flow.add(2 * c + 1, 2 * n, INF);
		}
	}
	flow.add(source, 2 * from, INF);
	flow.add(2 * to + 1, sink, INF);
	// More than 40 cells (1600 across) is open country, no gap to close.
	const Int cut = flow.run(source, sink, 40 * 30);
	if (cut <= 0 || cut >= 40 * 30)
		return FALSE;
	// The cut: cells whose entry the source still reaches and whose exit it does not.
	flow.levels(source, sink);
	std::vector<Int> inCut;
	for (Int c = 0; c < cells; ++c)
		if (s_map.open[c] && flow.level[2 * c] >= 0 && flow.level[2 * c + 1] < 0)
			inCut.push_back(c);
	// Pieces of the cut closer than 120 are one way in (a gap broken by a rock).
	std::vector<Int> onWay;
	coarseSearch(from, to, nullptr, onWay);
	std::vector<unsigned char> taken(cells, 0);
	for (size_t i = 0; i < inCut.size(); ++i) {
		if (taken[inCut[i]])
			continue;
		std::vector<Int> piece(1, inCut[i]);
		taken[inCut[i]] = 1;
		for (size_t q = 0; q < piece.size(); ++q) {
			for (size_t j = 0; j < inCut.size(); ++j) {
				const Int o = inCut[j];
				if (!taken[o] && distance(s_map.spot[o], s_map.spot[piece[q]]) < 120.0f) {
					taken[o] = 1;
					piece.push_back(o);
				}
			}
		}
		Bool main = FALSE;
		for (size_t q = 0; q < piece.size() && !main; ++q)
			main = std::find(onWay.begin(), onWay.end(), piece[q]) != onWay.end();
		Chokepoint gap;
		gap.at.x = gap.at.y = gap.at.z = 0.0f;
		for (size_t q = 0; q < piece.size(); ++q) {
			gap.at.x += s_map.spot[piece[q]].x / piece.size();
			gap.at.y += s_map.spot[piece[q]].y / piece.size();
		}
		gap.at.z = TheTerrainLogic->getGroundHeight(gap.at.x, gap.at.y);
		gap.width = piece.size() * COARSE_SIZE;
		gap.main = main;
		gap.outward.x = gap.at.x - home.x;
		gap.outward.y = gap.at.y - home.y;
		gap.outward.z = 0.0f;
		// The ends of the gap, for spreading the defenses across it.
		Real far1 = -1.0f;
		gap.end1 = gap.end2 = s_map.spot[piece[0]];
		for (size_t q = 0; q < piece.size(); ++q)
			for (size_t r = q + 1; r < piece.size(); ++r) {
				const Real d = distance(s_map.spot[piece[q]], s_map.spot[piece[r]]);
				if (d > far1) {
					far1 = d;
					gap.end1 = s_map.spot[piece[q]];
					gap.end2 = s_map.spot[piece[r]];
				}
			}
		gaps.push_back(gap);
	}
	// Gaps more than 1600 across in all are open ground a few defenses cannot close.
	Real total = 0.0f;
	for (size_t i = 0; i < gaps.size(); ++i)
		total += gaps[i].width;
	if (total > 1600.0f)
		gaps.clear();
	// The way the enemy comes first, then the wider ways.
	std::stable_sort(gaps.begin(), gaps.end(), [](const Chokepoint &a, const Chokepoint &b) {
		return a.main != b.main ? a.main : a.width > b.width;
	});
	return !gaps.empty();
}
