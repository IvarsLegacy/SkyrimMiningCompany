#pragma once
// Company overview (one view, tabs) on Prisma UI or Magelight UI. Without either the activators fall back to a status message box.

namespace SMC::UI
{
	void Init();
	bool Available();
	bool IsOpen();
	void Open(const std::string& tab);  // tab: overview, workers, mines, research, smelting, stock, manager
	void Refresh();                     // re-send the state if the view is open
	std::string StateJson();            // full company state for the view
	std::string StatusText();           // short text for the fallback message box
	void DebugPageKey(const std::string& key);  // test: a keydown on the page (Magelight UI reads the keyboard there)
}
