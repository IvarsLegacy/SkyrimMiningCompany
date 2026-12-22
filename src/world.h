#pragma once
// Applies the company state to the game world: worker NPC positions, mine veins, stock / gold piles, smelters,
// researchers, delivery shelf, unlocked slots; mirrors the old globals; sets the game-time wecker.

namespace SMC::World
{
	void Sync(bool hard = false);       // hard: EvaluatePackage on every visible worker (entering the HQ)
	void ScheduleClock(double nextDue);  // game days; 0 = nothing pending
	void MirrorGlobals();
	void RegisterEvents();
	bool InHQ();
	void ResetClock();  // after loading a save: the next ScheduleClock always reaches the clock script
}
