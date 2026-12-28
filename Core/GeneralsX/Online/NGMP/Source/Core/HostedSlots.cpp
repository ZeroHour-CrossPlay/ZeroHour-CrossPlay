#include "PreRTS.h"

#include "GameNetwork/GeneralsOnline/HostedSlots.h"

AsciiString writeHostedSlots(const HostedSlots &slots)
{
	AsciiString text;
	for (const HostedSlot &slot : slots)
	{
		AsciiString slotText;
		slotText.format("%s%d,%d,%d,%d,%d,%d,%lld", text.isEmpty() ? "" : "/", slot.state, slot.side, slot.color, slot.team,
			slot.startPos, slot.aiCheats ? 1 : 0, slot.userID);
		text.concat(slotText);
	}
	return text;
}

HostedSlots readHostedSlots(const AsciiString &text, Int armyCount, Int colorCount)
{
	HostedSlots slots{};
	const char *position = text.str();
	for (HostedSlot &slot : slots)
	{
		HostedSlot read;
		Int state = 0, cheats = 0, length = 0;
		if (sscanf(position, "%d,%d,%d,%d,%d,%d,%lld%n", &state, &read.side, &read.color, &read.team, &read.startPos,
			&cheats, &read.userID, &length) != 7)
			break;
		position += length;
		if (*position == '/')
			++position;

		// The file can come from a game with other armies or have been edited.
		if (state < SLOT_OPEN || state > SLOT_RUSH_AI || read.side < PLAYERTEMPLATE_MIN || read.side >= armyCount ||
			read.color < -1 || read.color >= colorCount || read.team < -1 || read.team >= MAX_SLOTS / 2 ||
			read.startPos < -1 || read.startPos >= MAX_SLOTS)
			continue;
		read.state = static_cast<SlotState>(state);
		read.aiCheats = cheats != 0;
		slot = read;
	}
	return slots;
}
