Scriptname EE_mineoreinfoscript extends ObjectReference
{Skyrim Mining Company 2.0: mine info board - the logic runs in SkyrimMiningCompany.dll.}

Event OnActivate(ObjectReference akActionRef)
	If akActionRef == Game.GetPlayer()
		SMC_Native.OpenAt("mine", Self)
	EndIf
EndEvent
