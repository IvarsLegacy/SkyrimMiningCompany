Scriptname SMC_TradeStation extends ObjectReference
{Skyrim Mining Company - Trade & Achievements add-on: ledgers, achievement board and workshop signs. The logic runs in SkyrimMiningCompany.dll.}

String Property Page Auto

Event OnActivate(ObjectReference akActionRef)
	If akActionRef != Game.GetPlayer()
		Return
	EndIf
	If !SMC_Native.HasMenu()
		Debug.MessageBox("Skyrim Mining Company: the company window needs Prisma UI or Magelight UI.")
		Return
	EndIf
	SMC_Native.Open(Page)
EndEvent
