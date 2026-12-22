#pragma once
// Research trees. Mining research = installed Papyrus v2 values (docs\infopaket\04_Forschung\SMC_MiningResearch_*_v2).
// Smelting research = the v2 design (SMC_SmeltingResearch_Balance.txt); the installed Papyrus version was the old one.
#include "company.h"
#include "util.h"

namespace SMC::Research
{
	struct Cost
	{
		int material = -1;  // -1 = none; ore index for mining research, ingot index for smelting research
		int amount = 0;
	};

	struct Stage
	{
		Cost        a, b;
		int         gold = 0;
		const char* effectEn = "";
		const char* effect() const { return effectEn; }
	};

	struct Branch
	{
		const char*  nameEn;
		const char*  textEn;
		int          stages;
		const Stage* stage;  // stage[level] = cost of the next level
		const char*  name() const { return nameEn; }
		const char*  text() const { return textEn; }
	};

	// kind Mining: 0 Ore Rarity, 1 Rarity Chance, 2 Mine Safety, 3 Mining Time, 4 Max Workers, 5 Ore Amount, 6 Search Time,
	//              7 Mine Slots, 8 Research Time, 9 Manager
	// kind Smelting: 0 Smelter Slots, 1 Smelting Time, 2 Efficiency, 3 Double Output
	int           BranchCount(ResearchKind k);
	const Branch& Get(ResearchKind k, int type);
	int           Level(const Company& c, ResearchKind k, int type);
	void          SetLevel(Company& c, ResearchKind k, int type, int level);

	// empty = can start (materials/gold/worker are checked separately); else the reason it is locked
	std::string Locked(const Company& c, ResearchKind k, int type);
}
