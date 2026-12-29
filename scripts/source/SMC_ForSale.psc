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
	; 29.12.: without SkyrimMiningCompany.dll (wrong game version, missing SKSE or Address Library) every native call
	; fails, and the old fallback ended in "You don't have enough." although the player had the gold.
	If SKSE.GetPluginVersion("SkyrimMiningCompany") < 1
		; Debug.MessageBox is dropped while another message box is open (saves from 2.0/2.1.0 still carry the old
		; EE_forsale instance on this sign, which shows its own box first), so wait until it is closed.
		Int tries = 0
		While UI.IsMenuOpen("MessageBoxMenu") && tries < 1200
			Utility.WaitMenuMode(0.25)
			tries += 1
		EndWhile
		Debug.MessageBox("Skyrim Mining Company: the SKSE plugin SkyrimMiningCompany.dll is not loaded, so the company can not be bought.\n\nCheck that SKSE runs and that Address Library for SKSE Plugins matches your game version. Supported: Skyrim 1.5.97, 1.6.x and 1.7.x.")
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
