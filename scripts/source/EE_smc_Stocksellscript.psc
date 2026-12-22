Scriptname EE_smc_Stocksellscript extends ObjectReference
{Skyrim Mining Company 2.0: sell ledger - the logic runs in SkyrimMiningCompany.dll.}

Event OnActivate(ObjectReference akActionRef)
	If akActionRef == Game.GetPlayer()
		SMC_Native.Open("sell")
	EndIf
EndEvent
