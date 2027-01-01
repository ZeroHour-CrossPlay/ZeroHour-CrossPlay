// @feature TigerWare 01/01/2027 Janis: an unfinished building that dies costs its full price, a cancelled one nothing.
#pragma once

#include "Lib/BaseType.h"

struct AIDoomedBuilding
{
	enum Fate { Keep, Cancel, Sell };

	struct Situation
	{
		Real health = 0.0f;
		Real maxHealth = 1.0f;
		Real secondsToFinish = 0.0f;	///< 0: finished
		Real ours = 0.0f;	///< value of the fighters and defenses around it
		Real theirs = 0.0f;
		Bool builderGone = FALSE;	///< dead, or an enemy keeps it away
		Bool blockedBeforeStart = FALSE;	///< nothing stands yet, and an enemy is on the builder's way
		Bool canBeFinished = TRUE;	///< by the next builder, where the army is strong enough
		Bool refundsWhenSold = FALSE;
	};

	Real lastHealth = 0.0f;
	Real recentDamage = 0.0f;	///< fades to half in two seconds
	UnsignedInt givenUpSince = 0;	///< frame since when nobody can finish it

	// Twice a second.
	Fate look(const Situation &s, UnsignedInt now)
	{
		recentDamage *= 0.85f;
		if (s.health < lastHealth)
			recentDamage += lastHealth - s.health;
		lastHealth = s.health;
		const Real secondsLeft = recentDamage > 0.0f ? s.health / (0.3f * recentDamage) : 9999.0f;
		const Bool outmatched = s.theirs > 1.5f * s.ours;
		if (s.secondsToFinish <= 0.0f)
			// The money comes six seconds after the sale, if the building still stands.
			return s.refundsWhenSold && outmatched && s.health < 0.5f * s.maxHealth && secondsLeft > 7.5f && secondsLeft < 14.0f ? Sell : Keep;
		if (s.blockedBeforeStart || secondsLeft < s.secondsToFinish && (secondsLeft < 5.0f || (outmatched && secondsLeft < 30.0f)))
			return Cancel;
		if (!s.builderGone || s.canBeFinished)
			givenUpSince = 0;
		else if (!givenUpSince)
			givenUpSince = now;
		else if (now >= givenUpSince + 3u * LOGICFRAMES_PER_SECOND)
			return Cancel;
		return Keep;
	}
};
