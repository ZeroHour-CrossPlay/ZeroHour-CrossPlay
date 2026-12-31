// @feature TigerWare 30/12/2026 Where an AI lost its attacks, and what the next one there has to be worth.
#pragma once

#include "Lib/BaseType.h"

class AILostAttacks
{
public:
	// Nearly half the attack is gone and it destroyed less than half of what it lost.
	static Bool isLost(Real sent, Real lost, Real killed) { return sent > 0.0f && lost >= 0.4f * sent && killed < 0.5f * lost; }

	void add(Real x, Real y, Real sent, UnsignedInt now)
	{
		Loss *slot = &m_losses[0];
		for (Loss &loss : m_losses)
		{
			if (now < loss.until && isNear(loss, x, y))
			{
				slot = &loss;
				break;
			}
			if (loss.until < slot->until)
				slot = &loss;
		}
		const Real before = now < slot->until && isNear(*slot, x, y) ? slot->need : 0.0f;
		const Real need = 2.5f * sent;
		*slot = { x, y, need > before ? need : before, now + 300u * LOGICFRAMES_PER_SECOND };
	}

	// The value an attack on this place needs; 0 where none was lost lately.
	Real needAt(Real x, Real y, UnsignedInt now) const
	{
		Real need = 0.0f;
		for (const Loss &loss : m_losses)
			if (now < loss.until && isNear(loss, x, y) && loss.need > need)
				need = loss.need;
		return need;
	}

	Bool any(UnsignedInt now) const
	{
		for (const Loss &loss : m_losses)
			if (now < loss.until)
				return TRUE;
		return FALSE;
	}

private:
	struct Loss { Real x = 0.0f; Real y = 0.0f; Real need = 0.0f; UnsignedInt until = 0; };
	static Bool isNear(const Loss &loss, Real x, Real y)
	{
		const Real dx = loss.x - x, dy = loss.y - y;
		return dx * dx + dy * dy <= 900.0f * 900.0f;
	}
	Loss m_losses[8];
};
