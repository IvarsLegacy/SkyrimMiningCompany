Scriptname EE_forsale extends ObjectReference
{Skyrim Mining Company 2.0: for sale sign. Price and purchase: SkyrimMiningCompany.dll (ini: [Company] PurchasePrice).}

Key Property HouseKey01 Auto
MiscObject Property Gold001 Auto
Int Property Cost Auto
Message Property MainMenu Auto
Message Property Nope Auto
Message Property Sold Auto

Event OnActivate(ObjectReference akActionRef)
	If akActionRef != Game.GetPlayer()
		Return
	EndIf
	If SMC_Native.HasMenu()
		SMC_Native.Open("buy")
	ElseIf MainMenu.Show() == 0
		If !SMC_Native.BuyCompany()
			Nope.Show()
		EndIf
	EndIf
EndEvent
