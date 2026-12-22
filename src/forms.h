#pragma once
// Local form IDs of SMC.esp (ESL since 20.12.2026: ids 0x800..0xFFF; old ids -> tools\SmcBuilder formid-map.json). Source: docs\spec\*.md, docs\esp_refs.txt, tools\esp_find.py.

namespace SMC::Id
{
	// ore / material index used everywhere: 0 Iron, 1 Corundum, 2 Quicksilver, 3 Moonstone, 4 Orichalcum, 5 Malachite, 6 Ebony
	inline constexpr int kOres = 7;

	// cells / controllers
	inline constexpr RE::FormID HQCell = 0x000800;
	inline constexpr RE::FormID StorageCell = 0x000D3C;
	inline constexpr RE::FormID ClockRef = 0x000D97;  // EE_smc_workerrestcontroller (persistent XMarker): carries the game-time wecker
	inline constexpr RE::FormID Safe = 0x000C6D;      // company safe "Income" (gold)
	inline constexpr RE::FormID OutputChest = 0x000C71;
	inline constexpr RE::FormID TeleportMarker = 0x000876;
	inline constexpr RE::FormID SaleSign = 0x000CF8;
	inline constexpr RE::FormID CompanyKey = 0x000CF9;

	// generic workers: actor i, HQ marker i, storage marker i (i = 0..19)
	inline constexpr int kWorkers = 20;
	inline constexpr RE::FormID WorkerActor0 = 0x000D62;      // workerfree001 ... 020 (consecutive)
	inline constexpr RE::FormID WorkerHQMarker0 = 0x000D20;   // freeworker001 ... 020
	inline constexpr RE::FormID WorkerStoreMarker0 = 0x000D46; // workerfreestoragecell001 ... 020

	// specialized workers
	inline constexpr RE::FormID MiningResearcher = 0x000D76;
	inline constexpr RE::FormID MiningResearchWorkMarker = 0x00086D;  // "Mineresearchworker" (enabled while researching, actor moves here)
	inline constexpr RE::FormID MiningResearcherHQ = 0x000D36;     // "Researchermining"
	inline constexpr RE::FormID MiningResearcherStore = 0x000D5B;
	inline constexpr RE::FormID SmeltResearchWorkMarker = 0x000897;  // "smelterworkerresearch" (enabled while researching)
	inline constexpr RE::FormID SmeltResearcher = 0x000DDB;          // added by SmcBuilder 21.12. (the original had no figure)
	inline constexpr RE::FormID SmeltResearcherHQ = 0x000D35;        // "Researchersmelt", next to the chair at the smelting research table
	inline constexpr RE::FormID SmeltResearcherStore = 0x000D5A;     // "researchersmelstorage"

	struct SmelterIds
	{
		RE::FormID button, furnace, workMarker, actor, hqMarker, storeMarker;
		int        needsSlotLevel;  // smelting research slot level that unlocks this smelter
	};
	inline constexpr SmelterIds Smelter[3] = {
		{ 0x000D13, 0x000D12, 0x00087D, 0x000D77, 0x000D37, 0x000D5E, 0 },  // actor by its AI package (EE_Smelting01 -> 093C11)
		{ 0x000D16, 0x000D14, 0x00087C, 0x000D79, 0x000D38, 0x000D5F, 1 },
		{ 0x000D17, 0x000D15, 0x00087B, 0x000D78, 0x000D39, 0x000D60, 2 },  // EE_Smelting02 -> 098D14
	};
	inline constexpr RE::FormID SmelterSlotMarker1 = 0x000879;  // "smelter2": enable parent of the 2nd smelter's props
	inline constexpr RE::FormID SmelterSlotMarker2 = 0x00087A;  // "smelter1": enable parent of the 3rd smelter's props

	inline constexpr RE::FormID DeliveryActor[2] = { 0x000D7A, 0x000D7B };
	inline constexpr RE::FormID DeliveryHQMarker[2] = { 0x000D3A, 0x000D3B };
	inline constexpr RE::FormID DeliveryStoreMarker[2] = { 0x000D5C, 0x000D5D };
	inline constexpr RE::FormID DeliveryXMarker = 0x000BA9;

	// worker health (SmcBuilder "health", 21.12.): patients sleep in the 13 beds upstairs (package condition: actor value
	// Variable09 == 1, beds owned by the faction EE_smc_patients); the medic visits the marker EE_smc_medicvisit
	inline constexpr RE::FormID PatientsGlobal = 0x000DDD;   // number of patients in the HQ (medic visit package runs at >= 1)
	inline constexpr RE::FormID MedicActor = 0x000DE5;
	inline constexpr RE::FormID MedicHQMarker = 0x000DE0;    // next to the alchemy table upstairs
	inline constexpr RE::FormID MedicStoreMarker = 0x000DE1;
	inline constexpr RE::FormID MedicVisitMarker = 0x000DE2; // moved next to the patient being visited
	inline constexpr RE::ActorValue PatientAV = RE::ActorValue::kVariable09;

	// mines
	inline constexpr RE::FormID MineSlotMarker1 = 0x000865;  // EE_minecraft1: enable parent of mine 2's ledger/info
	inline constexpr RE::FormID MineSlotMarker2 = 0x000866;  // EE_minecraft2: mine 3
	inline constexpr RE::FormID MineLedger[3] = { 0x000855, 0x00086B, 0x00086C };
	inline constexpr RE::FormID MineInfo[3] = { 0x000852, 0x000853, 0x000854 };
	inline constexpr RE::FormID Vein[3][7] = {
		{ 0x00082F, 0x00082D, 0x000831, 0x000833, 0x000837, 0x000835, 0x00083B },
		{ 0x00083C, 0x00083D, 0x00083E, 0x00083F, 0x000840, 0x000841, 0x000842 },
		{ 0x000845, 0x000846, 0x000847, 0x000848, 0x000849, 0x00084A, 0x00084B },
	};
	inline constexpr RE::FormID MineSearchLedger = 0x000808;

	// stock piles: 18 refs per material, ref n enabled when stock >= 50 * (n + 1)
	inline constexpr RE::FormID OrePile[7][18] = {
		{ 0x000A80, 0x000A81, 0x000A82, 0x000A83, 0x000A84, 0x000A85, 0x000A7A, 0x000A7B, 0x000A7C, 0x000A7D, 0x000A7E, 0x000A7F, 0x000A86, 0x000A87, 0x000A88, 0x000A89, 0x000A8A, 0x000A8B },
		{ 0x000A8D, 0x000A8E, 0x000A90, 0x000A8F, 0x000A92, 0x000A91, 0x000A94, 0x000A93, 0x000A96, 0x000A95, 0x000A98, 0x000A97, 0x000A9A, 0x000A99, 0x000A9C, 0x000A9B, 0x000A9E, 0x000A9D },
		{ 0x000AA7, 0x000AA6, 0x000AA4, 0x000AA5, 0x000AA9, 0x000AA8, 0x000AAF, 0x000AAE, 0x000AAC, 0x000AAD, 0x000AAB, 0x000AAA, 0x000AB5, 0x000AB4, 0x000AB2, 0x000AB3, 0x000AB1, 0x000AB0 },
		{ 0x000ABB, 0x000ABC, 0x000ABA, 0x000AB9, 0x000AB8, 0x000AB7, 0x000AC1, 0x000AC0, 0x000AC2, 0x000ABF, 0x000ABD, 0x000ABE, 0x000AC7, 0x000AC6, 0x000AC8, 0x000AC5, 0x000AC3, 0x000AC4 },
		{ 0x000ACB, 0x000ACC, 0x000ACE, 0x000ACD, 0x000AD0, 0x000ACF, 0x000AD2, 0x000AD1, 0x000AD3, 0x000AD4, 0x000AD6, 0x000AD5, 0x000AD8, 0x000AD7, 0x000ADA, 0x000AD9, 0x000ADC, 0x000ADB },
		{ 0x000AE1, 0x000AE0, 0x000AE3, 0x000AE2, 0x000AE5, 0x000AE4, 0x000AE7, 0x000AE6, 0x000AE9, 0x000AE8, 0x000AEB, 0x000AEA, 0x000AF1, 0x000AF0, 0x000AEE, 0x000AEF, 0x000AED, 0x000AEC },
		{ 0x000AF4, 0x000AF3, 0x000AF5, 0x000AF6, 0x000AF7, 0x000AF8, 0x000AF9, 0x000AFA, 0x000AFB, 0x000AFC, 0x000AFE, 0x000AFD, 0x000B00, 0x000AFF, 0x000B02, 0x000B01, 0x000B04, 0x000B03 },
	};
	// corundum ingots: the old controller listed 0x000B1F twice (#12 and #13); #12 is 0x000B26, the visual that was never used
	inline constexpr RE::FormID IngotPile[7][18] = {
		{ 0x000B0A, 0x000B07, 0x000B0B, 0x000B08, 0x000B0C, 0x000B09, 0x000B0E, 0x000B10, 0x000B0F, 0x000B11, 0x000B0D, 0x000B12, 0x000B14, 0x000B16, 0x000B15, 0x000B17, 0x000B13, 0x000B18 },
		{ 0x000B27, 0x000B28, 0x000B2A, 0x000B29, 0x000B2B, 0x000B2C, 0x000B21, 0x000B22, 0x000B24, 0x000B23, 0x000B25, 0x000B26, 0x000B1F, 0x000B20, 0x000B1D, 0x000B1E, 0x000B1C, 0x000B1B },
		{ 0x000B2F, 0x000B30, 0x000B31, 0x000B32, 0x000B33, 0x000B34, 0x000B3A, 0x000B39, 0x000B37, 0x000B38, 0x000B35, 0x000B36, 0x000B40, 0x000B3F, 0x000B3D, 0x000B3E, 0x000B3B, 0x000B3C },
		{ 0x000B43, 0x000B44, 0x000B46, 0x000B45, 0x000B48, 0x000B47, 0x000B4E, 0x000B4D, 0x000B4B, 0x000B4C, 0x000B4A, 0x000B49, 0x000B54, 0x000B53, 0x000B51, 0x000B52, 0x000B50, 0x000B4F },
		{ 0x000B57, 0x000B58, 0x000B5A, 0x000B59, 0x000B5C, 0x000B5B, 0x000B61, 0x000B62, 0x000B5F, 0x000B60, 0x000B5E, 0x000B5D, 0x000B67, 0x000B68, 0x000B65, 0x000B66, 0x000B64, 0x000B63 },
		{ 0x000B78, 0x000B79, 0x000B7B, 0x000B7A, 0x000B7C, 0x000B7D, 0x000B72, 0x000B73, 0x000B75, 0x000B74, 0x000B76, 0x000B77, 0x000B70, 0x000B71, 0x000B6E, 0x000B6F, 0x000B6D, 0x000B6C },
		{ 0x000B90, 0x000B91, 0x000B8E, 0x000B8F, 0x000B8C, 0x000B8D, 0x000B8A, 0x000B8B, 0x000B88, 0x000B89, 0x000B86, 0x000B87, 0x000B84, 0x000B85, 0x000B82, 0x000B83, 0x000B80, 0x000B81 },
	};
	inline constexpr RE::FormID GoldPile[18] = { 0x000B9F, 0x000BA0, 0x000BA2, 0x000BA3, 0x000BA1, 0x000BA4, 0x000B99, 0x000B9A, 0x000B9C, 0x000B9D, 0x000B9B, 0x000B9E, 0x000B97, 0x000B98, 0x000B95, 0x000B96, 0x000B93, 0x000B94 };
	inline constexpr int        kGoldPerPile = 50000;

	// delivery shelf: material lot visuals per shelf position 1..6 (ore controllers, ingot controllers)
	// ebony ingots listed 0x000C20 twice (pos 2 and 4); pos 4 is 0x000C1F
	inline constexpr RE::FormID OreLotVisual[7][6] = {
		{ 0x000BAB, 0x000BAE, 0x000BAF, 0x000BAC, 0x000BAD, 0x000BB0 },
		{ 0x000BB2, 0x000BB3, 0x000BB5, 0x000BB1, 0x000BB4, 0x000BB6 },
		{ 0x000BB8, 0x000BB9, 0x000BBB, 0x000BB7, 0x000BBA, 0x000BBC },
		{ 0x000BBE, 0x000BBF, 0x000BC1, 0x000BBD, 0x000BC0, 0x000BC2 },
		{ 0x000BC8, 0x000BC5, 0x000BC4, 0x000BC7, 0x000BC6, 0x000BC3 },
		{ 0x000BCA, 0x000BCB, 0x000BCD, 0x000BC9, 0x000BCC, 0x000BCE },
		{ 0x000BD3, 0x000BD1, 0x000BCF, 0x000BD4, 0x000BD2, 0x000BD0 },
	};
	inline constexpr RE::FormID IngotLotVisual[7][6] = {
		{ 0x000C02, 0x000C01, 0x000BFE, 0x000C03, 0x000C00, 0x000BFF },
		{ 0x000BF9, 0x000BFB, 0x000BFD, 0x000BFC, 0x000BFA, 0x000BF8 },
		{ 0x000C09, 0x000C07, 0x000C04, 0x000C08, 0x000C06, 0x000C05 },
		{ 0x000C0F, 0x000C0D, 0x000C0B, 0x000C0E, 0x000C0C, 0x000C0A },
		{ 0x000C15, 0x000C13, 0x000C10, 0x000C14, 0x000C12, 0x000C11 },
		{ 0x000C1B, 0x000C19, 0x000C17, 0x000C1A, 0x000C18, 0x000C16 },
		{ 0x000C21, 0x000C20, 0x000C1D, 0x000C1F, 0x000C1E, 0x000C1C },
	};

	// vanilla items (Skyrim.esm)
	inline constexpr RE::FormID OreItem[7] = { 0x071CF3, 0x05ACDB, 0x05ACE2, 0x05ACE0, 0x05ACDD, 0x05ACE1, 0x05ACDC };
	inline constexpr RE::FormID IngotItem[7] = { 0x05ACE4, 0x05AD93, 0x05ADA0, 0x05AD9F, 0x05AD99, 0x05ADA1, 0x05AD9D };

	// old globals (read once to take over an old save; the DLL keeps the worker/mine/stock ones up to date for other mods)
	inline constexpr RE::FormID G_OreStock[7] = { 0x00085D, 0x000862, 0x000863, 0x000860, 0x000861, 0x00085E, 0x00085F };
	inline constexpr RE::FormID G_IngotStock[7] = { 0x00088B, 0x000889, 0x00088F, 0x00088D, 0x00088E, 0x00088C, 0x00088A };
	inline constexpr RE::FormID G_WorkerTotal = 0x00080D, G_WorkerFree = 0x00080C, G_WorkerMax = 0x00080E, G_WorkerResting = 0x000D93,
	                            G_WorkerSearching = 0x000810, G_WorkerMining = 0x000857, G_WorkerSmelting = 0x000888, G_WorkerDelivery = 0x000BE3,
	                            G_WorkerMiningResearch = 0x000870, G_WorkerSmeltResearch = 0x00089A, G_WorkerDeaths = 0x000859;
	inline constexpr RE::FormID G_RestEnd0 = 0x000D7E;  // 20 consecutive
	inline constexpr RE::FormID G_MaxRarity = 0x000811, G_RarityChance = 0x00082B, G_Safety = 0x00085B, G_MaxMiningTime = 0x00085C,
	                            G_MaxWorkers = 0x00085A, G_MaxOreLevel = 0x000CFF, G_MaxAmount = 0x00086A, G_SearchTime = 0x000812,
	                            G_MineSlots = 0x000822, G_ResearchTime = 0x000DA9, G_ResearchDone = 0x000DA7, G_ManagerResearched = 0x000DA8;
	inline constexpr RE::FormID G_SmeltSlotLevel = 0x00089C, G_SmeltTimeLevel = 0x000887, G_SmeltOreUseLevel = 0x000886, G_SmeltDouble = 0x000885;
	inline constexpr RE::FormID G_ManagerHired = 0x000D94, G_ManagerSearch = 0x000D95, G_ManagerSearchOre = 0x000D96, G_ManagerMining = 0x000D9B,
	                            G_ManagerMiningWorkers = 0x000D9C;
	inline constexpr RE::FormID G_MineIsActive[3] = { 0x00081C, 0x00081D, 0x00081E };
	inline constexpr RE::FormID G_MineIsAssignable[3] = { 0x00081B, 0x00081A, 0x000819 };
	inline constexpr RE::FormID G_MineBeingMined[3] = { 0x000816, 0x000817, 0x000818 };
	inline constexpr RE::FormID G_MineOreType[3] = { 0x000815, 0x000814, 0x000813 };
	inline constexpr RE::FormID G_MineAmount[3] = { 0x000821, 0x000820, 0x00081F };
	inline constexpr RE::FormID G_MineWorkers[3] = { 0x0008A5, 0x0008A4, 0x0008A3 };
}
