// @feature TigerWare 31/12/2026 Army or lasting income: what an AI's money goes into first.
#pragma once

#include "Lib/BaseType.h"

// By turns, as top players do, until there is money enough for both at once.
struct AIMoneyMode
{
	enum Mode { Both, Army, Income };	///< Both is also how older rules play

	struct Situation
	{
		UnsignedInt now = 0;	///< frame
		Int army = 0;	///< value of the own units
		Int sources = 0;	///< of lasting income: Black Markets, Supply Drop Zones, every four Hackers
		Int suppliesLeft = 0;	///< money in the piles beside the own supply centers
		Int centers = 0;
		Int derricks = 0;
		Int cash = 0;
		Bool baseQuiet = TRUE;
	};

	Int mode = Both;
	UnsignedInt since = 0;
	Int lastIncomeHold = 0;	///< what the last economy pass held back for income
	Int keptForIncome = 0;	///< of that, what stays back during the army's turn
	Int sourcesAtStart = 0;	///< sources when the turn began, or at the last look while both go on

	// The reason for a new mode, nullptr while the old one goes on.
	const char *choose(const Situation &s)
	{
		// Income that was destroyed has to be bought again.
		if (s.sources < sourcesAtStart)
			sourcesAtStart = s.sources;
		const Bool runningLow = s.suppliesLeft < 10000;
		const Bool rich = s.sources >= 6 ||
			(!runningLow && (s.sources >= 3 || s.centers >= 3 || (s.centers >= 2 && s.derricks >= 2)));
		// The more income there is, the larger the army that protects it; with the supplies nearly gone a small one will do.
		Int enough = 4000 + 1500 * (s.sources < 4 ? s.sources : 4);
		if (runningLow)
			enough /= 2;
		// A poor AI needs minutes for the price of one, and lasting income is soon all it has: it gets up to five.
		const UnsignedInt incomeSeconds = runningLow ? 300 : 90, armySeconds = runningLow ? 60 : 120, leastArmySeconds = runningLow ? 20 : 45;
		const UnsignedInt seconds = (s.now - since) / LOGICFRAMES_PER_SECOND;
		if (!s.baseQuiet)
		{
			// The army's turn starts once the attack is over.
			keptForIncome = 0;
			since = s.now;
			return change(Army, s, "attacked");
		}
		const Bool bought = s.sources > sourcesAtStart;
		if (rich && s.army >= enough / 2)
		{
			sourcesAtStart = s.sources;
			return change(Both, s, "rich");
		}
		if (mode == Army)
		{
			keptForIncome = bought ? 0 : min(keptForIncome, s.cash);
			if (s.army >= enough && seconds >= leastArmySeconds)
				return change(Income, s, "enough");
			// An army that does not grow needs the income more than anything.
			return seconds >= armySeconds ? change(Income, s, "broke") : nullptr;
		}
		const Bool weak = s.army < enough / 2;
		if (mode == Income && !bought && !(weak && seconds >= 45) && seconds < incomeSeconds)
			return nullptr;
		keptForIncome = bought ? 0 : min(lastIncomeHold, s.cash);
		return change(Army, s, bought ? "bought" : weak ? "weak" : "time");
	}

private:
	const char *change(Mode to, const Situation &s, const char *why)
	{
		if (mode == to)
			return nullptr;
		mode = to;
		since = s.now;
		sourcesAtStart = s.sources;
		return why;
	}
};
