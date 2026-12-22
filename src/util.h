#pragma once
// Small helpers shared by all parts of Skyrim Mining Company.

namespace SMC
{
	inline constexpr std::string_view kPlugin = "SMC.esp"sv;

	// form of SMC.esp by its local id (lower 24 bits as seen in xEdit / the CK)
	template <class T>
	T* Form(RE::FormID localId)
	{
		auto dh = RE::TESDataHandler::GetSingleton();
		return dh ? dh->LookupForm<T>(localId & 0x00FFFFFF, kPlugin) : nullptr;
	}

	inline RE::TESObjectREFR* Ref(RE::FormID localId) { return Form<RE::TESObjectREFR>(localId); }
	inline RE::Actor*         ActorRef(RE::FormID localId) { return Form<RE::Actor>(localId); }

	// current game time in days (same value as Utility.GetCurrentGameTime())
	inline double g_debugDays = 0.0;  // test helper SMC_Native.DebugSkip: extra days on top of the game clock (never saved)
	inline double Now()
	{
		auto cal = RE::Calendar::GetSingleton();
		return (cal ? static_cast<double>(cal->GetCurrentGameTime()) : 0.0) + g_debugDays;
	}

	// all texts are English
	template <class... A>
	std::string F(std::string_view fmt, const A&... a)
	{
		return std::vformat(fmt, std::make_format_args(a...));
	}

	inline void Notify(const std::string& s) { RE::DebugNotification(s.c_str()); }
	inline void Box(const std::string& s) { RE::DebugMessageBox(s.c_str()); }

	// JSON string escaping for the Prisma view
	inline std::string Esc(std::string_view s)
	{
		std::string o;
		o.reserve(s.size() + 8);
		for (char c : s) {
			if (c == '"' || c == '\\') { o += '\\'; o += c; }
			else if (c == '\n') o += "\\n";
			else if (static_cast<unsigned char>(c) >= 0x20) o += c;
		}
		return o;
	}

	// random numbers (game-independent, seeded once)
	inline std::mt19937& Rng()
	{
		static std::mt19937 r{ std::random_device{}() };
		return r;
	}
	inline int RandInt(int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(Rng()); }
	inline double Rand01() { return std::uniform_real_distribution<double>(0.0, 1.0)(Rng()); }

	inline std::string Gold(std::int64_t v)
	{
		std::string s = std::to_string(v < 0 ? -v : v), o;
		int n = 0;
		for (auto it = s.rbegin(); it != s.rend(); ++it) {
			if (n && n % 3 == 0) o += ',';
			o += *it;
			++n;
		}
		if (v < 0) o += '-';
		std::reverse(o.begin(), o.end());
		return o;
	}
}
