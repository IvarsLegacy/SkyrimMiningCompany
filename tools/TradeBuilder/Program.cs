// TradeBuilder - builds SMC_Trade.esp (add-on "Trade & Achievements" of Skyrim Mining Company) from vanilla templates.
if (args.Length > 0 && args[0].StartsWith("--")) return Query.Run(args);
if (args.Length == 3) return Build.Run(args[0], args[1], args[2]);
Console.WriteLine("usage: TradeBuilder --find|--cell ...  or  TradeBuilder <Data> <out folder> <trade.json>");
return 1;
