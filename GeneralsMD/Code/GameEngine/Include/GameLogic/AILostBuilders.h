// @feature TigerWare 31/12/2026 Building sites whose builders keep dying on the way: a third is not sent for a while.
#pragma once

#include "Lib/BaseType.h"

class AILostBuilders
{
public:
	void add(Real siteX, Real siteY, UnsignedInt now)
	{
		m_losses[m_next] = { siteX, siteY, now + 240u * LOGICFRAMES_PER_SECOND };
		m_next = (m_next + 1) % MAX_LOSSES;
	}

	Bool bars(Real x, Real y, UnsignedInt now) const
	{
		Int lost = 0;
		for (const Loss &loss : m_losses)
		{
			const Real dx = loss.x - x, dy = loss.y - y;
			lost += now < loss.until && dx * dx + dy * dy <= 300.0f * 300.0f;
		}
		return lost >= 2;
	}

private:
	enum { MAX_LOSSES = 8 };
	struct Loss { Real x = 0.0f; Real y = 0.0f; UnsignedInt until = 0; };
	Loss m_losses[MAX_LOSSES];
	Int m_next = 0;
};
