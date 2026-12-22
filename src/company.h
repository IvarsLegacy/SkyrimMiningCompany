#pragma once
// Skyrim Mining Company - company state and rules. The DLL is the only source of truth; all changes happen on the game
// thread. Advance(now) works through every due event in time order (rest end, search end, mining end, research end,
// smelting cycles, delivery), so long waits / sleep / fast travel can not produce half states.
#include "forms.h"

namespace SMC
{
	enum class MineState : std::uint8_t { Empty, Searching, Found, Mining, Lost, Recovering };

	struct Mine
	{
		MineState state = MineState::Empty;
		int       requestedOre = 0;  // searching: requested ore
		int       raritySnap = 0;    // searching: rarity-chance level at departure
		int       amountSnap = 0;    // searching: max amount at departure
		int       ore = 0;           // found / mining / lost: ore of the mine
		int       amount = 0;        // ore amount of the mine
		int       workers = 0;       // mining: crew, recovering: 1
		int       gap = 0;           // mining: safety gap at departure
		double    end = 0.0;         // search / mining / recovery deadline (game days)
		bool      byManager = false;
	};

	enum class ResearchKind : std::uint8_t { Mining, Smelting };

	struct ResearchJob
	{
		bool   active = false;
		int    type = 0;     // branch id (see research.cpp)
		int    target = 0;   // value applied at completion
		double end = 0.0;
	};

	struct Smelter
	{
		bool   staffed = false;
		int    ore = 0;
		double shiftEnd = 0.0;
		double cycleEnd = 0.0;   // end of the running cycle (its ore is already taken from the stock)
		int    cycleOre = 0;     // ore reserved for the running cycle
		bool   autoRenew = false;  // start a new shift with the next free worker when the shift ends
		bool   byManager = false;
		int    lastOre = 0;
		int    ingotsThisShift = 0;
	};

	struct Lot
	{
		bool ingot = false;
		int  material = 0;
	};

	struct Delivery
	{
		bool              active = false;
		std::vector<Lot>  lots;      // packed lots (while !active: the manifest being prepared)
		double            packEnd = 0.0;
		double            returnTime = 0.0;
		int               value = 0;  // gold paid out on return
		bool              byManager = false;
	};

	struct Manager
	{
		bool hired = false;
		bool search = false;
		bool mining = false;
		bool smelting = false;
		bool selling = false;
		int  searchOre = 0;
		int  miningWorkers = 1;  // 1 or 3
		int  smeltOre = 0;
	};

	struct Stats
	{
		std::int64_t goldEarned = 0;
		std::int64_t goldSpent = 0;
		int          deaths = 0;
		int          minesFound = 0;
		int          oreMined = 0;
		int          ingotsSmelted = 0;
		int          deliveries = 0;
		int          researchDone = 0;
		int          injuries = 0;
		int          sicknesses = 0;
		int          healthDeaths = 0;   // also counted in deaths
	};

	// health while resting (Injured / Sick are not extra worker states - they are kinds of Resting)
	enum class Health : std::uint8_t { Healthy, Injured, Sick };
	enum class Job : std::uint8_t { Search, Mining, Recovery, Research, Smelting, Delivery, Contagion };

	struct Rest
	{
		double end = 0.0;
		Health health = Health::Healthy;
		bool   contagious = false;  // sick without the medic: may infect one other worker when the rest ends
		float  death = 0.0f;        // chance to die when the rest ends
	};

	struct LogEntry
	{
		double      time = 0.0;
		std::string text;
	};

	class Company
	{
	public:
		static Company& Get()
		{
			static Company c;
			return c;
		}

		// ---------------- state (saved) ----------------
		int                 total = 0;      // hired workers (alive)
		int                 slots = 5;      // unlocked worker slots
		std::vector<Rest>   rests;          // one entry per resting worker, sorted by end time
		int                 meals = 0;      // company supplies
		int                 medicine = 0;
		bool                medicHired = false;
		std::array<Mine, 3> mines{};
		std::array<int, Id::kOres> oreStock{};
		std::array<int, Id::kOres> ingotStock{};

		// mining research levels
		int maxRarity = 0;        // 0..6
		int rarityChance = 0;     // 0..6
		int safety = 0;           // 0..6
		int miningTimeLevel = 0;  // 0..2 (20 -> 16 -> 12 h)
		int maxWorkersLevel = 0;  // 0..2 (1 -> 2 -> 3)
		int amountLevel = 0;      // 0..3 (+50 each)
		int searchTimeLevel = 0;  // 0..2 (12 -> 8 -> 4 h)
		int mineSlotsLevel = 0;   // 0..2 (1 -> 2 -> 3)
		int researchTimeLevel = 0;  // 0..1 (24 -> 12 h)
		bool managerResearched = false;
		// smelting research levels
		int smeltSlotLevel = 0;   // 0..2 (1 -> 3 smelters)
		int smeltTimeLevel = 0;   // 0..3 (4 -> 1 h per cycle)
		int smeltEffLevel = 0;    // 0..5 (7 -> 2 ore per ingot)
		int smeltDoubleLevel = 0; // 0..3 (5 -> 20 %)

		ResearchJob miningResearch;
		ResearchJob smeltResearch;
		std::array<Smelter, 3> smelters{};
		Delivery    delivery;
		Manager     manager;
		Stats       stats;
		std::deque<LogEntry> log;
		bool        companyBought = false;

		// ---------------- not saved ----------------
		std::recursive_mutex lock;
		int    medicRound = 0;       // which patient the medic visits (changes every game hour while there are patients)
		double medicRoundAt = 0.0;   // next change
		bool loadedRecord = false;

		// derived values
		int Resting() const { return static_cast<int>(rests.size()); }
		int Injured() const;
		int Sick() const;
		int Searching() const;
		int Mining() const;
		int Smelting() const;
		int DeliveryWorkers() const;
		int Researching() const { return (miningResearch.active ? 1 : 0) + (smeltResearch.active ? 1 : 0); }
		int Busy() const { return Searching() + Mining() + Smelting() + DeliveryWorkers() + Researching(); }
		int Free() const { return std::max(0, total - Resting() - Busy()); }

		int    MaxWorkersPerMine() const { return 1 + maxWorkersLevel; }
		int    MineSlots() const { return 1 + mineSlotsLevel; }
		int    MaxAmount() const { return 100 + 50 * amountLevel; }
		double MiningHours() const;   // for 1 worker
		double SearchHours() const { return searchTimeLevel == 0 ? 12.0 : searchTimeLevel == 1 ? 8.0 : 4.0; }
		double ResearchHours() const { return researchTimeLevel ? 12.0 : 24.0; }
		int    SmelterCount() const { return 1 + smeltSlotLevel; }
		int    OrePerIngot() const { return 7 - smeltEffLevel; }
		double SmeltCycleHours() const { return 4.0 - smeltTimeLevel; }
		int    DoubleChance() const { return 5 + 5 * smeltDoubleLevel; }
		int    SafetyGap() const;
		int    MiningWage(int workers) const;
		double DeathChance() const;
		int    HireCost() const;
		int    NextSlotCost() const;
		int    LotValue(const Lot& l) const;
		int    CompletedResearch() const;  // normal stages of both research trees (max 30 + 13)
		static constexpr int kAllResearch = 43;

		// ---------------- actions (game thread; return false + message on failure) ----------------
		bool Hire();
		bool BuySlot();
		bool StartSearch(int ore, bool manager = false);
		bool StartMining(int mine, int workers, bool manager = false);
		bool StartRecovery(int mine);
		bool Abandon(int mine);
		bool StartResearch(ResearchKind kind, int type);
		bool StartShift(int smelter, int ore, bool manager = false);
		bool StopSmelter(int smelter);
		void SetAutoRenew(int smelter, bool on);
		bool AddLot(bool ingot, int material);
		bool RemoveLot(int index);
		bool SendDelivery(bool manager = false);
		bool Withdraw(bool ingot, int material, int amount);
		bool HireManager();
		bool BuyCompany();
		bool OrderMeals();
		bool OrderMedicine();
		bool HireMedic();
		void DebugPatients(int kind, int n);  // test helper: n free workers become injured (1) or sick (2) right now

		// time
		void   Advance();             // work through everything that is due now, then refresh the world
		double NextDue() const;       // earliest pending deadline (0 = none)

		// messages
		void Report(const std::string& text, bool important = false);

		// save game
		void Save(SKSE::SerializationInterface* i);
		void Load(SKSE::SerializationInterface* i, std::uint32_t version, std::uint32_t length);
		void Revert();
		void TakeOverOldSave();  // first load of a save made with the Papyrus version

		// payment: manual = safe first, then player; manager = safe only
		static int  SafeGold();
		static int  PlayerGold();
		bool        CanPay(int cost, bool managerOnly) const;
		bool        Pay(int cost, bool managerOnly);
		void        Earn(int gold);

	private:
		double now_ = 0.0;  // time of the event being processed (Advance) or the current game time
		void   StartRest(int workers, double at, Job job);
		Rest   Treat(Health h, double at, bool meal);  // uses medicine and the medic for one injured / sick worker
		void   Infect();                               // contagion: one free or healthy resting worker falls sick
		void   EndRest();                      // the earliest rest is over: death, healing, contagion
		bool   ProcessNext(double now);
		void   CompleteSearch(int m);
		void   CompleteMining(int m);
		void   CompleteResearch(ResearchKind kind);
		void   SmelterStep(int s);
		void   EndShift(int s, const char* why);
		bool   BeginCycle(int s);
		void   DeliveryStep();
		void   ManagerTick();
		int    RollOre(int requested, int rarity) const;
	};

	const char* OreName(int i);
	std::string MatName(int i, bool ingot);  // "Iron ore" / "Eisenbarren"
	const char* WhyText(std::string_view why);
	std::string AOre(int i);
}
