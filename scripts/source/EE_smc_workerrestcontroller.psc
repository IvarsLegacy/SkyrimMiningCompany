Scriptname EE_smc_workerrestcontroller extends ObjectReference
{Skyrim Mining Company 2.0: game-time clock. SkyrimMiningCompany.dll sets it to the next deadline of the company
(rest end, search, mining, research, smelting, delivery); when it fires, the DLL works through everything that is due.}

Function SMCSchedule(Float hours)
	UnregisterForUpdateGameTime()
	If hours < 0.05
		hours = 0.05
	EndIf
	RegisterForSingleUpdateGameTime(hours)
EndFunction

Function SMCUnschedule(Float unused)
	UnregisterForUpdateGameTime()
EndFunction

Event OnUpdateGameTime()
	SMC_Native.Tick()
EndEvent

Event OnUpdate()
	; old version registered real-time updates: nothing to do any more
EndEvent
