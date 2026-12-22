Scriptname EE_WorkerStatusDebugScript extends ObjectReference
{Skyrim Mining Company 2.0: worker status board - the logic runs in SkyrimMiningCompany.dll.}

Event OnActivate(ObjectReference akActionRef)
	If akActionRef == Game.GetPlayer()
		SMC_Native.Open("workers")
	EndIf
EndEvent
