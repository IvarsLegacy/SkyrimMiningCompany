#include "research.h"

namespace SMC::Research
{
	namespace
	{
		enum { I = 0, C, Q, M, O, L, E };  // Iron, Corundum, Quicksilver, Moonstone, Orichalcum, maLachite, Ebony

		const Stage kRarity[] = {
			{ { I, 100 }, {}, 3000, "Corundum mines can be searched" },
			{ { C, 150 }, {}, 5000, "Quicksilver mines can be searched" },
			{ { Q, 200 }, {}, 7000, "Moonstone mines can be searched" },
			{ { M, 250 }, {}, 10000, "Orichalcum mines can be searched" },
			{ { O, 300 }, {}, 13000, "Malachite mines can be searched" },
			{ { L, 400 }, {}, 16000, "Ebony mines can be searched" },
		};
		const Stage kChance[] = {
			{ { I, 50 }, { C, 50 }, 3000, "searching Corundum always finds Corundum" },
			{ { C, 75 }, { Q, 75 }, 5000, "searching Quicksilver always finds Quicksilver" },
			{ { Q, 100 }, { M, 100 }, 7000, "searching Moonstone always finds Moonstone" },
			{ { M, 125 }, { O, 125 }, 10000, "searching Orichalcum always finds Orichalcum" },
			{ { O, 150 }, { L, 150 }, 13000, "searching Malachite always finds Malachite" },
			{ { L, 200 }, { E, 200 }, 16000, "searching Ebony always finds Ebony" },
		};
		const Stage kSafety[] = {
			{ { I, 50 }, { C, 50 }, 2000, "safety 1 of 6" },
			{ { C, 100 }, { Q, 100 }, 4000, "safety 2 of 6" },
			{ { Q, 150 }, { M, 150 }, 6000, "safety 3 of 6" },
			{ { M, 200 }, { O, 200 }, 8000, "safety 4 of 6" },
			{ { O, 250 }, { L, 250 }, 10000, "safety 5 of 6" },
			{ { L, 300 }, { E, 300 }, 12000, "safety 6 of 6 - no more deaths, no hazard pay" },
		};
		const Stage kMiningTime[] = {
			{ { Q, 100 }, {}, 10000, "mining time 20 h -> 16 h (for one worker)" },
			{ { L, 150 }, {}, 20000, "mining time 16 h -> 12 h (for one worker)" },
		};
		const Stage kWorkers[] = {
			{ {}, {}, 20000, "2 workers per mine" },
			{ {}, {}, 40000, "3 workers per mine" },
		};
		const Stage kAmount[] = {
			{ { O, 100 }, {}, 5000, "mines hold up to 150 ore" },
			{ { L, 200 }, {}, 10000, "mines hold up to 200 ore" },
			{ { E, 300 }, {}, 20000, "mines hold up to 250 ore" },
		};
		const Stage kSearchTime[] = {
			{ { M, 100 }, {}, 10000, "mine search 12 h -> 8 h" },
			{ { E, 150 }, {}, 20000, "mine search 8 h -> 4 h" },
		};
		const Stage kSlots[] = {
			{ {}, {}, 30000, "a second mine" },
			{ {}, {}, 60000, "a third mine" },
		};
		const Stage kResearchTime[] = {
			{ { O, 150 }, {}, 25000, "every research 24 h -> 12 h" },
		};
		const Stage kManager[] = {
			{ {}, {}, 100000, "a manager can be hired" },
		};

		const Branch kMining[] = {
			{ "Ore Rarity", "Which ores your searchers may look for.", 6, kRarity },
			{ "Rarity Chance", "How reliably a search finds the ore you asked for (otherwise the next lower ore).", 6, kChance },
			{ "Mine Safety", "Fewer deaths and less hazard pay in every mine.", 6, kSafety },
			{ "Mining Time", "Miners need less time.", 2, kMiningTime },
			{ "Workers per Mine", "More workers can work one mine (faster).", 2, kWorkers },
			{ "Ore Amount", "Found mines can hold more ore.", 3, kAmount },
			{ "Search Time", "Searchers come back sooner.", 2, kSearchTime },
			{ "Mine Slots", "Run more mines at the same time.", 2, kSlots },
			{ "Research Time", "Every research takes half the time.", 1, kResearchTime },
			{ "Manager", "Unlocks the manager. Needs all other mining and smelting research.", 1, kManager },
		};

		const Stage kSmSlots[] = {
			{ { Q, 50 }, {}, 20000, "a second smelter" },
			{ { L, 75 }, {}, 40000, "a third smelter" },
		};
		const Stage kSmTime[] = {
			{ { Q, 40 }, {}, 10000, "one ingot every 3 h" },
			{ { L, 50 }, {}, 20000, "one ingot every 2 h" },
			{ { E, 60 }, {}, 30000, "one ingot every hour" },
		};
		const Stage kSmEff[] = {
			{ { C, 25 }, {}, 5000, "6 ore per ingot" },
			{ { Q, 35 }, {}, 7500, "5 ore per ingot" },
			{ { M, 40 }, {}, 10000, "4 ore per ingot" },
			{ { L, 50 }, {}, 15000, "3 ore per ingot" },
			{ { E, 60 }, {}, 20000, "2 ore per ingot" },
		};
		const Stage kSmDouble[] = {
			{ { M, 40 }, {}, 10000, "10 % chance for a second ingot" },
			{ { L, 50 }, {}, 20000, "15 % chance for a second ingot" },
			{ { E, 60 }, {}, 30000, "20 % chance for a second ingot" },
		};
		const Branch kSmelting[] = {
			{ "Smelter Slots", "More smelters in the company.", 2, kSmSlots },
			{ "Smelting Time", "Smelters need less time per ingot.", 3, kSmTime },
			{ "Efficiency", "Less ore per ingot.", 5, kSmEff },
			{ "Double Output", "Chance for a second ingot.", 3, kSmDouble },
		};
	}

	int BranchCount(ResearchKind k) { return k == ResearchKind::Mining ? 10 : 4; }

	const Branch& Get(ResearchKind k, int type)
	{
		if (k == ResearchKind::Mining) return kMining[std::clamp(type, 0, 9)];
		return kSmelting[std::clamp(type, 0, 3)];
	}

	int Level(const Company& c, ResearchKind k, int type)
	{
		if (k == ResearchKind::Mining) {
			switch (type) {
			case 0: return c.maxRarity;
			case 1: return c.rarityChance;
			case 2: return c.safety;
			case 3: return c.miningTimeLevel;
			case 4: return c.maxWorkersLevel;
			case 5: return c.amountLevel;
			case 6: return c.searchTimeLevel;
			case 7: return c.mineSlotsLevel;
			case 8: return c.researchTimeLevel;
			default: return c.managerResearched ? 1 : 0;
			}
		}
		switch (type) {
		case 0: return c.smeltSlotLevel;
		case 1: return c.smeltTimeLevel;
		case 2: return c.smeltEffLevel;
		default: return c.smeltDoubleLevel;
		}
	}

	void SetLevel(Company& c, ResearchKind k, int type, int v)
	{
		if (k == ResearchKind::Mining) {
			switch (type) {
			case 0: c.maxRarity = v; break;
			case 1: c.rarityChance = v; break;
			case 2: c.safety = v; break;
			case 3: c.miningTimeLevel = v; break;
			case 4: c.maxWorkersLevel = v; break;
			case 5: c.amountLevel = v; break;
			case 6: c.searchTimeLevel = v; break;
			case 7: c.mineSlotsLevel = v; break;
			case 8: c.researchTimeLevel = v; break;
			default: c.managerResearched = v > 0; break;
			}
			return;
		}
		switch (type) {
		case 0: c.smeltSlotLevel = v; break;
		case 1: c.smeltTimeLevel = v; break;
		case 2: c.smeltEffLevel = v; break;
		default: c.smeltDoubleLevel = v; break;
		}
	}

	std::string Locked(const Company& c, ResearchKind k, int type)
	{
		auto& b = Get(k, type);
		int lvl = Level(c, k, type);
		if (lvl >= b.stages) return "fully researched";
		if (k == ResearchKind::Mining && type == 1 && c.maxRarity < lvl + 1)
			return F("needs Ore Rarity {} first", lvl + 1);
		if (k == ResearchKind::Mining && type == 9) {
			int done = c.CompletedResearch();
			int need = Company::kAllResearch;
			if (done < need) return F("needs all other research first ({} of {} done)", done, need);
		}
		return {};
	}
}
