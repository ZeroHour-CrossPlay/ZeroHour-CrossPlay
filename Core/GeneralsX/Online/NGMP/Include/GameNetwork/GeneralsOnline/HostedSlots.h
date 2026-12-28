// GeneralsX @refactor TigerWare 28/12/2026 The players of the last lobby that the player hosted, as they are kept in the
// preferences.
#pragma once

#include <array>

#include "GameNetwork/GameInfo.h"

struct HostedSlot
{
	SlotState state = SLOT_OPEN;
	Int side = PLAYERTEMPLATE_RANDOM;
	Int color = -1;
	Int team = -1;
	Int startPos = -1;
	Bool aiCheats = FALSE;
	long long userID = -1;
	Bool isPending = FALSE;		///< Not applied to the new lobby yet
};

using HostedSlots = std::array<HostedSlot, MAX_SLOTS>;

// One text for all slots: state, side, color, team, start position, cheats and user ID, slots separated by a slash.
AsciiString writeHostedSlots(const HostedSlots &slots);

// Slots that this game cannot have are read as open.
HostedSlots readHostedSlots(const AsciiString &text, Int armyCount, Int colorCount);
