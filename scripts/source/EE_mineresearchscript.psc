Scriptname EE_mineresearchscript extends ObjectReference
{Skyrim Mining Company 2.0: mining research ledger - the logic runs in SkyrimMiningCompany.dll.}

Event OnActivate(ObjectReference akActionRef)
	If akActionRef == Game.GetPlayer()
		SMC_Native.Open("research")
	EndIf
EndEvent
