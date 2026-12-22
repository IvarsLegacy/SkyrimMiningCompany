Scriptname EE_smc_hireworkerscript extends ObjectReference
{Skyrim Mining Company 2.0: hire workers ledger - the logic runs in SkyrimMiningCompany.dll.}

Event OnActivate(ObjectReference akActionRef)
	If akActionRef == Game.GetPlayer()
		SMC_Native.Open("hire")
	EndIf
EndEvent
