// Skyrim Mining Company - applies the company state to the world. Rules kept from the tested Papyrus version:
// generic workers are never enabled/disabled, they are moved between their HQ marker and their storage marker
// (MoveTo); visible = free + resting as a contiguous prefix of the 20 actors; after moving in, EvaluatePackage once the
// 3D is loaded.
#include "world.h"
#include "company.h"
#include "ui.h"
#include "util.h"

namespace SMC::World
{
	namespace
	{
		std::atomic_bool g_syncQueued{ false };
		std::atomic_bool g_hardQueued{ false };
		double           g_scheduled = -1.0;

		RE::TESObjectCELL* HQ() { return Form<RE::TESObjectCELL>(Id::HQCell); }
		RE::TESObjectCELL* Storage() { return Form<RE::TESObjectCELL>(Id::StorageCell); }

		void SetEnabled(RE::FormID id, bool on)
		{
			auto r = Ref(id);
			if (!r) return;
			if (on && r->IsDisabled()) r->Enable(false);
			else if (!on && !r->IsDisabled()) r->Disable();
		}

		// EvaluatePackage once the actor has 3D (retries a few times; entering the HQ evaluates everybody anyway)
		// resetAI: drop the running package first (run 12: a running sandbox package kept going after its condition
		// had become false; a plain EvaluatePackage did not end it)
		void EvaluateLater(RE::FormID actorId, int tries = 6, bool resetAI = false)
		{
			std::thread([actorId, tries, resetAI] {
				std::this_thread::sleep_for(std::chrono::milliseconds(500));
				SKSE::GetTaskInterface()->AddTask([actorId, tries, resetAI] {
					auto a = RE::TESForm::LookupByID<RE::Actor>(actorId);
					if (!a) return;
					if (a->Is3DLoaded()) a->EvaluatePackage(true, resetAI);
					else if (tries > 1 && a->GetParentCell() == HQ() && InHQ()) EvaluateLater(actorId, tries - 1, resetAI);
				});
			}).detach();
		}

		// visible: actor belongs at its HQ marker, else at its storage marker
		void Place(RE::FormID actorId, RE::FormID hqMarker, RE::FormID storeMarker, bool visible, bool hard)
		{
			auto a = ActorRef(actorId);
			auto hq = Ref(hqMarker);
			auto st = Ref(storeMarker);
			if (!a || !hq || !st) return;
			if (a->IsDead()) return;
			auto cell = a->GetParentCell();
			if (visible) {
				if (cell != hq->GetParentCell()) {
					a->MoveTo(hq);
					EvaluateLater(a->GetFormID());
				} else if (hard) {
					EvaluateLater(a->GetFormID());
				}
			} else if (cell != st->GetParentCell()) {
				a->MoveTo(st);
			}
		}

		void SetPile(const RE::FormID (&refs)[18], int units, int perRef)
		{
			int n = std::clamp(units / perRef, 0, 18);
			for (int k = 0; k < 18; ++k) SetEnabled(refs[k], k < n);
		}

		void DoSync(bool hard)
		{
			auto& c = Company::Get();
			std::scoped_lock l(c.lock);

			// generic workers
			int visible = std::clamp(c.Free() + c.Resting(), 0, std::min(c.total, Id::kWorkers));
			for (int i = 0; i < Id::kWorkers; ++i)
				Place(Id::WorkerActor0 + i, Id::WorkerHQMarker0 + i, Id::WorkerStoreMarker0 + i, i < visible, hard);

			// patients: the last injured/sick ones of the visible workers lie in the beds (package condition on PatientAV)
			int patients = std::min(c.Injured() + c.Sick(), visible);
			std::vector<RE::Actor*> patientActors;
			for (int i = 0; i < Id::kWorkers; ++i) {
				auto a = ActorRef(Id::WorkerActor0 + i);
				if (!a || a->IsDead()) continue;
				bool patient = i < visible && i >= visible - patients;
				auto avo = a->AsActorValueOwner();
				float want = patient ? 1.0f : 0.0f;
				if (avo->GetBaseActorValue(Id::PatientAV) != want) {
					avo->SetBaseActorValue(Id::PatientAV, want);
					if (a->Is3DLoaded()) EvaluateLater(a->GetFormID());
				}
				if (patient) patientActors.push_back(a);
			}
			float patientsShown = static_cast<float>(c.medicHired ? patients : 0);
			bool  patientsChanged = false;
			if (auto g = Form<RE::TESGlobal>(Id::PatientsGlobal); g && g->value != patientsShown) {
				patientsChanged = (g->value >= 1.0f) != (patientsShown >= 1.0f);
				g->value = patientsShown;
			}

			// medic: in the HQ while hired; visits one patient after the other (marker moved next to the patient)
			Place(Id::MedicActor, Id::MedicHQMarker, Id::MedicStoreMarker, c.medicHired, hard);
			if (patientsChanged)
				if (auto medic = ActorRef(Id::MedicActor); medic && medic->Is3DLoaded()) EvaluateLater(medic->GetFormID(), 6, true);
			if (c.medicHired && !patientActors.empty()) {
				auto p = patientActors[static_cast<size_t>(c.medicRound) % patientActors.size()];
				auto mk = Ref(Id::MedicVisitMarker);
				static RE::FormID lastVisited = 0;
				if (mk && p->GetParentCell() == mk->GetParentCell() && (lastVisited != p->GetFormID() || hard)) {
					lastVisited = p->GetFormID();
					mk->SetPosition(p->GetPosition());
					if (auto medic = ActorRef(Id::MedicActor); medic && medic->Is3DLoaded()) EvaluateLater(medic->GetFormID(), 6, true);
				}
			}

			// researchers
			SetEnabled(Id::MiningResearchWorkMarker, c.miningResearch.active);
			Place(Id::MiningResearcher, Id::MiningResearchWorkMarker, Id::MiningResearcherStore, c.miningResearch.active, hard);  // as the original: MoveTo the work marker
			SetEnabled(Id::SmeltResearchWorkMarker, c.smeltResearch.active);
			Place(Id::SmeltResearcher, Id::SmeltResearcherHQ, Id::SmeltResearcherStore, c.smeltResearch.active, hard);

			// smelters: built ones visible (2nd: own refs + enable parent "smelter2", 3rd: enable parent "smelter1")
			SetEnabled(Id::SmelterSlotMarker1, c.SmelterCount() >= 2);
			SetEnabled(Id::SmelterSlotMarker2, c.SmelterCount() >= 3);
			SetEnabled(Id::Smelter[1].button, c.SmelterCount() >= 2);
			SetEnabled(Id::Smelter[1].furnace, c.SmelterCount() >= 2);
			for (int s = 0; s < 3; ++s) {
				bool working = c.smelters[s].staffed;
				SetEnabled(Id::Smelter[s].workMarker, working);
				Place(Id::Smelter[s].actor, Id::Smelter[s].hqMarker, Id::Smelter[s].storeMarker, working, hard);
			}

			// delivery: the two delivery workers load the carts during the packing hours
			bool loading = c.delivery.active && c.delivery.packEnd > 0.0;
			SetEnabled(Id::DeliveryXMarker, loading);
			for (int k = 0; k < 2; ++k) Place(Id::DeliveryActor[k], Id::DeliveryHQMarker[k], Id::DeliveryStoreMarker[k], loading, hard);

			// delivery shelf: lot n shown at shelf position n, from packing until the workers are back (as in the original
			// scripts; the lots are cleared when the delivery returns)
			bool shelf = true;
			for (int m = 0; m < 7; ++m)
				for (int p = 0; p < 6; ++p) {
					bool ore = false, ingot = false;
					if (shelf && p < static_cast<int>(c.delivery.lots.size()) && c.delivery.lots[p].material == m) {
						ore = !c.delivery.lots[p].ingot;
						ingot = c.delivery.lots[p].ingot;
					}
					SetEnabled(Id::OreLotVisual[m][p], ore);
					SetEnabled(Id::IngotLotVisual[m][p], ingot);
				}

			// mines: ledgers of researched slots, veins of known mines
			SetEnabled(Id::MineSlotMarker1, c.MineSlots() >= 2);
			SetEnabled(Id::MineSlotMarker2, c.MineSlots() >= 3);
			for (int i = 0; i < 3; ++i) {
				auto& m = c.mines[i];
				bool known = m.state == MineState::Found || m.state == MineState::Mining || m.state == MineState::Lost || m.state == MineState::Recovering;
				for (int o = 0; o < 7; ++o) SetEnabled(Id::Vein[i][o], known && m.ore == o);
			}

			// stock and gold piles
			for (int o = 0; o < 7; ++o) {
				SetPile(Id::OrePile[o], c.oreStock[o], 50);
				SetPile(Id::IngotPile[o], c.ingotStock[o], 50);
			}
			SetPile(Id::GoldPile, Company::SafeGold(), Id::kGoldPerPile);
		}

		void CallClock(const char* fn, float hours)
		{
			auto vm = RE::SkyrimVM::GetSingleton();
			auto ref = Ref(Id::ClockRef);
			if (!vm || !vm->impl || !ref) return;
			auto policy = vm->impl->GetObjectHandlePolicy();
			auto handle = policy->GetHandleForObject(RE::FormType::Reference, ref);
			if (handle == policy->EmptyHandle()) return;
			RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> cb;
			auto args = RE::MakeFunctionArguments(static_cast<float>(hours));
			vm->impl->DispatchMethodCall(handle, "EE_smc_workerrestcontroller"sv, fn, args, cb);
		}

		class MenuWatch : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* e, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
			{
				if (!e || e->opening) return RE::BSEventNotifyControl::kContinue;
				bool sleep = e->menuName == RE::SleepWaitMenu::MENU_NAME;
				bool load = e->menuName == RE::LoadingMenu::MENU_NAME;
				if (sleep || load) {
					SKSE::GetTaskInterface()->AddTask([load] {
						Company::Get().Advance();
						if (load && InHQ()) Sync(true);
					});
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};
	}

	bool InHQ()
	{
		auto p = RE::PlayerCharacter::GetSingleton();
		return p && p->GetParentCell() && p->GetParentCell() == HQ();
	}

	void Sync(bool hard)
	{
		if (hard) g_hardQueued = true;
		if (g_syncQueued.exchange(true)) return;
		SKSE::GetTaskInterface()->AddTask([] {
			g_syncQueued = false;
			bool h = g_hardQueued.exchange(false);
			DoSync(h);
		});
	}

	void ScheduleClock(double nextDue)
	{
		if (std::abs(nextDue - g_scheduled) < 1e-7) return;
		g_scheduled = nextDue;
		SKSE::GetTaskInterface()->AddTask([nextDue] {
			if (nextDue <= 0.0) { CallClock("SMCUnschedule", 0.0f); return; }
			double hours = std::max((nextDue - Now()) * 24.0, 0.05);
			CallClock("SMCSchedule", static_cast<float>(hours));
		});
	}

	void ResetClock() { g_scheduled = -1.0; }

	void MirrorGlobals()
	{
		auto& c = Company::Get();
		auto set = [](RE::FormID id, float v) { if (auto g = Form<RE::TESGlobal>(id)) g->value = v; };
		set(Id::G_WorkerTotal, static_cast<float>(c.total));
		set(Id::G_WorkerFree, static_cast<float>(c.Free()));
		set(Id::G_WorkerMax, static_cast<float>(c.slots));
		set(Id::G_WorkerResting, static_cast<float>(c.Resting()));
		set(Id::G_WorkerSearching, static_cast<float>(c.Searching()));
		set(Id::G_WorkerMining, static_cast<float>(c.Mining()));
		set(Id::G_WorkerSmelting, static_cast<float>(c.Smelting()));
		set(Id::G_WorkerDelivery, static_cast<float>(c.DeliveryWorkers()));
		set(Id::G_WorkerMiningResearch, c.miningResearch.active ? 1.0f : 0.0f);
		set(Id::G_WorkerSmeltResearch, c.smeltResearch.active ? 1.0f : 0.0f);
		set(Id::G_WorkerDeaths, static_cast<float>(c.stats.deaths));
		for (int i = 0; i < 7; ++i) {
			set(Id::G_OreStock[i], static_cast<float>(c.oreStock[i]));
			set(Id::G_IngotStock[i], static_cast<float>(c.ingotStock[i]));
		}
		set(Id::G_MaxRarity, static_cast<float>(c.maxRarity));
		set(Id::G_RarityChance, static_cast<float>(c.rarityChance));
		set(Id::G_Safety, static_cast<float>(c.safety));
		set(Id::G_MaxMiningTime, static_cast<float>(c.MiningHours()));
		set(Id::G_MaxWorkers, static_cast<float>(c.MaxWorkersPerMine()));
		set(Id::G_MaxOreLevel, static_cast<float>(c.amountLevel));
		set(Id::G_MaxAmount, static_cast<float>(c.MaxAmount()));
		set(Id::G_SearchTime, static_cast<float>(c.SearchHours()));
		set(Id::G_MineSlots, static_cast<float>(c.MineSlots()));
		set(Id::G_ResearchTime, static_cast<float>(c.ResearchHours()));
		set(Id::G_ResearchDone, static_cast<float>(c.CompletedResearch()));
		set(Id::G_ManagerResearched, c.managerResearched ? 1.0f : 0.0f);
		set(Id::G_SmeltSlotLevel, static_cast<float>(c.smeltSlotLevel));
		set(Id::G_SmeltTimeLevel, static_cast<float>(c.smeltTimeLevel));
		set(Id::G_SmeltOreUseLevel, static_cast<float>(c.smeltEffLevel));
		set(Id::G_SmeltDouble, static_cast<float>(c.smeltDoubleLevel));
		set(Id::G_ManagerHired, c.manager.hired ? 1.0f : 0.0f);
		set(Id::G_ManagerSearch, c.manager.search ? 1.0f : 0.0f);
		set(Id::G_ManagerSearchOre, static_cast<float>(c.manager.searchOre));
		set(Id::G_ManagerMining, c.manager.mining ? 1.0f : 0.0f);
		set(Id::G_ManagerMiningWorkers, static_cast<float>(c.manager.miningWorkers));
		for (int i = 0; i < 3; ++i) {
			auto& m = c.mines[i];
			int active = m.state == MineState::Empty ? 0 : m.state == MineState::Searching ? 2 : 1;
			int assign = m.state == MineState::Found ? 1 : m.state == MineState::Lost ? 2 : 0;
			bool working = m.state == MineState::Mining || m.state == MineState::Recovering;
			set(Id::G_MineIsActive[i], static_cast<float>(active));
			set(Id::G_MineIsAssignable[i], static_cast<float>(assign));
			set(Id::G_MineBeingMined[i], working ? 1.0f : 0.0f);
			set(Id::G_MineOreType[i], static_cast<float>(m.ore));
			set(Id::G_MineAmount[i], static_cast<float>(m.amount));
			set(Id::G_MineWorkers[i], static_cast<float>(working ? m.workers : 0));
		}
	}

	void RegisterEvents()
	{
		static MenuWatch watch;
		if (auto ui = RE::UI::GetSingleton()) ui->AddEventSink<RE::MenuOpenCloseEvent>(&watch);
	}
}
