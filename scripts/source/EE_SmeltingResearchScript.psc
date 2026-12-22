Scriptname EE_SmeltingResearchScript extends ObjectReference
{Skyrim Mining Company 2.0: smelting research ledger - the logic runs in SkyrimMiningCompany.dll.}

Event OnActivate(ObjectReference akActionRef)
	If akActionRef == Game.GetPlayer()
		SMC_Native.Open("smeltresearch")
	EndIf
EndEvent
