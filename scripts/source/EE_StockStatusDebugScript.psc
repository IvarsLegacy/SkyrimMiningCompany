Scriptname EE_StockStatusDebugScript extends ObjectReference
{Skyrim Mining Company 2.0: stock board - the logic runs in SkyrimMiningCompany.dll.}

Event OnActivate(ObjectReference akActionRef)
	If akActionRef == Game.GetPlayer()
		SMC_Native.Open("stock")
	EndIf
EndEvent
