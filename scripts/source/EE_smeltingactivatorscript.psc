Scriptname EE_smeltingactivatorscript extends ObjectReference
{Skyrim Mining Company 2.0: smelter button - the logic runs in SkyrimMiningCompany.dll.}

Event OnActivate(ObjectReference akActionRef)
	If akActionRef == Game.GetPlayer()
		SMC_Native.OpenAt("smelter", Self)
	EndIf
EndEvent
