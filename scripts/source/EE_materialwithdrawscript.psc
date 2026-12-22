Scriptname EE_materialwithdrawscript extends ObjectReference
{Skyrim Mining Company 2.0: withdraw ledger - the logic runs in SkyrimMiningCompany.dll.}

Event OnActivate(ObjectReference akActionRef)
	If akActionRef == Game.GetPlayer()
		SMC_Native.Open("withdraw")
	EndIf
EndEvent
