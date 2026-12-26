#pragma once
// Skyrim Mining Company - add-on "Trade & Achievements" (plugin SMC_Trade.esp, ESL, master SMC.esp).
// Five shops in front of the big cities turn company ingots into goods and sell them; every shop climbs five stages by
// goods sold and makes one masterpiece (two for the gauntlets & boots shop). Achievements watch the whole company.
// Everything lives in this DLL; without SMC_Trade.esp the shops and achievements stay hidden (their saved data is kept).

namespace SMC::Trade
{
	inline constexpr std::string_view kPlugin = "SMC_Trade.esp"sv;
	inline constexpr int kShops = 5;
	inline constexpr int kStages = 5;
	inline constexpr int kMasterpieces = 6;

	// plugin forms (local ids in SMC_Trade.esp, ESL range)
	namespace Fid
	{
		inline constexpr RE::FormID Masterpiece[kMasterpieces] = { 0x800, 0x801, 0x802, 0x803, 0x804, 0x805 };  // sword, cuirass, shield, helmet, gauntlets, boots
		inline constexpr RE::FormID Display[kMasterpieces] = { 0x810, 0x811, 0x812, 0x813, 0x814, 0x815 };      // HQ display refs (initially disabled)
		inline constexpr RE::FormID ShopWorkers = 0x900;  // shop s, worker k (0..3): 0x900 + 16 * s + k (refs, initially disabled)
	}

	enum class Problem : std::uint8_t { None, NoMaterial, NoGold, Idle };

	struct Shop
	{
		bool         owned = false;
		int          material = -1;   // ingot material it works with (-1 = none chosen)
		bool         supply = true;   // take ingots from the company stock
		int          sold = 0;        // goods sold (drives the stage)
		int          soldEbony = 0;   // ebony goods sold (masterpiece)
		bool         masterpiece = false;
		double       nextRun = 0.0;   // next production run (game days)
		double       paidUntil = 0.0; // wage paid until (game days)
		double       carry = 0.0;     // fraction of a good carried to the next run
		Problem      problem = Problem::None;
		std::int64_t earned = 0;
		int          lastMade = 0;
	};

	struct State
	{
		std::array<Shop, kShops> shops{};
		std::uint64_t unlocked = 0;                  // achievement bits
		std::array<double, 64> unlockedAt{};         // game day of each unlock
		int ebonyMines = 0;                          // counted since the add-on DLL runs
		int safeMines = 0;                           // mines exhausted without a death
		int goodsSold = 0;
		bool kingSeen = false;                       // all masterpieces worn at once (seen once)
	};

	State& Get();

	// shop catalogue
	struct ShopInfo
	{
		const char* name;      // "Weaponsmith"
		const char* city;      // "Whiterun"
		const char* goods;     // "weapons"
		const char* good;      // "weapon"
		int         ingots;    // ingots per good
	};
	const ShopInfo& Info(int s);
	const char* MasterpieceName(int m);

	bool Enabled();                     // SMC_Trade.esp is loaded
	int  Stage(const Shop& s);          // 1..5
	int  NextStageAt(const Shop& s);    // goods sold needed for the next stage (0 = max)
	int  MaxMaterial(int stage);        // highest ingot material the stage allows
	int  GoodPrice(const Shop& s, int material);
	int  PerDay(const Shop& s);
	int  Wage(const Shop& s);
	int  Price(int s);

	// actions (game thread, company lock held)
	bool Buy(int s);
	bool SetMaterial(int s, int material);
	bool SetSupply(int s, bool on);

	// company clock
	double NextDue();
	bool   ProcessDue(double t);   // handles every shop event due at t; false = nothing due at t
	void   Check();                // achievements; call after changes
	void   SyncWorld();            // shop workers and HQ displays

	// hooks from the company
	void OnMineFound(int ore);
	void OnMineDone(int lost);

	// achievements for the view
	struct Achievement
	{
		const char* id;
		const char* cat;
		const char* name;
		const char* text;
	};
	int                AchievementCount();
	const Achievement& AchievementAt(int i);
	std::pair<std::int64_t, std::int64_t> Progress(int i);  // current, goal

	// save game (record 'SHOP')
	void Save(SKSE::SerializationInterface* i);
	void Load(SKSE::SerializationInterface* i, std::uint32_t version);
	void Revert();

	void RegisterEvents();   // equip events (King of the Company)
	void DebugShop(int s, int sold);  // test helper: shop s owned with `sold` goods sold
}
