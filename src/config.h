#pragma once
// Tunable values (SKSE\Plugins\SkyrimMiningCompany.ini). Defaults = the last Papyrus state, or the Balance-v1 design
// values where the old scripts were broken / outdated (see docs\PLAN.md). Values marked "proposal" were open in the
// design notes and are only suggestions.

namespace SMC
{
	struct Config
	{
		// workers
		double restHours = 6.0;
		int    hireBaseCost = 500;     // proposal: first worker 500 ...
		int    hireCostStep = 250;     // proposal: ... every further worker +250 (design: price must rise)
		int    startSlots = 5;
		std::array<int, 21> slotCost{};  // cost to unlock slot n (index = slot number)

		// mine search
		int    searchCost = 200;
		int    searchMinAmount = 50;

		// mining
		int    miningBaseWage = 200;
		int    miningHazardPerGap = 50;
		double deathChancePerGap = 0.075;
		bool   workerDeaths = true;    // false: no miner ever dies (hazard wage stays)
		int    maxSafetyLevel = 6;
		double recoveryHours = 6.0;
		int    recoveryCost = 200;
		double baseMiningHours = 20.0;  // research expects 20 -> 16 -> 12 (old ESP default 24 made the research unusable)

		// research
		int researcherWage = 200;

		// smelting
		double smeltShiftHours = 12.0;
		int    smeltShiftWage = 300;   // proposal (design: ~12 h shifts, wage still open)

		// delivery
		int    deliveryWorkers = 2;
		int    deliveryWagePerWorker = 200;
		double deliveryPackHours = 2.0;
		double deliveryTravelHours = 10.0;
		int    lotSize = 50;
		int    maxLots = 6;
		std::array<int, 7> orePrice{ 1500, 2500, 6500, 5000, 3500, 8000, 10000 };       // per lot, Balance-v1
		std::array<int, 7> ingotPrice{ 6000, 8500, 18500, 14500, 11000, 22500, 27500 }; // per lot, Balance-v1

		// company / manager
		int purchasePrice = 25000;       // proposal (old 40,000)
		int managerHireCost = 300000;    // rough target from the design notes
		int managerSellReserve = 200;    // the manager keeps this many units of each material for research

		// health (docs\infopaket\02_Arbeiter_Gesundheit_Sicherheit; open values are proposals)
		bool   healthSystem = true;        // false: every worker comes back healthy (meals still shorten the rest)
		int    mealOrderCost = 5000;       // 10 meals
		int    mealOrderSize = 10;
		int    medicineOrderCost = 5000;   // 5 medicine
		int    medicineOrderSize = 5;
		int    medicCost = 20000;          // proposal: one-time price of the company medic
		double mealRestHours = 4.0;        // healthy worker with a meal
		double sickChance = 0.25;          // per worker returning from a job, without a meal
		double sickChanceMeal = 0.15;      // with a meal
		double injuryChanceMining = 0.15;  // proposal: mining and ore recovery
		double injuryChanceOther = 0.05;   // proposal: search, smelting, delivery, research
		double injuredRestHours = 12.0;
		double injuredMedicRestHours = 8.0;
		double sickRestHours = 12.0;
		double sickTreatedRestHours = 6.0; // meal + medicine + medic
		double injuryDeathChance = 0.20;   // proposal: untreated injury (meal halves, medicine quarters, both: 0)
		double sickDeathChance = 0.30;     // proposal: untreated sickness (meal halves, medicine thirds, both: 1/6, + medic: 0)
		double contagionChance = 0.5;      // a contagious sick worker infects one other worker at the end of the rest

		// shops (add-on SMC_Trade.esp; docs\KONZEPT-Handel-und-Erfolge.md)
		std::array<int, 5> shopPrice{ 20000, 30000, 15000, 15000, 15000 };  // weaponsmith, armorer, shieldwright, helmsmith, gauntlets & boots
		std::array<int, 5> shopStageAt{ 0, 20, 60, 150, 300 };             // goods sold for stage 1..5
		std::array<int, 5> shopPerDay{ 6, 9, 12, 15, 18 };                 // goods per day by stage
		std::array<int, 5> shopWage{ 150, 250, 350, 450, 600 };            // wage per day by stage (company safe)
		int    shopEbonyForMasterpiece = 40;
		double shopMarkupBase = 1.3;   // good price = ingot value x ingots x (base + step x stage)
		double shopMarkupStep = 0.1;
		double shopCycleHours = 4.0;

		// UI
		bool messageBoxes = false;       // important events as message boxes instead of notifications
		int  uiHost = 0;                 // company view: 0 Prisma UI first, 1 Magelight UI first (the other one is the fallback)

		static constexpr const char* kMatKey[7] = { "iron", "corundum", "quicksilver", "moonstone", "orichalcum", "malachite", "ebony" };

		void Load();

		// MCM: every value the MCM may change. Changes go to SkyrimMiningCompany_User.ini (overrides the main ini).
		struct Setting
		{
			const char* key;    // ini "section.key"
			int         page;   // 0 general, 1 costs and times, 2 prices
			const char* label;
			const char* help;
			char        kind;   // 'i' int, 'd' double, 'b' bool, 'm' menu (int index into choices)
			void*       ptr;
			double      scale;  // shown value = stored * scale (death chance: 100 -> percent)
			double      min, max, step;
			const char* format; // SkyUI slider format
			double      def;    // value after the main ini, set by Load()
			const char* choices = "";    // menu: "A|B|C"
		};
		std::vector<Setting>& Settings();
		double Value(const Setting& s) const;
		void   Set(Setting& s, double shown);  // clamps, stores, writes the user ini
		void   ResetUser();                    // back to the main ini values, user ini removed

		static Config& Get()
		{
			static Config c;
			return c;
		}
	};

	inline Config& Cfg() { return Config::Get(); }
}
