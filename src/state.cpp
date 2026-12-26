// Skyrim Mining Company - company state as JSON for the company view (Prisma UI / Magelight UI).
#include "company.h"
#include "config.h"
#include "research.h"
#include "trade.h"
#include "ui.h"
#include "util.h"

namespace SMC::UI
{
	namespace
	{
		struct J
		{
			std::string s;
			bool        first = true;
			void sep() { if (!first) s += ','; first = false; }
			J& key(std::string_view k) { sep(); s += '"'; s += k; s += "\":"; return *this; }
			J& num(std::string_view k, double v) { key(k); s += std::format("{}", v); return *this; }
			J& num(std::string_view k, std::int64_t v) { key(k); s += std::to_string(v); return *this; }
			J& num(std::string_view k, int v) { return num(k, static_cast<std::int64_t>(v)); }
			J& b(std::string_view k, bool v) { key(k); s += v ? "true" : "false"; return *this; }
			J& str(std::string_view k, std::string_view v) { key(k); s += '"'; s += Esc(v); s += '"'; return *this; }
			J& raw(std::string_view k, const std::string& v) { key(k); s += v; return *this; }
			std::string obj() const { return "{" + s + "}"; }
		};

		std::string Arr(const std::vector<std::string>& v)
		{
			std::string o = "[";
			for (size_t i = 0; i < v.size(); ++i) { if (i) o += ','; o += v[i]; }
			return o + "]";
		}

		// hours left until t (game days)
		double Left(double t, double now) { return t > 0.0 ? std::max(0.0, (t - now) * 24.0) : 0.0; }

		const char* StateName(MineState s)
		{
			switch (s) {
			case MineState::Empty: return "empty";
			case MineState::Searching: return "searching";
			case MineState::Found: return "found";
			case MineState::Mining: return "mining";
			case MineState::Lost: return "lost";
			default: return "recovering";
			}
		}
	}

	std::string StateJson()
	{
		auto& c = Company::Get();
		std::scoped_lock l(c.lock);
		auto& cfg = Cfg();
		double now = Now();
		J root;
		int safe = Company::SafeGold(), purse = Company::PlayerGold();
		root.num("safe", safe).num("purse", purse).b("bought", c.companyBought).num("price", cfg.purchasePrice);

		{
			std::vector<std::string> ores;
			for (int o = 0; o < 7; ++o) ores.push_back("\"" + std::string(OreName(o)) + "\"");
			root.raw("ores", Arr(ores));
		}

		// workers
		J w;
		w.num("total", c.total).num("slots", c.slots).num("free", c.Free()).num("resting", c.Resting()).num("searching", c.Searching())
			.num("mining", c.Mining()).num("smelting", c.Smelting()).num("research", c.Researching()).num("delivery", c.DeliveryWorkers())
			.num("hireCost", c.HireCost()).num("slotCost", c.NextSlotCost()).num("restHours", cfg.restHours);
		{
			std::vector<std::string> rest;
			std::vector<std::string> hl;
			for (auto& r : c.rests) {
				rest.push_back(std::format("{:.2f}", Left(r.end, now)));
				hl.push_back(std::to_string(static_cast<int>(r.health)));
			}
			w.raw("restLeft", Arr(rest)).raw("restHealth", Arr(hl)).num("injured", c.Injured()).num("sick", c.Sick());
		}
		root.raw("workers", w.obj());

		// health and supplies
		J h;
		h.b("on", cfg.healthSystem).b("deaths", cfg.workerDeaths).num("meals", c.meals).num("medicine", c.medicine).b("medic", c.medicHired)
			.num("mealCost", cfg.mealOrderCost).num("mealSize", cfg.mealOrderSize).num("medCost", cfg.medicineOrderCost).num("medSize", cfg.medicineOrderSize)
			.num("medicCost", cfg.medicCost).num("restHours", cfg.restHours).num("mealRest", cfg.mealRestHours)
			.num("sick", cfg.sickChance * 100.0).num("sickMeal", cfg.sickChanceMeal * 100.0).num("injMine", cfg.injuryChanceMining * 100.0).num("injOther", cfg.injuryChanceOther * 100.0)
			.num("contagion", cfg.contagionChance * 100.0);
		root.raw("health", h.obj());

		// mines
		{
			std::vector<std::string> mines;
			for (int i = 0; i < 3; ++i) {
				auto& m = c.mines[i];
				J j;
				j.str("state", i >= c.MineSlots() ? "locked" : StateName(m.state)).num("ore", m.state == MineState::Searching ? m.requestedOre : m.ore)
					.num("amount", m.amount).num("workers", m.workers).num("left", Left(m.end, now)).b("manager", m.byManager);
				mines.push_back(j.obj());
			}
			root.raw("mines", Arr(mines));
		}
		J mi;
		mi.num("maxRarity", c.maxRarity).num("rarityChance", c.rarityChance).num("safety", c.safety).num("gap", c.SafetyGap())
			.num("death", c.DeathChance() * 100.0).num("maxWorkers", c.MaxWorkersPerMine()).num("maxAmount", c.MaxAmount())
			.num("miningHours", c.MiningHours()).num("searchHours", c.SearchHours()).num("searchCost", cfg.searchCost)
			.num("wage1", c.MiningWage(1)).num("recoveryCost", cfg.recoveryCost).num("recoveryHours", cfg.recoveryHours)
			.num("slots", c.MineSlots());
		root.raw("mining", mi.obj());

		// research
		{
			auto tree = [&](ResearchKind k, const ResearchJob& job) {
				std::vector<std::string> br;
				auto& stock = k == ResearchKind::Mining ? c.oreStock : c.ingotStock;
				for (int t = 0; t < Research::BranchCount(k); ++t) {
					auto& b = Research::Get(k, t);
					int lvl = Research::Level(c, k, t);
					J j;
					j.str("name", b.name()).str("text", b.text()).num("level", lvl).num("stages", b.stages).str("locked", Research::Locked(c, k, t));
					if (lvl < b.stages) {
						auto& st = b.stage[lvl];
						std::vector<std::string> cost;
						bool enough = true;
						for (auto& cc : { st.a, st.b })
							if (cc.material >= 0) {
								cost.push_back(std::format("{{\"mat\":{},\"n\":{},\"have\":{}}}", cc.material, cc.amount, stock[cc.material]));
								enough = enough && stock[cc.material] >= cc.amount;
							}
						j.raw("cost", Arr(cost)).num("gold", st.gold + cfg.researcherWage).str("effect", st.effect()).b("enough", enough);
					}
					br.push_back(j.obj());
				}
				J r;
				r.raw("branches", Arr(br)).b("active", job.active).num("type", job.type).num("target", job.target).num("left", Left(job.end, now))
					.num("hours", c.ResearchHours());
				return r.obj();
			};
			root.raw("researchMining", tree(ResearchKind::Mining, c.miningResearch));
			root.raw("researchSmelting", tree(ResearchKind::Smelting, c.smeltResearch));
			root.num("researchDone", c.CompletedResearch()).num("researchAll", Company::kAllResearch);
		}

		// smelters
		{
			std::vector<std::string> sm;
			for (int s = 0; s < 3; ++s) {
				auto& x = c.smelters[s];
				J j;
				j.b("built", s < c.SmelterCount()).b("staffed", x.staffed).num("ore", x.staffed ? x.ore : x.lastOre).num("shiftLeft", Left(x.shiftEnd, now))
					.num("cycleLeft", Left(x.cycleEnd, now)).b("renew", x.autoRenew).num("made", x.ingotsThisShift).b("manager", x.byManager);
				sm.push_back(j.obj());
			}
			root.raw("smelters", Arr(sm));
			J si;
			si.num("orePerIngot", c.OrePerIngot()).num("cycleHours", c.SmeltCycleHours()).num("double", c.DoubleChance())
				.num("shiftHours", cfg.smeltShiftHours).num("wage", cfg.smeltShiftWage);
			root.raw("smelting", si.obj());
		}

		// stock and delivery
		{
			std::vector<std::string> ore, ing, po, pi;
			for (int o = 0; o < 7; ++o) {
				ore.push_back(std::to_string(c.oreStock[o]));
				ing.push_back(std::to_string(c.ingotStock[o]));
				po.push_back(std::to_string(cfg.orePrice[o]));
				pi.push_back(std::to_string(cfg.ingotPrice[o]));
			}
			root.raw("oreStock", Arr(ore)).raw("ingotStock", Arr(ing)).raw("orePrice", Arr(po)).raw("ingotPrice", Arr(pi));
			std::vector<std::string> lots;
			int value = 0;
			for (auto& lt : c.delivery.lots) {
				lots.push_back(std::format("{{\"ingot\":{},\"mat\":{},\"value\":{}}}", lt.ingot ? "true" : "false", lt.material, c.LotValue(lt)));
				value += c.LotValue(lt);
			}
			J d;
			d.b("active", c.delivery.active).b("loading", c.delivery.active && c.delivery.packEnd > 0.0).raw("lots", Arr(lots))
				.num("value", c.delivery.active ? c.delivery.value : value).num("left", Left(c.delivery.returnTime, now))
				.num("maxLots", cfg.maxLots).num("lotSize", cfg.lotSize).num("workers", cfg.deliveryWorkers)
				.num("wage", cfg.deliveryWorkers * cfg.deliveryWagePerWorker).num("hours", cfg.deliveryPackHours + cfg.deliveryTravelHours);
			root.raw("delivery", d.obj());
		}

		// manager
		{
			auto& m = c.manager;
			J j;
			j.b("researched", c.managerResearched).b("hired", m.hired).num("cost", cfg.managerHireCost).b("search", m.search).b("mining", m.mining)
				.b("smelting", m.smelting).b("selling", m.selling).num("searchOre", m.searchOre).num("workers", m.miningWorkers)
				.num("smeltOre", m.smeltOre).num("reserve", cfg.managerSellReserve);
			root.raw("manager", j.obj());
		}

		// statistics and journal
		{
			auto& s = c.stats;
			J j;
			j.num("earned", s.goldEarned).num("spent", s.goldSpent).num("deaths", s.deaths).num("mines", s.minesFound).num("ore", s.oreMined)
				.num("ingots", s.ingotsSmelted).num("deliveries", s.deliveries).num("research", s.researchDone)
				.num("injuries", s.injuries).num("sicknesses", s.sicknesses).num("healthDeaths", s.healthDeaths);
			root.raw("stats", j.obj());
			std::vector<std::string> log;
			for (auto& e : c.log) {
				double ago = std::max(0.0, (now - e.time) * 24.0);
				log.push_back(std::format("{{\"ago\":{:.1f},\"text\":\"{}\"}}", ago, Esc(e.text)));
			}
			root.raw("log", Arr(log));
		}

		// add-on: shops and achievements
		{
			auto& ts = Trade::Get();
			J t;
			t.b("on", Trade::Enabled());
			std::vector<std::string> shops;
			for (int s = 0; s < Trade::kShops; ++s) {
				auto& sh = ts.shops[s];
				auto& in = Trade::Info(s);
				int   st = Trade::Stage(sh);
				std::vector<std::string> prices;
				for (int m = 0; m < 7; ++m) prices.push_back(std::to_string(Trade::GoodPrice(sh, m)));
				J j;
				j.str("name", in.name).str("city", in.city).str("goods", in.goods).str("good", in.good).num("ingots", in.ingots)
					.num("price", Trade::Price(s)).b("owned", sh.owned).num("material", sh.material).b("supply", sh.supply)
					.num("stage", st).num("sold", sh.sold).num("next", Trade::NextStageAt(sh)).num("stageFrom", cfg.shopStageAt[st - 1])
					.num("maxMat", Trade::MaxMaterial(st)).num("perDay", Trade::PerDay(sh)).num("wage", Trade::Wage(sh))
					.num("ebony", sh.soldEbony).num("ebonyNeed", cfg.shopEbonyForMasterpiece).b("masterpiece", sh.masterpiece)
					.num("problem", static_cast<int>(sh.problem)).num("earned", sh.earned).num("lastMade", sh.lastMade)
					.num("nextRun", Left(sh.nextRun, now)).raw("prices", Arr(prices))
					.str("master", s == 4 ? std::string(Trade::MasterpieceName(4)) + " and " + Trade::MasterpieceName(5) : std::string(Trade::MasterpieceName(s)));
				shops.push_back(j.obj());
			}
			t.raw("shops", Arr(shops)).num("goodsSold", ts.goodsSold).num("cycleHours", cfg.shopCycleHours);
			{
				std::vector<std::string> at, pd, wg;
				for (int i = 0; i < Trade::kStages; ++i) {
					at.push_back(std::to_string(cfg.shopStageAt[i]));
					pd.push_back(std::to_string(cfg.shopPerDay[i]));
					wg.push_back(std::to_string(cfg.shopWage[i]));
				}
				t.raw("stageAt", Arr(at)).raw("perDay", Arr(pd)).raw("wage", Arr(wg));
			}
			std::vector<std::string> ach;
			for (int i = 0; i < Trade::AchievementCount(); ++i) {
				auto& a = Trade::AchievementAt(i);
				auto [cur, goal] = Trade::Progress(i);
				bool done = (ts.unlocked >> i) & 1;
				J j;
				j.str("id", a.id).str("cat", a.cat).str("name", a.name).str("text", a.text).b("done", done).num("cur", cur).num("goal", goal)
					.num("ago", done ? std::max(0.0, (now - ts.unlockedAt[i]) * 24.0) : 0.0);
				ach.push_back(j.obj());
			}
			t.raw("ach", Arr(ach)).num("achDone", std::popcount(ts.unlocked));
			root.raw("trade", t.obj());
		}
		return root.obj();
	}
}
