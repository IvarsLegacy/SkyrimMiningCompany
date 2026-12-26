#include "config.h"
#include "util.h"

namespace SMC
{
	namespace
	{
		const char* kMain = "Data/SKSE/Plugins/SkyrimMiningCompany.ini";
		const char* kUser = "Data/SKSE/Plugins/SkyrimMiningCompany_User.ini";  // written by the MCM, overrides kMain

		std::string Trim(std::string s)
		{
			auto ws = [](unsigned char c) { return std::isspace(c) != 0; };
			while (!s.empty() && ws(s.back())) s.pop_back();
			size_t i = 0;
			while (i < s.size() && ws(s[i])) ++i;
			return s.substr(i);
		}

		std::string Lower(std::string s)
		{
			for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			return s;
		}

		using KV = std::map<std::string, std::string>;

		KV ReadIni(const char* path)
		{
			KV kv;
			std::ifstream f(path);
			std::string line, section;
			while (f && std::getline(f, line)) {
				auto c = line.find_first_of(";#");
				if (c != std::string::npos) line.resize(c);
				line = Trim(line);
				if (line.empty()) continue;
				if (line.front() == '[' && line.back() == ']') { section = Lower(Trim(line.substr(1, line.size() - 2))); continue; }
				auto eq = line.find('=');
				if (eq == std::string::npos) continue;
				kv[section + "." + Lower(Trim(line.substr(0, eq)))] = Trim(line.substr(eq + 1));
			}
			return kv;
		}

		KV g_user;  // values the MCM changed ("section.key" -> value)

		void WriteUser()
		{
			if (g_user.empty()) {
				std::error_code ec;
				std::filesystem::remove(kUser, ec);
				return;
			}
			std::map<std::string, std::vector<std::pair<std::string, std::string>>> bySection;
			for (auto& [k, v] : g_user) {
				auto dot = k.find('.');
				bySection[k.substr(0, dot)].emplace_back(k.substr(dot + 1), v);
			}
			std::ofstream f(kUser, std::ios::trunc);
			f << "; Skyrim Mining Company - values changed in the MCM. They override SkyrimMiningCompany.ini.\n"
			     "; Delete this file (or use \"Reset all values\" in the MCM) to go back to SkyrimMiningCompany.ini.\n";
			for (auto& [sec, items] : bySection) {
				f << "\n[" << sec << "]\n";
				for (auto& [k, v] : items) f << k << " = " << v << "\n";
			}
		}

		void Apply(Config& c, const KV& kv)
		{
			auto getD = [&](const char* k, double& v) { if (auto it = kv.find(k); it != kv.end()) v = std::atof(it->second.c_str()); };
			auto getI = [&](const char* k, int& v) { if (auto it = kv.find(k); it != kv.end()) v = std::atoi(it->second.c_str()); };
			auto getB = [&](const char* k, bool& v) { if (auto it = kv.find(k); it != kv.end()) v = std::atoi(it->second.c_str()) != 0 || Lower(it->second) == "true"; };

			getD("workers.resthours", c.restHours);
			getI("workers.hirebasecost", c.hireBaseCost);
			getI("workers.hirecoststep", c.hireCostStep);
			getI("workers.startslots", c.startSlots);
			for (int i = 6; i <= 20; ++i) {
				auto k = std::format("workers.slotcost{}", i);
				getI(k.c_str(), c.slotCost[i]);
			}
			getI("search.cost", c.searchCost);
			getI("search.minamount", c.searchMinAmount);
			getI("mining.basewage", c.miningBaseWage);
			getI("mining.hazardpergap", c.miningHazardPerGap);
			getD("mining.deathchancepergap", c.deathChancePerGap);
			getB("mining.workerdeaths", c.workerDeaths);
			getD("mining.recoveryhours", c.recoveryHours);
			getI("mining.recoverycost", c.recoveryCost);
			getD("mining.basehours", c.baseMiningHours);
			getI("research.wage", c.researcherWage);
			getD("smelting.shifthours", c.smeltShiftHours);
			getI("smelting.shiftwage", c.smeltShiftWage);
			getI("delivery.workers", c.deliveryWorkers);
			getI("delivery.wageperworker", c.deliveryWagePerWorker);
			getD("delivery.packhours", c.deliveryPackHours);
			getD("delivery.travelhours", c.deliveryTravelHours);
			getI("delivery.lotsize", c.lotSize);
			getI("delivery.maxlots", c.maxLots);
			for (int i = 0; i < 7; ++i) {
				auto ko = std::format("prices.ore_{}", Config::kMatKey[i]);
				auto ki = std::format("prices.ingot_{}", Config::kMatKey[i]);
				getI(ko.c_str(), c.orePrice[i]);
				getI(ki.c_str(), c.ingotPrice[i]);
			}
			getI("company.purchaseprice", c.purchasePrice);
			getI("company.managerhirecost", c.managerHireCost);
			getI("company.managersellreserve", c.managerSellReserve);
			getB("health.enabled", c.healthSystem);
			getI("health.mealordercost", c.mealOrderCost);
			getI("health.mealordersize", c.mealOrderSize);
			getI("health.medicineordercost", c.medicineOrderCost);
			getI("health.medicineordersize", c.medicineOrderSize);
			getI("health.mediccost", c.medicCost);
			getD("health.mealresthours", c.mealRestHours);
			getD("health.sickchance", c.sickChance);
			getD("health.sickchancemeal", c.sickChanceMeal);
			getD("health.injurychancemining", c.injuryChanceMining);
			getD("health.injurychanceother", c.injuryChanceOther);
			getD("health.injuredresthours", c.injuredRestHours);
			getD("health.injuredmedicresthours", c.injuredMedicRestHours);
			getD("health.sickresthours", c.sickRestHours);
			getD("health.sicktreatedresthours", c.sickTreatedRestHours);
			getD("health.injurydeathchance", c.injuryDeathChance);
			getD("health.sickdeathchance", c.sickDeathChance);
			getD("health.contagionchance", c.contagionChance);
			for (int i = 0; i < 5; ++i) {
				getI(std::format("shops.price{}", i + 1).c_str(), c.shopPrice[i]);
				getI(std::format("shops.stage{}at", i + 1).c_str(), c.shopStageAt[i]);
				getI(std::format("shops.stage{}perday", i + 1).c_str(), c.shopPerDay[i]);
				getI(std::format("shops.stage{}wage", i + 1).c_str(), c.shopWage[i]);
			}
			getI("shops.ebonyformasterpiece", c.shopEbonyForMasterpiece);
			getD("shops.markupbase", c.shopMarkupBase);
			getD("shops.markupstep", c.shopMarkupStep);
			getD("shops.cyclehours", c.shopCycleHours);
			getB("ui.messageboxes", c.messageBoxes);
			getI("ui.host", c.uiHost);
		}

		void Clamp(Config& c)
		{
			c.maxLots = std::clamp(c.maxLots, 1, 6);
			c.uiHost = std::clamp(c.uiHost, 0, 1);
			c.lotSize = std::max(c.lotSize, 1);
			c.shopStageAt[0] = 0;
			for (int i = 1; i < 5; ++i) c.shopStageAt[i] = std::max(c.shopStageAt[i], c.shopStageAt[i - 1] + 1);
			for (auto& v : c.shopPerDay) v = std::max(v, 1);
			c.shopCycleHours = std::clamp(c.shopCycleHours, 0.5, 24.0);
			c.shopEbonyForMasterpiece = std::max(c.shopEbonyForMasterpiece, 1);
			c.deliveryWorkers = std::clamp(c.deliveryWorkers, 1, 2);
			c.restHours = std::max(c.restHours, 0.0);
			c.deathChancePerGap = std::clamp(c.deathChancePerGap, 0.0, 1.0);
			c.mealOrderSize = std::max(c.mealOrderSize, 1);
			c.medicineOrderSize = std::max(c.medicineOrderSize, 1);
			for (double* d : { &c.sickChance, &c.sickChanceMeal, &c.injuryChanceMining, &c.injuryChanceOther, &c.injuryDeathChance, &c.sickDeathChance, &c.contagionChance })
				*d = std::clamp(*d, 0.0, 1.0);
			for (double* d : { &c.mealRestHours, &c.injuredRestHours, &c.injuredMedicRestHours, &c.sickRestHours, &c.sickTreatedRestHours })
				*d = std::max(*d, 0.0);
		}
	}

	void Config::Load()
	{
		static const int kSlotCost[21] = { 0, 0, 0, 0, 0, 0, 5000, 8000, 15000, 20000, 25000, 30000, 35000, 40000, 45000, 50000, 60000, 70000, 80000, 90000, 100000 };
		for (int i = 0; i <= 20; ++i) slotCost[i] = kSlotCost[i];

		if (!std::filesystem::exists(kMain)) logger::info("config: no SkyrimMiningCompany.ini - using built-in values");
		auto kv = ReadIni(kMain);
		Apply(*this, kv);
		Clamp(*this);
		for (auto& st : Settings()) st.def = Value(st);
		g_user = ReadIni(kUser);
		// only keys the MCM knows stay in the user file
		std::erase_if(g_user, [&](const auto& e) {
			return std::ranges::none_of(Settings(), [&](const Setting& s) { return e.first == s.key; });
		});
		Apply(*this, g_user);
		Clamp(*this);
		logger::info("config: SkyrimMiningCompany.ini loaded ({} values, {} changed in the MCM)", kv.size(), g_user.size());
	}

	std::vector<Config::Setting>& Config::Settings()
	{
		// pages: 0 general, 1 costs and times, 2 prices, 3 health. Lot size, lots per delivery, delivery workers and start slots
		// stay ini-only: changing them while a delivery is packed would break the refund.
		static std::vector<Setting> v = [this] {
			std::vector<Setting> s;
			auto I = [&](const char* key, int page, const char* label, const char* help, int* p, double mn, double mx, double st, const char* fmt) {
				s.push_back({ key, page, label, help, 'i', p, 1.0, mn, mx, st, fmt, 0.0 });
			};
			auto D = [&](const char* key, int page, const char* label, const char* help, double* p, double scale, double mn, double mx, double st, const char* fmt) {
				s.push_back({ key, page, label, help, 'd', p, scale, mn, mx, st, fmt, 0.0 });
			};
			auto B = [&](const char* key, int page, const char* label, const char* help, bool* p) {
				s.push_back({ key, page, label, help, 'b', p, 1.0, 0, 1, 1, "", 0.0 });
			};
			B("mining.workerdeaths", 0, "Workers can die",
				"Off: no worker ever dies - not in the mines, not from injuries or sickness. The hazard wage for missing safety research stays.", &workerDeaths);
			B("health.enabled", 0, "Injuries and sickness",
				"On: workers can come back injured or sick and need meals, medicine and a medic. Off: everybody comes back healthy.", &healthSystem);
			B("ui.messageboxes", 0, "Important events as message boxes",
				"On: finished jobs and accidents show a message box instead of a notification.", &messageBoxes);

			I("workers.hirebasecost", 1, "Hiring: first worker", "Gold for the first worker.", &hireBaseCost, 0, 5000, 50, "{0} gold");
			I("workers.hirecoststep", 1, "Hiring: more per worker", "Every further worker costs this much more.", &hireCostStep, 0, 2000, 25, "{0} gold");
			D("workers.resthours", 1, "Rest after a job", "Hours a worker rests after every job.", &restHours, 1.0, 0, 48, 1, "{0} h");
			I("search.cost", 1, "Mine search", "Gold for one mine search.", &searchCost, 0, 5000, 50, "{0} gold");
			D("mining.basehours", 1, "Mining time (one worker)", "Research shortens it by 4 h per stage, more workers divide it.", &baseMiningHours, 1.0, 9, 72, 1, "{0} h");
			I("mining.basewage", 1, "Miner wage", "Gold per miner and job.", &miningBaseWage, 0, 2000, 25, "{0} gold");
			I("mining.hazardpergap", 1, "Hazard wage", "Extra gold per miner for every missing safety research stage.", &miningHazardPerGap, 0, 500, 10, "{0} gold");
			D("mining.deathchancepergap", 1, "Death chance", "Chance per miner and missing safety stage that a miner dies.", &deathChancePerGap, 100.0, 0, 20, 0.5, "{1} %");
			D("mining.recoveryhours", 1, "Ore recovery time", "Hours to recover the ore of a mine where every miner died.", &recoveryHours, 1.0, 1, 48, 1, "{0} h");
			I("mining.recoverycost", 1, "Ore recovery cost", "Gold for an ore recovery.", &recoveryCost, 0, 5000, 50, "{0} gold");
			I("research.wage", 1, "Researcher wage", "Added to every research price.", &researcherWage, 0, 5000, 50, "{0} gold");
			D("smelting.shifthours", 1, "Smelting shift", "Hours of one smelting shift.", &smeltShiftHours, 1.0, 1, 48, 1, "{0} h");
			I("smelting.shiftwage", 1, "Smelter wage", "Gold per smelting shift.", &smeltShiftWage, 0, 5000, 50, "{0} gold");
			I("delivery.wageperworker", 1, "Delivery wage", "Gold per delivery worker.", &deliveryWagePerWorker, 0, 2000, 25, "{0} gold");
			D("delivery.packhours", 1, "Loading time", "Hours the delivery workers load at the packing table.", &deliveryPackHours, 1.0, 0, 12, 0.5, "{1} h");
			D("delivery.travelhours", 1, "Delivery travel time", "Hours until the gold arrives after loading.", &deliveryTravelHours, 1.0, 1, 72, 1, "{0} h");
			I("company.purchaseprice", 1, "Company price", "Gold to buy the company at the sign.", &purchasePrice, 0, 200000, 1000, "{0} gold");
			I("company.managerhirecost", 1, "Manager price", "Gold to hire the manager.", &managerHireCost, 0, 1000000, 10000, "{0} gold");
			I("company.managersellreserve", 1, "Manager keeps", "The manager never sells below this much of each material.", &managerSellReserve, 0, 1000, 25, "{0}");

			I("health.mealordercost", 3, "Meals: order price", "Gold for one meal order.", &mealOrderCost, 0, 50000, 250, "{0} gold");
			I("health.mealordersize", 3, "Meals per order", "Meals in one order.", &mealOrderSize, 1, 50, 1, "{0}");
			I("health.medicineordercost", 3, "Medicine: order price", "Gold for one medicine order.", &medicineOrderCost, 0, 50000, 250, "{0} gold");
			I("health.medicineordersize", 3, "Medicine per order", "Doses in one order.", &medicineOrderSize, 1, 50, 1, "{0}");
			I("health.mediccost", 3, "Medic price", "One-time gold to hire the company medic.", &medicCost, 0, 200000, 1000, "{0} gold");
			D("health.mealresthours", 3, "Rest with a meal", "Rest of a healthy worker who got a meal.", &mealRestHours, 1.0, 0, 24, 1, "{0} h");
			D("health.sickchance", 3, "Sickness chance", "Chance that a worker comes back sick (no meal).", &sickChance, 100.0, 0, 100, 1, "{0} %");
			D("health.sickchancemeal", 3, "Sickness chance with a meal", "Chance that a worker who got a meal comes back sick.", &sickChanceMeal, 100.0, 0, 100, 1, "{0} %");
			D("health.injurychancemining", 3, "Injury chance: mines", "Chance that a miner comes back injured.", &injuryChanceMining, 100.0, 0, 100, 1, "{0} %");
			D("health.injurychanceother", 3, "Injury chance: other jobs", "Search, smelting, delivery and research.", &injuryChanceOther, 100.0, 0, 100, 1, "{0} %");
			D("health.injuredresthours", 3, "Rest when injured", "Rest of an injured worker.", &injuredRestHours, 1.0, 0, 72, 1, "{0} h");
			D("health.injuredmedicresthours", 3, "Rest when injured, with medic", "With meal, medicine and the medic.", &injuredMedicRestHours, 1.0, 0, 72, 1, "{0} h");
			D("health.sickresthours", 3, "Rest when sick", "Rest of a sick worker without full care.", &sickRestHours, 1.0, 0, 72, 1, "{0} h");
			D("health.sicktreatedresthours", 3, "Rest when sick, full care", "With meal, medicine and the medic.", &sickTreatedRestHours, 1.0, 0, 72, 1, "{0} h");
			D("health.injurydeathchance", 3, "Death from untreated injury", "A meal halves it, medicine quarters it, both together make it 0.", &injuryDeathChance, 100.0, 0, 100, 1, "{0} %");
			D("health.sickdeathchance", 3, "Death from untreated sickness", "A meal halves it, medicine thirds it, both: a sixth, with the medic: 0.", &sickDeathChance, 100.0, 0, 100, 1, "{0} %");
			D("health.contagionchance", 3, "Contagion", "Chance that a sick worker without the medic infects one other worker.", &contagionChance, 100.0, 0, 100, 1, "{0} %");

			static const char* kOre[7] = { "Iron ore", "Corundum ore", "Quicksilver ore", "Moonstone ore", "Orichalcum ore", "Malachite ore", "Ebony ore" };
			static const char* kIngot[7] = { "Iron ingots", "Corundum ingots", "Quicksilver ingots", "Moonstone ingots", "Orichalcum ingots", "Malachite ingots", "Ebony ingots" };
			static std::array<std::string, 7> keyO, keyI;
			for (int i = 0; i < 7; ++i) {
				keyO[i] = std::format("prices.ore_{}", kMatKey[i]);
				I(keyO[i].c_str(), 2, kOre[i], "Gold for one lot of ore.", &orePrice[i], 0, 100000, 100, "{0} gold");
			}
			for (int i = 0; i < 7; ++i) {
				keyI[i] = std::format("prices.ingot_{}", kMatKey[i]);
				I(keyI[i].c_str(), 2, kIngot[i], "Gold for one lot of ingots.", &ingotPrice[i], 0, 200000, 100, "{0} gold");
			}
			return s;
		}();
		return v;
	}

	double Config::Value(const Setting& s) const
	{
		switch (s.kind) {
		case 'i': case 'm': return *static_cast<int*>(s.ptr) * s.scale;
		case 'd': return *static_cast<double*>(s.ptr) * s.scale;
		default:  return *static_cast<bool*>(s.ptr) ? 1.0 : 0.0;
		}
	}

	void Config::Set(Setting& s, double shown)
	{
		shown = std::clamp(shown, s.min, s.max);
		std::string text;
		switch (s.kind) {
		case 'i': case 'm': { int v = static_cast<int>(std::lround(shown / s.scale)); *static_cast<int*>(s.ptr) = v; text = std::to_string(v); break; }
		case 'd': { double v = shown / s.scale; *static_cast<double*>(s.ptr) = v; text = std::format("{}", v); break; }
		default:  { bool v = shown >= 0.5; *static_cast<bool*>(s.ptr) = v; text = v ? "1" : "0"; break; }
		}
		Clamp(*this);
		if (std::abs(Value(s) - s.def) < 1e-9) g_user.erase(s.key);
		else g_user[s.key] = text;
		WriteUser();
		logger::info("config: MCM set {} = {}", s.key, text);
	}

	void Config::ResetUser()
	{
		for (auto& s : Settings()) {
			switch (s.kind) {
			case 'i': case 'm': *static_cast<int*>(s.ptr) = static_cast<int>(std::lround(s.def / s.scale)); break;
			case 'd': *static_cast<double*>(s.ptr) = s.def / s.scale; break;
			default:  *static_cast<bool*>(s.ptr) = s.def >= 0.5; break;
			}
		}
		g_user.clear();
		WriteUser();
		logger::info("config: MCM values reset to SkyrimMiningCompany.ini");
	}
}
