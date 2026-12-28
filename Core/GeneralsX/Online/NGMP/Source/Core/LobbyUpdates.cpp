#include "GameNetwork/GeneralsOnline/LobbyUpdates.h"

using json = nlohmann::json;

json LobbyUpdates::setSlotState(int slotIndex, int slotState)
{
	return {
		{"field", 12}, // HOST_ACTION_SET_SLOT_STATE
		{"slot_index", slotIndex},
		{"slot_state", slotState}
	};
}

std::vector<json> LobbyUpdates::kickPlayer(int64_t userId, int slotIndex, int newSlotState)
{
	const json kick = {
		{"field", 11}, // HOST_ACTION_KICK_USER
		{"userid", userId}
	};
	// The server keeps the slot of a player as it is, so the player has to be gone first.
	return { kick, setSlotState(slotIndex, newSlotState) };
}
