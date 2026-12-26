Scriptname SMC_Native Hidden
{Skyrim Mining Company 2.0 - natives of SkyrimMiningCompany.dll}

; opens the company overview on a page: overview, workers, mines, research, smeltresearch, smelting, stock, manager, buy
Function Open(String page) Global Native
; works through everything that is due (called by the game-time clock)
Function Tick() Global Native
Bool Function IsBought() Global Native
Int Function PurchasePrice() Global Native
; True when Prisma UI or Magelight UI is installed and the company view is ready
Bool Function HasMenu() Global Native
; pays the purchase price (company safe, then purse), gives the key and removes the sign
Bool Function BuyCompany() Global Native
; stations that exist more than once ("mine", "smelter"): the clicked object picks which one
Function OpenAt(String page, ObjectReference akRef) Global Native
; test helper: adds n ore (or ingots) of material 0..6 to the company stock
Function DebugAddStock(Int material, Int n, Bool ingot) Global Native
; test helper: the company acts as if `hours` had passed
Function DebugSkip(Float hours) Global Native
; test: a keydown on the company page ("ArrowDown", "Enter", "Escape" ...)
Function DebugPageKey(String key) Global Native
; test helper (add-on SMC_Trade.esp): shop s (0..4) is owned and has sold n goods
Function DebugShop(Int s, Int n) Global Native
; test helper: all normal research stages done
Function DebugMaxResearch() Global Native

; test helper: n free workers become injured (kind 1) or sick (kind 2)
Function DebugPatients(Int kind, Int n) Global Native

; ---- MCM settings (a flat list; page 0 general, 1 costs and times, 2 prices). Changes go to SkyrimMiningCompany_User.ini.
Int Function SettingCount() Global Native
Int Function SettingPage(Int i) Global Native
String Function SettingLabel(Int i) Global Native
String Function SettingHelp(Int i) Global Native
String Function SettingFormat(Int i) Global Native
Bool Function SettingIsToggle(Int i) Global Native
Bool Function SettingIsMenu(Int i) Global Native
String[] Function SettingChoices(Int i) Global Native
Float Function SettingValue(Int i) Global Native
Float Function SettingDefault(Int i) Global Native
Float Function SettingMin(Int i) Global Native
Float Function SettingMax(Int i) Global Native
Float Function SettingStep(Int i) Global Native
Function SetSetting(Int i, Float value) Global Native
Function ResetSettings() Global Native
