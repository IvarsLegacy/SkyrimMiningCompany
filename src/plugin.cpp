// Skyrim Mining Company 2.0 - SKSE part. The company runs here; the ESP keeps the headquarters, NPCs and props.
#include "company.h"
#include "config.h"
#include "papyrus.h"
#include "trade.h"
#include "ui.h"
#include "util.h"
#include "world.h"
#include <spdlog/sinks/basic_file_sink.h>


namespace
{
	void SetupLog()
	{
		auto path = SKSE::log::log_directory();
		if (!path) return;
		*path /= "SkyrimMiningCompany.log";
		auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);
		auto log = std::make_shared<spdlog::logger>("SMC", sink);
		log->set_pattern("[%H:%M:%S] [%l] %v");
		log->set_level(spdlog::level::info);
		log->flush_on(spdlog::level::info);
		spdlog::set_default_logger(log);
	}

	void AfterLoad(bool newGame)
	{
		auto& c = SMC::Company::Get();
		{
			std::scoped_lock l(c.lock);
			if (!c.loadedRecord && !newGame) c.TakeOverOldSave();
			else if (newGame) { c.Revert(); SMC::Trade::Revert(); }
			// bought with the old version: the sign was disabled
			if (auto sign = SMC::Ref(SMC::Id::SaleSign); sign && sign->IsDisabled()) c.companyBought = true;
		}
		SMC::World::ResetClock();
		c.Advance();
		SMC::World::Sync(SMC::World::InHQ());
	}

	void OnMessage(SKSE::MessagingInterface::Message* m)
	{
		switch (m->type) {
		case SKSE::MessagingInterface::kDataLoaded:
			if (!RE::TESDataHandler::GetSingleton()->LookupModByName(SMC::kPlugin)) {
				logger::error("SMC.esp is not loaded - Skyrim Mining Company stays inactive");
				return;
			}
			SMC::World::RegisterEvents();
			SMC::UI::Init();
			SMC::Trade::RegisterEvents();
			break;
		case SKSE::MessagingInterface::kPostLoadGame:
			// data is the load result: a failed load (e.g. back to the main menu) must not take over or advance anything
			if (m->data) AfterLoad(false);
			else logger::info("load failed - nothing done");
			break;
		case SKSE::MessagingInterface::kNewGame:
			AfterLoad(true);
			break;
		default:
			break;
		}
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* skse)
{
	SKSE::Init(skse);
	SetupLog();
	logger::info("Skyrim Mining Company 2.2.0");
	SMC::Cfg().Load();
	SMC::Papyrus::Init();

	auto ser = SKSE::GetSerializationInterface();
	ser->SetUniqueID('SMCO');
	ser->SetSaveCallback([](SKSE::SerializationInterface* i) {
		SMC::Company::Get().Save(i);
		std::scoped_lock l(SMC::Company::Get().lock);
		SMC::Trade::Save(i);
	});
	ser->SetRevertCallback([](SKSE::SerializationInterface*) {
		SMC::Company::Get().Revert();
		SMC::Trade::Revert();
	});
	ser->SetLoadCallback([](SKSE::SerializationInterface* i) {
		std::uint32_t type, version, length;
		while (i->GetNextRecordInfo(type, version, length)) {
			if (type == 'COMP') SMC::Company::Get().Load(i, version, length);
			else if (type == 'SHOP') SMC::Trade::Load(i, version);
		}
	});

	SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
	return true;
}
