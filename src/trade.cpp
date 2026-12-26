// Skyrim Mining Company - add-on "Trade & Achievements": shops, production, stages, masterpieces, achievements.
#include "trade.h"
#include "company.h"
#include "config.h"
#include "util.h"

#undef PlaySound  // windows.h macro hides RE::PlaySound

namespace SMC::Trade
{
	namespace
	{
		constexpr double kHour = 1.0 / 24.0;
		constexpr std::uint32_t kVersion = 1;
		State g_state;

		const ShopInfo kShopInfo[kShops] = {
			{ "Weaponsmith", "Whiterun", "weapons", "weapon", 2 },
			{ "Armorer", "Windhelm", "cuirasses", "cuirass", 5 },
			{ "Shieldwright", "Solitude", "shields", "shield", 3 },
			{ "Helmsmith", "Markarth", "helmets", "helmet", 3 },
			{ "Gauntlets & Boots", "Riften", "gauntlets and boots", "pair", 2 },
		};
		// masterpieces of shop s: s, and the boots (5) for the gauntlets shop
		const char* kMasterpiece[kMasterpieces] = { "Company Blade", "Company Cuirass", "Company Shield", "Company Helmet", "Company Gauntlets", "Company Boots" };

		// full form id from the plugin's own load index (TESDataHandler::LookupForm gave nullptr for SMC_Trade.esp in game, 26.12.)
		RE::FormID FullId(RE::FormID local)
		{
			auto dh = RE::TESDataHandler::GetSingleton();
			auto file = dh ? dh->LookupModByName(kPlugin) : nullptr;
			if (!file) return 0;
			if (file->IsLight()) return 0xFE000000u | (static_cast<RE::FormID>(file->GetSmallFileCompileIndex()) << 12) | (local & 0xFFFu);
			return (static_cast<RE::FormID>(file->GetCompileIndex()) << 24) | (local & 0x00FFFFFFu);
		}
		template <class T>
		T* PForm(RE::FormID local)
		{
			auto id = FullId(local);
			auto f = id ? RE::TESForm::LookupByID(id) : nullptr;
			return f ? f->As<T>() : nullptr;
		}
		// references by plain TESForm + AsReference: LookupForm<TESObjectREFR> gives nullptr for NPC references (ACHR, checked in game)
		RE::TESObjectREFR* PRef(RE::FormID local)
		{
			auto f = PForm<RE::TESForm>(local);
			return f ? f->AsReference() : nullptr;
		}

		// ---------------- achievements ----------------
		// progress functions read the company and the trade state (company lock held)
		using ProgFn = std::pair<std::int64_t, std::int64_t> (*)();
		struct Def
		{
			Achievement a;
			ProgFn      prog;
		};

		std::pair<std::int64_t, std::int64_t> P(std::int64_t cur, std::int64_t goal) { return { std::min(cur, goal), goal }; }
		int ShopsOwned() { int n = 0; for (auto& s : g_state.shops) n += s.owned ? 1 : 0; return n; }
		int ShopsAt(int stage) { int n = 0; for (auto& s : g_state.shops) n += (s.owned && Stage(s) >= stage) ? 1 : 0; return n; }
		int Masterpieces() { int n = 0; for (int s = 0; s < kShops; ++s) n += g_state.shops[s].masterpiece ? (s == 4 ? 2 : 1) : 0; return n; }
		int BestStage() { int b = 0; for (auto& s : g_state.shops) if (s.owned) b = std::max(b, Stage(s)); return b; }
		int MiningResearch(const Company& c) { return c.maxRarity + c.rarityChance + c.safety + c.miningTimeLevel + c.maxWorkersLevel + c.amountLevel + c.searchTimeLevel + c.mineSlotsLevel + c.researchTimeLevel; }
		int SmeltResearch(const Company& c) { return c.smeltSlotLevel + c.smeltTimeLevel + c.smeltEffLevel + c.smeltDoubleLevel; }
		Company& C() { return Company::Get(); }

		const Def kDefs[] = {
			// company
			{ { "worker1", "Company", "Humble Beginnings", "Hire your first worker." }, [] { return P(C().total + C().stats.deaths > 0 ? 1 : 0, 1); } },
			{ { "worker10", "Company", "Full Crew", "Employ 10 workers at once." }, [] { return P(C().total, 10); } },
			{ { "worker20", "Company", "Full House", "Employ 20 workers at once." }, [] { return P(C().total, 20); } },
			{ { "manager", "Company", "Middle Management", "Hire the manager." }, [] { return P(C().manager.hired ? 1 : 0, 1); } },
			{ { "medic", "Company", "In Good Hands", "Hire the company medic." }, [] { return P(C().medicHired ? 1 : 0, 1); } },
			// mining
			{ { "mine1", "Mining", "Prospector", "Find your first mine." }, [] { return P(C().stats.minesFound, 1); } },
			{ { "mine25", "Mining", "Seasoned Prospector", "Find 25 mines." }, [] { return P(C().stats.minesFound, 25); } },
			{ { "ebony", "Mining", "Black Gold", "Find an Ebony mine." }, [] { return P(g_state.ebonyMines, 1); } },
			{ { "ore1k", "Mining", "Ore Hauler", "Mine 1,000 ore." }, [] { return P(C().stats.oreMined, 1000); } },
			{ { "ore10k", "Mining", "Mountain Mover", "Mine 10,000 ore." }, [] { return P(C().stats.oreMined, 10000); } },
			// smelting and sales
			{ { "ingot1", "Smelting & Sales", "First Ingot", "Smelt your first ingot." }, [] { return P(C().stats.ingotsSmelted, 1); } },
			{ { "ingot1k", "Smelting & Sales", "Foundry", "Smelt 1,000 ingots." }, [] { return P(C().stats.ingotsSmelted, 1000); } },
			{ { "deliv1", "Smelting & Sales", "On the Road", "Complete your first delivery." }, [] { return P(C().stats.deliveries, 1); } },
			{ { "deliv50", "Smelting & Sales", "Caravan Master", "Complete 50 deliveries." }, [] { return P(C().stats.deliveries, 50); } },
			{ { "gold100k", "Smelting & Sales", "Wealthy", "Earn 100,000 gold with the company." }, [] { return P(C().stats.goldEarned, 100000); } },
			{ { "gold1m", "Smelting & Sales", "Tycoon", "Earn 1,000,000 gold with the company." }, [] { return P(C().stats.goldEarned, 1000000); } },
			// research
			{ { "research1", "Research", "Scholar", "Complete your first research." }, [] { return P(C().stats.researchDone, 1); } },
			{ { "researchm", "Research", "Mining Expert", "Complete all mining research." }, [] { return P(MiningResearch(C()), 30); } },
			{ { "researchs", "Research", "Master Smelter", "Complete all smelting research." }, [] { return P(SmeltResearch(C()), 13); } },
			// trade
			{ { "shop1", "Trade", "Industrialist", "Buy your first shop." }, [] { return P(ShopsOwned(), 1); } },
			{ { "shop5", "Trade", "Merchant Empire", "Own all five shops." }, [] { return P(ShopsOwned(), kShops); } },
			{ { "stage3", "Trade", "Rising Business", "Bring a shop to stage 3." }, [] { return P(BestStage(), 3); } },
			{ { "stage5", "Trade", "Master Workshop", "Bring a shop to stage 5." }, [] { return P(BestStage(), 5); } },
			{ { "stage5all", "Trade", "Masters of the Trade", "Bring all five shops to stage 5." }, [] { return P(ShopsAt(5), kShops); } },
			{ { "goods1k", "Trade", "Mass Production", "Sell 1,000 goods in your shops." }, [] { return P(g_state.goodsSold, 1000); } },
			{ { "master1", "Trade", "Masterpiece", "Receive your first masterpiece." }, [] { return P(Masterpieces(), 1); } },
			{ { "master6", "Trade", "The Collection", "Receive all six masterpieces." }, [] { return P(Masterpieces(), kMasterpieces); } },
			// completion
			{ { "safe50", "Completion", "Safety First", "Exhaust 50 mines without losing a miner." }, [] { return P(g_state.safeMines, 50); } },
			{ { "king", "Completion", "King of the Company", "Wear all six masterpieces at once." }, [] { return P(g_state.kingSeen ? 1 : 0, 1); } },
			{ { "all", "Completion", "Completionist", "Unlock every other achievement." }, [] {
				 std::int64_t n = 0;
				 for (int i = 0; i < AchievementCount() - 1; ++i) n += (g_state.unlocked >> i) & 1;
				 return P(n, AchievementCount() - 1);
			 } },
		};
		constexpr int kDefCount = static_cast<int>(std::size(kDefs));
		static_assert(kDefCount <= 64);

		void Unlock(int i)
		{
			auto& st = g_state;
			if ((st.unlocked >> i) & 1) return;
			st.unlocked |= (1ull << i);
			st.unlockedAt[i] = Now();
			auto& a = kDefs[i].a;
			std::string t = F("Achievement unlocked: {} - {}", a.name, a.text);
			C().log.push_front({ Now(), t });
			while (C().log.size() > 40) C().log.pop_back();
			logger::info("{}", t);
			Notify(t);
			RE::PlaySound("UISkillIncreaseSD");
		}

		// the masterpiece items of shop s go into the company output chest
		void GiveMasterpiece(int s)
		{
			auto chest = Ref(Id::OutputChest);
			for (int m : { s, s == 4 ? 5 : -1 }) {
				if (m < 0) continue;
				auto item = PForm<RE::TESBoundObject>(Fid::Masterpiece[m]);
				if (!item) {  // armor / weapon records cast through TESForm
					if (auto f = PForm<RE::TESForm>(Fid::Masterpiece[m])) item = f->As<RE::TESBoundObject>();
				}
				if (chest && item) chest->AddObjectToContainer(item, nullptr, 1, nullptr);
				else logger::warn("masterpiece {} could not be given (chest {}, item {})", m, chest != nullptr, item != nullptr);
			}
		}

		// one production run of shop s at time t
		void Run(int s, double t)
		{
			auto& c = C();
			auto& sh = g_state.shops[s];
			auto& info = kShopInfo[s];
			auto& cfg = Cfg();
			sh.nextRun = t + cfg.shopCycleHours * kHour;
			Problem before = sh.problem;
			int stageBefore = Stage(sh);
			auto setProblem = [&](Problem p, const std::string& why) {
				sh.problem = p;
				sh.lastMade = 0;
				if (p != before && p != Problem::None) {
					c.log.push_front({ t, F("{} ({}): {}", info.name, info.city, why) });
					while (c.log.size() > 40) c.log.pop_back();
					Notify(F("{}: {}", info.name, why));
				}
			};
			if (sh.material < 0 || !sh.supply) { setProblem(Problem::Idle, "no material chosen - the workshop is idle."); return; }
			if (sh.paidUntil <= t) {
				int wage = Wage(sh);
				if (!c.Pay(wage, true)) { setProblem(Problem::NoGold, F("the company safe can not pay the {} gold wage.", Gold(wage))); return; }
				sh.paidUntil = t + 1.0;
			}
			double want = PerDay(sh) * cfg.shopCycleHours / 24.0 + sh.carry;
			int    n = static_cast<int>(want);
			int    have = c.ingotStock[sh.material] / info.ingots;
			int    made = std::min(n, have);
			if (made <= 0 && n > 0) { setProblem(Problem::NoMaterial, F("out of {}.", MatName(sh.material, true))); return; }
			sh.carry = made == n ? want - n : 0.0;
			c.ingotStock[sh.material] -= made * info.ingots;
			int gold = made * GoodPrice(sh, sh.material);
			c.Earn(gold);
			sh.earned += gold;
			sh.sold += made;
			if (sh.material == 6) sh.soldEbony += made;
			g_state.goodsSold += made;
			sh.lastMade = made;
			sh.problem = Problem::None;
			if (before == Problem::NoMaterial || before == Problem::NoGold) {
				c.log.push_front({ t, F("{} ({}) works again.", info.name, info.city) });
			}
			if (int st = Stage(sh); st > stageBefore) {
				std::string mats;
				for (int m = MaxMaterial(stageBefore) + 1; m <= MaxMaterial(st); ++m) mats += (mats.empty() ? "" : ", ") + std::string(OreName(m));
				c.Report(F("{} ({}) reached stage {}: {} {} a day{}.", info.name, info.city, st, PerDay(sh), info.goods,
							 mats.empty() ? "" : F(", now also {}", mats)),
					true);
			}
			if (!sh.masterpiece && Stage(sh) >= kStages && sh.soldEbony >= cfg.shopEbonyForMasterpiece) {
				sh.masterpiece = true;
				GiveMasterpiece(s);
				c.Report(s == 4 ? F("The {} in {} made their masterpieces: the Company Gauntlets and the Company Boots. They are in the output chest of the headquarters.", info.name, info.city) :
				                  F("The {} in {} made their masterpiece: the {}. It is in the output chest of the headquarters.", info.name, info.city, kMasterpiece[s]),
					true);
			}
		}

		// ---------------- King of the Company: equip events ----------------
		bool WearsAll()
		{
			auto pc = RE::PlayerCharacter::GetSingleton();
			if (!pc) return false;
			for (int m = 0; m < kMasterpieces; ++m) {
				auto f = PForm<RE::TESForm>(Fid::Masterpiece[m]);
				if (!f) return false;
				bool worn = false;
				if (auto w = f->As<RE::TESObjectWEAP>()) {
					worn = pc->GetEquippedObject(false) == w || pc->GetEquippedObject(true) == w;
				} else if (auto a = f->As<RE::TESObjectARMO>()) {
					auto slot = a->GetSlotMask();
					worn = pc->GetWornArmor(slot) == a;
				}
				if (!worn) return false;
			}
			return true;
		}

		class Equip : public RE::BSTEventSink<RE::TESEquipEvent>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(const RE::TESEquipEvent* e, RE::BSTEventSource<RE::TESEquipEvent>*) override
			{
				if (!e || !e->equipped || !e->actor || !e->actor->IsPlayerRef() || g_state.kingSeen || !Enabled()) return RE::BSEventNotifyControl::kContinue;
				SKSE::GetTaskInterface()->AddTask([] {
					auto& c = C();
					std::scoped_lock l(c.lock);
					if (g_state.kingSeen || !WearsAll()) return;
					g_state.kingSeen = true;
					Check();
					Box("King of the Company\n\nYou wear every masterpiece your workshops ever made. All of Skyrim knows whose ore built them.");
				});
				return RE::BSEventNotifyControl::kContinue;
			}
		};
	}

	State& Get() { return g_state; }
	const ShopInfo& Info(int s) { return kShopInfo[std::clamp(s, 0, kShops - 1)]; }
	const char* MasterpieceName(int m) { return kMasterpiece[std::clamp(m, 0, kMasterpieces - 1)]; }

	bool Enabled()
	{
		static int cached = -1;
		if (cached < 0) {
			auto dh = RE::TESDataHandler::GetSingleton();
			if (!dh) return false;
			cached = dh->LookupModByName(kPlugin) ? 1 : 0;
		}
		return cached == 1;
	}

	int Stage(const Shop& s)
	{
		int st = 1;
		for (int i = 1; i < kStages; ++i)
			if (s.sold >= Cfg().shopStageAt[i]) st = i + 1;
		return st;
	}
	int NextStageAt(const Shop& s)
	{
		int st = Stage(s);
		return st >= kStages ? 0 : Cfg().shopStageAt[st];
	}
	// stage 1: iron, corundum; 2: + quicksilver, moonstone; 3: + orichalcum; 4: + malachite; 5: + ebony
	int MaxMaterial(int stage)
	{
		static const int k[kStages + 1] = { 1, 1, 3, 4, 5, 6 };
		return k[std::clamp(stage, 0, kStages)];
	}
	int GoodPrice(const Shop& s, int material)
	{
		auto& cfg = Cfg();
		int    m = std::clamp(material, 0, 6);
		double unit = static_cast<double>(cfg.ingotPrice[m]) / std::max(cfg.lotSize, 1);
		int    idx = static_cast<int>(&s - g_state.shops.data());
		int    ingots = (idx >= 0 && idx < kShops) ? kShopInfo[idx].ingots : 2;
		return static_cast<int>(std::round(unit * ingots * (cfg.shopMarkupBase + cfg.shopMarkupStep * Stage(s))));
	}
	int PerDay(const Shop& s) { return Cfg().shopPerDay[Stage(s) - 1]; }
	int Wage(const Shop& s) { return Cfg().shopWage[Stage(s) - 1]; }
	int Price(int s) { return Cfg().shopPrice[std::clamp(s, 0, kShops - 1)]; }

	bool Buy(int s)
	{
		if (s < 0 || s >= kShops || !Enabled()) return false;
		auto& sh = g_state.shops[s];
		auto& c = C();
		if (sh.owned) return true;
		if (!c.companyBought) { Notify("Only the owner of the Skyrim Mining Company can buy this workshop."); return false; }
		int cost = Price(s);
		if (!c.Pay(cost, false)) { Notify(F("The {} costs {} gold (company safe, then your purse).", kShopInfo[s].name, Gold(cost))); return false; }
		double now = Now();
		sh = {};
		sh.owned = true;
		sh.material = 0;  // iron: the first good can come right away
		sh.nextRun = now + Cfg().shopCycleHours * kHour;
		c.Report(F("You bought the {} in {} for {} gold. It makes {} from company ingots - choose the material in its window.", kShopInfo[s].name, kShopInfo[s].city,
					 Gold(cost), kShopInfo[s].goods),
			true);
		Check();
		return true;
	}

	bool SetMaterial(int s, int material)
	{
		if (s < 0 || s >= kShops) return false;
		auto& sh = g_state.shops[s];
		if (!sh.owned) return false;
		if (material < -1 || material > MaxMaterial(Stage(sh))) { Notify(F("The workshop can not work {} yet.", material >= 0 && material <= 6 ? MatName(material, true) : "that")); return false; }
		sh.material = material;
		if (sh.problem == Problem::Idle || sh.problem == Problem::NoMaterial) sh.problem = Problem::None;
		return true;
	}

	bool SetSupply(int s, bool on)
	{
		if (s < 0 || s >= kShops || !g_state.shops[s].owned) return false;
		g_state.shops[s].supply = on;
		return true;
	}

	double NextDue()
	{
		double t = 0.0;
		for (auto& s : g_state.shops)
			if (s.owned && s.nextRun > 0.0 && (t == 0.0 || s.nextRun < t)) t = s.nextRun;
		return t;
	}

	bool ProcessDue(double t)
	{
		bool any = false;
		for (int s = 0; s < kShops; ++s) {
			auto& sh = g_state.shops[s];
			if (sh.owned && sh.nextRun > 0.0 && sh.nextRun <= t) {
				Run(s, sh.nextRun);
				any = true;
			}
		}
		return any;
	}

	void Check()
	{
		if (!Enabled()) return;
		static std::mutex m;  // Check runs from the game task and from the equip event: without the lock one achievement was announced twice
		std::scoped_lock  l(m);
		for (int i = 0; i < kDefCount; ++i) {
			if ((g_state.unlocked >> i) & 1) continue;
			auto [cur, goal] = kDefs[i].prog();
			if (cur >= goal) Unlock(i);
		}
	}

	void SyncWorld()
	{
		if (!Enabled()) return;
		for (int m = 0; m < kMasterpieces; ++m) {
			int  shop = m == 5 ? 4 : m;
			auto r = PRef(Fid::Display[m]);
			if (!r) continue;
			bool on = g_state.shops[shop].masterpiece;
			if (on && r->IsDisabled()) r->Enable(false);
			else if (!on && !r->IsDisabled()) r->Disable();
		}
		for (int s = 0; s < kShops; ++s) {
			auto& sh = g_state.shops[s];
			int   want = sh.owned ? std::min(Stage(sh), 4) : 0;  // workers 1..4 (stage 5 keeps four, the master works with them)
			for (int k = 0; k < 4; ++k) {
				auto a = PRef(Fid::ShopWorkers + 16 * s + k);
				if (!a) continue;
				bool on = k < want;
				if (on && a->IsDisabled()) a->Enable(false);
				else if (!on && !a->IsDisabled()) a->Disable();
			}
		}
	}

	void OnMineFound(int ore) { if (ore == 6) ++g_state.ebonyMines; }
	void OnMineDone(int lost) { if (lost == 0) ++g_state.safeMines; }

	int                AchievementCount() { return kDefCount; }
	const Achievement& AchievementAt(int i) { return kDefs[std::clamp(i, 0, kDefCount - 1)].a; }
	std::pair<std::int64_t, std::int64_t> Progress(int i) { return kDefs[std::clamp(i, 0, kDefCount - 1)].prog(); }

	// ---------------- save game ----------------
	void Save(SKSE::SerializationInterface* si)
	{
		if (!si->OpenRecord('SHOP', kVersion)) return;
		auto w = [&](const auto& v) { si->WriteRecordData(&v, sizeof(v)); };
		auto& st = g_state;
		std::uint32_t n = kShops;
		w(n);
		for (auto& s : st.shops) {
			w(s.owned); w(s.material); w(s.supply); w(s.sold); w(s.soldEbony); w(s.masterpiece); w(s.nextRun); w(s.paidUntil); w(s.carry);
			w(s.problem); w(s.earned); w(s.lastMade);
		}
		w(st.unlocked);
		n = static_cast<std::uint32_t>(st.unlockedAt.size());
		w(n);
		for (auto v : st.unlockedAt) w(v);
		w(st.ebonyMines); w(st.safeMines); w(st.goodsSold); w(st.kingSeen);
	}

	void Load(SKSE::SerializationInterface* si, std::uint32_t version)
	{
		Revert();
		if (version < 1 || version > kVersion) { logger::error("trade: unknown record version {}", version); return; }
		bool ok = true;
		auto r = [&](auto& v) { if (ok && si->ReadRecordData(&v, sizeof(v)) != sizeof(v)) ok = false; };
		auto& st = g_state;
		std::uint32_t n = 0;
		r(n);
		if (n > 16) ok = false;
		for (std::uint32_t k = 0; ok && k < n; ++k) {
			Shop s;
			r(s.owned); r(s.material); r(s.supply); r(s.sold); r(s.soldEbony); r(s.masterpiece); r(s.nextRun); r(s.paidUntil); r(s.carry);
			r(s.problem); r(s.earned); r(s.lastMade);
			if (ok && k < static_cast<std::uint32_t>(kShops)) st.shops[k] = s;
		}
		r(st.unlocked);
		n = 0;
		r(n);
		if (n > 64) ok = false;
		for (std::uint32_t k = 0; ok && k < n; ++k) r(st.unlockedAt[k]);
		r(st.ebonyMines); r(st.safeMines); r(st.goodsSold); r(st.kingSeen);
		if (!ok) logger::error("trade: record damaged - values after the damaged part keep their defaults");
		int owned = 0;
		for (auto& s : st.shops) owned += s.owned ? 1 : 0;
		logger::info("trade loaded: {} shop(s), {} achievement(s)", owned, std::popcount(st.unlocked));
	}

	void Revert() { g_state = {}; }

	void RegisterEvents()
	{
		static Equip equip;
		if (auto src = RE::ScriptEventSourceHolder::GetSingleton()) src->AddEventSink<RE::TESEquipEvent>(&equip);
		logger::info("trade: {} ({})", Enabled() ? "SMC_Trade.esp loaded - shops and achievements on" : "SMC_Trade.esp not loaded - shops and achievements hidden",
			kDefCount);
		if (Enabled()) {
			auto blade = PForm<RE::TESForm>(Fid::Masterpiece[0]);
			auto worker = PRef(Fid::ShopWorkers);
			logger::info("trade forms: masterpiece {:08X} -> {}, worker {:08X} -> {}", FullId(Fid::Masterpiece[0]), blade ? "ok" : "MISSING",
				FullId(Fid::ShopWorkers), worker ? "ok" : "MISSING");
		}
	}

	void DebugShop(int s, int sold)
	{
		if (s < 0 || s >= kShops) return;
		auto& sh = g_state.shops[s];
		if (!sh.owned) {
			sh = {};
			sh.owned = true;
			sh.material = 0;
			sh.nextRun = Now() + Cfg().shopCycleHours * kHour;
		}
		sh.sold = std::max(0, sold);
		if (Stage(sh) >= kStages) sh.soldEbony = std::max(sh.soldEbony, sold - Cfg().shopStageAt[kStages - 1]);
		logger::info("debug: shop {} owned, {} sold (stage {})", s, sh.sold, Stage(sh));
	}
}
