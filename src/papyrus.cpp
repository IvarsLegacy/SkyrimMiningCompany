// Skyrim Mining Company - Papyrus natives (script SMC_Native). The thin replacement scripts on the activators call
// SMC_Native.Open("page"); the clock script calls SMC_Native.Tick() when its game-time update fires.
#include "papyrus.h"
#include "trade.h"
#include "company.h"
#include "config.h"
#include "ui.h"
#include "util.h"

namespace SMC::Papyrus
{
	namespace
	{
		// BSFixedString is pooled case-insensitively: "buy" can arrive as "Buy" when the game already knows that word
		std::string Page(const RE::BSFixedString& s, const char* def)
		{
			std::string p = s.c_str() && *s.c_str() ? s.c_str() : def;
			std::transform(p.begin(), p.end(), p.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return p;
		}

		void Open(RE::StaticFunctionTag*, RE::BSFixedString page)
		{
			UI::Open(Page(page, "overview"));
		}

		// station that exists more than once (mine ledgers / info boards, smelter buttons): the clicked object picks the window
		void OpenAt(RE::StaticFunctionTag*, RE::BSFixedString page, RE::TESObjectREFR* ref)
		{
			std::string p = Page(page, "");
			// local id inside SMC.esp: SMC.esp is an ESL, so its refs are FE xxx yyy and only the low 12 bits are ours.
			// (masking with 0x00FFFFFF kept the light slot xxx: every mine ledger and smelter button opened the overview
			// unless SMC.esp happened to be the first light plugin)
			auto file = ref ? ref->GetFile(0) : nullptr;
			RE::FormID id = 0;
			if (file && file->GetFilename() == kPlugin)
				id = ref->GetFormID() & (file->IsLight() ? 0x00000FFFu : 0x00FFFFFFu);
			int idx = -1;
			if (p == "mine") {
				for (int i = 0; i < 3; ++i)
					if (Id::MineLedger[i] == id || Id::MineInfo[i] == id) idx = i;
			} else if (p == "smelter") {
				for (int i = 0; i < 3; ++i)
					if (Id::Smelter[i].button == id) idx = i;
			}
			if (idx < 0) {
				logger::warn("OpenAt: unknown {} object {:06X}", p, id);
				UI::Open("overview");
				return;
			}
			UI::Open(p + std::to_string(idx));
		}

		// test helper: shop s (0..4) is owned and has sold n goods
		void DebugShop(RE::StaticFunctionTag*, std::int32_t s, std::int32_t n)
		{
			SKSE::GetTaskInterface()->AddTask([s, n] {
				auto& c = Company::Get();
				std::scoped_lock l(c.lock);
				Trade::DebugShop(s, n);
				c.Advance();
			});
		}

		void Tick(RE::StaticFunctionTag*)
		{
			SKSE::GetTaskInterface()->AddTask([] { Company::Get().Advance(); });
		}

		// test helper (console / DevBench): put material into the company stock
		void DebugAddStock(RE::StaticFunctionTag*, std::int32_t mat, std::int32_t n, bool ingot)
		{
			SKSE::GetTaskInterface()->AddTask([mat, n, ingot] {
				auto& c = Company::Get();
				std::scoped_lock l(c.lock);
				if (mat < 0 || mat > 6) return;
				auto& s = ingot ? c.ingotStock : c.oreStock;
				s[mat] = std::max(0, s[mat] + n);
				logger::info("debug: {} {} {} added to the stock", n, OreName(mat), ingot ? "ingots" : "ore");
				c.Advance();
			});
		}

		// test helper: pretend `hours` passed (the company clock runs ahead of the game clock), then process what is due.
		// Moving the deadlines instead broke on saves with a young game clock (they went negative).
		void DebugSkip(RE::StaticFunctionTag*, float hours)
		{
			SKSE::GetTaskInterface()->AddTask([hours] {
				g_debugDays += hours / 24.0;
				logger::info("debug: skipping {} h", hours);
				Company::Get().Advance();
			});
		}

		// test helper: every normal research stage done (the manager research itself stays open)
		void DebugMaxResearch(RE::StaticFunctionTag*)
		{
			SKSE::GetTaskInterface()->AddTask([] {
				auto& c = Company::Get();
				std::scoped_lock l(c.lock);
				c.maxRarity = 6; c.rarityChance = 6; c.safety = 6; c.miningTimeLevel = 2; c.maxWorkersLevel = 2;
				c.amountLevel = 3; c.searchTimeLevel = 2; c.mineSlotsLevel = 2; c.researchTimeLevel = 1;
				c.smeltSlotLevel = 2; c.smeltTimeLevel = 3; c.smeltEffLevel = 5; c.smeltDoubleLevel = 3;
				logger::info("debug: all research stages set ({} of {})", c.CompletedResearch(), Company::kAllResearch);
				c.Advance();
			});
		}

		// test helper: n free workers become injured (kind 1) or sick (kind 2)
		void DebugPageKey(RE::StaticFunctionTag*, RE::BSFixedString key)
		{
			UI::DebugPageKey(key.c_str());
		}

		void DebugPatients(RE::StaticFunctionTag*, std::int32_t kind, std::int32_t n)
		{
			SKSE::GetTaskInterface()->AddTask([kind, n] {
				auto& c = Company::Get();
				std::scoped_lock l(c.lock);
				c.DebugPatients(kind, n);
			});
		}

		bool IsBought(RE::StaticFunctionTag*) { return Company::Get().companyBought; }
		bool HasMenu(RE::StaticFunctionTag*) { return UI::Available(); }
		bool BuyCompany(RE::StaticFunctionTag*)
		{
			auto& c = Company::Get();
			std::scoped_lock l(c.lock);
			return c.BuyCompany();
		}
		std::int32_t PurchasePrice(RE::StaticFunctionTag*) { return Cfg().purchasePrice; }

		// ---- MCM settings (EE_SMC_MCM): a flat list, index 0 .. SettingCount()-1
		Config::Setting* At(std::int32_t i)
		{
			auto& v = Cfg().Settings();
			return i >= 0 && i < static_cast<std::int32_t>(v.size()) ? &v[i] : nullptr;
		}
		std::int32_t SettingCount(RE::StaticFunctionTag*) { return static_cast<std::int32_t>(Cfg().Settings().size()); }
		std::int32_t SettingPage(RE::StaticFunctionTag*, std::int32_t i) { auto s = At(i); return s ? s->page : -1; }
		RE::BSFixedString SettingLabel(RE::StaticFunctionTag*, std::int32_t i) { auto s = At(i); return s ? s->label : ""; }
		RE::BSFixedString SettingHelp(RE::StaticFunctionTag*, std::int32_t i) { auto s = At(i); return s ? s->help : ""; }
		RE::BSFixedString SettingFormat(RE::StaticFunctionTag*, std::int32_t i)
		{
			auto s = At(i);
			if (!s) return "";
			std::string f = s->format;
			return f;
		}
		bool SettingIsMenu(RE::StaticFunctionTag*, std::int32_t i) { auto s = At(i); return s && s->kind == 'm'; }
		std::vector<RE::BSFixedString> SettingChoices(RE::StaticFunctionTag*, std::int32_t i)
		{
			std::vector<RE::BSFixedString> out;
			auto s = At(i);
			if (!s || s->kind != 'm') return out;
			std::string all = s->choices;
			size_t a = 0;
			while (true) {
				auto b = all.find('|', a);
				out.emplace_back(all.substr(a, b == std::string::npos ? std::string::npos : b - a));
				if (b == std::string::npos) break;
				a = b + 1;
			}
			return out;
		}
		bool SettingIsToggle(RE::StaticFunctionTag*, std::int32_t i) { auto s = At(i); return s && s->kind == 'b'; }
		float SettingValue(RE::StaticFunctionTag*, std::int32_t i)
		{
			auto s = At(i);
			if (!s) return 0.0f;
			std::scoped_lock l(Company::Get().lock);
			return static_cast<float>(Cfg().Value(*s));
		}
		float SettingDefault(RE::StaticFunctionTag*, std::int32_t i) { auto s = At(i); return s ? static_cast<float>(s->def) : 0.0f; }
		float SettingMin(RE::StaticFunctionTag*, std::int32_t i) { auto s = At(i); return s ? static_cast<float>(s->min) : 0.0f; }
		float SettingMax(RE::StaticFunctionTag*, std::int32_t i) { auto s = At(i); return s ? static_cast<float>(s->max) : 0.0f; }
		float SettingStep(RE::StaticFunctionTag*, std::int32_t i) { auto s = At(i); return s ? static_cast<float>(s->step) : 1.0f; }
		void SetSetting(RE::StaticFunctionTag*, std::int32_t i, float v)
		{
			auto s = At(i);
			if (!s) return;
			std::scoped_lock l(Company::Get().lock);
			Cfg().Set(*s, v);
		}
		void ResetSettings(RE::StaticFunctionTag*)
		{
			std::scoped_lock l(Company::Get().lock);
			Cfg().ResetUser();
		}

		bool Register(RE::BSScript::IVirtualMachine* vm)
		{
			vm->RegisterFunction("Open", "SMC_Native", Open);
			vm->RegisterFunction("Tick", "SMC_Native", Tick);
			vm->RegisterFunction("DebugShop", "SMC_Native", DebugShop);
			vm->RegisterFunction("OpenAt", "SMC_Native", OpenAt);
			vm->RegisterFunction("IsBought", "SMC_Native", IsBought);
			vm->RegisterFunction("DebugAddStock", "SMC_Native", DebugAddStock);
			vm->RegisterFunction("DebugSkip", "SMC_Native", DebugSkip);
			vm->RegisterFunction("DebugPageKey", "SMC_Native", DebugPageKey);
			vm->RegisterFunction("DebugMaxResearch", "SMC_Native", DebugMaxResearch);
			vm->RegisterFunction("DebugPatients", "SMC_Native", DebugPatients);
			vm->RegisterFunction("HasMenu", "SMC_Native", HasMenu);
			vm->RegisterFunction("BuyCompany", "SMC_Native", BuyCompany);
			vm->RegisterFunction("PurchasePrice", "SMC_Native", PurchasePrice);
			vm->RegisterFunction("SettingCount", "SMC_Native", SettingCount);
			vm->RegisterFunction("SettingPage", "SMC_Native", SettingPage);
			vm->RegisterFunction("SettingLabel", "SMC_Native", SettingLabel);
			vm->RegisterFunction("SettingHelp", "SMC_Native", SettingHelp);
			vm->RegisterFunction("SettingFormat", "SMC_Native", SettingFormat);
			vm->RegisterFunction("SettingIsToggle", "SMC_Native", SettingIsToggle);
			vm->RegisterFunction("SettingIsMenu", "SMC_Native", SettingIsMenu);
			vm->RegisterFunction("SettingChoices", "SMC_Native", SettingChoices);
			vm->RegisterFunction("SettingValue", "SMC_Native", SettingValue);
			vm->RegisterFunction("SettingDefault", "SMC_Native", SettingDefault);
			vm->RegisterFunction("SettingMin", "SMC_Native", SettingMin);
			vm->RegisterFunction("SettingMax", "SMC_Native", SettingMax);
			vm->RegisterFunction("SettingStep", "SMC_Native", SettingStep);
			vm->RegisterFunction("SetSetting", "SMC_Native", SetSetting);
			vm->RegisterFunction("ResetSettings", "SMC_Native", ResetSettings);
			return true;
		}
	}

	void Init() { SKSE::GetPapyrusInterface()->Register(Register); }
}
