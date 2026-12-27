// What is special about this game in play.exe: pc/play.cpp of https://github.com/Polarrrris/PortMaster-Ports
static const wchar_t TITLE[] = L"GTA: Vice City", DISC[] = L"GTA: Vice City, American version (SLUS-20552)";
static const char DISC_ID[] = "SLUS_205.52";
static const uint64_t FILES_MB = 2300;
static const wchar_t *const NEEDS[] = { L"data/gta_vc.dat", L"models/gta3.img" };
static const std::vector<std::wstring> IMPORT = { L"gamefiles" };
static bool prepare() { return (fromDisc() || addFiles()) && addSettings(gFolder / L"game/reVC.ini", L"reVC.ini.default", "\nFrameLimiter="); }
static HANDLE
play()
{
	SetEnvironmentVariableW(L"RW_VK_CACHE_DIR", (gFolder / L"cache").c_str());
	return start(L"reVC.exe", {}, L"log.txt", gFolder / L"game");
}
