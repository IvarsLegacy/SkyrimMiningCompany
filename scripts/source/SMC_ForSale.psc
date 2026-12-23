Scriptname SMC_ForSale extends ObjectReference
{Skyrim Mining Company: for sale sign (own script name since 2.1.1; EE_forsale is shared with other mods of the original author). Price and purchase: SkyrimMiningCompany.dll.}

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
