#include "company.h"
#include "config.h"
#include "research.h"
#include "trade.h"
#include "ui.h"
#include "util.h"
#include "world.h"

namespace SMC
{
	namespace
	{
		constexpr double kHour = 1.0 / 24.0;
		constexpr double kMinHours = 0.05;

		RE::TESBoundObject* GoldForm() { return RE::TESForm::LookupByID<RE::TESBoundObject>(0x0000000F); }

		int CountOf(RE::TESObjectREFR* ref, RE::TESBoundObject* item)
		{
			if (!ref || !item) return 0;
			auto inv = ref->GetInventoryCounts([item](RE::TESBoundObject& o) { return &o == item; });
			auto it = inv.find(item);
			return it != inv.end() ? it->second : 0;
		}

		// headquarters key into the player's inventory (20.12.: the key never arrived because Form<TESBoundObject> returned null for it)
		// checked afterwards; Papyrus ObjectReference.AddItem as fallback.
		void GiveKey()
		{
			auto player = RE::PlayerCharacter::GetSingleton();
			RE::TESBoundObject* key = Form<RE::TESKey>(Id::CompanyKey);  // as TESKey: the cast to TESBoundObject fails for keys
			if (!player || !key) { logger::warn("company key {:06X} not found", Id::CompanyKey); return; }
			int before = CountOf(player, key);
			player->AddObjectToContainer(key, nullptr, 1, nullptr);
			int after = CountOf(player, key);
			logger::info("company key {:08X}: {} -> {} (AddObjectToContainer)", key->GetFormID(), before, after);
			if (after > before) return;
			auto vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
			auto policy = vm ? vm->GetObjectHandlePolicy() : nullptr;
			if (!policy) return;
			auto handle = policy->GetHandleForObject(static_cast<RE::VMTypeID>(player->GetFormType()), player);
			RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
			auto args = RE::MakeFunctionArguments(static_cast<RE::TESForm*>(key), static_cast<std::int32_t>(1), false);
			bool ok = vm->DispatchMethodCall(handle, "ObjectReference"sv, "AddItem"sv, args, cb);
			logger::info("company key: Papyrus AddItem dispatched {}", ok);
		}

		// after every change: world, globals, wecker, open UI
		void AfterChange()
		{
			auto& c = Company::Get();
			World::Sync();
			World::MirrorGlobals();
			Trade::Check();
			Trade::SyncWorld();
			World::ScheduleClock(c.NextDue());
			UI::Refresh();
		}

		std::string Hours(double h)
		{
			if (h < 1.0) return std::format("{} min", static_cast<int>(std::round(h * 60.0)));
			if (std::abs(h - std::round(h)) < 0.05) return std::format("{} h", static_cast<int>(std::round(h)));
			return std::format("{:.1f} h", h);
		}
	}

	// "an Iron mine", "a Corundum mine"
	std::string AOre(int i)
	{
		std::string n = OreName(i);
		return (std::string_view("AEIOU").find(n[0]) != std::string_view::npos ? "an " : "a ") + n + " mine";
	}

	const char* OreName(int i)
	{
		static const char* n[7] = { "Iron", "Corundum", "Quicksilver", "Moonstone", "Orichalcum", "Malachite", "Ebony" };
		if (i < 0 || i > 6) return "Unknown";
		return n[i];
	}

	// end-of-shift reason (internal key) as text
	const char* WhyText(std::string_view why)
	{
		if (why == "stopped") return "stopped";
		if (why == "shift over") return "shift over";
		if (why == "out of ore") return "out of ore";
		return why.data();
	}

	// "Iron ore" / "Iron ingots"
	std::string MatName(int i, bool ingot)
	{
		return std::string(OreName(i)) + (ingot ? " ingots" : " ore");
	}

	// ---------------- derived values ----------------

	int Company::Searching() const
	{
		int n = 0;
		for (auto& m : mines) n += m.state == MineState::Searching ? 1 : 0;
		return n;
	}
	int Company::Mining() const
	{
		int n = 0;
		for (auto& m : mines) n += (m.state == MineState::Mining || m.state == MineState::Recovering) ? m.workers : 0;
		return n;
	}
	int Company::Smelting() const
	{
		int n = 0;
		for (auto& s : smelters) n += s.staffed ? 1 : 0;
		return n;
	}
	int    Company::DeliveryWorkers() const { return delivery.active ? Cfg().deliveryWorkers : 0; }
	double Company::MiningHours() const { return std::max(Cfg().baseMiningHours - 4.0 * miningTimeLevel, 1.0); }
	int    Company::SafetyGap() const { return std::clamp(Cfg().maxSafetyLevel - safety, 0, 6); }
	int    Company::MiningWage(int workers) const { return (Cfg().miningBaseWage + Cfg().miningHazardPerGap * SafetyGap()) * workers; }
	double Company::DeathChance() const { return Cfg().workerDeaths ? std::min(SafetyGap() * Cfg().deathChancePerGap, 1.0) : 0.0; }
	int    Company::HireCost() const { return Cfg().hireBaseCost + Cfg().hireCostStep * total; }
	int    Company::NextSlotCost() const { return slots >= 20 ? 0 : Cfg().slotCost[std::clamp(slots + 1, 6, 20)]; }
	int    Company::LotValue(const Lot& l) const
	{
		int m = std::clamp(l.material, 0, 6);
		return l.ingot ? Cfg().ingotPrice[m] : Cfg().orePrice[m];
	}
	int Company::CompletedResearch() const
	{
		return maxRarity + rarityChance + safety + miningTimeLevel + maxWorkersLevel + amountLevel + searchTimeLevel + mineSlotsLevel + researchTimeLevel +
		       smeltSlotLevel + smeltTimeLevel + smeltEffLevel + smeltDoubleLevel;
	}

	// ---------------- money ----------------

	int Company::SafeGold() { return CountOf(Ref(Id::Safe), GoldForm()); }
	int Company::PlayerGold() { return CountOf(RE::PlayerCharacter::GetSingleton(), GoldForm()); }

	bool Company::CanPay(int cost, bool managerOnly) const
	{
		if (cost <= 0) return true;
		int have = SafeGold() + (managerOnly ? 0 : PlayerGold());
		return have >= cost;
	}

	bool Company::Pay(int cost, bool managerOnly)
	{
		if (cost <= 0) return true;
		if (!CanPay(cost, managerOnly)) return false;
		auto gold = GoldForm();
		auto safe = Ref(Id::Safe);
		int  fromSafe = std::min(SafeGold(), cost);
		if (fromSafe > 0 && safe) safe->RemoveItem(gold, fromSafe, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
		int rest = cost - fromSafe;
		if (rest > 0) RE::PlayerCharacter::GetSingleton()->RemoveItem(gold, rest, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
		stats.goldSpent += cost;
		return true;
	}

	void Company::Earn(int gold)
	{
		if (gold <= 0) return;
		if (auto safe = Ref(Id::Safe)) safe->AddObjectToContainer(GoldForm(), nullptr, gold, nullptr);
		stats.goldEarned += gold;
	}

	// ---------------- messages ----------------

	void Company::Report(const std::string& text, bool important)
	{
		log.push_front({ Now(), text });
		while (log.size() > 40) log.pop_back();
		logger::info("{}", text);
		if (important && Cfg().messageBoxes) Box(text);
		else Notify(text);
	}

	// ---------------- workers ----------------

	int Company::Injured() const { return static_cast<int>(std::ranges::count_if(rests, [](const Rest& r) { return r.health == Health::Injured; })); }
	int Company::Sick() const { return static_cast<int>(std::ranges::count_if(rests, [](const Rest& r) { return r.health == Health::Sick; })); }

	// One injured or sick worker: medicine (if in stock) and the medic. Death chances: injury - meal halves, medicine
	// quarters, both together 0; sickness - meal halves, medicine thirds, both a sixth, with the medic as well 0.
	// The medic halves whatever risk is left and stops contagion.
	Rest Company::Treat(Health h, double at, bool meal)
	{
		auto& c = Cfg();
		bool med = medicine > 0;
		if (med) --medicine;
		Rest r;
		r.health = h;
		double death = 0.0;
		if (h == Health::Injured) {
			++stats.injuries;
			if (meal && med) r.end = at + (medicHired ? c.injuredMedicRestHours : c.injuredRestHours) * kHour;
			else {
				r.end = at + c.injuredRestHours * kHour;
				death = c.injuryDeathChance * (meal ? 0.5 : 1.0) * (med ? 0.25 : 1.0);
			}
		} else {
			++stats.sicknesses;
			if (meal && med && medicHired) r.end = at + c.sickTreatedRestHours * kHour;
			else {
				r.end = at + c.sickRestHours * kHour;
				death = c.sickDeathChance * (meal ? 0.5 : 1.0) * (med ? 1.0 / 3.0 : 1.0);
			}
			r.contagious = !medicHired;
		}
		if (medicHired) death *= 0.5;
		r.death = c.workerDeaths ? static_cast<float>(death) : 0.0f;
		return r;
	}

	// workers coming back from a job: every one eats a meal if the company has one, then may be injured or sick
	void Company::StartRest(int workers, double at, Job job)
	{
		auto& c = Cfg();
		int injured = 0, sick = 0, noMed = 0;
		for (int i = 0; i < workers; ++i) {
			bool meal = meals > 0;
			if (meal) --meals;
			Health h = Health::Healthy;
			if (c.healthSystem) {
				double ps = meal ? c.sickChanceMeal : c.sickChance;
				double pi = (job == Job::Mining || job == Job::Recovery) ? c.injuryChanceMining : c.injuryChanceOther;
				if (Rand01() < ps) h = Health::Sick;
				else if (Rand01() < pi) h = Health::Injured;
			}
			if (h == Health::Healthy) {
				Rest r;
				r.end = at + (meal ? c.mealRestHours : c.restHours) * kHour;
				rests.push_back(r);
				continue;
			}
			if (medicine <= 0) ++noMed;
			rests.push_back(Treat(h, at, meal));
			(h == Health::Sick ? sick : injured) += 1;
		}
		std::ranges::sort(rests, {}, &Rest::end);
		if (injured || sick) {
			std::string t;
			if (injured && sick) t = F("{} worker(s) came back injured, {} sick.", injured, sick);
			else if (injured) t = F("{} worker(s) came back injured.", injured);
			else t = F("{} worker(s) came back sick.", sick);
			if (noMed) t += " There was no medicine.";
			else if (sick && !medicHired) t += " Without a medic the sickness can spread.";
			Report(t);
		}
	}

	void Company::EndRest()
	{
		Rest r = rests.front();
		rests.erase(rests.begin());
		bool died = r.death > 0.0f && Cfg().workerDeaths && Rand01() < r.death;
		if (died) {
			total = std::max(0, total - 1);
			++stats.deaths;
			++stats.healthDeaths;
			Report(r.health == Health::Sick ? "A sick worker has died." : "An injured worker has died of the wounds.", true);
		} else if (r.health == Health::Sick) Report("A sick worker is well again.");
		else if (r.health == Health::Injured) Report("An injured worker is fit for work again.");
		if (r.contagious && Cfg().healthSystem && !medicHired && Rand01() < Cfg().contagionChance) Infect();
	}

	// one other worker falls sick: a free one (then he rests) or a healthy resting one. At most one per sick worker,
	// so a sickness can not explode through the whole company at once.
	void Company::Infect()
	{
		int freeN = Free();
		int healthy = static_cast<int>(std::ranges::count_if(rests, [](const Rest& x) { return x.health == Health::Healthy; }));
		if (freeN + healthy <= 0) return;
		int k = RandInt(0, freeN + healthy - 1);
		bool meal = meals > 0;
		if (meal) --meals;
		Rest r = Treat(Health::Sick, now_, meal);
		if (k >= freeN) {
			int idx = k - freeN;
			for (auto& x : rests)
				if (x.health == Health::Healthy && idx-- == 0) {
					r.end = std::max(r.end, x.end);
					x = r;
					break;
				}
		} else rests.push_back(r);
		std::ranges::sort(rests, {}, &Rest::end);
		Report("The sickness spread: another worker is sick now.", true);
	}

	bool Company::OrderMeals()
	{
		auto& c = Cfg();
		if (!Pay(c.mealOrderCost, false)) { Notify(F("An order of {} meals costs {} gold.", c.mealOrderSize, Gold(c.mealOrderCost))); return false; }
		meals += c.mealOrderSize;
		Report(F("{} meals delivered - the company has {} now.", c.mealOrderSize, meals));
		AfterChange();
		return true;
	}

	bool Company::OrderMedicine()
	{
		auto& c = Cfg();
		if (!Pay(c.medicineOrderCost, false)) { Notify(F("An order of {} medicine costs {} gold.", c.medicineOrderSize, Gold(c.medicineOrderCost))); return false; }
		medicine += c.medicineOrderSize;
		Report(F("{} medicine delivered - the company has {} now.", c.medicineOrderSize, medicine));
		AfterChange();
		return true;
	}

	void Company::DebugPatients(int kind, int n)
	{
		now_ = Now();
		n = std::min(n, Free());
		for (int i = 0; i < n; ++i) {
			bool meal = meals > 0;
			if (meal) --meals;
			rests.push_back(Treat(kind == 2 ? Health::Sick : Health::Injured, now_, meal));
		}
		std::ranges::sort(rests, {}, &Rest::end);
		logger::info("debug: {} worker(s) {}", n, kind == 2 ? "sick" : "injured");
		Advance();
	}

	bool Company::HireMedic()
	{
		if (medicHired) return false;
		if (!Pay(Cfg().medicCost, false)) { Notify(F("The medic wants {} gold.", Gold(Cfg().medicCost))); return false; }
		medicHired = true;
		for (auto& r : rests) r.contagious = false;
		Report("The company has a medic now: sick workers no longer infect others, and injured ones heal faster.", true);
		AfterChange();
		return true;
	}

	bool Company::Hire()
	{
		if (total >= slots) { Notify(F("All {} worker slots are taken. Unlock another slot first.", slots)); return false; }
		if (total >= Id::kWorkers) { Notify("The company can not employ more than 20 workers."); return false; }
		int cost = HireCost();
		if (!Pay(cost, false)) { Notify(F("Hiring a worker costs {} gold (company safe, then your purse).", Gold(cost))); return false; }
		++total;
		Report(F("Worker hired for {} gold. Workers: {}, free: {}.", Gold(cost), total, Free()));
		AfterChange();
		return true;
	}

	bool Company::BuySlot()
	{
		if (slots >= 20) { Notify("All worker slots are unlocked."); return false; }
		int cost = NextSlotCost();
		if (!Pay(cost, false)) { Notify(F("Another worker slot costs {} gold.", Gold(cost))); return false; }
		++slots;
		Report(F("Worker slot {} of 20 unlocked for {} gold.", slots, Gold(cost)));
		AfterChange();
		return true;
	}

	// ---------------- mines ----------------

	int Company::RollOre(int requested, int rarity) const
	{
		if (requested <= 0) return 0;
		if (rarity >= requested) return requested;
		static const int kChance[6] = { 40, 50, 55, 60, 65, 70 };
		int c = kChance[std::clamp(rarity, 0, 5)];
		return RandInt(1, 100) <= c ? requested : requested - 1;
	}

	bool Company::StartSearch(int ore, bool byManager)
	{
		auto fail = [&](const std::string& t) { if (!byManager) Notify(t); return false; };
		if (ore < 0 || ore > maxRarity) return fail("Research this ore rarity first.");
		int used = 0, slot = -1;
		for (int i = 0; i < 3; ++i) {
			if (mines[i].state != MineState::Empty) ++used;
			else if (slot < 0 && i < MineSlots()) slot = i;
		}
		if (used >= MineSlots() || slot < 0) return fail("All mine slots are in use (found, searched or being worked).");
		if (Free() < 1) return fail("You need at least one free worker.");
		if (!Pay(Cfg().searchCost, byManager)) return fail(F("You need {} gold to pay the mine searcher.", Cfg().searchCost));
		auto& m = mines[slot];
		m = {};
		m.state = MineState::Searching;
		m.requestedOre = ore;
		m.raritySnap = rarityChance;
		m.amountSnap = std::max(MaxAmount(), Cfg().searchMinAmount);
		m.end = now_ + std::max(SearchHours(), kMinHours) * kHour;
		m.byManager = byManager;
		if (byManager) log.push_front({ now_, F("Manager: a worker searches for {}.", AOre(ore)) });
		else Report(F("A worker is searching for {} ({}).", AOre(ore), Hours(SearchHours())));
		AfterChange();
		return true;
	}

	void Company::CompleteSearch(int i)
	{
		auto& m = mines[i];
		int found = RollOre(m.requestedOre, m.raritySnap);
		int amount = RandInt(Cfg().searchMinAmount, std::max(m.amountSnap, Cfg().searchMinAmount));
		m.state = MineState::Found;
		m.ore = found;
		m.amount = amount;
		m.end = 0.0;
		++stats.minesFound;
		Trade::OnMineFound(found);
		StartRest(1, now_, Job::Search);
		Report(F("Mine {}: the searcher is back - found {} with {} ore.", i + 1, AOre(found), amount));
	}

	bool Company::StartMining(int i, int n, bool byManager)
	{
		auto fail = [&](const std::string& t) { if (!byManager) Notify(t); return false; };
		if (i < 0 || i > 2 || mines[i].state != MineState::Found) return fail("This mine can not be worked right now.");
		if (n < 1) return false;
		if (n > MaxWorkersPerMine()) return fail(F("Only {} worker(s) per mine are researched.", MaxWorkersPerMine()));
		if (n > Free()) return fail("Not enough free workers.");
		int cost = MiningWage(n);
		if (!Pay(cost, byManager)) return fail(F("The miners want {} gold.", Gold(cost)));
		auto& m = mines[i];
		m.state = MineState::Mining;
		m.workers = n;
		m.gap = SafetyGap();
		double h = std::max(MiningHours() / n, kMinHours);
		m.end = now_ + h * kHour;
		m.byManager = byManager;
		if (byManager) log.push_front({ now_, F("Manager: {} worker(s) mine the {} mine {}.", n, OreName(m.ore), i + 1) });
		else Report(F("Mining started at mine {} with {} worker(s): {}, {} gold.", i + 1, n, Hours(h), Gold(cost)));
		AfterChange();
		return true;
	}

	bool Company::StartRecovery(int i)
	{
		if (i < 0 || i > 2 || mines[i].state != MineState::Lost) return false;
		if (Free() < 1) { Notify("No free worker available."); return false; }
		if (!Pay(Cfg().recoveryCost, false)) { Notify(F("The recovery costs {} gold.", Cfg().recoveryCost)); return false; }
		auto& m = mines[i];
		m.state = MineState::Recovering;
		m.workers = 1;
		m.end = now_ + std::max(Cfg().recoveryHours, kMinHours) * kHour;
		Report(F("A worker goes to recover the ore of mine {} ({}).", i + 1, Hours(Cfg().recoveryHours)));
		AfterChange();
		return true;
	}

	bool Company::Abandon(int i)
	{
		if (i < 0 || i > 2) return false;
		auto& m = mines[i];
		if (m.state != MineState::Found && m.state != MineState::Lost) return false;
		m = {};
		Report(F("Mine {} abandoned.", i + 1));
		AfterChange();
		return true;
	}

	void Company::CompleteMining(int i)
	{
		auto& m = mines[i];
		if (m.state == MineState::Recovering) {
			int recovered = m.amount * RandInt(50, 100) / 100;
			oreStock[m.ore] += recovered;
			stats.oreMined += recovered;
			Report(F("Mine {}: ore recovered - {} {} added.", i + 1, recovered, MatName(m.ore, false)));
			int n = m.workers;
			m = {};
			StartRest(n, now_, Job::Recovery);
			return;
		}
		int n = m.workers, lost = 0;
		double p = Cfg().workerDeaths ? std::min(m.gap * Cfg().deathChancePerGap, 1.0) : 0.0;
		if (p > 0.0)
			for (int k = 0; k < n; ++k)
				if (Rand01() < p) ++lost;
		int survivors = n - lost;
		Trade::OnMineDone(lost);
		total = std::max(0, total - lost);
		stats.deaths += lost;
		if (survivors < 1) {
			m.state = MineState::Lost;
			m.workers = 0;
			m.end = 0.0;
			Report(F("Mine {}: all {} miner(s) died. The {} is still at the site - send a worker to recover part of it or abandon the mine.", i + 1, n, MatName(m.ore, false)), true);
			return;
		}
		oreStock[m.ore] += m.amount;
		stats.oreMined += m.amount;
		std::string txt = F("Mine {} is exhausted: +{} {}.", i + 1, m.amount, MatName(m.ore, false));
		if (lost) txt += F(" {} worker(s) died.", lost);
		m = {};
		StartRest(survivors, now_, Job::Mining);
		Report(txt, lost > 0);
	}

	// ---------------- research ----------------

	bool Company::StartResearch(ResearchKind kind, int type)
	{
		auto& job = kind == ResearchKind::Mining ? miningResearch : smeltResearch;
		const char* tree = kind == ResearchKind::Mining ? "Mining" : "Smelting";
		if (job.active) { Notify(F("{} research is already running.", tree)); return false; }
		if (auto why = Research::Locked(*this, kind, type); !why.empty()) { Notify(std::format("{}: {}.", Research::Get(kind, type).name(), why)); return false; }
		if (Free() < 1) { Notify("No free worker is available for research."); return false; }
		auto& b = Research::Get(kind, type);
		int   lvl = Research::Level(*this, kind, type);
		auto& st = b.stage[lvl];
		auto& stock = kind == ResearchKind::Mining ? oreStock : ingotStock;
		for (auto& c : { st.a, st.b })
			if (c.material >= 0 && stock[c.material] < c.amount) {
				Notify(F("The company needs {} {} for this research.", c.amount, MatName(c.material, kind != ResearchKind::Mining)));
				return false;
			}
		int gold = st.gold + Cfg().researcherWage;
		if (!Pay(gold, false)) { Notify(F("This research costs {} gold (company safe, then your purse).", Gold(gold))); return false; }
		for (auto& c : { st.a, st.b })
			if (c.material >= 0) stock[c.material] -= c.amount;
		job.active = true;
		job.type = type;
		job.target = lvl + 1;
		job.end = now_ + std::max(ResearchHours(), kMinHours) * kHour;
		Report(F("{} research started: {} {} ({}).", tree, b.name(), lvl + 1, Hours(ResearchHours())));
		AfterChange();
		return true;
	}

	void Company::CompleteResearch(ResearchKind kind)
	{
		auto& job = kind == ResearchKind::Mining ? miningResearch : smeltResearch;
		auto& b = Research::Get(kind, job.type);
		if (job.target > Research::Level(*this, kind, job.type)) {
			Research::SetLevel(*this, kind, job.type, job.target);
			++stats.researchDone;
		}
		int stage = std::clamp(job.target - 1, 0, b.stages - 1);
		job = {};
		StartRest(1, now_, Job::Research);
		Report(F("Research complete: {} {} - {}.", b.name(), stage + 1, b.stage[stage].effect()), true);
	}

	// ---------------- smelting ----------------

	bool Company::BeginCycle(int s)
	{
		auto& sm = smelters[s];
		int use = OrePerIngot();
		if (oreStock[sm.ore] < use) return false;
		oreStock[sm.ore] -= use;
		sm.cycleOre = use;
		sm.cycleEnd = now_ + SmeltCycleHours() * kHour;
		return true;
	}

	bool Company::StartShift(int s, int ore, bool byManager)
	{
		auto fail = [&](const std::string& t) { if (!byManager) Notify(t); return false; };
		if (s < 0 || s >= SmelterCount()) return fail("This smelter is not built yet (Smelting research: Smelter Slots).");
		auto& sm = smelters[s];
		if (sm.staffed) return fail("This smelter is already working.");
		if (ore < 0 || ore > 6) return false;
		if (Free() < 1) return fail("No free worker available.");
		if (oreStock[ore] < OrePerIngot()) return fail(F("Not enough {} ({} per ingot).", MatName(ore, false), OrePerIngot()));
		int wage = Cfg().smeltShiftWage;
		if (!Pay(wage, byManager)) return fail(F("A smelting shift costs {} gold.", Gold(wage)));
		sm.staffed = true;
		sm.ore = ore;
		sm.lastOre = ore;
		sm.byManager = byManager;
		sm.ingotsThisShift = 0;
		sm.shiftEnd = now_ + Cfg().smeltShiftHours * kHour;
		BeginCycle(s);
		if (byManager) log.push_front({ now_, F("Manager: smelter {} smelts {}.", s + 1, MatName(ore, false)) });
		else Report(F("Smelter {} starts a {} shift on {} ({} ore per ingot, one ingot every {}).", s + 1, Hours(Cfg().smeltShiftHours), MatName(ore, false), OrePerIngot(), Hours(SmeltCycleHours())));
		AfterChange();
		return true;
	}

	void Company::EndShift(int s, const char* why)
	{
		auto& sm = smelters[s];
		if (!sm.staffed) return;
		if (sm.cycleEnd > 0.0) oreStock[sm.ore] += sm.cycleOre;  // interrupted cycle: ore back
		int  made = sm.ingotsThisShift, ore = sm.ore;
		bool renew = sm.autoRenew || (manager.hired && manager.smelting);
		bool mgr = sm.byManager;
		sm.staffed = false;
		sm.cycleEnd = 0.0;
		sm.cycleOre = 0;
		sm.shiftEnd = 0.0;
		StartRest(1, now_, Job::Smelting);
		if (mgr) log.push_front({ now_, F("Smelter {}: {} - {} {}.", s + 1, WhyText(why), made, MatName(ore, true)) });
		else Report(F("Smelter {}: {} - {} {} this shift.", s + 1, WhyText(why), made, MatName(ore, true)));
		if (renew && std::string_view(why) != "stopped") {
			std::string no;
			if (Free() < 1) no = "no free worker";
			else if (oreStock[ore] < OrePerIngot()) no = F("not enough {}", MatName(ore, false));
			else if (!CanPay(Cfg().smeltShiftWage, true)) no = F("the company safe needs {} gold", Gold(Cfg().smeltShiftWage));
			if (no.empty()) StartShift(s, ore, true);  // follow-up shifts pay from the company safe only
			else if (mgr || manager.hired) log.push_front({ now_, F("Smelter {}: no follow-up shift - {}.", s + 1, no) });
			else Report(F("Smelter {}: no follow-up shift - {}.", s + 1, no));
		}
	}

	void Company::SmelterStep(int s)
	{
		auto& sm = smelters[s];
		int n = RandInt(1, 100) <= DoubleChance() ? 2 : 1;
		ingotStock[sm.ore] += n;
		sm.ingotsThisShift += n;
		stats.ingotsSmelted += n;
		sm.cycleEnd = 0.0;
		sm.cycleOre = 0;
		if (now_ + SmeltCycleHours() * kHour > sm.shiftEnd + 1e-6) EndShift(s, "shift over");
		else if (!BeginCycle(s)) EndShift(s, "out of ore");
	}

	bool Company::StopSmelter(int s)
	{
		if (s < 0 || s > 2 || !smelters[s].staffed) return false;
		smelters[s].autoRenew = false;
		EndShift(s, "stopped");
		AfterChange();
		return true;
	}

	void Company::SetAutoRenew(int s, bool on)
	{
		if (s < 0 || s > 2) return;
		smelters[s].autoRenew = on;
		AfterChange();
	}

	// ---------------- delivery ----------------

	bool Company::AddLot(bool ingot, int mat)
	{
		if (delivery.active) { Notify("A delivery is on its way. Wait until the workers are back."); return false; }
		if (mat < 0 || mat > 6) return false;
		if (static_cast<int>(delivery.lots.size()) >= Cfg().maxLots) { Notify(F("A delivery holds {} lots.", Cfg().maxLots)); return false; }
		auto& stock = ingot ? ingotStock : oreStock;
		if (stock[mat] < Cfg().lotSize) { Notify(F("Not enough stock - a lot is {} {}.", Cfg().lotSize, MatName(mat, ingot))); return false; }
		stock[mat] -= Cfg().lotSize;
		delivery.lots.push_back({ ingot, mat });
		AfterChange();
		return true;
	}

	bool Company::RemoveLot(int idx)
	{
		if (delivery.active || idx < 0 || idx >= static_cast<int>(delivery.lots.size())) return false;
		auto l = delivery.lots[idx];
		(l.ingot ? ingotStock : oreStock)[l.material] += Cfg().lotSize;
		delivery.lots.erase(delivery.lots.begin() + idx);
		AfterChange();
		return true;
	}

	bool Company::SendDelivery(bool byManager)
	{
		auto fail = [&](const std::string& t) { if (!byManager) Notify(t); return false; };
		if (delivery.active) return fail("A delivery is already on its way.");
		if (delivery.lots.empty()) return fail("Pack at least one lot first.");
		int need = Cfg().deliveryWorkers;
		if (Free() < need) return fail(F("A delivery needs {} free workers.", need));
		int wage = need * Cfg().deliveryWagePerWorker;
		if (!Pay(wage, byManager)) return fail(F("The delivery workers want {} gold.", Gold(wage)));
		int value = 0;
		for (auto& l : delivery.lots) value += LotValue(l);
		delivery.active = true;
		delivery.value = value;
		delivery.byManager = byManager;
		delivery.packEnd = now_ + Cfg().deliveryPackHours * kHour;
		delivery.returnTime = delivery.packEnd + Cfg().deliveryTravelHours * kHour;
		if (byManager) log.push_front({ now_, F("Manager: delivery of {} lot(s) sent ({} gold).", delivery.lots.size(), Gold(value)) });
		else Report(F("Delivery of {} lot(s) worth {} gold: loading {}, back in {}.", delivery.lots.size(), Gold(value), Hours(Cfg().deliveryPackHours),
			Hours(Cfg().deliveryPackHours + Cfg().deliveryTravelHours)));
		AfterChange();
		return true;
	}

	void Company::DeliveryStep()
	{
		if (delivery.packEnd > 0.0) {  // loading done: the carts leave
			delivery.packEnd = 0.0;
			return;
		}
		Earn(delivery.value);
		++stats.deliveries;
		int value = delivery.value;
		size_t lots = delivery.lots.size();
		delivery = {};
		StartRest(Cfg().deliveryWorkers, now_, Job::Delivery);
		Report(F("The delivery workers are back: {} gold for {} lot(s) are in the company safe.", Gold(value), lots));
	}

	bool Company::Withdraw(bool ingot, int mat, int amount)
	{
		if (mat < 0 || mat > 6 || amount <= 0) return false;
		auto& stock = ingot ? ingotStock : oreStock;
		amount = std::min(amount, stock[mat]);
		if (amount <= 0) { Notify("Not enough in stock."); return false; }
		auto item = RE::TESForm::LookupByID<RE::TESBoundObject>(ingot ? Id::IngotItem[mat] : Id::OreItem[mat]);
		auto chest = Ref(Id::OutputChest);
		if (!item || !chest) return false;
		stock[mat] -= amount;
		chest->AddObjectToContainer(item, nullptr, amount, nullptr);
		Report(F("{} {} put into the output chest.", amount, MatName(mat, ingot)));
		AfterChange();
		return true;
	}

	// ---------------- manager ----------------

	bool Company::HireManager()
	{
		if (manager.hired) return false;
		if (!managerResearched) { Notify("Research the manager first (Mining research: Manager)."); return false; }
		int cost = Cfg().managerHireCost;
		if (!Pay(cost, false)) { Notify(F("The manager wants {} gold.", Gold(cost))); return false; }
		manager.hired = true;
		Report(F("You hired a manager for {} gold. Choose what the manager runs on the Manager page.", Gold(cost)), true);
		AfterChange();
		return true;
	}

	bool Company::BuyCompany()
	{
		if (companyBought) return true;
		int cost = Cfg().purchasePrice;
		if (!Pay(cost, false)) { Notify(F("The mining company costs {} gold.", Gold(cost))); return false; }
		companyBought = true;
		GiveKey();
		if (auto sign = Ref(Id::SaleSign)) sign->Disable();
		Report(F("You bought the Skyrim Mining Company for {} gold. The key is in your inventory - hire your first workers in the headquarters.", Gold(cost)), true);
		AfterChange();
		return true;
	}

	void Company::ManagerTick()
	{
		if (!manager.hired) return;
		for (int pass = 0; pass < 6; ++pass) {
			bool changed = false;
			bool pendingMine = false;
			if (manager.mining) {
				for (int i = 0; i < 3; ++i) {
					if (mines[i].state != MineState::Found) continue;
					int n = std::clamp(manager.miningWorkers, 1, MaxWorkersPerMine());
					if (Free() >= n && CanPay(MiningWage(n), true) && StartMining(i, n, true)) changed = true;
					else pendingMine = true;  // wait for the crew / the money instead of sending more searchers
				}
			}
			if (manager.search && !pendingMine) {
				int ore = std::clamp(manager.searchOre, 0, maxRarity);
				if (Free() >= 1 && CanPay(Cfg().searchCost, true) && StartSearch(ore, true)) changed = true;
			}
			if (manager.smelting) {
				for (int s = 0; s < SmelterCount(); ++s) {
					if (smelters[s].staffed || Free() < 1 || !CanPay(Cfg().smeltShiftWage, true)) continue;
					int ore = manager.smeltOre;
					if (ore < 0) {  // best ore in stock
						int best = -1;
						for (int o = 6; o >= 0 && best < 0; --o)
							if (oreStock[o] >= OrePerIngot()) best = o;
						ore = best;
					}
					if (ore >= 0 && oreStock[ore] >= OrePerIngot() && StartShift(s, ore, true)) changed = true;
				}
			}
			if (manager.selling && !delivery.active && delivery.lots.empty() && Free() >= Cfg().deliveryWorkers &&
				CanPay(Cfg().deliveryWorkers * Cfg().deliveryWagePerWorker, true)) {
				int reserve = Cfg().managerSellReserve, lot = Cfg().lotSize;
				for (int pass2 = 0; pass2 < 2; ++pass2) {  // ingots first, then ore; most valuable first
					bool ingot = pass2 == 0;
					std::array<int, 7> order{ 0, 1, 2, 3, 4, 5, 6 };
					auto& price = ingot ? Cfg().ingotPrice : Cfg().orePrice;
					std::sort(order.begin(), order.end(), [&](int a, int b) { return price[a] > price[b]; });
					for (int m : order) {
						auto& stock = ingot ? ingotStock : oreStock;
						while (static_cast<int>(delivery.lots.size()) < Cfg().maxLots && stock[m] - lot >= reserve) {
							stock[m] -= lot;
							delivery.lots.push_back({ ingot, m });
						}
					}
				}
				if (!delivery.lots.empty() && SendDelivery(true)) changed = true;
			}
			if (!changed) break;
		}
	}

	// ---------------- time ----------------

	double Company::NextDue() const
	{
		double t = 0.0;
		auto take = [&](double v) { if (v > 0.0 && (t == 0.0 || v < t)) t = v; };
		if (!rests.empty()) take(rests.front().end);
		for (auto& m : mines)
			if (m.state == MineState::Searching || m.state == MineState::Mining || m.state == MineState::Recovering) take(m.end);
		if (miningResearch.active) take(miningResearch.end);
		if (smeltResearch.active) take(smeltResearch.end);
		for (auto& s : smelters)
			if (s.staffed) take(s.cycleEnd > 0.0 ? s.cycleEnd : s.shiftEnd);
		if (delivery.active) take(delivery.packEnd > 0.0 ? delivery.packEnd : delivery.returnTime);
		if (medicRoundAt > 0.0) take(medicRoundAt);
		take(Trade::NextDue());
		return t;
	}

	bool Company::ProcessNext(double now)
	{
		double t = NextDue();
		if (t <= 0.0 || t > now) return false;
		now_ = t;
		if (!rests.empty() && rests.front().end <= t) {
			EndRest();
		} else {
			bool done = false;
			for (int i = 0; i < 3 && !done; ++i) {
				auto& m = mines[i];
				if (m.end != t) continue;
				if (m.state == MineState::Searching) { CompleteSearch(i); done = true; }
				else if (m.state == MineState::Mining || m.state == MineState::Recovering) { CompleteMining(i); done = true; }
			}
			if (!done && miningResearch.active && miningResearch.end == t) { CompleteResearch(ResearchKind::Mining); done = true; }
			if (!done && smeltResearch.active && smeltResearch.end == t) { CompleteResearch(ResearchKind::Smelting); done = true; }
			for (int s = 0; s < 3 && !done; ++s) {
				auto& sm = smelters[s];
				if (!sm.staffed) continue;
				if (sm.cycleEnd > 0.0 && sm.cycleEnd == t) { SmelterStep(s); done = true; }
				else if (sm.cycleEnd <= 0.0 && sm.shiftEnd == t) { EndShift(s, "shift over"); done = true; }
			}
			if (!done && delivery.active && (delivery.packEnd > 0.0 ? delivery.packEnd : delivery.returnTime) == t) { DeliveryStep(); done = true; }
			if (!done && medicRoundAt == t) { ++medicRound; medicRoundAt = 0.0; done = true; }
			if (!done && Trade::ProcessDue(t)) done = true;
			if (!done) {  // should not happen: drop the stale deadline so the loop can not hang
				logger::warn("Advance: no handler for due time {:.5f}", t);
				return false;
			}
		}
		ManagerTick();
		return true;
	}

	void Company::Advance()
	{
		std::scoped_lock l(lock);
		double now = Now();
		int    steps = 0;
		while (steps < 5000 && ProcessNext(now)) ++steps;
		now_ = now;
		// medic rounds: the visited patient changes every game hour while there are patients (only a visual, not saved)
		if (medicHired && Injured() + Sick() > 0) { if (medicRoundAt <= 0.0) medicRoundAt = now + kHour; }
		else medicRoundAt = 0.0;
		ManagerTick();
		if (steps) logger::info("Advance: {} event(s) processed", steps);
		AfterChange();
	}
}
