// GeneralsX @refactor TigerWare 28/12/2026 The messages a host sends to change the lobby, apart from sending them, so that
// the tests can check them.
#pragma once

#include <cstdint>
#include <vector>

#include "GameNetwork/GeneralsOnline/NGMP_json.h"

namespace LobbyUpdates
{
	nlohmann::json setSlotState(int slotIndex, int slotState);

	// The server handles them in this order.
	std::vector<nlohmann::json> kickPlayer(int64_t userId, int slotIndex, int newSlotState);
}
