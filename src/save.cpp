// Skyrim Mining Company - SKSE co-save (record 'COMP') and takeover of saves made with the Papyrus version.
#include "company.h"
#include "config.h"
#include "util.h"

namespace SMC
{
	namespace
	{
		constexpr std::uint32_t kVersion = 2;  // 2: health per resting worker, supplies, medic

		struct Writer
		{
			SKSE::SerializationInterface* i;
			template <class T>
			void operator()(const T& v) { i->WriteRecordData(&v, sizeof(T)); }
			void Str(const std::string& s)
			{
				std::uint32_t n = static_cast<std::uint32_t>(s.size());
				i->WriteRecordData(&n, sizeof(n));
				if (n) i->WriteRecordData(s.data(), n);
			}
		};

		struct Reader
		{
			SKSE::SerializationInterface* i;
			bool ok = true;
			template <class T>
			void operator()(T& v)
			{
				if (ok && i->ReadRecordData(&v, sizeof(T)) != sizeof(T)) ok = false;
			}
			void Str(std::string& s)
			{
				std::uint32_t n = 0;
				(*this)(n);
				if (!ok || n > 4096) { ok = false; return; }
				s.resize(n);
				if (n && i->ReadRecordData(s.data(), n) != n) ok = false;
			}
		};

		float G(RE::FormID id)
		{
			auto g = Form<RE::TESGlobal>(id);
			return g ? g->value : 0.0f;
		}
		int Gi(RE::FormID id) { return static_cast<int>(G(id)); }
	}

	void Company::Save(SKSE::SerializationInterface* si)
	{
		std::scoped_lock l(lock);
		if (!si->OpenRecord('COMP', kVersion)) return;
		Writer w{ si };
		w(total); w(slots); w(companyBought);
		std::uint32_t n = static_cast<std::uint32_t>(rests.size());
		w(n);
		for (auto& x : rests) { w(x.end); w(x.health); w(x.contagious); w(x.death); }
		for (auto& m : mines) { w(m.state); w(m.requestedOre); w(m.raritySnap); w(m.amountSnap); w(m.ore); w(m.amount); w(m.workers); w(m.gap); w(m.end); w(m.byManager); }
		for (auto v : oreStock) w(v);
		for (auto v : ingotStock) w(v);
		w(maxRarity); w(rarityChance); w(safety); w(miningTimeLevel); w(maxWorkersLevel); w(amountLevel); w(searchTimeLevel); w(mineSlotsLevel);
		w(researchTimeLevel); w(managerResearched);
		w(smeltSlotLevel); w(smeltTimeLevel); w(smeltEffLevel); w(smeltDoubleLevel);
		for (auto* j : { &miningResearch, &smeltResearch }) { w(j->active); w(j->type); w(j->target); w(j->end); }
		for (auto& s : smelters) { w(s.staffed); w(s.ore); w(s.shiftEnd); w(s.cycleEnd); w(s.cycleOre); w(s.autoRenew); w(s.byManager); w(s.lastOre); w(s.ingotsThisShift); }
		w(delivery.active); w(delivery.packEnd); w(delivery.returnTime); w(delivery.value); w(delivery.byManager);
		n = static_cast<std::uint32_t>(delivery.lots.size());
		w(n);
		for (auto& lot : delivery.lots) { w(lot.ingot); w(lot.material); }
		w(manager.hired); w(manager.search); w(manager.mining); w(manager.smelting); w(manager.selling); w(manager.searchOre); w(manager.miningWorkers); w(manager.smeltOre);
		w(stats.goldEarned); w(stats.goldSpent); w(stats.deaths); w(stats.minesFound); w(stats.oreMined); w(stats.ingotsSmelted); w(stats.deliveries); w(stats.researchDone);
		n = static_cast<std::uint32_t>(log.size());
		w(n);
		for (auto& e : log) { w(e.time); w.Str(e.text); }
		w(meals); w(medicine); w(medicHired); w(stats.injuries); w(stats.sicknesses); w(stats.healthDeaths);
		logger::info("saved: {} workers ({} resting, {} injured, {} sick), stock ore {} / ingots {}", total, rests.size(), Injured(), Sick(),
			std::accumulate(oreStock.begin(), oreStock.end(), 0), std::accumulate(ingotStock.begin(), ingotStock.end(), 0));
	}

	void Company::Load(SKSE::SerializationInterface* si, std::uint32_t version, std::uint32_t)
	{
		std::scoped_lock l(lock);
		if (version < 1 || version > kVersion) { logger::error("load: unknown record version {}", version); return; }
		Revert();
		Reader r{ si };
		r(total); r(slots); r(companyBought);
		std::uint32_t n = 0;
		r(n);
		if (n > 100) r.ok = false;
		for (std::uint32_t k = 0; r.ok && k < n; ++k) {
			Rest x;
			r(x.end);
			if (version >= 2) { r(x.health); r(x.contagious); r(x.death); }
			if (r.ok) rests.push_back(x);
		}
		for (auto& m : mines) { r(m.state); r(m.requestedOre); r(m.raritySnap); r(m.amountSnap); r(m.ore); r(m.amount); r(m.workers); r(m.gap); r(m.end); r(m.byManager); }
		for (auto& v : oreStock) r(v);
		for (auto& v : ingotStock) r(v);
		r(maxRarity); r(rarityChance); r(safety); r(miningTimeLevel); r(maxWorkersLevel); r(amountLevel); r(searchTimeLevel); r(mineSlotsLevel);
		r(researchTimeLevel); r(managerResearched);
		r(smeltSlotLevel); r(smeltTimeLevel); r(smeltEffLevel); r(smeltDoubleLevel);
		for (auto* j : { &miningResearch, &smeltResearch }) { r(j->active); r(j->type); r(j->target); r(j->end); }
		for (auto& s : smelters) { r(s.staffed); r(s.ore); r(s.shiftEnd); r(s.cycleEnd); r(s.cycleOre); r(s.autoRenew); r(s.byManager); r(s.lastOre); r(s.ingotsThisShift); }
		r(delivery.active); r(delivery.packEnd); r(delivery.returnTime); r(delivery.value); r(delivery.byManager);
		n = 0;
		r(n);
		if (n > 6) r.ok = false;
		for (std::uint32_t k = 0; r.ok && k < n; ++k) { Lot lot; r(lot.ingot); r(lot.material); delivery.lots.push_back(lot); }
		r(manager.hired); r(manager.search); r(manager.mining); r(manager.smelting); r(manager.selling); r(manager.searchOre); r(manager.miningWorkers); r(manager.smeltOre);
		r(stats.goldEarned); r(stats.goldSpent); r(stats.deaths); r(stats.minesFound); r(stats.oreMined); r(stats.ingotsSmelted); r(stats.deliveries); r(stats.researchDone);
		n = 0;
		r(n);
		if (n > 40) r.ok = false;
		for (std::uint32_t k = 0; r.ok && k < n; ++k) { LogEntry e; r(e.time); r.Str(e.text); if (r.ok) log.push_back(std::move(e)); }
		if (version >= 2) { r(meals); r(medicine); r(medicHired); r(stats.injuries); r(stats.sicknesses); r(stats.healthDeaths); }
		if (!r.ok) logger::error("load: record damaged - values after the damaged part keep their defaults");
		loadedRecord = true;
		logger::info("loaded: {} workers ({} resting, {} injured, {} sick), {} slots, meals {}, medicine {}, medic {}", total, rests.size(), Injured(), Sick(), slots, meals, medicine, medicHired);
	}

	void Company::Revert()
	{
		std::scoped_lock l(lock);
		total = 0;
		slots = Cfg().startSlots;
		rests.clear();
		meals = medicine = 0;
		medicHired = false;
		mines = {};
		oreStock = {};
		ingotStock = {};
		maxRarity = rarityChance = safety = miningTimeLevel = maxWorkersLevel = amountLevel = searchTimeLevel = mineSlotsLevel = researchTimeLevel = 0;
		managerResearched = false;
		smeltSlotLevel = smeltTimeLevel = smeltEffLevel = smeltDoubleLevel = 0;
		miningResearch = {};
		smeltResearch = {};
		smelters = {};
		delivery = {};
		manager = {};
		manager.smeltOre = -1;
		stats = {};
		log.clear();
		companyBought = false;
		loadedRecord = false;
	}

	// A save made with the Papyrus version has no 'COMP' record: take the values of the old globals once. Running jobs
	// of the old scripts can not be continued (their timers lived in Papyrus) - those workers become free, found mines stay.
	void Company::TakeOverOldSave()
	{
		std::scoped_lock l(lock);
		int oldTotal = Gi(Id::G_WorkerTotal);
		int stockSum = 0;
		for (int i = 0; i < 7; ++i) stockSum += Gi(Id::G_OreStock[i]) + Gi(Id::G_IngotStock[i]);
		if (oldTotal <= 0 && stockSum <= 0 && Gi(Id::G_MaxRarity) <= 0) {
			slots = std::clamp(Gi(Id::G_WorkerMax) > 0 ? Gi(Id::G_WorkerMax) : Cfg().startSlots, 1, 20);
			logger::info("takeover: nothing to take over from the old version (new company)");
			return;
		}
		total = std::clamp(oldTotal, 0, 20);
		slots = std::clamp(std::max(Gi(Id::G_WorkerMax), total), 1, 20);
		for (int i = 0; i < 7; ++i) {
			oreStock[i] = std::max(0, Gi(Id::G_OreStock[i]));
			ingotStock[i] = std::max(0, Gi(Id::G_IngotStock[i]));
		}
		maxRarity = std::clamp(Gi(Id::G_MaxRarity), 0, 6);
		rarityChance = std::clamp(Gi(Id::G_RarityChance), 0, 6);
		safety = std::clamp(Gi(Id::G_Safety), 0, 6);
		int mt = Gi(Id::G_MaxMiningTime);
		miningTimeLevel = mt <= 12 ? 2 : mt <= 16 ? 1 : 0;
		maxWorkersLevel = std::clamp(Gi(Id::G_MaxWorkers) - 1, 0, 2);
		amountLevel = std::clamp(Gi(Id::G_MaxOreLevel), 0, 3);
		int st = Gi(Id::G_SearchTime);
		searchTimeLevel = st <= 4 ? 2 : st <= 8 ? 1 : 0;
		mineSlotsLevel = std::clamp(Gi(Id::G_MineSlots) - 1, 0, 2);
		researchTimeLevel = Gi(Id::G_ResearchTime) > 0 && Gi(Id::G_ResearchTime) <= 12 ? 1 : 0;
		managerResearched = Gi(Id::G_ManagerResearched) == 1;
		smeltSlotLevel = std::clamp(Gi(Id::G_SmeltSlotLevel), 0, 2);
		smeltTimeLevel = std::clamp(Gi(Id::G_SmeltTimeLevel), 0, 3);
		smeltEffLevel = std::clamp(Gi(Id::G_SmeltOreUseLevel), 0, 5);
		smeltDoubleLevel = std::clamp(Gi(Id::G_SmeltDouble), 0, 3);
		manager.hired = Gi(Id::G_ManagerHired) == 1;
		stats.deaths = Gi(Id::G_WorkerDeaths);
		double now = Now();
		for (int i = 0; i < 20; ++i) {
			float end = G(Id::G_RestEnd0 + i);
			if (end > 0.0f && static_cast<int>(rests.size()) < total) rests.push_back({ std::max<double>(end, now) });
		}
		std::ranges::sort(rests, {}, &Rest::end);
		for (int i = 0; i < 3; ++i) {
			int active = Gi(Id::G_MineIsActive[i]), assign = Gi(Id::G_MineIsAssignable[i]);
			int ore = std::clamp(Gi(Id::G_MineOreType[i]), 0, 6), amount = std::max(0, Gi(Id::G_MineAmount[i]));
			auto& m = mines[i];
			if (active == 1 && amount > 0) {
				m.state = assign == 2 ? MineState::Lost : MineState::Found;  // a running job becomes a found mine again
				m.ore = ore;
				m.amount = amount;
			}
		}
		companyBought = true;
		log.push_front({ now, "Company records taken over from the old version. Jobs that were running were called off; those workers are free again." });
		logger::info("takeover: {} workers, {} slots, stock {} units, rarity {}", total, slots, stockSum, maxRarity);
	}
}
