// @feature TigerWare 31/12/2026 Where builders died on their way or at work: nobody else goes there without an army.
#pragma once

#include "Common/GameType.h"

class AILostBuilders
{
public:
	enum : UnsignedInt { UNTIL_SAFE = 0xFFFFFFFFu };
	struct Loss
	{
		Real x = 0.0f, y = 0.0f;	///< where the builder was going
		Real diedX = 0.0f, diedY = 0.0f;
		UnsignedInt since = 0, until = 0;
		ObjectID killer = INVALID_ID;
		Bool onTheWay = FALSE;
	};

	void add(Real siteX, Real siteY, Real diedX, Real diedY, UnsignedInt now, Bool untilSafe = FALSE, ObjectID killer = INVALID_ID)
	{
		m_losses[m_next] = { siteX, siteY, diedX, diedY, now, untilSafe ? UNTIL_SAFE : now + 300u * LOGICFRAMES_PER_SECOND, killer, !isClose(siteX, siteY, diedX, diedY) };
		m_next = (m_next + 1) % MAX_LOSSES;
	}

	// The loss that makes this a bad place to go to.
	const Loss *find(Real x, Real y, UnsignedInt now, Bool alsoWhereItDied = TRUE) const
	{
		for (const Loss &loss : m_losses)
			if (now < loss.until && (isClose(loss.x, loss.y, x, y) || (alsoWhereItDied && loss.until == UNTIL_SAFE && isClose(loss.diedX, loss.diedY, x, y))))
				return &loss;
		return nullptr;
	}

	Bool isNear(Real x, Real y, UnsignedInt now) const { return find(x, y, now) != nullptr; }

	// The enemy stands between us and the place: holding the place doesn't help.
	Bool onTheWayTo(Real x, Real y, UnsignedInt now) const
	{
		for (const Loss &loss : m_losses)
			if (now < loss.until && loss.onTheWay && isClose(loss.x, loss.y, x, y))
				return TRUE;
		return FALSE;
	}

	// The place is ours now.
	void forget(Real x, Real y)
	{
		for (Loss &loss : m_losses)
			if (!loss.onTheWay && isClose(loss.x, loss.y, x, y))
				loss.until = 0;
	}

	template <class F>
	void forgetWhere(F isSafe)
	{
		for (Loss &loss : m_losses)
			if (loss.until == UNTIL_SAFE && isSafe(loss))
				loss.until = 0;
	}

private:
	enum { MAX_LOSSES = 8 };
	static Bool isClose(Real x1, Real y1, Real x2, Real y2)
	{
		const Real dx = x1 - x2, dy = y1 - y2;
		return dx * dx + dy * dy <= 400.0f * 400.0f;
	}
	Loss m_losses[MAX_LOSSES];
	Int m_next = 0;
};
