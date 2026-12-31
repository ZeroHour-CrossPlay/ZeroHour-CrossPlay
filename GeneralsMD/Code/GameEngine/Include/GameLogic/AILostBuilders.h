// @feature TigerWare 31/12/2026 Where builders died on their way or at work: nobody else goes there without an army.
#pragma once

#include "Lib/BaseType.h"

class AILostBuilders
{
public:
	void add(Real siteX, Real siteY, UnsignedInt now)
	{
		m_losses[m_next] = { siteX, siteY, now + 300u * LOGICFRAMES_PER_SECOND };
		m_next = (m_next + 1) % MAX_LOSSES;
	}

	Bool isNear(Real x, Real y, UnsignedInt now) const
	{
		for (const Loss &loss : m_losses)
			if (now < loss.until && closeTo(loss, x, y))
				return TRUE;
		return FALSE;
	}

	// The place is ours now.
	void forget(Real x, Real y)
	{
		for (Loss &loss : m_losses)
			if (closeTo(loss, x, y))
				loss.until = 0;
	}

private:
	enum { MAX_LOSSES = 8 };
	struct Loss { Real x = 0.0f; Real y = 0.0f; UnsignedInt until = 0; };
	static Bool closeTo(const Loss &loss, Real x, Real y)
	{
		const Real dx = loss.x - x, dy = loss.y - y;
		return dx * dx + dy * dy <= 400.0f * 400.0f;
	}
	Loss m_losses[MAX_LOSSES];
	Int m_next = 0;
};
