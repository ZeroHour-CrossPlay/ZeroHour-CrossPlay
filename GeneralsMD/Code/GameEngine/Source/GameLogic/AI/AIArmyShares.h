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

// AIArmyShares.h: what each general spends its army money on online, for AIPlayerOnlinePlay.cpp.
#pragma once

const Int MAX_SHARES = 12;

struct UnitShare
{
	const char *unit;	///< end of the template name, so every general's variant counts
	Int percent;
};

struct GeneralShares
{
	const char *side;
	UnitShare units[MAX_SHARES];
};

// Armies top players win with besides their usual one, about as often.
enum ArmyStyle { STYLE_USUAL, STYLE_HEAVY_TANKS, STYLE_MIGS, STYLE_NUKE_CANNONS, STYLE_INFERNOS, STYLE_LIGHT_TANKS,
	STYLE_HUMVEES, STYLE_COMANCHES, STYLE_AURORAS, STYLE_TANKS, STYLE_BUGGIES, STYLE_QUADS,
	STYLE_RAPTORS, STYLE_SCUDS, STYLE_MARAUDERS, STYLE_OUTPOSTS,
	STYLE_BUSES, STYLE_HELIXES, STYLE_COUNT };	// from STYLE_BUSES on: AI_RULES_MORE_ARMY_STYLES

namespace MaverickAI
{
// The army of a style, or null where the general has none of it.
const GeneralShares *styleShares(const AsciiString &side, Int style);
// The same, or else the usual army of the winners, which changes with the minutes of the match.
const GeneralShares *sharesFor(const AsciiString &side, Int style = STYLE_USUAL);
const UnitShare *shareOf(const GeneralShares *general, const AsciiString &name);
Bool playsLikeWinners();
Bool endsWith(const AsciiString &name, const char *suffix);
}
