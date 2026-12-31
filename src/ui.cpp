// Skyrim Mining Company - company view, shown by Prisma UI or Magelight UI (same page, Data\PrismaUI\views\SkyrimMiningCompany).
// The page draws everything from the state JSON and keeps its own cursor; the page reports actions through
// smcAction("verb:arg:arg"). Prisma UI: the DLL forwards keyboard, controller and mouse wheel as nav("...") calls.
// Magelight UI: the page gets keyboard, wheel and Escape itself (it captures Escape), the DLL forwards only the controller.
// Which host: Prisma UI first, Magelight UI when Prisma UI is missing; [UI] Host = 1 turns the order round.
#include "ui.h"
#include "PrismaUI_API.h"
#include "MagelightUI_API.h"
#include "config.h"
#include "company.h"
#include "research.h"
#include "trade.h"
#include "util.h"

namespace SMC::UI
{
	namespace
	{
		PRISMA_UI_API::IVPrismaUI1* g_prisma = nullptr;
		PrismaView                  g_view = 0;
		// Magelight UI: used only when Prisma UI is not (see Init)
		namespace ML = MAGELIGHT_API;
		const ML::MagelightApi4* g_ml = nullptr;
		ML::ModId                g_mlMod = 0;
		ML::ViewId               g_mlView = 0;
		std::atomic_bool            g_ready{ false };
		std::atomic_bool            g_open{ false };
		std::atomic_bool            g_refreshQueued{ false };
		std::string                 g_pendingTab;  // asked for while another menu (journal / MCM) was open
		// Note: PrismaUI stalls the main thread once (~250 ms memcpy into its texture) on the first open after loading.
		// Showing the empty view during the loading screen did not help (tested 20.12.: the first real open still stalled
		// and an extra stall appeared after the loading screen), so there is no warm-up. Later opens are free.

		bool OtherMenuOpen()
		{
			auto ui = RE::UI::GetSingleton();
			if (!ui) return false;
			for (auto name : { RE::JournalMenu::MENU_NAME, RE::Console::MENU_NAME, RE::DialogueMenu::MENU_NAME, RE::LoadingMenu::MENU_NAME,
					 RE::MessageBoxMenu::MENU_NAME, RE::SleepWaitMenu::MENU_NAME, RE::InventoryMenu::MENU_NAME, RE::ContainerMenu::MENU_NAME })
				if (ui->IsMenuOpen(name)) return true;
			return false;
		}

		class MenuClosed : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* e, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
			{
				if (e && !e->opening && !g_pendingTab.empty()) {
					SKSE::GetTaskInterface()->AddTask([] {
						if (g_pendingTab.empty() || OtherMenuOpen()) return;
						auto tab = std::move(g_pendingTab);
						g_pendingTab.clear();
						Open(tab);
					});
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};

		void Invoke(const std::string& js)
		{
			if (g_prisma && g_view) g_prisma->Invoke(g_view, js.c_str());
			else if (g_ml && g_mlView) g_ml->InvokeJS(g_mlView, js.c_str());
		}

		void Send()
		{
			if (!g_open) return;
			Invoke("update(" + StateJson() + ");");
		}

		void Close()
		{
			if (!g_open.exchange(false)) return;
			Invoke("closeView();");
			if (g_prisma && g_view) {
				g_prisma->Unfocus(g_view);
				g_prisma->Hide(g_view);
			} else if (g_ml && g_mlView) {
				g_ml->ReleaseUIMode(g_mlMod);
				g_ml->ShowView(g_mlView, false);
			}
		}

		std::vector<std::string> Split(const std::string& s)
		{
			std::vector<std::string> out;
			std::string cur;
			for (char ch : s) {
				if (ch == ':') { out.push_back(cur); cur.clear(); }
				else cur += ch;
			}
			out.push_back(cur);
			return out;
		}

		void Execute(const std::string& action)
		{
			auto& c = Company::Get();
			std::scoped_lock l(c.lock);
			c.Advance();  // catch up first; actions then start at the current game time
			auto a = Split(action);
			auto n = [&](size_t i) { return i < a.size() ? std::atoi(a[i].c_str()) : 0; };
			const std::string& v = a[0];
			logger::info("ui action: {}", action);
			if (v == "close") Close();
			else if (v == "hire") c.Hire();
			else if (v == "slot") c.BuySlot();
			else if (v == "search") c.StartSearch(n(1));
			else if (v == "mine") c.StartMining(n(1), n(2));
			else if (v == "recover") c.StartRecovery(n(1));
			else if (v == "abandon") c.Abandon(n(1));
			else if (v == "research") c.StartResearch(a.size() > 1 && a[1] == "s" ? ResearchKind::Smelting : ResearchKind::Mining, n(2));
			else if (v == "shift") c.StartShift(n(1), n(2));
			else if (v == "stop") c.StopSmelter(n(1));
			else if (v == "renew") c.SetAutoRenew(n(1), n(2) != 0);
			else if (v == "lot") c.AddLot(a.size() > 1 && a[1] == "i", n(2));
			else if (v == "unlot") c.RemoveLot(n(1));
			else if (v == "send") c.SendDelivery();
			else if (v == "withdraw") c.Withdraw(a.size() > 1 && a[1] == "i", n(2), n(3) > 0 ? n(3) : 50);
			else if (v == "mgrhire") c.HireManager();
			else if (v == "buy") c.BuyCompany();
			else if (v == "meals") c.OrderMeals();
			else if (v == "medicine") c.OrderMedicine();
			else if (v == "medic") c.HireMedic();
			else if (v == "shopbuy") { if (Trade::Buy(n(1))) c.Advance(); }
			else if (v == "shopmat") Trade::SetMaterial(n(1), n(2));
			else if (v == "shopsupply") Trade::SetSupply(n(1), n(2) != 0);
			else if (v == "mgr" && c.manager.hired) {
				auto& m = c.manager;
				const std::string& what = a.size() > 1 ? a[1] : "";
				if (what == "search") m.search = !m.search;
				else if (what == "mining") m.mining = !m.mining;
				else if (what == "smelting") m.smelting = !m.smelting;
				else if (what == "selling") m.selling = !m.selling;
				else if (what == "searchore") m.searchOre = std::clamp(n(2), 0, 6);
				else if (what == "workers") m.miningWorkers = n(2) >= 3 ? 3 : 1;
				else if (what == "smeltore") m.smeltOre = std::clamp(n(2), -1, 6);
				c.Advance();  // the manager may start right away
			}
			Send();
		}

		void OnAction(const char* arg)
		{
			std::string s = arg ? arg : "";
			SKSE::GetTaskInterface()->AddTask([s] { Execute(s); });
		}

		void OnDomReady(PrismaView v)
		{
			if (g_prisma) g_prisma->Hide(v);
			g_ready = true;
			logger::info("company view ready");
		}

		void Nav(const char* what)
		{
			std::string js = std::format("nav('{}');", what);
			SKSE::GetTaskInterface()->AddTask([js] { if (g_open) Invoke(js); });
		}

		// input while the view is open (event sinks get raw input even while a menu has the focus)
		class Input : public RE::BSTEventSink<RE::InputEvent*>
		{
			int stick = 0;  // 1 up 2 down 3 left 4 right

			static const char* Key(std::uint32_t c)
			{
				switch (c) {
				case 17: case 200: return "up";       // W, arrow up
				case 31: case 208: return "down";     // S, arrow down
				case 30: case 203: return "left";     // A, arrow left
				case 32: case 205: return "right";    // D, arrow right
				case 18: case 28: case 156: case 57: return "accept";  // E, Enter, keypad Enter, Space
				case 1: case 15: case 14: return "back";               // Esc, Tab, Backspace
				case 16: case 201: return "prevtab";  // Q, Page Up
				case 19: case 209: return "nexttab";  // R, Page Down
				default: return nullptr;
				}
			}

		public:
			RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* ev, RE::BSTEventSource<RE::InputEvent*>*) override
			{
				if (!g_open || !ev) { stick = 0; return RE::BSEventNotifyControl::kContinue; }
				for (auto e = *ev; e; e = e->next) {
					if (auto t = e->AsThumbstickEvent(); t && t->GetIDCode() == 0x0B) {
						int d = 0;
						if (t->yValue > 0.6f) d = 1;
						else if (t->yValue < -0.6f) d = 2;
						else if (t->xValue < -0.6f) d = 3;
						else if (t->xValue > 0.6f) d = 4;
						if (d != stick) {
							stick = d;
							if (d) Nav(d == 1 ? "up" : d == 2 ? "down" : d == 3 ? "left" : "right");
						}
						continue;
					}
					auto b = e->AsButtonEvent();
					if (!b || !b->IsDown()) continue;
					if (g_ml && b->GetDevice() != RE::INPUT_DEVICE::kGamepad) continue;  // Magelight: the page has keyboard and mouse
					auto code = b->GetIDCode();
					const char* act = nullptr;
					switch (b->GetDevice()) {
					case RE::INPUT_DEVICE::kKeyboard:
						act = Key(code);
						if (!act && code >= 2 && code <= 9) {  // 1..8 = pages
							static const char* tabs[8] = { "tab0", "tab1", "tab2", "tab3", "tab4", "tab5", "tab6", "tab7" };
							act = tabs[code - 2];
						}
						break;
					case RE::INPUT_DEVICE::kMouse:
						if (code == RE::BSWin32MouseDevice::Key::kWheelUp) act = "wheelup";
						else if (code == RE::BSWin32MouseDevice::Key::kWheelDown) act = "wheeldown";
						else if (code == RE::BSWin32MouseDevice::Key::kRightButton) act = "back";
						break;
					case RE::INPUT_DEVICE::kGamepad:
						if (code == 0x0001) act = "up";
						else if (code == 0x0002) act = "down";
						else if (code == 0x0004) act = "left";
						else if (code == 0x0008) act = "right";
						else if (code == 0x1000) act = "accept";   // A
						else if (code == 0x2000) act = "back";     // B
						else if (code == 0x0100) act = "prevtab";  // LB
						else if (code == 0x0200) act = "nexttab";  // RB
						break;
					default:
						break;
					}
					if (!act) continue;
					if (std::string_view(act) == "back") SKSE::GetTaskInterface()->AddTask([] { Close(); });
					else Nav(act);
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};
	}

	namespace
	{
		// Magelight calls page listeners on its render thread inside the frame: copy the text and run the action on the
		// game thread through Magelight's own PostGameTask (SKSE's AddTask from there can hang)
		void MlAction(ML::ViewId, const char* arg, void*)
		{
			auto text = new std::string(arg ? arg : "");
			if (g_ml->PostGameTask([](void* u) { std::unique_ptr<std::string> s(static_cast<std::string*>(u)); Execute(*s); }, text) != ML::Result::Ok)
				delete text;
		}

		void MlEvent(const ML::EventData* e, void*)  // game thread (callbackThread GameThread)
		{
			if (!e || e->view != g_mlView) return;
			if (e->type == ML::Event::ViewDomReady) { g_ready = true; logger::info("company view ready (Magelight UI)"); }
			else if (e->type == ML::Event::ViewLoadFailed) logger::error("Magelight UI could not load the company view: {}", e->detail ? e->detail : "");
			else if (e->type == ML::Event::UIModeExited && g_open) {  // a load screen or the host ended it: close like our own close
				g_open = false;
				Invoke("closeView();");
				g_ml->ShowView(g_mlView, false);
			}
		}

		bool InitPrisma()
		{
			g_prisma = static_cast<PRISMA_UI_API::IVPrismaUI1*>(PRISMA_UI_API::RequestPluginAPI(PRISMA_UI_API::InterfaceVersion::V1));
			if (!g_prisma) return false;
			g_view = g_prisma->CreateView("SkyrimMiningCompany/company.html", OnDomReady);
			g_prisma->Hide(g_view);
			g_prisma->RegisterJSListener(g_view, "smcAction", OnAction);
			logger::info("company view runs on Prisma UI");
			return true;
		}

		bool InitMagelight()
		{
			g_ml = ML::RequestApi4();
			if (!g_ml) return false;
			if (g_ml->hostVersionNumber < ML::PackVersion(1, 0, 0)) {
				logger::warn("Magelight UI {} is too old for the company view (needs 1.0.0)", g_ml->hostVersion);
				g_ml = nullptr;
				return false;
			}
			ML::ModDesc md{};
			md.size = sizeof(md);
			md.modId = "SkyrimMiningCompany";
			md.displayName = "Skyrim Mining Company";
			md.modVersion = ML::PackVersion(2, 2, 1);
			md.minHostVersion = ML::PackVersion(1, 0, 0);
			md.callbackThread = ML::CallbackThread::GameThread;
			md.onEvent = MlEvent;
			if (g_ml->RegisterMod(&md, &g_mlMod) != ML::Result::Ok) {
				logger::warn("Magelight UI did not register Skyrim Mining Company");
				g_ml = nullptr;
				return false;
			}
			// one page for both hosts: Magelight gets the absolute path of the page in Prisma UI's folder
			wchar_t exe[MAX_PATH]{};
			GetModuleFileNameW(nullptr, exe, MAX_PATH);
			const auto page = (std::filesystem::path(exe).parent_path() / L"Data" / L"PrismaUI" / L"views" / L"SkyrimMiningCompany" / L"company.html").u8string();
			ML::ViewDesc vd{};
			vd.size = sizeof(vd);
			vd.name = "company";
			vd.htmlPath = reinterpret_cast<const char*>(page.c_str());
			vd.fullscreen = true;
			vd.startVisible = false;
			vd.layer = ML::Layer::Panel;
			if (const auto r = g_ml->CreateViewEx(g_mlMod, &vd, &g_mlView); r != ML::Result::Ok) {
				logger::error("Magelight UI could not create the company view (result {}): {}", static_cast<int>(r),
					g_ml->GetLastErrorMessage ? g_ml->GetLastErrorMessage(g_mlMod) : "");
				g_ml->UnregisterMod(g_mlMod);
				g_ml = nullptr;
				g_mlView = 0;
				return false;
			}
			g_ml->RegisterJSListenerEx(g_mlView, "smcAction", MlAction, nullptr);
			g_ml->SetEscapeCapture(g_mlView, true);  // Escape goes to the page, which closes the view as with Prisma UI
			logger::info("company view runs on Magelight UI {}", g_ml->hostVersion);
			return true;
		}
	}

	void Init()
	{
		const bool magelightFirst = Cfg().uiHost == 1;
		const bool ok = magelightFirst ? (InitMagelight() || InitPrisma()) : (InitPrisma() || InitMagelight());
		if (!ok) {
			logger::info("neither Prisma UI nor Magelight UI is installed - activators show a status message instead of the company view");
			return;
		}
		static MenuClosed closed;
		if (auto ui = RE::UI::GetSingleton()) ui->AddEventSink<RE::MenuOpenCloseEvent>(&closed);
		static Input input;
		if (auto mgr = RE::BSInputDeviceManager::GetSingleton()) mgr->AddEventSink(&input);
	}

	bool Available() { return ((g_prisma && g_view) || (g_ml && g_mlView)) && g_ready; }
	bool IsOpen() { return g_open; }

	void Open(const std::string& tab)
	{
		SKSE::GetTaskInterface()->AddTask([tab] {
			auto& c = Company::Get();
			if (OtherMenuOpen()) {
				g_pendingTab = tab;
				return;
			}
			c.Advance();
			const bool tradeTab = tab == "shops" || tab == "achievements" || tab.starts_with("shop");
			if (tradeTab && !Trade::Enabled()) return;
			if (!c.companyBought && tab != "buy" && !tab.starts_with("shop")) {
				Notify("The Skyrim Mining Company is not yours yet - buy it at the sign in front of the headquarters.");
				return;
			}
			if (!Available()) {
				if (tab == "buy") return;  // the sign script shows its own buy message without Prisma UI
				Box(StatusText());
				return;
			}
			g_open = true;
			Invoke("update(" + StateJson() + ");");
			Invoke(std::format("openView('{}');", tab));
			if (g_prisma) {
				g_prisma->Show(g_view);
				g_prisma->Focus(g_view, true);
			} else {
				g_ml->ShowView(g_mlView, true);
				if (const auto r = g_ml->RequestUIMode(g_mlView, ML::kUIModeFlagPause); r != ML::Result::Ok) {  // paused, as with Prisma UI
					logger::warn("Magelight UI refused the company view (result {}): another page holds the UI", static_cast<int>(r));
					g_open = false;
					g_ml->ShowView(g_mlView, false);
					Notify("Another menu is open - close it first.");
				}
			}
		});
	}

	void Refresh()
	{
		if (!g_open || g_refreshQueued.exchange(true)) return;
		SKSE::GetTaskInterface()->AddTask([] {
			g_refreshQueued = false;
			Send();
		});
	}

	void DebugPageKey(const std::string& key)
	{
		std::string k;
		for (char ch : key) if (std::isalnum(static_cast<unsigned char>(ch))) k += ch;
		logger::info("debug: page key {}", k);
		Invoke("document.dispatchEvent(new KeyboardEvent('keydown', { key: '" + k + "', bubbles: true }));");
	}

	std::string StatusText()
	{
		auto& c = Company::Get();
		std::scoped_lock l(c.lock);
		std::string s = F("Skyrim Mining Company\nWorkers: {} of {} slots\nFree {}, resting {}, searching {}, mining {}, smelting {}, research {}, delivery {}\n",
			c.total, c.slots, c.Free(), c.Resting(), c.Searching(), c.Mining(), c.Smelting(), c.Researching(), c.DeliveryWorkers());
		s += "\nStock (ore / ingots):\n";
		for (int o = 0; o < 7; ++o) s += std::format("{}: {} / {}\n", OreName(o), c.oreStock[o], c.ingotStock[o]);
		s += "\nPrisma UI or Magelight UI is needed for the company menus.";
		return s;
	}
}
