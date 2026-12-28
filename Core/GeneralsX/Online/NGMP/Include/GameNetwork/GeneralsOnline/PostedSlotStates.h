// GeneralsX @bugfix TigerWare 28/12/2026 The lobby server answers late. Until it knows a slot change of the host, its older
// answers showed the previous AI player again for a moment.
#pragma once

#include <array>
#include <chrono>
#include <cstdint>

#include "GameNetwork/GameInfo.h"

class PostedSlotStates
{
public:
	using Time = std::chrono::steady_clock::time_point;

	// kickedUserID: the player who had the slot, or -1.
	void post(Int slot, Int state, int64_t kickedUserID, Time now)
	{
		if (slot >= 0 && slot < MAX_SLOTS)
			m_slots[slot] = { TRUE, state, kickedUserID, now + std::chrono::seconds(10) };
	}

	// TRUE if the server's answer is older than the change of the host.
	Bool isOutdated(Int slot, Int serverState, int64_t serverUserID, Time now)
	{
		Posted &posted = m_slots[slot];
		if (!posted.isWaiting)
			return FALSE;

		const Bool hasNewPlayer = serverState == SLOT_PLAYER && serverUserID != posted.kickedUserID;
		if (now > posted.expiry || hasNewPlayer)
		{
			posted.isWaiting = FALSE;
			return FALSE;
		}
		if (serverState != posted.state)
			return TRUE;

		// The answers can arrive in the wrong order, so an older one can still follow.
		const Time end = now + std::chrono::seconds(2);
		if (end < posted.expiry)
			posted.expiry = end;
		return FALSE;
	}

private:
	struct Posted
	{
		Bool isWaiting = FALSE;
		Int state = SLOT_OPEN;
		int64_t kickedUserID = -1;
		Time expiry;
	};
	std::array<Posted, MAX_SLOTS> m_slots{};
};
