Scriptname EE_goldsafeupdatescript extends ObjectReference
{Skyrim Mining Company 2.0: company safe. Gold piles follow the safe (SkyrimMiningCompany.dll).}

Event OnItemAdded(Form akBaseItem, Int aiItemCount, ObjectReference akItemReference, ObjectReference akSourceContainer)
	SMC_Native.Tick()
EndEvent

Event OnItemRemoved(Form akBaseItem, Int aiItemCount, ObjectReference akItemReference, ObjectReference akDestContainer)
	SMC_Native.Tick()
EndEvent
