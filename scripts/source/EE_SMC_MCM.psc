Scriptname EE_SMC_MCM extends SKI_ConfigBase
{Skyrim Mining Company 2.1: the company runs in SkyrimMiningCompany.dll; its overview is a Prisma UI menu.
The value options come from the DLL (SMC_Native.Setting*), so this script never needs to know them.}

Int optOpen
Int optReset
Int[] optIds      ; MCM option id per shown setting
Int[] optSetting  ; setting index per shown setting
Int optN

Int Function GetVersion()
	Return 5
EndFunction

Function SetPages()
	ModName = "Skyrim Mining Company"
	Pages = New String[4]
	Pages[0] = "Company"
	Pages[1] = "Costs and times"
	Pages[2] = "Prices"
	Pages[3] = "Health"
EndFunction

Event OnConfigInit()
	SetPages()
EndEvent

Event OnConfigOpen()
	SetPages()
EndEvent

Event OnVersionUpdate(Int oldVersion)
	SetPages()
EndEvent

Int Function PageIndex(String a_page)
	If a_page == "Costs and times"
		Return 1
	ElseIf a_page == "Prices"
		Return 2
	ElseIf a_page == "Health"
		Return 3
	EndIf
	Return 0
EndFunction

Event OnPageReset(String a_page)
	optIds = New Int[64]
	optSetting = New Int[64]
	optN = 0
	optOpen = -1
	optReset = -1
	Int page = PageIndex(a_page)
	SetCursorFillMode(TOP_TO_BOTTOM)
	If page == 0
		AddHeaderOption("Skyrim Mining Company 2.1", 0)
		optOpen = AddTextOption("Company overview", "Open", 0)
		AddEmptyOption()
		AddHeaderOption("Options", 0)
	ElseIf page == 1
		AddHeaderOption("Costs and times", 0)
	ElseIf page == 2
		AddHeaderOption("Gold per delivery lot", 0)
	Else
		AddHeaderOption("Meals, medicine, medic, risks", 0)
	EndIf
	Int n = SMC_Native.SettingCount()
	Int i = 0
	While i < n
		If SMC_Native.SettingPage(i) == page && optN < 64
			Int id
			If SMC_Native.SettingIsToggle(i)
				id = AddToggleOption(SMC_Native.SettingLabel(i), SMC_Native.SettingValue(i) > 0.5, 0)
			ElseIf SMC_Native.SettingIsMenu(i)
				id = AddMenuOption(SMC_Native.SettingLabel(i), ChoiceText(i), 0)
			Else
				id = AddSliderOption(SMC_Native.SettingLabel(i), SMC_Native.SettingValue(i), SMC_Native.SettingFormat(i), 0)
			EndIf
			optIds[optN] = id
			optSetting[optN] = i
			optN += 1
		EndIf
		i += 1
	EndWhile
	If page == 0
		AddEmptyOption()
		optReset = AddTextOption("Reset all values", "Reset", 0)
		AddEmptyOption()
		AddTextOption("Everything else: the ledgers and boards in the headquarters.", "", 0)
		AddTextOption("More values: SKSE/Plugins/SkyrimMiningCompany.ini", "", 0)
	EndIf
EndEvent

String Function ChoiceText(Int i)
	String[] c = SMC_Native.SettingChoices(i)
	Int v = SMC_Native.SettingValue(i) as Int
	If v >= 0 && v < c.Length
		Return c[v]
	EndIf
	Return ""
EndFunction

Int Function SettingOf(Int a_option)
	Int k = 0
	While k < optN
		If optIds[k] == a_option
			Return optSetting[k]
		EndIf
		k += 1
	EndWhile
	Return -1
EndFunction

Event OnOptionSelect(Int a_option)
	If a_option == optOpen
		ShowMessage("The company overview opens when you close the menu.", False, "$Accept", "$Cancel")
		SMC_Native.Open("overview")
		Return
	EndIf
	If a_option == optReset
		If ShowMessage("Set every value back to SkyrimMiningCompany.ini?", True, "$Yes", "$No")
			SMC_Native.ResetSettings()
			SetPages()
			ForcePageReset()
		EndIf
		Return
	EndIf
	Int i = SettingOf(a_option)
	If i >= 0 && SMC_Native.SettingIsToggle(i)
		Bool on = SMC_Native.SettingValue(i) < 0.5
		SMC_Native.SetSetting(i, on as Float)
		SetToggleOptionValue(a_option, SMC_Native.SettingValue(i) > 0.5)
	EndIf
EndEvent

Event OnOptionMenuOpen(Int a_option)
	Int i = SettingOf(a_option)
	If i < 0
		Return
	EndIf
	SetMenuDialogOptions(SMC_Native.SettingChoices(i))
	SetMenuDialogStartIndex(SMC_Native.SettingValue(i) as Int)
	SetMenuDialogDefaultIndex(SMC_Native.SettingDefault(i) as Int)
EndEvent

Event OnOptionMenuAccept(Int a_option, Int a_index)
	Int i = SettingOf(a_option)
	If i < 0 || a_index < 0
		Return
	EndIf
	SMC_Native.SetSetting(i, a_index as Float)
	; the language may have changed: page names and all labels
	SetPages()
	ForcePageReset()
EndEvent

Event OnOptionSliderOpen(Int a_option)
	Int i = SettingOf(a_option)
	If i < 0
		Return
	EndIf
	SetSliderDialogStartValue(SMC_Native.SettingValue(i))
	SetSliderDialogDefaultValue(SMC_Native.SettingDefault(i))
	SetSliderDialogRange(SMC_Native.SettingMin(i), SMC_Native.SettingMax(i))
	SetSliderDialogInterval(SMC_Native.SettingStep(i))
EndEvent

Event OnOptionSliderAccept(Int a_option, Float a_value)
	Int i = SettingOf(a_option)
	If i < 0
		Return
	EndIf
	SMC_Native.SetSetting(i, a_value)
	SetSliderOptionValue(a_option, SMC_Native.SettingValue(i), SMC_Native.SettingFormat(i))
EndEvent

Event OnOptionDefault(Int a_option)
	Int i = SettingOf(a_option)
	If i < 0
		Return
	EndIf
	SMC_Native.SetSetting(i, SMC_Native.SettingDefault(i))
	If SMC_Native.SettingIsToggle(i)
		SetToggleOptionValue(a_option, SMC_Native.SettingValue(i) > 0.5)
	ElseIf SMC_Native.SettingIsMenu(i)
		SetPages()
		ForcePageReset()
	Else
		SetSliderOptionValue(a_option, SMC_Native.SettingValue(i), SMC_Native.SettingFormat(i))
	EndIf
EndEvent

Event OnOptionHighlight(Int a_option)
	If a_option == optOpen
		SetInfoText("Shows everything the company does (Prisma UI or Magelight UI), after the journal menu is closed.")
	ElseIf a_option == optReset
		SetInfoText("Every value changed here goes back to SkyrimMiningCompany.ini. Changes are kept in SkyrimMiningCompany_User.ini, for all saves.")
	Else
		Int i = SettingOf(a_option)
		If i >= 0
			SetInfoText(SMC_Native.SettingHelp(i))
		EndIf
	EndIf
EndEvent
