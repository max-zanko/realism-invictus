// smcpoc: New implementation file; see comment in header.
#include "CvGameCoreDLL.h"
#include "SelfMod.h"


// OpenCiv4's headless host has no original Win32 executable, window, or D3D9
// renderer. Keep RI's original-game hooks available only in the Win32 build.
#ifdef OPENCIV4

Civ4BeyondSwordMods::Civ4BeyondSwordMods()
	: m_bPlotIndicatorSizePatched(false), m_iPlotHelpMaxIndividualUnits(15)
{
}

void Civ4BeyondSwordMods::patchPlotIndicatorSize() {}
void Civ4BeyondSwordMods::patchAirMissionFigureOpacity() {}
void Civ4BeyondSwordMods::patchBuildingRenderLayer() {}
void Civ4BeyondSwordMods::refreshPlotHelp() {}
void Civ4BeyondSwordMods::patchCityBucket() {}
void Civ4BeyondSwordMods::patchFlagArtKey() {}
void Civ4BeyondSwordMods::patchBridgeRouteType() {}
void Civ4BeyondSwordMods::patchWASDScroll() {}
void Civ4BeyondSwordMods::patchTableRowHeight() {}
void Civ4BeyondSwordMods::patchCityBillboardWidth() {}
void Civ4BeyondSwordMods::applyGameFontSizePaths() {}
void Civ4BeyondSwordMods::patchSetupScreenSize() {}
void Civ4BeyondSwordMods::patchWorldPickerSize() {}
void Civ4BeyondSwordMods::patchMessageBullet() {}
void Civ4BeyondSwordMods::patchDiploScreenSize() {}
void Civ4BeyondSwordMods::patchCameraMaxDistance() {}
void Civ4BeyondSwordMods::patchPediaAmphibModelOrder() {}
void Civ4BeyondSwordMods::patchWallOutline() {}
void Civ4BeyondSwordMods::patchAqueductSource() {}
void Civ4BeyondSwordMods::patchLSystemPlotJitter() {}
void Civ4BeyondSwordMods::patchLSystemCropAreaOffset() {}
void Civ4BeyondSwordMods::patchFlagLeaderBadge() {}

void Civ4BeyondSwordMods::setWarFlagKey(bool) {}
void Civ4BeyondSwordMods::setUIFlagKey(bool) {}
void Civ4BeyondSwordMods::setPlotIndicatorBounds(int, int, int, int, int, int) {}

int readActiveThemeFontIndex() { return 1; }
// Retail BUG settings are unavailable in this port, so use the default mode.
int readColourVisionMode() { return 0; }

namespace smc
{
	Civ4BeyondSwordMods BtS_EXE;
	bool g_bInSaveLoad = false;

	int getExeVersion() { return 0; }
	int getDLLLinkTime() { return 0; }
	void updateTurnLogPlacement() {}
	void wallNoteBuildingArt(CvCity const*, int) {}
	void wallUpdateGateWonders() {}
	void clearTextureCaches() {}
	void beginLoadPacing() {}
	void endLoadPacing() {}
}

#else
#include "CvArtFileMgr.h" // MOD - RI - Per-font-size GameFont
#include "CvInfos.h"
#include "CvDLLInterfaceIFaceBase.h"
#include "CvDLLEngineIFaceBase.h" // MOD - RI - Wall Outline Smoothing (GetHeightmapZ)
#include "WallRouteFootprints.h" // MOD - RI - Wall Outline Smoothing (gate road footprints)
#include "CvBugOptions.h"	// getBugOptionINT — render tuning read from BUG options
// This should arguably go in CvGameCoreDLL.h instead ...
#include <algorithm>
#include <cfloat> // MOD - RI - Wall Outline Smoothing (FLT_MAX)
#include <cstdarg> // MOD - RI - SelfMod shared primitives (smcLog)
#include <map>
#include <vector>
// ... and this in FAssert.h, but let's try to keep our changes local. */
#define FErrorMsg(msg) FAssertMsg(false, msg)

// MOD - START - RI - Runtime-patch kill switches
/*	Blanket and per-hook disables for SelfMod's runtime memory patches, read once
	from GlobalDefines (every switch defaults to 0 = patch applied, so the shipping
	behaviour is unchanged unless a user opts in). The reads are cached: they run at
	HUD cadence (setUIFlagKey) as well as at load, and the value cannot change within
	a session. GlobalDefines load well before the earliest patch site
	(patchSetupScreenSize, XML post-load) and independently of whether a game exists,
	so the reads are safe at the front-end too.

	  DISABLE_MEMORY_PATCHES        - master safety valve: skips every byte patch,
	                                  the D3D9 vtable hooks, and the window subclass.
	  DISABLE_D3D9_RENDER_HOOKS     - skips only the D3D9 device-vtable hooks.
	  DISABLE_WASD_WINDOW_SUBCLASS  - skips only the game-window subclass.

	The two granular switches exist so the persistent hooks (the exit-to-menu CTD
	suspects) can be A/B-tested independently while the harmless one-time byte patches
	stay on. Read via the default-taking getDefineINT overload, so a missing key just
	reads 0 (patch on) with no assert. */
namespace {
	bool memoryPatchesDisabled()
	{
		static int s_iCache = -1;
		if (s_iCache < 0)
			s_iCache = (GC.getDefineINT("DISABLE_MEMORY_PATCHES", 0) != 0) ? 1 : 0;
		return s_iCache != 0;
	}
	bool d3d9RenderHooksDisabled()
	{
		static int s_iCache = -1;
		if (s_iCache < 0)
			s_iCache = (memoryPatchesDisabled()
					|| GC.getDefineINT("DISABLE_D3D9_RENDER_HOOKS", 0) != 0) ? 1 : 0;
		return s_iCache != 0;
	}
	bool wasdWindowSubclassDisabled()
	{
		static int s_iCache = -1;
		if (s_iCache < 0)
			s_iCache = (memoryPatchesDisabled()
					|| GC.getDefineINT("DISABLE_WASD_WINDOW_SUBCLASS", 0) != 0) ? 1 : 0;
		return s_iCache != 0;
	}
}
// MOD - END - RI - Runtime-patch kill switches

// MOD - START - RI - Dynamic mod name
/*	The mod name as Python knows it: modName in Assets\Python\Components\CvModName.py. BUG names the
	user settings folder after it, and the installer renames Resource\Themes\<name> to match, so the DLL
	must use the same value (release installs are "Realism Invictus" by default, SVN is "Realism").
	Read from the file because callers run before Python is up. Falls back to "Realism". */
static std::string const& getPythonModName()
{
	static std::string s_sName;
	if (!s_sName.empty())
		return s_sName;
	static std::string const s_sDefault = "Realism";
	char const* pszMod = gDLL->getModName(true);
	if (pszMod == NULL || pszMod[0] == '\0')
		return s_sDefault; // too early; not cached, so a later call retries
	std::string sPath = pszMod;
	char const cLast = sPath[sPath.size() - 1];
	if (cLast != '\\' && cLast != '/')
		sPath += '\\';
	sPath += "Assets\\Python\\Components\\CvModName.py";
	FILE* f = fopen(sPath.c_str(), "r");
	if (f != NULL)
	{
		char szLine[512];
		while (fgets(szLine, sizeof(szLine), f) != NULL)
		{
			// modName = "<name>" at the start of a line
			if (strncmp(szLine, "modName", 7) != 0)
				continue;
			char const* pStart = strchr(szLine, '"');
			char const* pEnd = (pStart != NULL ? strchr(pStart + 1, '"') : NULL);
			if (pEnd != NULL)
				s_sName.assign(pStart + 1, pEnd);
			break;
		}
		fclose(f);
	}
	if (s_sName.empty())
		s_sName = s_sDefault;
	return s_sName;
}

/*	Appends the active theme file's path below the mod root to sPath (which ends in a slash). */
static void appendActiveThemePath(std::string& sPath)
{
	sPath += "Resource\\Themes\\";
	sPath += getPythonModName();
	sPath += "\\Civ4Theme_Common_Active.thm";
}
// MOD - END - RI - Dynamic mod name

// MOD - START - RI - BUG settings INI reader (shared)
/*	Reads a BUG settings INI (<My Documents>\My Games\Beyond the Sword\<modName>\Settings\<szFile>) into a
	key->value map, for settings the DLL needs before BUG's Python option store is up (front-end, startup
	patches). Sections and comments are ignored. Same caveats as before: app folder hardcoded,
	CvAltRoot not honoured; a missing file leaves the map empty so callers use their defaults.
	Factored out of readRenderIni (render tuning), which now calls it. */
// MOD - START - RI - Turn Log Placement
/*	Builds <My Documents>\My Games\Beyond the Sword\<modName>\Settings\<szFile> into szPath (cap
	chars). False if My Documents can't be resolved. Shared by readBugSettingsIni and the
	DLL-owned Realism Window Placement.ini (see TurnLogPlacement). */
static bool getRealismSettingsPath(const char* szFile, char* szPath, int iCap)
{
	typedef HRESULT (__stdcall *FN_SHGetFolderPathA)(HWND, int, HANDLE, DWORD, char*);
	HMODULE hShell = LoadLibraryA("shell32.dll");
	if (!hShell) return false;
	FN_SHGetFolderPathA pGet = reinterpret_cast<FN_SHGetFolderPathA>(
		GetProcAddress(hShell, "SHGetFolderPathA"));
	char docs[MAX_PATH]; docs[0] = 0;
	// CSIDL_PERSONAL = 0x0005 (My Documents); SHGFP_TYPE_CURRENT = 0.
	bool bGot = (pGet && pGet(NULL, 0x0005, NULL, 0, docs) >= 0 && docs[0]);
	FreeLibrary(hShell);
	if (!bGot) return false;

	_snprintf(szPath, iCap - 1,
		"%s\\My Games\\Beyond the Sword\\%s\\Settings\\%s", docs,
		getPythonModName().c_str(), szFile); // MOD - RI - Dynamic mod name
	szPath[iCap - 1] = 0;
	return true;
}
// MOD - END - RI - Turn Log Placement

static void readBugSettingsIni(const char* szFile, std::map<CvString, CvString>& out)
{
	char path[MAX_PATH * 2];
	if (!getRealismSettingsPath(szFile, path, sizeof(path))) return; // MOD - RI - Turn Log Placement

	FILE* fp = fopen(path, "r");
	if (!fp) return;
	char line[512];
	while (fgets(line, sizeof(line), fp))
	{
		char* p = line;
		while (*p == ' ' || *p == '\t') ++p;
		if (*p == '#' || *p == '[' || *p == '\r' || *p == '\n' || *p == 0) continue;
		char* eq = strchr(p, '=');
		if (!eq) continue;
		// key = trim(left), val = trim(right)
		char* kEnd = eq;
		while (kEnd > p && (kEnd[-1] == ' ' || kEnd[-1] == '\t')) --kEnd;
		char* v = eq + 1;
		while (*v == ' ' || *v == '\t') ++v;
		char* vEnd = v + strlen(v);
		while (vEnd > v && (vEnd[-1] == ' ' || vEnd[-1] == '\t' ||
			vEnd[-1] == '\r' || vEnd[-1] == '\n')) --vEnd;
		*kEnd = 0; *vEnd = 0;
		out[CvString(p)] = CvString(v);
	}
	fclose(fp);
}
// MOD - END - RI - BUG settings INI reader (shared)

Civ4BeyondSwordMods::Civ4BeyondSwordMods()
	: m_bPlotIndicatorSizePatched(false)
	, m_bAirMissionOpacityPatched(false)
	, m_bBuildingRenderLayerPatched(false)
	, m_pPlotHelpWidthOperand(NULL)
	, m_iPlotHelpMaxIndividualUnits(15) // default matches former GlobalDefines value
	, m_bCityBucketPatched(false)
	, m_bFlagArtKeyPatched(false)
	, m_bBridgeRouteTypePatched(false)
	, m_bWASDScrollPatched(false)
	, m_bTableRowHeightPatched(false)
	, m_bCityBillboardWidthPatched(false) // MOD - RI - City Billboard Width
	, m_pToolTipWidthOperand(NULL)
	, m_pEventMessageWidthOperand(NULL) // MOD - RI - recent-events message width
	, m_pEventMessageSetWrap(NULL) // MOD - RI - recent-events message width
	, m_uiEventMessageCtrlVtable(0) // MOD - RI - recent-events message width
	, m_bEventMessageLiveWarned(false) // MOD - RI - recent-events message width
	, m_pPopupXMarginOperand(NULL)
	, m_pPopupHeaderFontOperand(NULL)
	, m_pPopupContentReserveOperand(NULL)
	, m_bPopupMarginCavePatched(false)
	, m_bPopupMarginCaveFailed(false)
	, m_bPopupHeaderWrapCavePatched(false)
	, m_bPopupHeaderWrapCaveFailed(false)
	, m_pSetupSizeWidthOperand(NULL)
	, m_bWorldPickerPatched(false)
	, m_bMessageBulletPatched(false)
	, m_bCameraMaxDistancePatched(false) // MOD - RI - Map-centering camera distance
	, m_bPediaAmphibModelOrderPatched(false) // MOD - RI - Pedia coastal model order
	, m_bWallOutlinePatched(false) // MOD - RI - Wall Outline Smoothing
	, m_bAqueductSourcePatched(false) // MOD - RI - Aqueduct Same Area
	, m_bLSystemPlotJitterPatched(false) // MOD - RI - Farm growth jitter
	, m_bLSystemCropAreaOffsetPatched(false) // MOD - RI - Farm growth offset
	, m_bFlagLeaderBadgePatched(false) // MOD - RI - Griot flag badge
	, m_bPlotIndicatorBoundsPatched(false) // MOD - RI - Plot Indicator Bounds
{
}

Civ4BeyondSwordMods smc::BtS_EXE;
bool smc::g_bInSaveLoad = false;

/*	One mutable buffer per era.  After patchFlagArtKey() succeeds the EXE's
	era-selector function reads from these buffers instead of its own .rdata
	literals, so setWarFlagKey() can swap all three on the fly. */
static char g_flagArtAncient[64]  = "ART_UNITGROUP_FLAG_ANCIENT";
static char g_flagArtMedieval[64] = "ART_UNITGROUP_FLAG_MEDIEVAL";
static char g_flagArtModern[64]   = "ART_UNITGROUP_FLAG_MODERN";

/*	One 64-byte art-key buffer per route type (indices match CIV4RouteInfos.xml).
	FUN_005f89a0 reads through g_pBridgeArtKey, which code caves in FUN_005f8ef0
	update to point at the right row before each bridge NIF lookup. */
static char g_bridgeArtKeys[7][64] = {
	"WOOD_BRIDGE",      // 0  ROUTE_PLACEHOLDER (dummy route; z-fight fix)
	"WOOD_BRIDGE",      // 1  ROUTE_TRACK
	"WOOD_BRIDGE",      // 2  ROUTE_ROAD
	"ROUTE_BRIDGE",     // 3  ROUTE_PAVED
	"RAILROAD_BRIDGE",  // 4  ROUTE_RAILROAD
	"AUTO_BRIDGE",      // 5  ROUTE_RAILROAD_ELECTRIC
	"AB_BRIDGE",        // 6  ROUTE_MODERN_ROAD
};
static char* g_pBridgeArtKey = g_bridgeArtKeys[0];

// MOD - START - RI - Bridge art rebuild
/*	Called from the FUN_005f9280 match cave: an existing bridge is reused only if the art
	key it was built with (its g_bridgeArtKeys row, stamped at +0x7D) reads the same as the
	key for the route now on that edge. Rows sharing text (WOOD_BRIDGE) count as equal. */
static int __stdcall bridgeArtKeyMatches(int iStoredRow)
{
	if (iStoredRow < 0 || iStoredRow >= (int)ARRAYSIZE(g_bridgeArtKeys))
		return 0;
	return strcmp(g_bridgeArtKeys[iStoredRow], g_pBridgeArtKey) == 0;
}
// MOD - END - RI - Bridge art rebuild

/*	Detected BtS EXE variant: 0 = not detected / unrecognised, 1 = V1 (GoG /
	non-Steam BtS 3.19), 2 = V2 (Steam / beta Steam).  Written only by
	detectExeVersion() below; consumers (FlagArtKeyPatch, BridgeRouteTypePatch,
	getD3DDevice) call that instead of reading this directly, so no run-order
	contract exists between them. */
static int g_iExeVersion = 0;

/*	True if [pAddr, pAddr+uiSize) lies in committed memory whose protection
	matches uiProtectMask (a combination of PAGE_* constants). Guards accesses
	at hardcoded addresses that may not be mapped — or not writable — in
	unrecognized EXE variants; probing those blindly crashes instead of letting
	a patch skip gracefully. */
static bool memHasProtection(void const* pAddr, SIZE_T uiSize, DWORD uiProtectMask)
{
	byte const* p = static_cast<byte const*>(pAddr);
	byte const* const pEnd = p + uiSize;
	while (p < pEnd)
	{
		MEMORY_BASIC_INFORMATION mbi;
		if (VirtualQuery(p, &mbi, sizeof(mbi)) != sizeof(mbi))
			return false;
		if (mbi.State != MEM_COMMIT || (mbi.Protect & PAGE_GUARD) != 0 ||
			(mbi.Protect & uiProtectMask) == 0)
		{
			return false;
		}
		p = static_cast<byte const*>(mbi.BaseAddress) + mbi.RegionSize;
	}
	return true;
}

static bool isReadableMem(void const* pAddr, SIZE_T uiSize)
{
	return memHasProtection(pAddr, uiSize,
			PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY |
			PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY);
}

static bool isWritableMem(void const* pAddr, SIZE_T uiSize)
{
	return memHasProtection(pAddr, uiSize,
			PAGE_READWRITE | PAGE_WRITECOPY |
			PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY);
}

// MOD - START - RI - SelfMod shared primitives
/*	printf-style line into SelfMod.log. A message with a literal '%' must go
	through "%s" or escape it. */
static void smcLog(char const* szFormat, ...)
{
	char szMsg[512];
	va_list args;
	va_start(args, szFormat);
	_vsnprintf(szMsg, sizeof(szMsg) - 1, szFormat, args);
	va_end(args);
	szMsg[sizeof(szMsg) - 1] = '\0';
	gDLL->logMsg("SelfMod.log", szMsg);
}

/*	Copies n bytes over EXE memory: unprotects, writes, restores the previous
	protection at once, flushes. False (nothing written) if the unprotect fails. */
static bool smcWrite(void* pDest, void const* pSrc, SIZE_T n)
{
	DWORD uiOldProtect;
	if (VirtualProtect(pDest, n, PAGE_EXECUTE_READWRITE, &uiOldProtect) == 0)
		return false;
	memcpy(pDest, pSrc, n);
	DWORD uiDummy;
	VirtualProtect(pDest, n, uiOldProtect, &uiDummy);
	FlushInstructionCache(GetCurrentProcess(), pDest, n);
	return true;
}

template<typename T>
static bool smcWriteValue(void* pDest, T const& kVal)
{
	return smcWrite(pDest, &kVal, sizeof(T));
}

/*	Byte-pattern utilities for locating patch sites. aMask: 0xFF = byte must
	match, 0x00 = wildcard (version-dependent immediates/displacements);
	NULL = every byte must match. */
static bool matchBytes(byte const* p, byte const* aPattern, byte const* aMask, int n)
{
	for (int i = 0; i < n; i++)
	{
		if ((aMask == NULL || aMask[i] != 0) && p[i] != aPattern[i])
			return false;
	}
	return true;
}
// First masked match in [pStart, pEnd - n], or NULL.
static byte* findBytes(byte* pStart, byte* pEnd,
	byte const* aPattern, byte const* aMask, int n)
{
	for (byte* p = pStart; p + n <= pEnd; p++)
	{
		if (matchBytes(p, aPattern, aMask, n))
			return p;
	}
	return NULL;
}

/*	Finds a code/data site. Tries each known address in order (index 0 = V1,
	1 = V2), then, if iScanRange > 0, scans that far either side of aKnown[0].
	Every read is guarded, so an unrecognised EXE yields NULL instead of a crash.
	*pszHow receives the wording the patches log. */
static byte* smcLocate(byte const* aPattern, byte const* aMask, int n,
	DWORD const* aKnown, int iKnown, int iScanRange, char const** pszHow = NULL)
{
	for (int i = 0; i < iKnown; i++)
	{
		byte* const p = reinterpret_cast<byte*>(aKnown[i]);
		if (isReadableMem(p, n) && matchBytes(p, aPattern, aMask, n))
		{
			if (pszHow != NULL)
				*pszHow = (i == 0 ? "V1 site validated" : "V2 site validated");
			return p;
		}
	}
	if (iKnown <= 0 || iScanRange <= 0)
		return NULL;
	byte* const pCentre = reinterpret_cast<byte*>(aKnown[0]);
	byte* const pImage = reinterpret_cast<byte*>(GetModuleHandle(NULL));
	byte* const pStart = std::max(pImage + 0x1000, pCentre - iScanRange);
	byte* const pEnd = pCentre + iScanRange;
	if (pEnd <= pStart || !isReadableMem(pStart, static_cast<SIZE_T>(pEnd - pStart)))
		return NULL;
	if (pszHow != NULL)
		*pszHow = "pattern search";
	return findBytes(pStart, pEnd, aPattern, aMask, n);
}

/*	Builds a code cave and hooks it in. rel() takes the absolute target and
	works out the rel32 itself, for JMP/CALL and for 0F 8x conditional jumps.
	The cave is never freed once installed. */
class SmcCave
{
public:
	explicit SmcCave(int iCapacity = 64) : m_iSize(0), m_iCapacity(iCapacity), m_bOverflow(false)
	{
		m_pBase = reinterpret_cast<byte*>(VirtualAlloc(NULL, iCapacity,
				MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
	}
	bool ok() const { return m_pBase != NULL && !m_bOverflow; }
	byte* base() const { return m_pBase; }
	int size() const { return m_iSize; }

	SmcCave& op(byte a) { put(&a, 1); return *this; }
	SmcCave& op(byte a, byte b) { return op(a).op(b); }
	SmcCave& op(byte a, byte b, byte c) { return op(a).op(b).op(c); }
	SmcCave& op(byte a, byte b, byte c, byte d) { return op(a).op(b).op(c).op(d); }
	SmcCave& imm32(DWORD ui) { put(&ui, 4); return *this; }
	SmcCave& rel(void const* pTarget)
	{
		INT32 const iRel = (m_pBase == NULL ? 0 : static_cast<INT32>(
				static_cast<byte const*>(pTarget) - (m_pBase + m_iSize + 4)));
		put(&iRel, 4);
		return *this;
	}
	SmcCave& jmp(void const* pTarget) { return op(0xE9).rel(pTarget); }
	SmcCave& call(void const* pTarget) { return op(0xE8).rel(pTarget); }

	/*	Overwrites iSiteBytes (5..16, whole instructions) at pSite with a JMP to
		the cave plus NOP padding. On failure the cave is released. */
	bool install(byte* pSite, int iSiteBytes)
	{
		byte aJmp[16];
		if (ok() && iSiteBytes >= 5 && iSiteBytes <= (int)sizeof(aJmp))
		{
			INT32 const iRel = static_cast<INT32>(m_pBase - (pSite + 5));
			aJmp[0] = 0xE9;
			memcpy(aJmp + 1, &iRel, 4);
			memset(aJmp + 5, 0x90, iSiteBytes - 5);
			FlushInstructionCache(GetCurrentProcess(), m_pBase, m_iSize);
			if (smcWrite(pSite, aJmp, iSiteBytes))
				return true;
		}
		if (m_pBase != NULL)
			VirtualFree(m_pBase, 0, MEM_RELEASE);
		m_pBase = NULL;
		return false;
	}

private:
	void put(void const* pSrc, int n)
	{
		if (m_pBase == NULL || m_iSize + n > m_iCapacity)
		{
			m_bOverflow = true;
			return;
		}
		memcpy(m_pBase + m_iSize, pSrc, n);
		m_iSize += n;
	}
	byte* m_pBase;
	int m_iSize;
	int m_iCapacity;
	bool m_bOverflow;
};
// MOD - END - RI - SelfMod shared primitives

/*	Detects the BtS 3.19 EXE variant (latched after the first call). The
	discriminator is the era-selector function's MEDIEVAL flag-art xref (see
	FlagArtKeyPatch): a PUSH imm32 whose operand is the .rdata address of the
	"ART_UNITGROUP_FLAG_MEDIEVAL" literal — distinct per variant and a cheap
	fingerprint of the whole code layout. The readability guards matter for
	binaries that aren't the game EXE at all (e.g. PitBoss), where these
	addresses may not even be mapped. */
static int detectExeVersion()
{
	static bool bDetectionDone = false;
	if (bDetectionDone)
		return g_iExeVersion;
	bDetectionDone = true;
	// V1 (GoG / non-Steam 3.19): PUSH 0x00CA9638 at 0x006020AC
	// V2 (Steam / beta Steam):   PUSH 0x00C4C678 at 0x00601EEC
	byte const* const p1 = reinterpret_cast<byte const*>(0x006020AC);
	byte const* const p2 = reinterpret_cast<byte const*>(0x00601EEC);
	if (isReadableMem(p1, 5) && p1[0] == 0x68 &&
		*reinterpret_cast<DWORD const*>(p1 + 1) == 0x00CA9638u)
	{
		g_iExeVersion = 1;
	}
	else if (isReadableMem(p2, 5) && p2[0] == 0x68 &&
		*reinterpret_cast<DWORD const*>(p2 + 1) == 0x00C4C678u)
	{
		g_iExeVersion = 2;
	}
	else
	{
		smcLog(
			"detectExeVersion: EXE not recognised (neither V1 nor V2)");
		return 0;
	}
	smcLog("detectExeVersion: V%d", g_iExeVersion);
	return g_iExeVersion;
}

// MOD - START - RI - Bug Report
int smc::getExeVersion()
{
	return detectExeVersion();
}

// Linker-provided symbol at this module's load address (its IMAGE_DOS_HEADER).
EXTERN_C IMAGE_DOS_HEADER __ImageBase;

int smc::getDLLLinkTime()
{
	IMAGE_NT_HEADERS const* pNTHeaders = reinterpret_cast<IMAGE_NT_HEADERS const*>(
			reinterpret_cast<byte const*>(&__ImageBase) + __ImageBase.e_lfanew);
	return (int)pNTHeaders->FileHeader.TimeDateStamp;
}
// MOD - END - RI - Bug Report

// MOD - START - RI - table row-height rescale (revives the engine's dead setTableRowHeight)
/*	The engine's setTableRowHeight (0x004EA190) is a half-implemented stub that
	drops its height arg, so table rows are stuck at a fixed, font-independent 24 -
	they overflow at large UI fonts and waste space at small ones. We detour it to
	rewrite each row's inline height (stored in the control's row array at +0x1a8).
	Python drives it: screen.setTableRowHeight(szTableName, iMatchHeight, iNewHeight)
	rewrites every row whose height == iMatchHeight to iNewHeight (see RIUIScale.
	applyTableRowHeight). g_pfnTableLookup below is set by TableRowHeightPatch::apply()
	for the matching EXE variant; the vtable guard self-calibrates at runtime. */
// VC7.1 rejects __thiscall in a typedef ("reserved for future use"), so emulate
// it with __fastcall + a dummy EDX arg: container -> ECX, EDX ignored, szName on
// the stack, callee cleanup - identical to the __thiscall FUN_005745b0 expects.
typedef int* (__fastcall *SmcTableLookupFn)(void* container, void* edxDummy, void* szNameStdString);
static SmcTableLookupFn g_pfnTableLookup = NULL;   // FUN_005745b0 (look up table by name)
static const void*      g_pTableCtrlVtbl = NULL;   // table-control vtable (self-calibrated at runtime)

/*	Reached via a JMP over the dead setTableRowHeight (__thiscall this/szName/iRow/
	iHeight, RET 0xc). __fastcall matches that ABI: ECX=this, a dummy EDX, then the
	three stack args with callee cleanup - so the RET 0xc still balances the stack.
	Repurposed args: iMatchHeight = the current per-row height to match, iNewHeight =
	its replacement. Rewrites every row still at iMatchHeight. The vtable check
	guarantees pTable is our table-control class, so its +0x1a8 row array is valid. */
void __fastcall smcSetTableRowHeights(void* pThis, void* /*edxDummy*/,
	void* szName, int iMatchHeight, int iNewHeight)
{
	__try
	{
		if (g_pfnTableLookup == NULL)
			return;
		void** ppIface = *reinterpret_cast<void***>(pThis);      // EAX = *this
		if (ppIface == NULL)
			return;
		void* pContainer = *reinterpret_cast<void**>(ppIface);   // ECX = *EAX
		int* pTable = g_pfnTableLookup(pContainer, NULL, szName);
		if (pTable == NULL)
			return;
		void const* pVtbl = *reinterpret_cast<void const**>(pTable);
		// Self-calibrate the table-control vtable from the first table we resolve
		// (callers only ever pass real table names), then require it thereafter. Keeps
		// the guard without hardcoding the vtable per EXE variant - it's whatever this
		// build uses, so both variants work with only the lookup address filled in.
		if (g_pTableCtrlVtbl == NULL)
			g_pTableCtrlVtbl = pVtbl;
		else if (pVtbl != g_pTableCtrlVtbl)
			return;                                              // different widget class
		// Rows live inline in the array pointed to at object +0x1a8 (a [begin..end)
		// vector); each keeps its own height. Rewrite the ones still at iMatchHeight.
		int* pBegin = reinterpret_cast<int*>(pTable[0x1a8 / 4]);
		int* pEnd   = reinterpret_cast<int*>(pTable[0x1ac / 4]);
		SIZE_T uiSpan = (pEnd > pBegin) ? (SIZE_T)((char*)pEnd - (char*)pBegin) : 0;
		if (uiSpan == 0 || uiSpan >= 0x100000 || !isWritableMem(pBegin, uiSpan))
			return;
		for (int* p = pBegin; p < pEnd; p++)
			if (*p == iMatchHeight)
				*p = iNewHeight;
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		// A bad lookup or unmapped row array just no-ops; never crash the game.
	}
}
// MOD - END - RI

namespace
{
/*	This class seems like an elegant way of ensuring that virtual memory protections
	are restored at the end */
class RuntimePatch : boost::noncopyable
{
public:
	virtual ~RuntimePatch() { restorePageProtections(); }
	virtual void apply()=0;

protected:
	bool unprotectPage(LPVOID pAddress, SIZE_T uiSize,
		DWORD ulNewProtect = PAGE_EXECUTE_READWRITE)
	{
		/*	Getting a segmentation fault when writing to the text segment under
			Win 8.1. Probably the same on all Windows versions that anyone still uses.
			Need to unprotect the virtual memory page first. Let's hope that this
			long outdated version of VirtualProtect from WinBase.h (nowadays located
			in Memoryapi.h) will still do the trick on recent Win versions. */
		DWORD uiOldProtect; // I get PAGE_EXECUTE_READ here
		if (VirtualProtect(pAddress,
			/*	Will affect an entire page, not just the few bytes we need. Through
				SYSTEM_INFO sysInfo; GetSystemInfo(&sysInfo); sysInfo.dwPageSize;
				I see a page size of 4 KB. */
			uiSize, ulNewProtect, &uiOldProtect) == 0)
		{
			FErrorMsg("Failed to unprotect memory for runtime patch");
			return false;
		}
		/*	A check at VirusTotal.com makes me hopeful that merely calling
			VirtualProtect in some capacity won't make our DLL suspicious to
			static virus scans. To make issues with analyses of runtime memory
			less likely - and to restore protections against accidental memory
			accesses by other parts of the DLL - let's remember what protections
			we've changed and revert them asap. */
		m_aPageProtections.push_back(PageProtection(pAddress, uiSize, uiOldProtect));
		return true;
	}

private:
	struct PageProtection
	{
		PageProtection(LPVOID pAddress, SIZE_T uiSize, DWORD uiProtect)
			:	m_pAddress(pAddress), m_uiSize(uiSize), m_uiProtect(uiProtect) {}
		LPVOID m_pAddress;
		SIZE_T m_uiSize;
		DWORD m_uiProtect;
	};
	std::vector<PageProtection> m_aPageProtections;
	void restorePageProtections()
	{
		for (size_t i = 0; i < m_aPageProtections.size(); i++)
		{
			DWORD uiDummy;
		#ifdef FASSERT_ENABLE
			int iSuccess =
		#endif
			 VirtualProtect(m_aPageProtections[i].m_pAddress, m_aPageProtections[i].m_uiSize,
					m_aPageProtections[i].m_uiProtect, &uiDummy);
			FAssertMsg(iSuccess != 0, "Failed to restore memory protection");
		}
	}
};

class PlotIndicatorSizePatch : RuntimePatch
{
public:
	PlotIndicatorSizePatch(int iScreenHeight) : m_iScreenHeight(iScreenHeight) {}
	void apply() // override
	{
		/*	Cache (Performance probably no concern, but best not to fiddle
			with memory protections unnecessarily.) */
		static PlotIndicatorSize ffMostRecentBaseSize;

		/*	Size values for plot indicators shown onscreen and offscreen that are
			hardcoded in the EXE. These go through a bunch of calculations,
			only part of which I've located in the debugger. Essentially,
			there appears to be an adjustment proportional to the screen height. */
		PlotIndicatorSize ffBaseSize(48, 96);
		bool bAdjustToFoV = true;
		bool bAdjustToRes = false;
	#ifdef BUG_OPTIONS
		{
			int iUserChoice = BUGOption::getValue("MainInterface__PlotIndicatorSize");
			switch (iUserChoice)
			{
			case 0: ffBaseSize.onScreen -= 2; break; // "automatic" behavior
			case 1: std::swap(bAdjustToFoV, bAdjustToRes); break; // BtS behavior
			/*	Note that this formula ignores how the choices are labeled.
				That menu text needs to be kept consistent with our code here. */
			default: ffBaseSize.onScreen = 15 + 5 * static_cast<float>(iUserChoice);
			}
		}
	#else
		/*	Subtract a little b/c the BtS size is a bit too big overall,
			i.e. even on the lowest resolution. */
	//	ffBaseSize.onScreen -= 2;
	#endif
		/*	The EXE will adjust to height. Rather than try to change that in the EXE,
			we'll proactively cancel out the adjustment. */
		if (!bAdjustToRes)
		{
			/*	Current screen height relative to the height that the UI was
				most optimized for */
			float fHeightRatio = m_iScreenHeight / 768.f;
			ffBaseSize.onScreen = ffBaseSize.onScreen / fHeightRatio;
					/*	Could use this divisor to not cancel it out entirely -
						but the adjustment really just seems to be a bad idea. */
					// std::pow(fHeightRatio, 0.85f)
		}
		/*	[This part is aimed at BUG integration but does no harm w/o BUG.]
			FoV correlates with screen size, (typical) camera distance and
			the player's distance from the screen. And BtS seems to make a small
			adjustment based on FoV and camera distance too (probably
			not explicitly). So it's hard to reason about this adjustment.
			In my tests, it has had the desired result of making the diameters
			about one quarter of a plot's side length. */
		if (bAdjustToFoV)
		{
			float fTypicalFoV = 40;
			ffBaseSize.onScreen *= std::min(2.f, std::max(0.5f,
					std::sqrt(fTypicalFoV / GC.getFIELD_OF_VIEW())));
		}
		/*	(I'm not going to dirty the globe layer in response to a FoV change - that
			would probably cause stuttering while the player adjusts the FoV slider.) */
	#ifdef BUG_OPTIONS
		{
			int iUserChoice = BUGOption::getValue("MainInterface__OffScreenUnitSizeMult");
			if (iUserChoice == 7)
			{	// Meaning "disable". 0 size seems to do accomplish that.
				ffBaseSize.offScreen = 0;
			}
			else ffBaseSize.offScreen = ffBaseSize.onScreen * (0.8f + 0.2f * iUserChoice);
		}
	#else
		ffBaseSize.offScreen = ffBaseSize.onScreen * 1.4f;
	#endif

		if (ffBaseSize.equals(ffMostRecentBaseSize))
			return;
		ffMostRecentBaseSize = ffBaseSize;

		/*	The onscreen size is hardcoded as an immediate operand (in FP32 format)
			in three places and the offscreen size in one place.
			|Code addr.| Disassembly						| Code bytes
			------------------------------------------------------------------------------
			 00464A08	push 42280000h						 68 00 00 28 42
			 004B76F4		(same as above)
			 00496DEB	mov dword ptr [esi+17Ch],42280000h	 C7 86 7C 01 00 00 00 00 28 42
			 0049905F	push 42880000h						 68 00 00 88 42
			------------------------------------------------------------------------------
			One can get the debugger close to the first location by setting a breakpoint
			at the end of CvPlayer::getGlobeLayerColors. The second is triggered by
			interface messages that show a plot indicator; a breakpoint in
			CvTalkingHeadMessage::getOnScreenArrows should help. The third one seems
			to be reached in all cases, look for a call to 00496DB0.
			The fourth one is triggered by selecting any unit. */
		uint aCodeAdresses[] = {
			0x00464A08, 0x004B76F4, 0x00496DEB, 0x0049905F
		};
		// The data we need to change is not right at the start
		uint aOperandOffsets[ARRAYSIZE(aCodeAdresses)] = {
					1,			1,			6,			1
		};

		int iNeedleOffset = 0;
		int aAdressOffsets[4] = {};
		/*	Before applying our patch, let's confirm that the code is layed out
			in memory as we expect it to be. */
		if (!testCodeLayout())
		{
			/*	Could be that we're dealing with PitBoss - graphics won't matter then;
				or the default Steam version (i.e. not the "unsupported beta") -
				this we can try to work out; or something unknown, maybe some obscure
				East Asian edition or just not properly patched to BtS 3.19. */
			/*	25 instructions near the start of the function that calls
				CvPlayer::getGlobeLayerColors. This is a fairly long sequence w/o any
				absolute addresses in operands. After this sequence, there are a bunch
				of DLL calls, the last one being CvPlayer::getGlobeLayerColors.
				I've verified that this sequence exists in the Steamless (unpacked)
				version of the Steam BtS EXE on disk, namely at 0x00464F88, i.e. at
				an offset of 1616. */
			byte aNeedleBytes[] = {
				0xA1, 0x00, 0x00, 0x00, 0x00, 0x50, 0x64, 0x89, 0x25, 0x00, 0x00,
				0x00, 0x00, 0x83, 0xEC, 0x68, 0x53, 0x55, 0x56, 0x57, 0x33, 0xFF,
				0x89, 0x7C, 0x24, 0x54, 0x89, 0x7C, 0x24, 0x58, 0x89, 0x7C, 0x24,
				0x5C, 0x89, 0xBC, 0x24, 0x80, 0x00, 0x00, 0x00, 0x89, 0x7C, 0x24,
				0x44, 0x89, 0x7C, 0x24, 0x48, 0x89, 0x7C, 0x24, 0x4C, 0x8D, 0x54,
				0x24, 0x40, 0x52, 0xC6, 0x84, 0x24, 0x84, 0x00, 0x00, 0x00, 0x01,
				0x8B, 0x41, 0x04, 0x8D, 0x54, 0x24, 0x54, 0x52, 0x50, 0x8B, 0x41,
				0x08, 0x50 
			};
			// Where we expect the needle at iAddressOffset=0
			uint const uiStartAddress = 0x00464938;
			// How big an iAddressOffset we contemplate
			int const iMaxAbsOffset = 256 * 1024;
			// Base address of the EXE. Reading below that results in a crash.
			int const iLowAddressBound = 0x00400000;
			// I see mostly just zeros above this address in the VS Memory window
			int const iHighAddressBound = 0x0FFFFFFF;
			if (((int)uiStartAddress) >= iLowAddressBound &&
				((int)uiStartAddress) <= iHighAddressBound)
			{
				int const iMaxSubtrahend = std::min(iMaxAbsOffset, static_cast<int>(
						uiStartAddress - iLowAddressBound));
				int const iMaxAddend = std::min(iMaxAbsOffset, static_cast<int>(
						iHighAddressBound - uiStartAddress));
				// Search the EXE image in place; it's ordinary readable memory.
				byte* const pSearchStart =
						reinterpret_cast<byte*>(uiStartAddress) - iMaxSubtrahend;
				byte* const pSearchEnd =
						reinterpret_cast<byte*>(uiStartAddress) + iMaxAddend;
				byte* pos = std::search(
						pSearchStart, pSearchEnd,
						aNeedleBytes, aNeedleBytes + ARRAYSIZE(aNeedleBytes));
				if (pos == pSearchEnd)
				{
					FErrorMsg("Failed to locate plot indicator code bytes in EXE");
					return;
				}
				iNeedleOffset = (int)
						(pos - reinterpret_cast<byte*>(uiStartAddress));
			}
			else FErrorMsg("uiStartAddress doesn't look like a code address");
			/*	Run our initial test again to be on the safe side?
				Not likely to succeed; these offsets only work locally. */
			/*if (!testCodeLayout(iAddressOffset))
			{
				FErrorMsg("Address offset likely incorrect");
				return;
			}*/
			/*	Actually, looking at the (non-beta) Steam EXE, our offset will
				only work for the first of the four code locations to be modified.
				So I'll only use that offset as a confirmation that we're dealing
				with Steam and hardcode the offsets for Steam. Note that I haven't
				been able to test those at runtime - I've only searched the unpacked
				(through Steamless) binary with a hexeditor. */
			int const iSteamNeedleOffset = 1616;
			if (iNeedleOffset != iSteamNeedleOffset)
			{
				/*	I don't think we should proceed when it's unclear what version
					we're dealing with. In particular when this longer pattern is
					found just where we expected it (offset 0) while the quicker
					initial test failed. */
				FAssertMsg(iNeedleOffset == iSteamNeedleOffset,
						"Unexpected code layout of the EXE; not supported for now.");
				return;
			}
			aAdressOffsets[0] = iSteamNeedleOffset;
			aAdressOffsets[1] = 704;
			aAdressOffsets[2] = 544;
			aAdressOffsets[3] = 544;
		}

		// Finally apply the actual patch
		for (int i = 0; i < ARRAYSIZE(aCodeAdresses); i++)
		{
			float fSize = (i >= 3 ? ffBaseSize.offScreen : ffBaseSize.onScreen);
			uint uiCodeAddress = aCodeAdresses[i] + aOperandOffsets[i];
			FAssert(((int)uiCodeAddress) > -aAdressOffsets[i]);
			uiCodeAddress += aAdressOffsets[i];
			if (!unprotectPage(reinterpret_cast<LPVOID>(uiCodeAddress), sizeof(float)))
				return;
			*reinterpret_cast<float*>(uiCodeAddress) = fSize;
		}
	}

	bool testCodeLayout(int iAddressOffset = 0)
	{
		/*	This is the call to CvPlayer::getGlobeLayerColors:
			 004649A9	call dword ptr ds:[0BC1E64h] */
		byte aCodeBytes[] = { 0xFF, 0x15, 0x64, 0x1E, 0xBC, 0x00 };
		byte* pCodeLoc = reinterpret_cast<byte*>(0x004649A9 + iAddressOffset);
		for (int i = 0; i < ARRAYSIZE(aCodeBytes); i++)
		{
			if (aCodeBytes[i] != pCodeLoc[i])
			{
		#ifdef _DEBUG
			FAssertMsg(aCodeBytes[i] != 0xCC, "Interrupt found in native code. "
					/*	Remedy: Should probably keep breakpoints disabled
						until SelfMod is finished */
					"Debugger breakpoint?");
		#endif
				return false;
			}
		}
		return true; // Looks good, we don't worry.
	}
	
private:
	int m_iScreenHeight;
	struct PlotIndicatorSize
	{
		PlotIndicatorSize(float fOnScreen = 0, float fOffScreen = 0)
		:	onScreen(fOnScreen), offScreen(fOffScreen) {}
		// Overriding operator== for this nested thing would be a PITA
		bool equals(PlotIndicatorSizePatch::PlotIndicatorSize const& kOther)
		{	// Exact floating point comparison
			return (onScreen == kOther.onScreen &&
					offScreen == kOther.offScreen);
		}
		float onScreen, offScreen;
	};
};

/*	In FUN_00403a80 (air mission animation loop), the air-intercept code path
	for DOMAIN_LAND units (e.g. SAM infantry) allocates an 8-byte opacity
	command and stores its result field as:

	      [fMult]  -  [ESP+28h]

	(FSUB — an earlier revision of these comments misread the D8 64 encoding
	as FMUL; the patch behavior is the same either way.)
	[fMult] is a runtime float global (V1 0x00B16780, V2 0x00AD0E08);
	[ESP+28h] holds the target opacity for non-active figures.  If [fMult] is
	near zero at animation build time the result is ~0.0, making figures 1
	and 2 fully transparent at animation start.  (Figure 0 is the active
	attacker and takes a different branch, so it stays visible.)

	Code layout (V1 at 0x4044E6, V2 at 0x4040DD; Ghidra-verified in both):
	  6A 08                 PUSH 8h                    ; allocate 8 bytes
	  E8 <rel32>            CALL <allocator>
	  83 C4 04              ADD  ESP, 4
	  3B C3                 CMP  EAX, EBX              ; null check
	  74 17 / 0F 84 <rel32> JZ   (rel8 on V1, rel32 on V2)
	  D9 05 <abs32>         FLD  [fMult]               ; <- patch target
	  C7 00 <imm32>         MOV  [EAX], <cmd vtable>
	  D8 64 24 28           FSUB DWORD PTR [ESP+28h]   ; <- NOPed too
	  8B F0                 MOV  ESI, EAX
	  D9 58 04              FSTP DWORD PTR [EAX+4]     ; store opacity

	Patch: replace the 6-byte FLD [fMult] with FLD1 (D9 E8) + 4 NOPs and NOP
	out the FSUB, so a constant 1.0 is stored as the opacity — keeping
	non-active SAM figures visible from T=0.  The FLD..FSTP stretch is
	contiguous and byte-identical in both versions (apart from the two
	immediates), so all patch offsets are relative to the FLD; only the
	block prologue differs (the JZ encoding). */
class AirMissionFigureHidePatch : RuntimePatch
{
public:
	void apply() // override
	{
		static const byte aExpectedV1[] = {
			0x6A, 0x08,                          // PUSH 8h
			0xE8, 0x33, 0xFE, 0x4E, 0x00,        // CALL 0x008F4320
			0x83, 0xC4, 0x04,                    // ADD  ESP, 4
			0x3B, 0xC3,                          // CMP  EAX, EBX
			0x74, 0x17,                          // JZ   short 0x40450B
			0xD9, 0x05, 0x80, 0x67, 0xB1, 0x00,  // FLD  [0x00B16780]    <- +14
			0xC7, 0x00, 0x18, 0x90, 0xAE, 0x00,  // MOV  [EAX], 0AE9018h
			0xD8, 0x64, 0x24, 0x28,              // FSUB DWORD PTR [ESP+28h]
			0x8B, 0xF0,                          // MOV  ESI, EAX
			0xD9, 0x58, 0x04                     // FSTP DWORD PTR [EAX+4]
		};
		static const byte aExpectedV2[] = {
			0x6A, 0x08,                          // PUSH 8h
			0xE8, 0x10, 0x20, 0x4F, 0x00,        // CALL 0x008F60F4
			0x83, 0xC4, 0x04,                    // ADD  ESP, 4
			0x3B, 0xC3,                          // CMP  EAX, EBX
			0x0F, 0x84, 0x1B, 0x03, 0x00, 0x00,  // JZ   near 0x40440A
			0xD9, 0x05, 0x08, 0x0E, 0xAD, 0x00,  // FLD  [0x00AD0E08]    <- +18
			0xC7, 0x00, 0xB0, 0x35, 0xAA, 0x00,  // MOV  [EAX], 0AA35B0h
			0xD8, 0x64, 0x24, 0x28,              // FSUB DWORD PTR [ESP+28h]
			0x8B, 0xF0,                          // MOV  ESI, EAX
			0xD9, 0x58, 0x04                     // FSTP DWORD PTR [EAX+4]
		};
		byte* pFld = NULL;	// patch base: the FLD instruction
		const char* szHow = NULL;
		if (matchBytes(reinterpret_cast<byte*>(0x004044E6),
			aExpectedV1, NULL, ARRAYSIZE(aExpectedV1)))
		{
			pFld = reinterpret_cast<byte*>(0x004044E6) + 14;
			szHow = "V1 site validated";
		}
		else if (matchBytes(reinterpret_cast<byte*>(0x004040DD),
			aExpectedV2, NULL, ARRAYSIZE(aExpectedV2)))
		{
			pFld = reinterpret_cast<byte*>(0x004040DD) + 18;
			szHow = "V2 site validated";
		}
		else
		{
			/*	Unknown variant: search for the version-stable middle of the
				block — FLD/MOV with immediates wildcarded, then FSUB through
				FSTP. The match position IS the FLD (no rebasing offset that
				could silently go stale). */
			static const byte aPattern[] = {
				0xD9, 0x05, 0x00, 0x00, 0x00, 0x00,  // FLD  [<abs32>]
				0xC7, 0x00, 0x00, 0x00, 0x00, 0x00,  // MOV  [EAX], <imm32>
				0xD8, 0x64, 0x24, 0x28,              // FSUB DWORD PTR [ESP+28h]
				0x8B, 0xF0,                          // MOV  ESI, EAX
				0xD9, 0x58, 0x04                     // FSTP DWORD PTR [EAX+4]
			};
			static const byte aMask[] = {
				0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
				0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
				0xFF, 0xFF, 0xFF, 0xFF,
				0xFF, 0xFF,
				0xFF, 0xFF, 0xFF
			};
			int const iRange = 64 * 1024;
			byte* const pBase = reinterpret_cast<byte*>(0x004044F4);
			int const iSubtrahend = std::min(iRange,
					static_cast<int>((int)pBase - 0x00400000));
			pFld = findBytes(pBase - iSubtrahend, pBase + iRange,
					aPattern, aMask, ARRAYSIZE(aPattern));
			if (pFld == NULL)
			{
				FErrorMsg("AirMissionFigureHidePatch: could not locate code");
				return;
			}
			szHow = "located via masked pattern search";
		}
		smcLog("AirMissionFigureHidePatch: %s; FLD at 0x%p", szHow, pFld);
		//	Unprotect from the FLD through the end of the FSUB (16 bytes):
		if (!unprotectPage(pFld, 16))
		{
			smcLog(
				"AirMissionFigureHidePatch: unprotectPage FAILED");
			return;
		}
		//	Read the FLD source address before overwriting (for the log):
		uint uiFLDAddr = *reinterpret_cast<uint*>(pFld + 2);
		//	Replace FLD [abs32] (6 bytes) with FLD1 + 4 NOPs:
		pFld[0] = 0xD9; pFld[1] = 0xE8;          // FLD1
		pFld[2] = 0x90; pFld[3] = 0x90;          // NOP; NOP
		pFld[4] = 0x90; pFld[5] = 0x90;          // NOP; NOP
		//	NOP out FSUB [ESP+28h] (at +12, 4 bytes) so ST(0)=1.0 from FLD1
		//	above is stored directly as the opacity:
		pFld[12] = 0x90; pFld[13] = 0x90;        // NOP; NOP
		pFld[14] = 0x90; pFld[15] = 0x90;        // NOP; NOP
		char szResult[128];
		/*	uiFLDAddr came out of code bytes; don't dereference it blindly
			(a wrong pattern match would make this read crash, not just mislog). */
		if (isReadableMem(reinterpret_cast<void*>(uiFLDAddr), sizeof(float)))
		{
			sprintf(szResult,
				"AirMissionFigureHidePatch: patched FLD1 + NOP-FSUB;"
				" [0x%08X]=%.4f", uiFLDAddr, *reinterpret_cast<float*>(uiFLDAddr));
		}
		else
		{
			sprintf(szResult,
				"AirMissionFigureHidePatch: patched FLD1 + NOP-FSUB;"
				" [0x%08X]=<unreadable>", uiFLDAddr);
		}
		gDLL->logMsg("SelfMod.log", szResult);
	}
};

/*	In FUN_00403a80 (air-mission animation loop), the EXE assigns a near-zero
	opacity to non-active figures of the attacking unit.  For multi-figure
	DOMAIN_LAND units (e.g. SAM infantry) this makes idle figures disappear.

	Code (V1 at 0x404011, V2 at 0x403FF1; bytes identical in both):
	  C7 44 24 38 [f1]  MOV [ESP+38h], 0x3DF5C28F  ; ~0.12
	  C7 44 24 3C [f2]  MOV [ESP+3Ch], 0x3E3851EC  ; ~0.18

	Patch: replace f1 and f2 with 1.0f so non-active ground-unit figures stay
	at full opacity.  Works in tandem with AirMissionFigureHidePatch above. */
class AirMissionFigureOpacityPatch : RuntimePatch
{
public:
	void apply() // override
	{
		static const byte aExpected[] = {
			0x83, 0xF8, 0x01,              // CMP EAX, 1
			0x74, 0x10,                    // JE +0x10
			0xC7, 0x44, 0x24, 0x38,        // MOV [ESP+38h],
			0x8F, 0xC2, 0xF5, 0x3D,        // 0x3DF5C28F (~0.12)
			0xC7, 0x44, 0x24, 0x3C,        // MOV [ESP+3Ch],
			0xEC, 0x51, 0x38, 0x3E         // 0x3E3851EC (~0.18)
		};
		// MOD - RI - SelfMod shared primitives
		// All bytes are position-independent, so aExpected doubles as the scan needle.
		static DWORD const aSites[] = { 0x00404011, 0x00403FF1 }; // V1, V2
		byte* const pCode = smcLocate(aExpected, NULL, ARRAYSIZE(aExpected),
				aSites, ARRAYSIZE(aSites), 64 * 1024);
		if (pCode == NULL)
		{
			FErrorMsg("AirMissionFigureOpacityPatch: could not locate code");
			return;
		}
		float const fOpaque = 1.0f;
		if (!smcWriteValue(pCode + 9, fOpaque)	// was ~0.12
			|| !smcWriteValue(pCode + 17, fOpaque))	// was ~0.18
		{
			return;
		}
		smcLog("AirMissionFigureOpacityPatch: patched opacity floats to 1.0");
	}
};
/*	In the PARADROP handler of FUN_00402EA0, each SAM figure is
	lock/hidden (byte=1) then unlock/restored (byte=0) in sequence,
	causing a visible cycling effect.  The lock command (V1 at 0x4032EE,
	V2 at 0x4032CE; Ghidra-verified in both):
		C7 00 <imm32>   MOV [EAX], <cmd vtable>  ; V1 0x00AE8EF0, V2 0x00AA3538
		C6 40 08 01     MOV BYTE PTR [EAX+8], 0x1   <- hide
	Patching the immediate 0x01->0x00 makes the "lock" command a no-op
	unlock, so figures are never hidden.                              */
class AirMissionSingleFigurePatch : RuntimePatch
{
public:
	void apply() // override
	{
		/*	Block from the ADD ESP,4 after the allocator call through the
			XOR EAX,EAX merge point; byte-identical in V1/V2 except for the
			command-vtable imm32 (wildcarded). Lock-byte instruction at +16. */
		static const byte aPattern[] = {
			0x83, 0xC4, 0x04,                    // ADD ESP, 4
			0x3B, 0xC5,                          // CMP EAX, EBP
			0x74, 0x0F,                          // JZ  short (alloc failed)
			0x89, 0x68, 0x04,                    // MOV [EAX+4], EBP
			0xC7, 0x00, 0x00, 0x00, 0x00, 0x00,  // MOV [EAX], <cmd vtable>
			0xC6, 0x40, 0x08, 0x01,              // MOV BYTE PTR [EAX+8], 1
			0xEB, 0x02,                          // JMP short
			0x33, 0xC0                           // XOR EAX, EAX
		};
		static const byte aMask[] = {
			0xFF, 0xFF, 0xFF,
			0xFF, 0xFF,
			0xFF, 0xFF,
			0xFF, 0xFF, 0xFF,
			0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF,
			0xFF, 0xFF,
			0xFF, 0xFF
		};
		int const iLockOffset = 16; // MOV BYTE PTR [EAX+8],1 within the block
		// MOD - RI - SelfMod shared primitives
		static DWORD const aSites[] = { 0x004032E4, 0x004032C4 }; // V1, V2
		byte* const pBlock = smcLocate(aPattern, aMask, ARRAYSIZE(aPattern),
				aSites, ARRAYSIZE(aSites), 8 * 1024);
		if (pBlock == NULL)
		{
			smcLog("AirMissionSingleFigurePatch: could not locate the"
				" lock-command block near 0x004032E4");
			return;
		}
		byte* pImmediate = pBlock + iLockOffset + 3;
		if (!smcWriteValue<byte>(pImmediate, 0x00)) // lock byte 1->0: figures never hidden
		{
			smcLog("AirMissionSingleFigurePatch: unprotectPage FAILED");
			return;
		}
		smcLog("AirMissionSingleFigurePatch: patched lock byte at 0x%p"
			" from 0x01 to 0x00", pImmediate);
	}
};

/*	In FUN_00403a80 (air-mission animation loop), the post-interception WIN branch
	stores the winning combatant's AnimationPathType as a hardcoded
	0x14 = ANIMATIONPATH_AIRSTRIKE. For an air unit that resolves ANIMCAT_AIRSTRIKE
	(BaseID 42) -> no loop-1042 clip on fighters -> fallback RANGED_STRIKE ->
	loop 1032 = the bomb run. So an air-superiority / interception winner plays the
	bomb clip instead of its Intercept (loop 1022) clip.

	This win store is reached ONLY by air-to-air combats that put a defender on the
	mission: DCM CvUnit::fighterEngage (MISSION_AIRSTRIKE + defender fighter) and
	CvUnit::updateAirCombat's kInterceptMission (MISSION_AIR_INTERCEPT + defender).
	Ground airstrikes use DEFENDER=NULL and take a different (non-interception)
	store. So retargeting this immediate to 0x29 = ANIMATIONPATH_AIR_INTERCEPT is
	safe and self-discriminating via the engine's fallback chain: fighters have
	loop 1022 (Intercept) and play it; bombers lack 1022 and fall through
	AIR_INTERCEPT -> AIRSTRIKE -> RANGED_STRIKE -> their own 1032 Bomb. Hence an
	unconditional single-byte change (no cave, no role test needed).

	Win-branch store (V1 block 0x004040B4 / V2 0x00404094; Ghidra-verified):
	  89 58 04                 MOV [EAX+4], EBX
	  C7 00 <abs32>            MOV [EAX], <cmd vtable>   ; V1 0xAE8EC8, V2 0xAA3510
	  C7 40 08 14 00 00 00     MOV [EAX+8], 0x14         ; <- patch 0x14 -> 0x29
	The cmd-vtable imm32 is wildcarded; the immediate to patch is at block + 12. */
class AirInterceptClipPatch : RuntimePatch
{
public:
	void apply() // override
	{
		static const byte aPattern[] = {
			0x89, 0x58, 0x04,                          // MOV [EAX+4], EBX
			0xC7, 0x00, 0x00, 0x00, 0x00, 0x00,        // MOV [EAX], <cmd vtable>
			0xC7, 0x40, 0x08, 0x14, 0x00, 0x00, 0x00   // MOV [EAX+8], 0x14
		};
		static const byte aMask[] = {
			0xFF, 0xFF, 0xFF,
			0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF
		};
		int const iImmOffset = 12; // the 0x14 immediate within the block

		// MOD - RI - SelfMod shared primitives
		static DWORD const aSites[] = { 0x004040B4, 0x00404094 }; // V1, V2
		char const* szHow = NULL;
		byte* const pBlock = smcLocate(aPattern, aMask, ARRAYSIZE(aPattern),
				aSites, ARRAYSIZE(aSites), 8 * 1024, &szHow);
		if (pBlock == NULL)
		{
			smcLog("AirInterceptClipPatch: could not locate the win-branch"
				" AnimationPath store near 0x004040B4");
			return;
		}

		byte* pImm = pBlock + iImmOffset;
		if (*pImm != 0x14)
		{
			smcLog(
				"AirInterceptClipPatch: immediate not 0x14, aborting");
			return;
		}
		// ANIMATIONPATH_AIRSTRIKE(20) -> ANIMATIONPATH_AIR_INTERCEPT(41)
		if (!smcWriteValue<byte>(pImm, 0x29))
		{
			smcLog("AirInterceptClipPatch: unprotectPage FAILED");
			return;
		}

		smcLog("AirInterceptClipPatch: %s; patched 0x14->0x29 at 0x%p",
			szHow, pImm);
	}
};

/*	In FUN_00402EA0 (air-mission dispatcher), after both air combatants are
	animated, the EXE fires a MISSION_BEGIN_COMBAT (0x25) reaction on
	getBestDefender(targetPlot) - the city's strongest defender, NOT the actual
	air opponent. For air-to-air combat (CvUnit::fighterEngage and
	CvUnit::updateAirCombat both put a real BATTLE_UNIT_DEFENDER on the mission)
	this plays a stray combat clip on a bystander (e.g. a bomber parked in the
	city). For a genuine ground airstrike the mission has DEFENDER=NULL and the
	city defender SHOULD react, so that case must be left alone.

	Fix: skip the reaction block when the mission has a BATTLE_UNIT_DEFENDER. The
	mission def is at [ESP+0x10] here (loaded into ECX for getUnit just below);
	BATTLE_UNIT_DEFENDER = m_aUnits[1] at +8 (CvMissionDefinition has no vtable:
	type@0, units@4/8, time@12, plot@16). EAX (=pDefender) is preserved; ECX is
	dead at the patch point (the original reloads it at the fall-through); ESP is
	unchanged across the patch point so [ESP+0x10] is still the mission def.

	Site (V1 at 0x00403106; Ghidra-verified):
	  00403100  FF 15 <abs32>      CALL getBestDefender   ; EAX = pDefender
	  00403106  85 C0              TEST EAX, EAX          ; <- patch (8 bytes)
	  00403108  0F 84 11 07 00 00  JZ   0x0040381F        ;    replaced by JMP cave
	  0040310E  8B 4C 24 14 ...    (reaction block continues)
	Replace the 8-byte TEST+JZ with JMP-to-cave + 3 NOPs; cave (24 bytes):
	  85 C0              TEST EAX,EAX
	  74 0F              JZ  do_skip            ; pDefender == NULL -> original skip
	  8B 4C 24 10        MOV ECX,[ESP+0x10]     ; mission def
	  83 79 08 00        CMP [ECX+8], 0         ; BATTLE_UNIT_DEFENDER present?
	  75 05              JNZ do_skip            ; air-to-air -> skip the reaction
	  E9 <rel32>         JMP 0x0040310E         ; ground airstrike -> run the reaction
	do_skip:
	  E9 <rel32>         JMP 0x0040381F         ; after the reaction block             */
class BystanderReactionPatch : RuntimePatch
{
public:
	void apply() // override
	{
		static const byte aExpected[] = {
			0x85, 0xC0,                          // TEST EAX, EAX
			0x0F, 0x84, 0x11, 0x07, 0x00, 0x00   // JZ 0x0040381F
		};
		byte* const pSite = reinterpret_cast<byte*>(0x00403106);
		if (!matchBytes(pSite, aExpected, NULL, ARRAYSIZE(aExpected)))
		{
			smcLog(
				"BystanderReactionPatch: site not matched at 0x00403106"
				" (V2/unknown EXE?); skipped");
			return;
		}
		byte* const pContinue = reinterpret_cast<byte*>(0x0040310E); // run the reaction
		byte* const pSkip     = reinterpret_cast<byte*>(0x0040381F); // skip it

		// MOD - RI - SelfMod shared primitives
		SmcCave cave(32);
		cave.op(0x85, 0xC0)	// TEST EAX,EAX
			.op(0x74, 0x0F)	// JZ  do_skip
			.op(0x8B, 0x4C, 0x24, 0x10)	// MOV ECX,[ESP+0x10]
			.op(0x83, 0x79, 0x08, 0x00)	// CMP [ECX+8],0
			.op(0x75, 0x05)	// JNZ do_skip
			.jmp(pContinue)	// JMP continue
			.jmp(pSkip);	// do_skip: JMP skip
		if (!cave.install(pSite, 8))	// TEST+JZ -> JMP cave + 3 NOPs
		{
			smcLog("BystanderReactionPatch: cave install FAILED");
			return;
		}
		smcLog("BystanderReactionPatch: applied at 0x%p; cave at 0x%p",
			pSite, cave.base());
	}
};

// MOD - START - RI - Map-centering camera distance
/*	FUN_00429e60 (V1) recomputes the camera's maximum distance (DAT_00c8717c): a flat fit
	(map rectangle into the frustum) or a round fit (globe sphere), chosen by FUN_0046b590 =
	"is the world drawn round" (CvGame::getGlobeviewConfigurationParameters: map centering or
	circumnavigation, on a wrapping, non-toroidal map). It runs once at camera init, and the
	per-frame camera update (FUN_0042a530) reruns it whenever that flag changes, so
	Stonehenge / Sphinx / Almagest / Calendar or circumnavigation recalculate it mid-game.
	Both fits read state that differs between camera init and live play (measured with the
	round fit forced: 27630.7 at load, 16903.6 at a later flip). The camera keeps its zoom
	while its distance follows the new maximum, so the view jumps and cannot be scrolled
	back; only a restart undid it. The resting view at load does not depend on the value
	(identical framing at 7000 and 27630).

	Fix: skip the flip-triggered recalculation, so the max distance keeps its load-time,
	map-size-dependent value for the whole session. The flag is still updated, so the
	mismatch check does not refire every frame.

	Site (V1 0x0042A550 / V2 0x0042A910, same bytes; Ghidra-verified. The recalc is
	FUN_00429e60 in V1, FUN_0042a220 in V2 - both +0x3C0, so the CALL rel32 is identical):
	  E8 <rel32>           CALL FUN_0046b590
	  38 85 34 01 00 00    CMP  [EBP+0x134], AL
	  74 0C                JZ   skip
	  55                   PUSH EBP               ; <- 90
	  88 85 34 01 00 00    MOV  [EBP+0x134], AL   ;    kept
	  E8 <rel32>           CALL FUN_00429e60      ; <- 90 90 90 90 90
	skip:
	  8B B5 38 01 00 00    MOV  ESI, [EBP+0x138]
	No ADD ESP follows the call: the callee pops its argument, so dropping PUSH and CALL
	together keeps the stack balanced. Both rel32s and both patched spots are wildcarded. */
class CameraMaxDistanceFlipPatch : RuntimePatch
{
public:
	void apply() // override
	{
		static const byte aPattern[] = {
			0xE8, 0x00, 0x00, 0x00, 0x00,              // CALL FUN_0046b590
			0x38, 0x85, 0x34, 0x01, 0x00, 0x00,        // CMP [EBP+0x134], AL
			0x74, 0x0C,                                // JZ skip
			0x00,                                      // PUSH EBP (or NOP)
			0x88, 0x85, 0x34, 0x01, 0x00, 0x00,        // MOV [EBP+0x134], AL
			0x00, 0x00, 0x00, 0x00, 0x00,              // CALL FUN_00429e60 (or NOPs)
			0x8B, 0xB5, 0x38, 0x01, 0x00, 0x00         // MOV ESI, [EBP+0x138]
		};
		static const byte aMask[] = {
			0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
			0xFF, 0xFF,
			0x00,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
			0x00, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF
		};
		int const iPushOffset = 13;
		int const iCallOffset = 20;
		int const n = ARRAYSIZE(aPattern);

		// MOD - RI - SelfMod shared primitives
		/*	Unrecognised variant: code shifts by region-specific amounts between
			builds, so a generous window around the V1 site is scanned. */
		static DWORD const aSites[] = { 0x0042A550, 0x0042A910 }; // V1, V2
		char const* szHow = NULL;
		byte* const pSite = smcLocate(aPattern, aMask, n, aSites, ARRAYSIZE(aSites), 64 * 1024, &szHow);
		if (pSite == NULL)
		{
			smcLog("CameraMaxDistanceFlipPatch: could not locate the flip recalc call"
				" near 0x0042A550");
			return;
		}

		byte* const pPush = pSite + iPushOffset;
		byte* const pCall = pSite + iCallOffset;
		bool bNopped = (pPush[0] == 0x90);
		for (int i = 0; i < 5; i++)
		{
			if (pCall[i] != 0x90)
				bNopped = false;
		}
		if (bNopped)
		{
			smcLog("CameraMaxDistanceFlipPatch: already applied");
			return;
		}
		if (pPush[0] != 0x55 || pCall[0] != 0xE8) // also rejects a half-patched site
		{
			smcLog(
				"CameraMaxDistanceFlipPatch: unexpected bytes at PUSH/CALL, aborting");
			return;
		}
		// MOD - RI - SelfMod shared primitives: PUSH through CALL in one write, so the pair
		// can't be left half-patched (the MOV between them is copied back unchanged)
		byte aPatched[12];
		memcpy(aPatched, pPush, sizeof(aPatched));
		aPatched[0] = 0x90; // PUSH EBP -> NOP
		memset(aPatched + (iCallOffset - iPushOffset), 0x90, 5); // CALL FUN_00429e60 -> NOP x5
		if (!smcWrite(pPush, aPatched, sizeof(aPatched)))
		{
			smcLog("CameraMaxDistanceFlipPatch: unprotectPage FAILED");
			return;
		}

		smcLog("CameraMaxDistanceFlipPatch: %s; PUSH+CALL NOPped at 0x%p", szHow, pPush);
	}
};
// MOD - END - RI - Map-centering camera distance

// MOD - START - RI - City Billboard Width
/*	GFC city billboards (CITY_BILLBOARDS fScale < 0) render the name/production text into a
	128x32 offscreen texture mapped onto a centred quad {-60,+60,16,-16} (world units, ~1 unit per
	texture pixel); the whole billboard (bar model + every text node attached to it) gets a fixed
	model scale of 2.0. Sites (V1):
	  0x004358ED: 8D 4C 24 24 51 50  C7 44 24 2C <w32>  C7 44 24 30 <h32>  E8 ; text-wrapper w,h -> CALL FUN_00432c70
	  0x004356DD: C7 44 24 24 <w32>  C7 44 24 28 <h32>  8B 11 50 FF 12      ; render-target w,h -> vtable slot 0 (FUN_0064eb80)
	  0x00435436: C7 44 24 38 <-hw>  C7 44 24 3C <+hw>  C7 44 24 40 <+hh>  C7 44 24 44 <-hh>  C7 44 24 18 (1.0) ; quad
	  0x00433F46: DD 05 <abs32>  8D 78 30 D9 E1 B9 09 00 00 00 ; FLD qword [2.0] -> FSTP model+0x60 (FUN_00433930)
	The 2.0 constant (0x00B16858) is shared by 9 EXE sites, so the FLD operand is repointed at our own double
	instead of patching the constant. Per UI font size (scale s): wanted texture W*s x 32*s, model scale 2.0*s.
	The render target is created at power-of-two sizes (a 384x48 request came out shrunk by 0.75 and
	off-centre in-game), so the texture is rounded up to the next power of two and the quad is enlarged by
	the same factor, keeping texels per world unit at the intended value. W / half-width are the
	Normal-font defines. Immediates/operands are wildcarded, so a repeat apply re-finds the sites. */
static int nextPowerOfTwo(int i)
{
	int iPow = 1;
	while (iPow < i)
		iPow <<= 1;
	return iPow;
}

static double g_dCityBillboardModelScale = 2.0;

static char g_szCityBillboardFontKey[64] = ""; // MOD - RI - City Billboard font (see CityBillboardWidthPatch)

class CityBillboardWidthPatch : RuntimePatch
{
public:
	// iTexPercent: text resolution (follows the UI font); iModelPercent: billboard size (City Billboard Size option).
	// Text size relative to the bars depends only on the model scale: the texture grows with the font's pixels.
	// szFontKey: theme font for the name/production text (NULL = keep the EXE's Size4_Bold).
	CityBillboardWidthPatch(int iTexPercent, int iModelPercent, char const* szFontKey)
		: m_iScalePercent(iTexPercent), m_iModelPercent(iModelPercent), m_szFontKey(szFontKey) {}

	void apply() // override
	{
		int const iBaseWidth = GC.getDefineINT("CITY_BILLBOARD_TEXTURE_WIDTH");
		float const fHalfWidth = GC.getDefineFLOAT("CITY_BILLBOARD_HALF_WIDTH");
		if (iBaseWidth <= 0 || fHalfWidth <= 0.0f || m_iScalePercent <= 0 || m_iModelPercent <= 0)
		{
			smcLog("CityBillboardWidthPatch: defines missing or invalid, skipped");
			return;
		}
		int const iWantWidth = (iBaseWidth * m_iScalePercent + 50) / 100;
		int const iWantHeight = (32 * m_iScalePercent + 50) / 100;
		int const iTexWidth = nextPowerOfTwo(iWantWidth);
		int const iTexHeight = nextPowerOfTwo(iWantHeight);
		float const fQuadHalfWidth = fHalfWidth * iTexWidth / iWantWidth;
		float const fQuadHalfHeight = 16.0f * iTexHeight / iWantHeight;
		static const byte aTexPattern[] = {
			0x8D, 0x4C, 0x24, 0x24, 0x51, 0x50,              // LEA ECX,[ESP+24]; PUSH ECX; PUSH EAX
			0xC7, 0x44, 0x24, 0x2C, 0x00, 0x00, 0x00, 0x00,  // MOV [ESP+2C], <tex width>
			0xC7, 0x44, 0x24, 0x30, 0x00, 0x00, 0x00, 0x00,  // MOV [ESP+30], <tex height>
			0xE8 };                                          // CALL FUN_00432c70
		static const byte aTexMask[] = {
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
			0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF };
		static const byte aTargetPattern[] = {
			0xC7, 0x44, 0x24, 0x24, 0x00, 0x00, 0x00, 0x00,  // MOV [ESP+24], <render-target width>
			0xC7, 0x44, 0x24, 0x28, 0x00, 0x00, 0x00, 0x00,  // MOV [ESP+28], <render-target height>
			0x8B, 0x11, 0x50, 0xFF, 0x12 };                  // MOV EDX,[ECX]; PUSH EAX; CALL [EDX] (FUN_0064eb80)
		static const byte aTargetMask[] = {
			0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
		static const byte aQuadPattern[] = {
			0xC7, 0x44, 0x24, 0x38, 0x00, 0x00, 0x00, 0x00,  // MOV [ESP+38], <-half width>
			0xC7, 0x44, 0x24, 0x3C, 0x00, 0x00, 0x00, 0x00,  // MOV [ESP+3C], <+half width>
			0xC7, 0x44, 0x24, 0x40, 0x00, 0x00, 0x00, 0x00,  // MOV [ESP+40], <+half height> (16.0f)
			0xC7, 0x44, 0x24, 0x44, 0x00, 0x00, 0x00, 0x00,  // MOV [ESP+44], <-half height> (-16.0f)
			0xC7, 0x44, 0x24, 0x18, 0x00, 0x00, 0x80, 0x3F };// MOV [ESP+18], 1.0f (anchor)
		static const byte aQuadMask[] = {
			0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
		static const byte aModelPattern[] = {
			0xDD, 0x05, 0x00, 0x00, 0x00, 0x00,              // FLD qword [<2.0 constant>]
			0x8D, 0x78, 0x30,                                // LEA EDI,[EAX+30]
			0xD9, 0xE1,                                      // FABS
			0xB9, 0x09, 0x00, 0x00, 0x00 };                  // MOV ECX, 9
		static const byte aModelMask[] = {
			0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF,
			0xFF, 0xFF,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
		byte* const pBase = reinterpret_cast<byte*>(0x00435000);
		int const iRange = 64 * 1024;
		byte* pTex = findBytes(pBase - iRange, pBase + iRange, aTexPattern, aTexMask, ARRAYSIZE(aTexPattern));
		byte* pQuad = findBytes(pBase - iRange, pBase + iRange, aQuadPattern, aQuadMask, ARRAYSIZE(aQuadPattern));
		byte* pTarget = findBytes(pBase - iRange, pBase + iRange, aTargetPattern, aTargetMask, ARRAYSIZE(aTargetPattern));
		byte* pModel = findBytes(pBase - iRange, pBase + iRange, aModelPattern, aModelMask, ARRAYSIZE(aModelPattern));
		// Billboard text font: PUSH <theme font key> in FUN_004353d0 (V1 0x00435834, V2 0x00435C14: 57 68 <abs32> 8D 4C 24 18 E8).
		// The key string is shared by 12 EXE sites, so only this operand is repointed at our own buffer.
		static const byte aFontPattern[] = { 0x57, 0x68, 0x00, 0x00, 0x00, 0x00, 0x8D, 0x4C, 0x24, 0x18, 0xE8 };
		static const byte aFontMask[]    = { 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
		static DWORD const aFontSites[] = { 0x00435834, 0x00435C14 }; // { V1, V2 }
		byte* pFont = smcLocate(aFontPattern, aFontMask, ARRAYSIZE(aFontPattern), aFontSites, 2, 0);
		if (pTex == NULL || pQuad == NULL || pTarget == NULL || pModel == NULL)
		{
			smcLog("CityBillboardWidthPatch: could not locate texture-size, quad, render-target or model-scale block near 0x00435000");
			return;
		}
		if (!unprotectPage(pTex + 10, 12) || !unprotectPage(pQuad + 4, 28) || !unprotectPage(pTarget + 4, 12)
				|| !unprotectPage(pModel + 2, 4))
		{
			smcLog("CityBillboardWidthPatch: unprotectPage FAILED");
			return;
		}
		g_dCityBillboardModelScale = 2.0 * m_iModelPercent / 100.0;
		*reinterpret_cast<int*>(pTex + 10) = iTexWidth;
		*reinterpret_cast<int*>(pTex + 18) = iTexHeight;
		*reinterpret_cast<int*>(pTarget + 4) = iTexWidth;
		*reinterpret_cast<int*>(pTarget + 12) = iTexHeight;
		*reinterpret_cast<float*>(pQuad + 4) = -fQuadHalfWidth;
		*reinterpret_cast<float*>(pQuad + 12) = fQuadHalfWidth;
		*reinterpret_cast<float*>(pQuad + 20) = fQuadHalfHeight;
		*reinterpret_cast<float*>(pQuad + 28) = -fQuadHalfHeight;
		*reinterpret_cast<double**>(pModel + 2) = &g_dCityBillboardModelScale;
		if (m_szFontKey != NULL)
		{
			if (pFont != NULL && unprotectPage(pFont + 2, 4))
			{
				strncpy(g_szCityBillboardFontKey, m_szFontKey, sizeof(g_szCityBillboardFontKey) - 1);
				g_szCityBillboardFontKey[sizeof(g_szCityBillboardFontKey) - 1] = '\0';
				*reinterpret_cast<char**>(pFont + 2) = g_szCityBillboardFontKey;
				smcLog("CityBillboardWidthPatch: billboard font %s via PUSH at 0x%p", g_szCityBillboardFontKey, pFont);
			}
			else
				smcLog("CityBillboardWidthPatch: billboard font PUSH not found, font unchanged");
		}
		smcLog("CityBillboardWidthPatch: texture scale %d percent, model %d percent, texture %dx%d for %dx%d (wrapper 0x%p, render target 0x%p),"
				" quad half %.1f x %.1f at 0x%p, model scale %.3f via FLD at 0x%p",
				m_iScalePercent, m_iModelPercent, iTexWidth, iTexHeight, iWantWidth, iWantHeight, pTex + 10, pTarget + 4,
				fQuadHalfWidth, fQuadHalfHeight, pQuad + 4, g_dCityBillboardModelScale, pModel);
	}

private:
	int m_iScalePercent;
	int m_iModelPercent;
	char const* m_szFontKey;
};
// MOD - END - RI - City Billboard Width

// MOD - START - RI - Per-font-size GameFont metrics
/*	FUN_00613260 builds each gamefont's descriptor from hardcoded immediates, copied verbatim into the font
	object by FUN_007f4bca (+0x0C point size, +0x18/+0x1C/+0x28/+0x2C ints):
	  V1 0x006132FE (FONTS_GAMEFONT):  16.0f, 25, 22, 17, 5
	  V1 0x00613328 (FONTS_SMALLFONT): 14.0f, 22, 18, 14, 4
	  V2 (Steam) 0x006130EE and 0x00613118, same bytes (Ghidra-verified)
	Each block is C7 44 24 28 <f32> C7 44 24 34 <i32> C7 44 24 38 <i32> C7 44 24 44 <i32> C7 44 24 48 <i32>;
	values wildcarded. With the per-size gamefont files these fixed metrics leave
	larger glyphs hanging below the baseline, so they are scaled by the same factor as the files. */
class GameFontMetricsPatch : RuntimePatch
{
public:
	explicit GameFontMetricsPatch(int iScalePercent) : m_iScalePercent(iScalePercent) {}

	void apply() // override
	{
		static const byte aPattern[] = {
			0xC7, 0x44, 0x24, 0x28, 0x00, 0x00, 0x00, 0x00,  // MOV [ESP+28], <point size f32>
			0xC7, 0x44, 0x24, 0x34, 0x00, 0x00, 0x00, 0x00,  // MOV [ESP+34], <metric>
			0xC7, 0x44, 0x24, 0x38, 0x00, 0x00, 0x00, 0x00,  // MOV [ESP+38], <metric>
			0xC7, 0x44, 0x24, 0x44, 0x00, 0x00, 0x00, 0x00,  // MOV [ESP+44], <metric>
			0xC7, 0x44, 0x24, 0x48, 0x00, 0x00, 0x00, 0x00 };// MOV [ESP+48], <metric>
		static const byte aMask[] = {
			0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00 };
		static const float afPt[2] = { 16.0f, 14.0f };                         // big, small (vanilla)
		static const int aaiMetric[2][4] = { { 25, 22, 17, 5 }, { 22, 18, 14, 4 } };
		static DWORD const aaSites[2][2] = { { 0x006132FE, 0x006130EE }, { 0x00613328, 0x00613118 } }; // big, small: { V1, V2 }
		for (int iFont = 0; iFont < 2; iFont++)
		{
			byte* const p = smcLocate(aPattern, aMask, ARRAYSIZE(aPattern), aaSites[iFont], 2, 0);
			if (p == NULL || !unprotectPage(p, ARRAYSIZE(aPattern)))
			{
				smcLog("GameFontMetricsPatch: metric block not found or unprotect failed");
				return;
			}
			*reinterpret_cast<float*>(p + 4) = afPt[iFont] * m_iScalePercent / 100.0f;
			for (int k = 0; k < 4; k++)
			{
				*reinterpret_cast<int*>(p + 12 + 8 * k) = (aaiMetric[iFont][k] * m_iScalePercent + 50) / 100;
			}
			smcLog("GameFontMetricsPatch: %s block at 0x%p scaled %d percent: %.1f pt, %d/%d/%d/%d",
					iFont == 0 ? "big" : "small", p, m_iScalePercent, *reinterpret_cast<float*>(p + 4),
					*reinterpret_cast<int*>(p + 12), *reinterpret_cast<int*>(p + 20),
					*reinterpret_cast<int*>(p + 28), *reinterpret_cast<int*>(p + 36));
		}
	}

private:
	int m_iScalePercent;
};
// MOD - END - RI - Per-font-size GameFont metrics

// MOD - START - RI - Per-font-size GameFont metrics (billboard icon row)
/*	The city-billboard icon row is a gamefont text node whose glyph quads are sized from the TGA cells, so a
	scaled gamefont scales the row too (on top of the billboard model scale). FUN_00433930 sets that node's
	scale from a shared 0.9 constant:
	  V1 0x00434445: DD 05 <abs32 -> 0.9>  8B 85 14 01 00 00 (MOV EAX,[EBP+0x114] = icon node)  D9 E1 (FABS)
	  -> FSTP [node+0x60] at 0x0043447D
	Repoint the FLD operand at our own double = 0.9 * 100 / gamefont scale percent (the constant is shared). */
static double g_dBillboardIconScale = 0.9;

class BillboardIconScalePatch : RuntimePatch
{
public:
	explicit BillboardIconScalePatch(int iScalePercent) : m_iScalePercent(iScalePercent) {}

	void apply() // override
	{
		static const byte aPattern[] = {
			0xDD, 0x05, 0x00, 0x00, 0x00, 0x00,              // FLD qword [<0.9 constant>]
			0x8B, 0x85, 0x14, 0x01, 0x00, 0x00,              // MOV EAX,[EBP+0x114] (icon text node)
			0xD9, 0xE1 };                                    // FABS
		static const byte aMask[] = {
			0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
			0xFF, 0xFF };
		byte* const pBase = reinterpret_cast<byte*>(0x00434000);
		byte* p = findBytes(pBase - 0x1000, pBase + 0x1000, aPattern, aMask, ARRAYSIZE(aPattern));
		if (p == NULL || !unprotectPage(p + 2, 4))
		{
			smcLog("BillboardIconScalePatch: icon-scale FLD not found or unprotect failed");
			return;
		}
		g_dBillboardIconScale = 0.9 * 100.0 / m_iScalePercent;
		*reinterpret_cast<double**>(p + 2) = &g_dBillboardIconScale;
		smcLog("BillboardIconScalePatch: icon node scale %.3f via FLD at 0x%p", g_dBillboardIconScale, p);
	}

private:
	int m_iScalePercent;
};
// MOD - END - RI - Per-font-size GameFont metrics (billboard icon row)

// MOD - START - RI - Per-font-size GameFont metrics (billboard city size)
/*	The billboard city-size number is drawn through the gamefont billboard font (its digits come from the
	gamefont text rows), so a scaled gamefont enlarges it too. FUN_00433930 sets that node's scale from a
	shared 1.4 constant:
	  V1 0x004341E3: DD 05 <abs32 -> 1.4>  8B 95 F0 00 00 00 (MOV EDX,[EBP+0xF0] = size node)  D9 E1 (FABS)
	  -> FSTP [node+0x60] at 0x00434217
	Repoint the FLD operand at our own double = 1.4 * 100 / gamefont scale percent. */
static double g_dBillboardSizeScale = 1.4;

class BillboardSizeScalePatch : RuntimePatch
{
public:
	explicit BillboardSizeScalePatch(int iScalePercent) : m_iScalePercent(iScalePercent) {}

	void apply() // override
	{
		static const byte aPattern[] = {
			0xDD, 0x05, 0x00, 0x00, 0x00, 0x00,              // FLD qword [<1.4 constant>]
			0x8B, 0x95, 0xF0, 0x00, 0x00, 0x00,              // MOV EDX,[EBP+0xF0] (city-size text node)
			0xD9, 0xE1 };                                    // FABS
		static const byte aMask[] = {
			0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
			0xFF, 0xFF };
		byte* const pBase = reinterpret_cast<byte*>(0x00434000);
		byte* p = findBytes(pBase - 0x1000, pBase + 0x1000, aPattern, aMask, ARRAYSIZE(aPattern));
		if (p == NULL || !unprotectPage(p + 2, 4))
		{
			smcLog("BillboardSizeScalePatch: city-size FLD not found or unprotect failed");
			return;
		}
		g_dBillboardSizeScale = 1.4 * 100.0 / m_iScalePercent;
		*reinterpret_cast<double**>(p + 2) = &g_dBillboardSizeScale;
		smcLog("BillboardSizeScalePatch: city-size node scale %.3f via FLD at 0x%p", g_dBillboardSizeScale, p);
	}

private:
	int m_iScalePercent;
};
// MOD - END - RI - Per-font-size GameFont metrics (billboard city size)

// MOD - START - RI - Gamefont billboard bar scale
/*	Gamefont city billboards (CITY_BILLBOARDS fScale > 0): the name and production text are gamefont nodes under
	the bar root, so the root scale grows them along with the bar. FUN_00433930 sets their scale from a shared 0.8:
	  V1 0x00434155: DD 05 <abs32 -> 0.8>  6A 10  D9 E1  D9 54 24 24 (copy, later read for the production node at
	  0x004343C3)  D9 58 60 (FSTP name node +0x60)
	To enlarge only the bar by B, the root gets an extra B (CityBillboardWidthPatch) and this FLD operand is
	repointed at our own double = 0.8 / B, which covers both nodes. */
static double g_dBillboardTextScale = 0.8;

class BillboardTextScalePatch : RuntimePatch
{
public:
	explicit BillboardTextScalePatch(int iBarPercent) : m_iBarPercent(iBarPercent) {}

	void apply() // override
	{
		static const byte aPattern[] = {
			0xDD, 0x05, 0x00, 0x00, 0x00, 0x00,              // FLD qword [<0.8 constant>]
			0x6A, 0x10,                                      // PUSH 0x10
			0xD9, 0xE1,                                      // FABS
			0xD9, 0x54, 0x24, 0x24 };                        // FST dword [ESP+24]
		static const byte aMask[] = {
			0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF,
			0xFF, 0xFF,
			0xFF, 0xFF, 0xFF, 0xFF };
		byte* const pBase = reinterpret_cast<byte*>(0x00434000);
		byte* p = findBytes(pBase - 0x1000, pBase + 0x1000, aPattern, aMask, ARRAYSIZE(aPattern));
		if (p == NULL || !unprotectPage(p + 2, 4))
		{
			smcLog("BillboardTextScalePatch: name/production text FLD not found or unprotect failed");
			return;
		}
		g_dBillboardTextScale = 0.8 * 100.0 / m_iBarPercent;
		*reinterpret_cast<double**>(p + 2) = &g_dBillboardTextScale;
		smcLog("BillboardTextScalePatch: name/production node scale %.3f via FLD at 0x%p", g_dBillboardTextScale, p);
	}

private:
	int m_iBarPercent;
};
// MOD - END - RI - Gamefont billboard bar scale

// MOD - START - RI - Per-font-size GameFont metrics (map signs)
/*	Map signs (FUN_00608330, called from the OnAddSign handler) are a gamefont text node on an
	INTERFACE_STRATEGY_BAR_MODEL plate, both sized by shared constants:
	  0x00608452: D8 1D <abs32 -> 180.0f>     caption fit width, measured in the FONTS_GAMEFONT billboard font
	  0x006085CC: DD 05 <abs32 -> 0.7> 8B 85 A0 00 00 00 D9 E1       -> FSTP text node +0x60
	  0x00608613: DD 05 <abs32 -> 2.5> 8B 54 24 60 D9 E1 D9 5A 60    -> FSTP plate +0x60
	V2 (Steam) is 0x1F0 lower: fit pattern 0x0060825E, text 0x006083DC, plate 0x00608423 (Ghidra-verified).
	With a per-size gamefont (scale g) and the billboard scale (b), signs get plate 2.5*b, text 0.7/g (the text node is a
	child of the plate: cancel the gamefont enlargement and inherit the plate's b, like the city icon row) and fit width 180*g (same characters fit).
	The operands are repointed at our own values; the constants are shared. */
static float  g_fSignFitWidth   = 180.0f;
static double g_dSignTextScale  = 0.7;
static double g_dSignPlateScale = 2.5;

class SignScalePatch : RuntimePatch
{
public:
	SignScalePatch(int iBillboardPercent, int iGameFontPercent)
		: m_iBillboardPercent(iBillboardPercent), m_iGameFontPercent(iGameFontPercent) {}

	void apply() // override
	{
		static const byte aFit[]       = { 0xD9, 0x44, 0x24, 0x10,  0xD8, 0x1D, 0x00, 0x00, 0x00, 0x00,  0xDF, 0xE0 };
		static const byte aFitMask[]   = { 0xFF, 0xFF, 0xFF, 0xFF,  0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,  0xFF, 0xFF };
		static const byte aText[]      = { 0xDD, 0x05, 0x00, 0x00, 0x00, 0x00,  0x8B, 0x85, 0xA0, 0x00, 0x00, 0x00,  0xD9, 0xE1 };
		static const byte aTextMask[]  = { 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,  0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,  0xFF, 0xFF };
		static const byte aPlate[]     = { 0xDD, 0x05, 0x00, 0x00, 0x00, 0x00,  0x8B, 0x54, 0x24, 0x60,  0xD9, 0xE1,  0xD9, 0x5A, 0x60 };
		static const byte aPlateMask[] = { 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,  0xFF, 0xFF, 0xFF, 0xFF,  0xFF, 0xFF,  0xFF, 0xFF, 0xFF };
		// { V1, V2 }; exact sites only, since the fit compare is generic EXE-wide
		static DWORD const aFitSites[]   = { 0x0060844E, 0x0060825E };
		static DWORD const aTextSites[]  = { 0x006085CC, 0x006083DC };
		static DWORD const aPlateSites[] = { 0x00608613, 0x00608423 };
		byte* pFit   = smcLocate(aFit,   aFitMask,   ARRAYSIZE(aFit),   aFitSites,   2, 0);
		byte* pText  = smcLocate(aText,  aTextMask,  ARRAYSIZE(aText),  aTextSites,  2, 0);
		byte* pPlate = smcLocate(aPlate, aPlateMask, ARRAYSIZE(aPlate), aPlateSites, 2, 0);
		if (pFit == NULL || pText == NULL || pPlate == NULL
				|| !unprotectPage(pFit + 6, 4) || !unprotectPage(pText + 2, 4) || !unprotectPage(pPlate + 2, 4))
		{
			smcLog("SignScalePatch: a sign site was not found or unprotect failed (fit 0x%p, text 0x%p, plate 0x%p)", pFit, pText, pPlate);
			return;
		}
		double const b = m_iBillboardPercent / 100.0;
		double const g = m_iGameFontPercent / 100.0;
		g_fSignFitWidth   = (float)(180.0 * g);
		g_dSignTextScale  = 0.7 / g;   // child of the plate: cancel the gamefont enlargement, inherit the plate's b
		g_dSignPlateScale = 2.5 * b;
		*reinterpret_cast<float**>(pFit + 6)    = &g_fSignFitWidth;
		*reinterpret_cast<double**>(pText + 2)  = &g_dSignTextScale;
		*reinterpret_cast<double**>(pPlate + 2) = &g_dSignPlateScale;
		smcLog("SignScalePatch: plate %.3f, text %.3f, fit width %.1f (billboard %d, gamefont %d percent)",
				g_dSignPlateScale, g_dSignTextScale, g_fSignFitWidth, m_iBillboardPercent, m_iGameFontPercent);
	}

private:
	int m_iBillboardPercent;
	int m_iGameFontPercent;
};
// MOD - END - RI - Per-font-size GameFont metrics (map signs)

// MOD - START - RI - table row-height rescale install
/*	Overwrites the dead setTableRowHeight's entry with a 5-byte JMP to
	smcSetTableRowHeights. One row per known EXE variant; the site's first bytes
	are verified before patching, so a variant's addresses are skipped (not
	misapplied) on the other EXE. */
class TableRowHeightPatch : RuntimePatch
{
public:
	void apply() // override
	{
		// Per EXE variant: { setTableRowHeight entry (patch site), table-name lookup
		// FUN_005745b0 }. The table-control vtable is self-calibrated at runtime, and
		// the +0x1a8 row-array layout is identical across variants, so only these two
		// addresses differ per build.
		static const struct { DWORD site, lookup; } aVariants[] = {
			{ 0x004EA190, 0x005745B0 },   // V1 (GoG / non-Steam BtS 3.19)
			{ 0x004EA650, 0x00575660 },   // V2 (Steam / beta Steam)
		};
		static const byte aExpected[] = {
			0x8B, 0x01,       // MOV EAX, [ECX]
			0x85, 0xC0,       // TEST EAX, EAX
			0x74              // JZ ...
		};
		for (int i = 0; i < (int)(sizeof(aVariants) / sizeof(aVariants[0])); i++)
		{
			byte* const pSite = reinterpret_cast<byte*>(aVariants[i].site);
			if (!isReadableMem(pSite, 5) ||
				!matchBytes(pSite, aExpected, NULL, ARRAYSIZE(aExpected)))
			{
				continue;
			}
			g_pfnTableLookup = reinterpret_cast<SmcTableLookupFn>(aVariants[i].lookup);
			// g_pTableCtrlVtbl is self-calibrated in the detour from the first table.
			if (!unprotectPage(pSite, 5))
			{
				smcLog("TableRowHeightPatch: unprotectPage FAILED");
				return;
			}
			INT32 iRel = static_cast<INT32>(
				reinterpret_cast<byte*>(&smcSetTableRowHeights) - (pSite + 5));
			pSite[0] = 0xE9;                                  // JMP rel32
			*reinterpret_cast<INT32*>(pSite + 1) = iRel;
			smcLog("TableRowHeightPatch: applied at 0x%p", pSite);
			return;
		}
		smcLog("TableRowHeightPatch: no matching variant; skipped");
	}
};
// MOD - END - RI

/*	In FUN_00437920 (building sort loop), after FUN_0043d810 succeeds, EDI holds
	the L-System scene node for the building. The unit path (FUN_00611110) calls
	vtable slot +8 with arg 5 on its entity to set the render layer below the water
	surface. Buildings never get this call, so they are always clipped at the waterline.

	We inject the same call here via a code cave, replacing 7 bytes at 0x004379CF or 0x00437DFF:
	  004379CF  D9 47 44        FLD  dword ptr [EDI+0x44]   <- displaced
	  004379D2  8B 54 24 64     MOV  EDX, [ESP+0x64]        <- displaced
	with JMP to cave + 2 NOPs, and executing the displaced instructions in the cave
	before jumping back to 0x004379D6.

	Cave layout (23 bytes):
	  8B 07           MOV  EAX, [EDI]          ; vtable ptr
	  8B CF           MOV  ECX, EDI            ; this ptr (__thiscall)
	  6A 05           PUSH 5                   ; render layer (below water)
	  FF 50 08        CALL [EAX+8]             ; vtable slot +8, callee cleans arg
	  D9 47 44        FLD  dword ptr [EDI+0x44]; displaced instr 1
	  8B 54 24 64     MOV  EDX, [ESP+0x64]     ; displaced instr 2
	  B8 D6 79 43 00  MOV  EAX, 0x004379D6    ; absolute return address
	  FF E0           JMP  EAX                 ; return to after patch site       */
class BuildingRenderLayerPatch : RuntimePatch
{
public:
	void apply() // override
	{
		//	Validate 7 bytes at patch site
		byte aExpected[] = {
			0xD9, 0x47, 0x44,			// FLD  dword ptr [EDI+0x44]
			0x8B, 0x54, 0x24, 0x64		// MOV  EDX, [ESP+0x64]
		};
		byte* pPatch = reinterpret_cast<byte*>(0x004379CF);
		for (int i = 0; i < ARRAYSIZE(aExpected); i++)
		{
			if (pPatch[i] != aExpected[i])
			{
				smcLog(
					"BuildingRenderLayerPatch: validation FAILED at byte %d"
					" (expected 0x%02X, got 0x%02X)",
					i, aExpected[i], pPatch[i]);
				FErrorMsg("BuildingRenderLayerPatch: unexpected code layout");
				return;
			}
		}

		//	Allocate executable code cave
		byte* pCave = reinterpret_cast<byte*>(
			VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
		if (pCave == NULL)
		{
			smcLog("BuildingRenderLayerPatch: VirtualAlloc FAILED");
			FErrorMsg("BuildingRenderLayerPatch: VirtualAlloc failed");
			return;
		}

		//	Write cave
		int ic = 0;
		pCave[ic++] = 0x8B; pCave[ic++] = 0x07;			// MOV EAX, [EDI]
		pCave[ic++] = 0x8B; pCave[ic++] = 0xCF;			// MOV ECX, EDI
		pCave[ic++] = 0x6A; pCave[ic++] = 0x05;			// PUSH 5
		pCave[ic++] = 0xFF; pCave[ic++] = 0x50; pCave[ic++] = 0x08;	// CALL [EAX+8]
		pCave[ic++] = 0xD9; pCave[ic++] = 0x47; pCave[ic++] = 0x44;	// FLD [EDI+0x44]
		pCave[ic++] = 0x8B; pCave[ic++] = 0x54;			// MOV EDX,
		pCave[ic++] = 0x24; pCave[ic++] = 0x64;			//   [ESP+0x64]
		pCave[ic++] = 0xB8;								// MOV EAX,
		*reinterpret_cast<DWORD*>(pCave + ic) = 0x004379D6;		//   0x004379D6
		ic += 4;
		pCave[ic++] = 0xFF; pCave[ic++] = 0xE0;			// JMP EAX
		//	ic == 23

		//	Patch original site: JMP to cave + 2 NOPs
		if (!unprotectPage(reinterpret_cast<LPVOID>(pPatch), 7))
		{
			smcLog("BuildingRenderLayerPatch: unprotectPage FAILED");
			VirtualFree(pCave, 0, MEM_RELEASE);
			return;
		}
		INT32 iRel = static_cast<INT32>(pCave - (pPatch + 5));
		pPatch[0] = 0xE9;
		*reinterpret_cast<INT32*>(pPatch + 1) = iRel;
		pPatch[5] = 0x90;  // NOP
		pPatch[6] = 0x90;  // NOP

		smcLog("BuildingRenderLayerPatch: applied; cave at 0x%p", pCave);
	}
};

/*	The plot-help panel width is set by a single PUSH imm8 instruction in the EXE.
	The immediate byte (0x1D = 29 by default) is the panel width in character units;
	the pixel width is approximately charUnits * (pointSize / 1.4).
	Known addresses per EXE version (instruction address; operand is at address+1):
	  Pre-steam BtS 3.19 / GoG : 0x00559A91
	  Beta Steam / Steamless   : 0x0055AD51
	The civfanatics.com/threads/693581 thread reports only one occurrence of this
	instruction in the EXE, so the two-byte validation below is sufficient, but you
	can harden it with surrounding context bytes found via Ghidra. */

/*	DAT_00c8a5d0 holds the render bucket index used for city geometry.
	Default value 0x10 (standard opaque pass). Writing 0x04 places city
	geometry in the underwater render pass, making below-water building
	portions visible through the translucent water surface.
	This is a writable data address; no VirtualProtect is needed. */
class CityBucketPatch
{
public:
	void apply()
	{
		unsigned int const uiExpected = 0x10;
		uint const aCandidates[] = { 0x00C8A5D0, 0x00C2D5C8 };
		unsigned int* pBucket = NULL;
		for (int i = 0; i < ARRAYSIZE(aCandidates); i++)
		{
			unsigned int* p = reinterpret_cast<unsigned int*>(aCandidates[i]);
			/*	On an unrecognized EXE variant the candidate address may not be
				mapped, or may sit in a read-only section (we write it below). */
			if (!isWritableMem(p, sizeof(*p)))
				continue;
			if (*p == uiExpected)
			{
				pBucket = p;
				break;
			}
		}
		if (pBucket == NULL)
		{
			smcLog(
				"CityBucketPatch: could not locate city bucket global"
				" (checked 0x%08X, 0x%08X); skipping",
				aCandidates[0], aCandidates[1]);
			return;
		}
		*pBucket = 0x04;
		smcLog("CityBucketPatch: city bucket 0x10 -> 0x04 at 0x%p", pBucket);
	}
};

/*	FUN_00602050 in Civ4BeyondSword.exe selects the flag NIF art key based on the player's era.  Each of the three era branches contains a PUSH imm32 instruction whose 4-byte immediate is the address of the string literal
	in .rdata.  We replace all three immediates with the addresses of our mutable per-era buffers so setWarFlagKey() can swap every era at once.

	All instructions are PUSH imm32 (opcode 0x68), so the patch site for each entry is always xref + 1 (the immediate field).
	
	Currently used in war indicators in the UI - the flags there would have a long pole at the bottom if not patched.

	Era order in the arrays below: 0 = ANCIENT, 1 = MEDIEVAL, 2 = MODERN.

	V1 (GoG / non-Steam BtS 3.19):
	  ANCIENT  xref 0x006020C2  str 0x00CA961C
	  MEDIEVAL xref 0x006020AC  str 0x00CA9638
	  MODERN   xref 0x0060207F  str 0x00CA9654
	V2 (Steam / beta Steam):
	  ANCIENT  xref 0x00601F02  str 0x00C4C65C
	  MEDIEVAL xref 0x00601EEC  str 0x00C4C678
	  MODERN   xref 0x00601EBF  str 0x00C4C694  */
class FlagArtKeyPatch : public RuntimePatch
{
public:
	void apply() // override
	{
		// Parallel arrays — avoid local-struct / ARRAYSIZE template issues on MSVC2010
		static const DWORD kXrefsV1[3] = { 0x006020C2u, 0x006020ACu, 0x0060207Fu };
		static const DWORD kStrsV1[3]  = { 0x00CA961Cu, 0x00CA9638u, 0x00CA9654u };
		static const DWORD kXrefsV2[3] = { 0x00601F02u, 0x00601EECu, 0x00601EBFu };
		static const DWORD kStrsV2[3]  = { 0x00C4C65Cu, 0x00C4C678u, 0x00C4C694u };
		static const char* const kNames[3] = { "ANCIENT", "MEDIEVAL", "MODERN" };
		char* const kBufs[3] = { g_flagArtAncient, g_flagArtMedieval, g_flagArtModern };

		// Patch site for each entry = xref + 1 (the PUSH imm32 operand).
		// detectExeVersion() uses the MEDIEVAL xref as its discriminator, so a
		// recognised version implies that entry is intact; the loop below
		// still validates every site individually before writing.
		int const iVersion = detectExeVersion();
		if (iVersion == 0)
		{
			smcLog(
				"FlagArtKeyPatch: EXE version not recognised; aborting");
			return;
		}
		const DWORD* const kXrefs = (iVersion == 2 ? kXrefsV2 : kXrefsV1);
		const DWORD* const kStrs  = (iVersion == 2 ? kStrsV2  : kStrsV1);


		for (int e = 0; e < 3; ++e)
		{
			DWORD* pSite = reinterpret_cast<DWORD*>(kXrefs[e] + 1);

			if (*pSite != kStrs[e])
			{
				smcLog(
					"FlagArtKeyPatch: %s validation FAILED"
					" (expected 0x%08X at 0x%p, got 0x%08X)",
					kNames[e], kStrs[e], pSite, *pSite);
				continue;
			}

			if (!unprotectPage(reinterpret_cast<LPVOID>(pSite), sizeof(DWORD)))
			{
				smcLog("FlagArtKeyPatch: unprotectPage FAILED for %s", kNames[e]);
				continue;
			}

			*pSite = reinterpret_cast<DWORD>(kBufs[e]);
			FlushInstructionCache(GetCurrentProcess(), pSite, sizeof(DWORD));

			smcLog(
				"FlagArtKeyPatch: %s xref+1 at 0x%p (was 0x%08X) -> buffer 0x%p",
				kNames[e], pSite, kStrs[e], kBufs[e]);
		}
	}
};

// MOD - START - RI - Griot flag badge
/*	FUN_006020e0 (V1; V2 0x1C0 lower) updates a unit flag's medallion actor (Medallions.kfm).
	Its plot-unit loop sets a byte local [ESP+0x13] when any unit is led, and after the loop it
	activates medallion sequence 0x5F + (byte != 0): 95 hides the badge, 96 shows the Great
	General's. We let the byte carry which kind of leader it is and use it as the offset:
	95 none, 96 Great General, 97 trained leader (Griot). Sequence 97 is RI's
	Medallions_MD_UpgradeMedallion_08_GriotMedallionON.kf (GriotMedallion node); RI's 95/96
	clips also hide that node.

	Site A, the leader test in the loop (18 bytes; ESI = CvUnit*):
	  8B CE  FF 15 <imp32>  83 F8 FF  74 05  C6 44 24 13 01
	  MOV ECX,ESI / CALL [getLeaderUnitType] / CMP EAX,-1 / JZ +5 / MOV byte [ESP+0x13],1
	-> 8D 44 24 13  50  56  E8 <rel32>  83 C4 08  90 90 90 90
	  LEA EAX,[ESP+0x13] / PUSH EAX / PUSH ESI / CALL smcFlagLeaderBadge / ADD ESP,8 / NOPs
	The helper is cdecl, so EBX/EBP/ESI/EDI survive; EAX/ECX/EDX are reloaded before use.

	Site B, the sequence id (14 bytes):
	  33 C9  38 4C 24 13  66 89 54 24 18  0F 95 C1
	  XOR ECX,ECX / CMP [ESP+0x13],CL / MOV [ESP+0x18],DX / SETNZ CL   (then ADD ECX,0x5F)
	-> CMP becomes 8A 4C 24 13 (MOV CL,[ESP+0x13]) and SETNZ becomes 90 90 90. */
static void __cdecl smcFlagLeaderBadge(CvUnit* pUnit, char* pBadge)
{
	UnitTypes const eLeader = pUnit->getLeaderUnitType();
	if (eLeader == NO_UNIT)
		return;
	if (GC.getUnitInfo(eLeader).getProductionCost() > 0)
	{
		if (*pBadge == 0)
			*pBadge = 2; // trained leader; a Great General in the stack takes precedence
	}
	else
		*pBadge = 1;
}

class FlagLeaderBadgePatch : public RuntimePatch
{
public:
	void apply() // override
	{
		static const byte aLoop[] = {
			0x8B, 0xCE,  0xFF, 0x15, 0x00, 0x00, 0x00, 0x00,  0x83, 0xF8, 0xFF,  0x74, 0x05,
			0xC6, 0x44, 0x24, 0x13, 0x01 };
		static const byte aLoopMask[] = {
			0xFF, 0xFF,  0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,  0xFF, 0xFF, 0xFF,  0xFF, 0xFF,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
		static const byte aId[] = {
			0x33, 0xC9,  0x38, 0x4C, 0x24, 0x13,  0x66, 0x89, 0x54, 0x24, 0x18,  0x0F, 0x95, 0xC1 };
		static const DWORD aLoopKnown[] = { 0x006021C7u, 0x00602007u };   // V1, V2
		static const DWORD aIdKnown[]   = { 0x00602298u, 0x006020D8u };   // V1, V2 (the XOR ECX,ECX)
		char const* szHowLoop = "";
		char const* szHowId = "";
		byte* const pLoop = smcLocate(aLoop, aLoopMask, ARRAYSIZE(aLoop), aLoopKnown, 2, 0, &szHowLoop);
		byte* const pId = smcLocate(aId, NULL, ARRAYSIZE(aId), aIdKnown, 2, 0, &szHowId);
		if (pLoop == NULL || pId == NULL)
		{
			smcLog("FlagLeaderBadgePatch: site not found (loop %p, id %p); skipped", pLoop, pId);
			return;
		}
		byte aNewLoop[18] = {
			0x8D, 0x44, 0x24, 0x13,  0x50,  0x56,  0xE8, 0x00, 0x00, 0x00, 0x00,
			0x83, 0xC4, 0x08,  0x90, 0x90, 0x90, 0x90 };
		INT32 const iRel = static_cast<INT32>(
				reinterpret_cast<byte*>(&smcFlagLeaderBadge) - (pLoop + 11));
		memcpy(aNewLoop + 7, &iRel, 4);
		byte aNewId[14];
		memcpy(aNewId, aId, sizeof(aNewId));
		aNewId[2] = 0x8A;                                        // CMP r/m8,r8 -> MOV r8,r/m8
		aNewId[11] = 0x90; aNewId[12] = 0x90; aNewId[13] = 0x90; // SETNZ CL -> NOPs
		if (!smcWrite(pId, aNewId, sizeof(aNewId)) || !smcWrite(pLoop, aNewLoop, sizeof(aNewLoop)))
		{
			smcLog("FlagLeaderBadgePatch: write FAILED");
			return;
		}
		smcLog("FlagLeaderBadgePatch: leader test at 0x%p (%s), badge id at 0x%p (%s)",
				pLoop, szHowLoop, pId, szHowId);
	}
};
// MOD - END - RI - Griot flag badge

// MOD - START - RI - Flag stack count
/*	Medallions.kfm has 7 dot slots, so a unit flag shows at most 7 dots. For bigger stacks we
	add a gamefont number to the medallion billboard (UpgradeMedallion01), built with the same
	engine text object map signs use (FUN_00608330, text at sign+0xA0). That object is 16 bytes:
	  [0] font  [1] text geometry  [2] backing plate  [3] NiNode (not owned: its parent holds it)
	Engine calls (V1 addresses; all read at runtime from CALLs in the sign builder):
	  FUN_00411d50()                          font owner; billboard font = [[owner+0x138]+0xC]
	  FUN_006a0ea0  ESI=T, push font, RET 4   init T, create its node
	  FUN_00415c60  EAX=&slot, EBX=wchar_t*   build an engine wide string in the slot, RET
	  FUN_006a0f10  ECX=T, push char, push string, RET 8   set the text (frees the string)
	  FUN_006a10e0  push NiColorA, push T, RET 0x14        size the plate to the text, colour it
	  FUN_006a0d90  EDI=T, RET                detach + free text and plate, T[3] = 0
	                (0x110 before FUN_006a0ea0, same object file; its prologue is checked)
	  FUN_004a5c50  cdecl (root, name)        find a named node
	Node refcount is at +4 (Release at 0 = vtable[0](1)); NiNode vtable +0x78 = AttachChild
	(child, 0), +0x7C = DetachChild(&out, child); local translation +0x54, scale +0x60.

	Hook 1 (update), in FUN_006020e0 (V1 0x006021AB, V2 0x1C0 lower):
	  3B D8  0F 8D <rel32>  8B 34 99      CMP EBX,EAX / JGE loop-exit / MOV ESI,[ECX+EBX*4]
	The JGE is retargeted to a cave: MOV EDI,[ESP+0x30] (the loop exit's own instruction),
	PUSH ECX (the plot's unit array: the loop reloads ECX = vector begin each pass),
	PUSH EBX (unit count), PUSH EDI (flag), [badge sync], CALL smcFlagStackCount, JMP to the
	loop exit's successor (0x0060227D). EBP (dots activated) survives the stdcall helpers.
	Colours follow the city population number (getCityBillboardSizeIconColors for a foreign
	city): owner's secondary colour as <color> markup on the text, primary on the plate.
	Hook 2 (teardown), the entry of the flag destructor FUN_006023b0 (V1; V2 0x006021F0):
	  6A FF 68 <imm32> 64 A1 00 00 00 00 ... C7 06 <vtable>   (7 bytes moved to the cave)
	The cave calls smcFlagDestroyed(this) and replays PUSH -1 / PUSH imm32 before jumping back.

	We hold a reference on the text node and on its parent, so neither can be freed (or its
	address reused) while we point at it: a medallion NIF rebuilt under a living flag shows up
	as a different parent and is torn down and rebuilt. If hook 2 fails, the cost is a leak. */
typedef DWORD (__cdecl* SmcFontOwnerFn)();
typedef byte* (__cdecl* SmcFindNodeFn)(void* pRoot, char const* szName);
typedef void (__stdcall* SmcTextPlateFn)(DWORD* pText, float fR, float fG, float fB, float fA);

static DWORD g_pfnFlagCountFontOwner = 0;  // FUN_00411d50
static DWORD g_pfnFlagCountTextInit = 0;   // FUN_006a0ea0
static DWORD g_pfnFlagCountMakeWStr = 0;   // FUN_00415c60
static DWORD g_pfnFlagCountSetText = 0;    // FUN_006a0f10
static DWORD g_pfnFlagCountPlate = 0;      // FUN_006a10e0
static DWORD g_pfnFlagCountTeardown = 0;   // FUN_006a0d90
static DWORD g_pfnFlagCountFindNode = 0;   // FUN_004a5c50
static DWORD g_pfnFlagCountUpdateProps = 0; // FUN_008f72f0 (UpdateProperties, ECX=node, no args)
static DWORD g_pfnFlagCountPlateGeom = 0;   // FUN_00435b60 (EAX=plate, ESI=&smart ptr out; called by the teardown)

static int const kFlagMedallionDots = 7; // dot slots in Medallions.kfm

struct SmcTextLayer
{
	DWORD aText[4];   // the engine text object
	byte* pNode;      // aText[3] (referenced)
	byte* pPlateGeom; // plate geometry last reshaped (referenced, so a new plate never reuses its address)
};
struct SmcFlagCount
{
	byte* pParent;          // UpgradeMedallion01 (referenced)
	SmcTextLayer kMain;     // the number on its primary-colour plate
	SmcTextLayer kBorder;   // the same digits, on a plate one border wider all round, set just behind
	int iShown;             // count on display; 0 = hidden
	PlayerTypes eShownOwner; // whose colours it is drawn in
	int iOptionsGen;        // g_iFlagCountOptionsGen it was built under; rebuilt when that moves on
};
typedef std::map<void*, SmcFlagCount*> SmcFlagCountMap;
static SmcFlagCountMap g_flagCounts;

static bool g_bFlagCountDefinesRead = false;
static float g_fFlagCountZ = 0.0f;
static float g_fFlagCountPlateWidth = 1.0f;
static float g_fFlagCountPlateHeight = 1.0f;
static float g_fFlagCountPlateX = 0.0f;
static float g_fFlagCountPlateY = 0.0f;
static float g_fFlagCountBorder = 0.0f;
// BUG option MainInterface__FlagStackCount (Map tab), refreshed live in refreshPlotHelp()
static bool g_bFlagStackCountEnabled = true;
/*	BUG options MainInterface__FlagStackCountX/Y/Scale/NumberColor/BackgroundColor/UnderlayColor
	(Map tab), refreshed live in refreshPlotHelp(). X/Y place the text node, so the plates (offset
	from the digits by the FLAG_STACK_COUNT_PLATE_* defines) move with it; the scale is the node's.
	Initial values are the option defaults. When any of them changes, refreshPlotHelp() bumps
	g_iFlagCountOptionsGen, so every readout is torn down and rebuilt at its flag's next update,
	and marks all plot flags dirty so that update comes at once. */
enum SmcFlagCountColor
{
	FLAGCOUNT_COLOR_PRIMARY,
	FLAGCOUNT_COLOR_SECONDARY,
	FLAGCOUNT_COLOR_WHITE,
	FLAGCOUNT_COLOR_BLACK,
	FLAGCOUNT_COLOR_OFF,
	NUM_FLAGCOUNT_COLORS
};
static float g_fFlagCountX = 0.0f;
static float g_fFlagCountY = 106.0f;
static float g_fFlagCountScale = 1.2f;
static int g_iFlagCountNumberColor = FLAGCOUNT_COLOR_SECONDARY;
static int g_iFlagCountBackgroundColor = FLAGCOUNT_COLOR_PRIMARY;
static int g_iFlagCountUnderlayColor = FLAGCOUNT_COLOR_BLACK;
static int g_iFlagCountOptionsGen = 0;

// The colour a part is drawn in; false = that part is off.
static bool smcFlagCountColor(int iChoice, NiColorA const& kPrimary, NiColorA const& kSecondary, NiColorA& kOut)
{
	switch (iChoice)
	{
	case FLAGCOUNT_COLOR_PRIMARY:   kOut = kPrimary; return true;
	case FLAGCOUNT_COLOR_SECONDARY: kOut = kSecondary; return true;
	case FLAGCOUNT_COLOR_WHITE:     kOut = NiColorA(1.0f, 1.0f, 1.0f, 1.0f); return true;
	case FLAGCOUNT_COLOR_BLACK:     kOut = NiColorA(0.0f, 0.0f, 0.0f, 1.0f); return true;
	}
	return false;
}

static void niAddRef(byte* p)
{
	InterlockedIncrement(reinterpret_cast<LONG*>(p + 4));
}

static void niRelease(byte* p)
{
	if (p != NULL && InterlockedDecrement(reinterpret_cast<LONG*>(p + 4)) == 0)
	{
		__asm
		{
			mov ecx, p
			mov eax, [ecx]
			push 1
			call dword ptr [eax]   // scalar deleting destructor
		}
	}
}

static void niAttachChild(byte* pParent, byte* pChild)
{
	__asm
	{
		mov ecx, pParent
		mov eax, [ecx]
		push 0
		push pChild
		call dword ptr [eax + 0x78]
	}
}

static void niDetachChild(byte* pParent, byte* pChild)
{
	byte* pOut = NULL;
	__asm
	{
		mov ecx, pParent
		mov eax, [ecx]
		push pChild
		lea edx, pOut
		push edx
		call dword ptr [eax + 0x7C]
	}
	niRelease(pOut); // the smart pointer DetachChild hands back
}

static void smcTextInit(DWORD* pText, DWORD uiFont)
{
	DWORD const fn = g_pfnFlagCountTextInit;
	__asm
	{
		mov esi, pText
		push uiFont
		call fn
	}
}

static void smcTextSetString(DWORD* pText, wchar_t const* szText)
{
	DWORD const fnMake = g_pfnFlagCountMakeWStr;
	DWORD const fnSet = g_pfnFlagCountSetText;
	__asm
	{
		push 0          // char: no vertical recentring
		push 0          // string slot, filled by FUN_00415c60
		mov eax, esp
		mov ebx, szText
		call fnMake
		mov ecx, pText
		call fnSet      // RET 8 pops both; frees the string
	}
}

/*	New geometry has no render state until UpdateProperties runs on it (the sign builder calls
	FUN_008f72f0 after attaching its text); without it the renderer skips the number. */
static void niUpdateProperties(byte* pNode)
{
	DWORD const fn = g_pfnFlagCountUpdateProps;
	__asm
	{
		mov ecx, pNode
		call fn
	}
}

static void smcTextTeardown(DWORD* pText)
{
	DWORD const fn = g_pfnFlagCountTeardown;
	__asm
	{
		mov edi, pText
		call fn
	}
}

/*	The engine plate (FUN_006a10e0) spans the text mesh's largest coordinate either way and
	sits half a line below the text origin: far wider than the digits on our flag. After each
	plate build we scale its rows (node-space x and y; NiMatrix3 is row-major, v' = M v) and
	shift it vertically, once per plate geometry. The engine only rebuilds the geometry when
	the text outgrows it; we hold a reference on the one we reshaped so a rebuilt plate can't
	come back at the same address and be skipped. */
static byte* smcTextPlateGeometry(DWORD* pText) // referenced pointer, or NULL
{
	if (pText[2] == 0 || g_pfnFlagCountPlateGeom == 0)
		return NULL;
	byte* pSlot = NULL;
	DWORD const uiPlate = pText[2];
	DWORD const fn = g_pfnFlagCountPlateGeom;
	__asm
	{
		mov eax, uiPlate
		lea esi, pSlot
		call fn
	}
	return pSlot;
}

/*	The engine plate's size before our reshape, measured as FUN_006a10e0 does: half-width =
	FUN_006b0a00, the largest |coordinate| of the text mesh (text object +0x34 -> geometry,
	+0xB4 -> data: vertex count u16 at +0xC, vertices at +0x20); height = the line height at
	[text object]+4. Used to grow the border plate by the same amount on every side. */
static bool smcTextPlateExtents(DWORD const* pText, float& fHalfWidth, float& fHeight)
{
	fHalfWidth = 0.0f;
	fHeight = 0.0f;
	if (pText[1] == 0)
		return false;
	byte const* const pTextObj = reinterpret_cast<byte const*>(pText[1]);
	byte const* const pLine = *reinterpret_cast<byte* const*>(pTextObj);
	byte const* const pGeom = *reinterpret_cast<byte* const*>(pTextObj + 0x34);
	if (pLine == NULL || pGeom == NULL)
		return false;
	fHeight = *reinterpret_cast<float const*>(pLine + 4);
	byte const* const pData = *reinterpret_cast<byte* const*>(pGeom + 0xB4);
	if (pData == NULL)
		return false;
	int const iFloats = 3 * *reinterpret_cast<unsigned short const*>(pData + 0xC);
	float const* const pVerts = *reinterpret_cast<float* const*>(pData + 0x20);
	if (pVerts == NULL)
		return false;
	for (int i = 0; i < iFloats; i++)
		fHalfWidth = std::max(fHalfWidth, (float)fabs(pVerts[i]));
	return fHalfWidth > 0.0f && fHeight > 0.0f;
}

static void smcTextLayerReshape(SmcTextLayer& kLayer, float fWidth, float fHeight, float fShiftX, float fShiftY, float fShiftZ)
{
	byte* const pGeom = smcTextPlateGeometry(kLayer.aText);
	if (pGeom == NULL)
		return;
	if (pGeom == kLayer.pPlateGeom) // already reshaped
	{
		niRelease(pGeom);
		return;
	}
	niRelease(kLayer.pPlateGeom);
	kLayer.pPlateGeom = pGeom; // keeps the getter's reference
	float* const pRotate = reinterpret_cast<float*>(pGeom + 0x30);
	for (int i = 0; i < 3; i++)
	{
		pRotate[i] *= fWidth;       // row 0: node-space x
		pRotate[3 + i] *= fHeight;  // row 1: node-space y
	}
	reinterpret_cast<float*>(pGeom + 0x54)[0] += fShiftX;
	reinterpret_cast<float*>(pGeom + 0x54)[1] += fShiftY;
	reinterpret_cast<float*>(pGeom + 0x54)[2] += fShiftZ;
}

static bool smcTextLayerCreate(SmcTextLayer& kLayer, DWORD uiFont, byte* pParent, float fZ)
{
	smcTextInit(kLayer.aText, uiFont);
	kLayer.pNode = reinterpret_cast<byte*>(kLayer.aText[3]);
	if (kLayer.pNode == NULL)
		return false;
	niAddRef(kLayer.pNode);
	niAttachChild(pParent, kLayer.pNode);
	float* const pTranslate = reinterpret_cast<float*>(kLayer.pNode + 0x54);
	pTranslate[0] = g_fFlagCountX;
	pTranslate[1] = g_fFlagCountY;
	pTranslate[2] = fZ;
	return true;
}

/*	pPlate NULL = no plate: the engine plate is never built for this text object (T[2] stays 0),
	so the reshape skips it too. Turning a plate on later goes through a rebuild of the entry. */
static void smcTextLayerSet(SmcTextLayer& kLayer, wchar_t const* szText, NiColorA const* pPlate)
{
	smcTextSetString(kLayer.aText, szText);
	if (pPlate != NULL)
		reinterpret_cast<SmcTextPlateFn>(g_pfnFlagCountPlate)(kLayer.aText, pPlate->r, pPlate->g, pPlate->b, 1.0f);
}

static void smcTextLayerShow(SmcTextLayer& kLayer, float fScale)
{
	if (kLayer.pNode != NULL)
		*reinterpret_cast<float*>(kLayer.pNode + 0x60) = fScale;
}

static void smcTextLayerRelease(SmcTextLayer& kLayer, byte* pParent)
{
	if (kLayer.pNode == NULL) // never created
		return;
	smcTextTeardown(kLayer.aText);
	niRelease(kLayer.pPlateGeom);
	niDetachChild(pParent, kLayer.pNode);
	niRelease(kLayer.pNode);
}

static void smcFlagCountRelease(SmcFlagCount* pEntry)
{
	smcTextLayerRelease(pEntry->kBorder, pEntry->pParent);
	smcTextLayerRelease(pEntry->kMain, pEntry->pParent);
	niRelease(pEntry->pParent);
	delete pEntry;
}

static void __stdcall smcFlagStackCount(byte* pFlag, int iCount, CvUnit* const* ppUnits)
{
	SmcFlagCountMap::iterator it = g_flagCounts.find(pFlag);
	SmcFlagCount* pEntry = (it == g_flagCounts.end() ? NULL : it->second);
	if (iCount <= kFlagMedallionDots || !g_bFlagStackCountEnabled) // off: every stack is treated as fitting the dots
	{
		if (pEntry != NULL && pEntry->iShown != 0)
		{
			smcTextLayerShow(pEntry->kMain, 0.0f); // hide
			smcTextLayerShow(pEntry->kBorder, 0.0f);
			pEntry->iShown = 0;
		}
		return;
	}
	byte* const pRoot = *reinterpret_cast<byte**>(pFlag + 0xC);
	if (pRoot == NULL || ppUnits == NULL || ppUnits[0] == NULL)
		return;
	byte* const pParent = reinterpret_cast<SmcFindNodeFn>(g_pfnFlagCountFindNode)(pRoot, "UpgradeMedallion01");
	if (pParent == NULL)
		return;
	// Medallion NIF rebuilt, or the readout options changed (position, scale and the plates
	// are set up once per entry, so a fresh build is the simple way to apply them)
	if (pEntry != NULL && (pEntry->pParent != pParent || pEntry->iOptionsGen != g_iFlagCountOptionsGen))
	{
		smcFlagCountRelease(pEntry);
		g_flagCounts.erase(it);
		pEntry = NULL;
	}
	if (pEntry == NULL)
	{
		if (!g_bFlagCountDefinesRead)
		{
			g_bFlagCountDefinesRead = true;
			g_fFlagCountZ = GC.getDefineFLOAT("FLAG_STACK_COUNT_Z");
			g_fFlagCountPlateWidth = GC.getDefineFLOAT("FLAG_STACK_COUNT_PLATE_WIDTH");
			g_fFlagCountPlateHeight = GC.getDefineFLOAT("FLAG_STACK_COUNT_PLATE_HEIGHT");
			g_fFlagCountPlateX = GC.getDefineFLOAT("FLAG_STACK_COUNT_PLATE_X");
			g_fFlagCountPlateY = GC.getDefineFLOAT("FLAG_STACK_COUNT_PLATE_Y");
			g_fFlagCountBorder = GC.getDefineFLOAT("FLAG_STACK_COUNT_BORDER");
		}
		DWORD const uiOwner = reinterpret_cast<SmcFontOwnerFn>(g_pfnFlagCountFontOwner)();
		DWORD const uiFont = *reinterpret_cast<DWORD*>(*reinterpret_cast<DWORD*>(uiOwner + 0x138) + 0xC);
		pEntry = new SmcFlagCount;
		memset(pEntry, 0, sizeof(SmcFlagCount));
		pEntry->eShownOwner = NO_PLAYER;
		pEntry->iOptionsGen = g_iFlagCountOptionsGen;
		pEntry->pParent = pParent;
		niAddRef(pParent);
		// Toward the camera is +z: the engine puts each plate 1 behind its text. Both layers sit
		// at the same depth (their digits are identical and coincide); only the border plate is
		// pushed slightly further back. The flag billboard doesn't face the camera squarely, so a
		// bigger depth gap shows as a vertical shift (a 2-unit gap cut off the bottom border).
		if (!smcTextLayerCreate(pEntry->kMain, uiFont, pParent, g_fFlagCountZ)
				|| !smcTextLayerCreate(pEntry->kBorder, uiFont, pParent, g_fFlagCountZ))
		{
			smcFlagCountRelease(pEntry);
			return;
		}
		g_flagCounts[pFlag] = pEntry;
	}
	// The flag's colours: the plot's first unit is the one the flag belongs to
	PlayerTypes const eOwner = ppUnits[0]->getOwnerINLINE();
	if (pEntry->iShown != iCount || pEntry->eShownOwner != eOwner)
	{
		CvPlayerColorInfo& kPlayerColor = GC.getPlayerColorInfo(GET_PLAYER(eOwner).getPlayerColor());
		NiColorA const& kPrimary = GC.getColorInfo((ColorTypes)kPlayerColor.getColorTypePrimary()).getColor();
		NiColorA const& kSecondary = GC.getColorInfo((ColorTypes)kPlayerColor.getColorTypeSecondary()).getColor();
		// Each part's colour from its option; an Off number gets alpha 0 in the markup (both
		// layers carry the digits), an Off background or underlay gets no plate.
		NiColorA kNumber(0.0f, 0.0f, 0.0f, 0.0f);
		NiColorA kBackground(0.0f, 0.0f, 0.0f, 0.0f);
		NiColorA kUnderlay(0.0f, 0.0f, 0.0f, 0.0f);
		bool const bNumber = smcFlagCountColor(g_iFlagCountNumberColor, kPrimary, kSecondary, kNumber);
		bool const bBackground = smcFlagCountColor(g_iFlagCountBackgroundColor, kPrimary, kSecondary, kBackground);
		bool const bUnderlay = smcFlagCountColor(g_iFlagCountUnderlayColor, kPrimary, kSecondary, kUnderlay);
		CvWString const szCount = CvWString::format(SETCOLR L"%d" ENDCOLR, (int)(kNumber.r * 255.0f),
				(int)(kNumber.g * 255.0f), (int)(kNumber.b * 255.0f), bNumber ? 255 : 0, iCount);
		smcTextLayerSet(pEntry->kMain, szCount.GetCString(), bBackground ? &kBackground : NULL);
		// Underlay: the same text, so the engine plate has the same base size, grown by the border
		// width on each side. Its extents come from the main layer's text mesh, not its plate.
		float fHalfWidth = 0.0f;
		float fLineHeight = 0.0f;
		bool const bBorder = (bUnderlay && g_fFlagCountBorder > 0.0f
				&& smcTextPlateExtents(pEntry->kMain.aText, fHalfWidth, fLineHeight));
		if (bBorder)
		{
			smcTextLayerSet(pEntry->kBorder, szCount.GetCString(), &kUnderlay);
			float const fHalfHeight = 0.5f * fLineHeight;
			smcTextLayerReshape(pEntry->kBorder,
					(g_fFlagCountPlateWidth * fHalfWidth + g_fFlagCountBorder) / fHalfWidth,
					(g_fFlagCountPlateHeight * fHalfHeight + g_fFlagCountBorder) / fHalfHeight,
					g_fFlagCountPlateX, g_fFlagCountPlateY, -0.3f);
			niUpdateProperties(pEntry->kBorder.pNode);
		}
		smcTextLayerReshape(pEntry->kMain, g_fFlagCountPlateWidth, g_fFlagCountPlateHeight,
				g_fFlagCountPlateX, g_fFlagCountPlateY, 0.0f);
		niUpdateProperties(pEntry->kMain.pNode); // the new text and plate geometry need render state
		smcTextLayerShow(pEntry->kMain, g_fFlagCountScale);
		smcTextLayerShow(pEntry->kBorder, bBorder ? g_fFlagCountScale : 0.0f);
		pEntry->iShown = iCount;
		pEntry->eShownOwner = eOwner;
	}
}

// MOD - START - RI - Griot flag badge
/*	The badge activation (FUN_00938330, the actor's ActivateSequence) never deactivates the
	badge shown before, so a stale 97 kept beating a newly activated 96 (same channels, same
	priority, first one wins). Called from the loop-exit cave with the badge byte (0/1/2) just
	before the badge is activated: deactivates the other two badge sequences through the
	actor's DeactivateSequence (FUN_009383d0, thiscall (id, fEaseOut), RET 8). It returns
	harmlessly for a sequence that isn't loaded or isn't active. Actor = [[flag+0x78]]. */
static DWORD g_pfnFlagActorDeactivate = 0; // FUN_009383d0

static void smcActorDeactivate(byte* pActor, DWORD uiId)
{
	DWORD const fn = g_pfnFlagActorDeactivate;
	__asm
	{
		push 0          // fEaseOut = 0.0f
		push uiId
		mov ecx, pActor
		call fn
	}
}

static void __stdcall smcFlagBadgeSync(byte* pFlag, int iBadge)
{
	if (g_pfnFlagActorDeactivate == 0)
		return;
	byte* const pWrapper = *reinterpret_cast<byte**>(pFlag + 0x78);
	if (pWrapper == NULL)
		return;
	byte* const pActor = *reinterpret_cast<byte**>(pWrapper);
	if (pActor == NULL)
		return;
	for (int i = 0; i < 3; i++)
	{
		if (i != iBadge)
			smcActorDeactivate(pActor, 0x5F + i);
	}
}
// MOD - END - RI - Griot flag badge

static void __stdcall smcFlagDestroyed(void* pFlag)
{
	SmcFlagCountMap::iterator it = g_flagCounts.find(pFlag);
	if (it == g_flagCounts.end())
		return;
	smcFlagCountRelease(it->second);
	g_flagCounts.erase(it);
}

// Absolute target of the E8 rel32 CALL at p.
static DWORD smcCallTarget(byte const* p)
{
	return reinterpret_cast<DWORD>(p + 5) + *reinterpret_cast<INT32 const*>(p + 1);
}

class FlagStackCountPatch : public RuntimePatch
{
public:
	void apply() // override
	{
		// Sign builder, from the font-owner CALL to the set-text CALL (V1 0x0060853E).
		static const byte aSign[] = {
			0xE8, 0x00, 0x00, 0x00, 0x00,          // +0x00 CALL FUN_00411d50
			0x8B, 0x80, 0x38, 0x01, 0x00, 0x00,    //       MOV EAX,[EAX+0x138]
			0x8B, 0x40, 0x0C,                      //       MOV EAX,[EAX+0xC]
			0x8B, 0xB5, 0xA0, 0x00, 0x00, 0x00,    //       MOV ESI,[EBP+0xA0]
			0x50,                                  //       PUSH EAX
			0xE8, 0x00, 0x00, 0x00, 0x00,          // +0x15 CALL FUN_006a0ea0
			0x83, 0x7C, 0x24, 0x00, 0x08,          //       CMP [ESP+x],8
			0x8B, 0x5C, 0x24, 0x00,                //       MOV EBX,[ESP+x]
			0x6A, 0x00,  0x73, 0x04,               //       PUSH 0 / JNC +4
			0x8D, 0x5C, 0x24, 0x00,                //       LEA EBX,[ESP+x]
			0x51,  0x8B, 0xC4,                     //       PUSH ECX / MOV EAX,ESP
			0x89, 0x64, 0x24, 0x00,                //       MOV [ESP+x],ESP
			0xE8, 0x00, 0x00, 0x00, 0x00,          // +0x32 CALL FUN_00415c60
			0x8B, 0x8D, 0xA0, 0x00, 0x00, 0x00,    //       MOV ECX,[EBP+0xA0]
			0xE8, 0x00, 0x00, 0x00, 0x00 };        // +0x3D CALL FUN_006a0f10
		static const byte aSignMask[] = {
			0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
			0xFF, 0xFF, 0xFF,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
			0xFF,
			0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0x00, 0xFF,
			0xFF, 0xFF, 0xFF, 0x00,
			0xFF, 0xFF,  0xFF, 0xFF,
			0xFF, 0xFF, 0xFF, 0x00,
			0xFF,  0xFF, 0xFF,
			0xFF, 0xFF, 0xFF, 0x00,
			0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
			0xFF, 0x00, 0x00, 0x00, 0x00 };
		// Plate: MOV EDX,[EBP+0xA0] / PUSH EDX / CALL FUN_006a10e0 (V1 0x006085C0)
		static const byte aPlate[] = { 0x8B, 0x95, 0xA0, 0x00, 0x00, 0x00, 0x52, 0xE8 };
		// Marker lookup: PUSH "StrategyTextMarker" / PUSH EAX / CALL FUN_004a5c50 / ADD ESP,8 (V1 0x00608626)
		static const byte aFind[]     = { 0x68, 0x00, 0x00, 0x00, 0x00, 0x50, 0xE8, 0x00, 0x00, 0x00, 0x00, 0x83, 0xC4, 0x08 };
		static const byte aFindMask[] = { 0xFF, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF };
		// FUN_006a0d90 prologue (teardown)
		static const byte aTeardown[] = {
			0x64, 0xA1, 0x00, 0x00, 0x00, 0x00,  0x6A, 0xFF,  0x68, 0x00, 0x00, 0x00, 0x00,  0x50,
			0x64, 0x89, 0x25, 0x00, 0x00, 0x00, 0x00,  0x8B, 0x47, 0x04,  0x83, 0xEC, 0x0C };
		static const byte aTeardownMask[] = {
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,  0xFF, 0xFF,  0xFF, 0x00, 0x00, 0x00, 0x00,  0xFF,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,  0xFF, 0xFF, 0xFF,  0xFF, 0xFF, 0xFF };
		// Hook 1: CMP EBX,EAX / JGE <loop exit> / MOV ESI,[ECX+EBX*4] in FUN_006020e0
		static const byte aLoopExit[]     = { 0x3B, 0xD8, 0x0F, 0x8D, 0x00, 0x00, 0x00, 0x00, 0x8B, 0x34, 0x99 };
		static const byte aLoopExitMask[] = { 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF };
		// Hook 2: flag destructor FUN_006023b0 entry, through the vtable store
		static const byte aDtor[] = {
			0x6A, 0xFF,  0x68, 0x00, 0x00, 0x00, 0x00,  0x64, 0xA1, 0x00, 0x00, 0x00, 0x00,  0x50,
			0x64, 0x89, 0x25, 0x00, 0x00, 0x00, 0x00,  0x51,  0x56,  0x8B, 0xF1,  0x57,
			0x89, 0x74, 0x24, 0x08,  0xC7, 0x06 };
		static const byte aDtorMask[] = {
			0xFF, 0xFF,  0xFF, 0x00, 0x00, 0x00, 0x00,  0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,  0xFF,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,  0xFF,  0xFF,  0xFF, 0xFF,  0xFF,
			0xFF, 0xFF, 0xFF, 0xFF,  0xFF, 0xFF };
		static const DWORD aSignKnown[]     = { 0x0060853Eu, 0x0060834Eu };   // V1, V2 (V2 confirmed in Ghidra)
		static const DWORD aLoopExitKnown[] = { 0x006021ABu, 0x00601FEBu };   // V1, V2
		static const DWORD aDtorKnown[]     = { 0x006023B0u, 0x006021F0u };   // V1, V2

		char const* szHowSign = "";
		char const* szHowLoop = "";
		char const* szHowDtor = "";
		byte* const pSign = smcLocate(aSign, aSignMask, ARRAYSIZE(aSign), aSignKnown, 2, 0x4000, &szHowSign);
		byte* const pLoop = smcLocate(aLoopExit, aLoopExitMask, ARRAYSIZE(aLoopExit), aLoopExitKnown, 2, 0, &szHowLoop);
		byte* const pDtor = smcLocate(aDtor, aDtorMask, ARRAYSIZE(aDtor), aDtorKnown, 2, 0, &szHowDtor);
		if (pSign == NULL || pLoop == NULL || pDtor == NULL)
		{
			smcLog("FlagStackCountPatch: site not found (sign %p, loop %p, dtor %p); skipped", pSign, pLoop, pDtor);
			return;
		}
		byte* const pPlate = findBytes(pSign, pSign + 0x100, aPlate, NULL, ARRAYSIZE(aPlate));
		byte* const pFind = findBytes(pSign, pSign + 0x180, aFind, aFindMask, ARRAYSIZE(aFind));
		// UpdateProperties: MOV ECX,[EDI] / ADD ESP,8 / CALL FUN_008f72f0 (V1 0x006087A0)
		static const byte aProps[] = { 0x8B, 0x0F, 0x83, 0xC4, 0x08, 0xE8 };
		byte* const pProps = findBytes(pSign, pSign + 0x300, aProps, NULL, ARRAYSIZE(aProps));
		if (pPlate == NULL || pFind == NULL || pProps == NULL)
		{
			smcLog("FlagStackCountPatch: plate/find/properties call not found near sign builder 0x%p; skipped", pSign);
			return;
		}
		g_pfnFlagCountUpdateProps = smcCallTarget(pProps + 5);
		g_pfnFlagCountFontOwner = smcCallTarget(pSign);
		g_pfnFlagCountTextInit  = smcCallTarget(pSign + 0x15);
		g_pfnFlagCountMakeWStr  = smcCallTarget(pSign + 0x32);
		g_pfnFlagCountSetText   = smcCallTarget(pSign + 0x3D);
		g_pfnFlagCountPlate     = smcCallTarget(pPlate + 7);
		g_pfnFlagCountFindNode  = smcCallTarget(pFind + 6);
		byte* const pTeardown = reinterpret_cast<byte*>(g_pfnFlagCountTextInit - 0x110);
		if (!isReadableMem(pTeardown, ARRAYSIZE(aTeardown))
				|| !matchBytes(pTeardown, aTeardown, aTeardownMask, ARRAYSIZE(aTeardown)))
		{
			smcLog("FlagStackCountPatch: text teardown not at 0x%p; skipped", pTeardown);
			return;
		}
		g_pfnFlagCountTeardown = reinterpret_cast<DWORD>(pTeardown);
		// Plate geometry getter: the teardown's LEA ESI,[ESP+0x14] / CALL FUN_00435b60 at +0x7B (V1 0x006A0E0B)
		{
			static const byte aGetPlate[] = { 0x8D, 0x74, 0x24, 0x14, 0xE8 };
			if (isReadableMem(pTeardown + 0x7B, 9) && matchBytes(pTeardown + 0x7B, aGetPlate, NULL, ARRAYSIZE(aGetPlate)))
				g_pfnFlagCountPlateGeom = smcCallTarget(pTeardown + 0x7F);
			else
				smcLog("FlagStackCountPatch: plate geometry getter not found; plates keep the engine size");
		}

		// Hook 1: JGE target -> cave
		byte* const pJge = pLoop + 2;
		byte* const pExit = reinterpret_cast<byte*>(reinterpret_cast<DWORD>(pJge + 6)
				+ *reinterpret_cast<INT32*>(pJge + 2));
		static const byte aExitInstr[] = { 0x8B, 0x7C, 0x24, 0x30 }; // MOV EDI,[ESP+0x30]
		if (!isReadableMem(pExit, ARRAYSIZE(aExitInstr))
				|| !matchBytes(pExit, aExitInstr, NULL, ARRAYSIZE(aExitInstr)))
		{
			smcLog("FlagStackCountPatch: loop exit at 0x%p is not MOV EDI,[ESP+0x30]; skipped", pExit);
			return;
		}
		// MOD - START - RI - Griot flag badge
		/*	The badge activation CALL sits 0x140 after the loop-exit CMP (V1 0x006022EB:
			57 8B CB E8 = PUSH EDI / MOV ECX,EBX / CALL FUN_00938330). DeactivateSequence
			(FUN_009383d0) is 0xA0 after the activate; check that its CALL at +0x11 goes to the
			same sequence lookup (FUN_004607a0) as the activate's first CALL at +0x15. */
		{
			static const byte aActivate[] = { 0x57, 0x8B, 0xCB, 0xE8 };
			byte* const pActivateCall = pLoop + 0x140 - 3;
			if (isReadableMem(pActivateCall, 8) && matchBytes(pActivateCall, aActivate, NULL, ARRAYSIZE(aActivate)))
			{
				byte* const pActivate = reinterpret_cast<byte*>(smcCallTarget(pActivateCall + 3));
				byte* const pDeactivate = pActivate + 0xA0;
				if (isReadableMem(pActivate + 0x15, 5) && pActivate[0x15] == 0xE8
						&& isReadableMem(pDeactivate + 0x11, 5) && pDeactivate[0x11] == 0xE8
						&& smcCallTarget(pActivate + 0x15) == smcCallTarget(pDeactivate + 0x11))
				{
					g_pfnFlagActorDeactivate = reinterpret_cast<DWORD>(pDeactivate);
				}
			}
			smcLog("FlagStackCountPatch: badge deactivate %s (0x%08X)",
					g_pfnFlagActorDeactivate != 0 ? "found" : "NOT found, stale badges stay", g_pfnFlagActorDeactivate);
		}
		// MOD - END - RI - Griot flag badge
		SmcCave caveLoop(48);
		// smcFlagStackCount's arguments go first: ECX (the unit array) dies in the badge call.
		caveLoop.op(0x8B, 0x7C, 0x24, 0x30)    // MOV EDI,[ESP+0x30]
				.op(0x51)                      // PUSH ECX  (plot unit array)
				.op(0x53)                      // PUSH EBX  (unit count)
				.op(0x57)                      // PUSH EDI  (flag)
				// MOD - START - RI - Griot flag badge
				.op(0x0F, 0xB6, 0x44, 0x24).op(0x1F) // MOVZX EAX,byte [ESP+0x1F]  (badge 0/1/2: [ESP+0x13] before the 3 pushes)
				.op(0x50)                      // PUSH EAX
				.op(0x57)                      // PUSH EDI  (flag)
				.call(reinterpret_cast<void const*>(&smcFlagBadgeSync))
				// MOD - END - RI - Griot flag badge
				.call(reinterpret_cast<void const*>(&smcFlagStackCount))
				.jmp(pExit + 4);
		// Hook 2: destructor entry -> cave
		SmcCave caveDtor(32);
		caveDtor.op(0x51)                      // PUSH ECX  (preserve this)
				.op(0x51)                      // PUSH ECX  (argument)
				.call(reinterpret_cast<void const*>(&smcFlagDestroyed))
				.op(0x59)                      // POP ECX
				.op(0x6A, 0xFF)                // PUSH -1
				.op(0x68).imm32(*reinterpret_cast<DWORD*>(pDtor + 3)) // PUSH <SEH handler>
				.jmp(pDtor + 7);
		if (!caveLoop.ok() || !caveDtor.ok())
		{
			smcLog("FlagStackCountPatch: cave allocation FAILED");
			return;
		}
		if (!caveDtor.install(pDtor, 7))
		{
			smcLog("FlagStackCountPatch: destructor hook install FAILED");
			return;
		}
		FlushInstructionCache(GetCurrentProcess(), caveLoop.base(), caveLoop.size());
		INT32 const iRel = static_cast<INT32>(caveLoop.base() - (pJge + 6));
		if (!smcWriteValue(pJge + 2, iRel))
		{
			smcLog("FlagStackCountPatch: loop-exit retarget FAILED (destructor hook stays, harmless)");
			return;
		}
		smcLog("FlagStackCountPatch: sign builder 0x%p (%s), loop exit 0x%p (%s), destructor 0x%p (%s), teardown 0x%p, update properties 0x%08X",
				pSign, szHowSign, pLoop, szHowLoop, pDtor, szHowDtor, pTeardown, g_pfnFlagCountUpdateProps);
	}
};
// MOD - END - RI - Flag stack count

/*	Routes the per-tile bridge art key through a mutable global so Realism's six
	route types each reach their own bridge NIF slot.

	Two-part patch using a single VirtualAlloc block of 8 caves:

	(a) FUN_005f89a0 PUSH sites — four PUSH imm32 (5 bytes each) are replaced
	    with JMP to a 14-byte cave:
	        50           PUSH EAX
	        A1 [ptr]     MOV EAX, [g_pBridgeArtKey]
	        87 04 24     XCHG [ESP], EAX              ; put ptr on stack, EAX restored
	        E9 [rel32]   JMP push_site+5
	    Note: PUSH dword ptr [mem32] (FF 35 ...) encodes as 6 bytes, not 5, so
	    in-place patching is impossible; a cave is required.

	(b) FUN_005f8ef0 sites — four JMP-to-cave patches that compute
	    g_pBridgeArtKey = g_bridgeArtKeys[route_type], preserving EAX, then
	    re-execute the displaced CMP/MOV/JNZ bytes.

	Cave block layout: [0..63] four 16-byte PUSH caves; [64..255] four 48-byte
	FUN_005f8ef0 caves (40 bytes EBP, 43 bytes EDI); [256..351] the two 48-byte
	FUN_005f9280 caves of part (c).

	(c) RI - Bridge art rebuild. FUN_005f9280 reuses an existing bridge object
	    when plot (+0x74), edge (+0x78) and vanilla kind (+0x80) match, so a
	    Road -> Paved upgrade (both kind 0) kept the wooden NIF. A tag cave after
	    CALL FUN_005f89a0 stamps the new object's g_bridgeArtKeys row into the
	    padding byte +0x7D, and a match cave also requires bridgeArtKeyMatches()
	    for that row. A mismatching object stays flagged at +0x7C and the
	    FUN_005f8ef0 cleanup loop destroys it; a fresh one is built. Docks
	    (kind 2) keep the vanilla match. Both caves install or neither does.

	V1 addresses (GoG / non-Steam BtS 3.19):
	  PUSH sites:  005f8a10, 005f8a87 (imm 0x00CA9130)
	               005f8acc, 005f8b33 (imm 0x00CA9120)
	  EF sites:    005f9042 EBP 13b → 005f904f
	               005f9064 EDI 16b → 005f9074
	               005f9158 EBP 13b → 005f9165
	               005f917a EDI 16b → 005f918a
	V2 addresses (Steam / beta Steam):
	  PUSH sites:  005f8a90, 005f8b07 (imm 0x00C4C170)
	               005f8b4c, 005f8bb3 (imm 0x00C4C160)
	  EF sites:    005f90c2 EBP 13b → 005f90cf
	               005f90e4 EDI 16b → 005f90f4
	               005f91d8 EBP 13b → 005f91e5
	               005f91fa EDI 16b → 005f920a
	Part (c) sites (V2 = V1 + 0x80):
	  match:       005f92cd 8b → hit 005f92da / miss 005f92d5
	  tag:         005f9354 5b → 005f9359                                       */
class BridgeRouteTypePatch : public RuntimePatch
{
public:
	void apply() // override
	{

		// ---- Address tables — V1 (GoG / non-Steam BtS 3.19) ----

		static const uint  kPushSitesV1[4] = {
			0x005f8a10u, 0x005f8a87u, 0x005f8accu, 0x005f8b33u
		};
		static const DWORD kPushImmsV1[4] = {
			0x00CA9130u, 0x00CA9130u, 0x00CA9120u, 0x00CA9120u
		};
		static const uint  kEfPatchV1[4]  = {
			0x005f9042u, 0x005f9064u, 0x005f9158u, 0x005f917au
		};
		static const uint  kEfReturnV1[4] = {
			0x005f904fu, 0x005f9074u, 0x005f9165u, 0x005f918au
		};

		// ---- Address tables — V2 (Steam / beta Steam) ----

		static const uint  kPushSitesV2[4] = {
			0x005f8a90u, 0x005f8b07u, 0x005f8b4cu, 0x005f8bb3u
		};
		static const DWORD kPushImmsV2[4] = {
			0x00C4C170u, 0x00C4C170u, 0x00C4C160u, 0x00C4C160u
		};
		static const uint  kEfPatchV2[4]  = {
			0x005f90c2u, 0x005f90e4u, 0x005f91d8u, 0x005f91fau
		};
		static const uint  kEfReturnV2[4] = {
			0x005f90cfu, 0x005f90f4u, 0x005f91e5u, 0x005f920au
		};

		static const int kEfDisplace[4] = { 13, 16, 13, 16 };

		/*	Version comes from the central detector; every PUSH/EF site below
			is still validated individually before being written. */
		int const iVersion = detectExeVersion();
		if (iVersion == 0)
		{
			smcLog(
				"BridgeRouteTypePatch: EXE version not recognised; aborting");
			return;
		}
		const uint*  const kPushSites = (iVersion == 2 ? kPushSitesV2 : kPushSitesV1);
		const DWORD* const kPushImms  = (iVersion == 2 ? kPushImmsV2  : kPushImmsV1);
		const uint*  const kEfPatch   = (iVersion == 2 ? kEfPatchV2   : kEfPatchV1);
		const uint*  const kEfReturn  = (iVersion == 2 ? kEfReturnV2  : kEfReturnV1);

		DWORD const uiPtrAddr     = reinterpret_cast<DWORD>(&g_pBridgeArtKey);
		DWORD const uiArtKeysBase = reinterpret_cast<DWORD>(g_bridgeArtKeys);

		//	Single allocation: 4×16 PUSH caves, 4×48 EF caves, then 2×48 part (c)
		//	caves = 352 bytes
		static const int kPushCaveStride = 16;  // 14 bytes used
		static const int kEfCaveStride   = 48;  // 43 bytes used (EDI max)
		// MOD - START - RI - Bridge art rebuild
		static const int kArtCaveStride  = 48;  // 41 bytes used (match cave)
		// MOD - END - RI - Bridge art rebuild
		byte* const pCaveBlock = reinterpret_cast<byte*>(VirtualAlloc(
			NULL,
			4 * kPushCaveStride + 4 * kEfCaveStride + 2 * kArtCaveStride,
			MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
		if (!pCaveBlock)
		{
			smcLog(
				"BridgeRouteTypePatch: VirtualAlloc FAILED; aborting");
			return;
		}
		byte* const pPushCaveBase = pCaveBlock;
		byte* const pEfCaveBase   = pCaveBlock + 4 * kPushCaveStride;

		// ================================================================
		// Part 1 — PUSH-site caves in FUN_005f89a0
		// ================================================================

		int iPushPatched = 0;
		for (int i = 0; i < 4; i++)
		{
			byte* pSite = reinterpret_cast<byte*>(kPushSites[i]);
			if (pSite[0] != 0x68 ||
				*reinterpret_cast<DWORD*>(pSite + 1) != kPushImms[i])
			{
				smcLog(
					"BridgeRouteTypePatch: PUSH site %d at 0x%08X:"
					" unexpected bytes; skipping", i, kPushSites[i]);
				continue;
			}

			byte* pCave = pPushCaveBase + i * kPushCaveStride;
			int ic = 0;

			pCave[ic++] = 0x50;                                          // PUSH EAX
			pCave[ic++] = 0xA1;                                          // MOV EAX, [imm32]
			*reinterpret_cast<DWORD*>(pCave + ic) = uiPtrAddr; ic += 4;
			pCave[ic++] = 0x87; pCave[ic++] = 0x04; pCave[ic++] = 0x24; // XCHG [ESP], EAX
			pCave[ic++] = 0xE9;                                          // JMP rel32
			DWORD const uiRetPush = kPushSites[i] + 5;
			*reinterpret_cast<INT32*>(pCave + ic) = static_cast<INT32>(
				uiRetPush - (reinterpret_cast<DWORD>(pCave + ic) + 4)); ic += 4;
			//	ic == 14

			FAssert(ic <= kPushCaveStride);

			if (!unprotectPage(reinterpret_cast<LPVOID>(pSite), 5))
			{
				smcLog(
					"BridgeRouteTypePatch: unprotectPage FAILED for PUSH site %d"
					" at 0x%08X", i, kPushSites[i]);
				continue;
			}
			pSite[0] = 0xE9;
			*reinterpret_cast<INT32*>(pSite + 1) = static_cast<INT32>(
				reinterpret_cast<DWORD>(pCave) - (kPushSites[i] + 5));
			FlushInstructionCache(GetCurrentProcess(), pSite, 5);

			smcLog(
				"BridgeRouteTypePatch: PUSH cave %d at 0x%p, patch 0x%08X,"
				" return 0x%08X", i, pCave, kPushSites[i], uiRetPush);
			iPushPatched++;
		}
		smcLog("BridgeRouteTypePatch: installed %d/4 PUSH caves in FUN_005f89a0",
				iPushPatched);

		// ================================================================
		// Part 2 — g_pBridgeArtKey update caves in FUN_005f8ef0
		//
		//  EBP (13 bytes displaced):
		//    83 BD 84 00 00 00 01  CMP dword ptr [EBP+0x84], 1
		//    B1 01  75 02  8A D1   MOV CL,1 / JNZ+2 / MOV DL,CL
		//  EDI (16 bytes displaced):
		//    83 BF 84 00 00 00 01  CMP dword ptr [EDI+0x84], 1
		//    C6 44 24 12 01        MOV [ESP+0x12], 1
		//    75 02  B2 01           JNZ+2 / MOV DL,1
		//
		//  Cave: PUSH EAX; MOV EAX,[reg+84]; SHL 6; ADD base; MOV[ptr],EAX;
		//        POP EAX; [displaced]; PUSH ret; RET
		// ================================================================

		static const byte kEBPBytes[13] = {
			0x83, 0xBD, 0x84, 0x00, 0x00, 0x00, 0x01,
			0xB1, 0x01, 0x75, 0x02, 0x8A, 0xD1
		};
		static const byte kEDIBytes[16] = {
			0x83, 0xBF, 0x84, 0x00, 0x00, 0x00, 0x01,
			0xC6, 0x44, 0x24, 0x12, 0x01,
			0x75, 0x02, 0xB2, 0x01
		};

		int iEfPatched = 0;
		for (int i = 0; i < 4; i++)
		{
			byte*       pPatch    = reinterpret_cast<byte*>(kEfPatch[i]);
			bool        bEBP      = (kEfDisplace[i] == 13);
			int         iDisplace = kEfDisplace[i];
			const byte* pExpected = bEBP ? kEBPBytes : kEDIBytes;

			if (!matchBytes(pPatch, pExpected, NULL, iDisplace))
			{
				smcLog(
					"BridgeRouteTypePatch: EF cave %d at 0x%08X:"
					" validation FAILED; skipping", i, kEfPatch[i]);
				continue;
			}

			byte* pCave = pEfCaveBase + i * kEfCaveStride;
			int ic = 0;

			pCave[ic++] = 0x50;                                           // PUSH EAX
			pCave[ic++] = 0x8B;
			pCave[ic++] = bEBP ? (byte)0x85 : (byte)0x87;                // MOV EAX, [EBP/EDI+...]
			*reinterpret_cast<DWORD*>(pCave + ic) = 0x00000084u; ic += 4;
			pCave[ic++] = 0xC1; pCave[ic++] = 0xE0; pCave[ic++] = 0x06; // SHL EAX, 6
			pCave[ic++] = 0x05;
			*reinterpret_cast<DWORD*>(pCave + ic) = uiArtKeysBase; ic += 4; // ADD EAX, base
			pCave[ic++] = 0xA3;
			*reinterpret_cast<DWORD*>(pCave + ic) = uiPtrAddr;    ic += 4; // MOV [ptr], EAX
			pCave[ic++] = 0x58;                                            // POP EAX

			for (int j = 0; j < iDisplace; j++)
				pCave[ic++] = pPatch[j];                                   // displaced bytes

			pCave[ic++] = 0x68;
			*reinterpret_cast<DWORD*>(pCave + ic) = kEfReturn[i]; ic += 4; // PUSH ret
			pCave[ic++] = 0xC3;                                            // RET

			FAssert(ic <= kEfCaveStride);

			if (!unprotectPage(reinterpret_cast<LPVOID>(pPatch), iDisplace))
			{
				smcLog(
					"BridgeRouteTypePatch: unprotectPage FAILED for EF cave %d"
					" at 0x%08X", i, kEfPatch[i]);
				continue;
			}
			INT32 iRel = static_cast<INT32>(
				reinterpret_cast<DWORD>(pCave) - (kEfPatch[i] + 5));
			pPatch[0] = 0xE9;
			*reinterpret_cast<INT32*>(pPatch + 1) = iRel;
			for (int j = 5; j < iDisplace; j++)
				pPatch[j] = 0x90;
			FlushInstructionCache(GetCurrentProcess(), pPatch, iDisplace);

			smcLog(
				"BridgeRouteTypePatch: EF cave %d at 0x%p, patch 0x%08X"
				" (%d bytes), return 0x%08X",
				i, pCave, kEfPatch[i], iDisplace, kEfReturn[i]);
			iEfPatched++;
		}
		smcLog("BridgeRouteTypePatch: installed %d/4 caves in FUN_005f8ef0",
				iEfPatched);

		// MOD - START - RI - Bridge art rebuild
		// ================================================================
		// Part 3 — art-key match + tag caves in FUN_005f9280
		//
		//  match (8 bytes displaced):
		//    3B A8 80 00 00 00  CMP EBP,[EAX+0x80]   ; EBP = kind, EAX = object
		//    74 05              JZ  hit
		//  Cave: vanilla CMP; JNZ miss; CMP EBP,2; JZ hit (dock);
		//        PUSH ECX/EDX; push byte [EAX+0x7D]; CALL bridgeArtKeyMatches;
		//        POP EDX/ECX; TEST; JZ miss; hit: JMP; miss: JMP
		//    Both targets reload EAX, so it is not preserved.
		//
		//  tag (5 bytes displaced, right after CALL FUN_005f89a0):
		//    8B 47 04  85 C0    MOV EAX,[EDI+4] / TEST EAX,EAX
		//  Cave: PUSH EAX; row = ([ptr] - base) >> 6; MOV [ESI+0x7D],AL;
		//        POP EAX; [displaced]; JMP ret       ; ESI = new object
		// ================================================================

		static const uint kMatchSite[2]  = { 0x005f92cdu, 0x005f934du };
		static const uint kMatchHit[2]   = { 0x005f92dau, 0x005f935au };
		static const uint kMatchMiss[2]  = { 0x005f92d5u, 0x005f9355u };
		static const uint kTagSite[2]    = { 0x005f9354u, 0x005f93d4u };
		static const uint kTagReturn[2]  = { 0x005f9359u, 0x005f93d9u };

		static const byte kMatchBytes[8] = {
			0x3B, 0xA8, 0x80, 0x00, 0x00, 0x00, 0x74, 0x05
		};
		static const byte kTagBytes[5] = {
			0x8B, 0x47, 0x04, 0x85, 0xC0
		};

		int const iV = iVersion - 1;
		byte* const pMatch = reinterpret_cast<byte*>(kMatchSite[iV]);
		byte* const pTag   = reinterpret_cast<byte*>(kTagSite[iV]);

		//	Both or neither: with only the match cave, +0x7D is allocator garbage
		//	and every bridge would be rebuilt on every scan.
		if (!matchBytes(pMatch, kMatchBytes, NULL, 8) ||
			!matchBytes(pTag, kTagBytes, NULL, 5))
		{
			smcLog(
				"BridgeRouteTypePatch: art-key sites 0x%08X/0x%08X validation FAILED;"
				" skipping part 3", kMatchSite[iV], kTagSite[iV]);
			return;
		}
		if (!unprotectPage(reinterpret_cast<LPVOID>(pMatch), 8) ||
			!unprotectPage(reinterpret_cast<LPVOID>(pTag), 5))
		{
			smcLog(
				"BridgeRouteTypePatch: unprotectPage FAILED for art-key sites;"
				" skipping part 3");
			return;
		}

		byte* const pArtCaveBase = pEfCaveBase + 4 * kEfCaveStride;

		// ---- match cave ----
		byte* pCave = pArtCaveBase;
		int ic = 0;

		pCave[ic++] = 0x3B; pCave[ic++] = 0xA8;                         // CMP EBP,[EAX+0x80]
		*reinterpret_cast<DWORD*>(pCave + ic) = 0x00000080u; ic += 4;
		pCave[ic++] = 0x75; int const iJnzMiss = ic++;                  // JNZ miss
		pCave[ic++] = 0x83; pCave[ic++] = 0xFD; pCave[ic++] = 0x02;    // CMP EBP,2
		pCave[ic++] = 0x74; int const iJzHit = ic++;                    // JZ hit
		pCave[ic++] = 0x51;                                             // PUSH ECX
		pCave[ic++] = 0x52;                                             // PUSH EDX
		pCave[ic++] = 0x0F; pCave[ic++] = 0xB6;
		pCave[ic++] = 0x40; pCave[ic++] = 0x7D;                         // MOVZX EAX,byte [EAX+0x7D]
		pCave[ic++] = 0x50;                                             // PUSH EAX
		pCave[ic++] = 0xE8;                                             // CALL helper
		*reinterpret_cast<INT32*>(pCave + ic) = static_cast<INT32>(
			reinterpret_cast<DWORD>(&bridgeArtKeyMatches)
			- (reinterpret_cast<DWORD>(pCave + ic) + 4)); ic += 4;
		pCave[ic++] = 0x5A;                                             // POP EDX
		pCave[ic++] = 0x59;                                             // POP ECX
		pCave[ic++] = 0x85; pCave[ic++] = 0xC0;                         // TEST EAX,EAX
		pCave[ic++] = 0x74; int const iJzMiss = ic++;                   // JZ miss
		int const iHit = ic;
		pCave[ic++] = 0xE9;                                             // hit: JMP
		*reinterpret_cast<INT32*>(pCave + ic) = static_cast<INT32>(
			kMatchHit[iV] - (reinterpret_cast<DWORD>(pCave + ic) + 4)); ic += 4;
		int const iMiss = ic;
		pCave[ic++] = 0xE9;                                             // miss: JMP
		*reinterpret_cast<INT32*>(pCave + ic) = static_cast<INT32>(
			kMatchMiss[iV] - (reinterpret_cast<DWORD>(pCave + ic) + 4)); ic += 4;
		pCave[iJnzMiss] = static_cast<byte>(iMiss - (iJnzMiss + 1));
		pCave[iJzHit]   = static_cast<byte>(iHit  - (iJzHit + 1));
		pCave[iJzMiss]  = static_cast<byte>(iMiss - (iJzMiss + 1));
		//	ic == 41

		FAssert(ic <= kArtCaveStride);
		byte* const pMatchCave = pCave;

		// ---- tag cave ----
		pCave = pArtCaveBase + kArtCaveStride;
		ic = 0;

		pCave[ic++] = 0x50;                                             // PUSH EAX
		pCave[ic++] = 0xA1;                                             // MOV EAX,[g_pBridgeArtKey]
		*reinterpret_cast<DWORD*>(pCave + ic) = uiPtrAddr;     ic += 4;
		pCave[ic++] = 0x2D;                                             // SUB EAX,base
		*reinterpret_cast<DWORD*>(pCave + ic) = uiArtKeysBase; ic += 4;
		pCave[ic++] = 0xC1; pCave[ic++] = 0xE8; pCave[ic++] = 0x06;    // SHR EAX,6
		pCave[ic++] = 0x88; pCave[ic++] = 0x46; pCave[ic++] = 0x7D;    // MOV [ESI+0x7D],AL
		pCave[ic++] = 0x58;                                             // POP EAX
		for (int j = 0; j < 5; j++)
			pCave[ic++] = pTag[j];                                      // displaced MOV/TEST
		pCave[ic++] = 0xE9;                                             // JMP ret
		*reinterpret_cast<INT32*>(pCave + ic) = static_cast<INT32>(
			kTagReturn[iV] - (reinterpret_cast<DWORD>(pCave + ic) + 4)); ic += 4;
		//	ic == 28

		FAssert(ic <= kArtCaveStride);
		byte* const pTagCave = pCave;

		// ---- write both sites ----
		pTag[0] = 0xE9;
		*reinterpret_cast<INT32*>(pTag + 1) = static_cast<INT32>(
			reinterpret_cast<DWORD>(pTagCave) - (kTagSite[iV] + 5));
		FlushInstructionCache(GetCurrentProcess(), pTag, 5);

		pMatch[0] = 0xE9;
		*reinterpret_cast<INT32*>(pMatch + 1) = static_cast<INT32>(
			reinterpret_cast<DWORD>(pMatchCave) - (kMatchSite[iV] + 5));
		for (int j = 5; j < 8; j++)
			pMatch[j] = 0x90;
		FlushInstructionCache(GetCurrentProcess(), pMatch, 8);

		smcLog(
			"BridgeRouteTypePatch: art-key match cave at 0x%p (patch 0x%08X),"
			" tag cave at 0x%p (patch 0x%08X)",
			pMatchCave, kMatchSite[iV], pTagCave, kTagSite[iV]);
		// MOD - END - RI - Bridge art rebuild
	}
};

} // (end of unnamed namespace)


void Civ4BeyondSwordMods::patchPlotIndicatorSize()
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	int const iScreenHeight = GC.getGame().getScreenHeight();
	if (iScreenHeight <= 0)
	{
		FErrorMsg("Caller should've ensured that screen dims are set");
		return;
	}
	// (If we fail past here, there won't be a point in trying again.)
	m_bPlotIndicatorSizePatched = true;
	PlotIndicatorSizePatch patch(iScreenHeight);
	patch.apply();
}


void Civ4BeyondSwordMods::patchBuildingRenderLayer()
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	if (m_bBuildingRenderLayerPatched)
		return;
	m_bBuildingRenderLayerPatched = true;
	BuildingRenderLayerPatch patch;
	patch.apply();
}


void Civ4BeyondSwordMods::setPlotHelpWidth(int iCharUnits)
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	byte const iNewVal = static_cast<byte>(std::max(1, std::min(iCharUnits, 127)));
	/*	Locate the push-imm operand once (the valid address is EXE-version
		dependent), then cache it. Match the stock instruction (push 0x1D) so we
		only ever patch the right site; afterwards we reuse the cached address. */
	if (m_pPlotHelpWidthOperand == NULL)
	{
		byte const iStockVal = 0x1D;
		uint const aInstrAddresses[] = { 0x00559A91, 0x0055AD51 };
		for (int i = 0; i < ARRAYSIZE(aInstrAddresses); i++)
		{
			byte* p = reinterpret_cast<byte*>(aInstrAddresses[i]);
			if (p[0] == 0x6A && p[1] == iStockVal)
			{
				m_pPlotHelpWidthOperand = p + 1;
				break;
			}
		}
		if (m_pPlotHelpWidthOperand == NULL)
		{
			FErrorMsg("setPlotHelpWidth: could not locate push instruction");
			return;
		}
	}
	if (*m_pPlotHelpWidthOperand == iNewVal)
		return;
	if (!smcWriteValue<byte>(m_pPlotHelpWidthOperand, iNewVal))
		return;
	smcLog("setPlotHelpWidth: operand -> 0x%02X at 0x%p",
			iNewVal, m_pPlotHelpWidthOperand);
}


// MOD - START - RI - UI scaling: per-font popup right-margin (widened button-popups)
/*	The in-game button-popups are right-justified by the EXE as X = screenWidth - popupWidth
	- <margin> (the SUB EAX,0x14 feeding the popup setPosition). When a popup is widened for a
	larger UI font (theme Window_Popup_Style min), the EXE still positions using the pre-min
	width, so the extra pixels overflow the right edge. Compensate by enlarging the 20px margin,
	shifting X left so the wider popup stays on screen. Normal/Small keep 20 (identity).

	The stock instruction is `SUB EAX,0x14` - an imm8, so a byte write caps the margin at 127
	(and hence caps a right-justified popup at ~natural+127 wide). To lift that cap we install a
	one-shot CODE CAVE that rewrites the SUB into `SUB EAX,[g_iPopupXMargin]` (imm32), reading a
	live DLL global; setPopupXMargin then just writes that global (uncapped). If the cave can't be
	installed (unknown EXE / alloc fail) we fall back to the old in-place imm8 write (cap 127).
	Located once + cached; re-applied live via refreshPlotHelp(). */
// Live popup right-margin read by the SUB-EAX cave (below). Init to the stock 20px.
static volatile LONG g_iPopupXMargin = 20;
void Civ4BeyondSwordMods::setPopupXMargin(int iMarginPx)
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	if (m_pPopupXMarginOperand == NULL)
	{
		// Site: PUSH 0x4B; SUB EAX,0x14; PUSH EAX; MOV ESI,EBP; CALL <setPos>. The 9-byte run
		// 6A 4B 83 E8 14 50 8B F5 E8 is identical in both EXE variants (only the address + the
		// screen-width global differ): V1 = GoG/non-Steam, V2 = Steam. Match the whole run so the
		// common 0x14 immediate can never bind the wrong site.
		uint const aInstrAddresses[] = { 0x0057B92B, 0x0057C9EB }; // SUB EAX,0x14 (V1, V2)
		for (int i = 0; i < ARRAYSIZE(aInstrAddresses); i++)
		{
			byte* p = reinterpret_cast<byte*>(aInstrAddresses[i]);
			if (isReadableMem(p - 2, 9) &&
				p[-2] == 0x6A && p[-1] == 0x4B &&               // PUSH 0x4B
				p[0] == 0x83 && p[1] == 0xE8 && p[2] == 0x14 && // SUB EAX,0x14
				p[3] == 0x50 && p[4] == 0x8B && p[5] == 0xF5 && p[6] == 0xE8) // PUSH EAX; MOV ESI,EBP; CALL
			{
				m_pPopupXMarginOperand = p + 2; // the 0x14 immediate
				break;
			}
		}
		if (m_pPopupXMarginOperand == NULL)
		{
			smcLog(
				"setPopupXMargin: could not locate SUB EAX,0x14 site (unknown EXE?); skipped");
			return;
		}
	}
	// Install the imm32 cave once. We displace 6 bytes at the SUB site (SUB EAX,0x14; PUSH EAX;
	// MOV ESI,EBP) with a JMP to a cave that does `SUB EAX,[g_iPopupXMargin]` then the displaced
	// PUSH EAX / MOV ESI,EBP, then JMP back to the CALL. The return uses JMP rel32 (NOT MOV EAX,..;
	// JMP EAX) because EAX holds the computed X that the PUSH already captured and the CALL relies on.
	if (!m_bPopupMarginCavePatched && !m_bPopupMarginCaveFailed)
	{
		byte* const pSub = m_pPopupXMarginOperand - 2; // the SUB EAX,0x14 instruction
		if (pSub[0] == 0x83 && pSub[1] == 0xE8 && pSub[2] == 0x14 &&
			pSub[3] == 0x50 && pSub[4] == 0x8B && pSub[5] == 0xF5)
		{
			// MOD - RI - SelfMod shared primitives
			SmcCave cave(32);
			cave.op(0x2B, 0x05).imm32(reinterpret_cast<DWORD>(&g_iPopupXMargin))	// SUB EAX,[g_iPopupXMargin]
				.op(0x50)	// PUSH EAX (displaced)
				.op(0x8B, 0xF5)	// MOV ESI,EBP (displaced)
				.jmp(pSub + 6);	// JMP rel32 (return to the CALL)
			if (cave.install(pSub, 6))	// JMP rel32 to the cave, 6th byte padded with a NOP
			{
				m_bPopupMarginCavePatched = true;
				smcLog("setPopupXMargin: imm32 cave installed (site 0x%p, cave 0x%p, &margin 0x%p)",
						pSub, cave.base(), &g_iPopupXMargin);
			}
			else
			{
				m_bPopupMarginCaveFailed = true;
				smcLog("setPopupXMargin: cave alloc/VirtualProtect FAILED; using imm8 fallback (cap 127)");
			}
		}
		else
		{
			m_bPopupMarginCaveFailed = true;
			smcLog(
				"setPopupXMargin: displaced-bytes validation FAILED; using imm8 fallback (cap 127)");
		}
	}
	if (m_bPopupMarginCavePatched)
	{
		// Cave reads g_iPopupXMargin every popup; only a sanity clamp, no 127 cap.
		LONG const iVal = static_cast<LONG>(std::max(0, std::min(iMarginPx, 4000)));
		if (g_iPopupXMargin != iVal)
		{
			g_iPopupXMargin = iVal;
			smcLog("setPopupXMargin: g_iPopupXMargin -> %dpx (imm32 cave)", static_cast<int>(iVal));
		}
		return;
	}
	// Fallback (no cave): in-place imm8, clamped to 127.
	byte const iNewVal = static_cast<byte>(std::max(20, std::min(iMarginPx, 127)));
	if (*m_pPopupXMarginOperand == iNewVal)
		return;
	if (!smcWriteValue<byte>(m_pPopupXMarginOperand, iNewVal))
		return;
	smcLog("setPopupXMargin: operand -> 0x%02X (%dpx) [imm8 fallback] at 0x%p",
			iNewVal, iNewVal, m_pPopupXMarginOperand);
}
// MOD - END - RI


// MOD - START - RI - UI scaling: per-font popup HEADER font size
/*	Every popup header string is wrapped by the EXE in a HARDCODED wide template
	"<font=4>%s</font>" (V1 0x00CA3054) before it is rendered - see the engine popup
	header handler FUN_00577130. So popup headers always draw at <font=4> = the theme's
	Size4 (36px at XL), regardless of the .Header theme role or the header justify flag
	(that's why neither of those levers moved them). The tall <font=4> line also drives
	the header-to-body gap. We rewrite the single '4' digit in that template per UI font:
	XL -> '3' (Size3, 26px), else '4' (identity). This is isolated to popup headers - other
	<font=4> markup elsewhere (e.g. Foreign Advisor headings) is untouched. Same-length
	1-byte write (smcWriteValue); located once + cached; re-applied live via
	refreshPlotHelp() like the plot-help/tooltip/popup-margin patches. */
void Civ4BeyondSwordMods::setPopupHeaderFont(int iAsciiDigit)
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	byte const iNewVal = static_cast<byte>(
			(iAsciiDigit < '1' || iAsciiDigit > '4') ? '4' : iAsciiDigit);
	if (m_pPopupHeaderFontOperand == NULL)
	{
		// Wide "<font=4>%s</font>"; the '4' at byte offset 12 is the font-size digit.
		static byte const aPattern[] = {
			0x3C,0x00, 0x66,0x00, 0x6F,0x00, 0x6E,0x00, 0x74,0x00, 0x3D,0x00, 0x34,0x00, 0x3E,0x00,
			0x25,0x00, 0x73,0x00, 0x3C,0x00, 0x2F,0x00, 0x66,0x00, 0x6F,0x00, 0x6E,0x00, 0x74,0x00,
			0x3E,0x00 };
		int const iDigitOffset = 12;
		/*	V1, V2 (Steam). .rdata UI strings shift by build-specific amounts, so any other
			variant is found by scanning a window around V1 for the exact template. */
		static DWORD const aSites[] = { 0x00CA3054, 0x00C460B4 };
		byte* const pStr = smcLocate(aPattern, NULL, ARRAYSIZE(aPattern),
				aSites, ARRAYSIZE(aSites), 256 * 1024); // MOD - RI - SelfMod shared primitives
		if (pStr == NULL)
		{
			smcLog("%s", "setPopupHeaderFont: could not locate the <font=4>%s</font> popup-header template; skipped");
			return;
		}
		m_pPopupHeaderFontOperand = pStr + iDigitOffset;
	}
	if (*m_pPopupHeaderFontOperand == iNewVal)
		return;
	if (!smcWriteValue<byte>(m_pPopupHeaderFontOperand, iNewVal))
		return;
	smcLog("setPopupHeaderFont: template digit -> '%c' at 0x%p",
			static_cast<char>(iNewVal), m_pPopupHeaderFontOperand);
}
// MOD - END - RI


// MOD - START - RI - UI scaling: per-font popup content-height reserve (kills the header/body gap)
/*	The engine's popup content-size method FUN_007c4a73 adds a HARDCODED +200px to the content
	WIDTH and HEIGHT of a popup that has no body set (*(this+0xb0)==0, layout mode 0):
	  MOV EAX,0xC8 ; ADD [content.w],EAX ; ADD [content.h],EAX   (V1 @ 0x007C4AAE).
	That +200 height is the large empty band below the header on header-only popups (production,
	tech, etc.): they set a header via popupSetHeaderString but never a body, so they take this
	branch. Body popups (unhealthy "eat cake") set a body -> condition false -> no +200 -> no gap.
	The reserve is a fixed 200 (not font-scaled), which is why shrinking the header font never
	closed the gap. We rewrite the shared immediate per UI font: Normal/Small keep 200 (stock),
	XL drops it to a small pad. The width uses the same immediate, but the popup's final width is
	floored by the Window_Popup_Style DefaultMin, so only the height (gap) changes visibly.
	1-byte write (pad <=200 fits the low byte; the imm32's high 3 bytes are already 0); located
	once + cached; re-applied live via refreshPlotHelp() like the sibling patches. */
void Civ4BeyondSwordMods::setPopupContentReserve(int iPx)
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	byte const iNewVal = static_cast<byte>(std::max(0, std::min(iPx, 200)));
	if (m_pPopupContentReserveOperand == NULL)
	{
		// MOV EAX,0xC8 ; ADD [EBP-8],EAX ; ADD [EBP-4],EAX  -- the +200 content reserve.
		static byte const aPattern[] = {
			0xB8, 0xC8, 0x00, 0x00, 0x00, 0x01, 0x45, 0xF8, 0x01, 0x45, 0xFC };
		// V1 GoG/non-Steam, V2 Steam; an unknown variant is scanned for around the V1 site.
		static DWORD const aSites[] = { 0x007C4AAE, 0x007C40A9 };
		byte* const pSite = smcLocate(aPattern, NULL, ARRAYSIZE(aPattern),
				aSites, ARRAYSIZE(aSites), 64 * 1024); // MOD - RI - SelfMod shared primitives
		if (pSite == NULL)
		{
			smcLog("setPopupContentReserve: could not locate the +200 popup content-reserve site; skipped");
			return;
		}
		m_pPopupContentReserveOperand = pSite + 1; // the 0xC8 immediate byte of MOV EAX,0xC8
	}
	if (*m_pPopupContentReserveOperand == iNewVal)
		return;
	if (!smcWriteValue<byte>(m_pPopupContentReserveOperand, iNewVal))
		return;
	smcLog("setPopupContentReserve: reserve -> %dpx at 0x%p",
			iNewVal, m_pPopupContentReserveOperand);
}
// MOD - END - RI


// MOD - START - RI - UI scaling: per-font popup header/body wrap width (header/body gap fix)
/*	The popup header/body is a wrapping text label whose inner text block (vtable 0x00AF496C) caches its
	PREFERRED height by wrapping at its fixed-width field [inner+0x168] - seeded to the popup's natural
	content width (~360) at build time. RI widens the popup window AFTER that measure, so the label
	reserves a tall cell (192px @ 360) while drawing the text at the wider width (fewer lines) -> the
	empty header/body gap. FUN_00577090 is that text block's own-content size method (window vtable is
	the label's +0x1f0); it reads [ESI+0x168] as the wrap width. This installs a one-shot cave at its
	entry that, for the header/body label class only ([ESI]==0x00AF496C), overwrites [ESI+0x168] with the
	live global g_iPopupHeaderWrapW before the measure reads it, so the preferred height is computed at
	the widened width and the cell matches the drawn text. Zero = no override (Small/Normal keep natural).
	Displaces MOV ECX,[ESP+0x4c]; CMP ECX,1 (7 bytes) and replays them; EAX scratch, ECX/flags restored. */
static volatile LONG g_iPopupHeaderWrapW = 0;
void Civ4BeyondSwordMods::setPopupHeaderWrap(int iWidthPx)
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	// Sanity clamp (0 = no override; otherwise a plausible popup content width).
	g_iPopupHeaderWrapW = (iWidthPx <= 0) ? 0 : ((iWidthPx > 4000) ? 4000 : iWidthPx);
	if (m_bPopupHeaderWrapCavePatched || m_bPopupHeaderWrapCaveFailed)
		return; // cave reads the global live; install only once
	// Per-variant (site inside FUN_00577090/FUN_00578130, header/body label vtable). The 7-byte hook run
	// MOV ECX,[ESP+0x4c]; CMP ECX,1 is identical in both; the class-gate vtable differs (V2 vtable derived
	// from FUN_00578130's vtable-slot xref 0x00aaf1a4 - 0x1f0). V1 = GoG/non-Steam, V2 = Steam.
	static byte const aExpect[] = { 0x8B,0x4C,0x24,0x4C, 0x83,0xF9,0x01 };
	// Parallel per-variant arrays (site inside FUN_00577090/FUN_00578130, header/body label vtable).
	static DWORD const aVariantSite[]   = { 0x00577096, 0x00578136 }; // V1, V2
	static DWORD const aVariantVtable[] = { 0x00AF496C, 0x00AAEFB4 }; // V1, V2
	byte* pSite = NULL;
	DWORD dwLabelVtable = 0;
	for (int i = 0; i < ARRAYSIZE(aVariantSite); i++)
	{
		byte* const p = reinterpret_cast<byte*>(aVariantSite[i]);
		if (isReadableMem(p, ARRAYSIZE(aExpect)) && matchBytes(p, aExpect, NULL, ARRAYSIZE(aExpect)))
		{
			pSite = p;
			dwLabelVtable = aVariantVtable[i];
			break;
		}
	}
	if (pSite == NULL)
	{
		m_bPopupHeaderWrapCaveFailed = true;
		smcLog("setPopupHeaderWrap: site mismatch (unknown EXE?); skipped");
		return;
	}
	byte* pCave = reinterpret_cast<byte*>(
		VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
	DWORD dwOld = 0;
	if (pCave == NULL || VirtualProtect(reinterpret_cast<LPVOID>(pSite), 7, PAGE_EXECUTE_READWRITE, &dwOld) == 0)
	{
		if (pCave != NULL)
			VirtualFree(pCave, 0, MEM_RELEASE);
		m_bPopupHeaderWrapCaveFailed = true;
		smcLog("setPopupHeaderWrap: alloc/protect FAILED");
		return;
	}
	int ic = 0;
	pCave[ic++] = 0x8B; pCave[ic++] = 0x06;                       // MOV EAX,[ESI]  (label vtable)
	pCave[ic++] = 0x3D;                                           // CMP EAX, <header/body label vtable>
	*reinterpret_cast<DWORD*>(pCave + ic) = dwLabelVtable; ic += 4;
	int const iJnz = ic; pCave[ic++] = 0x75; pCave[ic++] = 0x00;  // JNZ skip (not the header/body label class)
	pCave[ic++] = 0xA1;                                           // MOV EAX,[g_iPopupHeaderWrapW]
	*reinterpret_cast<DWORD*>(pCave + ic) = reinterpret_cast<DWORD>(&g_iPopupHeaderWrapW); ic += 4;
	pCave[ic++] = 0x85; pCave[ic++] = 0xC0;                       // TEST EAX,EAX
	int const iJz = ic; pCave[ic++] = 0x74; pCave[ic++] = 0x00;   // JZ skip (override disabled = 0)
	// only WIDEN, and only a label that already has a non-zero fixed width (the popup header/body case):
	pCave[ic++] = 0x3B; pCave[ic++] = 0x86;                       // CMP EAX, [ESI+0x168]  (g_width vs current)
	*reinterpret_cast<DWORD*>(pCave + ic) = 0x00000168; ic += 4;
	int const iJle1 = ic; pCave[ic++] = 0x7E; pCave[ic++] = 0x00; // JLE skip (g_width <= current -> don't narrow)
	pCave[ic++] = 0x83; pCave[ic++] = 0xBE;                       // CMP dword [ESI+0x168], 0
	*reinterpret_cast<DWORD*>(pCave + ic) = 0x00000168; ic += 4;
	pCave[ic++] = 0x00;
	int const iJle2 = ic; pCave[ic++] = 0x7E; pCave[ic++] = 0x00; // JLE skip (auto-size label, current<=0)
	pCave[ic++] = 0x89; pCave[ic++] = 0x86;                       // MOV [ESI+0x168], EAX
	*reinterpret_cast<DWORD*>(pCave + ic) = 0x00000168; ic += 4;
	// skip:
	pCave[iJnz + 1]  = static_cast<byte>(ic - (iJnz + 2));
	pCave[iJz + 1]   = static_cast<byte>(ic - (iJz + 2));
	pCave[iJle1 + 1] = static_cast<byte>(ic - (iJle1 + 2));
	pCave[iJle2 + 1] = static_cast<byte>(ic - (iJle2 + 2));
	pCave[ic++] = 0x8B; pCave[ic++] = 0x4C; pCave[ic++] = 0x24; pCave[ic++] = 0x4C; // MOV ECX,[ESP+0x4c] (replay)
	pCave[ic++] = 0x83; pCave[ic++] = 0xF9; pCave[ic++] = 0x01;   // CMP ECX,1 (replay)
	pCave[ic++] = 0xE9;                                           // JMP back -> 0x0057709D
	*reinterpret_cast<INT32*>(pCave + ic) = static_cast<INT32>((pSite + 7) - (pCave + ic + 4)); ic += 4;
	pSite[0] = 0xE9;
	*reinterpret_cast<INT32*>(pSite + 1) = static_cast<INT32>(pCave - (pSite + 5));
	pSite[5] = 0x90; pSite[6] = 0x90;
	DWORD dwTmp = 0;
	VirtualProtect(reinterpret_cast<LPVOID>(pSite), 7, dwOld, &dwTmp);
	FlushInstructionCache(GetCurrentProcess(), pSite, 7);
	m_bPopupHeaderWrapCavePatched = true;
	smcLog("setPopupHeaderWrap: cave at 0x%p, site 0x%p, labelVtable 0x%08X, g_iPopupHeaderWrapW=%d",
			pCave, pSite, dwLabelVtable, (int)g_iPopupHeaderWrapW);
}
// MOD - END - RI


// MOD - START - RI - UI scaling: per-font pre-game setup-screen window size
/*	The pre-game setup screens (Custom Game, Play Now "Final Setup", MP staging,
	scenario) size their centred window from a single shared getSize, FUN_0059acf0,
	which writes two hardcoded imm32s into the caller's SIZE struct: width 0x352 (850),
	height 0x239 (569). The builder then centres the window on the screen resolution
	(X = screenW/2 - w/2), so changing the returned size auto-recentres. We rewrite the
	two immediates per UI font so the window grows for Large/XL (whose font-scaled
	content needs the room); Normal/Small keep 850x569, byte-identical to stock. Shared,
	so all four setup screens grow together (intended).

	Body (identical in both EXE variants; only the entry address differs):
	  8B 44 24 04           MOV EAX,[ESP+4]
	  C7 00 52 03 00 00     MOV [EAX],0x352      ; width  imm32 at entry+6
	  C7 40 04 39 02 00 00  MOV [EAX+4],0x239     ; height imm32 at entry+13
	  C2 04 00              RET 4
	V1 = GoG/non-Steam 0x0059ACF0, V2 = Steam 0x0059B7B0. The full 17-byte signature
	plus the stock 850/569 value check can't bind the wrong site or the wrong variant. */
void Civ4BeyondSwordMods::setSetupScreenSize(int iWidth, int iHeight)
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	INT32 const iW = static_cast<INT32>(std::max(400, std::min(iWidth, 4000)));
	INT32 const iH = static_cast<INT32>(std::max(300, std::min(iHeight, 3000)));
	if (m_pSetupSizeWidthOperand == NULL)
	{
		INT32 const iStockW = 0x352; // 850
		INT32 const iStockH = 0x239; // 569
		uint const aInstrAddresses[] = { 0x0059ACF0, 0x0059B7B0 }; // V1 (GoG), V2 (Steam)
		for (int i = 0; i < ARRAYSIZE(aInstrAddresses); i++)
		{
			byte* p = reinterpret_cast<byte*>(aInstrAddresses[i]);
			if (isReadableMem(p, 17) &&
				p[0] == 0x8B && p[1] == 0x44 && p[2] == 0x24 && p[3] == 0x04 && // MOV EAX,[ESP+4]
				p[4] == 0xC7 && p[5] == 0x00 &&
				*reinterpret_cast<INT32*>(p + 6) == iStockW &&                  // MOV [EAX],850
				p[10] == 0xC7 && p[11] == 0x40 && p[12] == 0x04 &&
				*reinterpret_cast<INT32*>(p + 13) == iStockH)                   // MOV [EAX+4],569
			{
				m_pSetupSizeWidthOperand = p + 6; // height operand = +7
				break;
			}
		}
		if (m_pSetupSizeWidthOperand == NULL)
		{
			smcLog(
				"setSetupScreenSize: could not locate getSize (unknown EXE?); skipped");
			return;
		}
	}
	byte* const pW = m_pSetupSizeWidthOperand;
	byte* const pH = m_pSetupSizeWidthOperand + 7;
	if (*reinterpret_cast<INT32*>(pW) != iW)
	{
		smcWriteValue<INT32>(pW, iW);
	}
	if (*reinterpret_cast<INT32*>(pH) != iH)
	{
		smcWriteValue<INT32>(pH, iH);
	}
	smcLog("setSetupScreenSize: %dx%d at 0x%p", (int)iW, (int)iH, pW);
}

/*	Reads the baked body-font point size from Civ4Theme_Common_Active.thm and maps it
	to the RIUISCALE font index (0 Small / 1 Normal / 2 Large / 3 Extra Large),
	mirroring RIUIScale.py (_BODY_PT = 14/18/22/26; the .Size3_Normal GFont 3rd arg IS
	the on-screen body size). Any failure -> Normal (1), so the setup window stays stock
	(no resize). Startup-safe: the theme file is on disk and the mod path is resolved by
	the time the XML post-load pass runs.
	MOD - RI - Religion Rework: no longer static; CvDllTranslator sizes inline icons by it. */
int readActiveThemeFontIndex()
{
	static int const aBodyPt[4] = { 14, 18, 22, 26 };
	int const iNormal = 1;
	char const* pszMod = gDLL->getModName(true);
	if (pszMod == NULL || pszMod[0] == '\0')
		return iNormal;
	std::string sPath = pszMod;
	char const cLast = sPath[sPath.size() - 1];
	if (cLast != '\\' && cLast != '/')
		sPath += '\\';
	appendActiveThemePath(sPath); // MOD - RI - Dynamic mod name
	FILE* f = fopen(sPath.c_str(), "rb");
	if (f == NULL)
		return iNormal;
	std::string data;
	{
		char buf[4096];
		size_t n;
		while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
			data.append(buf, n);
	}
	fclose(f);
	// .Size3_Normal ... GFont( "face", "file", <pt> ) -> read <pt>, the 3rd arg.
	std::string::size_type k = data.find(".Size3_Normal");
	if (k == std::string::npos)
		return iNormal;
	k = data.find("GFont(", k);
	if (k == std::string::npos)
		return iNormal;
	k += 6;
	for (int q = 0; q < 2; q++) // skip the two quoted string args and their commas
	{
		k = data.find('"', k); if (k == std::string::npos) return iNormal; k++;
		k = data.find('"', k); if (k == std::string::npos) return iNormal; k++;
		k = data.find(',', k); if (k == std::string::npos) return iNormal; k++;
	}
	while (k < data.size() && (data[k] == ' ' || data[k] == '\t'))
		k++;
	int iPt = 0;
	bool bDigit = false;
	while (k < data.size() && data[k] >= '0' && data[k] <= '9')
	{
		iPt = iPt * 10 + (data[k] - '0');
		k++;
		bDigit = true;
	}
	if (!bDigit)
		return iNormal;
	int iBest = iNormal;
	int iBestDelta = -1;
	for (int i = 0; i < 4; i++)
	{
		int d = iPt - aBodyPt[i];
		if (d < 0)
			d = -d;
		if (iBestDelta < 0 || d < iBestDelta)
		{
			iBestDelta = d;
			iBest = i;
		}
	}
	return iBest;
}

// MOD - START - RI - UI scaling: setup-screen width follows resolution
static BOOL CALLBACK findMainWindowProc(HWND hWnd, LPARAM lParam); // defined with WASD scroll

/*	The screen size as the front end sees it. CvGame's screen dims come from
	CvMainInterface.py, i.e. only once a game is up -- too late for the setup screens --
	so read the game window's client area directly, falling back to the primary monitor
	if the window isn't there yet (or only the splash is). False if neither is known. */
static bool getFrontEndScreenSize(int& iWidth, int& iHeight)
{
	HWND hWnd = NULL;
	EnumWindows(findMainWindowProc, (LPARAM)&hWnd);
	RECT rc;
	/*	At XML post-load the only visible window may be the 480x280 loading splash
		(seen in SelfMod.log), so a client area below 1024x768 is not trusted. */
	if (hWnd != NULL && GetClientRect(hWnd, &rc) && rc.right >= 1024 && rc.bottom >= 768)
	{
		iWidth = rc.right;
		iHeight = rc.bottom;
		return true;
	}
	iWidth = GetSystemMetrics(SM_CXSCREEN);
	iHeight = GetSystemMetrics(SM_CYSCREEN);
	return (iWidth > 0 && iHeight > 0);
}
/*	World-picker (globe) size numerators, /256, read live by the WorldPickerSizePatch cave:
	X scales the width argument, Y the height. 256 = identity. Set by patchSetupScreenSize,
	which is the one place that knows the final setup-window size. */
static INT32 g_iWorldPickerNumX = 256;
static INT32 g_iWorldPickerNumY = 256;
// MOD - END - RI - UI scaling: setup-screen width follows resolution

// MOD - START - RI - UI scaling: front-end bottom bar height
/*	The front-end bottom bar (EXIT GAME / GO BACK / OK) is built by FUN_0059bc40 with a
	hardcoded height of 0x34 (52), written twice: for the bar panel, and for the button
	row inside it (margins 14 top + 8 bottom, leaving 30px for a <font=4> label).
	  outer: 50  89 5C 24 30  C7 44 24 34 [34 00 00 00]  E8
	  inner: 89 54 24 20  C7 44 24 24 [34 00 00 00]  FF 50 38
	V1 = GoG 0x0059BDB9 / 0x0059BE94, V2 = Steam 0x0059C869 / 0x0059C944. */
static void setFrontEndBottomBarHeight(int iFont)
{
	static int const aBarH[4] = { 52, 52, 60, 67 }; // Small, Normal, Large, XL
	static byte* s_pOuter = NULL; // imm32 operands, cached once located
	static byte* s_pInner = NULL;
	if (s_pOuter == NULL)
	{
		static byte const aOuter[] = { 0x50, 0x89, 0x5C, 0x24, 0x30,
				0xC7, 0x44, 0x24, 0x34, 0x34, 0x00, 0x00, 0x00, 0xE8 };
		static byte const aInner[] = { 0x89, 0x54, 0x24, 0x20,
				0xC7, 0x44, 0x24, 0x24, 0x34, 0x00, 0x00, 0x00, 0xFF, 0x50, 0x38 };
		uint const aOuterAddresses[] = { 0x0059BDB9, 0x0059C869 }; // V1 (GoG), V2 (Steam)
		for (int i = 0; i < ARRAYSIZE(aOuterAddresses); i++)
		{
			byte* pOuter = reinterpret_cast<byte*>(aOuterAddresses[i]);
			byte* pInner = pOuter + 0xDB; // same distance in both variants
			if (isReadableMem(pOuter, 0xDB + sizeof(aInner)) &&
				matchBytes(pOuter, aOuter, NULL, sizeof(aOuter)) &&
				matchBytes(pInner, aInner, NULL, sizeof(aInner)))
			{
				s_pOuter = pOuter + 9;
				s_pInner = pInner + 8;
				break;
			}
		}
		if (s_pOuter == NULL)
		{
			smcLog("setFrontEndBottomBarHeight: sites not found (unknown EXE?); skipped");
			return;
		}
	}
	INT32 const iH = aBarH[iFont];
	if (*reinterpret_cast<INT32*>(s_pOuter) != iH)
		smcWriteValue<INT32>(s_pOuter, iH);
	if (*reinterpret_cast<INT32*>(s_pInner) != iH)
		smcWriteValue<INT32>(s_pInner, iH);
	smcLog("setFrontEndBottomBarHeight: %d at 0x%p / 0x%p", (int)iH, s_pOuter, s_pInner);
}
// MOD - END - RI - UI scaling: front-end bottom bar height

/*	Front-end apply of the setup-screen size (called from the XML post-load pass, before
	the main menu, and again from CvGame::setScreenDimensions). Per-font width/height;
	identity at Small/Normal (stock 850x569), grown for Large/XL. Both axes additionally
	grow with the screen (the width as the diplo screen does). Also sizes the globe to
	match. Simple named arrays -- tune the rows here. Idempotent. */
void Civ4BeyondSwordMods::patchSetupScreenSize()
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	static int const aSetupW[4] = { 850, 850, 1005, 1150 }; // Small, Normal, Large, XL
	static int const aSetupH[4] = { 569, 569, 685, 800 };
	static int const aSetupRowPx[4] = { 24, 31, 38, 45 }; // list row pitch: Small, Normal, Large, XL // MOD - RI - UI scaling: setup-screen width follows resolution
	int iFont = readActiveThemeFontIndex();
	if (iFont < 0 || iFont > 3)
		iFont = 1;
	// MOD - START - RI - UI scaling: setup-screen width follows resolution
	/*	Aim for kSetupWidthFraction of the screen width, but never narrower than the font
		width, never more than kSetupWidthMaxScale times it, and never wider than the
		screen. Same constants as the diplo screen. The height works the same way with
		its own, more modest pair. */
	float const kSetupWidthFraction = 0.68f;
	float const kSetupWidthMaxScale = 1.275f;
	float const kSetupHeightFraction = 0.60f;
	float const kSetupHeightMaxScale = 1.15f;
	int iW = aSetupW[iFont];
	int iH = aSetupH[iFont];
	int iScreenW = 0;
	int iScreenH = 0;
	if (getFrontEndScreenSize(iScreenW, iScreenH))
	{
		int iWant = static_cast<int>(iScreenW * kSetupWidthFraction);
		iWant = std::min(iWant, static_cast<int>(aSetupW[iFont] * kSetupWidthMaxScale));
		iWant = std::min(iWant, iScreenW);
		iW = std::max(iW, iWant);
		int iWantH = static_cast<int>(iScreenH * kSetupHeightFraction);
		iWantH = std::min(iWantH, static_cast<int>(aSetupH[iFont] * kSetupHeightMaxScale));
		iWantH = std::min(iWantH, iScreenH);
		iH = std::max(iH, iWantH);
		/*	Grow the height in whole list rows, so the long selection lists (map, world
			size ...) don't end on a half-cut row; the per-font stock heights show whole
			rows. Rounds to the nearest row, dropping one if that overshoots the screen.
			Normal measured (31px); the others estimated from the body-font size. */
		int const iRow = aSetupRowPx[iFont];
		int iRows = (iH - aSetupH[iFont] + iRow / 2) / iRow;
		while (iRows > 0 && aSetupH[iFont] + iRows * iRow > iScreenH)
			iRows--;
		iH = aSetupH[iFont] + iRows * iRow;
	}
	/*	Globe: the per-font numerators fill the font-grown window (tuned; identity at
		Small/Normal). On top of that, the window's extra size beyond the font size reaches
		the globe's backdrop as pixels, not as a ratio: kGlobeGrowShareX/Y is the share of
		it that lands there. Measured at Normal, 2560x1440: +233 window width -> +143
		backdrop width (the rest widens the list column), +93 window height -> +92
		backdrop height. 450x320 = the stock globe size. */
	static int const aWorldPickerNum[4] = { 256, 256, 302, 345 }; // Small, Normal, Large(x1.18), XL(x1.35)
	float const kGlobeGrowShareX = 0.61f;
	float const kGlobeGrowShareY = 1.0f;
	g_iWorldPickerNumX = aWorldPickerNum[iFont] + static_cast<INT32>(
			256 * kGlobeGrowShareX * (iW - aSetupW[iFont]) / 450.0f + 0.5f);
	g_iWorldPickerNumY = aWorldPickerNum[iFont] + static_cast<INT32>(
			256 * kGlobeGrowShareY * (iH - aSetupH[iFont]) / 320.0f + 0.5f);
	smcLog("patchSetupScreenSize: screen %dx%d, font %d -> %dx%d (row step %d), globe %d/%d per 256",
			iScreenW, iScreenH, iFont, iW, iH, aSetupRowPx[iFont],
			(int)g_iWorldPickerNumX, (int)g_iWorldPickerNumY);
	setSetupScreenSize(iW, iH);
	setFrontEndBottomBarHeight(iFont); // MOD - RI - UI scaling: front-end bottom bar height
	patchWorldPickerSize(); // installs the globe hook once, if the globe isn't at identity
	// MOD - END - RI - UI scaling: setup-screen width follows resolution
}
// MOD - END - RI


// MOD - START - RI - UI scaling: diplo screen rescale
/*	The diplomacy screen is laid out by the EXE on a fixed 1024x768 design canvas that
	is centred on the real screen. Each of its ten panels is built as

	    x = (screenWidth  - 1024) / 2 + <x-offset>      w = <width>
	    y = (screenHeight -  768) / 2 + <y-offset>      h = <height>

	with all six numbers hardcoded as immediates, spread over three functions (the four
	side panels share one; the middle column has an SP and an MP variant). The canvas:

	      x:      7..265       271..752      758..1016
	  y:  18  | LeftTop     | MidHeadline | RightTop    |   headline h  43
	      61  |   (h 505)   | MidCentre   |   (h 505)   |   centre   h 462
	     523  | LeftBottom  | MidBottom   | RightBottom |            h 232
	  (7 + 258 + 6 + 481 + 6 + 258 + 8 = 1024 exactly)

	Multiplying every horizontal immediate (x-offsets, widths, the ten -1024s) by one
	factor and every vertical immediate (y-offsets, heights, the ten -768s) by another
	leaves the EXE's own centring arithmetic untouched, so the screen stays centred and
	correct at every resolution. The two axes never share a site, which is what lets the
	screen widen with the monitor while its height follows only the UI font size.

	One exception, the leaderhead portrait. In the SP branch MidCentre is nothing but the
	portrait's frame: a 353x452 image placed at a hardcoded (64,5) inside a 481x462
	panel, i.e. 64 + 353 + 64 = 481 across and 5 + 452 + 5 = 462 down.
	The portrait itself scales by the VERTICAL factor, never the horizontal one, so the
	art keeps its proportions. Its MARGINS, though, must stay at their stock 64 and 5:
	the frame's border art is drawn at a fixed inset from the panel edge and does not
	scale, so growing the margins merely opens a gap between the portrait and the border
	-- 64*(fY-1) at the sides and 5*(fY-1) top and bottom, which is exactly the 25px and
	2px seen at XL. The frame is therefore sized as (scaled portrait) + (unscaled border)
	rather than scaled as a whole (DIPLO_FRAME), and centred in the horizontally scaled
	canvas (DIPLO_CENTRE_FRAME). One consequence: the frame ends up 10*(fY-1) shorter
	than a uniformly scaled MidCentre would be, leaving a few pixels between it and
	MidBottom -- 4px at XL, 2px at Large.
	The portrait's own size lives at a separate site (the height and width handed to
	addLeaderheadGFC). If that cannot be located the frame falls back to holding its
	stock 481 width, centred (DIPLO_FIXED + DIPLO_CENTRE_FIXED) -- still self-consistent,
	just without the growth.

	The header icons (the leader-title icon and the attitude/civic row beside it) are a
	hardcoded 20x20 square, far too small once the UI font grows; they are driven off a
	separate per-font pixel size rather than either scale factor.

	Sites are found by byte signature rather than by hardcoded address, so both EXE
	variants (V1 GoG/non-Steam, V2 Steam) are covered. Panel locating is all-or-nothing:
	nothing is written unless all ten panels resolve completely, since a half-applied
	layout would be worse than none. The header icons are independent and optional -- if
	their signature does not resolve, the panels still scale.

	Origin of the patch sites: Ramkhamhaeng's diplo-menu MinHook detours in f1rpo's
	Civ4_SMC_PoC (forums.civfanatics.com/threads/676727), reworked here into plain
	immediate patches -- no hooking library, no extra DLL to ship. */

/*	How a site's new value is derived from its stock value. */
enum DiploScaleMode
{
	DIPLO_SCALE_X,        // stock * horizontal factor
	DIPLO_SCALE_Y,        // stock * vertical factor
	DIPLO_FIXED,          // left at stock
	DIPLO_FRAME,          // (stock - iParam) * fY + iParam: content grows, border does not
	DIPLO_CENTRE_FIXED,   // x-offset centring the unscaled iParam-wide frame in the canvas
	DIPLO_CENTRE_FRAME,   // x-offset centring the DIPLO_FRAME-sized frame in the canvas
	DIPLO_ICON,           // absolute pixel size from the per-font header-icon row
};

/*	One patchable immediate: where it lives, how wide it is, how it scales, and the
	stock value read when it was located (so re-applying at a new resolution always
	scales from stock, never from an already-scaled value). */
struct DiploSite
{
	byte* pOperand;
	int   iSize;    // 1 = imm8, 4 = imm32
	DiploScaleMode eMode;
	INT32 iStock;
	/*	DIPLO_FRAME: the unscaled border total (128 across, 10 down).
		DIPLO_CENTRE_FIXED: the stock panel width to centre. Unused by the rest. */
	INT32 iParam;
};
static std::vector<DiploSite> g_aDiploSites;
static bool g_bDiploLocateDone = false;

/*	One panel's stock width and height. File scope, not function-local: ARRAYSIZE
	expands to a template helper and C++03 forbids a local type as a template arg. */
struct DiploPanel { INT32 iW; INT32 iH; };

static INT32 const kDiploCanvasW = -1024; // ADD EAX,-1024    before the /2 centring
static INT32 const kDiploCanvasH = -768;  // LEA EAX,[r32-768] before the /2 centring
static INT32 const kDiploCanvasBaseW = 1024; // the design canvas the -1024 above encodes
static int const kDiploWindow = 0x60;     // search radius around a panel's w/h anchor

/*	The portrait frame, stock. Its border art sits at a FIXED inset from the panel edge
	-- 64px each side, 5px top and bottom -- and does not scale with the panel, so the
	panel must be sized as (scaled portrait) + (unscaled border). The anchor pattern that
	finds this panel matches 481 and 462 literally, so these are verified by the search
	itself. */
static INT32 const kDiploFrameW = 481;        // = 64 + 353 + 64
static INT32 const kDiploFrameMarginX = 128;  // = 2 * 64, never scaled
static INT32 const kDiploFrameMarginY = 10;   // = 2 * 5,  never scaled

// Round half away from zero, shared so sibling values agree to the pixel.
static INT32 diploRound(float f)
{
	return static_cast<INT32>(f < 0 ? f - 0.5f : f + 0.5f);
}

/*	Locates the EXE's .text section (the image base is fixed in practice, but read it
	rather than assume 0x00400000). */
static bool getTextSection(byte*& pStart, byte*& pEnd)
{
	byte* const pBase = reinterpret_cast<byte*>(GetModuleHandle(NULL));
	if (pBase == NULL || !isReadableMem(pBase, sizeof(IMAGE_DOS_HEADER)))
		return false;
	IMAGE_DOS_HEADER const* const pDos = reinterpret_cast<IMAGE_DOS_HEADER const*>(pBase);
	if (pDos->e_magic != IMAGE_DOS_SIGNATURE)
		return false;
	IMAGE_NT_HEADERS const* const pNt =
			reinterpret_cast<IMAGE_NT_HEADERS const*>(pBase + pDos->e_lfanew);
	if (!isReadableMem(pNt, sizeof(IMAGE_NT_HEADERS)) ||
		pNt->Signature != IMAGE_NT_SIGNATURE)
	{
		return false;
	}
	IMAGE_SECTION_HEADER const* const pSec = IMAGE_FIRST_SECTION(pNt);
	for (int i = 0; i < pNt->FileHeader.NumberOfSections; i++)
	{
		if (memcmp(pSec[i].Name, ".text", 5) == 0)
		{
			pStart = pBase + pSec[i].VirtualAddress;
			pEnd = pStart + pSec[i].Misc.VirtualSize;
			return (pEnd > pStart && isReadableMem(pStart, pEnd - pStart));
		}
	}
	return false;
}

/*	The three encodings the compiler used for the x-offset add, and the two for the
	y-offset add. The two sets are disjoint by immediate value (x is 7, 758 or 271;
	y is 18, 61 or 523), so a window can be searched for one without hitting the other. */
static bool isDiploXForm(byte const* p, int& iOperandOff, int& iOperandSize)
{
	if (p[0] == 0x83 && p[1] == 0xC0 && p[2] == 7) // ADD EAX,7
	{
		iOperandOff = 2; iOperandSize = 1; return true;
	}
	if (p[0] == 0x05 && *reinterpret_cast<INT32 const*>(p + 1) == 758) // ADD EAX,758
	{
		iOperandOff = 1; iOperandSize = 4; return true;
	}
	if (p[0] == 0x81 && p[1] >= 0xC0 && p[1] <= 0xC7 && // ADD r32,271
		*reinterpret_cast<INT32 const*>(p + 2) == 271)
	{
		iOperandOff = 2; iOperandSize = 4; return true;
	}
	return false;
}
static bool isDiploYForm(byte const* p, int& iOperandOff, int& iOperandSize)
{
	if (p[0] == 0x83 && p[1] == 0xC0 && (p[2] == 18 || p[2] == 61)) // ADD EAX,18|61
	{
		iOperandOff = 2; iOperandSize = 1; return true;
	}
	if (p[0] == 0x05 && *reinterpret_cast<INT32 const*>(p + 1) == 523) // ADD EAX,523
	{
		iOperandOff = 1; iOperandSize = 4; return true;
	}
	return false;
}
static bool isDiploHCanvas(byte const* p) // ADD EAX,-1024
{
	return (p[0] == 0x05 && *reinterpret_cast<INT32 const*>(p + 1) == kDiploCanvasW);
}
static bool isDiploVCanvas(byte const* p) // LEA EAX,[r32-768]
{
	return (p[0] == 0x8D && *reinterpret_cast<INT32 const*>(p + 2) == kDiploCanvasH);
}

enum DiploFormKind { DIPLO_HCANVAS, DIPLO_VCANVAS, DIPLO_XOFF, DIPLO_YOFF };

/*	Scans [pLo,pHi) for the one instruction of the given kind and appends its immediate
	as a site. Fails unless exactly one match was found: a second one would mean the
	window has run into a neighbouring panel and the two can no longer be told apart. */
static bool addDiploSite(byte* pLo, byte* pHi, DiploFormKind eKind,
	std::vector<DiploSite>& aSites)
{
	byte* pFound = NULL;
	int iFoundOff = 0;
	int iFoundSize = 0;
	int iMatches = 0;
	for (byte* p = pLo; p + 6 <= pHi; p++)
	{
		int iOff = 0, iSize = 0;
		bool bHit = false;
		switch (eKind)
		{
		case DIPLO_HCANVAS:
			if (isDiploHCanvas(p)) { iOff = 1; iSize = 4; bHit = true; }
			break;
		case DIPLO_VCANVAS:
			if (isDiploVCanvas(p)) { iOff = 2; iSize = 4; bHit = true; }
			break;
		case DIPLO_XOFF: bHit = isDiploXForm(p, iOff, iSize); break;
		case DIPLO_YOFF: bHit = isDiploYForm(p, iOff, iSize); break;
		}
		if (!bHit)
			continue;
		iMatches++;
		pFound = p; iFoundOff = iOff; iFoundSize = iSize;
	}
	if (iMatches != 1)
		return false;
	DiploSite kSite;
	kSite.pOperand = pFound + iFoundOff;
	kSite.iSize = iFoundSize;
	kSite.eMode = ((eKind == DIPLO_HCANVAS || eKind == DIPLO_XOFF)
			? DIPLO_SCALE_X : DIPLO_SCALE_Y);
	kSite.iParam = 0;
	kSite.iStock = (iFoundSize == 1
			? static_cast<INT32>(*reinterpret_cast<signed char*>(kSite.pOperand))
			: *reinterpret_cast<INT32*>(kSite.pOperand));
	aSites.push_back(kSite);
	return true;
}

/*	The leaderhead placement call, which follows the SP MidCentre panel's creation:
	  PUSH 6 / PUSH 0 / PUSH 0 / PUSH 5 / PUSH 40h
	i.e. the portrait's (64,5) offset inside that panel. Unique in .text, and it is what
	tells the SP MidCentre (the portrait's frame) apart from the identically sized MP
	one -- a semantic test rather than one that depends on stack layout. */
static byte const kDiploPortraitSeq[] =
		{ 0x6A, 0x06, 0x6A, 0x00, 0x6A, 0x00, 0x6A, 0x05, 0x6A, 0x40 };
/*	Within that sequence the y margin (5) sits at +7 and the x margin (64) at +9,
	both PUSH imm8. Neither is patched -- the border art they position is a fixed
	inset -- but matching them exactly is what verifies the two margin constants. */

/*	The leaderhead's own size, as handed to addLeaderheadGFC (0x0054F180 in V1):
	  68 C4010000   PUSH 452        ; height, ends up at [ESP+8] on entry
	  50            PUSH EAX
	  B2 01         MOV DL,1
	  B9 61010000   MOV ECX,353     ; width, passed in ECX
	452 = 462 - 2*5 and 353 = 481 - 2*64, i.e. exactly the frame less its margins.
	Unique in .text. Height imm32 at +1, width imm32 at +9. */
static byte const kDiploPortraitSize[] =
{
	0x68, 0xC4, 0x01, 0x00, 0x00,
	0x50, 0xB2, 0x01,
	0xB9, 0x61, 0x01, 0x00, 0x00
};
static int const kDiploPortraitSizeH = 1;
static int const kDiploPortraitSizeW = 9;

/*	Appends a site whose operand address is already known, reading its stock value
	straight out of the EXE. */
static void addDiploKnownSite(byte* pOperand, int iSize, DiploScaleMode eMode,
	std::vector<DiploSite>& aSites)
{
	DiploSite kSite;
	kSite.pOperand = pOperand;
	kSite.iSize = iSize;
	kSite.eMode = eMode;
	kSite.iParam = 0;
	kSite.iStock = (iSize == 1
			? static_cast<INT32>(*reinterpret_cast<signed char*>(pOperand))
			: *reinterpret_cast<INT32*>(pOperand));
	aSites.push_back(kSite);
}

/*	The header icons' hardcoded 20x20 size. One MOV EAX feeds both the width and the
	height store, so a single imm32 resizes the square:
	  B8 14000000   MOV EAX,20
	  89 44 24 dd   MOV [ESP+d],EAX      ; width
	  89 44 24 dd   MOV [ESP+d],EAX      ; height
	  8D 44 24 dd   LEA EAX,[ESP+d]
	  50 8B CE      PUSH EAX / MOV ECX,ESI
	Four sites: the title icon and the icon row, in each of the SP and MP branches. The
	lea/push/mov tail is part of the signature because without it the pattern also
	matches an unrelated fifth site. */
static byte const kDiploIconPattern[] =
{
	0xB8, 0x14, 0x00, 0x00, 0x00,
	0x89, 0x44, 0x24, 0x00,
	0x89, 0x44, 0x24, 0x00,
	0x8D, 0x44, 0x24, 0x00,
	0x50, 0x8B, 0xCE
};
static byte const kDiploIconMask[] =
{
	0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
	0xFF, 0xFF, 0xFF, 0x00,
	0xFF, 0xFF, 0xFF, 0x00,
	0xFF, 0xFF, 0xFF, 0x00,
	0xFF, 0xFF, 0xFF
};
static int const kDiploIconSites = 4;
static INT32 const kDiploIconStock = 32;

/*	Finds all ten panels and their 60 immediates. Each panel is anchored on its
	"MOV [ESP+d],<width> ; MOV [ESP+d],<height>" pair (the stack displacement d differs
	between the SP and MP variants and is wildcarded); the other four immediates are then
	picked out of the window around that anchor. The four header-icon sizes are located
	separately and are optional. */
static bool locateDiploSites()
{
	static DiploPanel const aPanels[] =
	{
		{ 258, 505 }, // Left top    + Right top
		{ 258, 232 }, // Left bottom + Right bottom
		{ 481,  43 }, // Mid headline (SP + MP)
		{ 481, 462 }, // Mid centre   (SP + MP; the SP one frames the portrait)
		{ 481, 232 }, // Mid bottom   (SP + MP)
	};
	int const iHitsPerPanel = 2; // left and right, or the SP and MP variant

	byte* pTextStart;
	byte* pTextEnd;
	if (!getTextSection(pTextStart, pTextEnd))
	{
		smcLog("locateDiploSites: no .text section; skipped");
		return false;
	}
	/*	The portrait's own width and height. Located up front because it decides how the
		frame around it is treated: with it, frame and portrait grow together; without
		it, the frame holds its stock width. Optional -- a variant whose register
		allocation differs here still gets everything else. */
	byte* pPortraitSize = NULL;
	{
		int iSizeHits = 0;
		for (byte* p = pTextStart;
			p + (int)ARRAYSIZE(kDiploPortraitSize) <= pTextEnd; p++)
		{
			if (*p != 0x68)
				continue;
			if (matchBytes(p, kDiploPortraitSize, NULL,
				(int)ARRAYSIZE(kDiploPortraitSize)))
			{
				pPortraitSize = p;
				iSizeHits++;
			}
		}
		if (iSizeHits != 1)
		{
			smcLog("locateDiploSites: portrait size matched %d times, expected 1; "
					"frame will hold its stock width", iSizeHits);
			pPortraitSize = NULL;
		}
	}
	std::vector<DiploSite> aSites;
	for (int i = 0; i < ARRAYSIZE(aPanels); i++)
	{
		byte aPattern[16] =
		{
			0xC7, 0x44, 0x24, 0x00, 0, 0, 0, 0,
			0xC7, 0x44, 0x24, 0x00, 0, 0, 0, 0
		};
		byte const aMask[16] =
		{
			0xFF, 0xFF, 0xFF, 0x00, 0xFF, 0xFF, 0xFF, 0xFF,
			0xFF, 0xFF, 0xFF, 0x00, 0xFF, 0xFF, 0xFF, 0xFF
		};
		*reinterpret_cast<INT32*>(aPattern + 4) = aPanels[i].iW;
		*reinterpret_cast<INT32*>(aPattern + 12) = aPanels[i].iH;
		int iHits = 0;
		for (byte* p = pTextStart; p + 16 <= pTextEnd; p++)
		{
			if (*p != 0xC7) // cheap pre-filter; .text is ~7 MB and we sweep it per panel
				continue;
			if (!matchBytes(p, aPattern, aMask, 16))
				continue;
			iHits++;
			if (iHits > iHitsPerPanel)
				break;
			size_t const uiPanelBase = aSites.size();
			// The width and height immediates themselves.
			DiploSite kW;
			kW.pOperand = p + 4; kW.iSize = 4; kW.eMode = DIPLO_SCALE_X;
			kW.iStock = aPanels[i].iW; kW.iParam = 0;
			aSites.push_back(kW);
			DiploSite kH;
			kH.pOperand = p + 12; kH.iSize = 4; kH.eMode = DIPLO_SCALE_Y;
			kH.iStock = aPanels[i].iH; kH.iParam = 0;
			aSites.push_back(kH);
			// The four positioning immediates around it.
			byte* const pLo = std::max(pTextStart, p - kDiploWindow);
			byte* const pHi = std::min(pTextEnd, p + 16 + kDiploWindow);
			if (!addDiploSite(pLo, pHi, DIPLO_HCANVAS, aSites) ||
				!addDiploSite(pLo, pHi, DIPLO_VCANVAS, aSites) ||
				!addDiploSite(pLo, pHi, DIPLO_XOFF, aSites) ||
				!addDiploSite(pLo, pHi, DIPLO_YOFF, aSites))
			{
				smcLog("locateDiploSites: panel %dx%d at 0x%p incomplete; aborted",
						(int)aPanels[i].iW, (int)aPanels[i].iH, p);
				return false;
			}
			/*	Is this the SP MidCentre, i.e. the portrait's frame? Then it does not
				follow the horizontal factor: the frame, the portrait inside it and the
				margins between them all scale by the vertical factor together, so the
				art keeps its proportions, and the frame is centred in the widened
				canvas. Sites were pushed in the order W, H, HCANVAS, VCANVAS, XOFF,
				YOFF. */
			byte* const pSeqHi = std::min(pTextEnd, p + 16 + kDiploWindow);
			byte* const pSeq = findBytes(p, pSeqHi, kDiploPortraitSeq, NULL,
					(int)ARRAYSIZE(kDiploPortraitSeq));
			if (pSeq != NULL)
			{
				bool const bGrow = (pPortraitSize != NULL);
				if (bGrow)
				{
					aSites[uiPanelBase].eMode = DIPLO_FRAME;      // width
					aSites[uiPanelBase].iParam = kDiploFrameMarginX;
					aSites[uiPanelBase + 1].eMode = DIPLO_FRAME;  // height
					aSites[uiPanelBase + 1].iParam = kDiploFrameMarginY;
				}
				else aSites[uiPanelBase].eMode = DIPLO_FIXED;
				aSites[uiPanelBase + 4].eMode =
						(bGrow ? DIPLO_CENTRE_FRAME : DIPLO_CENTRE_FIXED);
				aSites[uiPanelBase + 4].iParam = aPanels[i].iW;
				if (bGrow)
				{
					addDiploKnownSite(pPortraitSize + kDiploPortraitSizeH, 4,
							DIPLO_SCALE_Y, aSites); // portrait height 452
					addDiploKnownSite(pPortraitSize + kDiploPortraitSizeW, 4,
							DIPLO_SCALE_Y, aSites); // portrait width 353
				}
			}
		}
		if (iHits != iHitsPerPanel)
		{
			smcLog("locateDiploSites: panel %dx%d matched %d times, expected %d; aborted",
					(int)aPanels[i].iW, (int)aPanels[i].iH, iHits, iHitsPerPanel);
			return false;
		}
	}
	/*	Header icon sizes. Optional: if the signature does not resolve (an EXE variant
		whose register allocation differs, say), the panels still scale. All four or
		none, so the header can't end up with mismatched icons. */
	{
		std::vector<DiploSite> aIcons;
		for (byte* p = pTextStart; p + ARRAYSIZE(kDiploIconPattern) <= pTextEnd; p++)
		{
			if (*p != 0xB8)
				continue;
			if (!matchBytes(p, kDiploIconPattern, kDiploIconMask,
				(int)ARRAYSIZE(kDiploIconPattern)))
			{
				continue;
			}
			DiploSite kIcon;
			kIcon.pOperand = p + 1; kIcon.iSize = 4; kIcon.eMode = DIPLO_ICON;
			kIcon.iStock = kDiploIconStock; kIcon.iParam = 0;
			aIcons.push_back(kIcon);
		}
		if ((int)aIcons.size() == kDiploIconSites)
		{
			for (size_t j = 0; j < aIcons.size(); j++)
				aSites.push_back(aIcons[j]);
		}
		else
		{
			smcLog("locateDiploSites: header icons matched %d times, expected %d; "
					"icons left at %d", (int)aIcons.size(), kDiploIconSites,
					(int)kDiploIconStock);
		}
	}
	g_aDiploSites = aSites;
	return true;
}

/*	Rescales the diplomacy screen's design canvas. The vertical scale follows the UI font
	size only (the screen has to grow to fit taller text); the horizontal scale also takes
	whatever width the resolution affords, up to kDiploWidthMaxScale times the font scale.
	Neither axis ever goes below 1.0 -- the stock screen is compact enough at Small, so
	Small and Normal keep the stock height and only widen.
	Idempotent: every site is scaled from its stock value, so this may be re-applied when
	the resolution changes. Call from CvGame::setScreenDimensions. */
void Civ4BeyondSwordMods::patchDiploScreenSize()
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	// Per UI font size (Small, Normal, Large, XL). Simple named rows -- tune here.
	static float const aDiploFontScale[4] = { 1.0f, 1.0f, 1.20f, 1.40f };
	// Header icon size in pixels, per font. Stock is 20x20, which is lost next to a
	// large UI font; clamped below so an icon still fits the headline bar.
	static int const aDiploIconPx[4] = { 20, 20, 30, 40 };
	// Share of the screen width the diplo screen should aim to occupy, and the cap on how
	// much wider than the font scale it may grow (1.275 = just over a quarter again).
	float const kDiploWidthFraction = 0.68f;
	float const kDiploWidthMaxScale = 1.275f;

	int const iScreenW = GC.getGame().getScreenWidth();
	int const iScreenH = GC.getGame().getScreenHeight();
	if (iScreenW <= 0 || iScreenH <= 0)
	{
		FErrorMsg("Caller should've ensured that screen dims are set");
		return;
	}
	int iFont = readActiveThemeFontIndex();
	if (iFont < 0 || iFont > 3)
		iFont = 1;
	// Vertical: font-driven, never shrinking, never taller than the screen.
	float fY = aDiploFontScale[iFont];
	fY = std::min(fY, iScreenH / 768.0f);
	fY = std::max(fY, 1.0f);
	/*	Horizontal: fill kDiploWidthFraction of the screen, but never narrower than the
		font scale demands, never more than kDiploWidthMaxScale times it, and never wider
		than the screen itself. */
	float fX = (iScreenW * kDiploWidthFraction) / 1024.0f;
	fX = std::max(fX, fY);
	fX = std::min(fX, fY * kDiploWidthMaxScale);
	fX = std::min(fX, iScreenW / 1024.0f);
	fX = std::max(fX, 1.0f);
	/*	Header icons: the row sits in the headline bar, which is 43 * fY tall, so cap the
		icon so it cannot outgrow the bar it lives in. */
	INT32 iIconPx = aDiploIconPx[iFont];
	iIconPx = std::min(iIconPx, static_cast<INT32>(43 * fY - 6));
	iIconPx = std::max(iIconPx, kDiploIconStock);

	/*	Stock geometry. Leave the EXE alone if we have never touched it -- but if we
		have (a previous, larger resolution), fall through and write the stock values
		back rather than leave the screen scaled for a resolution we are no longer in. */
	if (fX <= 1.001f && fY <= 1.001f && iIconPx == kDiploIconStock &&
		g_aDiploSites.empty())
	{
		return;
	}
	if (!g_bDiploLocateDone)
	{
		/*	One-shot. EXE code addresses are constant for the life of the process, so a
			successful search never needs redoing and a failed one never needs retrying. */
		g_bDiploLocateDone = true;
		locateDiploSites();
	}
	if (g_aDiploSites.empty())
		return;
	/*	Compute every new value before writing any of them: an imm8 offset that no longer
		fits would otherwise leave the layout half-scaled. */
	std::vector<INT32> aNew(g_aDiploSites.size());
	for (size_t i = 0; i < g_aDiploSites.size(); i++)
	{
		DiploSite const& kSite = g_aDiploSites[i];
		switch (kSite.eMode)
		{
		case DIPLO_SCALE_X: aNew[i] = diploRound(kSite.iStock * fX); break;
		case DIPLO_SCALE_Y: aNew[i] = diploRound(kSite.iStock * fY); break;
		case DIPLO_ICON:    aNew[i] = iIconPx; break;
		case DIPLO_FIXED:   aNew[i] = kSite.iStock; break;
		case DIPLO_FRAME:
			/*	Only the content inside the border scales. diploRound is shared with the
				portrait's own sites, so the two land on the same pixel and the art stays
				flush against the border. */
			aNew[i] = diploRound((kSite.iStock - kSite.iParam) * fY) + kSite.iParam;
			break;
		case DIPLO_CENTRE_FIXED:
			/*	Truncated, not rounded: the stock 271 is (1024 - 481) / 2 floored, and
				matching that keeps a scale of 1.0 an exact restore. */
			aNew[i] = static_cast<INT32>((kDiploCanvasBaseW * fX - kSite.iParam) / 2);
			break;
		case DIPLO_CENTRE_FRAME: // same, against the frame's affine width
			aNew[i] = static_cast<INT32>((kDiploCanvasBaseW * fX -
					(diploRound((kDiploFrameW - kDiploFrameMarginX) * fY)
					+ kDiploFrameMarginX)) / 2);
			break;
		default: FErrorMsg("Unknown diplo scale mode"); return;
		}
		if (kSite.iSize == 1 && (aNew[i] < -128 || aNew[i] > 127))
		{
			smcLog("patchDiploScreenSize: %d overflows imm8 at 0x%p; skipped",
					(int)aNew[i], kSite.pOperand);
			return;
		}
	}
	for (size_t i = 0; i < g_aDiploSites.size(); i++)
	{
		DiploSite const& kSite = g_aDiploSites[i];
		if (kSite.iSize == 1)
		{
			if (*reinterpret_cast<signed char*>(kSite.pOperand) == (signed char)aNew[i])
				continue;
			smcWriteValue<byte>(kSite.pOperand, static_cast<byte>(aNew[i]));
		}
		else
		{
			if (*reinterpret_cast<INT32*>(kSite.pOperand) == aNew[i])
				continue;
			smcWriteValue<INT32>(kSite.pOperand, aNew[i]);
		}
	}
}
// MOD - END - RI - UI scaling: diplo screen rescale


// MOD - START - RI - UI scaling: scale the pre-game world-picker (globe) preview at Large/XL
/*	The setup screens (Custom Game / Final Setup / map & world-size pickers) show a rotating 3D
	world-picker (globe). All four builders create it through one shared function -- FUN_004d2b90
	(V1) / FUN_004d2fe0 (V2), `__cdecl(obj, width, height)` -- which renders the CvWorldPickerInfo
	model at width x height (stored at picker+0x14/0x18/0x20/0x24). The size is a hardcoded 320x450
	passed by each caller, so enlarging the setup window leaves the globe put and its dark backdrop
	panel shows past it as a letterbox. The size is a call ARGUMENT (no immediate to poke), so we
	inline-detour the shared function and scale the width/height args on entry by a per-font factor
	(fixed-point /256). Installed only at Large/XL -> Normal/Small keep the stock EXE. One hook
	covers all four globe screens.

	Prologue displaced (identical shape both variants; both PUSHes are absolute -> relocatable):
	  6A FF          PUSH -1
	  68 <imm32>     PUSH offset <SEH handler>   (V1 0x00A38EB8 / V2 0x009F6B58)
	  ... resume at entry+7 (the MOV EAX,FS:[0])
	Cave: MOV ECX,[g_num]; scale [ESP+8] & [ESP+0xC] via IMUL/SAR 8; replay the two PUSHes; JMP
	entry+7. V1 entry 0x004D2B90, V2 entry 0x004D2FE0. Matches the BridgeRouteTypePatch cave idiom. */
// MOD - RI - UI scaling: the width/height numerators are g_iWorldPickerNumX/Y (defined with patchSetupScreenSize)

class WorldPickerSizePatch : RuntimePatch
{
public:
	void apply() // override
	{
		int const iVersion = detectExeVersion();
		if (iVersion == 0)
		{
			smcLog("WorldPickerSizePatch: EXE version not recognised; skipped");
			return;
		}
		DWORD const uiEntry = (iVersion == 2) ? 0x004D2FE0u : 0x004D2B90u;
		DWORD const uiImm   = (iVersion == 2) ? 0x009F6B58u : 0x00A38EB8u; // displaced PUSH-offset operand
		byte* const pEntry = reinterpret_cast<byte*>(uiEntry);
		// Validate the 7 displaced bytes: PUSH -1 ; PUSH imm32
		if (!isReadableMem(pEntry, 7) ||
			pEntry[0] != 0x6A || pEntry[1] != 0xFF ||
			pEntry[2] != 0x68 || *reinterpret_cast<DWORD*>(pEntry + 3) != uiImm)
		{
			smcLog("WorldPickerSizePatch: entry bytes unexpected; skipped");
			return;
		}
		byte* const pCave = reinterpret_cast<byte*>(VirtualAlloc(
			NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
		if (pCave == NULL)
		{
			smcLog("WorldPickerSizePatch: VirtualAlloc FAILED; skipped");
			return;
		}
		int ic = 0;
		/*	MOD - RI - UI scaling: separate width/height numerators. Both callers push 320
			then 450 (then the object), so [ESP+8] = 450 = width, [ESP+0xC] = 320 = height. */
		pCave[ic++] = 0x8B; pCave[ic++] = 0x0D;                                          // MOV ECX, [g_numX]
		*reinterpret_cast<DWORD*>(pCave + ic) = reinterpret_cast<DWORD>(&g_iWorldPickerNumX); ic += 4;
		pCave[ic++] = 0x8B; pCave[ic++] = 0x44; pCave[ic++] = 0x24; pCave[ic++] = 0x08;  // MOV EAX, [ESP+8]  (width)
		pCave[ic++] = 0x0F; pCave[ic++] = 0xAF; pCave[ic++] = 0xC1;                       // IMUL EAX, ECX
		pCave[ic++] = 0xC1; pCave[ic++] = 0xF8; pCave[ic++] = 0x08;                       // SAR EAX, 8
		pCave[ic++] = 0x89; pCave[ic++] = 0x44; pCave[ic++] = 0x24; pCave[ic++] = 0x08;  // MOV [ESP+8], EAX
		pCave[ic++] = 0x8B; pCave[ic++] = 0x0D;                                          // MOV ECX, [g_numY]
		*reinterpret_cast<DWORD*>(pCave + ic) = reinterpret_cast<DWORD>(&g_iWorldPickerNumY); ic += 4;
		pCave[ic++] = 0x8B; pCave[ic++] = 0x44; pCave[ic++] = 0x24; pCave[ic++] = 0x0C;  // MOV EAX, [ESP+0xC] (height)
		pCave[ic++] = 0x0F; pCave[ic++] = 0xAF; pCave[ic++] = 0xC1;                       // IMUL EAX, ECX
		pCave[ic++] = 0xC1; pCave[ic++] = 0xF8; pCave[ic++] = 0x08;                       // SAR EAX, 8
		pCave[ic++] = 0x89; pCave[ic++] = 0x44; pCave[ic++] = 0x24; pCave[ic++] = 0x0C;  // MOV [ESP+0xC], EAX
		pCave[ic++] = 0x6A; pCave[ic++] = 0xFF;                                           // PUSH -1     (displaced)
		pCave[ic++] = 0x68; *reinterpret_cast<DWORD*>(pCave + ic) = uiImm; ic += 4;       // PUSH offset (displaced)
		pCave[ic++] = 0xE9;                                                               // JMP entry+7
		*reinterpret_cast<INT32*>(pCave + ic) = static_cast<INT32>(
			(uiEntry + 7) - (reinterpret_cast<DWORD>(pCave + ic) + 4)); ic += 4;
		FAssert(ic <= 64);
		if (!unprotectPage(reinterpret_cast<LPVOID>(pEntry), 7))
		{
			smcLog("WorldPickerSizePatch: unprotectPage FAILED; skipped");
			return;
		}
		pEntry[0] = 0xE9;                                                                 // JMP rel32 -> cave
		*reinterpret_cast<INT32*>(pEntry + 1) = static_cast<INT32>(
			reinterpret_cast<DWORD>(pCave) - (uiEntry + 5));
		pEntry[5] = 0x90; pEntry[6] = 0x90;                                              // NOP pad (7 - 5)
		FlushInstructionCache(GetCurrentProcess(), pEntry, 7);
		smcLog("WorldPickerSizePatch: hooked 0x%08X -> cave 0x%p (num=%d/%d per 256)",
				uiEntry, pCave, (int)g_iWorldPickerNumX, (int)g_iWorldPickerNumY);
	}
};

/*	Front-end install: scale the shared world-picker (globe) so it fills the enlarged setup
	window instead of letterboxing. The numerators are computed by patchSetupScreenSize (per
	font and per resolution; tune them there). While both are identity the EXE stays stock
	(no hook); the hook goes in once, the first time either is not, and afterwards the cave
	just reads whatever patchSetupScreenSize last stored. */
void Civ4BeyondSwordMods::patchWorldPickerSize()
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	if (m_bWorldPickerPatched)
		return;
	if (g_iWorldPickerNumX == 256 && g_iWorldPickerNumY == 256)
		return; // identity: leave the EXE stock (no hook); retried on the next call
	m_bWorldPickerPatched = true;
	WorldPickerSizePatch patch;
	patch.apply();
}
// MOD - END - RI


// MOD - START - RI - message bullet (engine symbol-char table patch)
/*	The engine's on-screen-message renderer draws each message's leading bullet as the
	gamefont char for the BULLET_CHAR symbol. Neither the DLL CvGame::getSymbolID kill switch,
	a vtable-slot-33 swap, NOR a body detour of the engine getSymbolID (0x004D8970) changed it
	(all confirmed in-game) - so the renderer never calls getSymbolID at all; it reads the
	engine's symbol->char table directly. So we patch the TABLE ENTRY itself: set
	symbolChar[BULLET_CHAR] = 0x95 (CP1252 bullet). That entry is the single choke point every
	reader shares - getSymbolID, the message renderer, everything - so all bullets become the
	normal-height CP1252 glyph regardless of which code path draws them.

	getSymbolID (leaf at 0x004D8970 on V1) reveals the table chain:
		P = FUN_00411d50();  S = *(P+0x138);  table = *(S+4);  return table[iSymbol];
	FUN_00411d50's address is read at runtime from getSymbolID's own relative CALL (so it is
	variant-agnostic), then called to walk the chain to &table[BULLET_CHAR]. Sanity check:
	table[BULLET_CHAR] must equal getSymbolID(BULLET_CHAR) before the one-DWORD write, which
	guards against a wrong chain. getSymbolID is virtual slot 33 (0-based) on
	CvDLLInterfaceIFaceBase - count the pure virtuals in CvDLLInterfaceIFaceBase.h. */
static int const kIFaceGetSymbolIDSlot = 33;
typedef DWORD (__cdecl* GetSymbolTableOwnerFn)(); // FUN_00411d50: no args, returns P in EAX

class MessageBulletPatch : RuntimePatch
{
public:
	MessageBulletPatch() : m_bInstalled(false) {}
	bool m_bInstalled;
	void apply() // override
	{
		CvDLLInterfaceIFaceBase* pIFace = gDLL->getInterfaceIFace();
		if (pIFace == NULL)
			return; // interface not up yet; caller retries on a later setScreenDimensions
		// Sanity: a known symbol must resolve to a gamefont-range char (>0xFF) first.
		int const iProbe = pIFace->getSymbolID(HAPPY_CHAR);
		if (iProbe <= 0xFF)
		{
			smcLog("MessageBulletPatch: getSymbolID probe out of range; skipped");
			return;
		}
		int const iBullet = pIFace->getSymbolID(BULLET_CHAR);
		if (iBullet <= 0xFF)
		{
			m_bInstalled = true; // already patched (table[BULLET] already 0x95)
			return;
		}
		void** const vt = *reinterpret_cast<void***>(pIFace);
		if (!isReadableMem(vt + kIFaceGetSymbolIDSlot, sizeof(void*)))
		{
			smcLog("MessageBulletPatch: vtable slot unreadable; skipped");
			return;
		}
		byte* const pFn = reinterpret_cast<byte*>(vt[kIFaceGetSymbolIDSlot]);
		// getSymbolID entry: PUSH ESI (0x56) ; CALL rel32 (0xE8 ..) to the table-owner getter.
		if (!isReadableMem(pFn, 6) || pFn[0] != 0x56 || pFn[1] != 0xE8)
		{
			smcLog("MessageBulletPatch: getSymbolID prologue unexpected; skipped");
			return;
		}
		// Absolute target of that CALL (E8 at pFn+1; its next instr is at pFn+6) = FUN_00411d50.
		DWORD const uiOwnerGetter = reinterpret_cast<DWORD>(pFn + 6)
			+ *reinterpret_cast<INT32*>(pFn + 2);
		if (!isReadableMem(reinterpret_cast<void*>(uiOwnerGetter), 1))
		{
			smcLog("MessageBulletPatch: table-owner getter unreadable; skipped");
			return;
		}
		// Walk P -> S=*(P+0x138) -> table=*(S+4) -> &table[BULLET_CHAR].
		DWORD const uiP = reinterpret_cast<GetSymbolTableOwnerFn>(uiOwnerGetter)();
		if (!isReadableMem(reinterpret_cast<void*>(uiP + 0x138), 4))
		{
			smcLog("MessageBulletPatch: P+0x138 unreadable; skipped");
			return;
		}
		DWORD const uiS = *reinterpret_cast<DWORD*>(uiP + 0x138);
		if (!isReadableMem(reinterpret_cast<void*>(uiS + 4), 4))
		{
			smcLog("MessageBulletPatch: S+4 unreadable; skipped");
			return;
		}
		DWORD const uiTable = *reinterpret_cast<DWORD*>(uiS + 4);
		DWORD* const pEntry = reinterpret_cast<DWORD*>(uiTable + BULLET_CHAR * 4);
		if (!isReadableMem(pEntry, 4))
		{
			smcLog("MessageBulletPatch: table[BULLET] unreadable; skipped");
			return;
		}
		if (static_cast<int>(*pEntry) != iBullet)
		{
			smcLog("MessageBulletPatch: table[BULLET]=%d != getSymbolID=%d (bad chain); skipped",
					(int)*pEntry, iBullet);
			return;
		}
		if (!unprotectPage(pEntry, 4))
		{
			smcLog("MessageBulletPatch: unprotectPage FAILED; skipped");
			return;
		}
		*pEntry = 0x95; // CP1252 bullet, normal text path / normal line height
		FlushInstructionCache(GetCurrentProcess(), pEntry, 4);
		m_bInstalled = true;
		smcLog("MessageBulletPatch: symbol-table[BULLET_CHAR] 0x%p: %d -> 0x95 (probe=%d)",
				(void*)pEntry, iBullet, iProbe);
	}
};

/*	One-time patch of the engine symbol-char table. Requires a live interface
	object, so it is driven from CvGame::setScreenDimensions; retries (stays un-latched)
	until the interface is ready and the probe passes. */
void Civ4BeyondSwordMods::patchMessageBullet()
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	if (m_bMessageBulletPatched)
		return;
	MessageBulletPatch patch;
	patch.apply();
	if (patch.m_bInstalled)
		m_bMessageBulletPatched = true;
}
// MOD - END - RI


/*	Parses a strictly-numeric positive integer from a plot-help BUG option
	string, returning iEngineDefault for any "nonsense" input — empty,
	non-digit characters, leading/trailing junk, a non-positive value, or an
	absurdly large one. (atoi is too lenient: "abc" -> 0, "48xyz" -> 48.)
	Surrounding whitespace is tolerated. */
static int parsePlotHelpInt(const char* s, int iEngineDefault)
{
	while (*s == ' ' || *s == '\t')
		s++;
	if (*s < '0' || *s > '9') // must start with a digit
		return iEngineDefault;
	int iVal = 0;
	while (*s >= '0' && *s <= '9')
	{
		iVal = iVal * 10 + (*s - '0');
		if (iVal > 100000) // absurd -> nonsense
			return iEngineDefault;
		s++;
	}
	while (*s == ' ' || *s == '\t')
		s++;
	if (*s != '\0') // trailing junk after the number
		return iEngineDefault;
	if (iVal <= 0)
		return iEngineDefault;
	return iVal;
}

// MOD - START - RI - Flag stack count
// A float typed into a BUG text edit: nonsense (or a half-typed "-") gives the default.
static float parseFlagCountFloat(const char* s, float fDefault, float fMin, float fMax)
{
	char* pEnd = NULL;
	double const d = strtod(s, &pEnd);
	if (pEnd == s)
		return fDefault;
	while (*pEnd == ' ' || *pEnd == '\t')
		pEnd++;
	if (*pEnd != '\0' || d != d) // trailing junk, NaN
		return fDefault;
	return (float)std::max((double)fMin, std::min((double)fMax, d));
}

static int parseFlagCountColor(int iChoice, int iDefault)
{
	return (iChoice >= 0 && iChoice < NUM_FLAGCOUNT_COLORS) ? iChoice : iDefault;
}
// MOD - END - RI - Flag stack count


/*	Master on/off for WASD camera scroll (BUG option MainInterface__WASDScroll).
	Refreshed in refreshPlotHelp() so the toggle applies live. When false the
	WndProc passes bare W/A/S/D straight through, so their XML HotKey bindings
	(cycle/automate/sentry/airstrike/fengage/break-ice/scrub) act normally.
	Declared here (above its first use in refreshPlotHelp); the WndProc below
	reads this cached bool, never the BUG option directly. */
static bool g_bWASDScrollEnabled = true;

void Civ4BeyondSwordMods::refreshPlotHelp()
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	/*	Plot-help (tile hover) tunables, formerly the GlobalDefines
		PLOT_HELP_WIDTH / PLOT_HELP_MAX_INDIVIDUAL_UNITS, now BUG options on the
		General options tab. Stored as strings (text edits); nonsense input
		reverts to the engine default (stock EXE width 29; original
		plot-summary cap 15) rather than applying garbage. The shipping mod
		values (config default= 48 / 15) are used when an option is absent. */
	int const kWidthEngineDefault = 29;    // stock BtS push operand (0x1D)
	int const kMaxUnitsEngineDefault = 15; // original "up to 15" cap

	CvString sWidth = getBugOptionSTRING("MainInterface__PlotHelpWidth", "48");
	setPlotHelpWidth(parsePlotHelpInt(sWidth.c_str(), kWidthEngineDefault));

	CvString sMaxUnits = getBugOptionSTRING("MainInterface__PlotHelpMaxIndividualUnits", "15");
	m_iPlotHelpMaxIndividualUnits = parsePlotHelpInt(sMaxUnits.c_str(), kMaxUnitsEngineDefault);

	// MOD - RI - mouseover widget-tooltip max width (px), live like plot-help width.
	// Stock EXE cap is 260 (PUSH 0x104); the RI shipping default is 400 (config
	// default= 400, also the getBugOptionSTRING fallback when the option is absent).
	// Nonsense input reverts to the stock 260, not the mod default. Clamp 120..2000.
	int const kToolTipWidthEngineDefault = 260;
	CvString sTipWidth = getBugOptionSTRING("MainInterface__ToolTipWidth", "400");
	setToolTipWidth(parsePlotHelpInt(sTipWidth.c_str(), kToolTipWidthEngineDefault));

	// MOD - START - RI - recent-events message width (char units, stock PUSH 0x3C = 60)
	int const kEventMsgWidthEngineDefault = 60;
	CvString sMsgWidth = getBugOptionSTRING("MainInterface__EventMessageWidth", "60");
	setEventMessageWidth(parsePlotHelpInt(sMsgWidth.c_str(), kEventMsgWidthEngineDefault));
	// MOD - END - RI - recent-events message width

	/*	WASD camera scroll master toggle (cached; the WndProc reads the bool, never
		the option directly). refreshPlotHelp() runs on the screen-dims hook and on
		setUIFlagKey(), so flipping the checkbox applies without a restart. */
	g_bWASDScrollEnabled = getBugOptionBOOL("MainInterface__WASDScroll", true);
	// MOD - START - RI - Flag stack count
	{
		bool const bEnabled = getBugOptionBOOL("MainInterface__FlagStackCount", true);
		float const fX = parseFlagCountFloat(getBugOptionSTRING("MainInterface__FlagStackCountX", "0.0").c_str(),
				0.0f, -200.0f, 200.0f);
		float const fY = parseFlagCountFloat(getBugOptionSTRING("MainInterface__FlagStackCountY", "106.0").c_str(),
				106.0f, -200.0f, 200.0f);
		float const fScale = parseFlagCountFloat(getBugOptionSTRING("MainInterface__FlagStackCountScale", "1.2").c_str(),
				1.2f, 0.1f, 3.0f);
		int const iNumber = parseFlagCountColor(getBugOptionINT("MainInterface__FlagStackCountNumberColor",
				FLAGCOUNT_COLOR_SECONDARY), FLAGCOUNT_COLOR_SECONDARY);
		int const iBackground = parseFlagCountColor(getBugOptionINT("MainInterface__FlagStackCountBackgroundColor",
				FLAGCOUNT_COLOR_PRIMARY), FLAGCOUNT_COLOR_PRIMARY);
		int const iUnderlay = parseFlagCountColor(getBugOptionINT("MainInterface__FlagStackCountUnderlayColor",
				FLAGCOUNT_COLOR_BLACK), FLAGCOUNT_COLOR_BLACK);
		if (bEnabled != g_bFlagStackCountEnabled || fX != g_fFlagCountX || fY != g_fFlagCountY
				|| fScale != g_fFlagCountScale || iNumber != g_iFlagCountNumberColor
				|| iBackground != g_iFlagCountBackgroundColor || iUnderlay != g_iFlagCountUnderlayColor)
		{
			g_bFlagStackCountEnabled = bEnabled;
			g_fFlagCountX = fX;
			g_fFlagCountY = fY;
			g_fFlagCountScale = fScale;
			g_iFlagCountNumberColor = iNumber;
			g_iFlagCountBackgroundColor = iBackground;
			g_iFlagCountUnderlayColor = iUnderlay;
			g_iFlagCountOptionsGen++; // existing readouts are rebuilt at their flag's next update
			/*	Redraw now: a dirty plot flag makes the EXE call CvMap::updateFlagSymbols ->
				CvPlot::updateFlagSymbol -> updateUnitInfo, whose medallion update runs our hook.
				Without this, a flag only picks up the change on a stack change or selection. */
			if (GC.IsGraphicsInitialized())
				GC.getMapINLINE().setFlagsDirty();
		}
	}
	// MOD - END - RI - Flag stack count

	// MOD - RI - UI scaling: per-font popup right-margin. Widened button-popups (theme
	// Window_Popup_DefaultMin: 168/168/450/640 px at Small/Normal/Large/XL) would overflow the
	// right screen edge because the EXE right-justifies with the pre-min (~380) width; enlarge the
	// 20px margin by (width - 380) to shift them left. Normal/Small = 20 (identity). This margin is
	// GLOBAL to every right-justified popup, so Window_MainMenu_DefaultMin width must move by the same
	// delta (main menu XL 530 = its ~273 natural + margin) or the menu drifts off its edge.
	// The old imm8 127px cap is GONE: setPopupXMargin now installs an imm32 SUB-EAX code cave, so the
	// margin (and popup width) can go arbitrarily large. Rule: shift = popupWidth - 380 (both ~est.;
	// tune if a popup clips the right edge or floats too far left).
	static int const aPopupXShift[4] = { 0, 0, 160, 240 }; // Small, Normal, Large, XL; margin = 20+shift. Large 160 => margin 180 for a ~560px popup; XL 240 => margin 260 for a ~640px popup (natural ~380).
	int iPopupFont = getBugOptionINT("RIUISCALE__FontSize", 1);
	if (iPopupFont < 0 || iPopupFont > 3)
		iPopupFont = 1;
	setPopupXMargin(20 + aPopupXShift[iPopupFont]);

	// MOD - RI - UI scaling: per-font popup HEADER font. The EXE wraps every popup header in a
	// hardcoded "<font=4>%s</font>" template, so headers ignore the .Header role and are always
	// the biggest font (Size4 = 36px at XL) with a tall header band. Rewrite that '4' digit per
	// font: XL -> '3' (Size3, smaller header + smaller gap), else '4' (identity). See setPopupHeaderFont.
	// Header stays at the stock <font=4> now that the header/body gap is fixed separately by
	// setPopupContentReserve; the '<font=N>' lever is kept (identity) in case we want to shrink it later.
	static int const aPopupHdrDigit[4] = { '4', '4', '4', '4' }; // Small, Normal, Large, XL (all identity)
	setPopupHeaderFont(aPopupHdrDigit[iPopupFont]);

	// MOD - RI - UI scaling: shrink the engine's hardcoded +200px bodyless-popup content reserve -
	// the empty band below the header on header-only popups (production, tech, ...). Fixed 200 in the
	// EXE (font-independent), so keep it at Normal/Small (stock) and drop it at XL. Large left at 200
	// for now (same gap applies there - lower this entry too if you want it). See setPopupContentReserve.
	static int const aPopupReserve[4] = { 200, 200, 200, 20 }; // Small, Normal, Large, XL
	setPopupContentReserve(aPopupReserve[iPopupFont]);

	// MOD - RI - UI scaling: per-font popup HEADER/BODY wrap width. A wrapping popup header/body label
	// caches its PREFERRED height by wrapping at its inner text-block's fixed-width field [inner+0x168],
	// which is seeded to the popup's NATURAL content width (~360) at build time. RI widens the popup
	// window (Window_Popup_DefaultMin) only AFTER that measure, so the label reserves a tall cell (e.g.
	// 192px @ 360) but draws the text at the wider width (~2-3 lines) - leaving a large empty band (the
	// header/body gap). setPopupHeaderWrap installs a cave at FUN_00577090's entry (the text-block's
	// own-content measure) that, for the header/body label class (vtable 0x00AF496C), overrides
	// [inner+0x168] with a live per-font width so the preferred measure happens at the widened width and
	// the cell matches the drawn height. Small/Normal keep the natural width (0 = no override). Value =
	// widened window width minus ~popup margins; tune per font if a residual gap remains (raise) or the
	// header text clips at the bottom (lower).
	static int const aPopupHdrWrapW[4] = { 0, 0, 480, 560 }; // Small, Normal, Large, XL (0 = natural/no override)
	setPopupHeaderWrap(aPopupHdrWrapW[iPopupFont]);
}


void Civ4BeyondSwordMods::patchCityBucket()
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	if (m_bCityBucketPatched)
		return;
	m_bCityBucketPatched = true;
	CityBucketPatch patch;
	patch.apply();
}


// MOD - START - RI - table row-height rescale
void Civ4BeyondSwordMods::patchTableRowHeight()
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	if (m_bTableRowHeightPatched)
		return;
	m_bTableRowHeightPatched = true;
	TableRowHeightPatch patch;
	patch.apply();
}


// MOD - START - RI - City Billboard Size option
/*	Billboard model scale percent from the UI Scaling tab's City Billboard Size option (RIUISCALE__BillboardSize,
	index 0 Small / 1 Normal / 2 Large, default Normal), read straight from UI Scaling Config.ini because BUG's
	option store is not up at startup. Normal = original size at any font; Large = grows with the font
	(CITY_BILLBOARD_SCALE_PERCENT_<font>); Small = CITY_BILLBOARD_SIZE_SMALL_PERCENT. Applies after a restart. */
static int cityBillboardModelPercent(int iFont)
{
	static char const* const aszScale[4] = { "CITY_BILLBOARD_SCALE_PERCENT_SMALL", "CITY_BILLBOARD_SCALE_PERCENT_NORMAL",
			"CITY_BILLBOARD_SCALE_PERCENT_LARGE", "CITY_BILLBOARD_SCALE_PERCENT_XL" };
	std::map<CvString, CvString> ini;
	readBugSettingsIni("UI Scaling Config.ini", ini);
	int iOption = 1;
	std::map<CvString, CvString>::const_iterator it = ini.find(CvString("City Billboard Size"));
	if (it != ini.end())
		iOption = atoi(it->second.c_str());
	int iPercent = 100;
	if (iOption == 0)
		iPercent = GC.getDefineINT("CITY_BILLBOARD_SIZE_SMALL_PERCENT");
	else if (iOption == 2)
		iPercent = GC.getDefineINT(aszScale[iFont]);
	if (iPercent <= 0)
		iPercent = 100;
	smcLog("cityBillboardModelPercent: City Billboard Size option %d -> model %d percent", iOption, iPercent);
	return iPercent;
}
// MOD - END - RI - City Billboard Size option

// MOD - START - RI - Colourblind Mode
/*	Colour vision mode from the Graphics tab's Colour Vision option (RIRENDER__ColourVision,
	index 0 Off / 1 Protanopia / 2 Deuteranopia / 3 Tritanopia, default Off), read straight from
	Realism Render Config.ini because BUG's option store is not up when the colour XML loads.
	CvXMLLoadUtility::LoadPreMenuGlobals uses it to pick the override files; applies after a restart. */
int readColourVisionMode()
{
	std::map<CvString, CvString> ini;
	readBugSettingsIni("Realism Render Config.ini", ini);
	int iMode = 0;
	std::map<CvString, CvString>::const_iterator it = ini.find(CvString("Colour Vision"));
	if (it != ini.end())
		iMode = atoi(it->second.c_str());
	if (iMode < 0 || iMode > 3)
		iMode = 0;
	smcLog("readColourVisionMode: Colour Vision option %d", iMode);
	return iMode;
}
// MOD - END - RI - Colourblind Mode

// MOD - START - RI - City Billboard font
/*	Pixel size of theme font ".Size<iSize>_Bold" in the active theme (Civ4Theme_Common_Active.thm: the 3rd GFont
	argument), or 0 if absent (e.g. the Small preset has no Size1_Bold). Commented-out definitions are skipped.
	Kept separate from readActiveThemeFontIndex (which other features use) to leave that function untouched. */
static int activeThemeBoldPx(int iSize)
{
	char const* pszMod = gDLL->getModName(true);
	if (pszMod == NULL || pszMod[0] == '\0')
		return 0;
	std::string sPath = pszMod;
	char const cLast = sPath[sPath.size() - 1];
	if (cLast != '\\' && cLast != '/')
		sPath += '\\';
	appendActiveThemePath(sPath); // MOD - RI - Dynamic mod name
	FILE* f = fopen(sPath.c_str(), "rb");
	if (f == NULL)
		return 0;
	std::string data;
	{
		char buf[4096];
		size_t n;
		while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
			data.append(buf, n);
	}
	fclose(f);
	char szKey[32];
	sprintf(szKey, ".Size%d_Bold", iSize);
	std::string::size_type k = 0;
	while ((k = data.find(szKey, k)) != std::string::npos)
	{
		std::string::size_type iLine = data.rfind('\n', k);
		iLine = (iLine == std::string::npos) ? 0 : iLine + 1;
		while (iLine < k && (data[iLine] == ' ' || data[iLine] == '\t'))
			iLine++;
		if (data.compare(iLine, 2, "//") == 0) // commented-out definition
		{
			k += 1;
			continue;
		}
		std::string::size_type q = data.find("GFont(", k);
		if (q == std::string::npos)
			return 0;
		q += 6;
		for (int i = 0; i < 2; i++) // skip the two quoted string args and their commas
		{
			q = data.find('"', q); if (q == std::string::npos) return 0; q++;
			q = data.find('"', q); if (q == std::string::npos) return 0; q++;
			q = data.find(',', q); if (q == std::string::npos) return 0; q++;
		}
		while (q < data.size() && (data[q] == ' ' || data[q] == '\t'))
			q++;
		int iPx = 0;
		while (q < data.size() && data[q] >= '0' && data[q] <= '9')
			iPx = iPx * 10 + (data[q++] - '0');
		return iPx;
	}
	return 0;
}
// MOD - END - RI - City Billboard font

// MOD - START - RI - City Billboard Width
void Civ4BeyondSwordMods::patchCityBillboardWidth()
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	if (m_bCityBillboardWidthPatched)
		return;
	m_bCityBillboardWidthPatched = true;
	// Billboard scale follows the UI font size (theme preset; a font change needs a restart anyway).
	static char const* const aszScale[4] = { "CITY_BILLBOARD_SCALE_PERCENT_SMALL", "CITY_BILLBOARD_SCALE_PERCENT_NORMAL",
			"CITY_BILLBOARD_SCALE_PERCENT_LARGE", "CITY_BILLBOARD_SCALE_PERCENT_XL" };
	int const iFont = readActiveThemeFontIndex(); // 0 Small .. 3 XL; Normal on failure
	int iPercent = GC.getDefineINT(aszScale[iFont]);
	if (iPercent <= 0)
		iPercent = 100;
	int iModelPercent = cityBillboardModelPercent(iFont);
	// MOD - START - RI - Gamefont billboard bar scale: with gamefont billboards the text grows with the per-size
	// gamefont, so the bar alone is enlarged by CITY_BILLBOARD_GAMEFONT_BAR_PERCENT_<font> (root x B, text / B;
	// icons and city size grow with the bar). GFC billboards are unaffected.
	CvArtInfoMisc const* pBillboardArt = ARTFILEMGR.getMiscArtInfo("CITY_BILLBOARDS");
	if (pBillboardArt != NULL && pBillboardArt->getScale() > 0.0f)
	{
		static char const* const aszBar[4] = { "CITY_BILLBOARD_GAMEFONT_BAR_PERCENT_SMALL", "CITY_BILLBOARD_GAMEFONT_BAR_PERCENT_NORMAL",
				"CITY_BILLBOARD_GAMEFONT_BAR_PERCENT_LARGE", "CITY_BILLBOARD_GAMEFONT_BAR_PERCENT_XL" };
		int iBarPercent = GC.getDefineINT(aszBar[iFont]);
		if (iBarPercent <= 0)
			iBarPercent = 100;
		iModelPercent = (iModelPercent * iBarPercent + 50) / 100;
		BillboardTextScalePatch textPatch(iBarPercent);
		textPatch.apply();
		smcLog("patchCityBillboardWidth: gamefont billboards, bar %d percent -> model %d percent", iBarPercent, iModelPercent);
	}
	// MOD - END - RI - Gamefont billboard bar scale
	// MOD - START - RI - City Billboard font: draw the name/production text in the theme bold size closest to
	// 24 px (the Normal-font billboard text) times the billboard scale, so the texture is ~1:1 on screen instead of
	// a big font shrunk (minification aliasing). The texture then scales with the chosen size; text-to-bar
	// proportion depends only on the model scale. Falls back to Size4_Bold at the font percent if unreadable.
	int const iTargetPx = (24 * iModelPercent + 50) / 100;
	int iBestSize = 0;
	int iBestPx = 0;
	for (int iSize = 1; iSize <= 4; iSize++)
	{
		int const iPx = activeThemeBoldPx(iSize);
		if (iPx <= 0)
			continue;
		if (iBestSize == 0 || abs(iPx - iTargetPx) < abs(iBestPx - iTargetPx))
		{
			iBestSize = iSize;
			iBestPx = iPx;
		}
	}
	char szFontKey[64];
	char const* szUseKey = NULL;
	int iTexPercent = iPercent;
	if (iBestSize > 0)
	{
		sprintf(szFontKey, "SF_CtrlTheme_Civ4_Control_Font_Size%d_Bold", iBestSize);
		szUseKey = szFontKey;
		iTexPercent = (iBestPx * 100 + 12) / 24;
	}
	smcLog("patchCityBillboardWidth: target %d px, chose Size%d_Bold (%d px), texture %d percent",
			iTargetPx, iBestSize, iBestPx, iTexPercent);
	// MOD - END - RI - City Billboard font
	CityBillboardWidthPatch patch(iTexPercent, iModelPercent, szUseKey); // texture: chosen font size; model: size option
	patch.apply();
}
// MOD - END - RI - City Billboard Width

// MOD - START - RI - Per-font-size GameFont
/*	Points the gamefont art defines at the per-UI-font-size files (Assets/res/Fonts/GameFont[_75]_<Small|Large|XL>.tga,
	same cell topology as the Normal files so both the text and the city-billboard numbering are unchanged).
	Called from CvArtFileMgr::Reset right after the art defines load; a font-size change needs a restart anyway. */
void Civ4BeyondSwordMods::applyGameFontSizePaths()
{
	static char const* const aszSuffix[4] = { "_Small", "", "_Large", "_XL" }; // readActiveThemeFontIndex order
	int const iFont = readActiveThemeFontIndex();
	smcLog("applyGameFontSizePaths: called, font index %d", iFont);
	if (aszSuffix[iFont][0] != '\0')
	{
		static char const* const aszKeys[2] = { "FONTS_GAMEFONT", "FONTS_SMALLFONT" };
		for (int i = 0; i < 2; i++)
		{
			CvArtInfoInterface* pInfo = ARTFILEMGR.getInterfaceArtInfo(aszKeys[i]);
			if (pInfo == NULL)
				continue;
			CvString szPath = pInfo->getPath(); // e.g. res/Fonts/GameFont.tga
			CvString::size_type iDot = szPath.rfind('.');
			if (iDot == CvString::npos)
				continue;
			szPath.insert(iDot, aszSuffix[iFont]); // -> res/Fonts/GameFont_XL.tga
			pInfo->setPath(szPath.c_str());
			smcLog("applyGameFontSizePaths: %s -> %s", aszKeys[i], szPath.c_str());
		}
	}
	// MOD - START - RI - Per-font-size GameFont metrics: scale the EXE's fixed gamefont metrics with the files.
	// GlobalDefines may not be loaded yet at art-define time; fall back to the factors the files were made with.
	if (memoryPatchesDisabled())
		return;
	static char const* const aszScale[4] = { "GAMEFONT_SCALE_PERCENT_SMALL", "", "GAMEFONT_SCALE_PERCENT_LARGE", "GAMEFONT_SCALE_PERCENT_XL" };
	static int const aiFallback[4] = { 78, 100, 122, 144 };
	int iPercent = (aszScale[iFont][0] != '\0') ? GC.getDefineINT(aszScale[iFont]) : 100;
	smcLog("applyGameFontSizePaths: %s = %d%s", aszScale[iFont], iPercent, iPercent > 0 ? "" : " (not loaded, using fallback)");
	if (iPercent <= 0)
		iPercent = aiFallback[iFont];
	if (aszSuffix[iFont][0] != '\0')
	{
		GameFontMetricsPatch patch(iPercent);
		patch.apply();
		BillboardIconScalePatch iconPatch(iPercent);
		iconPatch.apply();
		BillboardSizeScalePatch sizePatch(iPercent);
		sizePatch.apply();
	}
	// Map signs follow the City Billboard Size option at every font size; their text cancels the gamefont
	// enlargement and inherits the plate scale (see SignScalePatch).
	SignScalePatch signPatch(cityBillboardModelPercent(iFont), iPercent);
	signPatch.apply();
	// MOD - END - RI - Per-font-size GameFont metrics
}
// MOD - END - RI - Per-font-size GameFont


// MOD - START - RI - tooltip max width (BUG option, live like setPlotHelpWidth)
/*	The widget hover tooltip's max width is a hardcoded PUSH 0x104 (=260px) imm32 at
	0x006163f7, consumed by the shared tooltip constructor FUN_00616280 (which auto-sizes
	content up to this cap). Locate & cache the operand once (verifying stock 260), then
	rewrite it live from the MainInterface__ToolTipWidth BUG option in refreshPlotHelp().
	Takes effect for tooltips built after the change (fully on reload), same semantics as
	plot-help width. V1 (GoG 3.19) address only; guarded, skips on V2/unknown EXE. */
void Civ4BeyondSwordMods::setToolTipWidth(int iPixels)
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	INT32 const iNewVal = static_cast<INT32>(std::max(120, std::min(iPixels, 2000)));
	if (m_pToolTipWidthOperand == NULL)
	{
		INT32 const iStockVal = 0x104; // 260
		// The site is `PUSH 0x104; MOV ECX,EBP; CALL <+0x50 setter>` in the shared
		// tooltip ctor; identical bytes (68 04 01 00 00 8B CD) in both variants, only
		// the address + CALL target differ. V1 = GoG/non-Steam (setter FUN_00792c61),
		// V2 = Steam (setter FUN_007923cd). Match opcode + stock value + MOV ECX,EBP so
		// we never bind the wrong site; the value check also naturally skips the other
		// variant's address (which won't hold PUSH 0x104).
		uint const aInstrAddresses[] = { 0x006163F7, 0x00616167 };
		for (int i = 0; i < ARRAYSIZE(aInstrAddresses); i++)
		{
			byte* p = reinterpret_cast<byte*>(aInstrAddresses[i]);
			if (isReadableMem(p, 7) &&
				p[0] == 0x68 && *reinterpret_cast<INT32*>(p + 1) == iStockVal &&
				p[5] == 0x8B && p[6] == 0xCD) // PUSH 0x104; MOV ECX,EBP
			{
				m_pToolTipWidthOperand = p + 1;
				break;
			}
		}
		if (m_pToolTipWidthOperand == NULL)
		{
			smcLog(
				"setToolTipWidth: could not locate PUSH 0x104 (V2/unknown EXE?); skipped");
			return;
		}
	}
	if (*reinterpret_cast<INT32*>(m_pToolTipWidthOperand) == iNewVal)
		return;
	if (!smcWriteValue<INT32>(m_pToolTipWidthOperand, iNewVal))
		return;
	smcLog("setToolTipWidth: operand -> %d at 0x%p",
			iNewVal, m_pToolTipWidthOperand);
}
// MOD - END - RI

// MOD - START - RI - recent-events message width
/*	The on-screen recent-events message box (the stack of turn messages under the top bar)
	is a text control at interface +0x108, built in FUN_00503760:
	  MOV ECX,[EBP+0x108] ; PUSH 0x3C ; CALL FUN_007bc5d3   (V1 @ 0x00503F24)
	FUN_007bc5d3 stores the char-unit wrap width at control +0x148 (same setter as plot help).
	The redraw (Event_DIRTY_BIT -> FUN_00509730 -> FUN_00509520) sizes the backing panel at
	+0x104 to the text extent and centres it, so this wrap width is the box's real cap.
	Imm8 PUSH (sign-extended), hence the 1..127 clamp. The control is built once, when the
	interface is created (FUN_00503760 is a virtual init), which is before any refreshPlotHelp(),
	so the operand patch alone never reaches it; the live control is therefore also set directly
	(see below) and the box picks the width up on the next message. Located once (V1 site, else a
	pattern scan around it for other variants) + cached; re-applied via refreshPlotHelp(). */
void Civ4BeyondSwordMods::setEventMessageWidth(int iCharUnits)
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	byte const iNewVal = static_cast<byte>(std::max(1, std::min(iCharUnits, 127)));
	if (m_pEventMessageWidthOperand == NULL)
	{
		// MOV ECX,[EBP+0x108] ; PUSH 0x3C  - matches the stock value, so only the right site binds.
		static byte const aPattern[] = { 0x8B, 0x8D, 0x08, 0x01, 0x00, 0x00, 0x6A, 0x3C };
		int const iOperandOffset = 7;
		static DWORD const aSites[] = { 0x00503F24 }; // V1; V2 unknown -> pattern scan
		char const* szHow = NULL;
		byte* const pSite = smcLocate(aPattern, NULL, ARRAYSIZE(aPattern),
				aSites, ARRAYSIZE(aSites), 64 * 1024, &szHow);
		if (pSite == NULL)
		{
			smcLog("%s", "setEventMessageWidth: could not locate PUSH 0x3C near 0x00503F24; skipped");
			return;
		}
		m_pEventMessageWidthOperand = pSite + iOperandOffset;
		smcLog("setEventMessageWidth: %s at 0x%p", szHow, pSite);

		/*	For the live set below, take two more facts from the same builder, so no
			further hardcoded addresses are needed:
			- the wrap-width setter (FUN_007bc5d3 on V1) from the CALL rel32 right after
			  the PUSH (pSite + 8);
			- the control's vtable from the ctor's MOV [ESI],imm32 (C7 06 imm32) at
			  pSite - 0x69 (V1 0x00503EBB, vtable 0x00AE791C).
			Either missing just disables the live set; the operand patch still applies. */
		byte* const pCall = pSite + 8;
		if (isReadableMem(pCall, 5) && pCall[0] == 0xE8)
			m_pEventMessageSetWrap = pCall + 5 + *reinterpret_cast<INT32 const*>(pCall + 1);
		byte* const pVtblMov = pSite - 0x69;
		if (isReadableMem(pVtblMov, 6) && pVtblMov[0] == 0xC7 && pVtblMov[1] == 0x06)
			m_uiEventMessageCtrlVtable = *reinterpret_cast<DWORD const*>(pVtblMov + 2);
		smcLog("setEventMessageWidth: setter 0x%p, control vtable 0x%08X",
				m_pEventMessageSetWrap, m_uiEventMessageCtrlVtable);
	}
	if (*m_pEventMessageWidthOperand != iNewVal)
	{
		if (smcWriteValue<byte>(m_pEventMessageWidthOperand, iNewVal))
			smcLog("setEventMessageWidth: operand -> %d at 0x%p",
					static_cast<int>(iNewVal), m_pEventMessageWidthOperand);
	}

	/*	Live control. The operand only affects a control built later, and the interface
		builds this one once at creation (before any refreshPlotHelp), so set it directly
		through the EXE's own setter. Guarded: the interface's +0x108 must hold an object
		whose vtable is the one the builder installs, else skip. */
	if (m_pEventMessageSetWrap == NULL || m_uiEventMessageCtrlVtable == 0)
		return;
	byte* const pIface = reinterpret_cast<byte*>(GC.getInterfacePtr());
	if (pIface == NULL || !isReadableMem(pIface + 0x108, 4))
		return;
	byte* const pCtrl = *reinterpret_cast<byte* const*>(pIface + 0x108);
	if (pCtrl == NULL || !isReadableMem(pCtrl, 4) || !isReadableMem(pCtrl + 0x148, 4))
		return;
	if (*reinterpret_cast<DWORD const*>(pCtrl) != m_uiEventMessageCtrlVtable)
	{
		if (!m_bEventMessageLiveWarned)
		{
			m_bEventMessageLiveWarned = true;
			smcLog("setEventMessageWidth: iface 0x%p +0x108 = 0x%p has vtable 0x%08X, expected 0x%08X; live set skipped",
					pIface, pCtrl, *reinterpret_cast<DWORD const*>(pCtrl), m_uiEventMessageCtrlVtable);
		}
		return;
	}
	int const iOld = *reinterpret_cast<int const*>(pCtrl + 0x148);
	if (iOld == iNewVal)
		return;
	// FUN_007bc5d3 is __thiscall(int), RET 4: call it as __fastcall with a dummy EDX.
	typedef void (__fastcall *FnSetWrapWidth)(void* pThis, void* pDummyEdx, int iWidth);
	reinterpret_cast<FnSetWrapWidth>(m_pEventMessageSetWrap)(pCtrl, NULL, iNewVal);
	smcLog("setEventMessageWidth: live control 0x%p (iface 0x%p) %d -> %d",
			pCtrl, pIface, iOld, static_cast<int>(iNewVal));
}
// MOD - END - RI - recent-events message width


void Civ4BeyondSwordMods::patchAirMissionFigureOpacity()
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	// All this witchcraft is needed to be able to display more than one figure in non-air units doing the interception; otherwise we get ugly blink in-out of constituent unit figures as they take their turns attacking 
	if (m_bAirMissionOpacityPatched)
		return;
	m_bAirMissionOpacityPatched = true;
	AirMissionFigureHidePatch hidePatch;
	hidePatch.apply();
	AirMissionFigureOpacityPatch opacityPatch;
	opacityPatch.apply();
	AirMissionSingleFigurePatch singleFigurePatch;
	singleFigurePatch.apply();
	//	Retarget the air-to-air winner's clip from ANIMATIONPATH_AIRSTRIKE (bomb run)
	//	to ANIMATIONPATH_AIR_INTERCEPT so fighters play their Intercept (1022) clip.
	AirInterceptClipPatch interceptClipPatch;
	interceptClipPatch.apply();
	//	Suppress the engine's getBestDefender "begin combat" reaction (a stray clip
	//	on a city bystander) for air-to-air combats that carry a real defender.
	BystanderReactionPatch bystanderReactionPatch;
	bystanderReactionPatch.apply();
}

// MOD - START - RI - Map-centering camera distance
void Civ4BeyondSwordMods::patchCameraMaxDistance()
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	if (m_bCameraMaxDistancePatched)
		return;
	m_bCameraMaxDistancePatched = true;
	CameraMaxDistanceFlipPatch patch;
	patch.apply();
}
// MOD - END - RI - Map-centering camera distance

// MOD - START - RI - Pedia coastal model order
/*	The Civilopedia 3D widget constructor (FUN_0045e940, V1) loads one of five
	backdrops by environment type. Only the all-water scene (type 2) inserts the
	unit/building model as the scene root's FIRST child (FUN_00460650, an
	insert-at-0 via NiNode::SetAt); every other type appends it LAST with
	AttachChild (vtable +0x78 at LAB_0045eee4). The widget draws in depth-first
	child order, so on the coastal scene (type 4) the building is drawn after the
	backdrop water, which has already written depth - the building's underwater
	parts fail the depth test instead of being blended over by the water.

	Drawn first, the model's alpha-faded parts (building bases, the SHADOW quad) blend
	into the widget's clear colour rather than into water, and their depth writes keep
	the backdrop's opaque lower water plane out from under them. The coastal scene's
	sky dome hides the clear colour everywhere else, so the cave also sets it to a
	water colour: those parts then fade into water. [ESP+0x10..0x1C] is copied into
	the widget render object at 0045f5ad (FUN_0045e940 V1) - taken to be the clear
	colour (it is what shows as light blue behind the all-water scene); unverified.

	Fix: the coastal branch ends with
	  0045f1c6  E9 <rel32>   JMP LAB_0045eee2      ; -> XOR ESI,ESI + AttachChild
	Redirect that jump to a cave doing what the water branch's tail (0045f03d) does,
	with the coastal clear colour instead of the water scene's light blue:
	  C7 44 24 10 <f32>      MOV [ESP+0x10],R      ; clear colour (water_green.dds average)
	  C7 44 24 14 <f32>      MOV [ESP+0x14],G
	  C7 44 24 18 <f32>      MOV [ESP+0x18],B
	  C7 44 24 1C <1.0f>     MOV [ESP+0x1C],A
	  8B 3F                  MOV EDI,[EDI]         ; EDI = LEA [EBP+0xC] in both branches
	  57                     PUSH EDI              ; scene root
	  FF 75 08               PUSH [EBP+0x8]        ; model
	  E8 <rel32>             CALL pediaInsertModel ; __stdcall: insert before the PediaModelSlot
	                                               ; marker, else FUN_00460650 (insert at 0)
	  8B 45 0C               MOV EAX,[EBP+0xC]     ; scene root
	  50                     PUSH EAX
	  E8 <rel32>             CALL pediaCullShadows ; __stdcall, callee pops (see below)
	  E9 <rel32>             JMP LAB_0045eef1      ; same continuation as after AttachChild
	The CALL/JMP targets are read from the water tail's own rel32s. Both branches
	reach this point with ESP at body level and SEH state 4, and the coastal-only
	rotation / zoom doubling run before and after this block, so they are kept.

	Both sites are located by signature over .text (exactly one hit each), so the
	V2 build is covered without hardcoded addresses.

	Shadows: drawn first, a model's SHADOW quad lands on the water surface (it sits
	at water Z) instead of on the shore behind it, so the cave also calls
	pediaCullShadows on the scene after inserting the model, which sets the
	app-culled bit on every object whose name contains "shadow". Gamebryo layout used (from FUN_00460510 /
	FUN_004605c0 / FUN_00460650): name char* at +0x08, flags at +0x18 (bit 0 =
	app-culled, what the exe's own "CutTree" handling sets), NiNode children array
	at +0xB0 with count at +0xB6, GetRTTI at vtable slot 1, NiRTTI = {name, base}.
	The name offset is inferred; a wrong guess just culls nothing (see the log). */
namespace
{
// VC7.1 rejects __thiscall typedefs; __fastcall with a dummy EDX has the same ABI.
typedef void* (__fastcall *FN_NiGetRTTI)(void* pThis, void* edxDummy);

static int  g_iPediaCullLogs = 0;

static bool niIsKindOf(void* pObj, const char* szClass)
{
	if (!isReadableMem(pObj, sizeof(void*)))
		return false;
	DWORD const* const pVtbl = *reinterpret_cast<DWORD**>(pObj);
	if (!isReadableMem(pVtbl, 2 * sizeof(DWORD)))
		return false;
	void* pRTTI = reinterpret_cast<FN_NiGetRTTI>(pVtbl[1])(pObj, NULL);
	size_t const uiLen = strlen(szClass) + 1;
	for (int i = 0; pRTTI != NULL && i < 16; i++)	// walk the base-class chain
	{
		if (!isReadableMem(pRTTI, 2 * sizeof(void*)))
			return false;
		char const* const szName = *reinterpret_cast<char**>(pRTTI);
		if (szName != NULL && isReadableMem(szName, uiLen) && memcmp(szName, szClass, uiLen) == 0)
			return true;
		pRTTI = reinterpret_cast<void**>(pRTTI)[1];
	}
	return false;
}

static int pediaCullShadowsIn(byte* pObj, int iDepth)
{
	if (pObj == NULL || iDepth > 32 || !isReadableMem(pObj, 0x1C))
		return 0;
	char const* const szName = *reinterpret_cast<char**>(pObj + 0x08);
	if (szName != NULL && isReadableMem(szName, 64))
	{
		char szLower[64];
		int i = 0;
		for (; i < 63 && szName[i] != '\0'; i++)
			szLower[i] = static_cast<char>(tolower(static_cast<unsigned char>(szName[i])));
		szLower[i] = '\0';
		if (strstr(szLower, "shadow") != NULL)
		{
			pObj[0x18] |= 1;	// app-culled
			return 1;
		}
	}
	int iCulled = 0;
	if (isReadableMem(pObj, 0xB8) && niIsKindOf(pObj, "NiNode"))
	{
		byte** const aChildren = *reinterpret_cast<byte***>(pObj + 0xB0);
		int const iCount = *reinterpret_cast<unsigned short*>(pObj + 0xB6);
		if (aChildren != NULL && isReadableMem(aChildren, iCount * sizeof(byte*)))
		{
			for (int i = 0; i < iCount; i++)
				iCulled += pediaCullShadowsIn(aChildren[i], iDepth + 1);
		}
	}
	return iCulled;
}

// Called from the coastal cave with the scene root (callee pops its argument).
static void __stdcall pediaCullShadows(void* pScene)
{
	int const iCulled = pediaCullShadowsIn(static_cast<byte*>(pScene), 0);
	if (g_iPediaCullLogs < 5)
	{
		g_iPediaCullLogs++;
		smcLog("PediaAmphibModelOrderPatch: culled %d shadow object(s)", iCulled);
	}
}

/*	Model placement. The widget draws in depth-first child order, so where the model
	sits among the backdrop's children decides what its alpha-faded parts blend into.
	If the backdrop root has a child named PEDIA_MODEL_SLOT_NAME (an empty NiNode placed
	in the backdrop NIF), the model is inserted just before it - e.g. after the water
	floor and shore, before the top water plane. Otherwise it falls back to the exe's
	insert-at-0 (FUN_00460650). The insert mirrors FUN_00460650 generalised to a start
	index: NiNode::SetAt (vtable +0x84, returns the previous child as a smart pointer
	through a hidden return slot) shifts children up one by one, carrying the displaced
	child, and AttachChild (vtable +0x78) re-appends the last. Reference counts are
	handled as FUN_00460650 does: refcount at +4, deleting destructor at vtable slot 0. */
static char const* const PEDIA_MODEL_SLOT_NAME = "PediaModelSlot";
// __thiscall emulated with __fastcall + dummy EDX (VC7.1 rejects __thiscall typedefs).
typedef void (__fastcall *FN_NiInsertFirst)(void* pModel, void* edxDummy, void* pScene);
typedef void (__fastcall *FN_NiSetAt)(void* pNode, void* edxDummy, void** ppOld, unsigned int uiIndex, void* pChild);
typedef void (__fastcall *FN_NiAttachChild)(void* pNode, void* edxDummy, void* pChild, int bFirstAvail);
typedef void (__fastcall *FN_NiDeletingDtor)(void* pObj, void* edxDummy, unsigned int uiFlags);
static FN_NiInsertFirst g_pfnNiInsertFirst = NULL;	// FUN_00460650, set at patch time
static int g_iPediaInsertLogs = 0;

static void niIncRef(void* pObj)
{
	if (pObj != NULL)
		InterlockedIncrement(reinterpret_cast<LONG*>(static_cast<byte*>(pObj) + 4));
}

static void niDecRef(void* pObj)
{
	if (pObj != NULL && InterlockedDecrement(reinterpret_cast<LONG*>(static_cast<byte*>(pObj) + 4)) == 0)
		reinterpret_cast<FN_NiDeletingDtor>((*reinterpret_cast<DWORD**>(pObj))[0])(pObj, NULL, 1);
}

// Index of the backdrop root's child named PEDIA_MODEL_SLOT_NAME, or -1.
static int pediaFindModelSlot(byte* pScene)
{
	if (pScene == NULL || !isReadableMem(pScene, 0xB8))
		return -1;
	byte** const aChildren = *reinterpret_cast<byte***>(pScene + 0xB0);
	int const iCount = *reinterpret_cast<unsigned short*>(pScene + 0xB6);
	if (aChildren == NULL || !isReadableMem(aChildren, iCount * sizeof(byte*)))
		return -1;
	size_t const uiLen = strlen(PEDIA_MODEL_SLOT_NAME) + 1;
	for (int i = 0; i < iCount; i++)
	{
		byte* const pChild = aChildren[i];
		if (pChild == NULL || !isReadableMem(pChild, 0x0C))
			continue;
		char const* const szName = *reinterpret_cast<char**>(pChild + 0x08);
		if (szName != NULL && isReadableMem(szName, uiLen) &&
			_strnicmp(szName, PEDIA_MODEL_SLOT_NAME, uiLen) == 0)
		{
			return i;
		}
	}
	return -1;
}

// Called from the coastal cave in place of FUN_00460650 (callee pops both arguments).
static void __stdcall pediaInsertModel(void* pModel, void* pScene)
{
	int const iSlot = pediaFindModelSlot(static_cast<byte*>(pScene));
	if (g_iPediaInsertLogs < 5)
	{
		g_iPediaInsertLogs++;
		smcLog("PediaAmphibModelOrderPatch: model inserted at child %d (%s)",
			iSlot < 0 ? 0 : iSlot, iSlot < 0 ? "no PediaModelSlot marker; insert-first" : "before PediaModelSlot");
	}
	if (iSlot < 0)
	{
		g_pfnNiInsertFirst(pModel, NULL, pScene);
		return;
	}
	DWORD const* const pVtbl = *reinterpret_cast<DWORD**>(pScene);
	FN_NiSetAt const pfnSetAt = reinterpret_cast<FN_NiSetAt>(pVtbl[0x84 / 4]);
	FN_NiAttachChild const pfnAttach = reinterpret_cast<FN_NiAttachChild>(pVtbl[0x78 / 4]);
	void* pCarry = pModel;
	niIncRef(pCarry);
	for (unsigned int i = static_cast<unsigned int>(iSlot);
		i < *reinterpret_cast<unsigned short*>(static_cast<byte*>(pScene) + 0xB6); i++)
	{
		void* pOld = NULL;	// smart pointer constructed by SetAt (holds one reference)
		pfnSetAt(pScene, NULL, &pOld, i, pCarry);
		if (pCarry != pOld)
		{
			niDecRef(pCarry);
			pCarry = pOld;
			niIncRef(pCarry);
		}
		niDecRef(pOld);
	}
	if (pCarry != NULL)
		pfnAttach(pScene, NULL, pCarry, 0);
	niDecRef(pCarry);
}

class PediaAmphibModelOrderPatch : RuntimePatch
{
public:
	void apply() // override
	{
		// Coastal branch tail: clear-colour copies, then JMP LAB_0045eee2 (at +32).
		static const byte aAmphibTail[] = {
			0x8B, 0x4C, 0x24, 0x28,                          // MOV ECX,[ESP+0x28]
			0xC7, 0x44, 0x24, 0x2C, 0x00, 0x00, 0x80, 0x3F,  // MOV [ESP+0x2C],1.0f
			0x89, 0x54, 0x24, 0x10,                          // MOV [ESP+0x10],EDX
			0x8B, 0x54, 0x24, 0x2C,                          // MOV EDX,[ESP+0x2C]
			0x89, 0x44, 0x24, 0x14,                          // MOV [ESP+0x14],EAX
			0x89, 0x4C, 0x24, 0x18,                          // MOV [ESP+0x18],ECX
			0x89, 0x54, 0x24, 0x1C,                          // MOV [ESP+0x1C],EDX
			0xE9                                             // JMP rel32
		};
		int const iJmpOffset = 32;
		// Water branch tail entry: MOV EDI,[EDI] + its clear-colour stores.
		static const byte aWaterEntry[] = {
			0x8B, 0x3F,                                      // MOV EDI,[EDI]
			0xC7, 0x44, 0x24, 0x20, 0x9F, 0x9E, 0x1E, 0x3F,  // MOV [ESP+0x20],0.62f
			0x8B, 0x4C, 0x24, 0x20,                          // MOV ECX,[ESP+0x20]
			0x89, 0x4C, 0x24, 0x10,                          // MOV [ESP+0x10],ECX
			0xC7, 0x44, 0x24, 0x2C, 0x00, 0x00, 0x80, 0x3F   // MOV [ESP+0x2C],1.0f
		};
		int const iWaterCallOffset = 0x46;	// E8 CALL FUN_00460650
		int const iWaterJmpOffset = 0x4B;	// E9 JMP LAB_0045eef1

		byte* pTextStart = NULL;
		byte* pTextEnd = NULL;
		if (!getTextSection(pTextStart, pTextEnd))
		{
			smcLog("PediaAmphibModelOrderPatch: no .text section; skipped");
			return;
		}
		byte* pAmphib = NULL;
		byte* pWater = NULL;
		int iAmphibHits = 0;
		int iWaterHits = 0;
		int const nA = ARRAYSIZE(aAmphibTail);
		int const nW = ARRAYSIZE(aWaterEntry);
		for (byte* p = pTextStart; p + std::max(nA, iWaterJmpOffset + 5) <= pTextEnd; p++)
		{
			if (*p == 0x8B)
			{
				if (matchBytes(p, aAmphibTail, NULL, nA))
				{
					pAmphib = p;
					iAmphibHits++;
				}
				else if (matchBytes(p, aWaterEntry, NULL, nW) &&
					p[iWaterCallOffset] == 0xE8 && p[iWaterJmpOffset] == 0xE9)
				{
					pWater = p;
					iWaterHits++;
				}
			}
		}
		if (iAmphibHits != 1 || iWaterHits != 1)
		{
			smcLog("PediaAmphibModelOrderPatch: coastal tail matched %d times, water"
				" entry %d times (expected 1 each); skipped", iAmphibHits, iWaterHits);
			return;
		}
		/*	Same function, water branch just before the coastal one (0x189 bytes apart
			in V1); a far-off pair means the signatures hit something else. */
		byte* const pJmp = pAmphib + iJmpOffset;
		if (pWater >= pJmp || pJmp - pWater > 0x400)
		{
			smcLog("PediaAmphibModelOrderPatch: implausible site pair (water 0x%p,"
				" coastal jmp 0x%p); skipped", pWater, pJmp);
			return;
		}
		// Stock target is LAB_0045eee2, which lies before the water branch in .text.
		byte* const pOldTarget = pJmp + 5 + *reinterpret_cast<INT32*>(pJmp + 1);
		if (pOldTarget < pTextStart || pOldTarget >= pWater)
		{
			smcLog("PediaAmphibModelOrderPatch: unexpected jump target 0x%p"
				" (already patched?); skipped", pOldTarget);
			return;
		}
		// The water tail's own CALL FUN_00460650 and JMP LAB_0045eef1 targets.
		byte* const pInsertFirst = pWater + iWaterCallOffset + 5 +
			*reinterpret_cast<INT32*>(pWater + iWaterCallOffset + 1);
		byte* const pContinue = pWater + iWaterJmpOffset + 5 +
			*reinterpret_cast<INT32*>(pWater + iWaterJmpOffset + 1);

		/*	Clear colour: the average colour of the coastal backdrop's water floor
			texture (Art/Interface/Screens/Civilopedia/Amphibious/water_green.dds). */
		static float const afColor[3] = { 0.125f, 0.206f, 0.213f };
		float const fAlpha = 1.0f;
		g_pfnNiInsertFirst = reinterpret_cast<FN_NiInsertFirst>(pInsertFirst);	// fallback without a marker

		byte* const pCave = reinterpret_cast<byte*>(
			VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
		if (pCave == NULL)
		{
			smcLog("PediaAmphibModelOrderPatch: VirtualAlloc FAILED");
			return;
		}
		int ic = 0;
		for (int iSlot = 0; iSlot < 4; iSlot++)
		{
			pCave[ic++] = 0xC7; pCave[ic++] = 0x44; pCave[ic++] = 0x24;	// MOV [ESP+disp8],imm32
			pCave[ic++] = static_cast<byte>(0x10 + 4 * iSlot);
			memcpy(pCave + ic, iSlot < 3 ? &afColor[iSlot] : &fAlpha, sizeof(float));
			ic += sizeof(float);
		}
		pCave[ic++] = 0x8B; pCave[ic++] = 0x3F;						// MOV EDI,[EDI]
		pCave[ic++] = 0x57;											// PUSH EDI (scene root)
		pCave[ic++] = 0xFF; pCave[ic++] = 0x75; pCave[ic++] = 0x08;	// PUSH [EBP+0x8] (model)
		pCave[ic++] = 0xE8;											// CALL pediaInsertModel (stdcall)
		*reinterpret_cast<INT32*>(pCave + ic) = static_cast<INT32>(
			reinterpret_cast<byte*>(&pediaInsertModel) - (pCave + ic + 4));
		ic += 4;
		pCave[ic++] = 0x8B; pCave[ic++] = 0x45; pCave[ic++] = 0x0C;	// MOV EAX,[EBP+0xC] (scene root)
		pCave[ic++] = 0x50;											// PUSH EAX
		pCave[ic++] = 0xE8;											// CALL pediaCullShadows (stdcall)
		*reinterpret_cast<INT32*>(pCave + ic) = static_cast<INT32>(
			reinterpret_cast<byte*>(&pediaCullShadows) - (pCave + ic + 4));
		ic += 4;
		pCave[ic++] = 0xE9;											// JMP LAB_0045eef1
		*reinterpret_cast<INT32*>(pCave + ic) =
			static_cast<INT32>(pContinue - (pCave + ic + 4));
		ic += 4;
		FlushInstructionCache(GetCurrentProcess(), pCave, ic);

		if (!unprotectPage(pJmp + 1, sizeof(INT32)))
		{
			smcLog("PediaAmphibModelOrderPatch: unprotectPage FAILED");
			return;
		}
		*reinterpret_cast<INT32*>(pJmp + 1) = static_cast<INT32>(pCave - (pJmp + 5));
		FlushInstructionCache(GetCurrentProcess(), pJmp, 5);
		smcLog("PediaAmphibModelOrderPatch: coastal JMP at 0x%p -> cave 0x%p"
			" (was 0x%p); insert-first 0x%p, continue 0x%p, clear colour %.3f %.3f %.3f",
			pJmp, pCave, pOldTarget, pInsertFirst, pContinue,
			afColor[0], afColor[1], afColor[2]);
	}
};
} // (end of unnamed namespace)

void Civ4BeyondSwordMods::patchPediaAmphibModelOrder()
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	if (m_bPediaAmphibModelOrderPatched)
		return;
	m_bPediaAmphibModelOrderPatched = true;
	PediaAmphibModelOrderPatch patch;
	patch.apply();
}
// MOD - END - RI - Pedia coastal model order

// MOD - START - RI - Wall Outline Smoothing
/*	The city-wall outline is traced by FUN_004cae40 (V1; FUN_004cb200 in V2), which
	FUN_004cb9b0 calls when the city has no wall override. It walks the border of a
	building-occupancy grid at 1/3 layout-cell resolution with 4-neighbour moves and emits
	a vertex at every direction change. Rounded cities therefore come out as staircases of
	1/3-cell steps, every stair corner gets a post (tower clusters), and a missing edge
	building makes the wall dip inward around the gap. The piece builder (FUN_00430ac0)
	handles edges at any angle, so the fix is to simplify the traced polygon before use.

	Site (V1 0x004CBA44 / V2 0x004CBE04; same bytes, same rel32 F7 F3 FF FF):
	  50               PUSH EAX                 ; &polyline (FUN_004cb9b0's local_50)
	  8B CD            MOV  ECX,EBP             ; wall builder
	  E8 <rel32>       CALL FUN_004cae40        ; __thiscall, callee pops its argument
	  8D 4C 24 40      LEA  ECX,[ESP+0x40]
	  51               PUSH ECX
	The rel32 is retargeted to wallTraceHook (__fastcall with a dummy EDX = same ABI),
	which calls the stock tracer and then simplifies its output in place.

	Polyline: MSVC7.1 std::vector of {float x, y} in world space (see FUN_004aa9d0 /
	FUN_00495890): +0x04 begin, +0x08 end, +0x0C capacity, +0x10 bool closed (the last
	point repeats the first). The buffer belongs to the EXE heap, so it is only shrunk.

	Simplification, lengths in layout cells. One cell = 3 trace steps, and the step is the
	shortest traced edge (every traced edge is a whole number of steps):
	  1. Outward pass: repeatedly drop the reflex vertex nearest the chord of its
	     neighbours while that distance is <= WALL_SMOOTH_TOLERANCE. Dropping a reflex
	     vertex only adds area, so the wall never moves inward onto buildings. This turns
	     staircases into diagonals and bridges notches up to the tolerance deep. A vertex
	     is kept if another vertex lies in the added triangle (the chord would cross).
	     Sharp concave corners (opening narrower than WALL_SMOOTH_MIN_INDENT_ANGLE degrees)
	     are bridged up to WALL_SMOOTH_MAX_INDENT_DEPTH deep instead, since real walls never
	     have such indents; the cap keeps genuine bays and river mouths unbridged.
	     Every outward bridge must also stay on dry land: its chord is sampled every
	     trace step and refused if a sample is under water or more than
	     WALL_SMOOTH_MAX_DIP below the lower endpoint (river beds are carved into the
	     heightmap), so the wall keeps following river banks and shores.
	     No removal may leave a neighbouring convex corner (an outward tip) sharper than
	     WALL_SMOOTH_MIN_CORNER_ANGLE degrees, and concave corners sharper than that are
	     bridged with no depth cap (see wallTryRemove: the EXE's miter offset turns sharp
	     corners into long spikes).
	  2. Straightening: drop vertices turning less than WALL_SMOOTH_MIN_ANGLE degrees
	     (reflex ones under rule 1; convex ones only within half a trace step of the
	     chord), so leftover stair corners lose their posts.
	  3. Short edges: an edge shorter than WALL_SMOOTH_MIN_EDGE loses an endpoint under
	     the same rules, so no lone squashed piece-and-post pair remains.
	WALL_SMOOTH_TOLERANCE <= 0 leaves the hook uninstalled (stock outline). */
namespace
{
struct WallPt
{
	float x, y;
};
struct WallPolyline
{
	DWORD uiAllocator;	// empty std::allocator, padded to 4 bytes
	WallPt* pBegin;
	WallPt* pEnd;
	WallPt* pCapacity;
	bool bClosed;
};
// VC7.1 rejects __thiscall typedefs; __fastcall with a dummy EDX has the same ABI.
typedef void (__fastcall *FN_WallTrace)(void* pBuilder, void* edxDummy, WallPolyline* pOut);

static FN_WallTrace g_pfnWallTrace = NULL;	// stock tracer, read from the CALL's rel32
static float g_fWallSmoothTolerance = 0.0f;	// layout cells
static float g_fWallSmoothMinAngle = 0.0f;	// degrees
static float g_fWallSmoothMinEdge = 0.0f;	// layout cells
static float g_fWallSmoothMinIndentAngle = 0.0f;	// degrees
static float g_fWallSmoothMaxIndentDepth = 0.0f;	// layout cells
static float g_fWallSmoothMaxDip = 0.0f;	// world units
static float g_fWallSmoothMinCornerAngle = 0.0f;	// degrees
// Per-build land-check counters, logged by wallTraceHook.
static int g_iWallRefusedWater = 0;
static int g_iWallRefusedDip = 0;
static float g_fWallDeepestDip = 0.0f;
static int g_iWallRefusedSharp = 0;
static int g_iWallLargeLeafMinSize = 0;	// layout cells
static int g_iWallLargeLeafMargin = 0;	// sub-cells
// Per-build stamp stats, logged by wallTraceHook.
static int g_iWallLeavesWidened = 0;
static int g_iWallLargestStampRows = 0;
static int g_iWallLargestStampCols = 0;
// Gates (see wallPlaceGates and wallBuildRecordsHook).
typedef void (__fastcall *FN_WallBuildRecords)(void* pPolyline, void* edxDummy, void* pHelper);
typedef int (__fastcall *FN_WallAddModel)(void* pHelper, void* edxDummy, std::string const* pPath,
	int iSize, bool bRandom);
static FN_WallBuildRecords g_pfnWallBuildRecords = NULL;	// FUN_00432150, NULL = gates off
static FN_WallAddModel g_pfnWallAddModel = NULL;	// FUN_00417b90
static std::string g_szWallGateArt;	// WALL_GATE_ART if it exists in the mod, else empty
static std::string g_szWallGateArtBuild;	// this build's gate model (per wall style, else WALL_GATE_ART)
static std::map<std::string, bool> g_aWallGateArtExists;	// mod file checks, cached
static float g_fWallGateWidth = 0.0f;	// layout cells
static float g_fWallCellWorld = 0.0f;	// = g_fWallCellSize (kept for the records hook)
/*	The unit every wall tolerance and gate size is expressed in: WALL_CELL_SIZE world units. The
	tracer's footprint grid has 3.75-unit sub-cells (a 1x1 leaf is 3 of them, 11.25), so the
	default 22.5 is six sub-cells. It used to be 3 x the outline's shortest edge, which is two or
	three sub-cells depending on whether the city has a one-leaf bump, i.e. 22.5 in some cities
	and 33.75 in others. */
static float g_fWallCellSize = 22.5f;
static std::vector<WallPt> g_aWallGates;	// this build's gate centres, consumed by the records hook
static std::vector<bool> g_abWallGateInline;	// parallel to g_aWallGates: an in-line gate (no gatehouse)
static CvCity const* g_pWallBuildCity = NULL;	// the city whose wall is being built (trace hook)
/*	MOD - RI - Gate Wonder: WALL_GATE_WONDER's model is drawn over one of its city's gates
	(wallGateWonderPlace). Per city, the gate as drawn: world position and outward facing. */
struct WallWonderGate
{
	float fX;
	float fY;
	float fFacing;	// radians, outward normal of the gate's wall edge
};
static std::map<std::pair<int, int>, WallWonderGate> g_mapWallWonderGates;	// (owner, city ID)
static std::vector<std::pair<int, int> > g_aWallWonderPending;	// cities to lay out again
static std::string g_szWallGateWonder;	// WALL_GATE_WONDER, resolved lazily
static std::string g_szWallGateWonderEmptyArt;	// WALL_GATE_WONDER_EMPTY_ART; empty = keep the gate
static int g_iWallGateWonder = -2;	// BuildingTypes; -2 = not resolved yet, -1 = off
static float g_fWallGateWonderRotation = 0.0f;	// WALL_GATE_WONDER_ROTATION, degrees
static CvCity const* g_pWallArtCity = NULL;	// the last CvCity::getBuildingArtInfo call
static int g_iWallArtBuilding = -1;
static WallPt g_kWallGateOrigin;	// this build's city plot point (the records hook's outline is relative to it)
static int g_iWallGateRoadSpans = 0;
static int g_iWallGateSkipped = 0;
static int g_iWallGateNoSymbol = 0;
static int g_iWallGateHouses = 0;
static int g_iWallGateInline = 0;
static int g_iWallGateGrazes = 0;
static float g_fWallGateOutset = 0.0f;	// layout cells, nearer gate tower to the old wall line
static float g_fWallGateMaxOutset = 0.0f;	// layout cells
static float g_fWallGateRiverClearance = 0.0f;	// world units
static float g_fWallGateMaxSkew = 0.0f;	// degrees
static float g_fWallGateOffsetComp = 0.0f;	// world units, = WALL_OFFSET_AMOUNT
/*	The wall layout node's rotation. The dispatcher draws the outline rotated by the wall's
	LSystem node (FUN_004377e0), and the layout may rotate that node per city, so the traced
	outline is in that node's frame, not world: outline -> world is R about the city plot
	point. g_pWallNode is captured by the WallNodePatch cave for the build in progress. */
static void* g_pWallNode = NULL;
static float g_afWallRot[4] = { 1.0f, 0.0f, 0.0f, 1.0f };	// m00 m01 m10 m11
static WallPt g_kWallRotCentre;

// Twice the signed area of a->b->c; > 0 = counter-clockwise turn at b.
static float wallCross(WallPt const& a, WallPt const& b, WallPt const& c)
{
	return (b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x);
}

static float wallDist(WallPt const& a, WallPt const& b)
{
	float const dx = b.x - a.x;
	float const dy = b.y - a.y;
	return (float)sqrt((double)(dx * dx + dy * dy));
}

// Distance from p to segment ab.
static float wallSegDist(WallPt const& p, WallPt const& a, WallPt const& b)
{
	float const dx = b.x - a.x;
	float const dy = b.y - a.y;
	float const fLenSq = dx * dx + dy * dy;
	float t = 0.0f;
	if (fLenSq > 0.0f)
		t = std::max(0.0f, std::min(1.0f, ((p.x - a.x) * dx + (p.y - a.y) * dy) / fLenSq));
	WallPt q;
	q.x = a.x + t * dx;
	q.y = a.y + t * dy;
	return wallDist(p, q);
}

// Direction change at b, in degrees (0 = straight on).
static float wallTurnDeg(WallPt const& a, WallPt const& b, WallPt const& c)
{
	double const fDot = (b.x - a.x) * (c.x - b.x) + (b.y - a.y) * (c.y - b.y);
	return (float)(atan2(fabs((double)wallCross(a, b, c)), fDot) * 57.29577951);
}

// Angle between the two edges meeting at b, in degrees (180 = straight on, 0 = reversal).
static float wallCornerDeg(WallPt const& a, WallPt const& b, WallPt const& c)
{
	return 180.0f - wallTurnDeg(a, b, c);
}

// True if no other ring vertex lies in the triangle (i-1, i, i+1), boundary included.
static bool wallChordClear(std::vector<WallPt> const& ring, int i)
{
	int const n = (int)ring.size();
	int const iPrev = (i + n - 1) % n;
	int const iNext = (i + 1) % n;
	WallPt const& a = ring[iPrev];
	WallPt const& b = ring[i];
	WallPt const& c = ring[iNext];
	float const fSign = (wallCross(a, b, c) >= 0.0f) ? 1.0f : -1.0f;
	for (int j = 0; j < n; j++)
	{
		if (j == i || j == iPrev || j == iNext)
			continue;
		WallPt const& p = ring[j];
		if (fSign * wallCross(a, b, p) >= 0.0f && fSign * wallCross(b, c, p) >= 0.0f &&
			fSign * wallCross(c, a, p) >= 0.0f)
		{
			return false;
		}
	}
	return true;
}

// Outline frame -> world (R about the city plot point).
static WallPt wallToWorld(WallPt const& p)
{
	float const dx = p.x - g_kWallRotCentre.x;
	float const dy = p.y - g_kWallRotCentre.y;
	WallPt q;
	q.x = g_kWallRotCentre.x + g_afWallRot[0] * dx + g_afWallRot[1] * dy;
	q.y = g_kWallRotCentre.y + g_afWallRot[2] * dx + g_afWallRot[3] * dy;
	return q;
}

// World -> outline frame (the transpose of R).
static WallPt wallToOutline(WallPt const& p)
{
	float const dx = p.x - g_kWallRotCentre.x;
	float const dy = p.y - g_kWallRotCentre.y;
	WallPt q;
	q.x = g_kWallRotCentre.x + g_afWallRot[0] * dx + g_afWallRot[2] * dy;
	q.y = g_kWallRotCentre.y + g_afWallRot[1] * dx + g_afWallRot[3] * dy;
	return q;
}

/*	Reads this build's wall node rotation (the 2D part of the LSystem node's matrix at
	+0x2C/+0x30/+0x38/+0x3C, as FUN_00436190 reads it) about kCentre; identity if the cave
	did not capture a node or it is unreadable. Consumes g_pWallNode. */
static void wallReadNodeRotation(WallPt const& kCentre)
{
	g_kWallRotCentre = kCentre;
	g_afWallRot[0] = 1.0f;
	g_afWallRot[1] = 0.0f;
	g_afWallRot[2] = 0.0f;
	g_afWallRot[3] = 1.0f;
	byte const* const pNode = static_cast<byte const*>(g_pWallNode);
	g_pWallNode = NULL;
	if (pNode == NULL || !isReadableMem(pNode + 0x2C, 0x14))
		return;
	float const m00 = *reinterpret_cast<float const*>(pNode + 0x2C);
	float const m01 = *reinterpret_cast<float const*>(pNode + 0x30);
	float const m10 = *reinterpret_cast<float const*>(pNode + 0x38);
	float const m11 = *reinterpret_cast<float const*>(pNode + 0x3C);
	float const fLen = (float)sqrt((double)(m00 * m00 + m10 * m10));
	if (!(fLen > 0.001f) || fLen > 1000.0f)
		return;
	g_afWallRot[0] = m00 / fLen;
	g_afWallRot[1] = m01 / fLen;
	g_afWallRot[2] = m10 / fLen;
	g_afWallRot[3] = m11 / fLen;
}

static float wallTerrainZ(WallPt const& p, bool bClampAboveWater)
{
	WallPt const w = wallToWorld(p);	// outline points are in the wall node's frame
	NiPoint3 pt(w.x, w.y, 0.0f);
	return gDLL->getEngineIFace()->GetHeightmapZ(pt, bClampAboveWater);
}

/*	True if a wall along a->c stays on dry land: sampled every fSampleStep, no sample may
	be under water or more than WALL_SMOOTH_MAX_DIP below the lower endpoint. */
static bool wallChordOnLand(WallPt const& a, WallPt const& c, float fSampleStep)
{
	float const fBase = std::min(wallTerrainZ(a, false), wallTerrainZ(c, false));
	int const nSamples = std::max(2, (int)(wallDist(a, c) / fSampleStep) + 1);
	for (int k = 1; k < nSamples; k++)
	{
		float const t = (float)k / nSamples;
		WallPt p;
		p.x = a.x + t * (c.x - a.x);
		p.y = a.y + t * (c.y - a.y);
		float const fRaw = wallTerrainZ(p, false);
		if (wallTerrainZ(p, true) > fRaw + 0.01f)
		{
			g_iWallRefusedWater++;
			return false;
		}
		float const fDip = fBase - fRaw;
		g_fWallDeepestDip = std::max(g_fWallDeepestDip, fDip);
		if (fDip > g_fWallSmoothMaxDip)
		{
			g_iWallRefusedDip++;
			return false;
		}
	}
	return true;
}

typedef std::vector<std::pair<WallPt, WallPt> > WallChordList;

static bool wallChordRefused(WallChordList const& aRefused, WallPt const& a, WallPt const& c)
{
	for (size_t k = 0; k < aRefused.size(); k++)
	{
		if (aRefused[k].first.x == a.x && aRefused[k].first.y == a.y &&
			aRefused[k].second.x == c.x && aRefused[k].second.y == c.y)
		{
			return true;
		}
	}
	return false;
}

/*	Removes vertex i unless that would sharpen a neighbouring convex corner below
	WALL_SMOOTH_MIN_CORNER_ANGLE, or it is reflex and its chord fails the land check; a
	refused chord is remembered. The corner rule exists because the EXE then offsets every
	vertex outward by WALL_OFFSET_AMOUNT / sin(corner / 2) (FUN_004aa030, a miter): a sharp
	outward tip is flung far out and drags its two edges into a long spike. Only convex
	neighbours are guarded: bridging a narrow notch passes through a transiently sharp
	concave corner, which the next removal clears (concave corners still sharp at the end
	are bridged by pass 1 with no depth cap). A neighbour already sharper than the limit
	does not block (the stock trace only has 90/270 degree corners).
	Convex removals stay within half a trace step of the chord, so they never reach water
	and skip the land check. */
static bool wallTryRemove(std::vector<WallPt>& ring, int i, float fOrient,
	WallChordList& aRefused, float fSampleStep)
{
	int const n = (int)ring.size();
	WallPt const& z = ring[(i + n - 2) % n];
	WallPt const a = ring[(i + n - 1) % n];
	WallPt const c = ring[(i + 1) % n];
	WallPt const& d = ring[(i + 2) % n];
	float const fPrevNew = wallCornerDeg(z, a, c);
	float const fNextNew = wallCornerDeg(a, c, d);
	if ((fPrevNew < g_fWallSmoothMinCornerAngle && fPrevNew < wallCornerDeg(z, a, ring[i]) &&
			fOrient * wallCross(z, a, c) > 0.0f) ||
		(fNextNew < g_fWallSmoothMinCornerAngle && fNextNew < wallCornerDeg(ring[i], c, d) &&
			fOrient * wallCross(a, c, d) > 0.0f))
	{
		g_iWallRefusedSharp++;
		aRefused.push_back(std::make_pair(a, c));
		return false;
	}
	if (fOrient * wallCross(a, ring[i], c) < 0.0f && !wallChordOnLand(a, c, fSampleStep))
	{
		aRefused.push_back(std::make_pair(a, c));
		return false;
	}
	ring.erase(ring.begin() + i);
	return true;
}

/*	Deviation caused by removing vertex i, or -1 if the outward-only rules forbid it.
	fOrient: +1 for a counter-clockwise ring, -1 for clockwise. */
static float wallRemovalCost(std::vector<WallPt> const& ring, int i, float fOrient,
	float fTol, float fConvexTol, WallChordList const& aRefused)
{
	int const n = (int)ring.size();
	WallPt const& a = ring[(i + n - 1) % n];
	WallPt const& b = ring[i];
	WallPt const& c = ring[(i + 1) % n];
	float const d = wallSegDist(b, a, c);
	// MOD - START - RI - Wall Outline Smoothing
	// wallTryRemove can refuse any vertex (sharp neighbour), not just a reflex one. A refused
	// vertex that stayed eligible was picked again forever, growing aRefused until the crash.
	if (wallChordRefused(aRefused, a, c))
		return -1.0f;
	// MOD - END - RI - Wall Outline Smoothing
	if (fOrient * wallCross(a, b, c) < 0.0f) // reflex: removal adds area
	{
		if (d > fTol || !wallChordClear(ring, i))
			return -1.0f;
	}
	else if (d > fConvexTol) // convex or straight: removal cuts area
		return -1.0f;
	return d;
}

static void wallSimplify(std::vector<WallPt>& ring, float fCell)
{
	float const fTol = g_fWallSmoothTolerance * fCell;
	float const fConvexTol = fCell / 6.0f; // half a trace step
	float const fMinEdge = g_fWallSmoothMinEdge * fCell;
	float const fIndentDepth = g_fWallSmoothMaxIndentDepth * fCell;
	float fArea = 0.0f;
	for (size_t i = 0; i < ring.size(); i++)
	{
		WallPt const& p = ring[i];
		WallPt const& q = ring[(i + 1) % ring.size()];
		fArea += p.x * q.y - q.x * p.y;
	}
	float const fOrient = (fArea >= 0.0f) ? 1.0f : -1.0f;
	float const fSampleStep = fCell / 3.0f; // one trace step
	WallChordList aRefused; // outward chords that failed the land check

	// 1. Outward pass: reflex vertices only, nearest chord first.
	while (ring.size() > 3)
	{
		int const n = (int)ring.size();
		int iBest = -1;
		float fBest = 1e30f;
		for (int i = 0; i < n; i++)
		{
			WallPt const& a = ring[(i + n - 1) % n];
			WallPt const& b = ring[i];
			WallPt const& c = ring[(i + 1) % n];
			if (fOrient * wallCross(a, b, c) >= 0.0f)
				continue;
			float const d = wallSegDist(b, a, c);
			// Bridge shallow concave corners, and sharp ones (acute indents) up to the depth cap.
			bool const bSharp = (180.0f - wallTurnDeg(a, b, c) < g_fWallSmoothMinIndentAngle);
			// Concave corners sharper than the minimum are bridged whatever their depth.
			if ((d <= fTol || (bSharp && d <= fIndentDepth) ||
				180.0f - wallTurnDeg(a, b, c) < g_fWallSmoothMinCornerAngle) && d < fBest &&
				wallChordClear(ring, i) && !wallChordRefused(aRefused, a, c))
			{
				iBest = i;
				fBest = d;
			}
		}
		if (iBest < 0)
			break;
		if (!wallTryRemove(ring, iBest, fOrient, aRefused, fSampleStep))
			continue; // chord refused (water / dip) and remembered; pick the next best
	}
	// 2. Straightening: gentlest turn first.
	while (ring.size() > 3)
	{
		int const n = (int)ring.size();
		int iBest = -1;
		float fBest = g_fWallSmoothMinAngle;
		for (int i = 0; i < n; i++)
		{
			float const fTurn = wallTurnDeg(ring[(i + n - 1) % n], ring[i], ring[(i + 1) % n]);
			if (fTurn < fBest && wallRemovalCost(ring, i, fOrient, fTol, fConvexTol, aRefused) >= 0.0f)
			{
				iBest = i;
				fBest = fTurn;
			}
		}
		if (iBest < 0)
			break;
		if (!wallTryRemove(ring, iBest, fOrient, aRefused, fSampleStep))
			continue; // chord refused (water / dip) and remembered; pick the next best
	}
	// 3. Short edges: cheapest removable endpoint first.
	while (ring.size() > 3)
	{
		int const n = (int)ring.size();
		int iBest = -1;
		float fBest = 1e30f;
		for (int i = 0; i < n; i++)
		{
			int const iNext = (i + 1) % n;
			if (wallDist(ring[i], ring[iNext]) >= fMinEdge)
				continue;
			int const aiEnds[2] = { i, iNext };
			for (int k = 0; k < 2; k++)
			{
				float const fCost = wallRemovalCost(ring, aiEnds[k], fOrient, fTol, fConvexTol, aRefused);
				if (fCost >= 0.0f && fCost < fBest)
				{
					iBest = aiEnds[k];
					fBest = fCost;
				}
			}
		}
		if (iBest < 0)
			break;
		if (!wallTryRemove(ring, iBest, fOrient, aRefused, fSampleStep))
			continue; // chord refused (water / dip) and remembered; pick the next best
	}
}

/*	Gates. A gate goes wherever the wall crosses a road as drawn. The DLL reads the piece the
	engine actually drew from each plot's route object (the selector FUN_006077b0, V1: plot
	x/y at +0x78/+0x7C, chosen candidate at +0x90; candidate: +4 std::string file name,
	+0x20 rotation 0..3 = 0/90/180/270 degrees clockwise, per FUN_00607410) and that piece's
	2D footprint from WallRouteFootprints.h (generated by Docs/tools/
	build_wall_route_footprints.py). Two vertices WALL_GATE_WIDTH apart go around each
	crossing; the posts on them flank the gate, and wallBuildRecordsHook forces the gate
	model onto the edge between them. */
// True if Assets/<szRel> exists in the mod (gate models must: the piece builder assumes every
// model loads). Cached per path.
static bool wallModArtExists(std::string const& szRel)
{
	std::map<std::string, bool>::const_iterator const it = g_aWallGateArtExists.find(szRel);
	if (it != g_aWallGateArtExists.end())
		return it->second;
	char const* const pszMod = gDLL->getModName(true);
	std::string sPath = (pszMod != NULL) ? pszMod : "";
	if (!sPath.empty() && sPath[sPath.size() - 1] != '\\' && sPath[sPath.size() - 1] != '/')
		sPath += '\\';
	sPath += "Assets\\";
	sPath += szRel;
	FILE* const f = fopen(sPath.c_str(), "rb");
	if (f != NULL)
		fclose(f);
	g_aWallGateArtExists[szRel] = (f != NULL);
	return f != NULL;
}

/*	The gate model for this wall: the wall builder keeps the style's szWallArtFile (from
	CIV4CityLSystem.xml, e.g. ".../wall%1_eu_med.nif") as a std::string at +0x28 (FUN_004cac30);
	the gate is the same name with "wall%1_" replaced by "gate01_" (".../gate01_eu_med.nif") if
	that file exists in the mod, else WALL_GATE_ART (empty = no gates). */
static std::string wallGateArtFor(void* pBuilder)
{
	byte const* const pStr = static_cast<byte const*>(pBuilder) + 0x28;
	if (isReadableMem(pStr, 0x1C))
	{
		std::string const& szWall = *reinterpret_cast<std::string const*>(pStr);
		std::string::size_type const iSlash = szWall.find_last_of("/\\");
		std::string::size_type const iName = (iSlash == std::string::npos) ? 0 : iSlash + 1;
		if (szWall.size() > iName + 7 && _strnicmp(szWall.c_str() + iName, "wall%1_", 7) == 0)
		{
			std::string const szGate = szWall.substr(0, iName) + "gate01_" + szWall.substr(iName + 7);
			if (wallModArtExists(szGate))
				return szGate;
		}
	}
	return g_szWallGateArt;
}

static WallRouteShape const* wallFindRouteShape(char const* szFile)
{
	char szKey[260];
	int i = 0;
	for (; szFile[i] != '\0' && i < 259; i++)
	{
		char ch = szFile[i];
		if (ch == '\\')
			ch = '/';
		else if (ch >= 'A' && ch <= 'Z')
			ch = (char)(ch - 'A' + 'a');
		szKey[i] = ch;
	}
	szKey[i] = '\0';
	for (int k = 0; k < (int)ARRAYSIZE(g_aWallRouteShapes); k++)
	{
		if (strcmp(g_aWallRouteShapes[k].szPath, szKey) == 0)
			return &g_aWallRouteShapes[k];
	}
	return NULL;
}

// The road piece the engine drew on pPlot and its rotation, or NULL if the plot has no
// usable route object; szWhy then says which check failed, and szFile holds the drawn file
// when that is known.
static WallRouteShape const* wallDrawnRoute(CvPlot const* pPlot, int& iRotation,
	char const*& szWhy, char const*& szFile)
{
	szFile = NULL;
	byte const* const pRoute = reinterpret_cast<byte const*>(pPlot->getRouteSymbol());
	if (pRoute == NULL)
	{
		szWhy = "no route symbol";
		return NULL;
	}
	if (!isReadableMem(pRoute, 0x94))
	{
		szWhy = "route symbol unreadable";
		return NULL;
	}
	if (*reinterpret_cast<int const*>(pRoute + 0x78) != pPlot->getX_INLINE() ||
		*reinterpret_cast<int const*>(pRoute + 0x7C) != pPlot->getY_INLINE())
	{
		szWhy = "route symbol's plot coordinates differ";
		return NULL;
	}
	byte const* const pCand = *reinterpret_cast<byte const* const*>(pRoute + 0x90);
	if (pCand == NULL || !isReadableMem(pCand, 0x24))
	{
		szWhy = "no piece chosen yet";
		return NULL;
	}
	iRotation = *reinterpret_cast<int const*>(pCand + 0x20);
	if (iRotation < 0 || iRotation > 3)
	{
		szWhy = "piece rotation out of range";
		return NULL;
	}
	char const* const szDrawn = (*reinterpret_cast<DWORD const*>(pCand + 0x1C) < 0x10)
		? reinterpret_cast<char const*>(pCand + 8)
		: *reinterpret_cast<char const* const*>(pCand + 8);
	if (szDrawn == NULL || !isReadableMem(szDrawn, 1))
	{
		szWhy = "piece file name unreadable";
		return NULL;
	}
	szFile = szDrawn;
	szWhy = "piece not in WallRouteFootprints.h";
	return wallFindRouteShape(szDrawn);
}

/*	Finds where the wall crosses the drawn roads of the city plot and its 8 neighbours and
	builds a gate at each crossing:
	  - A crossing is where a road's centre line (WallRouteFootprints.h, from the mesh
	    topology) crosses a wall edge, and the road's direction there is that segment's. A road
	    that only touches the wall has a centre line that never crosses it, so it gets no gate.
	  - In-line first: if the road meets the wall within WALL_GATE_MAX_SKEW degrees of square
	    and the gate fits on the edge centred on the crossing (shifted at most a quarter gate
	    width), its two towers go on the existing edge.
	  - Otherwise a gatehouse (barbican): the gate is set square to the road and pushed out
	    along it until its nearer tower stands WALL_GATE_OUTSET cells out from the old wall
	    line, and side walls run from the towers back to the wall: A -> G0 -> G1 -> B. One whose
	    corners would be sharper than WALL_SMOOTH_MIN_CORNER_ANGLE (see the miter note at
	    wallTryRemove), or that needs more than WALL_GATE_MAX_OUTSET cells, falls back to an
	    in-line gate shifted at most half a gate width, else is skipped.
	  - A road crossing near a wall corner can register on both edges there; of candidates
	    within 0.6 cell of each other only the squarer one is kept.
	Overlapping gates are joined into one structure where that is safe, else dropped; the EXE
	buffer is grown by the trace hook if the result needs more room. */
struct WallGateCand
{
	float fCutStart;	// arc range of the old wall the gate structure replaces
	float fCutEnd;
	std::vector<WallPt> aSeq;	// vertices inserted there
	std::vector<WallPt> aTowers;	// the gates' towers in order (two per gate)
	std::vector<WallPt> aCentres;	// gate edge midpoints, for the records hook
	WallPt kA;	// where the structure leaves the old wall, if it has side walls
	WallPt kB;	// where it rejoins it
	bool bHasA;
	bool bHasB;
	int iHouses;
	int iInline;
	WallPt kCross;	// the road crossing it serves (first one, if merged)
	float fSquare;	// cos of that crossing's skew
};

static WallPt wallRingPoint(std::vector<WallPt> const& ring, std::vector<float> const& aArc,
	float fPerim, float s);

// The structure's vertices: [A], the towers, [B].
static void wallGateBuildSeq(WallGateCand& kCand)
{
	kCand.aSeq.clear();
	if (kCand.bHasA)
		kCand.aSeq.push_back(kCand.kA);
	kCand.aSeq.insert(kCand.aSeq.end(), kCand.aTowers.begin(), kCand.aTowers.end());
	if (kCand.bHasB)
		kCand.aSeq.push_back(kCand.kB);
}

// True if p is inside the closed ring (even-odd rule).
static bool wallInsideRing(std::vector<WallPt> const& ring, WallPt const& p)
{
	bool bIn = false;
	int const n = (int)ring.size();
	for (int i = 0, j = n - 1; i < n; j = i++)
	{
		WallPt const& a = ring[i];
		WallPt const& b = ring[j];
		if ((a.y > p.y) != (b.y > p.y) && p.x < a.x + (p.y - a.y) * (b.x - a.x) / (b.y - a.y))
			bIn = !bIn;
	}
	return bIn;
}

/*	First point where the ray p + t * dir (dir a unit vector, 0 < t <= fMaxT) meets the ring, its
	arc position and the edge it lies on; aArc has n + 1 entries. */
static bool wallRayToRing(std::vector<WallPt> const& ring, std::vector<float> const& aArc,
	WallPt const& p, WallPt const& dir, float fMaxT, float& fArc, WallPt& kHit, int& iEdge)
{
	int const n = (int)ring.size();
	float fBest = fMaxT;
	bool bHit = false;
	for (int i = 0; i < n; i++)
	{
		WallPt const& a = ring[i];
		WallPt const& b = ring[(i + 1) % n];
		float const ex = b.x - a.x;
		float const ey = b.y - a.y;
		float const fDen = dir.x * ey - dir.y * ex;
		if (fabs(fDen) < 1e-6f)
			continue;
		float const gx = a.x - p.x;
		float const gy = a.y - p.y;
		float const t = (gx * ey - gy * ex) / fDen;	// along the ray
		float const u = (gx * dir.y - gy * dir.x) / fDen;	// along the edge
		if (t <= 1e-3f || t >= fBest || u < 0.0f || u > 1.0f)
			continue;
		fBest = t;
		bHit = true;
		iEdge = i;
		fArc = aArc[i] + u * (aArc[i + 1] - aArc[i]);
		kHit.x = a.x + u * ex;
		kHit.y = a.y + u * ey;
	}
	return bHit;
}

/*	Nearest point of the ring to p, its arc position and edge; returns the distance. */
static float wallNearestOnRing(std::vector<WallPt> const& ring, std::vector<float> const& aArc,
	WallPt const& p, float& fArc, WallPt& kHit, int& iEdge)
{
	int const n = (int)ring.size();
	float fBest = FLT_MAX;
	for (int i = 0; i < n; i++)
	{
		WallPt const& a = ring[i];
		WallPt const& b = ring[(i + 1) % n];
		float const ex = b.x - a.x;
		float const ey = b.y - a.y;
		float const fLen2 = ex * ex + ey * ey;
		float u = (fLen2 > 1e-8f) ? ((p.x - a.x) * ex + (p.y - a.y) * ey) / fLen2 : 0.0f;
		u = std::max(0.0f, std::min(1.0f, u));
		WallPt q;
		q.x = a.x + u * ex;
		q.y = a.y + u * ey;
		float const d = wallDist(p, q);
		if (d < fBest)
		{
			fBest = d;
			kHit = q;
			iEdge = i;
			fArc = aArc[i] + u * (aArc[i + 1] - aArc[i]);
		}
	}
	return fBest;
}

/*	True if p (outline frame) is within WALL_GATE_RIVER_CLEARANCE of a plot edge carrying a river.
	River water sits above sea level, so the heightmap water test does not see it. A plot's
	isNOfRiver() is a river on its south edge, isWOfRiver() one on its east edge (CvPlot::
	isRiverCrossing). */
static bool wallNearRiver(WallPt const& p)
{
	WallPt const w = wallToWorld(p);
	CvMap& kMap = GC.getMapINLINE();
	int const iX = kMap.pointXToPlotX(w.x);
	int const iY = kMap.pointYToPlotY(w.y);
	CvPlot const* const pPlot = kMap.plotINLINE(iX, iY);
	if (pPlot == NULL)
		return false;
	float const fHalf = 0.5f * GC.getPLOT_SIZE();
	float const fClear = g_fWallGateRiverClearance;
	float const dx = w.x - pPlot->getPointX();
	float const dy = w.y - pPlot->getPointY();
	if (pPlot->isNOfRiver() && dy < -fHalf + fClear)
		return true;
	if (pPlot->isWOfRiver() && dx > fHalf - fClear)
		return true;
	CvPlot const* const pNorth = plotDirection(iX, iY, DIRECTION_NORTH);
	if (pNorth != NULL && pNorth->isNOfRiver() && dy > fHalf - fClear)
		return true;
	CvPlot const* const pWest = plotDirection(iX, iY, DIRECTION_WEST);
	if (pWest != NULL && pWest->isWOfRiver() && dx < -fHalf + fClear)
		return true;
	return false;
}

/*	True if a gate structure stays on dry land: every tower and the walls between them pass
	wallChordOnLand (no water, no dip deeper than WALL_SMOOTH_MAX_DIP) and keep
	WALL_GATE_RIVER_CLEARANCE from rivers (sampled every quarter cell). */
static bool wallGateOnLand(std::vector<WallPt> const& aSeq, float fCell)
{
	for (size_t j = 0; j < aSeq.size(); j++)
	{
		WallPt const& p = aSeq[j];
		if (wallTerrainZ(p, true) > wallTerrainZ(p, false) + 0.01f || wallNearRiver(p))
			return false;
		if (j == 0)
			continue;
		WallPt const& q = aSeq[j - 1];
		if (!wallChordOnLand(q, p, 0.25f * fCell))
			return false;
		int const nSamples = std::max(1, (int)(wallDist(q, p) / (0.25f * fCell)));
		for (int k = 1; k < nSamples; k++)
		{
			float const t = (float)k / nSamples;
			WallPt r;
			r.x = q.x + t * (p.x - q.x);
			r.y = q.y + t * (p.y - q.y);
			if (wallNearRiver(r))
				return false;
		}
	}
	return true;
}

/*	Corners of a gate structure (with the old wall just before and after it) all at least
	WALL_SMOOTH_MIN_CORNER_ANGLE (the miter note at wallTryRemove); returns the sharpest. */
static float wallGateSharpest(std::vector<WallPt> const& ring, std::vector<float> const& aArc,
	float fPerim, float fCell, WallGateCand const& kCand)
{
	std::vector<WallPt> aCheck;
	aCheck.push_back(wallRingPoint(ring, aArc, fPerim, kCand.fCutStart - 0.5f * fCell));
	aCheck.insert(aCheck.end(), kCand.aSeq.begin(), kCand.aSeq.end());
	aCheck.push_back(wallRingPoint(ring, aArc, fPerim, kCand.fCutEnd + 0.5f * fCell));
	float fSharpest = 180.0f;
	for (size_t j = 1; j + 1 < aCheck.size(); j++)
		fSharpest = std::min(fSharpest, wallCornerDeg(aCheck[j - 1], aCheck[j], aCheck[j + 1]));
	return fSharpest;
}

static bool wallGateCandLess(WallGateCand const& a, WallGateCand const& b)
{
	return a.fCutStart < b.fCutStart;
}

struct WallRoadCross
{
	float fAlong;	// crossing projected onto the (pre-offset) wall edge, distance along it
	size_t iSeg;	// the centre-line segment that crosses (index into aLines / 2)
	WallPt kAt;	// where the centre line crosses the wall as drawn (offset outline)
	WallPt kDir;	// the road's direction there, pointing out of the city
};

/*	True if a road passes through the crossing at kAt: some road centre-line point within 1.5
	cells of it lies at least 0.6 cell outside the wall as drawn (aOff), or with bInward that far
	inside it. A road that only touches the wall, crosses it and turns back along it, or clips a
	corner of the walled area from outside stays within about half a cell of it on one side.
	(Not a walk along the road: the centre lines stop up to 10 units short of plot edges and some
	pieces have loose ends, so following them would lose real roads.) */
static bool wallRoadPasses(std::vector<WallPt> const& aLines, std::vector<WallPt> const& aOff,
	WallPt const& kAt, float fCell, bool bInward)
{
	int const n = (int)aOff.size();
	for (size_t L = 0; L + 1 < aLines.size(); L += 2)
	{
		WallPt const& c0 = aLines[L];
		WallPt const& c1 = aLines[L + 1];
		int const nSamples = std::max(1, (int)(wallDist(c0, c1) / (0.25f * fCell)));
		for (int k = 0; k <= nSamples; k++)
		{
			float const t = (float)k / nSamples;
			WallPt p;
			p.x = c0.x + t * (c1.x - c0.x);
			p.y = c0.y + t * (c1.y - c0.y);
			if (wallDist(p, kAt) > 1.5f * fCell || wallInsideRing(aOff, p) != bInward)
				continue;
			float fNear = FLT_MAX;
			for (int i = 0; i < n && fNear >= 0.6f * fCell; i++)
				fNear = std::min(fNear, wallSegDist(p, aOff[i], aOff[(i + 1) % n]));
			if (fNear >= 0.6f * fCell)
				return true;
		}
	}
	return false;
}

static bool wallRoadCrossLess(WallRoadCross const& a, WallRoadCross const& b)
{
	return a.fAlong < b.fAlong;
}

// Point on the closed ring at arc length s (wrapped); aArc has n + 1 entries, the last = fPerim.
static WallPt wallRingPoint(std::vector<WallPt> const& ring, std::vector<float> const& aArc,
	float fPerim, float s)
{
	int const n = (int)ring.size();
	while (s < 0.0f)
		s += fPerim;
	while (s >= fPerim)
		s -= fPerim;
	int i = (int)(std::upper_bound(aArc.begin(), aArc.begin() + n, s) - aArc.begin()) - 1;
	i = std::max(0, std::min(n - 1, i));
	WallPt const& a = ring[i];
	WallPt const& b = ring[(i + 1) % n];
	float const fLen = aArc[i + 1] - aArc[i];
	float const t = (fLen > 0.0f) ? (s - aArc[i]) / fLen : 0.0f;
	WallPt p;
	p.x = a.x + t * (b.x - a.x);
	p.y = a.y + t * (b.y - a.y);
	return p;
}

// True if segment p -> q properly crosses a ring edge; touching one at an end does not count.
static bool wallSegCrossesRing(std::vector<WallPt> const& ring, WallPt const& p, WallPt const& q)
{
	float const fEps = 0.05f;	// twice an area: an end lying on the edge's line is not a crossing
	int const n = (int)ring.size();
	for (int i = 0; i < n; i++)
	{
		WallPt const& a = ring[i];
		WallPt const& b = ring[(i + 1) % n];
		float const d1 = wallCross(p, q, a);
		float const d2 = wallCross(p, q, b);
		float const d3 = wallCross(a, b, p);
		float const d4 = wallCross(a, b, q);
		if (fabs(d1) < fEps || fabs(d2) < fEps || fabs(d3) < fEps || fabs(d4) < fEps)
			continue;
		if (d1 * d2 < 0.0f && d3 * d4 < 0.0f)
			return true;
	}
	return false;
}

/*	A gatehouse foot that lands just past a corner of the old wall leaves a short stub of wall
	between the corner and the foot. The EXE's outward offset (WALL_OFFSET_AMOUNT, mitred) then
	turns that stub round, and the corner's tower ends up inside the gatehouse (measured at
	Hanseong: a 2.7-unit stub). So a foot within half a cell of a corner moves onto it: the foot
	before the gate (bBackward) only back along the wall, the one after it only forward, so the
	two can never land on the same corner. */
static void wallSnapFoot(std::vector<WallPt> const& ring, std::vector<float> const& aArc,
	float fPerim, float fCell, bool bBackward, float& fArc, WallPt& kFoot)
{
	int const n = (int)ring.size();
	float fBest = 0.5f * fCell;
	float fMove = 0.0f;
	int iBest = -1;
	for (int j = 0; j < n; j++)
	{
		float d = aArc[j] - fArc;	// the corner's arc position relative to the foot
		while (d > 0.5f * fPerim)
			d -= fPerim;
		while (d < -0.5f * fPerim)
			d += fPerim;
		float const fDist = bBackward ? -d : d;
		if (fDist >= 0.0f && fDist <= fBest)
		{
			fBest = fDist;
			fMove = d;
			iBest = j;
		}
	}
	if (iBest >= 0)
	{
		kFoot = ring[iBest];
		fArc += fMove;
	}
}

/*	True if the EXE's outward offset would fold a gate structure: the structure and the old
	wall's two corners on either side of it are offset as the EXE does it (the mitre formula of
	wallPlaceGates' aOff), and every wall from the corner before the structure to the corner
	after it must keep its direction. A wall that only comes out short is sound (Hanseong's
	north corner gatehouse has one of about 5 units); the fold that puts a tower inside a
	gatehouse is a wall that comes out reversed. */
static bool wallGateFolds(std::vector<WallPt> const& ring, std::vector<float> const& aArc,
	float fPerim, float fOrient, float fCell, WallGateCand const& kCand)
{
	int const n = (int)ring.size();
	if (kCand.aSeq.empty() || n < 4)
		return true;
	float s0 = kCand.fCutStart;
	while (s0 < 0.0f)
		s0 += fPerim;
	while (s0 >= fPerim)
		s0 -= fPerim;
	float s1 = kCand.fCutEnd;
	while (s1 < 0.0f)
		s1 += fPerim;
	while (s1 >= fPerim)
		s1 -= fPerim;
	int iPrev = (int)(std::upper_bound(aArc.begin(), aArc.begin() + n, s0) - aArc.begin()) - 1;
	iPrev = std::max(0, std::min(n - 1, iPrev));
	if (wallDist(ring[iPrev], kCand.aSeq.front()) < 0.05f)
		iPrev = (iPrev + n - 1) % n;	// the foot sits on that corner
	int iNext = (int)(std::upper_bound(aArc.begin(), aArc.begin() + n, s1) - aArc.begin()) % n;
	if (wallDist(ring[iNext], kCand.aSeq.back()) < 0.05f)
		iNext = (iNext + 1) % n;
	std::vector<WallPt> aPts;
	aPts.push_back(ring[(iPrev + n - 1) % n]);
	aPts.push_back(ring[iPrev]);
	aPts.insert(aPts.end(), kCand.aSeq.begin(), kCand.aSeq.end());
	aPts.push_back(ring[iNext]);
	aPts.push_back(ring[(iNext + 1) % n]);
	int const m = (int)aPts.size();
	std::vector<WallPt> aMoved(m);
	for (int j = 1; j + 1 < m; j++)
	{
		WallPt const& kPrev = aPts[j - 1];
		WallPt const& kCur = aPts[j];
		WallPt const& kNext = aPts[j + 1];
		float const fL1 = wallDist(kPrev, kCur);
		float const fL2 = wallDist(kCur, kNext);
		if (fL1 < 1e-3f || fL2 < 1e-3f)
			return true;
		float const n1x = fOrient * (kCur.y - kPrev.y) / fL1;
		float const n1y = -fOrient * (kCur.x - kPrev.x) / fL1;
		float const n2x = fOrient * (kNext.y - kCur.y) / fL2;
		float const n2y = -fOrient * (kNext.x - kCur.x) / fL2;
		float const fDen = std::max(0.1f, 1.0f + n1x * n2x + n1y * n2y);
		aMoved[j].x = kCur.x + g_fWallGateOffsetComp * (n1x + n2x) / fDen;
		aMoved[j].y = kCur.y + g_fWallGateOffsetComp * (n1y + n2y) / fDen;
	}
	for (int j = 1; j + 2 < m; j++)
	{
		float const fLen = wallDist(aPts[j], aPts[j + 1]);
		float const fAlong = ((aMoved[j + 1].x - aMoved[j].x) * (aPts[j + 1].x - aPts[j].x) +
			(aMoved[j + 1].y - aMoved[j].y) * (aPts[j + 1].y - aPts[j].y)) / fLen;
		if (fAlong <= 0.0f)
			return true;
	}
	return false;
}

/*	True if the road through a wall crossing joins the city's streets: starting from the
	crossing's own centre-line segments (aStart) and following the road only through points
	inside the wall as drawn, some point at least 0.6 cell inside is reached. A road that clips a
	corner of the walled area and leaves again never gets that deep, however close the city's
	own streets pass. Segments join where their ends meet (within 3 units), and loose ends
	(pieces stop up to 10 units short of plot edges) join other loose ends within 25.
	afDepth: each centre-line point's distance inside the drawn wall (negative outside). */
static bool wallRoadJoinsCity(std::vector<WallPt> const& aLines, std::vector<float> const& afDepth,
	std::vector<bool> const& abLoose, std::vector<size_t> const& aStart, float fCell)
{
	size_t const nSegs = aLines.size() / 2;
	std::vector<bool> abSeen(nSegs, false);
	std::vector<size_t> aStack;
	for (size_t k = 0; k < aStart.size(); k++)
	{
		if (!abSeen[aStart[k]])
		{
			abSeen[aStart[k]] = true;
			aStack.push_back(aStart[k]);
		}
	}
	while (!aStack.empty())
	{
		size_t const iSeg = aStack.back();
		aStack.pop_back();
		for (size_t e = 2 * iSeg; e < 2 * iSeg + 2; e++)
		{
			if (afDepth[e] >= 0.6f * fCell)
				return true;
			if (afDepth[e] < 0.0f)
				continue;	// the road is followed inside the wall only
			for (size_t t = 0; t < nSegs; t++)
			{
				if (abSeen[t])
					continue;
				for (size_t f = 2 * t; f < 2 * t + 2; f++)
				{
					if (afDepth[f] < 0.0f)
						continue;
					float const d = wallDist(aLines[e], aLines[f]);
					if (d <= 3.0f || (abLoose[e] && abLoose[f] && d <= 25.0f))
					{
						abSeen[t] = true;
						aStack.push_back(t);
						break;
					}
				}
			}
		}
	}
	return false;
}

/*	Corner gatehouse. City blocks are diamonds (the layout grid lies at 45 degrees to the map),
	so a road leaving N/E/S/W meets the wall at a corner, where neither an in-line gate nor a
	barbican works: the first has no straight wall to sit on, the second measures its skew
	against one of the two walls only. Here the corner is flattened outward instead: the gate
	stands square to the road, as close in as keeps both towers and the gate itself outside the
	old wall, and each tower is joined straight to the wall one cell (else 1.5) back from the
	crossing: A -> G0 -> G1 -> B. Nothing moves inward, so no building is cut. Applies when a
	convex corner lies within half a gate plus a quarter cell of the crossing (fArcCross);
	kBase is the road's point on the old wall, kD its outward direction. Fills kCand and returns
	true if every corner is at least WALL_SMOOTH_MIN_CORNER_ANGLE and the structure is on dry
	land clear of rivers; fSharpest gets the sharpest corner, or why not: -2 water or river,
	-3 the wall offset would fold it, -4 no room outside the wall within WALL_GATE_MAX_OUTSET,
	-5 the towers cannot be joined to the wall, -10 no corner near the crossing. */
static bool wallCornerGate(std::vector<WallPt> const& ring, std::vector<float> const& aArc,
	float fPerim, float fOrient, float fCell, float fHalf, float fArcCross, WallPt const& kBase,
	WallPt const& kD, WallGateCand& kCand, float& fSharpest)
{
	int const n = (int)ring.size();
	bool bCorner = false;
	for (int j = 0; j < n && !bCorner; j++)
	{
		float d = aArc[j] - fArcCross;
		while (d > 0.5f * fPerim)
			d -= fPerim;
		while (d < -0.5f * fPerim)
			d += fPerim;
		if (fabs(d) > fHalf + 0.25f * fCell)
			continue;
		WallPt const& kPrev = ring[(j + n - 1) % n];
		WallPt const& kNext = ring[(j + 1) % n];
		if (fOrient * wallCross(kPrev, ring[j], kNext) > 0.0f && wallTurnDeg(kPrev, ring[j], kNext) >= 20.0f)
			bCorner = true;
	}
	if (!bCorner)
	{
		fSharpest = -10.0f;
		return false;
	}
	WallPt const kBefore = wallRingPoint(ring, aArc, fPerim, fArcCross - 0.5f * fCell);
	WallPt const kAfter = wallRingPoint(ring, aArc, fPerim, fArcCross + 0.5f * fCell);
	WallPt kU;	// along the gate, in the ring's direction
	kU.x = kD.y;
	kU.y = -kD.x;
	if (kU.x * (kAfter.x - kBefore.x) + kU.y * (kAfter.y - kBefore.y) < 0.0f)
	{
		kU.x = -kU.x;
		kU.y = -kU.y;
	}
	// The smallest outset that keeps the gate outside the old wall.
	WallPt kC;
	WallPt kG0;
	WallPt kG1;
	bool bClear = false;
	for (float fOut = 0.05f * fCell; fOut <= g_fWallGateMaxOutset * fCell && !bClear; fOut += 0.1f * fCell)
	{
		kC.x = kBase.x + kD.x * fOut;
		kC.y = kBase.y + kD.y * fOut;
		kG0.x = kC.x - kU.x * fHalf;
		kG0.y = kC.y - kU.y * fHalf;
		kG1.x = kC.x + kU.x * fHalf;
		kG1.y = kC.y + kU.y * fHalf;
		bClear = !wallInsideRing(ring, kG0) && !wallInsideRing(ring, kG1) && !wallInsideRing(ring, kC) &&
			!wallSegCrossesRing(ring, kG0, kG1);
	}
	if (!bClear)
	{
		fSharpest = -4.0f;
		return false;
	}
	// Feet on the old wall, one cell back from the crossing on either side (else 1.5).
	WallPt kA;
	WallPt kB;
	float fArcA = 0.0f;
	float fArcB = 0.0f;
	float fFoot = 0.0f;
	bool bFeet = false;
	for (int iTry = 0; iTry < 2 && !bFeet; iTry++)
	{
		fFoot = (1.0f + 0.5f * iTry) * fCell;
		if (4.0f * fFoot >= fPerim)
			break;
		fArcA = fArcCross - fFoot;
		fArcB = fArcCross + fFoot;
		kA = wallRingPoint(ring, aArc, fPerim, fArcA);
		kB = wallRingPoint(ring, aArc, fPerim, fArcB);
		wallSnapFoot(ring, aArc, fPerim, fCell, true, fArcA, kA);
		wallSnapFoot(ring, aArc, fPerim, fCell, false, fArcB, kB);
		WallPt kMidA;
		kMidA.x = 0.5f * (kA.x + kG0.x);
		kMidA.y = 0.5f * (kA.y + kG0.y);
		WallPt kMidB;
		kMidB.x = 0.5f * (kB.x + kG1.x);
		kMidB.y = 0.5f * (kB.y + kG1.y);
		bFeet = !wallSegCrossesRing(ring, kA, kG0) && !wallSegCrossesRing(ring, kG1, kB) &&
			!wallInsideRing(ring, kMidA) && !wallInsideRing(ring, kMidB);
	}
	if (!bFeet)
	{
		fSharpest = -5.0f;
		return false;
	}
	/*	Pre-shrink each half of the gate edge by what the EXE's outward offset will add to it
		(offset * tan(turn / 2) at a convex end, less at a concave one; see the barbican). */
	float afHalf[2] = { fHalf, fHalf };
	for (int iEnd = 0; iEnd < 2; iEnd++)
	{
		WallPt const& kG = (iEnd == 0) ? kG0 : kG1;
		WallPt const& kPrev = (iEnd == 0) ? kA : kG0;
		WallPt const& kNext = (iEnd == 0) ? kG1 : kB;
		float const fTurn = std::min(150.0f, wallTurnDeg(kPrev, kG, kNext));
		float const fConvex = (fOrient * wallCross(kPrev, kG, kNext) > 0.0f) ? 1.0f : -1.0f;
		float const fGrow = fConvex * g_fWallGateOffsetComp * (float)tan((double)fTurn * 0.5 * 0.01745329252);
		afHalf[iEnd] = std::max(0.1f * fHalf, std::min(2.0f * fHalf, fHalf - fGrow));
	}
	kG0.x = kC.x - kU.x * afHalf[0];
	kG0.y = kC.y - kU.y * afHalf[0];
	kG1.x = kC.x + kU.x * afHalf[1];
	kG1.y = kC.y + kU.y * afHalf[1];
	kCand.fCutStart = fArcA;
	kCand.fCutEnd = fArcB;
	while (kCand.fCutStart < 0.0f)
	{
		kCand.fCutStart += fPerim;
		kCand.fCutEnd += fPerim;
	}
	while (kCand.fCutStart >= fPerim)
	{
		kCand.fCutStart -= fPerim;
		kCand.fCutEnd -= fPerim;
	}
	kCand.kA = kA;
	kCand.kB = kB;
	kCand.bHasA = true;
	kCand.bHasB = true;
	kCand.aTowers.clear();
	kCand.aTowers.push_back(kG0);
	kCand.aTowers.push_back(kG1);
	kCand.aCentres.clear();
	kCand.aCentres.push_back(kC);
	kCand.iHouses = 1;
	wallGateBuildSeq(kCand);
	fSharpest = wallGateSharpest(ring, aArc, fPerim, fCell, kCand);
	if (fSharpest >= g_fWallSmoothMinCornerAngle && !wallGateOnLand(kCand.aSeq, fCell))
		fSharpest = -2.0f;
	if (fSharpest >= g_fWallSmoothMinCornerAngle && wallGateFolds(ring, aArc, fPerim, fOrient, fCell, kCand))
		fSharpest = -3.0f;
	if (fSharpest >= g_fWallSmoothMinCornerAngle)
		return true;
	kCand.aTowers.clear();
	kCand.aCentres.clear();
	kCand.aSeq.clear();
	kCand.bHasA = false;
	kCand.bHasB = false;
	kCand.iHouses = 0;
	return false;
}

static void wallPlaceGates(std::vector<WallPt>& ring, CvCity const* pCity, float fCell)
{
	int const n = (int)ring.size();
	std::vector<WallPt> aLines;	// every road centre-line segment, outline frame, 2 points each
	float const fPlot = GC.getPLOT_SIZE();
	CvPlot const* const pCityPlot = pCity->plot();
	g_kWallGateOrigin.x = pCityPlot->getPointX();
	g_kWallGateOrigin.y = pCityPlot->getPointY();
	for (int iDir = -1; iDir < NUM_DIRECTION_TYPES; iDir++)
	{
		CvPlot const* const pPlot = (iDir < 0) ? pCityPlot : plotDirection(
			pCityPlot->getX_INLINE(), pCityPlot->getY_INLINE(), (DirectionTypes)iDir);
		if (pPlot == NULL || !pPlot->isRoute())
			continue;
		float const fPx = pPlot->getPointX();
		float const fPy = pPlot->getPointY();
		if (fabs(fPx - pCityPlot->getPointX()) > 2.0f * fPlot ||
			fabs(fPy - pCityPlot->getPointY()) > 2.0f * fPlot)
		{
			continue;	// across the map seam
		}
		int iRot = 0;
		char const* szWhy = "";
		char const* szDrawn = NULL;
		WallRouteShape const* const pShape = wallDrawnRoute(pPlot, iRot, szWhy, szDrawn);
		if (pShape == NULL)
		{
			g_iWallGateNoSymbol++;
			if (iDir >= 0)
			{
				/*	The road is there but its drawn piece can't be read (e.g. its art is built after
					the wall): stand in a straight centre line from where it meets the city plot (the
					shared edge's midpoint, or the shared corner) to its plot point. Every route piece
					meets its neighbours at those points. */
				WallPt kEdge;
				kEdge.x = 0.5f * (fPx + pCityPlot->getPointX());
				kEdge.y = 0.5f * (fPy + pCityPlot->getPointY());
				WallPt kFar;
				kFar.x = fPx;
				kFar.y = fPy;
				aLines.push_back(wallToOutline(kEdge));
				aLines.push_back(wallToOutline(kFar));
			}
			continue;
		}
		for (int k = 0; k < pShape->iNumLines; k++)
		{
			float const* const f = &g_afWallRouteLines[pShape->iFirst + 4 * k];
			for (int v = 0; v < 2; v++)
			{
				float const x = f[2 * v];
				float const y = f[2 * v + 1];
				float fRx = x;
				float fRy = y;
				switch (iRot)	// clockwise quarter turns, +Y = north
				{
				case 1: fRx = y; fRy = -x; break;
				case 2: fRx = -x; fRy = -y; break;
				case 3: fRx = -y; fRy = x; break;
				}
				WallPt kWorld;
				kWorld.x = fPx + fRx;
				kWorld.y = fPy + fRy;
				aLines.push_back(wallToOutline(kWorld));	// the outline is in the wall node's frame
			}
		}
	}

	std::vector<float> aArc(n + 1, 0.0f);
	float fArea = 0.0f;
	for (int i = 0; i < n; i++)
	{
		aArc[i + 1] = aArc[i] + wallDist(ring[i], ring[(i + 1) % n]);
		fArea += ring[i].x * ring[(i + 1) % n].y - ring[(i + 1) % n].x * ring[i].y;
	}
	float const fPerim = aArc[n];
	float const fOrient = (fArea >= 0.0f) ? 1.0f : -1.0f;	// +1 = counter-clockwise
	/*	The wall as drawn: after this hook the EXE offsets the outline outward by
		WALL_OFFSET_AMOUNT (mirrored as WALL_GATE_OFFSET_COMP) with miters (FUN_004aa030), so
		roads are tested against that, not against the outline edited here. A road that pokes past
		this outline but not past the drawn wall must not get a gate. Vertex i moves by
		offset * (n1 + n2) / (1 + n1.n2), n1/n2 being its edges' outward normals. */
	std::vector<WallPt> aOff(n);
	for (int i = 0; i < n; i++)
	{
		WallPt const& kPrev = ring[(i + n - 1) % n];
		WallPt const& kCur = ring[i];
		WallPt const& kNext = ring[(i + 1) % n];
		float const fL1 = wallDist(kPrev, kCur);
		float const fL2 = wallDist(kCur, kNext);
		aOff[i] = kCur;
		if (fL1 < 1e-4f || fL2 < 1e-4f)
			continue;
		float const n1x = fOrient * (kCur.y - kPrev.y) / fL1;
		float const n1y = -fOrient * (kCur.x - kPrev.x) / fL1;
		float const n2x = fOrient * (kNext.y - kCur.y) / fL2;
		float const n2y = -fOrient * (kNext.x - kCur.x) / fL2;
		float const fDen = std::max(0.1f, 1.0f + n1x * n2x + n1y * n2y);
		aOff[i].x += g_fWallGateOffsetComp * (n1x + n2x) / fDen;
		aOff[i].y += g_fWallGateOffsetComp * (n1y + n2y) / fDen;
	}
	// For wallRoadJoinsCity: how far inside the drawn wall each centre-line point is, and which
	// points are loose ends (no other segment's end within 3 units).
	std::vector<float> afDepth(aLines.size(), 0.0f);
	std::vector<bool> abLoose(aLines.size(), true);
	for (size_t e = 0; e < aLines.size(); e++)
	{
		float fNear = FLT_MAX;
		for (int i = 0; i < n; i++)
			fNear = std::min(fNear, wallSegDist(aLines[e], aOff[i], aOff[(i + 1) % n]));
		afDepth[e] = wallInsideRing(aOff, aLines[e]) ? fNear : -fNear;
		for (size_t f = 0; f < aLines.size() && abLoose[e]; f++)
		{
			if (f / 2 != e / 2 && wallDist(aLines[e], aLines[f]) <= 3.0f)
				abLoose[e] = false;
		}
	}
	float const fHalf = 0.5f * g_fWallGateWidth * fCell;
	float const fMargin = 0.25f * fCell;
	float const fCosSkew = (float)cos((double)g_fWallGateMaxSkew * 0.01745329252);
	std::vector<WallGateCand> aCands;
	for (int i = 0; i < n && fPerim > 0.0f; i++)
	{
		WallPt const& a = ring[i];
		WallPt const& b = ring[(i + 1) % n];
		float const fLen = aArc[i + 1] - aArc[i];
		if (fLen <= 0.0f)
			continue;
		WallPt kT;	// edge direction and outward normal
		kT.x = (b.x - a.x) / fLen;
		kT.y = (b.y - a.y) / fLen;
		WallPt kN;
		kN.x = fOrient * kT.y;
		kN.y = -fOrient * kT.x;
		// Where road centre lines cross this edge as drawn, with the road's outward direction.
		std::vector<WallRoadCross> aCross;
		WallPt const& oa = aOff[i];
		WallPt const& ob = aOff[(i + 1) % n];
		float const ex = ob.x - oa.x;
		float const ey = ob.y - oa.y;
		for (size_t L = 0; L + 1 < aLines.size(); L += 2)
		{
			WallPt const& c0 = aLines[L];
			WallPt const& c1 = aLines[L + 1];
			float const fx = c1.x - c0.x;
			float const fy = c1.y - c0.y;
			float const fDen = ex * fy - ey * fx;
			if (fabs(fDen) < 1e-6f)
				continue;	// parallel
			float const gx = c0.x - oa.x;
			float const gy = c0.y - oa.y;
			float const u = (gx * fy - gy * fx) / fDen;	// along the (drawn) wall edge
			float const v = (gx * ey - gy * ex) / fDen;	// along the centre-line segment
			if (u < 0.0f || u > 1.0f || v < 0.0f || v > 1.0f)
				continue;
			float const fSegLen = (float)sqrt((double)(fx * fx + fy * fy));
			if (fSegLen < 1e-4f)
				continue;
			WallRoadCross kX;
			kX.kAt.x = oa.x + u * ex;
			kX.kAt.y = oa.y + u * ey;
			kX.fAlong = (kX.kAt.x - a.x) * kT.x + (kX.kAt.y - a.y) * kT.y;
			kX.iSeg = L / 2;
			kX.kDir.x = fx / fSegLen;
			kX.kDir.y = fy / fSegLen;
			if (kX.kDir.x * kN.x + kX.kDir.y * kN.y < 0.0f)
			{
				kX.kDir.x = -kX.kDir.x;	// point it outward
				kX.kDir.y = -kX.kDir.y;
			}
			aCross.push_back(kX);
		}
		/*	One road can give several crossings close together (railroads draw two rails, junction
			pieces fan out where arms meet, and a road may cross at a plot edge from two pieces):
			crossings within 0.6 cell of each other along the edge count as one, at their mean
			position and direction. */
		std::sort(aCross.begin(), aCross.end(), wallRoadCrossLess);
		size_t k = 0;
		while (k < aCross.size())
		{
			size_t k1 = k + 1;
			while (k1 < aCross.size() && aCross[k1].fAlong - aCross[k1 - 1].fAlong <= 0.6f * fCell)
				k1++;
			float fWant = 0.0f;	// crossing projected onto the edited edge: in-line gates go there
			WallPt kD;
			kD.x = 0.0f;
			kD.y = 0.0f;
			WallPt kAt;
			kAt.x = 0.0f;
			kAt.y = 0.0f;
			std::vector<size_t> aCrossSegs;
			for (size_t q = k; q < k1; q++)
			{
				aCrossSegs.push_back(aCross[q].iSeg);
				fWant += aCross[q].fAlong;
				kD.x += aCross[q].kDir.x;
				kD.y += aCross[q].kDir.y;
				kAt.x += aCross[q].kAt.x;
				kAt.y += aCross[q].kAt.y;
			}
			int const iIn = (int)(k1 - k);	// centre-line segments in this crossing
			fWant /= (float)iIn;
			kAt.x /= (float)iIn;
			kAt.y /= (float)iIn;
			k = k1;
			g_iWallGateRoadSpans++;
			WallPt kP;
			kP.x = a.x + kT.x * fWant;
			kP.y = a.y + kT.y * fWant;
			float const fDLen = (float)sqrt((double)(kD.x * kD.x + kD.y * kD.y));
			if (fDLen < 1e-4f)
			{
				g_iWallGateGrazes++;
				continue;
			}
			kD.x /= fDLen;
			kD.y /= fDLen;
			float const fSquare = kD.x * kN.x + kD.y * kN.y;	// cos of the skew
			if (fSquare < 0.2f)
			{
				g_iWallGateGrazes++;	// running along the wall rather than through it
				continue;
			}
			if (!wallRoadJoinsCity(aLines, afDepth, abLoose, aCrossSegs, fCell))
			{
				g_iWallGateGrazes++;
				continue;
			}
			if (!wallRoadPasses(aLines, aOff, kAt, fCell, false))
			{
				g_iWallGateGrazes++;
				continue;
			}
			/*	A gatehouse's gate edge moves outward along the road when the EXE offsets the wall,
				so its base point is where the road meets the edited wall line: back from the drawn
				crossing along the road by offset / cos(skew). */
			float const fWantHouse = (kAt.x - kD.x * g_fWallGateOffsetComp / fSquare - a.x) * kT.x +
				(kAt.y - kD.y * g_fWallGateOffsetComp / fSquare - a.y) * kT.y;
			WallPt kPHouse;
			kPHouse.x = a.x + kT.x * fWantHouse;
			kPHouse.y = a.y + kT.y * fWantHouse;
			float const fLo = fHalf + fMargin;
			float const fHi = fLen - fHalf - fMargin;
			float const fMid = std::max(fLo, std::min(fHi, fWant));
			bool const bInlineFits = (fHi >= fLo);
			float const fShift = fabs(fMid - fWant);
			float fDiagSharp = 180.0f;
			WallGateCand kCand;
			kCand.bHasA = false;
			kCand.bHasB = false;
			kCand.iHouses = 0;
			kCand.iInline = 0;
			/*	In-line across a nearly straight corner: an in-line gate is fitted to one wall edge
				and kept a quarter cell clear of its ends, so a road crossing right next to a corner
				pushes it sideways off the road, even where the wall barely turns there (measured:
				8 and 18 degrees at Hanseong and Anju). If every corner under the gate and its
				margins turns less than WALL_SMOOTH_MIN_ANGLE, the gate goes straight across them,
				centred on the crossing: its towers are the points of the wall half a gate either
				side, the corners between them go, and the skew is measured against the tower-to-
				tower line. */
			bool bStraddle = false;
			float const fArcWant = aArc[i] + fWant;
			WallPt kS0;
			WallPt kS1;
			{
				bool bAnyCorner = false;
				bool bShallow = true;
				for (int j = 0; j < n && bShallow; j++)
				{
					float d = aArc[j] - fArcWant;
					while (d > 0.5f * fPerim)
						d -= fPerim;
					while (d < -0.5f * fPerim)
						d += fPerim;
					if (fabs(d) > fHalf + fMargin)
						continue;
					bAnyCorner = true;
					if (wallTurnDeg(ring[(j + n - 1) % n], ring[j], ring[(j + 1) % n]) > g_fWallSmoothMinAngle)
						bShallow = false;
				}
				if (bAnyCorner && bShallow && 4.0f * (fHalf + fMargin) < fPerim)
				{
					kS0 = wallRingPoint(ring, aArc, fPerim, fArcWant - fHalf);
					kS1 = wallRingPoint(ring, aArc, fPerim, fArcWant + fHalf);
					float const fChord = wallDist(kS0, kS1);
					if (fChord > fHalf)
					{
						float const fNx = fOrient * (kS1.y - kS0.y) / fChord;	// outward
						float const fNy = -fOrient * (kS1.x - kS0.x) / fChord;
						bStraddle = (kD.x * fNx + kD.y * fNy >= fCosSkew);
					}
				}
			}
			bool bPlaced = false;
			bool bCornerGate = false;
			if (bStraddle || (bInlineFits && fSquare >= fCosSkew && fShift <= 0.5f * fHalf))
				bPlaced = true;	// in-line, near perfect
			else
			{
				// A road meeting the wall at a corner gets a corner gatehouse (wallCornerGate).
				float fCornerSharp = 180.0f;
				if (wallCornerGate(ring, aArc, fPerim, fOrient, fCell, fHalf, aArc[i] + fWantHouse, kPHouse,
					kD, kCand, fCornerSharp))
				{
					bPlaced = true;
					bCornerGate = true;
					fDiagSharp = fCornerSharp;
				}
				if (!bPlaced)
				{
					/*	Gatehouse ("barbican"): the gate square to the road, set out along it, and two
						side walls from its ends straight back to the wall, tilted toward the road but
						at most 30 degrees off square to the wall, so their corners stay at 60 degrees
						or more for roads up to about 60 degrees of skew. The cut is wherever the sides
						meet the wall. */
					WallPt kU;
					kU.x = kD.y;
					kU.y = -kD.x;
					if (kU.x * kT.x + kU.y * kT.y < 0.0f)
					{
						kU.x = -kU.x;
						kU.y = -kU.y;
					}
					float const fNeed = fHalf * fabs(kU.x * kN.x + kU.y * kN.y) / fSquare;
					/*	fNeed puts the trailing tower exactly on the old wall line; WALL_GATE_OUTSET
						more (measured square to the wall, hence / cos(skew)) gives every side wall
						about that length, so the towers stand clear of each other and of the wall. */
					float const fOut = fNeed + g_fWallGateOutset * fCell / fSquare;
					float const fRayMax = 2.0f * fOut + 2.0f * fCell;	// side walls lean up to 30 deg
					WallPt kS = kD;	// side walls, outward
					if (fSquare < 0.8660254f)
					{
						float const fSide = (kD.x * kT.x + kD.y * kT.y >= 0.0f) ? 0.5f : -0.5f;
						kS.x = 0.8660254f * kN.x + fSide * kT.x;
						kS.y = 0.8660254f * kN.y + fSide * kT.y;
					}
					WallPt kBack;
					kBack.x = -kS.x;
					kBack.y = -kS.y;
					if (fOut <= g_fWallGateMaxOutset * fCell)
					{
						WallPt kC;
						kC.x = kPHouse.x + kD.x * fOut;
						kC.y = kPHouse.y + kD.y * fOut;
						float afHalf[2] = { fHalf, fHalf };
						WallPt kG0;
						WallPt kG1;
						WallPt kA;
						WallPt kB;
						float fArcA = 0.0f;
						float fArcB = 0.0f;
						int iEdgeA = 0;
						int iEdgeB = 0;
						bool bHit0 = false;
						bool bHit1 = false;
						bool bNear0 = false;
						bool bNear1 = false;
						bool bOk = true;
						for (int iPass = 0; iPass < 2 && bOk; iPass++)
						{
							kG0.x = kC.x - kU.x * afHalf[0];
							kG0.y = kC.y - kU.y * afHalf[0];
							kG1.x = kC.x + kU.x * afHalf[1];
							kG1.y = kC.y + kU.y * afHalf[1];
							bHit0 = wallRayToRing(ring, aArc, kG0, kBack, fRayMax, fArcA, kA, iEdgeA);
							bHit1 = wallRayToRing(ring, aArc, kG1, kBack, fRayMax, fArcB, kB, iEdgeB);
							/*	A tower past the end of a short edge can stand beside the city rather than
								in front of it, so its side wall runs alongside the old wall and never
								meets it; that side goes to the nearest point of the old wall instead (the
								corner check still applies). */
							bNear0 = !bHit0 && wallNearestOnRing(ring, aArc, kG0, fArcA, kA, iEdgeA) <= fRayMax;
							bNear1 = !bHit1 && wallNearestOnRing(ring, aArc, kG1, fArcB, kB, iEdgeB) <= fRayMax;
							bOk = (bHit0 || bNear0) && (bHit1 || bNear1);
							if (bOk)
							{
								// no stub of old wall between a corner and a foot (wallSnapFoot)
								wallSnapFoot(ring, aArc, fPerim, fCell, true, fArcA, kA);
								wallSnapFoot(ring, aArc, fPerim, fCell, false, fArcB, kB);
							}
							if (!bOk || iPass > 0)
								break;
							/*	The EXE then offsets the outline outward by WALL_OFFSET_AMOUNT (mirrored as
								WALL_GATE_OFFSET_COMP) with miters, which lengthens an edge by
								offset * tan(turn / 2) at a convex end and shortens it at a concave one.
								Pre-shrink each half of the gate edge by that, so the gate ends up a gate
								width long; the sides are then traced again from the new ends. */
							for (int iEnd = 0; iEnd < 2; iEnd++)
							{
								WallPt const& kG = (iEnd == 0) ? kG0 : kG1;
								WallPt const& kPrev = (iEnd == 0) ? kA : kG0;
								WallPt const& kNext = (iEnd == 0) ? kG1 : kB;
								float const fTurn = std::min(150.0f, wallTurnDeg(kPrev, kG, kNext));
								float const fConvex = (fOrient * wallCross(kPrev, kG, kNext) > 0.0f) ? 1.0f : -1.0f;
								float const fGrow = fConvex * g_fWallGateOffsetComp *
									(float)tan((double)fTurn * 0.5 * 0.01745329252);
								afHalf[iEnd] = std::max(0.1f * fHalf, std::min(2.0f * fHalf, fHalf - fGrow));
							}
						}
						if (!bOk)
						{
							fDiagSharp = -1.0f;	// the sides missed the wall
						}
						float fSpan = fArcB - fArcA;
						while (fSpan < 0.0f)
							fSpan += fPerim;
						while (fSpan >= fPerim)
							fSpan -= fPerim;
						if (bOk && fSpan > 0.0f && fSpan < 0.5f * fPerim)
						{
							kCand.fCutStart = fArcA;
							kCand.fCutEnd = fArcA + fSpan;
							kCand.kA = kA;
							kCand.kB = kB;
							kCand.bHasA = (wallDist(kA, kG0) >= 0.1f * fCell);
							kCand.bHasB = (wallDist(kG1, kB) >= 0.1f * fCell);
							kCand.aTowers.push_back(kG0);
							kCand.aTowers.push_back(kG1);
							kCand.aCentres.push_back(kC);
							kCand.iHouses = 1;
							wallGateBuildSeq(kCand);
							fDiagSharp = wallGateSharpest(ring, aArc, fPerim, fCell, kCand);
							if (fDiagSharp >= g_fWallSmoothMinCornerAngle && !wallGateOnLand(kCand.aSeq, fCell))
								fDiagSharp = -2.0f;	// over water or a river
							if (fDiagSharp >= g_fWallSmoothMinCornerAngle &&
								wallGateFolds(ring, aArc, fPerim, fOrient, fCell, kCand))
							{
								fDiagSharp = -3.0f;	// the wall offset would fold it
							}
							if (fDiagSharp >= g_fWallSmoothMinCornerAngle)
								bPlaced = true;
							else
							{
								kCand.aTowers.clear();
								kCand.aCentres.clear();
								kCand.bHasA = false;
								kCand.bHasB = false;
								kCand.iHouses = 0;
							}
						}
					}
				}
				if (!bPlaced && bInlineFits && fShift <= fHalf)
					bPlaced = true;	// fallback: in-line, shifted at most half a gate width
			}
			if (!bPlaced)
			{
				g_iWallGateSkipped++;
				continue;
			}
			if (kCand.iHouses == 0 && bStraddle)
			{
				kCand.fCutStart = fArcWant - fHalf;
				kCand.fCutEnd = fArcWant + fHalf;
				while (kCand.fCutStart < 0.0f)
				{
					kCand.fCutStart += fPerim;
					kCand.fCutEnd += fPerim;
				}
				kCand.aTowers.push_back(kS0);
				kCand.aTowers.push_back(kS1);
				WallPt kMidPt;
				kMidPt.x = 0.5f * (kS0.x + kS1.x);
				kMidPt.y = 0.5f * (kS0.y + kS1.y);
				kCand.aCentres.push_back(kMidPt);
				kCand.iInline = 1;
				wallGateBuildSeq(kCand);
			}
			else if (kCand.iHouses == 0)
			{
				WallPt kG0;
				kG0.x = a.x + kT.x * (fMid - fHalf);
				kG0.y = a.y + kT.y * (fMid - fHalf);
				WallPt kG1;
				kG1.x = a.x + kT.x * (fMid + fHalf);
				kG1.y = a.y + kT.y * (fMid + fHalf);
				kCand.fCutStart = aArc[i] + fMid - fHalf;
				kCand.fCutEnd = aArc[i] + fMid + fHalf;
				kCand.aTowers.push_back(kG0);
				kCand.aTowers.push_back(kG1);
				WallPt kMidPt;
				kMidPt.x = a.x + kT.x * fMid;
				kMidPt.y = a.y + kT.y * fMid;
				kCand.aCentres.push_back(kMidPt);
				kCand.iInline = 1;
				wallGateBuildSeq(kCand);
			}
			kCand.kCross = kP;
			kCand.fSquare = fSquare;
			aCands.push_back(kCand);
		}
	}

	// One road crossing near a wall corner can show up on both edges there: keep the squarer.
	for (size_t c = 0; c < aCands.size(); c++)
	{
		for (size_t c2 = c + 1; c2 < aCands.size(); c2++)
		{
			if (wallDist(aCands[c].kCross, aCands[c2].kCross) > 0.6f * fCell)
				continue;
			size_t const iDrop = (aCands[c2].fSquare > aCands[c].fSquare) ? c : c2;
			aCands.erase(aCands.begin() + iDrop);
			g_iWallGateSkipped++;
			c = (size_t)-1;	// restart: indices moved
			break;
		}
	}
	if (aCands.empty())
		return;

	/*	Gates whose cuts overlap are joined into one structure (the first gate's start, its towers,
		a short wall, the second gate's towers, its end) if that keeps every corner at least
		WALL_SMOOTH_MIN_CORNER_ANGLE and the joining wall stays outside the old outline (so it
		never cuts over buildings); otherwise the later gate is dropped. */
	std::sort(aCands.begin(), aCands.end(), wallGateCandLess);
	std::vector<WallGateCand> aKept;
	for (size_t c = 0; c < aCands.size(); c++)
	{
		if (!aKept.empty() && aCands[c].fCutStart < aKept.back().fCutEnd + fMargin)
		{
			WallGateCand kMerged = aKept.back();
			kMerged.fCutEnd = std::max(kMerged.fCutEnd, aCands[c].fCutEnd);
			kMerged.aTowers.insert(kMerged.aTowers.end(), aCands[c].aTowers.begin(), aCands[c].aTowers.end());
			kMerged.aCentres.insert(kMerged.aCentres.end(), aCands[c].aCentres.begin(), aCands[c].aCentres.end());
			kMerged.bHasB = aCands[c].bHasB;
			kMerged.kB = aCands[c].kB;
			kMerged.iHouses += aCands[c].iHouses;
			kMerged.iInline += aCands[c].iInline;
			wallGateBuildSeq(kMerged);
			WallPt const& kJ0 = aKept.back().aTowers.back();
			WallPt const& kJ1 = aCands[c].aTowers.front();
			WallPt kJoin;
			kJoin.x = 0.5f * (kJ0.x + kJ1.x);
			kJoin.y = 0.5f * (kJ0.y + kJ1.y);
			float const fSharp = wallGateSharpest(ring, aArc, fPerim, fCell, kMerged);
			bool const bOk = (fSharp >= g_fWallSmoothMinCornerAngle && !wallInsideRing(ring, kJoin));
			if (bOk)
				aKept.back() = kMerged;
			else
				g_iWallGateSkipped++;
			continue;
		}
		aKept.push_back(aCands[c]);
	}
	if (aKept.size() > 1 &&
		aKept.front().fCutStart + fPerim < aKept.back().fCutEnd + fMargin)
	{
		aKept.pop_back();
		g_iWallGateSkipped++;
	}

	// Start the splice at a vertex outside every cut, so no cut wraps past the start.
	int iStart = -1;
	for (int i = 0; i < n && iStart < 0; i++)
	{
		bool bInside = false;
		for (size_t c = 0; c < aKept.size() && !bInside; c++)
		{
			for (int w = -1; w <= 1; w++)
			{
				float const s = aArc[i] + w * fPerim;
				if (s > aKept[c].fCutStart && s < aKept[c].fCutEnd)
					bInside = true;
			}
		}
		if (!bInside)
			iStart = i;
	}
	if (iStart < 0)
	{
		g_iWallGateSkipped += (int)aKept.size();
		return;
	}
	for (size_t c = 0; c < aKept.size(); c++)
	{
		float const fLenCut = aKept[c].fCutEnd - aKept[c].fCutStart;
		float s = aKept[c].fCutStart - aArc[iStart];
		while (s < 0.0f)
			s += fPerim;
		while (s >= fPerim)
			s -= fPerim;
		aKept[c].fCutStart = s;
		aKept[c].fCutEnd = s + fLenCut;
	}
	std::sort(aKept.begin(), aKept.end(), wallGateCandLess);
	std::vector<WallPt> out;
	size_t iNext = 0;
	for (int j = 0; j < n; j++)
	{
		int const idx = (iStart + j) % n;
		float fA = aArc[idx] - aArc[iStart];
		if (fA < 0.0f)
			fA += fPerim;
		float fB = (j + 1 < n) ? aArc[(iStart + j + 1) % n] - aArc[iStart] : fPerim;
		if (fB < 0.0f)
			fB += fPerim;
		bool bInside = false;
		for (size_t c = 0; c < aKept.size(); c++)
		{
			if (fA > aKept[c].fCutStart && fA < aKept[c].fCutEnd)
				bInside = true;
		}
		if (!bInside && (out.empty() || wallDist(out.back(), ring[idx]) > 0.01f))
			out.push_back(ring[idx]);
		while (iNext < aKept.size() && aKept[iNext].fCutStart >= fA &&
			(aKept[iNext].fCutStart < fB || j + 1 == n))
		{
			for (size_t q = 0; q < aKept[iNext].aSeq.size(); q++)
			{
				if (out.empty() || wallDist(out.back(), aKept[iNext].aSeq[q]) > 0.01f)
					out.push_back(aKept[iNext].aSeq[q]);
			}
			iNext++;
		}
	}
	if (out.size() > 1 && wallDist(out.front(), out.back()) <= 0.01f)
		out.pop_back();
	if (out.size() < 4)
	{
		g_iWallGateSkipped += (int)aKept.size();
		return;
	}
	for (size_t c = 0; c < aKept.size(); c++)
	{
		g_aWallGates.insert(g_aWallGates.end(), aKept[c].aCentres.begin(), aKept[c].aCentres.end());
		g_abWallGateInline.insert(g_abWallGateInline.end(), aKept[c].aCentres.size(), aKept[c].iHouses == 0);
		g_iWallGateHouses += aKept[c].iHouses;
		g_iWallGateInline += aKept[c].iInline;
	}
	ring.swap(out);
}

/*	Replaces the generate step's CALL FUN_00432150 (V1 0x004CC0CC), which builds the per-edge
	and per-post records from the final outline (12-byte points). Afterwards: register the
	gate model with FUN_00417b90 as a non-random piece (bRandom false: the piece builder
	FUN_00430ac0 only draws it where forced) and force it onto each gate's edge by setting the
	edge record's +4 (0xFFFFFFFF = nothing forced, as the aqueduct end pieces use it). Edges
	are matched to gate centres by position: the outward offset has moved them by about
	WALL_OFFSET_AMOUNT, and position does not depend on the vertex order. The outline here is
	relative to the city plot point (FUN_004cb820 subtracts it), the gate centres are world. */
/*	Index of the edge fMinLen..fMaxLen long whose midpoint is nearest kGate and closer than
	fMaxDist, or -1. fNearest/fNearestLen report the nearest midpoint of any length, for
	diagnostics. Points are 12 bytes (x, y, z). */
static int wallNearestGateEdge(float const* pPts, int nPts, int nEdges, WallPt const& kGate,
	float fMinLen, float fMaxLen, float fMaxDist, float& fBestDist, float& fNearest,
	float& fNearestLen)
{
	int iBest = -1;
	fBestDist = fMaxDist;
	fNearest = -1.0f;
	fNearestLen = -1.0f;
	for (int j = 0; j < nEdges && j + 1 < nPts; j++)
	{
		WallPt a;
		a.x = pPts[3 * j];
		a.y = pPts[3 * j + 1];
		WallPt b;
		b.x = pPts[3 * j + 3];
		b.y = pPts[3 * j + 4];
		WallPt m;
		m.x = 0.5f * (a.x + b.x);
		m.y = 0.5f * (a.y + b.y);
		float const d = wallDist(m, kGate);
		float const fLen = wallDist(a, b);
		if (fNearest < 0.0f || d < fNearest)
		{
			fNearest = d;
			fNearestLen = fLen;
		}
		if (fLen >= fMinLen && fLen <= fMaxLen && d < fBestDist)
		{
			iBest = j;
			fBestDist = d;
		}
	}
	return iBest;
}

// MOD - START - RI - Gate Wonder
static int wallGateWonderType()
{
	if (g_iWallGateWonder == -2)
		g_iWallGateWonder = g_szWallGateWonder.empty() ? -1 : GC.getInfoTypeForString(g_szWallGateWonder.c_str());
	return g_iWallGateWonder;
}

/*	Stores the gate the wonder stands over for pCity (bHas false: none), and queues the city to
	be laid out again if that changed while the city has the wonder, so a wonder placed before
	its wall was built catches up. */
static void wallSetWonderGate(CvCity const* pCity, bool bHas, WallWonderGate const& kGate)
{
	if (pCity == NULL || wallGateWonderType() < 0)
		return;
	std::pair<int, int> const kKey((int)pCity->getOwnerINLINE(), pCity->getID());
	std::map<std::pair<int, int>, WallWonderGate>::iterator it = g_mapWallWonderGates.find(kKey);
	bool bChanged;
	if (!bHas)
	{
		bChanged = (it != g_mapWallWonderGates.end());
		if (bChanged)
			g_mapWallWonderGates.erase(it);
	}
	else
	{
		bChanged = (it == g_mapWallWonderGates.end() || fabs(it->second.fX - kGate.fX) > 0.5f ||
			fabs(it->second.fY - kGate.fY) > 0.5f || fabs(it->second.fFacing - kGate.fFacing) > 0.01f);
		g_mapWallWonderGates[kKey] = kGate;
	}
	if (bChanged && pCity->getNumBuilding((BuildingTypes)wallGateWonderType()) > 0)
		g_aWallWonderPending.push_back(kKey);
}
// MOD - END - RI - Gate Wonder

static void __fastcall wallBuildRecordsHook(void* pPolyline, void* edxDummy, void* pHelper)
{
	g_pfnWallBuildRecords(pPolyline, edxDummy, pHelper);
	CvCity const* const pWonderCity = g_pWallBuildCity;	// MOD - RI - Gate Wonder
	g_pWallBuildCity = NULL;
	if (g_aWallGates.empty())
	{
		WallWonderGate kNone;
		kNone.fX = kNone.fY = kNone.fFacing = 0.0f;
		wallSetWonderGate(pWonderCity, false, kNone);	// MOD - RI - Gate Wonder
		return;
	}
	byte* const pHelp = static_cast<byte*>(pHelper);
	// The helper's own point copy (+0x34/+0x38, 12-byte points): the piece builder draws edge
	// record i between its points i and i+1, whatever order FUN_00432150 copied them in.
	float const* const pPts = *reinterpret_cast<float const* const*>(pHelp + 0x34);
	float const* const pPtsEnd = *reinterpret_cast<float const* const*>(pHelp + 0x38);
	byte* const pEdges = *reinterpret_cast<byte* const*>(pHelp + 0x48);
	byte* const pEdgesEnd = *reinterpret_cast<byte* const*>(pHelp + 0x4C);
	int const nPts = (pPts != NULL) ? (int)(pPtsEnd - pPts) / 3 : 0;
	int const nEdges = (pEdges != NULL) ? (int)((pEdgesEnd - pEdges) / 0x2C) : 0;
	if (nPts >= 2 && nEdges >= 1)
	{
		/*	The outline here is city-relative and otherwise in the frame of the one the trace hook
			edited (all in-game logs: frame 0). The outward offset has moved each gate edge by
			about WALL_OFFSET_AMOUNT, so match the nearest edge midpoint within a cell, among edges
			0.6 to 1.6 gate widths long (which leaves out a gatehouse's short connectors and the
			long wall edges a gate must never be stretched along). */
		float const fMinLen = 0.6f * g_fWallGateWidth * g_fWallCellWorld;
		float const fMaxLen = 1.6f * g_fWallGateWidth * g_fWallCellWorld;	// never stretch a gate along a wall
		float const fMaxDist = g_fWallCellWorld;
		std::string const szArt(g_szWallGateArtBuild);
		int const iModel = g_pfnWallAddModel(pHelper, NULL, &szArt, 1, false);
		/*	MOD - RI - Gate Wonder: the gate the wonder goes over is the in-line gate (else any)
			whose direction from the city point is closest to due north, so it stays the same
			gate from one rebuild to the next. The outline is closed and its winding gives the
			outward side of each edge. */
		float fArea = 0.0f;
		for (int j = 0; j + 1 < nPts; j++)
			fArea += pPts[3 * j] * pPts[3 * j + 4] - pPts[3 * j + 3] * pPts[3 * j + 1];
		float const fWind = (fArea >= 0.0f) ? 1.0f : -1.0f;	// +1 counter-clockwise
		int iWonderRank = -1;	// 1 in-line, 0 gatehouse
		float fWonderNorth = -2.0f;
		int iWonderEdge = -1;
		WallWonderGate kWonder;
		kWonder.fX = kWonder.fY = kWonder.fFacing = 0.0f;
		for (int g = 0; g < (int)g_aWallGates.size(); g++)
		{
			WallPt kGate = g_aWallGates[g];
			kGate.x -= g_kWallGateOrigin.x;
			kGate.y -= g_kWallGateOrigin.y;
			float fDist, fNear, fNearLen;
			int const iEdge = wallNearestGateEdge(pPts, nPts, nEdges, kGate, fMinLen, fMaxLen,
				fMaxDist, fDist, fNear, fNearLen);
			if (iEdge >= 0)
			{
				*reinterpret_cast<int*>(pEdges + 0x2C * iEdge + 4) = iModel;
				{
					// MOD - RI - Gate Wonder: this gate's edge as drawn (the records are after the
					// EXE's offset), city-relative.
					float const ax = pPts[3 * iEdge];
					float const ay = pPts[3 * iEdge + 1];
					float const bx = pPts[3 * iEdge + 3];
					float const by = pPts[3 * iEdge + 4];
					float const mx = 0.5f * (ax + bx);
					float const my = 0.5f * (ay + by);
					float const fLen = (float)sqrt((double)(mx * mx + my * my));
					float const fNorth = (fLen > 0.01f) ? my / fLen : -1.0f;
					int const iRank = (g < (int)g_abWallGateInline.size() && g_abWallGateInline[g]) ? 1 : 0;
					if (iRank > iWonderRank || (iRank == iWonderRank && fNorth > fWonderNorth))
					{
						iWonderRank = iRank;
						fWonderNorth = fNorth;
						iWonderEdge = iEdge;
						kWonder.fX = g_kWallGateOrigin.x + mx;
						kWonder.fY = g_kWallGateOrigin.y + my;
						// outward normal of a -> b: (dy, -dx) for a counter-clockwise outline
						kWonder.fFacing = (float)atan2((double)(-fWind * (bx - ax)), (double)(fWind * (by - ay)));
					}
				}
			}
		}
		wallSetWonderGate(pWonderCity, iWonderRank >= 0, kWonder);	// MOD - RI - Gate Wonder
		/*	MOD - RI - Gate Wonder: in a city that has the wonder, its gate's edge gets the empty
			model instead (so the wall does not run through the wonder either), and the posts
			at that edge's two ends are dropped. Post records: helper +0x58/+0x5C, 0x10 bytes
			each, first byte set = a post at that point (as the piece builder reads them). */
		if (iWonderEdge >= 0 && pWonderCity != NULL && !g_szWallGateWonderEmptyArt.empty() &&
			wallGateWonderType() >= 0 && pWonderCity->getNumBuilding((BuildingTypes)wallGateWonderType()) > 0)
		{
			std::string const szEmpty(g_szWallGateWonderEmptyArt);
			int const iEmpty = g_pfnWallAddModel(pHelper, NULL, &szEmpty, 1, false);
			*reinterpret_cast<int*>(pEdges + 0x2C * iWonderEdge + 4) = iEmpty;
			byte* const pPosts = *reinterpret_cast<byte* const*>(pHelp + 0x58);
			byte* const pPostsEnd = *reinterpret_cast<byte* const*>(pHelp + 0x5C);
			int const nPosts = (pPosts != NULL && pPostsEnd > pPosts) ? (int)((pPostsEnd - pPosts) / 0x10) : 0;
			if (nPosts > 0 && isReadableMem(pPosts, nPosts * 0x10))
			{
				int aiPost[3] = { iWonderEdge, iWonderEdge + 1, -1 };
				// a closed outline repeats its first point last: that post is post 0 as well
				if (iWonderEdge + 1 == nPts - 1 && nPts >= 2 &&
					fabs(pPts[0] - pPts[3 * (nPts - 1)]) < 0.01f && fabs(pPts[1] - pPts[3 * (nPts - 1) + 1]) < 0.01f)
				{
					aiPost[2] = 0;
				}
				for (int k = 0; k < 3; k++)
				{
					if (aiPost[k] >= 0 && aiPost[k] < nPosts)
						pPosts[0x10 * aiPost[k]] = 0;
				}
			}
		}
	}
	g_aWallGates.clear();
	g_abWallGateInline.clear();
}

static void __fastcall wallTraceHook(void* pBuilder, void* edxDummy, WallPolyline* pOut)
{
	g_iWallLeavesWidened = 0;
	g_iWallLargestStampRows = 0;
	g_iWallLargestStampCols = 0;
	g_pfnWallTrace(pBuilder, edxDummy, pOut);
	g_aWallGates.clear();
	g_abWallGateInline.clear();
	{
		CvCity const* const pRotCity = *reinterpret_cast<CvCity const* const*>(
			static_cast<byte*>(pBuilder) + 4);
		WallPt kCentre;
		kCentre.x = (pRotCity != NULL) ? pRotCity->plot()->getPointX() : 0.0f;
		kCentre.y = (pRotCity != NULL) ? pRotCity->plot()->getPointY() : 0.0f;
		wallReadNodeRotation(kCentre);
	}
	g_iWallGateRoadSpans = 0;
	g_iWallGateSkipped = 0;
	g_iWallGateNoSymbol = 0;
	g_iWallGateHouses = 0;
	g_iWallGateInline = 0;
	g_iWallGateGrazes = 0;
	if (pOut == NULL || pOut->pBegin == NULL)
		return;
	int const iCount = (int)(pOut->pEnd - pOut->pBegin);
	if (iCount < 5 || wallDist(pOut->pBegin[0], pOut->pEnd[-1]) > 0.01f)
		return; // not a closed ring of at least 4 corners
	std::vector<WallPt> ring(pOut->pBegin, pOut->pEnd - 1);
	float fStep = 1e30f;
	for (size_t i = 0; i < ring.size(); i++)
	{
		float const d = wallDist(ring[i], ring[(i + 1) % ring.size()]);
		if (d > 0.001f && d < fStep)
			fStep = d;
	}
	if (fStep >= 1e30f)
		return;
	g_iWallRefusedWater = 0;
	g_iWallRefusedDip = 0;
	g_fWallDeepestDip = 0.0f;
	g_iWallRefusedSharp = 0;
	wallSimplify(ring, g_fWallCellSize);
	if (g_pfnWallBuildRecords != NULL)
	{
		CvCity const* const pCity = *reinterpret_cast<CvCity const* const*>(
			static_cast<byte*>(pBuilder) + 4);
		g_szWallGateArtBuild = wallGateArtFor(pBuilder);
		if (pCity != NULL && !g_szWallGateArtBuild.empty())
		{
			g_fWallCellWorld = g_fWallCellSize;
			g_pWallBuildCity = pCity;	// MOD - RI - Gate Wonder
			wallPlaceGates(ring, pCity, g_fWallCellWorld);
		}
	}
	int const iNeed = (int)ring.size() + 1;	// closing point included
	if (iNeed > (int)(pOut->pCapacity - pOut->pBegin))
	{
		/*	Gates can add more vertices than the traced outline had. The EXE allocates this
			vector through its own operator new, which is MSVCR71's malloc, and frees it with
			MSVCR71's operator delete (= free); the DLL imports the same MSVCR71 malloc/free, so
			a malloc'd replacement is freed correctly later. (Not the DLL's operator new: under
			USE_MEMMANAGER it goes to gDLL->newMem.) */
		WallPt* const pNew = static_cast<WallPt*>(malloc(iNeed * sizeof(WallPt)));
		if (pNew == NULL)
			return;	// keep the EXE's outline untouched
		free(pOut->pBegin);
		pOut->pBegin = pNew;
		pOut->pCapacity = pNew + iNeed;
	}
	for (size_t i = 0; i < ring.size(); i++)
		pOut->pBegin[i] = ring[i];
	pOut->pBegin[ring.size()] = ring[0];
	pOut->pEnd = pOut->pBegin + ring.size() + 1;
}

/*	Large leaves: the tracer stamps each layout node's footprint with FUN_004cc4d0, so it
	cannot know a model is drawn larger than its leaf (Pyramids: Leaf_4x4 at scale 2.75).
	Footprints at least WALL_LARGE_LEAF_MIN_SIZE cells on both sides are widened by
	WALL_LARGE_LEAF_MARGIN sub-cells (3 = one cell) on every side, moving the wall out
	around those buildings only. Same per-cell clamp to the grid as the stock function.
	Grid: +0 WORD width, +2 WORD height, +4 byte* cells. */
static void __stdcall wallStampRect(void* pGrid, int iRow, int iRows, int iValue,
	int iCol, int iCols)
{
	g_iWallLargestStampRows = std::max(g_iWallLargestStampRows, iRows);
	g_iWallLargestStampCols = std::max(g_iWallLargestStampCols, iCols);
	int const iMinSubCells = 3 * g_iWallLargeLeafMinSize;
	if (iRows >= iMinSubCells && iCols >= iMinSubCells)
	{
		g_iWallLeavesWidened++;
		iRow -= g_iWallLargeLeafMargin;
		iCol -= g_iWallLargeLeafMargin;
		iRows += 2 * g_iWallLargeLeafMargin;
		iCols += 2 * g_iWallLargeLeafMargin;
	}
	int const iWidth = *static_cast<WORD*>(pGrid);
	int const iHeight = static_cast<WORD*>(pGrid)[1];
	byte* const pCells = *reinterpret_cast<byte**>(static_cast<byte*>(pGrid) + 4);
	for (int r = iRow; r < iRow + iRows; r++)
	{
		int const iY = std::max(0, std::min(iHeight - 1, r));
		for (int c = iCol; c < iCol + iCols; c++)
			pCells[iWidth * iY + std::max(0, std::min(iWidth - 1, c))] = (byte)iValue;
	}
}

/*	MOD - START - RI - Gate Wonder
	Building models are placed by FUN_004377e0 (V1; V2 0x00437C10), called from the layout
	dispatcher FUN_00437e90 at two sites (the main model, and each part of a model with
	several). Its stack arguments: parent node, x, y, z, scale, then the 3x3 rotation (9 floats,
	row-major); it returns with RET 0x38. x and y are world positions (it subtracts the city
	point), z is unused. Right before each of the two calls the EXE asks the DLL for the
	building's art (CvCity::getBuildingArtInfo, recorded by wallNoteBuildingArt), so the DLL
	knows which building is being placed. For WALL_GATE_WONDER in a city with a stored gate,
	the position and rotation are replaced by the gate's: the model keeps its own NIF, textures
	and scale, and its footprint stays at its layout slot (so the wall does not change). Models
	face +Y (north) unrotated; WALL_GATE_WONDER_ROTATION turns the model further if its front
	is another way. */
/*	Height: FUN_004377e0 ignores its z argument, and the model node's own height stays 0
	(measured), so the model is drawn at the height of its layout spot, which comes from above
	it in the scene. On uneven ground that floats or sinks it at the gate (measured: 18 units
	at Barygaza). The post-hook gives the node the terrain difference, gate minus layout spot,
	as its own height. */
static byte* g_pWallWonderNode = NULL;	// set by the pre-hook for the post-hook
static float g_fWallWonderLeafZ = 0.0f;	// terrain at the layout spot
static float g_fWallWonderGateZ = 0.0f;	// terrain at the gate
static DWORD g_dwWallWonderReturn = 0;	// the dispatcher's return address, held by the cave

static float wallWonderTerrainZ(float x, float y)
{
	NiPoint3 pt(x, y, 0.0f);
	return gDLL->getEngineIFace()->GetHeightmapZ(pt, false);
}

static void __stdcall wallGateWonderAfter()
{
	byte* const pNode = g_pWallWonderNode;
	g_pWallWonderNode = NULL;
	if (pNode == NULL || !isReadableMem(pNode, 0x64))
		return;
	float* const pT = reinterpret_cast<float*>(pNode + 0x54);
	pT[2] += g_fWallWonderGateZ - g_fWallWonderLeafZ;
}

static void __stdcall wallGateWonderPlace(DWORD* pArgs)
{
	g_pWallWonderNode = NULL;
	if (g_pWallArtCity == NULL || g_iWallArtBuilding < 0 || g_iWallArtBuilding != wallGateWonderType())
		return;
	std::map<std::pair<int, int>, WallWonderGate>::const_iterator it = g_mapWallWonderGates.find(
		std::make_pair((int)g_pWallArtCity->getOwnerINLINE(), g_pWallArtCity->getID()));
	if (it == g_mapWallWonderGates.end())
		return;
	float* const pF = reinterpret_cast<float*>(pArgs);
	/*	The model's front (+Y) turned onto the gate's outward facing: facing - 90 degrees, less
		45 more because the EXE applies this rotation in the city layout's frame, which lies at
		45 degrees to the map (confirmed in game across several cities). */
	double const fAngle = (double)it->second.fFacing - 1.5707963268 - 0.7853981634 +
		(double)g_fWallGateWonderRotation * 0.01745329252;
	float const c = (float)cos(fAngle);
	float const sn = (float)sin(fAngle);
	{
		// EBX (the model node) as PUSHAD saved it: 0x14 bytes below the arguments.
		byte* const pNode = *reinterpret_cast<byte* const*>(reinterpret_cast<byte const*>(pArgs) - 0x14);
		if (pNode != NULL && isReadableMem(pNode, 0x64))
		{
			g_pWallWonderNode = pNode;
			g_fWallWonderLeafZ = wallWonderTerrainZ(pF[1], pF[2]);
			g_fWallWonderGateZ = wallWonderTerrainZ(it->second.fX, it->second.fY);
		}
	}
	pF[1] = it->second.fX;
	pF[2] = it->second.fY;
	float* const m = pF + 5;
	m[0] = c;    m[1] = -sn;  m[2] = 0.0f;
	m[3] = sn;   m[4] = c;    m[5] = 0.0f;
	m[6] = 0.0f; m[7] = 0.0f; m[8] = 1.0f;
}

class WallWonderPatch : RuntimePatch
{
public:
	void apply() // override
	{
		static const byte aPattern1[] = {	// part loop: MOV EDX,[ESP+0x94] .. PUSH EAX; MOV EAX,EBP
			0x8B, 0x94, 0x24, 0x94, 0x00, 0x00, 0x00, 0x89, 0x41, 0x04, 0x8B, 0x44, 0x24, 0x5C,
			0x89, 0x51, 0x08, 0x50, 0x8B, 0xC5, 0xE8 };
		static const byte aPattern2[] = {	// main model: MOV ECX,[ESP+0x88] .. PUSH EBX; MOV EBX,[ESP+0x4C]
			0x8B, 0x8C, 0x24, 0x88, 0x00, 0x00, 0x00, 0x89, 0x50, 0x04, 0x89, 0x48, 0x08, 0x53,
			0x8B, 0x5C, 0x24, 0x4C, 0x8B, 0xC5, 0xE8 };
		// Per EXE variant: the two pattern starts and FUN_004377e0.
		static const struct { DWORD site1, site2, place; } aVariants[] = {
			{ 0x0043894C, 0x00438AAD, 0x004377E0 },   // V1 (GoG / non-Steam BtS 3.19)
			{ 0x00438D7C, 0x00438EDD, 0x00437C10 },   // V2 (Steam / beta Steam)
		};
		int const n1 = ARRAYSIZE(aPattern1);
		int const n2 = ARRAYSIZE(aPattern2);
		for (int i = 0; i < (int)(sizeof(aVariants) / sizeof(aVariants[0])); i++)
		{
			byte* const pS1 = reinterpret_cast<byte*>(aVariants[i].site1);
			byte* const pS2 = reinterpret_cast<byte*>(aVariants[i].site2);
			if (!isReadableMem(pS1, n1 + 4) || !matchBytes(pS1, aPattern1, NULL, n1) ||
				!isReadableMem(pS2, n2 + 4) || !matchBytes(pS2, aPattern2, NULL, n2))
			{
				continue;
			}
			byte* const pCall1 = pS1 + n1 - 1;
			byte* const pCall2 = pS2 + n2 - 1;
			byte* const pPlace = reinterpret_cast<byte*>(aVariants[i].place);
			if (pCall1 + 5 + *reinterpret_cast<INT32*>(pCall1 + 1) != pPlace ||
				pCall2 + 5 + *reinterpret_cast<INT32*>(pCall2 + 1) != pPlace)
			{
				smcLog("WallWonderPatch: unexpected CALL target; skipped");
				return;
			}
			byte* const pCave = reinterpret_cast<byte*>(
				VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
			if (pCave == NULL)
			{
				smcLog("WallWonderPatch: VirtualAlloc FAILED");
				return;
			}
			/*	Pre-hook, then FUN_004377e0 returns into the post stub, which corrects the
				wonder's height and returns to the dispatcher. FUN_004377e0 does not nest, so one
				saved return address is enough. */
			int ic = 0;
			pCave[ic++] = 0x60;	// PUSHAD (EAX layout, EBX model node stay intact)
			pCave[ic++] = 0x8D; pCave[ic++] = 0x44; pCave[ic++] = 0x24; pCave[ic++] = 0x24;	// LEA EAX,[ESP+0x24]: args
			pCave[ic++] = 0x50;	// PUSH EAX
			pCave[ic++] = 0xE8;	// CALL wallGateWonderPlace (__stdcall)
			*reinterpret_cast<INT32*>(pCave + ic) = static_cast<INT32>(
				reinterpret_cast<byte*>(&wallGateWonderPlace) - (pCave + ic + 4));
			ic += 4;
			pCave[ic++] = 0x61;	// POPAD
			pCave[ic++] = 0x8F; pCave[ic++] = 0x05;	// POP [g_dwWallWonderReturn]
			*reinterpret_cast<DWORD**>(pCave + ic) = &g_dwWallWonderReturn;
			ic += 4;
			int const iPushPost = ic;
			pCave[ic++] = 0x68;	// PUSH post stub (patched below)
			ic += 4;
			pCave[ic++] = 0xE9;	// JMP FUN_004377e0
			*reinterpret_cast<INT32*>(pCave + ic) = static_cast<INT32>(pPlace - (pCave + ic + 4));
			ic += 4;
			*reinterpret_cast<byte**>(pCave + iPushPost + 1) = pCave + ic;
			pCave[ic++] = 0x60;	// post stub: PUSHAD (keeps EAX, FUN_004377e0's result)
			pCave[ic++] = 0xE8;	// CALL wallGateWonderAfter (__stdcall, no arguments)
			*reinterpret_cast<INT32*>(pCave + ic) = static_cast<INT32>(
				reinterpret_cast<byte*>(&wallGateWonderAfter) - (pCave + ic + 4));
			ic += 4;
			pCave[ic++] = 0x61;	// POPAD
			pCave[ic++] = 0xFF; pCave[ic++] = 0x35;	// PUSH [g_dwWallWonderReturn]
			*reinterpret_cast<DWORD**>(pCave + ic) = &g_dwWallWonderReturn;
			ic += 4;
			pCave[ic++] = 0xC3;	// RET
			FlushInstructionCache(GetCurrentProcess(), pCave, ic);
			if (!unprotectPage(pCall1 + 1, sizeof(INT32)) || !unprotectPage(pCall2 + 1, sizeof(INT32)))
			{
				smcLog("WallWonderPatch: unprotectPage FAILED");
				return;
			}
			*reinterpret_cast<INT32*>(pCall1 + 1) = static_cast<INT32>(pCave - (pCall1 + 5));
			*reinterpret_cast<INT32*>(pCall2 + 1) = static_cast<INT32>(pCave - (pCall2 + 5));
			FlushInstructionCache(GetCurrentProcess(), pCall1, 5);
			FlushInstructionCache(GetCurrentProcess(), pCall2, 5);
			smcLog("WallWonderPatch: CALLs at 0x%p and 0x%p -> cave 0x%p; wonder %s, rotation %.0f",
				pCall1, pCall2, pCave, g_szWallGateWonder.c_str(), g_fWallGateWonderRotation);
			return;
		}
		smcLog("WallWonderPatch: no matching variant; gate wonder off");
	}
};
// MOD - END - RI - Gate Wonder

/*	Site (V1 0x004CB09C, FUN_004cc4d0's only caller): ECX grid, EDX row count, EAX row
	start, stack: value, column start, column count; the callee pops them (RET 0x0C). */
class WallLargeLeafPatch : RuntimePatch
{
public:
	void apply() // override
	{
		// Per EXE variant: { CALL site, FUN_004cc4d0 }. V2 read from a V2 binary in Ghidra
		// 2026-11-15 (the target had been guessed as 0x004CC890, so V2 always skipped).
		static const struct { DWORD site, stamp; } aVariants[] = {
			{ 0x004CB09C, 0x004CC4D0 },   // V1 (GoG / non-Steam BtS 3.19)
			{ 0x004CB45C, 0x004CC8D0 },   // V2 (Steam / beta Steam)
		};
		static const byte aPattern[] = {
			0x51, 0x8D, 0x04, 0x40,       // PUSH ECX; LEA EAX,[EAX+EAX*2]
			0x6A, 0x01,                   // PUSH 1
			0x8D, 0x4C, 0x24, 0x30,       // LEA ECX,[ESP+0x30]
			0xE8                          // CALL FUN_004cc4d0
		};
		int const iCallOffset = 10;
		int const n = ARRAYSIZE(aPattern);
		for (int i = 0; i < (int)(sizeof(aVariants) / sizeof(aVariants[0])); i++)
		{
			byte* const pStart = reinterpret_cast<byte*>(aVariants[i].site) - iCallOffset;
			if (!isReadableMem(pStart, n + 4) || !matchBytes(pStart, aPattern, NULL, n))
				continue;
			byte* const pCall = pStart + iCallOffset;
			if (pCall + 5 + *reinterpret_cast<INT32*>(pCall + 1) !=
				reinterpret_cast<byte*>(aVariants[i].stamp))
			{
				smcLog("WallLargeLeafPatch: unexpected CALL target; skipped");
				return;
			}
			byte* const pCave = reinterpret_cast<byte*>(
				VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
			if (pCave == NULL)
			{
				smcLog("WallLargeLeafPatch: VirtualAlloc FAILED");
				return;
			}
			int ic = 0;
			for (int k = 0; k < 3; k++)	// PUSH [ESP+0xC] x3: col count, col start, value
			{
				pCave[ic++] = 0xFF; pCave[ic++] = 0x74; pCave[ic++] = 0x24; pCave[ic++] = 0x0C;
			}
			pCave[ic++] = 0x52;	// PUSH EDX (row count)
			pCave[ic++] = 0x50;	// PUSH EAX (row start)
			pCave[ic++] = 0x51;	// PUSH ECX (grid)
			pCave[ic++] = 0xE8;	// CALL wallStampRect (__stdcall)
			*reinterpret_cast<INT32*>(pCave + ic) = static_cast<INT32>(
				reinterpret_cast<byte*>(&wallStampRect) - (pCave + ic + 4));
			ic += 4;
			pCave[ic++] = 0xC2; pCave[ic++] = 0x0C; pCave[ic++] = 0x00;	// RET 0x0C
			FlushInstructionCache(GetCurrentProcess(), pCave, ic);
			if (!unprotectPage(pCall + 1, sizeof(INT32)))
			{
				smcLog("WallLargeLeafPatch: unprotectPage FAILED");
				return;
			}
			*reinterpret_cast<INT32*>(pCall + 1) = static_cast<INT32>(pCave - (pCall + 5));
			FlushInstructionCache(GetCurrentProcess(), pCall, 5);
			smcLog("WallLargeLeafPatch: CALL at 0x%p -> cave 0x%p; min size %d, margin %d",
				pCall, pCave, g_iWallLargeLeafMinSize, g_iWallLargeLeafMargin);
			return;
		}
		smcLog("WallLargeLeafPatch: no matching variant; skipped");
	}
};

/*	Gate hook site:
	  8D 4C 24 70      LEA  ECX,[ESP+0x70]   ; builder helper (local_70)
	  51               PUSH ECX
	  8D 4C 24 60      LEA  ECX,[ESP+0x60]   ; final outline (local_84)
	  E8 <rel32>       CALL FUN_00432150     ; __thiscall, callee pops its argument
	FUN_00417b90 is checked by its prologue (PUSH -1; PUSH its SEH handler). V2 addresses read
	from a V2 binary in Ghidra 2026-11-15; the call site, both prologues and the route object
	layout (+0x78/+0x7C plot, +0x90 piece, piece +0x28 late flag) match V1. The builder's
	internal records the hook edits (points, 0x2C-byte edge records, forced model at +4) are
	assumed the same on V2, not verified in a V2 run. */
class WallGatePatch : RuntimePatch
{
public:
	void apply() // override
	{
		static const byte aPattern[] = {
			0x8D, 0x4C, 0x24, 0x70, 0x51,       // LEA ECX,[ESP+0x70]; PUSH ECX
			0x8D, 0x4C, 0x24, 0x60,             // LEA ECX,[ESP+0x60]
			0xE8                                // CALL FUN_00432150
		};
		// Per EXE variant: pattern start, FUN_00432150, FUN_00417b90, its SEH handler.
		static const struct { DWORD start, records, addModel, seh; } aVariants[] = {
			{ 0x004CC0C3, 0x00432150, 0x00417B90, 0x00A25778 },   // V1 (GoG / non-Steam BtS 3.19)
			{ 0x004CC483, 0x00432580, 0x00418210, 0x009E34D8 },   // V2 (Steam / beta Steam)
		};
		int const iCallOffset = 9;
		int const n = ARRAYSIZE(aPattern);
		byte* pStart = NULL;
		byte* pAddModel = NULL;
		byte* pRecords = NULL;
		for (int i = 0; i < (int)(sizeof(aVariants) / sizeof(aVariants[0])) && pStart == NULL; i++)
		{
			byte* const pS = reinterpret_cast<byte*>(aVariants[i].start);
			byte* const pA = reinterpret_cast<byte*>(aVariants[i].addModel);
			byte aAddModel[7] = { 0x6A, 0xFF, 0x68, 0, 0, 0, 0 };	// PUSH -1; PUSH seh
			*reinterpret_cast<DWORD*>(aAddModel + 3) = aVariants[i].seh;
			if (isReadableMem(pS, n + 4) && matchBytes(pS, aPattern, NULL, n) &&
				isReadableMem(pA, ARRAYSIZE(aAddModel)) && matchBytes(pA, aAddModel, NULL, ARRAYSIZE(aAddModel)))
			{
				pStart = pS;
				pAddModel = pA;
				pRecords = reinterpret_cast<byte*>(aVariants[i].records);
			}
		}
		if (pStart == NULL)
		{
			smcLog("WallGatePatch: no matching variant; gates off");
			return;
		}
		byte* const pCall = pStart + iCallOffset;
		byte* const pTarget = pCall + 5 + *reinterpret_cast<INT32*>(pCall + 1);
		if (pTarget == reinterpret_cast<byte*>(&wallBuildRecordsHook))
		{
			smcLog("WallGatePatch: already applied");
			return;
		}
		if (pTarget != pRecords)
		{
			smcLog("WallGatePatch: CALL at 0x%p targets 0x%p, expected 0x%p; skipped",
				pCall, pTarget, pRecords);
			return;
		}
		if (!unprotectPage(pCall + 1, sizeof(INT32)))
		{
			smcLog("WallGatePatch: unprotectPage FAILED");
			return;
		}
		g_pfnWallAddModel = reinterpret_cast<FN_WallAddModel>(pAddModel);
		g_pfnWallBuildRecords = reinterpret_cast<FN_WallBuildRecords>(pTarget);
		*reinterpret_cast<INT32*>(pCall + 1) = static_cast<INT32>(
			reinterpret_cast<byte*>(&wallBuildRecordsHook) - (pCall + 5));
		FlushInstructionCache(GetCurrentProcess(), pCall, 5);
		smcLog("WallGatePatch: CALL at 0x%p -> wallBuildRecordsHook; gate %s, width %.2f",
			pCall, g_szWallGateArt.c_str(), g_fWallGateWidth);
	}
};

/*	Captures the wall's LSystem node for the build in progress. Site:
	  8A 85 B8 00 00 00   MOV  AL,[EBP+0xB8]
	  8B CE               MOV  ECX,ESI          ; wall builder
	  50                  PUSH EAX
	  E8 <rel32>          CALL FUN_004cbf00     ; generate (0x0043826A)
	in FUN_00437e90 (__thiscall, param_2 = the LSystem node). There local_4 is [ESP+0x12C] on
	the base stack, so param_2 is [ESP+0x134], and at the callee's entry (one push plus the
	return address) [ESP+0x13C]. The cave stores it and jumps on to FUN_004cbf00.
	V2 (read in Ghidra 2026-11-15): site 0x0043869A -> 0x004CC2C0; the dispatcher (0x004382C0)
	has the same frame (SUB ESP,0x114; param_2 at [ESP+0x138]; local_4 at [ESP+0x12C]), so the
	node is at [ESP+0x13C] there too. */
class WallNodePatch : RuntimePatch
{
public:
	void apply() // override
	{
		static const byte aPattern[] = {
			0x8A, 0x85, 0xB8, 0x00, 0x00, 0x00,     // MOV AL,[EBP+0xB8]
			0x8B, 0xCE, 0x50,                       // MOV ECX,ESI; PUSH EAX
			0xE8                                    // CALL FUN_004cbf00
		};
		// Per EXE variant: pattern start, FUN_004cbf00.
		static const struct { DWORD start, generate; } aVariants[] = {
			{ 0x00438261, 0x004CBF00 },   // V1 (GoG / non-Steam BtS 3.19)
			{ 0x00438691, 0x004CC2C0 },   // V2 (Steam / beta Steam)
		};
		int const iCallOffset = 9;
		int const n = ARRAYSIZE(aPattern);
		byte* pStart = NULL;
		byte* pGenerate = NULL;
		for (int i = 0; i < (int)(sizeof(aVariants) / sizeof(aVariants[0])) && pStart == NULL; i++)
		{
			byte* const pS = reinterpret_cast<byte*>(aVariants[i].start);
			if (isReadableMem(pS, n + 4) && matchBytes(pS, aPattern, NULL, n))
			{
				pStart = pS;
				pGenerate = reinterpret_cast<byte*>(aVariants[i].generate);
			}
		}
		if (pStart == NULL)
		{
			smcLog("WallNodePatch: no matching variant; wall node rotation not captured");
			return;
		}
		byte* const pCall = pStart + iCallOffset;
		byte* const pTarget = pCall + 5 + *reinterpret_cast<INT32*>(pCall + 1);
		if (pTarget != pGenerate)
		{
			smcLog("WallNodePatch: CALL at 0x%p targets 0x%p, expected 0x%p; skipped",
				pCall, pTarget, pGenerate);
			return;
		}
		byte* const pCave = reinterpret_cast<byte*>(
			VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
		if (pCave == NULL)
		{
			smcLog("WallNodePatch: VirtualAlloc FAILED");
			return;
		}
		int ic = 0;
		pCave[ic++] = 0x8B; pCave[ic++] = 0x94; pCave[ic++] = 0x24;	// MOV EDX,[ESP+0x13C]
		*reinterpret_cast<DWORD*>(pCave + ic) = 0x13C;
		ic += 4;
		pCave[ic++] = 0x89; pCave[ic++] = 0x15;						// MOV [g_pWallNode],EDX
		*reinterpret_cast<void***>(pCave + ic) = &g_pWallNode;
		ic += 4;
		pCave[ic++] = 0xE9;											// JMP FUN_004cbf00
		*reinterpret_cast<INT32*>(pCave + ic) = static_cast<INT32>(pTarget - (pCave + ic + 4));
		ic += 4;
		FlushInstructionCache(GetCurrentProcess(), pCave, ic);
		if (!unprotectPage(pCall + 1, sizeof(INT32)))
		{
			smcLog("WallNodePatch: unprotectPage FAILED");
			return;
		}
		*reinterpret_cast<INT32*>(pCall + 1) = static_cast<INT32>(pCave - (pCall + 5));
		FlushInstructionCache(GetCurrentProcess(), pCall, 5);
		smcLog("WallNodePatch: CALL at 0x%p -> cave 0x%p", pCall, pCave);
	}
};

class WallOutlinePatch : RuntimePatch
{
public:
	void apply() // override
	{
		// Per EXE variant: { CALL site, stock tracer it must target }.
		static const struct { DWORD site, trace; } aVariants[] = {
			{ 0x004CBA44, 0x004CAE40 },   // V1 (GoG / non-Steam BtS 3.19)
			{ 0x004CBE04, 0x004CB200 },   // V2 (Steam / beta Steam)
		};
		static const byte aPattern[] = {
			0x50, 0x8B, 0xCD,             // PUSH EAX; MOV ECX,EBP
			0xE8, 0x00, 0x00, 0x00, 0x00, // CALL tracer
			0x8D, 0x4C, 0x24, 0x40, 0x51  // LEA ECX,[ESP+0x40]; PUSH ECX
		};
		static const byte aMask[] = {
			0xFF, 0xFF, 0xFF,
			0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF
		};
		int const iCallOffset = 3;
		int const n = ARRAYSIZE(aPattern);
		for (int i = 0; i < (int)(sizeof(aVariants) / sizeof(aVariants[0])); i++)
		{
			byte* const pStart = reinterpret_cast<byte*>(aVariants[i].site) - iCallOffset;
			if (!isReadableMem(pStart, n) || !matchBytes(pStart, aPattern, aMask, n))
				continue;
			byte* const pCall = pStart + iCallOffset;
			byte* const pTarget = pCall + 5 + *reinterpret_cast<INT32*>(pCall + 1);
			if (pTarget == reinterpret_cast<byte*>(&wallTraceHook))
			{
				smcLog("WallOutlinePatch: already applied");
				return;
			}
			if (pTarget != reinterpret_cast<byte*>(aVariants[i].trace))
			{
				smcLog("WallOutlinePatch: CALL at 0x%p targets 0x%p, expected 0x%08X;"
					" skipped", pCall, pTarget, aVariants[i].trace);
				return;
			}
			if (!unprotectPage(pCall + 1, sizeof(INT32)))
			{
				smcLog("WallOutlinePatch: unprotectPage FAILED");
				return;
			}
			g_pfnWallTrace = reinterpret_cast<FN_WallTrace>(pTarget);
			*reinterpret_cast<INT32*>(pCall + 1) = static_cast<INT32>(
				reinterpret_cast<byte*>(&wallTraceHook) - (pCall + 5));
			FlushInstructionCache(GetCurrentProcess(), pCall, 5);
			smcLog("WallOutlinePatch: CALL at 0x%p -> wallTraceHook (tracer 0x%p);"
				" tolerance %.2f, min angle %.1f, min edge %.2f, indent angle %.1f / depth %.2f,"
				" max dip %.2f, min corner %.1f", pCall, pTarget, g_fWallSmoothTolerance,
				g_fWallSmoothMinAngle, g_fWallSmoothMinEdge, g_fWallSmoothMinIndentAngle,
				g_fWallSmoothMaxIndentDepth, g_fWallSmoothMaxDip, g_fWallSmoothMinCornerAngle);
			return;
		}
		smcLog("WallOutlinePatch: no matching variant; skipped");
	}
};
} // (end of unnamed namespace)

// MOD - START - RI - Gate Wonder
void smc::wallNoteBuildingArt(CvCity const* pCity, int iBuilding)
{
	g_pWallArtCity = pCity;
	g_iWallArtBuilding = iBuilding;
}

void smc::wallUpdateGateWonders()
{
	if (g_aWallWonderPending.empty())
		return;
	std::vector<std::pair<int, int> > aPending;
	aPending.swap(g_aWallWonderPending);
	for (size_t k = 0; k < aPending.size(); k++)
	{
		if (aPending[k].first < 0 || aPending[k].first >= MAX_PLAYERS)
			continue;
		CvCity* const pCity = GET_PLAYER((PlayerTypes)aPending[k].first).getCity(aPending[k].second);
		if (pCity != NULL)
			pCity->setLayoutDirty(true);
	}
}
// MOD - END - RI - Gate Wonder

void Civ4BeyondSwordMods::patchWallOutline()
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	if (m_bWallOutlinePatched)
		return;
	m_bWallOutlinePatched = true;
	g_fWallCellSize = GC.getDefineFLOAT("WALL_CELL_SIZE");
	if (g_fWallCellSize <= 0.0f)
		g_fWallCellSize = 22.5f;
	g_iWallLargeLeafMinSize = GC.getDefineINT("WALL_LARGE_LEAF_MIN_SIZE", 4);
	g_iWallLargeLeafMargin = GC.getDefineINT("WALL_LARGE_LEAF_MARGIN", 0);
	if (g_iWallLargeLeafMargin > 0)
	{
		WallLargeLeafPatch leafPatch;
		leafPatch.apply();
	}
	g_fWallSmoothTolerance = GC.getDefineFLOAT("WALL_SMOOTH_TOLERANCE");
	g_fWallSmoothMinAngle = GC.getDefineFLOAT("WALL_SMOOTH_MIN_ANGLE");
	g_fWallSmoothMinEdge = GC.getDefineFLOAT("WALL_SMOOTH_MIN_EDGE");
	g_fWallSmoothMinIndentAngle = GC.getDefineFLOAT("WALL_SMOOTH_MIN_INDENT_ANGLE");
	g_fWallSmoothMaxIndentDepth = GC.getDefineFLOAT("WALL_SMOOTH_MAX_INDENT_DEPTH");
	g_fWallSmoothMaxDip = GC.getDefineFLOAT("WALL_SMOOTH_MAX_DIP");
	g_fWallSmoothMinCornerAngle = GC.getDefineFLOAT("WALL_SMOOTH_MIN_CORNER_ANGLE");
	if (g_fWallSmoothTolerance <= 0.0f)
	{
		smcLog("WallOutlinePatch: WALL_SMOOTH_TOLERANCE <= 0; not installed");
		return;
	}
	WallOutlinePatch patch;
	patch.apply();
	if (g_pfnWallTrace != NULL)
	{
		WallNodePatch nodePatch;	// the outline's frame, for the land checks and the gates
		nodePatch.apply();
	}
	// Gates need the trace hook (they are placed by it). The model is per wall style
	// (wallGateArtFor), with WALL_GATE_ART as the fallback for styles without their own.
	char const* const szGate = GC.getDefineSTRING("WALL_GATE_ART");
	g_fWallGateWidth = GC.getDefineFLOAT("WALL_GATE_WIDTH");
	g_fWallGateOutset = GC.getDefineFLOAT("WALL_GATE_OUTSET");
	g_fWallGateMaxOutset = GC.getDefineFLOAT("WALL_GATE_MAX_OUTSET");
	g_fWallGateRiverClearance = GC.getDefineFLOAT("WALL_GATE_RIVER_CLEARANCE");
	g_fWallGateMaxSkew = GC.getDefineFLOAT("WALL_GATE_MAX_SKEW");
	g_fWallGateOffsetComp = GC.getDefineFLOAT("WALL_GATE_OFFSET_COMP");
	{
		// MOD - RI - Gate Wonder (resolved to a building type on first use)
		char const* const szWonder = GC.getDefineSTRING("WALL_GATE_WONDER");
		g_szWallGateWonder = (szWonder != NULL) ? szWonder : "";
		g_fWallGateWonderRotation = GC.getDefineFLOAT("WALL_GATE_WONDER_ROTATION");
		char const* const szEmpty = GC.getDefineSTRING("WALL_GATE_WONDER_EMPTY_ART");
		g_szWallGateWonderEmptyArt.clear();
		if (szEmpty != NULL && szEmpty[0] != 0)
		{
			if (wallModArtExists(szEmpty))
				g_szWallGateWonderEmptyArt = szEmpty;
			else
				smcLog("WallWonderPatch: WALL_GATE_WONDER_EMPTY_ART %s not found in the mod; the gate stays under the wonder", szEmpty);
		}
	}
	if (g_pfnWallTrace == NULL || g_fWallGateWidth <= 0.0f)
	{
		smcLog("WallGatePatch: off (no trace hook or WALL_GATE_WIDTH <= 0)");
		return;
	}
	g_szWallGateArt.clear();
	if (szGate != NULL && szGate[0] != '\0')
	{
		if (wallModArtExists(szGate))
			g_szWallGateArt = szGate;
		else
			smcLog("WallGatePatch: fallback %s not found in the mod; only styles with their own gate get gates", szGate);
	}
	WallGatePatch gatePatch;
	gatePatch.apply();
	if (g_pfnWallBuildRecords != NULL && !g_szWallGateWonder.empty())
	{
		WallWonderPatch wonderPatch;	// MOD - RI - Gate Wonder: needs the gates
		wonderPatch.apply();
	}
}
// MOD - END - RI - Wall Outline Smoothing


// MOD - START - RI - Aqueduct Same Area
/*	The EXE's aqueduct source picker (V1 FUN_00419C90) scores each plot in range with
	CvPlot::getAqueductSourceWeight, which has no city context, so a city could run its
	aqueduct to a lake/peak/hill across water. AqueductSourcePatch reroutes that single
	call through a cave that also passes the city being laid out: throughout the picker
	EBP points at the {pCity, seed, node} block from FUN_00417D50, so [EBP] is the CvCity*.
	The picker skips any weight <= 0 before its seeded weighted pick. */
static float __stdcall aqueductSourceWeightHook(CvPlot const* pPlot, CvCity const* pCity)
{
	float const fWeight = pPlot->getAqueductSourceWeight();
	if (fWeight <= 0.0f || pCity == NULL || pPlot->area() == pCity->area())
		return fWeight;
	if (pPlot->isLake())
	{
		// A lake is its own area; it is a valid source if it touches the city's landmass
		for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
		{
			CvPlot const* pAdjacentPlot = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), (DirectionTypes)iI);
			if (pAdjacentPlot != NULL && pAdjacentPlot->area() == pCity->area())
				return fWeight;
		}
	}
	return 0.0f;
}

namespace
{
/*	Replaces the 6-byte CALL [import slot] with JMP cave + NOP. Cave (16 bytes):
	  FF 75 00        PUSH [EBP]         ; pCity
	  51              PUSH ECX           ; pPlot (ECX = CvMap::plot result, the thiscall this)
	  B8 imm32        MOV  EAX, aqueductSourceWeightHook
	  FF D0           CALL EAX           ; __stdcall: callee pops both, result in ST0
	  E9 rel32        JMP  site+6        ; back to FST [ESP+0x24]
	EAX/ECX are caller-saved across the original call, and EAX is overwritten by FNSTSW
	right after, so clobbering them is safe. The validated window runs past the compare
	to the [EBP+4] seed load, proving EBP is the seed block in this variant. */
class AqueductSourcePatch : RuntimePatch
{
public:
	void apply() // override
	{
		// Per EXE variant: { CALL site, CvPlot::getAqueductSourceWeight import slot }.
		static const struct { DWORD site, slot; } aVariants[] = {
			{ 0x00419E0A, 0x00BC1B5C },   // V1 (GoG / non-Steam BtS 3.19)
			{ 0x0041A48A, 0x00B7800C },   // V2 (Steam / beta Steam)
		};
		static const byte aPattern[] = {
			0x8B, 0xC8,                         // MOV ECX,EAX (plot)
			0xFF, 0x15, 0x00, 0x00, 0x00, 0x00, // CALL [slot]          <- site
			0xD9, 0x54, 0x24, 0x24,             // FST  [ESP+0x24]
			0xD8, 0x1D, 0x00, 0x00, 0x00, 0x00, // FCOMP [0.0f]
			0xDF, 0xE0,                         // FNSTSW AX
			0xF6, 0xC4, 0x41,                   // TEST AH,0x41
			0x0F, 0x85, 0x00, 0x00, 0x00, 0x00, // JNZ skip (weight <= 0)
			0xDB, 0x44, 0x24, 0x20,             // FILD [ESP+0x20]
			0x8B, 0x45, 0x04,                   // MOV EAX,[EBP+4] (seed)
			0xDB, 0x44, 0x24, 0x10,             // FILD [ESP+0x10]
			0x69, 0xC0, 0xFD, 0x43, 0x03, 0x00  // IMUL EAX,EAX,0x343FD
		};
		static const byte aMask[] = {
			0xFF, 0xFF,
			0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF,
			0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF,
			0xFF, 0xFF, 0xFF,
			0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF,
			0xFF, 0xFF, 0xFF,
			0xFF, 0xFF, 0xFF, 0xFF,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF
		};
		int const iCallOffset = 2;
		int const n = ARRAYSIZE(aPattern);
		for (int i = 0; i < (int)(sizeof(aVariants) / sizeof(aVariants[0])); i++)
		{
			byte* const pSite = reinterpret_cast<byte*>(aVariants[i].site);
			byte* const pStart = pSite - iCallOffset;
			if (!isReadableMem(pStart, n) || !matchBytes(pStart, aPattern, aMask, n) ||
				*reinterpret_cast<DWORD*>(pSite + 2) != aVariants[i].slot)
			{
				continue;
			}
			// MOD - RI - SelfMod shared primitives
			SmcCave cave(32);
			cave.op(0xFF, 0x75, 0x00)	// PUSH [EBP] (pCity)
				.op(0x51)	// PUSH ECX (pPlot)
				.op(0xB8).imm32(reinterpret_cast<DWORD>(&aqueductSourceWeightHook))	// MOV EAX, hook
				.op(0xFF, 0xD0)	// CALL EAX
				.jmp(pSite + 6);	// JMP site+6
			if (!cave.install(pSite, 6))	// CALL [slot] -> JMP cave + NOP
			{
				smcLog("AqueductSourcePatch: cave install FAILED");
				return;
			}
			smcLog("AqueductSourcePatch: V%d CALL at 0x%p -> cave 0x%p", i + 1, pSite, cave.base());
			return;
		}
		smcLog("AqueductSourcePatch: no matching variant; skipped");
	}
};
} // (end of unnamed namespace)

void Civ4BeyondSwordMods::patchAqueductSource()
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	if (m_bAqueductSourcePatched)
		return;
	m_bAqueductSourcePatched = true;
	AqueductSourcePatch patch;
	patch.apply();
}
// MOD - END - RI - Aqueduct Same Area

// MOD - START - RI - Farm growth jitter
/*	The plot LSystem fills a goal's crop budget from a priority heap. The plot priority
	function (V1 FUN_00492290) scores a node as
	  1/d + fPriorityBoost + rand01 * 0.0001
	with d its (corner-blended) distance from the plot origin, so the random term only
	breaks exact distance ties: partly grown farms grow in regular rings. The 0.0001 is a
	float constant shared by 18 instructions, so repoint only this FMUL's operand at our own
	float, set from LSYSTEM_PLOT_PRIORITY_JITTER. Uniform [0, J) jitter of ~0.02 mixes the
	outer rings (1/d gaps ~0.01 there) while keeping the inner ones ordered; a full budget
	still fills every cell. Applies to every plot LSystem; city layouts use another function.
	  C7 44 24 0C 6F 12 83 3A   MOV  [ESP+0xC], 0.001f
	  D8 0D <abs32>             FMUL float [<0.0001f>]   <- operand at +10
	  D9 5C 24 14               FSTP [ESP+0x14] */
static float g_fLSystemPlotJitter = 0.0001f;

namespace
{
class LSystemPlotJitterPatch : RuntimePatch
{
public:
	explicit LSystemPlotJitterPatch(float fJitter) : m_fJitter(fJitter) {}

	void apply() // override
	{
		// Per EXE variant: { MOV site, address of the shared 0.0001f constant }.
		static const struct { DWORD site, constant; } aVariants[] = {
			{ 0x004922E6, 0x00B169B0 },   // V1 (GoG / non-Steam 3.19)
			{ 0x00492506, 0x00AD0FF8 } }; // V2 (Steam)
		static const byte aPrefix[] = { 0xC7, 0x44, 0x24, 0x0C, 0x6F, 0x12, 0x83, 0x3A, 0xD8, 0x0D };
		static const byte aSuffix[] = { 0xD9, 0x5C, 0x24, 0x14 };
		for (int i = 0; i < (int)(sizeof(aVariants) / sizeof(aVariants[0])); i++)
		{
			byte* const pSite = reinterpret_cast<byte*>(aVariants[i].site);
			if (!isReadableMem(pSite, 18)
					|| !matchBytes(pSite, aPrefix, NULL, ARRAYSIZE(aPrefix))
					|| *reinterpret_cast<DWORD*>(pSite + 10) != aVariants[i].constant
					|| !matchBytes(pSite + 14, aSuffix, NULL, ARRAYSIZE(aSuffix)))
				continue;
			float const* pConst = reinterpret_cast<float const*>(aVariants[i].constant);
			if (!isReadableMem(pConst, sizeof(float)) || *pConst < 0.00009f || *pConst > 0.00011f)
				continue;
			if (!unprotectPage(pSite + 10, 4))
			{
				smcLog("LSystemPlotJitterPatch: unprotectPage FAILED");
				return;
			}
			g_fLSystemPlotJitter = m_fJitter;
			*reinterpret_cast<float**>(pSite + 10) = &g_fLSystemPlotJitter;
			FlushInstructionCache(GetCurrentProcess(), pSite + 10, 4);
			smcLog("LSystemPlotJitterPatch: V%d FMUL at 0x%p -> jitter %.4f", i + 1, pSite + 8, m_fJitter);
			return;
		}
		smcLog("LSystemPlotJitterPatch: no matching variant; skipped");
	}

private:
	float m_fJitter;
};
} // (end of unnamed namespace)

void Civ4BeyondSwordMods::patchLSystemPlotJitter()
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	if (m_bLSystemPlotJitterPatched)
		return;
	m_bLSystemPlotJitterPatched = true;
	// <= 0 or a missing define (reads 0) keeps the engine's own tie-break jitter
	float const fJitter = GC.getDefineFLOAT("LSYSTEM_PLOT_PRIORITY_JITTER");
	if (fJitter <= 0.0f)
		return;
	LSystemPlotJitterPatch patch(fJitter);
	patch.apply();
}
// MOD - END - RI - Farm growth jitter

// MOD - START - RI - Farm growth offset
/*	The plot LSystem's doLayout (V1 FUN_00491880) sums a crop budget over the plot's goals:
	a goal's iCropArea if non-zero, else (sum of the plot's yields) x iCropAreaMultiplier.
	The product is linear in yield, so a farm cannot start as just the farmhouse and still
	fill the square at the same yield. This turns the product into
	  max(0, yield x multiplier - LSYSTEM_CROP_AREA_OFFSET)
	for every multiplier goal (farms; corn's x120/x6 goals lose the same constant).
	V1 code around the site (sum loop, then the multiply and the add into the budget):
	  00491c77 33 FF              XOR  EDI,EDI
	  00491c79 FF 15 [A]          CALL [CvGlobals::getInstance]
	  00491c7f 8B C8              MOV  ECX,EAX
	  00491c81 FF 15 [B]          CALL [CvGlobals::getNUM_YIELD_TYPES]
	  00491c87 85 C0              TEST EAX,EAX
	  00491c89 7E 29              JLE  00491cb4
	  00491c8b EB 03              JMP  00491c90       ; + 3 padding bytes
	  00491c90 8B 8D 20 01 00 00  MOV  ECX,[EBP+0x120] ; loop head (plot)
	  00491c96 56                 PUSH ESI
	  00491c97 FF 15 [C]          CALL [CvPlot::getYield]
	  00491c9d 03 F8              ADD  EDI,EAX
	  00491c9f 83 C6 01           ADD  ESI,1
	  00491ca2 FF 15 [A]          CALL [CvGlobals::getInstance]
	  00491ca8 8B C8              MOV  ECX,EAX
	  00491caa FF 15 [B]          CALL [getNUM_YIELD_TYPES]   <- site, JMP cave + NOP
	  00491cb0 3B F0              CMP  ESI,EAX
	  00491cb2 7C DC              JL   00491c90
	  00491cb4 0F AF FB           IMUL EDI,EBX                 ; EBX = multiplier
	  00491cb7 01 7C 24 24        ADD  [ESP+0x24],EDI          ; budget += product
	The IMUL is only 3 bytes and 00491cb7 is a jump target, so the hook replaces the last
	loop-condition CALL instead and the cave redoes CMP/JL/IMUL before the offset. 00491cb4
	stays intact for the JLE path (no yield types, never taken). Cave (32 bytes):
	  FF 15 [B]        CALL [getNUM_YIELD_TYPES]   ; ECX already the CvGlobals instance
	  3B F0            CMP  ESI,EAX
	  0F 8C rel32      JL   loop head
	  0F AF FB         IMUL EDI,EBX
	  81 EF imm32      SUB  EDI,offset
	  7D 02            JGE  +2
	  33 FF            XOR  EDI,EDI
	  E9 rel32         JMP  00491cb7
	EAX keeps the original call's result, as in the unpatched flow. The V2 (Steam) address
	is unknown, so the pattern is searched for in a window around the V1 function; the
	import slots are wildcards, checked for consistency between the two calls of each. */
namespace
{
class LSystemCropAreaOffsetPatch : RuntimePatch
{
public:
	explicit LSystemCropAreaOffsetPatch(int iOffset) : m_iOffset(iOffset) {}

	void apply() // override
	{
		static const byte aPattern[] = {
			0x33, 0xFF,                         //  0 XOR EDI,EDI
			0xFF, 0x15, 0x00, 0x00, 0x00, 0x00, //  2 CALL [A]
			0x8B, 0xC8,                         //  8 MOV ECX,EAX
			0xFF, 0x15, 0x00, 0x00, 0x00, 0x00, // 10 CALL [B]
			0x85, 0xC0,                         // 16 TEST EAX,EAX
			0x7E, 0x29,                         // 18 JLE +0x29
			0xEB, 0x03,                         // 20 JMP +3
			0x00, 0x00, 0x00,                   // 22 padding
			0x8B, 0x8D, 0x20, 0x01, 0x00, 0x00, // 25 MOV ECX,[EBP+0x120]   <- loop head
			0x56,                               // 31 PUSH ESI
			0xFF, 0x15, 0x00, 0x00, 0x00, 0x00, // 32 CALL [CvPlot::getYield]
			0x03, 0xF8,                         // 38 ADD EDI,EAX
			0x83, 0xC6, 0x01,                   // 40 ADD ESI,1
			0xFF, 0x15, 0x00, 0x00, 0x00, 0x00, // 43 CALL [A]
			0x8B, 0xC8,                         // 49 MOV ECX,EAX
			0xFF, 0x15, 0x00, 0x00, 0x00, 0x00, // 51 CALL [B]              <- site
			0x3B, 0xF0,                         // 57 CMP ESI,EAX
			0x7C, 0xDC,                         // 59 JL loop head
			0x0F, 0xAF, 0xFB,                   // 61 IMUL EDI,EBX
			0x01, 0x7C, 0x24, 0x24              // 64 ADD [ESP+0x24],EDI    <- return
		};
		static const byte aMask[] = {
			0xFF, 0xFF,
			0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF,
			0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF,
			0xFF, 0xFF,
			0xFF, 0xFF,
			0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
			0xFF,
			0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF,
			0xFF, 0xFF, 0xFF,
			0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF,
			0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF,
			0xFF, 0xFF,
			0xFF, 0xFF, 0xFF,
			0xFF, 0xFF, 0xFF, 0xFF
		};
		int const n = ARRAYSIZE(aPattern);
		int const iLoopHead = 25;
		int const iSite = 51;
		int const iReturn = 64;
		// V1 site is 0x00491CAA; V2's jitter site sits 0x220 higher, so search both sides.
		DWORD const dwWindowStart = 0x00491000;
		DWORD const dwWindowEnd = 0x00493000;
		if (!isReadableMem(reinterpret_cast<void const*>(dwWindowStart), dwWindowEnd - dwWindowStart))
		{
			smcLog("LSystemCropAreaOffsetPatch: search window unreadable; skipped");
			return;
		}
		byte* pFound = NULL;
		int iHits = 0;
		for (DWORD dw = dwWindowStart; dw + n <= dwWindowEnd; dw++)
		{
			byte* const p = reinterpret_cast<byte*>(dw);
			if (!matchBytes(p, aPattern, aMask, n))
				continue;
			// both getInstance calls and both getNUM_YIELD_TYPES calls must use the same slot
			if (*reinterpret_cast<DWORD*>(p + 4) != *reinterpret_cast<DWORD*>(p + 45) ||
				*reinterpret_cast<DWORD*>(p + 12) != *reinterpret_cast<DWORD*>(p + 53))
			{
				continue;
			}
			pFound = p;
			iHits++;
		}
		if (iHits != 1)
		{
			smcLog("LSystemCropAreaOffsetPatch: %d pattern matches (need 1); skipped", iHits);
			return;
		}
		byte* const pSite = pFound + iSite;
		byte* const pLoopHead = pFound + iLoopHead;
		byte* const pReturn = pFound + iReturn;
		DWORD const dwSlot = *reinterpret_cast<DWORD*>(pSite + 2);
		// MOD - RI - SelfMod shared primitives
		SmcCave cave(64);
		cave.op(0xFF, 0x15).imm32(dwSlot)	// CALL [slot]
			.op(0x3B, 0xF0)	// CMP ESI,EAX
			.op(0x0F, 0x8C).rel(pLoopHead)	// JL loop head
			.op(0x0F, 0xAF, 0xFB)	// IMUL EDI,EBX
			.op(0x81, 0xEF).imm32(static_cast<DWORD>(m_iOffset))	// SUB EDI,offset
			.op(0x7D, 0x02)	// JGE +2
			.op(0x33, 0xFF)	// XOR EDI,EDI
			.jmp(pReturn);	// JMP return
		if (!cave.install(pSite, 6))	// CALL [slot] -> JMP cave + NOP
		{
			smcLog("LSystemCropAreaOffsetPatch: cave install FAILED");
			return;
		}
		smcLog("LSystemCropAreaOffsetPatch: CALL at 0x%p -> cave 0x%p, offset %d", pSite, cave.base(), m_iOffset);
	}

private:
	int m_iOffset;
};
} // (end of unnamed namespace)

void Civ4BeyondSwordMods::patchLSystemCropAreaOffset()
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	if (m_bLSystemCropAreaOffsetPatched)
		return;
	m_bLSystemCropAreaOffsetPatched = true;
	// <= 0 or a missing define (reads 0) keeps the engine's linear budget
	int const iOffset = GC.getDefineINT("LSYSTEM_CROP_AREA_OFFSET");
	if (iOffset <= 0)
		return;
	LSystemCropAreaOffsetPatch patch(iOffset);
	patch.apply();
}
// MOD - END - RI - Farm growth offset

// MOD - START - RI - Plot Indicator Bounds
/*	Off-screen plot indicators (enemy units, the selected unit) are placed by the engine's
	world-to-screen projector, vtable slot +0x50 of the engine object (V1 0x0045B320, V2 +0x800).
	It clamps the point to [0, W] x [165, H - 50], with screen y counting up from the bottom
	(the 165 is skipped in globe view), and only reports a point inside that box as on-screen.
	Those margins fit the vanilla HUD; RI's taller minimap and lower-left block hide arrows.
	1. The FADD [165.0f] / FSUB [50.0f] operands are repointed at our floats (the constants are
	   shared .rdata, so they stay untouched):
	     D9 44 24 48        FLD  [ESP+0x48]      ; low y bound, 0 here
	     D8 05 <abs32>      FADD [165.0f]        <- operand at +6
	     D9 5C 24 48        FSTP [ESP+0x48]
	     8B 44 24 54        MOV  EAX,[ESP+0x54]
	     D9 44 24 44        FLD  [ESP+0x44]      ; high y bound, H here
	     8B 08              MOV  ECX,[EAX]
	     D8 25 <abs32>      FSUB [50.0f]         <- operand at +26
	2. A cave at the start of the on-screen test raises the low bound inside two corner zones,
	   chosen by the unclamped x: x <= left zone's right edge, x >= right zone's left edge.
	   At the site x is in [ESP+0x24], the FPU stack is empty and EAX is free (the FNSTSW at
	   the return overwrites it). The on-screen test and the clamp after it both read
	   [ESP+0x48], so a plot behind a zone counts as off-screen and its arrow clamps above it.
	   Zones are skipped while the bound is 0 (globe view), which is why the DLL keeps
	   g_fPlotIndBottom >= 1.
	     D9 44 24 24        FLD   [ESP+0x24]     <- site, 8 bytes displaced
	     D8 5C 24 3C        FCOMP [ESP+0x3C]
	     DF E0              FNSTSW AX            <- return
	Values come from CvMainInterface via CyGame::setPlotIndicatorBounds; defaults are vanilla. */
static float g_fPlotIndTop = 50.0f;
static float g_fPlotIndBottom = 165.0f;
static float g_fPlotIndLeftZoneRight = -FLT_MAX;	// no x is <= this: zone off
static float g_fPlotIndLeftZoneBottom = 0.0f;
static float g_fPlotIndRightZoneLeft = FLT_MAX;	// no x is >= this: zone off
static float g_fPlotIndRightZoneBottom = 0.0f;

namespace
{
class PlotIndicatorBoundsPatch : RuntimePatch
{
public:
	void apply() // override
	{
		static const byte aBounds[] = {
			0xD9, 0x44, 0x24, 0x48,             //  0 FLD  [ESP+0x48]
			0xD8, 0x05, 0x00, 0x00, 0x00, 0x00, //  4 FADD [165.0f]
			0xD9, 0x5C, 0x24, 0x48,             // 10 FSTP [ESP+0x48]
			0x8B, 0x44, 0x24, 0x54,             // 14 MOV  EAX,[ESP+0x54]
			0xD9, 0x44, 0x24, 0x44,             // 18 FLD  [ESP+0x44]
			0x8B, 0x08,                         // 22 MOV  ECX,[EAX]
			0xD8, 0x25, 0x00, 0x00, 0x00, 0x00, // 24 FSUB [50.0f]
			0x8B, 0x50, 0x04                    // 30 MOV  EDX,[EAX+4]
		};
		static const byte aBoundsMask[] = {
			0xFF, 0xFF, 0xFF, 0xFF,
			0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF,
			0xFF, 0xFF, 0xFF, 0xFF,
			0xFF, 0xFF, 0xFF, 0xFF,
			0xFF, 0xFF,
			0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF
		};
		static const byte aTest[] = {
			0xD9, 0x44, 0x24, 0x24, //  0 FLD   [ESP+0x24]   <- site
			0xD8, 0x5C, 0x24, 0x3C, //  4 FCOMP [ESP+0x3C]
			0xDF, 0xE0,             //  8 FNSTSW AX          <- return
			0xF6, 0xC4, 0x01,       // 10 TEST AH,0x01
			0x75, 0x2D,             // 13 JNZ
			0xD9, 0x44, 0x24, 0x24, // 15 FLD   [ESP+0x24]
			0xD8, 0x5C, 0x24, 0x40, // 19 FCOMP [ESP+0x40]
			0xDF, 0xE0,             // 23 FNSTSW AX
			0xF6, 0xC4, 0x41,       // 25 TEST AH,0x41
			0x7A, 0x1E,             // 28 JP
			0xD9, 0x44, 0x24, 0x28, // 30 FLD   [ESP+0x28]
			0xD8, 0x5C, 0x24, 0x48  // 34 FCOMP [ESP+0x48]
		};
		DWORD const aBoundsKnown[] = { 0x0045B3B5, 0x0045BBB5 };	// V1, V2
		DWORD const aTestKnown[] = { 0x0045B488, 0x0045BC88 };
		char const* szHow = "";
		byte* const pBounds = smcLocate(aBounds, aBoundsMask, ARRAYSIZE(aBounds),
				aBoundsKnown, ARRAYSIZE(aBoundsKnown), 0x4000, &szHow);
		byte* const pTest = smcLocate(aTest, NULL, ARRAYSIZE(aTest),
				aTestKnown, ARRAYSIZE(aTestKnown), 0x4000);
		if (pBounds == NULL || pTest == NULL || pTest - pBounds != 0xD3)
		{
			smcLog("PlotIndicatorBoundsPatch: sites not found (bounds 0x%p, test 0x%p); skipped", pBounds, pTest);
			return;
		}
		float const* const pBottomConst = *reinterpret_cast<float const* const*>(pBounds + 6);
		float const* const pTopConst = *reinterpret_cast<float const* const*>(pBounds + 26);
		if (!isReadableMem(pBottomConst, sizeof(float)) || *pBottomConst != 165.0f ||
			!isReadableMem(pTopConst, sizeof(float)) || *pTopConst != 50.0f)
		{
			smcLog("PlotIndicatorBoundsPatch: margin constants not 165/50; skipped");
			return;
		}
		SmcCave cave(128);
		cave.op(0xD9, 0x44, 0x24, 0x48)	// FLD  [ESP+0x48]
			.op(0xD9, 0xE4)	// FTST
			.op(0xDF, 0xE0)	// FNSTSW AX
			.op(0xDD, 0xD8)	// FSTP ST0
			.op(0xF6, 0xC4, 0x40)	// TEST AH,0x40 (C3: bound == 0, globe view)
			.op(0x75, 0x58);	// JNZ +88 -> past both zones
		emitZone(cave, &g_fPlotIndLeftZoneRight, 0x41, 0x74, &g_fPlotIndLeftZoneBottom);	// x <= edge
		emitZone(cave, &g_fPlotIndRightZoneLeft, 0x01, 0x75, &g_fPlotIndRightZoneBottom);	// x >= edge
		cave.op(0xD9, 0x44, 0x24, 0x24)	// FLD   [ESP+0x24] (displaced)
			.op(0xD8, 0x5C, 0x24, 0x3C)	// FCOMP [ESP+0x3C] (displaced)
			.jmp(pTest + 8);
		if (!cave.install(pTest, 8))
		{
			smcLog("PlotIndicatorBoundsPatch: cave install FAILED");
			return;
		}
		float* const pTop = &g_fPlotIndTop;
		float* const pBottom = &g_fPlotIndBottom;
		if (!smcWriteValue(pBounds + 6, pBottom) || !smcWriteValue(pBounds + 26, pTop))
		{
			smcLog("PlotIndicatorBoundsPatch: margin operand write FAILED (zones only)");
			return;
		}
		smcLog("PlotIndicatorBoundsPatch: %s, bounds 0x%p, test 0x%p -> cave 0x%p", szHow, pBounds, pTest, cave.base());
	}

private:
	/*	44 bytes. If x passes the edge test, low bound = max(low bound, *pHeight).
		bMask/bSkip: 0x41/JZ skips unless x <= edge; 0x01/JNZ skips when x < edge. */
	static void emitZone(SmcCave& cave, float const* pEdge, byte bMask, byte bSkip, float const* pHeight)
	{
		cave.op(0xD9, 0x44, 0x24, 0x24)	// FLD   [ESP+0x24] (x)
			.op(0xD8, 0x1D).imm32(reinterpret_cast<DWORD>(pEdge))	// FCOMP [edge]
			.op(0xDF, 0xE0)	// FNSTSW AX
			.op(0xF6, 0xC4, bMask)	// TEST AH,mask
			.op(bSkip, 0x1B)	// Jcc +27 -> past this zone
			.op(0xD9, 0x05).imm32(reinterpret_cast<DWORD>(pHeight))	// FLD   [height]
			.op(0xD8, 0x5C, 0x24, 0x48)	// FCOMP [ESP+0x48]
			.op(0xDF, 0xE0)	// FNSTSW AX
			.op(0xF6, 0xC4, 0x41)	// TEST AH,0x41 (height <= bound, or NaN)
			.op(0x75, 0x0A)	// JNZ +10
			.op(0xD9, 0x05).imm32(reinterpret_cast<DWORD>(pHeight))	// FLD  [height]
			.op(0xD9, 0x5C, 0x24, 0x48);	// FSTP [ESP+0x48]
	}
};
} // (end of unnamed namespace)

void Civ4BeyondSwordMods::setPlotIndicatorBounds(int iTop, int iBottom, int iLeftZoneRight,
		int iLeftZoneHeight, int iRightZoneLeft, int iRightZoneHeight)
{
	// The engine reads these on every projection, so updates apply on the next frame.
	g_fPlotIndTop = static_cast<float>(std::max(0, iTop));
	// >= 1: the cave takes a 0 low bound for globe view and skips the zones
	g_fPlotIndBottom = static_cast<float>(std::max(1, iBottom));
	g_fPlotIndLeftZoneRight = (iLeftZoneHeight > 0 ? static_cast<float>(iLeftZoneRight) : -FLT_MAX);
	g_fPlotIndLeftZoneBottom = static_cast<float>(std::max(0, iLeftZoneHeight));
	g_fPlotIndRightZoneLeft = (iRightZoneHeight > 0 ? static_cast<float>(iRightZoneLeft) : FLT_MAX);
	g_fPlotIndRightZoneBottom = static_cast<float>(std::max(0, iRightZoneHeight));
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	if (m_bPlotIndicatorBoundsPatched)
		return;
	m_bPlotIndicatorBoundsPatched = true;
	PlotIndicatorBoundsPatch patch;
	patch.apply();
}
// MOD - END - RI - Plot Indicator Bounds


void Civ4BeyondSwordMods::patchFlagArtKey()
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	if (m_bFlagArtKeyPatched)
		return;
	m_bFlagArtKeyPatched = true;
	FlagArtKeyPatch patch;
	patch.apply();
}

// MOD - START - RI - Griot flag badge
void Civ4BeyondSwordMods::patchFlagLeaderBadge()
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	if (m_bFlagLeaderBadgePatched)
		return;
	m_bFlagLeaderBadgePatched = true;
	FlagLeaderBadgePatch patch;
	patch.apply();
	// MOD - START - RI - Flag stack count
	FlagStackCountPatch countPatch;
	countPatch.apply();
	// MOD - END - RI - Flag stack count
}
// MOD - END - RI - Griot flag badge


void Civ4BeyondSwordMods::patchBridgeRouteType()
{
	// MOD - RI - kill switch: skip all runtime memory patches
	if (memoryPatchesDisabled())
		return;
	if (m_bBridgeRouteTypePatched)
		return;
	m_bBridgeRouteTypePatched = true;
	BridgeRouteTypePatch patch;
	patch.apply();
}


/*	WASD camera scroll.  This EXE reads the keyboard via plain Windows
	messages - no DirectInput, no Raw Input, and the scroll does not poll
	GetKeyState/GetAsyncKeyState (all verified at runtime).  So we subclass
	the game window and translate bare W/A/S/D key messages into arrow-key
	messages, upstream of the engine's FInputDevice/scroll plumbing; the
	engine then scrolls natively (smooth) while WASD are held.

	Gated so it never interferes: skipped when any Ctrl/Alt/Shift is held
	(Ctrl+W WorldBuilder, Shift+S, etc. survive) and when an edit widget or
	popup has focus (so W/A/S/D still type into city/save names). */
static WNDPROC g_pOrigWndProc = NULL;

static int wasdToArrowVK(int vk)
{
	switch (vk)
	{
		case 'W': return VK_UP;
		case 'A': return VK_LEFT;
		case 'S': return VK_DOWN;
		case 'D': return VK_RIGHT;
	}
	return 0;
}

static UINT arrowScanCode(int arrowVK)
{
	switch (arrowVK)
	{
		case VK_UP:    return 0x48;
		case VK_DOWN:  return 0x50;
		case VK_LEFT:  return 0x4B;
		case VK_RIGHT: return 0x4D;
	}
	return 0;
}

static bool anyModifierDown()
{
	return ((GetKeyState(VK_CONTROL) & 0x8000) != 0)
		|| ((GetKeyState(VK_MENU)    & 0x8000) != 0)
		|| ((GetKeyState(VK_SHIFT)   & 0x8000) != 0);
}

static bool isChatLogVisible();	// defined with the Turn Log Placement code

static bool uiWantsKeys()   // true => leave WASD alone (text entry / popup)
{
	if (smc::g_bInSaveLoad)
		return true;	// native save/load screen is open
	if (gDLL == NULL)
		return true;
	CvDLLInterfaceIFaceBase* pUI = gDLL->getInterfaceIFace();
	if (pUI == NULL)
		return true;
	return pUI->isFocused() || pUI->isPopupUp() || isChatLogVisible();
}

static LRESULT CALLBACK WASDWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	if (msg == WM_KEYDOWN || msg == WM_KEYUP)
	{
		if (msg == WM_KEYDOWN && wParam == VK_ESCAPE)
		{
			smc::g_bInSaveLoad = false;	// Esc closes the save/load screen
		}
		int arrowVK = wasdToArrowVK((int)wParam);
		if (g_bWASDScrollEnabled && arrowVK != 0 && !anyModifierDown() && !uiWantsKeys())
		{
			LPARAM lp = (lParam & 0x0000FFFF)
					  | ((LPARAM)arrowScanCode(arrowVK) << 16)
					  | ((LPARAM)1 << 24)
					  | (lParam & 0xE0000000);
			return CallWindowProc(g_pOrigWndProc, hWnd, msg, (WPARAM)arrowVK, lp);
		}
	}
	else if (msg == WM_CHAR)
	{
		int c = (int)wParam;
		if (g_bWASDScrollEnabled
				&& (c == 'w' || c == 'a' || c == 's' || c == 'd' ||
					c == 'W' || c == 'A' || c == 'S' || c == 'D')
				&& !anyModifierDown() && !uiWantsKeys())
			return 0;	// swallow the stray char paired with a translated key
	}
	return CallWindowProc(g_pOrigWndProc, hWnd, msg, wParam, lParam);
}

static BOOL CALLBACK findMainWindowProc(HWND hWnd, LPARAM lParam)
{
	DWORD pid = 0;
	GetWindowThreadProcessId(hWnd, &pid);
	if (pid == GetCurrentProcessId() && IsWindowVisible(hWnd)
			&& GetWindow(hWnd, GW_OWNER) == NULL)
	{
		*(HWND*)lParam = hWnd;
		return FALSE;
	}
	return TRUE;
}

void Civ4BeyondSwordMods::patchWASDScroll()
{
	// MOD - RI - kill switch: skip the game-window subclass (WASD scroll)
	if (wasdWindowSubclassDisabled())
		return;
	/*	No one-time latch: this is called from setScreenDimensions, which also
		fires on resolution changes that recreate the game window.  Re-subclass
		whenever the current window isn't already ours - this handles window
		recreation, and the GetWindowLongPtr check prevents a recursive
		self-subclass when called repeatedly on the same window. */
	HWND hWnd = NULL;
	EnumWindows(findMainWindowProc, (LPARAM)&hWnd);
	if (hWnd == NULL)
		hWnd = GetActiveWindow();
	if (hWnd == NULL)
		return;	// window not ready yet; retry on a later setScreenDimensions

	if ((WNDPROC)GetWindowLongPtr(hWnd, GWLP_WNDPROC) == WASDWndProc)
		return;	// already subclassed this window

	WNDPROC pOrig = (WNDPROC)SetWindowLongPtr(hWnd, GWLP_WNDPROC, (LONG_PTR)WASDWndProc);
	if (pOrig == NULL)
	{
		smcLog("WASDScroll: SetWindowLongPtr FAILED (err %lu)", GetLastError());
		return;
	}
	g_pOrigWndProc = pOrig;
	m_bWASDScrollPatched = true;
}


void Civ4BeyondSwordMods::setWarFlagKey(bool bWar)
{
	if (!m_bFlagArtKeyPatched)
		return;
	strcpy(g_flagArtAncient,  bWar ? "ART_UNITGROUP_FLAG_ANCIENT_WAR"  : "ART_UNITGROUP_FLAG_ANCIENT");
	strcpy(g_flagArtMedieval, bWar ? "ART_UNITGROUP_FLAG_MEDIEVAL_WAR" : "ART_UNITGROUP_FLAG_MEDIEVAL");
	strcpy(g_flagArtModern,   bWar ? "ART_UNITGROUP_FLAG_MODERN_WAR"   : "ART_UNITGROUP_FLAG_MODERN");
}


/*	D3D9 runtime hook to sharpen the UI flag-widget rendering — no d3d9.h /	DirectX SDK dependency needed. All vtable slot numbers and constants are from the public D3D9 API spec.

	Problem:
	  Civ4 BtS treats the UI flag widget as a 3D object at a virtual distance. The GPU's automatic mip selection picks mip 1–2 of the 9-mip civ-insignia texture, making the UI flag noticeably blurrier than its source resolution would imply. Stripping mips from the DDS is not an option — the same texture is also sampled by 3D world unit flags, where the full mip chain is needed to avoid shimmer at distance.

	Architecture:
	  1.  setUIFlagKey() (called from Python around the flag-widget render) toggles g_bInUIFlagContext.  First invocation also lazily installs the D3D9 vtable hooks on the live IDirect3DDevice9.
	  2.  HookedDIP (slot 82) intercepts every DrawIndexedPrimitive. For each draw it calls CheckAndInjectFlagDecalBias to decide whether to apply the UI-flag override.
	  3.  Detection has two paths in CheckAndInjectFlagDecalBias:
	        Path A — PS-based.  If the bound pixel shader's CTAB contains the string "DecalSampler", it's FlagPS_11. Currently dormant on the test hardware (the engine falls back to the fixed-function technique and never compiles FlagPS_11), but retained for portability.
	        Path B — fixed-function fingerprint.  If pShader == NULL AND the texture on stage 1 has ≥9 mip levels, we have an insignia draw via the TFlagShader_2TPP_01 technique (FF fallback).
	      Either path must additionally pass the off-screen-RT discriminator: the current render target pointer must NOT equal g_pMainBackBuffer.  The UI flag widget renders to a small off-screen RT (~96x350); 3D world unit flags render directly to the main back buffer.  That RT check (not g_bInUIFlagContext) is what separates UI flag from map flag for path B — the context flag is briefly cleared by the options-close re-read, so relying on it made the flag/model lose their bias after closing the options screen. Lower-left unit/building model preview (its own 304x274 off-screen RT, IsModelPreviewRT) gets the same UI-flag bias.
	  4.  Every DIP/DP gets sampler overrides on stages 0–3 before forwarding
	      to the original call, restored afterwards:
	        - MIPMAPLODBIAS: g_dwLodBiasDefault (LOD_BIAS_DEFAULT) on every draw; g_dwLodBiasUIFlag (LOD_BIAS_UI_FLAG) instead when CheckAndInjectFlagDecalBias returns true. Civ4's automatic mip selection is generally too aggressive, so a mild negative bias sharpens scene-wide and a stronger one sharpens the UI flag.
	        - MINFILTER → anisotropic at g_dwMaxAniso (LOD_ANISOTROPY) on stages whose bound texture has mip levels. Anisotropy reduces the shimmer that the negative bias would otherwise amplify, without rolling back to a coarser mip. 1-mip stages are left untouched (no shimmer, often deliberately point-sampled).
	        - Exception (RI - Terrain Detail Mips): unless RIRENDER__TerrainSharpen is on, stages bound to an RI terrain detail texture (smallest mip marked magenta, see isTerrainDetailTex) get neither bias nor anisotropy, so their hand-smoothed mip chain keeps fine detail to close zoom. Vanilla terrain carries no marker and is treated like everything else.
	      All three values come from BUG options (the in-game Graphics tab) via loadRenderTuning() — read at install and re-read from setUIFlagKey so changes apply on the next HUD redraw. Defaults are -0.3 / -1.2 / 16x; aniso is clamped to the device cap.
	      HookedSSS (slot 69) holds the UI-flag MIPMAPLODBIAS override in place if anything inside origDIP rewrites it (gated by g_bInFlagDraw). NOTE: the analogous protection for the scene-wide bias/aniso on shader (D3DX-effect) draws is not in place; in practice the overrides have held without it.
	  5.  HookedReset (slot 16) re-acquires g_pMainBackBuffer after device resets (resolution change, fullscreen toggle), so the off-screen RT discriminator survives those events.
	  6.  HookedPresent (slot 17) and HookedDP (slot 81) are pure pass-throughs; the slots are patched only so they exist as intercept points if needed in the future.

	Why this design:
	  - Hooking at DrawIndexedPrimitive (not SetPixelShader) because D3DX effects cache the current PS and skip redundant SetPixelShader calls, so a slot-107 hook misses redraws.
	  - Hooking SetSamplerState in addition to writing the bias before origDIP because some rendering paths re-write sampler states inside origDIP (e.g. D3DX effect BeginPass state blocks). HookedSSS catches those overwrites and keeps the bias in place.
	  - Comparing render target pointer rather than dimensions for the UI-widget vs main-RT discriminator because pointer comparison is O(1) and unambiguous; dimension thresholds break at unusual screen resolutions.

	EXE addresses (V1 = GoG/non-Steam BtS 3.19; V2 = Steam/beta Steam):
	  V1: 0x00BCA6F0  NiDX9Renderer* ms_pkRenderer  (confirmed via Ghidra)
	  V2: 0x00B80FE8  NiDX9Renderer* ms_pkRenderer  (located by Ghidra byte-pattern match)
	  Both:  +0x84   IDirect3DDevice9*    (assumed same offset; flag any NULL-device crashes if not)
	Version comes from detectExeVersion(); getD3DDevice() picks the matching singleton address. */
namespace
{
	static const DWORD kD3DSAMP_MAGFILTER         = 5;
	static const DWORD kD3DSAMP_MINFILTER         = 6;
	static const DWORD kD3DSAMP_MIPFILTER         = 7;
	static const DWORD kD3DSAMP_MIPMAPLODBIAS     = 8;	// D3DSAMPLERSTATETYPE
	static const DWORD kD3DSAMP_MAXANISOTROPY     = 10;
	static const DWORD kD3DTEXF_LINEAR            = 2;	// D3DTEXTUREFILTERTYPE
	static const DWORD kD3DTEXF_ANISOTROPIC       = 3;
	/*	Runtime render-tuning values, populated by loadRenderTuning() from BUG options (the in-game Graphics tab; ids RIRENDER__LodBiasDefault / LodBiasUIFlag / Anisotropy):
		  g_dwLodBiasDefault — MIPMAPLODBIAS applied to every DIP/DP
		  g_dwLodBiasUIFlag  — MIPMAPLODBIAS for the UI flag DIP, overrides default
		  g_dwMaxAniso       — MAXANISOTROPY applied to every mipped stage (1 = off)
		Bias is stored as the raw float bit pattern (the form SetSamplerState wants for MIPMAPLODBIAS). Initial 0 == 0.0f == "no bias"; aniso initial 1 == disabled, so before the first read the mod is a pass-through. */
	static DWORD                    g_dwLodBiasDefault       = 0;
	static DWORD                    g_dwLodBiasUIFlag        = 0;
	static DWORD                    g_dwMaxAniso             = 1;
	/*	Device MaxAnisotropy cap, queried once at install. loadRenderTuning() clamps the user's requested level to this; kept separate so re-reads don't have to re-query GetDeviceCaps. */
	static DWORD                    g_dwAnisoCap             = 1;
	// MOD - START - RI - Terrain Detail Mips
	/*	RIRENDER__TerrainSharpen (default off). Off: stages bound to an RI terrain detail texture (isTerrainDetailTex) get no LOD bias and keep the engine's filtering, so their hand-smoothed mip chain shows as authored. On: they are sharpened like everything else. */
	static bool                     g_bTerrainSharpen        = false;
	static std::map<void*, bool>    g_terrainDetailCache;	// texture -> carries the RI marker
	// MOD - END - RI - Terrain Detail Mips
	static const DWORD kNiRendererSingletonV1     = 0x00BCA6F0u;
	static const DWORD kNiRendererSingletonV2     = 0x00B80FE8u;
	/*	Byte offset of the IDirect3DDevice9* field inside the NiDX9Renderer	struct.  Assumed identical between V1 and V2 since both BtS builds ship the same Gamebryo binary; verify by running the mod on V2 — a mismatch shows up as immediate crashes / NULL device on flag widget. */
	static const DWORD kD3DDeviceOffsetInRenderer = 0x84u;

	typedef HRESULT (__stdcall *FN_DrawIndexedPrimitive)(
		void* pDev, DWORD Type, INT BaseVertexIndex,
		UINT MinVertexIndex, UINT NumVertices,
		UINT StartIndex, UINT PrimitiveCount);
	typedef HRESULT (__stdcall *FN_DrawPrimitive)(
		void* pDev, DWORD Type, UINT StartVertex, UINT PrimitiveCount);
	typedef HRESULT (__stdcall *FN_GetTexture      )(void* pDev, DWORD Stage, void** ppTexture);
	typedef HRESULT (__stdcall *FN_GetRenderTarget )(void* pDev, DWORD RenderTargetIndex, void** ppSurface);
	typedef HRESULT (__stdcall *FN_GetBackBuffer   )(void* pDev, UINT iSwapChain, UINT iBackBuffer, DWORD Type, void** ppBackBuffer);
	typedef HRESULT (__stdcall *FN_GetDeviceCaps   )(void* pDev, void* pCaps);
	typedef HRESULT (__stdcall *FN_GetPixelShader  )(void* pDev, void** ppShader);
	typedef HRESULT (__stdcall *FN_SetSamplerState)(void* pDev, DWORD Stage, DWORD Type, DWORD Value);
	typedef HRESULT (__stdcall *FN_GetSamplerState)(void* pDev, DWORD Stage, DWORD Type, DWORD* pValue);
	/*	IDirect3DPixelShader9::GetFunction — COM vtable slot 4 on the shader object. IDirect3DPixelShader9::Release  — COM vtable slot 2. */
	typedef HRESULT (__stdcall *FN_GetPSFunction   )(void* pShader, void* pData, UINT* pSizeOfData);
	typedef ULONG   (__stdcall *FN_PSRelease       )(void* pShader);
	typedef HRESULT (__stdcall *FN_Present         )(void* pDev, const RECT* pSrc, const RECT* pDst, HWND hWnd, const void* pDirty);
	typedef HRESULT (__stdcall *FN_Reset           )(void* pDev, void* pPresentationParameters);
	/*	Culture-border secondary-colour feature: runtime ps_2_0 substitution. */
	typedef HRESULT (__stdcall *FN_CreatePixelShader )(void* pDev, const DWORD* pFunction, void** ppShader);
	typedef HRESULT (__stdcall *FN_SetPixelShader    )(void* pDev, void* pShader);
	typedef HRESULT (__stdcall *FN_D3DXAssembleShader )(const char* pSrc, UINT srcLen, const void* pDefines, void* pInclude, DWORD flags, void** ppShader, void** ppErrorMsgs);
	typedef HRESULT (__stdcall *FN_SetPixelShaderConstantF)(void* pDev, UINT StartReg, const float* pData, UINT Vec4Count);
	typedef HRESULT (__stdcall *FN_GetPixelShaderConstantF)(void* pDev, UINT StartReg, float* pData, UINT Vec4Count);
	typedef HRESULT (__stdcall *FN_SetTexture         )(void* pDev, DWORD Stage, void* pTexture);	// border dots
	typedef HRESULT (__stdcall *FN_D3DXCreateTextureFromFileA)(void* pDev, const char* pSrcFile, void** ppTexture);	// border dots

	static FN_DrawIndexedPrimitive  g_pfnOrigDIP            = NULL;
	static FN_DrawPrimitive         g_pfnOrigDP              = NULL;
	static FN_GetTexture            g_pfnGetTexture          = NULL;
	static FN_GetRenderTarget       g_pfnGetRenderTarget     = NULL;
	static FN_GetBackBuffer         g_pfnGetBackBuffer       = NULL;
	static FN_GetDeviceCaps         g_pfnGetDeviceCaps       = NULL;
	/*	Cached pointer (no refcount held) of the swap chain back buffer surface.  Stable for the device lifetime barring a Reset call. Used to distinguish off-screen RT (UI widget) from main RT (map). */
	static void*                    g_pMainBackBuffer        = NULL;
	static FN_GetPixelShader        g_pfnGetPixelShader      = NULL;
	static FN_CreatePixelShader     g_pfnCreatePixelShader   = NULL;	// border feature
	static FN_SetPixelShader        g_pfnSetPixelShader      = NULL;	// border feature
	static FN_SetPixelShaderConstantF g_pfnSetPSConstF       = NULL;	// border feature
	static FN_GetPixelShaderConstantF g_pfnGetPSConstF       = NULL;	// border feature
	static FN_SetTexture            g_pfnSetTexture          = NULL;	// border dots
	static FN_SetSamplerState       g_pfnSetSamplerState     = NULL;
	static FN_GetSamplerState       g_pfnGetSamplerState     = NULL;
	static FN_Present               g_pfnOrigPresent         = NULL;
	static FN_Reset                 g_pfnOrigReset           = NULL;
	/*	Cached handle of the FlagDecal PS once identified; pointer comparison replaces the full fingerprint scan on every subsequent draw call. */
	static void*                    g_hFlagDecalPS           = NULL;
	static bool                     g_bHooksInstalled        = false;
	/*	Set to true by setUIFlagKey(true) just before addFlagWidgetGFC is called, cleared by setUIFlagKey(false) at the top of the next frame. */
	static bool                     g_bInUIFlagContext       = false;
	/*	Set to true for the duration of a UI flag DIP call so HookedSSS can intercept any BeginPass-triggered MIPMAPLODBIAS reset. */
	static bool                     g_bInFlagDraw            = false;

	// MOD - START - RI - Frame Limiter
	/*	Present-rate cap in fps (0 = off), from RIRENDER__FrameCap via loadRenderTuning(). Uncapped, cheap screens (Dawn of Man, popups over a static map) render at thousands of fps, which makes some GPUs coil-whine. Paced in HookedPresent against QueryPerformanceCounter. */
	static int                      g_iFrameCap              = 0;
	static LONGLONG                 g_llQpcFreq              = 0;	// QueryPerformanceFrequency, cached at install
	static LONGLONG                 g_llNextPresent          = 0;	// QPC deadline for the next Present
	// MOD - END - RI - Frame Limiter
	// MOD - START - RI - Load Pacing
	static bool     g_bLoadPacing         = false;	// between CvGame::reset and the first CvGame::update
	static LONGLONG g_llLoadPacingStart   = 0;		// QPC at beginLoadPacing (0 if hooks not yet installed)
	static int      g_iLoadPacingSkipped  = 0;		// Presents dropped in the current window
	// MOD - END - RI - Load Pacing

	/*	Cache of shader-object pointer -> isFlagDecal, populated lazily. Fires at most once per unique PS handle per game session. */
	static std::map<void*, bool> g_psHandleCache;

	/*	Culture-border secondary-colour feature. At each culture-border draw the hook substitutes our ps_2_0 (g_hBorderTestPS) for the stock ps_1_1: it reproduces the stock two-layer compositing + FOW exactly, then adds the	civ's secondary colour in the selected style (see ensureBorderTestPS). Gated by the BUG master switch g_borderEnabled. */
	static std::map<void*, bool> g_borderPsCache;   // pShader -> isBorderShader (cache)
	static void* g_hBorderTestPS    = NULL;          // our replacement ps_2_0
	static bool  g_bBorderTestTried = false;         // assemble attempted (once)

	/*	Per-game lookup: a civ's primary border colour (quantized RGB) -> its secondary colour (RGBA floats). Built once from PlayerColorInfo. Used	to inject the secondary into spare PS constants c4/c5 for the border dot feature. */
	struct RGBA4 { float c[4]; };
	static std::map<DWORD, RGBA4> g_secByPrimary;
	static bool g_bColorTableBuilt = false;
	/*	Border-style tunables (injected into c6 = {freq, fraction, threshold, style}, c7 = {1/transition, 0.5, blend, dots-bound} and the one-hot style vector c8). Read from BUG options in loadRenderTuning() so they apply live on options-close, no DLL rebuild	or restart.
		  freq       : pattern repetitions along the border texcoord (dots/stripes)
		  fraction   : duty cycle 0..1 (dot/stripe mark size)
		  threshold  : across-border alpha split point (two-tone band; dot line gate)
		  transition : width of the smooth primary<->secondary bleed zone
		  blend      : 0..1, how far the secondary regions go toward the secondary colour (1 = pure secondary, <1 = a primary/secondary mix)
		  style      : 0 = dots on the line, 1 = sandwich line, 2 = diagonal stripes, 3 = diagonal dashes
		g_borderEnabled is the master switch: when false the hook leaves the stock ps_1_1 border shader bound (true vanilla, nothing swapped). */
	static float g_borderDotFreq    = 10.0f;
	static float g_borderDotFrac    = 0.2f;
	static float g_borderThreshold  = 0.5f;
	static float g_borderTransition = 0.1f;		// colour-bleed zone width (shader uses k=1/this)
	static float g_borderBlend      = 1.0f;		// secondary strength: 1 = pure, <1 = mix with primary
	static int   g_borderStyle      = 3;		// default diagonal dashes; 0 = dots, 1 = two-tone band, 2 = diagonal stripes, 3 = diagonal dashes
	static bool  g_borderEnabled    = true;

	/*	True if pShader's compiled bytecode contains szTag — identifies engine
		pixel shaders by a sampler variable name embedded in the D3DX constant
		table (CTAB). Result cached per shader handle in the given map, so each
		unique PS is scanned at most once per session. */
	static bool psBytecodeContainsTag(void* pShader, const char* szTag,
		std::map<void*, bool>& cache)
	{
		if (!pShader) return false;
		std::map<void*, bool>::iterator it = cache.find(pShader);
		if (it != cache.end()) return it->second;

		FN_GetPSFunction pfnGet =
			reinterpret_cast<FN_GetPSFunction>((*(DWORD**)pShader)[4]);
		UINT sz = 0;
		pfnGet(pShader, NULL, &sz);

		bool bResult = false;
		std::vector<BYTE> buf;
		if (sz >= 16)
		{
			buf.resize(sz);
			pfnGet(pShader, &buf[0], &sz);
			UINT const uiTagLen = (UINT)strlen(szTag);
			for (UINT i = 0; i + uiTagLen <= sz; ++i)
			{
				if (memcmp(&buf[i], szTag, uiTagLen) == 0)
				{
					bResult = true;
					break;
				}
			}
		}
		cache[pShader] = bResult;
		return bResult;
	}

	/*	Returns true if pShader is FlagPS_11 from Civ4FlagDecal.fx:
		"DecalSampler" is one of FlagPS_11's sampler variable names; other Civ4
		shaders use different names ("DecalBase", "WaveBase", "TerrainBase0",
		etc.). This path is currently dormant on the test hardware (the engine
		compiles only the fixed-function fallback technique for the flag and
		never compiles FlagPS_11), but kept in place for portability. */
	static bool IsFlagDecalShader(void* pShader)
	{
		return psBytecodeContainsTag(pShader, "DecalSampler", g_psHandleCache);
	}

	/*	Quantize a 0..1 RGB to a 24-bit key for the primary->secondary table. */
	static DWORD quantizeRGB(float r, float g, float b)
	{
		int ri = (int)(r * 255.0f + 0.5f); if (ri < 0) ri = 0; if (ri > 255) ri = 255;
		int gi = (int)(g * 255.0f + 0.5f); if (gi < 0) gi = 0; if (gi > 255) gi = 255;
		int bi = (int)(b * 255.0f + 0.5f); if (bi < 0) bi = 0; if (bi > 255) bi = 255;
		return ((DWORD)ri << 16) | ((DWORD)gi << 8) | (DWORD)bi;
	}

	/*	Border feature: build the primary->secondary colour table once from	PlayerColorInfo. Player colours are unique per game, so keying by the primary RGB is unambiguous. */
	static void buildColorTable()
	{
		if (g_bColorTableBuilt) return;
		g_bColorTableBuilt = true;
		int n = GC.getNumPlayerColorInfos();
		for (int i = 0; i < n; ++i)
		{
			CvPlayerColorInfo& pci = GC.getPlayerColorInfo((PlayerColorTypes)i);
			int ctP = pci.getColorTypePrimary();
			int ctS = pci.getColorTypeSecondary();
			if (ctP < 0 || ctS < 0) continue;
			const NiColorA& cp = GC.getColorInfo((ColorTypes)ctP).getColor();
			const NiColorA& cs = GC.getColorInfo((ColorTypes)ctS).getColor();
			RGBA4 v; v.c[0] = cs.r; v.c[1] = cs.g; v.c[2] = cs.b; v.c[3] = cs.a;
			g_secByPrimary[quantizeRGB(cp.r, cp.g, cp.b)] = v;
		}
	}

	/*	Look up the secondary colour for a given primary (the 4 floats of a	f4BorderColor constant). On miss, passes the primary through UNCHANGED:	this is correct for the engine's "no border on this layer" sentinel	(colour 0,0,0,0) — base*primary keeps alpha 0 so the layer stays invisible and never wins the alpha selection, exactly as stock. Any genuinely-unmapped real colour likewise just renders normally (no secondary), never an artifact. */
	static void lookupSecondary(const float* prim, float* out)
	{
		DWORD key = quantizeRGB(prim[0], prim[1], prim[2]);
		std::map<DWORD, RGBA4>::iterator it = g_secByPrimary.find(key);
		if (it != g_secByPrimary.end())
		{
			out[0] = it->second.c[0]; out[1] = it->second.c[1];
			out[2] = it->second.c[2]; out[3] = it->second.c[3];
		}
		else
		{
			out[0] = prim[0]; out[1] = prim[1]; out[2] = prim[2]; out[3] = prim[3];
		}
	}

	/*	True if pShader is a CultureBorderShader pixel shader (its compiled CTAB contains the sampler name "CultureBorderBase"). Cached per handle. */
	static bool IsBorderShader(void* pShader)
	{
		return psBytecodeContainsTag(pShader, "CultureBorderBase", g_borderPsCache);
	}

	// MOD - START - RI - Border Dots
	/*	Border dots: per-sheet distance-field companions (<sheet>_dots.dds next to the vanilla border sheets in Art/Terrain/Routes/Rivers, baked by the RI border-dots tools). G = along-line distance to the nearest dot centre, alpha = across-line distance; the shader turns them into round, evenly spaced dots. The engine binds the vanilla sheet on s0/s1 (always the same sheet on both), so each companion carries that sheet's alpha fingerprint in its DDS header (dwReserved1: 'RIBD' + FNV-1a of the mip-3 alpha blocks) and the hook binds the matching companion on s3. Loaded once at the first dots-style border draw; MANAGED pool (D3DX default), so they survive device Reset. Vanilla never sees these files: they are only loaded and bound here. */
	static std::map<DWORD, void*> g_borderDotsByHash;		// vanilla alpha fingerprint -> companion texture
	static std::map<void*, void*> g_borderDotsByTex;		// bound vanilla sheet -> companion (NULL = none); cache
	static bool g_bBorderDotsLoaded = false;
	struct RISurfaceDesc { DWORD Format, Type, Usage, Pool, MultiSampleType, MultiSampleQuality; UINT Width, Height; };	// D3DSURFACE_DESC
	struct RILockedRect  { INT Pitch; void* pBits; };																	// D3DLOCKED_RECT

	/*	FNV-1a over the alpha half of every DXT3/DXT5 block of mip level 3 - the same bytes border_fingerprint.py hashes. 0 if pTex is not a lockable DXT3/5 2D texture with more than 3 mips. */
	static DWORD borderAlphaFingerprint(void* pTex)
	{
		DWORD* pVt = *(DWORD**)pTex;
		if (reinterpret_cast<DWORD (__stdcall*)(void*)>(pVt[10])(pTex) != 3)			// GetType: D3DRTYPE_TEXTURE
			return 0;
		const UINT kLevel = 3;
		if (reinterpret_cast<DWORD (__stdcall*)(void*)>(pVt[13])(pTex) <= kLevel)		// GetLevelCount
			return 0;
		RISurfaceDesc d;
		memset(&d, 0, sizeof(d));
		reinterpret_cast<HRESULT (__stdcall*)(void*, UINT, RISurfaceDesc*)>(pVt[17])(pTex, 0, &d);	// GetLevelDesc(0)
		if (d.Format != 0x33545844u /* DXT3 */ && d.Format != 0x35545844u /* DXT5 */)
			return 0;
		RILockedRect lr = { 0, NULL };
		if (reinterpret_cast<HRESULT (__stdcall*)(void*, UINT, RILockedRect*, const RECT*, DWORD)>(pVt[19])(
				pTex, kLevel, &lr, NULL, 0x10 /* D3DLOCK_READONLY */) < 0 || !lr.pBits)		// LockRect
			return 0;
		UINT w = d.Width >> kLevel;  if (w < 1) w = 1;
		UINT h = d.Height >> kLevel; if (h < 1) h = 1;
		UINT bw = (w + 3) / 4, bh = (h + 3) / 4;
		DWORD dwHash = 0x811C9DC5u;
		for (UINT y = 0; y < bh; ++y)
		{
			const BYTE* pRow = (const BYTE*)lr.pBits + y * lr.Pitch;
			for (UINT x = 0; x < bw; ++x)
				for (UINT b = 0; b < 8; ++b)		// alpha half of each 16-byte block
				{ dwHash ^= pRow[x * 16 + b]; dwHash *= 0x01000193u; }
		}
		reinterpret_cast<HRESULT (__stdcall*)(void*, UINT)>(pVt[20])(pTex, kLevel);		// UnlockRect
		return dwHash;
	}

	static void loadBorderDots(void* pDev)
	{
		if (g_bBorderDotsLoaded) return;
		g_bBorderDotsLoaded = true;
		HMODULE hD3DX = GetModuleHandleA("d3dx9_33.dll");
		FN_D3DXCreateTextureFromFileA pCreate = hD3DX ? reinterpret_cast<FN_D3DXCreateTextureFromFileA>(
			GetProcAddress(hD3DX, "D3DXCreateTextureFromFileA")) : NULL;
		char const* pszMod = gDLL->getModName(true);
		if (!pCreate || pszMod == NULL || pszMod[0] == '\0')
		{ smcLog("Border: dots unavailable (no D3DXCreateTextureFromFileA or mod path)"); return; }
		std::string sDir = pszMod;
		char const cLast = sDir[sDir.size() - 1];
		if (cLast != '\\' && cLast != '/')
			sDir += '\\';
		sDir += "Assets\\Art\\Terrain\\Routes\\Rivers\\";
		WIN32_FIND_DATAA fd;
		HANDLE hFind = FindFirstFileA((sDir + "*_dots.dds").c_str(), &fd);
		if (hFind == INVALID_HANDLE_VALUE)
		{ smcLog("Border: no *_dots.dds found"); return; }
		do
		{
			std::string sPath = sDir + fd.cFileName;
			BYTE hdr[40];
			FILE* f = fopen(sPath.c_str(), "rb");
			if (f == NULL) continue;
			size_t nRead = fread(hdr, 1, sizeof(hdr), f);
			fclose(f);
			if (nRead < sizeof(hdr) || memcmp(hdr + 32, "RIBD", 4) != 0) continue;	// not a baked companion
			void* pTex = NULL;
			if (pCreate(pDev, sPath.c_str(), &pTex) >= 0 && pTex)
				g_borderDotsByHash[*(DWORD*)(hdr + 36)] = pTex;
		}
		while (FindNextFileA(hFind, &fd));
		FindClose(hFind);
	}

	/*	Companion dot field for the vanilla sheet the engine has bound, or NULL. Fingerprinted once per texture pointer. */
	static void* borderDotsFor(void* pSheet)
	{
		if (!pSheet) return NULL;
		std::map<void*, void*>::iterator it = g_borderDotsByTex.find(pSheet);
		if (it != g_borderDotsByTex.end()) return it->second;
		std::map<DWORD, void*>::iterator itH = g_borderDotsByHash.find(borderAlphaFingerprint(pSheet));
		void* pDots = (itH != g_borderDotsByHash.end()) ? itH->second : NULL;
		g_borderDotsByTex[pSheet] = pDots;
		return pDots;
	}

	/*	Which of the two mirror-safe dot positions a civ uses (0 = mid-step, 1 = on step boundaries): a hash bit of its primary colour, so neighbours differ about half the time. */
	static float borderDotVariant(const float* prim)
	{
		return ((quantizeRGB(prim[0], prim[1], prim[2]) * 2654435761u) >> 31) ? 1.0f : 0.0f;
	}
	// MOD - END - RI - Border Dots

	// MOD - START - RI - Terrain Detail Mips
	/*	True if pTex is an RI terrain detail texture: the first DXT colour block of its smallest mip is the magenta marker (color0 0xF81F, color1 0, indices 0), written into the *detail.dds files in RealisticTerrain.FPK. Their mip chains are hand-smoothed so fine detail only appears up close; unless RIRENDER__TerrainSharpen is on, applyLodAndAniso leaves them unbiased and unfiltered so that look survives. Vanilla terrain has no marker. Checked once per texture pointer. */
	static bool isTerrainDetailTex(void* pTex)
	{
		std::map<void*, bool>::iterator it = g_terrainDetailCache.find(pTex);
		if (it != g_terrainDetailCache.end()) return it->second;
		bool bMarked = false;
		DWORD* pVt = *(DWORD**)pTex;
		if (reinterpret_cast<DWORD (__stdcall*)(void*)>(pVt[10])(pTex) == 3)			// GetType: D3DRTYPE_TEXTURE
		{
			UINT const nLevels = reinterpret_cast<DWORD (__stdcall*)(void*)>(pVt[13])(pTex);	// GetLevelCount
			RISurfaceDesc d;
			memset(&d, 0, sizeof(d));
			reinterpret_cast<HRESULT (__stdcall*)(void*, UINT, RISurfaceDesc*)>(pVt[17])(pTex, 0, &d);	// GetLevelDesc(0)
			int iColorOfs = -1;		// offset of the colour half of the block
			if (d.Format == 0x31545844u /* DXT1 */)
				iColorOfs = 0;
			else if (d.Format == 0x33545844u /* DXT3 */ || d.Format == 0x35545844u /* DXT5 */)
				iColorOfs = 8;
			if (nLevels > 1 && iColorOfs >= 0)
			{
				RILockedRect lr = { 0, NULL };
				if (reinterpret_cast<HRESULT (__stdcall*)(void*, UINT, RILockedRect*, const RECT*, DWORD)>(pVt[19])(
						pTex, nLevels - 1, &lr, NULL, 0x10 /* D3DLOCK_READONLY */) >= 0 && lr.pBits)	// LockRect
				{
					static const BYTE kMarker[8] = { 0x1F, 0xF8, 0, 0, 0, 0, 0, 0 };
					bMarked = (memcmp((const BYTE*)lr.pBits + iColorOfs, kMarker, 8) == 0);
					reinterpret_cast<HRESULT (__stdcall*)(void*, UINT)>(pVt[20])(pTex, nLevels - 1);	// UnlockRect
				}
			}
		}
		g_terrainDetailCache[pTex] = bMarked;
		return bMarked;
	}
	// MOD - END - RI - Terrain Detail Mips

	/*	The border feature ps_2_0. Faithful stock logic (two layers, pick higher alpha, FOW-modulate) PLUS a selectable primary->secondary pattern. The	chosen layer's primary (c0/c1, engine-set) and the civ's secondary (c4/c5, injected by the hook) are blended by a factor that depends on the active style, then modulated by FOW. Only the COLOUR is blended —	alpha stays = shape*primary so the alpha-0 null-layer sentinel and the alpha-based layer selection match stock exactly (the magenta-artifact lesson). c6 = {freq, fraction, threshold, style}, c7 = {1/transition, 0.5, blend}; the periodic styles add a per-civ phase offset (dot of the primary colour with c22) so adjacent civs' patterns stagger instead of lining up, and the final blend factor is scaled by c7.z so the secondary regions can be a primary/secondary MIX rather than pure secondary:
		  style 0 = round dots on the border line, evenly spaced per border piece, from the baked distance field on s3 (loadBorderDots); no dots when the sheet has no companion field, 
		  1 = sandwich line (primary/secondary/primary across the width: secondary on the alpha PEAK where alpha >= threshold+0.45, primary on both flanks + fill; smooth ramp, uses transition width), 
		  2 = diagonal stripes (periodic mark along u+v), 3 = diagonal dashes (the same world mask gated to the high-alpha line; the pre-distance-field dots look).
		  The on/off choice is the separate g_borderEnabled master switch.
		Each style produces a blend factor t in [0,1] with a SMOOTH boundary (t = saturate(signedDist/transition + 0.5)) so primary and secondary bleed over a tunable transition zone. Styles are computed branchlessly and selected by a dp4 with the one-hot style vector c8 injected by the hook (ps_2_0 has no dynamic flow control). Constraints respected: <=12 temps (r0-r11) and one unique constant register read per instruction (engine c0/c1 + injected c4-c8 are staged into temps before mixing). Built once via D3DXAssembleShader + CreatePixelShader; serves both passes. */
	static void ensureBorderTestPS(void* pDev)
	{
		if (g_bBorderTestTried) return;
		g_bBorderTestTried = true;
		if (!g_pfnCreatePixelShader)
		{ smcLog("Border: no CreatePixelShader ptr"); return; }
		HMODULE hD3DX = GetModuleHandleA("d3dx9_33.dll");
		if (!hD3DX)
		{ smcLog("Border: d3dx9_33.dll not loaded"); return; }
		FN_D3DXAssembleShader pAsm = reinterpret_cast<FN_D3DXAssembleShader>(
			GetProcAddress(hD3DX, "D3DXAssembleShader"));
		if (!pAsm)
		{ smcLog("Border: no D3DXAssembleShader export"); return; }

		static const char kAsm[] =
			"ps_2_0\n"
			// Literal helper constants (def is inline, no engine binding needed):
			//   c20 = {0, 1, 0.45, -} .x/.y = cmp sources (0=primary,1=secondary);
			//                          .z = sandwich cutoff bias added to threshold
			//                          (default 0.5 -> 0.95) so secondary sits on a
			//                          THIN top of the alpha PEAK, primary flanks+fill
			//   c21 = {0.5, 1.5, 2.5, 1}  style-index band edges
			"def c20, 0.0, 1.0, 0.45, 0.0\n"
			"def c21, 0.5, 1.5, 2.5, 1.0\n"
			"def c22, 1.0, 2.3, 5.7, 0.0\n"		// phase weights: per-civ pattern stagger (dot prim.rgb)
			"def c24, 64.0, 0.0, 0.0, 0.0\n"	// .x = world-scale for FOW-based diagonal (t2 varies slowly)
			"def c25, 0.75, 0.000001, 0.0, 0.0\n"	// border dots: .x = 12px across / 16px half-spacing; .y = rsq guard
			"dcl t0\n"							// layer A texcoord
			"dcl t1\n"							// layer B texcoord
			"dcl t2\n"							// FOW texcoord
			"dcl_2d s0\n"						// CultureBorderBase (A)
			"dcl_2d s1\n"						// CultureBorderBase (B)
			"dcl_2d s2\n"						// TerrainFOWar
			"dcl_2d s3\n"						// border dots field (G = along, A = across), bound by the hook
			// --- sample + stock two-layer selection (pick higher-alpha layer) ---
			"texld r0, t0, s0\n"				// baseA  (rgb~white, w=border shape)
			"texld r1, t1, s1\n"				// baseB
			"texld r2, t2, s2\n"				// FOW    (rgb used to modulate)  [persist]
			"mul r3.w, r0.w, c0.w\n"			// alphaA = baseA.w * primA.w
			"mul r4.w, r1.w, c1.w\n"			// alphaB = baseB.w * primB.w
			"add r5.w, r4.w, -r3.w\n"			// sel = alphaB - alphaA  (>=0 => choose B)
			"cmp r10, r5.w, r1, r0\n"			// chosenBase (r10.w = shape alpha) [persist]
			"mov r6, t0\n"						// stage t0 (1 texcoord read per instr)
			"cmp r11, r5.w, t1, r6\n"			// chosen UV (r11.xy)              [persist]
			"mov r6, c0\n"						// stage primA  (1 const read per instr)
			"mov r7, c1\n"						// stage primB
			"cmp r8, r5.w, r7, r6\n"			// chosenPrim (rgba)              [persist]
			"mov r6, c4\n"						// stage secA
			"mov r7, c5\n"						// stage secB
			"cmp r9, r5.w, r7, r6\n"			// chosenSec (rgba)               [persist]
			// c6 = {freq, fraction, threshold, style};  c7 = {k=1/transition, 0.5, -, -}
			// Each style yields t in [0,1] (0=primary, 1=secondary) with a SMOOTH
			// boundary: t = saturate(signedDist * k + 0.5), so the two colours
			// bleed across a transition zone of width ~1/k (the transition-width
			// option). k->large reproduces the old hard edge.
			// --- per-civ phase: decorrelates adjacent civs' patterns ---
			"dp3 r5.x, r8, c22\n"				// per-civ phase = dot(primary.rgb, weights)
			// --- world-space periodic mask from the FOW texcoord (t2): a CONSTANT
			//   direction that is continuous and non-mirrored across tiles (unlike
			//   the per-tile border u+v, whose sprite mirroring flips "/" <-> "\"
			//   and makes both dots and stripes diagonal/inconsistent). Shared by
			//   Diagonal dashes (gated to the line) and Diagonal stripes (whole ribbon). t2
			//   varies slowly, so scale by c24.x before freq; net period =
			//   1/(freq*scale) in FOW units (freq still fine-tunes). ---
			"mov r6, t2\n"						// stage FOW texcoord (1 texcoord read/instr)
			"add r6.x, r6.x, r6.y\n"			// world diagonal coord = t2.x + t2.y
			"mul r6.x, r6.x, c24.x\n"			// * world-scale (compensate slow FOW uv)
			"mul r6.x, r6.x, c6.x\n"			// * freq (fine tune)
			"add r6.x, r6.x, r5.x\n"			// + per-civ phase
			"frc r6.x, r6.x\n"					// p
			"add r6.x, r6.x, -c21.x\n"			// p - 0.5
			"max r6.x, r6.x, -r6.x\n"			// |p-0.5|
			"add r6.x, r6.x, r6.x\n"			// d = 2*|p-0.5|
			"add r6.x, c6.y, -r6.x\n"			// fraction - d  (>0 inside the mark)
			"mad_sat r6.x, r6.x, c7.x, c7.y\n"	// worldMask (shared)  [= t_diag]
			// --- dots: round dots from the baked distance field on s3 (see loadBorderDots).
			//   along (.y) = 0 at variant-A centres, 1 at variant-B centres, in half-spacing units;
			//   across (.w) is scaled into the same units. The civ's variant arrives in the chosen
			//   secondary's .w (c4.w/c5.w); c7.w = 1 when a field is bound for this sheet. ---
			"texld r1, r11, s3\n"				// dots field at the chosen layer's UV
			"add r3.x, c20.y, -r1.y\n"			// 1 - along = distance to a variant-B centre
			"add r3.y, r9.w, -c21.x\n"			// civ's variant - 0.5
			"cmp r1.y, r3.y, r3.x, r1.y\n"		// dAlong for this civ's variant
			"mul r1.w, r1.w, c25.x\n"			// dAcross in half-spacing units
			"mul r1.w, r1.w, r1.w\n"			// dAcross^2
			"mad r1.w, r1.y, r1.y, r1.w\n"		// + dAlong^2
			"add r1.w, r1.w, c25.y\n"			// guard rsq(0)
			"rsq r3.z, r1.w\n"
			"mul r1.w, r1.w, r3.z\n"			// d = distance to the dot centre
			"add r1.w, c6.y, -r1.w\n"			// radius (Fraction option, half-spacings) - d
			"mad_sat r1.x, r1.w, c7.x, c7.y\n"	// t_dots, soft edge over the Transition width
			"mul r4.x, r1.x, c7.w\n"			// t_dots (0 when no field is bound)
			// --- sandwich line: primary / secondary / primary across the width ---
			//   The border alpha is a PEAK (bright line) over a ~0.5 fill, so a
			//   single high cutoff puts secondary on the central peak and primary
			//   on BOTH descending flanks (and the fill) -> primary/secondary/
			//   primary with primary territory. cutoff = threshold + 0.45 (default
			//   0.5 -> 0.95); higher cutoff = narrower central band + wider primary
			//   flanks. Smooth ramp (uses the transition width) to anti-alias the
			//   thin stripe.
			"add r0.x, r10.w, -c6.z\n"			// alpha - threshold
			"add r0.x, r0.x, -c20.z\n"			// - 0.45  => alpha - cutoff
			"mad_sat r4.y, r0.x, c7.x, c7.y\n"	// t_band = sat((alpha-cutoff)*k + 0.5)  (smooth)
			// --- diagonal dashes (style 3): the world mask gated to the crisp high-alpha line ---
			"add r4.w, r10.w, -c6.z\n"			// alpha - threshold
			"cmp r4.w, r4.w, r6.x, c20.x\n"		// t_dash = on the line ? worldMask : 0
			"mov r4.z, r6.x\n"					// t_diag = worldMask over the whole ribbon
			// --- select t for the active style: c8 = one-hot weights injected by the hook ---
			"dp4 r4.z, r4, c8\n"				// t = (t_dots, t_band, t_diag, t_dash) . c8
			"mul r4.z, r4.z, c7.z\n"			// * blend: secondary regions become lerp(prim,sec,blend)
			// --- blend primary<->secondary by t, modulate as stock, keep stock alpha ---
			"lrp r5, r4.z, r9, r8\n"			// lerp(primary, secondary, t)
			"mul r5.xyz, r5, r10\n"				// * base.rgb  (stock multiplies base*color)
			"mul r5.xyz, r5, r2\n"				// * FOW       (rgb = FOW*base*blendedColor)
			"mul r5.w, r10.w, r8.w\n"			// alpha = shape * primary.w  (= stock)
			"mov oC0, r5\n";
		void* pCode = NULL; void* pErr = NULL;
		HRESULT hr = pAsm(kAsm, (UINT)(sizeof(kAsm) - 1), NULL, NULL, 0, &pCode, &pErr);
		if (hr < 0 || !pCode)
		{
			smcLog("Border: D3DXAssembleShader FAILED hr=0x%08lX", (DWORD)hr);
			if (pErr)
			{
				// Log the assembler's error text (ID3DXBuffer::GetBufferPointer = slot 3).
				const char* etxt = reinterpret_cast<const char* (__stdcall*)(void*)>(
					(*(DWORD**)pErr)[3])(pErr);
				char eline[256]; int ei = 0;
				for (int i = 0; etxt && etxt[i] && i < 4000; ++i)
				{
					char c = etxt[i];
					if (c == '\n' || c == '\r')
					{ if (ei > 0) { eline[ei] = 0;
						smcLog("BorderAsmErr: %s", eline); ei = 0; } }
					else if (ei < 255) eline[ei++] = c;
				}
				if (ei > 0) { eline[ei] = 0;
					smcLog("BorderAsmErr: %s", eline); }
				reinterpret_cast<ULONG (__stdcall*)(void*)>((*(DWORD**)pErr)[2])(pErr);
			}
			return;
		}
		// ID3DXBuffer::GetBufferPointer == vtable slot 3.
		const DWORD* pBytes = reinterpret_cast<const DWORD* (__stdcall*)(void*)>(
			(*(DWORD**)pCode)[3])(pCode);
		HRESULT hr2 = g_pfnCreatePixelShader(pDev, pBytes, &g_hBorderTestPS);
		// ID3DXBuffer::Release == slot 2.
		reinterpret_cast<ULONG (__stdcall*)(void*)>((*(DWORD**)pCode)[2])(pCode);
		if (pErr) reinterpret_cast<ULONG (__stdcall*)(void*)>((*(DWORD**)pErr)[2])(pErr);
		if (hr2 < 0)
		{
			g_hBorderTestPS = NULL;
			smcLog("Border: CreatePixelShader FAILED hr=0x%08lX", (DWORD)hr2);
		}
	}

	/*	Core identification — returns true when the caller should apply the MIPMAPLODBIAS override for this draw.

		Two detection paths, evaluated in order:
		  (A) Legacy PS-based.  If a pixel shader is bound and its compiled D3DX constant table contains the string "DecalSampler", treat it as FlagPS_11.  Currently dormant on the test hardware (the engine compiles only fixed-function fallback techniques for the flag and never binds FlagPS_11), retained for portability.
		  (B) Fixed-function fingerprint.  If pShader == NULL and the texture on stage 1 has ≥9 mip levels — this is the TFlagShader_2TPP_01 binding, with the 9-mip DecalTexture insignia on stage 1 (Civ4FlagDecal.fx lines 392-395).
		Path B additionally requires the current RT to be off-screen (not the main back buffer); that RT check is the real UI-vs-map discriminator, so path B does NOT use g_bInUIFlagContext. (It must not: the options-close re-read briefly clears that flag via setUIFlagMode(False), which previously made the flag/model snap to the default bias.)  Only path A still gates on g_bInUIFlagContext, since FlagPS_11 — if ever compiled — matches both UI and 3D-world flag draws. */
	static bool CheckAndInjectFlagDecalBias(void* pDev)
	{
		void* pShader = NULL;
		g_pfnGetPixelShader(pDev, &pShader);

		bool bIsFlag = false;

		if (pShader != NULL)
		{
			// Path (A) — PS-based detection
			if (g_hFlagDecalPS != NULL)
				bIsFlag = (pShader == g_hFlagDecalPS);
			else
			{
				bIsFlag = IsFlagDecalShader(pShader);
				if (bIsFlag) g_hFlagDecalPS = pShader;	// cache; lifetime == device
			}
			/* Release the reference added by GetPixelShader (COM vtable slot 2). */
			reinterpret_cast<FN_PSRelease>((*(DWORD**)pShader)[2])(pShader);
		}
		else if (g_pfnGetTexture)
		{
			// Path (B) — fixed-function fingerprint. NOTE: no longer gated on
			// g_bInUIFlagContext — the off-screen-RT check below is the real
			// UI-vs-map discriminator, and the context flag is briefly cleared
			// by the options-close re-read (setUIFlagMode(False)), which used to
			// make the flag/model snap to the default bias until the HUD set it
			// true again. The 9-mip + off-screen-RT combination is specific.
			void* pTex1 = NULL;
			g_pfnGetTexture(pDev, 1, &pTex1);
			if (pTex1)
			{
				DWORD nLevels = reinterpret_cast<DWORD (__stdcall*)(void*)>(
					(*(DWORD**)pTex1)[13])(pTex1);
				reinterpret_cast<ULONG (__stdcall*)(void*)>(
					(*(DWORD**)pTex1)[2])(pTex1);
				if (nLevels >= 9)
				{
					/*	Texture pattern matches a flag draw. Now confirm this is the off-screen UI widget RT, not the main back buffer (map flag). Without this check, every 3D-world flag draw fires the override while the UI panel stays open. */
					bool bIsMainBB = false;
					if (g_pMainBackBuffer && g_pfnGetRenderTarget)
					{
						void* pCurrentRT = NULL;
						g_pfnGetRenderTarget(pDev, 0, &pCurrentRT);
						if (pCurrentRT)
						{
							bIsMainBB = (pCurrentRT == g_pMainBackBuffer);
							reinterpret_cast<ULONG (__stdcall*)(void*)>(
								(*(DWORD**)pCurrentRT)[2])(pCurrentRT);
						}
					}
					if (bIsMainBB)
					{
						// map-flag draw on the main back buffer: leave it at the
						// engine's natural mip selection (bIsFlag stays false)
					}
					else
					{
						bIsFlag = true;	// off-screen UI flag widget -> apply override
					}
				}
			}
		}

		if (!bIsFlag) return false;

		/*	Path A (FlagPS_11) is dormant on test hardware; if it ever fires it
			matches both UI and 3D-world flag draws using that PS, so still gate
			it on the UI context to avoid biasing map flags. Path B is already
			discriminated by the off-screen-RT check, so it does NOT need the
			context gate (and must not have it — see the path-B note above). */
		if (pShader != NULL && !g_bInUIFlagContext) return false;

		return true;
	}

	/*	Shared by HookedDIP/HookedDP. Sets the LOD bias on stages 0–3, and on
		stages whose bound texture has mip levels (>1) also switches MINFILTER
		to anisotropic at g_dwMaxAniso. Each aniso'd stage's prior MINFILTER /
		MAXANISOTROPY is saved into the caller's arrays so restore writes the
		*exact* original back — guessing a default would soften stages the
		engine deliberately point-sampled (pixel UI, masks). 1-mip textures are
		left untouched: they don't shimmer and are the usual point case. */
	static void applyLodAndAniso(void* pDev, DWORD dwBias,
		DWORD origMin[4], DWORD origAniso[4], bool bAniso[4])
	{
		for (DWORD st = 0; st < 4; ++st)
		{
			DWORD dwStageBias = dwBias;		// MOD - RI - Terrain Detail Mips: per stage
			bAniso[st] = false;
			if (g_pfnGetTexture && (g_dwMaxAniso > 1 || !g_bTerrainSharpen))	// MOD - RI - Terrain Detail Mips: also fetch for the marker check
			{
				void* pTex = NULL;
				g_pfnGetTexture(pDev, st, &pTex);
				if (pTex)
				{
					DWORD nLevels = reinterpret_cast<DWORD (__stdcall*)(void*)>(
						(*(DWORD**)pTex)[13])(pTex);            // GetLevelCount
					// MOD - START - RI - Terrain Detail Mips
					bool bTerrainDetail = !g_bTerrainSharpen && nLevels > 1 && isTerrainDetailTex(pTex);
					// MOD - END - RI - Terrain Detail Mips
					reinterpret_cast<ULONG (__stdcall*)(void*)>(
						(*(DWORD**)pTex)[2])(pTex);             // Release
					if (bTerrainDetail)
						dwStageBias = 0;	// MOD - RI - Terrain Detail Mips: authored mips as-is, engine filtering
					else if (nLevels > 1 && g_dwMaxAniso > 1 && g_pfnGetSamplerState)
					{
						g_pfnGetSamplerState(pDev, st, kD3DSAMP_MINFILTER, &origMin[st]);
						g_pfnGetSamplerState(pDev, st, kD3DSAMP_MAXANISOTROPY, &origAniso[st]);
						g_pfnSetSamplerState(pDev, st, kD3DSAMP_MINFILTER, kD3DTEXF_ANISOTROPIC);
						g_pfnSetSamplerState(pDev, st, kD3DSAMP_MAXANISOTROPY, g_dwMaxAniso);
						bAniso[st] = true;
					}
				}
			}
			g_pfnSetSamplerState(pDev, st, kD3DSAMP_MIPMAPLODBIAS, dwStageBias);
		}
	}

	static void restoreLodAndAniso(void* pDev,
		const DWORD origMin[4], const DWORD origAniso[4], const bool bAniso[4])
	{
		for (DWORD st = 0; st < 4; ++st)
		{
			g_pfnSetSamplerState(pDev, st, kD3DSAMP_MIPMAPLODBIAS, 0);
			if (bAniso[st])
			{
				g_pfnSetSamplerState(pDev, st, kD3DSAMP_MINFILTER, origMin[st]);
				g_pfnSetSamplerState(pDev, st, kD3DSAMP_MAXANISOTROPY, origAniso[st]);
			}
		}
	}

	/*	True if the current render target is the unit/building MODEL PREVIEW
		widget (the rotatable 3D model in the lower-left HUD, added in Python via
		addUnitGraphicGFC "InterfaceUnitModel"). Like the flag widget, it renders
		every frame to its own off-screen render target — empirically 304x274 —
		so its unit textures (full mip chains) get sampled at too coarse a mip
		for that small target and look blurry. We give it the same UI-flag LOD
		bias + anisotropy treatment.

		Identified by the exact off-screen RT size 304x274 (NOT the 96x350 flag
		RT, NOT the 512x512 scratch buffer, NOT the full-screen main back buffer).
		Brittle by choice: if a future RI build resizes the widget this silently
		stops matching — re-find the size with the ModelRecon diagnostic (git
		history) if the corner model ever goes blurry again.

		NOT gated on g_bInUIFlagContext: that flag is briefly cleared by the
		options-close re-read (setUIFlagMode(False)), which would make the model
		snap to the default bias until the HUD set it true again (the same bug the
		flag path had). The exact 304x274 off-screen RT is a specific enough
		discriminator on its own. Cost is bounded: the pRT==main-back-buffer early
		out returns fast for all 3D-scene draws; GetDesc runs only for the rare
		off-screen RTs (flag, model, scratch buffer). */
	static const DWORD kModelPreviewRTWidth  = 304;
	static const DWORD kModelPreviewRTHeight = 274;
	static bool IsModelPreviewRT(void* pDev)
	{
		if (!g_pfnGetRenderTarget) return false;

		void* pRT = NULL;
		g_pfnGetRenderTarget(pDev, 0, &pRT);
		if (!pRT) return false;
		if (pRT == g_pMainBackBuffer)
		{
			reinterpret_cast<ULONG (__stdcall*)(void*)>((*(DWORD**)pRT)[2])(pRT);
			return false;
		}
		DWORD desc[8]; memset(desc, 0, sizeof(desc));
		// IDirect3DSurface9::GetDesc == vtable slot 12; Width/Height at [6]/[7].
		reinterpret_cast<HRESULT (__stdcall*)(void*, void*)>(
			(*(DWORD**)pRT)[12])(pRT, desc);
		reinterpret_cast<ULONG (__stdcall*)(void*)>((*(DWORD**)pRT)[2])(pRT);
		return desc[6] == kModelPreviewRTWidth && desc[7] == kModelPreviewRTHeight;
	}

	/*	DrawIndexedPrimitive hook (slot 82).
		On every DIP: set MIPMAPLODBIAS on stages 0–3 (UI flag / model preview →
		g_dwLodBiasUIFlag, everything else → g_dwLodBiasDefault) and, when
		LOD_ANISOTROPY > 1, switch mipped stages to anisotropic filtering.
		Restored after origDIP. For the UI-flag draw, g_bInFlagDraw is held true
		around origDIP so HookedSSS rewrites any MIPMAPLODBIAS the engine sets
		inside (e.g. D3DX BeginPass). */
	static HRESULT __stdcall HookedDIP(
		void* pDev, DWORD Type, INT BaseVertexIndex,
		UINT MinVertexIndex, UINT NumVertices,
		UINT StartIndex, UINT PrimitiveCount)
	{
		bool bFlagDecal = CheckAndInjectFlagDecalBias(pDev);
		// The lower-left unit/building model preview is also a UI-embedded 3D
		// render (its own 304x274 off-screen RT) whose textures sample too coarse
		// a mip -> blurry, same as the flag. Give it the same UI-flag bias.
		bool bModelPreview = !bFlagDecal && IsModelPreviewRT(pDev);
		bool bUISharpen = bFlagDecal || bModelPreview;

		DWORD origMin[4] = { 0, 0, 0, 0 }, origAniso[4] = { 0, 0, 0, 0 };
		bool  bAniso[4]  = { false, false, false, false };

		if (g_pfnSetSamplerState)
		{
			if (bFlagDecal) g_bInFlagDraw = true;
			applyLodAndAniso(pDev,
				bUISharpen ? g_dwLodBiasUIFlag : g_dwLodBiasDefault,
				origMin, origAniso, bAniso);
		}

		/*	--- ps_2_0 border style swap ---
			For every culture-border draw, swap in our ps_2_0 (ensureBorderTestPS)
			which reproduces the stock compositing and adds the selected
			primary->secondary style. Gated by g_borderEnabled (the BUG master
			switch): when off, the engine's stock ps_1_1 stays bound — true
			vanilla, nothing swapped. The original PS, plus constants c4-c8, are
			saved and restored around origDIP so nothing leaks into other draws. */
		void* pBorderOrig = NULL;
		bool  bBorderSwap = false;
		bool  bSecInjected = false;
		float savedBorderC[20] = { 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,0 };
		void* pDotsBound = NULL;		// MOD - RI - Border Dots: companion bound on s3 for this draw
		void* pSavedTex3 = NULL;
		DWORD savedSS3[5] = { 0, 0, 0, 0, 0 };
		static const DWORD kDotsSS[5] = { 1 /* ADDRESSU */, 2 /* ADDRESSV */, kD3DSAMP_MAGFILTER, kD3DSAMP_MINFILTER, kD3DSAMP_MIPFILTER };
		if (g_pfnGetPixelShader && g_pfnSetPixelShader)
		{
			g_pfnGetPixelShader(pDev, &pBorderOrig);
			if (pBorderOrig && g_borderEnabled && IsBorderShader(pBorderOrig))
			{
				ensureBorderTestPS(pDev);
				if (g_hBorderTestPS)
				{
					// MOD - START - RI - Border Dots
					void* pDots = NULL;
					if (g_borderStyle == 0 && g_pfnGetTexture && g_pfnSetTexture && g_pfnGetSamplerState)
					{
						loadBorderDots(pDev);
						void* pSheet = NULL;
						g_pfnGetTexture(pDev, 0, &pSheet);
						pDots = borderDotsFor(pSheet);
						if (pSheet) reinterpret_cast<ULONG (__stdcall*)(void*)>((*(DWORD**)pSheet)[2])(pSheet);	// Release (GetTexture AddRef'd)
					}
					// MOD - END - RI - Border Dots
					/*	Inject each layer's secondary colour into c4/c5: read the
						engine's primaries from c0/c1, map primary->secondary, save
						the old c4/c5 and write the secondaries. Restored after the
						draw so we never leak c4/c5 into other shaders. */
					if (g_pfnGetPSConstF && g_pfnSetPSConstF)
					{
						float prim[8] = { 0,0,0,0, 0,0,0,0 };
						g_pfnGetPSConstF(pDev, 0, prim, 2);          // c0, c1 (primaries)
						float inj[20];
						lookupSecondary(&prim[0], &inj[0]);          // c4 = secondary A
						lookupSecondary(&prim[4], &inj[4]);          // c5 = secondary B
						inj[3]  = borderDotVariant(&prim[0]);    // c4.w = dot variant A (secondary alpha is unused by the shader)  // MOD - RI - Border Dots
						inj[7]  = borderDotVariant(&prim[4]);    // c5.w = dot variant B
						inj[8]  = g_borderDotFreq;               // c6.x = freq
						inj[9]  = g_borderDotFrac;               // c6.y = fraction
						inj[10] = g_borderThreshold;             // c6.z = across-border split
						inj[11] = (float)g_borderStyle;          // c6.w = style index (unused by the shader; selection is c8)
						float w = g_borderTransition;            // colour-bleed zone width
						if (w < 0.01f) w = 0.01f;                // floor: avoid div-by-0 (near-hard edge)
						inj[12] = 1.0f / w;                      // c7.x = k = 1/transition
						inj[13] = 0.5f;                          // c7.y = ramp centre
						inj[14] = g_borderBlend;                 // c7.z = secondary blend strength
						inj[15] = pDots ? 1.0f : 0.0f;           // c7.w = dot field bound  // MOD - RI - Border Dots
						inj[16] = inj[17] = inj[18] = inj[19] = 0.0f;
						inj[16 + g_borderStyle] = 1.0f;          // c8 = one-hot style weights (dots, sandwich, diagonal, dashes)
						g_pfnGetPSConstF(pDev, 4, savedBorderC, 5);  // save c4-c8
						g_pfnSetPSConstF(pDev, 4, inj, 5);           // inject secondaries + style params
						bSecInjected = true;
					}
					// MOD - START - RI - Border Dots
					if (pDots)
					{
						g_pfnGetTexture(pDev, 3, &pSavedTex3);
						for (int i = 0; i < 5; ++i)
						{
							DWORD v = 0;
							g_pfnGetSamplerState(pDev, 3, kDotsSS[i], &savedSS3[i]);
							g_pfnGetSamplerState(pDev, 0, kDotsSS[i], &v);
							g_pfnSetSamplerState(pDev, 3, kDotsSS[i], v);	// sample like the sheet
						}
						g_pfnSetTexture(pDev, 3, pDots);
						pDotsBound = pDots;
					}
					// MOD - END - RI - Border Dots
					g_pfnSetPixelShader(pDev, g_hBorderTestPS);
					bBorderSwap = true;
				}
			}
		}

		HRESULT hr = g_pfnOrigDIP(pDev, Type, BaseVertexIndex,
			MinVertexIndex, NumVertices, StartIndex, PrimitiveCount);

		if (bBorderSwap)
			g_pfnSetPixelShader(pDev, pBorderOrig);	// restore the engine's PS
		if (bSecInjected)
			g_pfnSetPSConstF(pDev, 4, savedBorderC, 5);	// restore c4-c8
		if (pDotsBound)		// MOD - RI - Border Dots: restore s3
		{
			g_pfnSetTexture(pDev, 3, pSavedTex3);
			for (int i = 0; i < 5; ++i)
				g_pfnSetSamplerState(pDev, 3, kDotsSS[i], savedSS3[i]);
			if (pSavedTex3) reinterpret_cast<ULONG (__stdcall*)(void*)>((*(DWORD**)pSavedTex3)[2])(pSavedTex3);
		}
		if (pBorderOrig)
			reinterpret_cast<FN_PSRelease>((*(DWORD**)pBorderOrig)[2])(pBorderOrig);

		if (g_pfnSetSamplerState)
		{
			if (bFlagDecal)
				g_bInFlagDraw = false;
			restoreLodAndAniso(pDev, origMin, origAniso, bAniso);
		}

		return hr;
	}

	/*	DrawPrimitive hook (slot 81).
		Applies the same LOD-bias + anisotropy overrides as HookedDIP, using
		the default bias (g_dwLodBiasDefault), then restores after origDP.
		Does not run flag detection — flag draws always come through
		DrawIndexedPrimitive (mesh geometry); a future Civ4 path that drew
		flags via DP would just get the default bias, not the UI override. */
	static HRESULT __stdcall HookedDP(
		void* pDev, DWORD Type, UINT StartVertex, UINT PrimitiveCount)
	{
		DWORD origMin[4] = { 0, 0, 0, 0 }, origAniso[4] = { 0, 0, 0, 0 };
		bool  bAniso[4]  = { false, false, false, false };
		if (g_pfnSetSamplerState)
			applyLodAndAniso(pDev, g_dwLodBiasDefault, origMin, origAniso, bAniso);
		HRESULT hr = g_pfnOrigDP(pDev, Type, StartVertex, PrimitiveCount);
		if (g_pfnSetSamplerState)
			restoreLodAndAniso(pDev, origMin, origAniso, bAniso);
		return hr;
	}

	/*	Present hook (slot 17).
		Bias injection happens per-draw in HookedDIP, not here. The only work done here is the frame limiter (RI - Frame Limiter). */
	static HRESULT __stdcall HookedPresent(
		void* pDev,
		const RECT* pSrcRect, const RECT* pDstRect,
		HWND hWnd, const void* pDirty)
	{
		// MOD - START - RI - Frame Limiter
		if (g_llQpcFreq > 0)
		{
			LARGE_INTEGER li;
			QueryPerformanceCounter(&li);
			LONGLONG llNow = li.QuadPart;
			if (g_iFrameCap > 0)
			{
				LONGLONG const llPeriod = g_llQpcFreq / g_iFrameCap;
				// MOD - START - RI - Load Pacing
				/*	During a load the engine Presents between many small steps; sleeping here
					stretched a 5 s load to 60 s. Drop early frames instead: the work runs
					unthrottled and the flip rate stays capped. */
				if (g_bLoadPacing)
				{
					if (llNow < g_llNextPresent)
					{
						++g_iLoadPacingSkipped;
						return 0;	// D3D_OK: frame not shown, the next one overwrites the back buffer
					}
					g_llNextPresent = llNow + llPeriod;
				}
				else
				// MOD - END - RI - Load Pacing
				{
					/*	Wait for this frame's slot: Sleep whole milliseconds until
						about 1 ms before the deadline, then Sleep(0) the remainder.
						timeBeginPeriod(1) (installHooks) keeps Sleep(1) near 1 ms. */
					for (;;)
					{
						LONGLONG const llLeft = g_llNextPresent - llNow;
						if (llLeft <= 0)
							break;
						DWORD const dwMs = (DWORD)(llLeft * 1000 / g_llQpcFreq);
						Sleep(dwMs > 1 ? dwMs - 1 : 0);
						QueryPerformanceCounter(&li);
						llNow = li.QuadPart;
					}
					/*	Keep a steady cadence, but if we fell more than a whole period
						behind (a slow frame), restart from now instead of rushing
						frames to catch up. */
					g_llNextPresent += llPeriod;
					if (g_llNextPresent < llNow)
						g_llNextPresent = llNow + llPeriod;
				}
			}
		}
		// MOD - END - RI - Frame Limiter
		return g_pfnOrigPresent(pDev, pSrcRect, pDstRect, hWnd, pDirty);
	}

	/*	Reset hook (slot 16).
		The swap-chain back buffer surface is destroyed and recreated whenever the device is reset (resolution change, fullscreen toggle, etc.).  Our cached g_pMainBackBuffer pointer becomes stale on Reset and the RT discriminator stops working until we refresh it. Invalidate the cache before forwarding, refresh after success. */
	static HRESULT __stdcall HookedReset(
		void* pDev, void* pPresentationParameters)
	{
		g_pMainBackBuffer = NULL;
		HRESULT hr = g_pfnOrigReset(pDev, pPresentationParameters);
		if (hr >= 0 && g_pfnGetBackBuffer)
		{
			void* pBB = NULL;
			HRESULT hrBB = g_pfnGetBackBuffer(
				pDev, 0, 0, 0 /*D3DBACKBUFFER_TYPE_MONO*/, &pBB);
			if (hrBB >= 0 && pBB != NULL)
			{
				g_pMainBackBuffer = pBB;
				reinterpret_cast<ULONG (__stdcall*)(void*)>(
					(*(DWORD**)pBB)[2])(pBB); // Release our ref
				smcLog("Re-cached main back buffer after Reset: 0x%p", pBB);
			}
		}
		return hr;
	}

	/*	SetSamplerState hook (slot 69).
		While g_bInFlagDraw is set, any in-flight SetSamplerState call on stages 0–3 targeting MIPMAPLODBIAS has its value replaced with g_dwLodBiasUIFlag (LOD_BIAS_UI_FLAG from GlobalDefines, default -1.5f).  Other state types pass through unchanged. */
	static HRESULT __stdcall HookedSSS(
		void* pDev, DWORD Stage, DWORD Type, DWORD Value)
	{
		if (g_bInFlagDraw && Stage <= 3 && Type == kD3DSAMP_MIPMAPLODBIAS)
			Value = g_dwLodBiasUIFlag;
		return g_pfnSetSamplerState(pDev, Stage, Type, Value);
	}

	/*	Queries the device MaxAnisotropy cap into g_dwAnisoCap. Called once
		from installHooks (after g_pfnGetDeviceCaps is cached). GetDeviceCaps
		(vtable slot 7) fills a D3DCAPS9; MaxAnisotropy is at offset 0x6C. The
		cap is clamped to [1,16] so even a wrong offset read can't feed an
		absurd value into SetSamplerState. */
	static void queryAnisoCap(void* pDev)
	{
		DWORD dwCap = 1;
		if (g_pfnGetDeviceCaps)
		{
			BYTE caps[512];
			memset(caps, 0, sizeof(caps));
			if (g_pfnGetDeviceCaps(pDev, caps) >= 0)
				dwCap = *reinterpret_cast<DWORD*>(caps + 0x6C);
		}
		if (dwCap < 1)  dwCap = 1;
		if (dwCap > 16) dwCap = 16;
		g_dwAnisoCap = dwCap;
	}

	/*	Reads the render-tuning INI directly into a key->value map. Used to seed
		loadRenderTuning()'s defaults so the saved values apply even at the
		front-end Civilopedia, where BUG's Python option store isn't initialised
		yet (it gates on CyGame::isFinalInitialized) and getBugOption*() returns
		its default. In-game the live BUG value still wins; this only changes
		what "the default" is when BUG is down.

		Path mirrors BugPath: <My Documents>\My Games\Beyond the Sword\<modName>\
		Settings\Realism Render Config.ini. SHGetFolderPathA is loaded
		dynamically from shell32 (same style as the d3dx9 calls) to avoid adding
		a link dependency. Caveats: the "Beyond the Sword" app-folder is
		hardcoded (matches BugPath's own default; the mod name comes from
		CvModName.py, see getPythonModName), and CvAltRoot root-redirection is not honoured — if the
		INI isn't found, callers fall back to the hardcoded shipping defaults. */
	static void readRenderIni(std::map<CvString, CvString>& out)
	{
		readBugSettingsIni("Realism Render Config.ini", out);
	}

	/*	Reads the render-tuning settings from BUG options and updates the
		cached globals. Cheap arithmetic + a few getBugOption* calls (each a
		Python round-trip — fine here, never in the per-draw path). Called at
		install and re-called from setUIFlagKey so changes apply on the next
		HUD redraw without a restart. The INI is read first and supplies the
		per-option defaults (see readRenderIni) so the saved values still apply
		at the front-end Civilopedia before BUG is initialised.

		Encoding (see Realism Render.xml / the Graphics options tab):
		  RIRENDER__LodBiasDefault : string text → the literal MIPMAPLODBIAS
		  RIRENDER__LodBiasUIFlag  : string text → ditto (UI flag only)
		  (string, not float: a float text-edit float()s every keystroke and
		   throws on the partial "-" of a negative; string + atof is robust)
		  RIRENDER__Anisotropy     : list index 0..4 → {1,2,4,8,16}, capped
		Bias is read as a string and atof'd, so any sign/precision the user
		types works: negative = sharper, positive = blurrier, 0 = engine
		default. Before BUG is up, the INI-seeded defaults apply (readRenderIni);
		absent an INI, the shipping fallbacks -0.3 / -1.2 / 16x. */
	static void loadRenderTuning()
	{
		/*	Read the INI once and use each saved value as the DEFAULT passed to
			getBugOption*(): in-game the live BUG value wins; at the front-end
			Pedia (BUG down) the call no-ops and the INI value is returned. The
			ini[] keys are BUG's INI labels; the hardcoded strings are the
			shipping fallbacks used when the INI (or a key) is absent. */
		std::map<CvString, CvString> ini;
		readRenderIni(ini);
		std::map<CvString, CvString>::iterator e = ini.end();
		#define INI_DEF(key, fallback) \
			(ini.find(key) != e ? ini[key].c_str() : (fallback))

		CvString sDef = getBugOptionSTRING("RIRENDER__LodBiasDefault", INI_DEF("LOD Bias Default", "-0.3"));
		CvString sUI  = getBugOptionSTRING("RIRENDER__LodBiasUIFlag",  INI_DEF("LOD Bias UI Flag", "-1.2"));
		float fDefault = (float)atof(sDef.c_str());
		float fUIFlag  = (float)atof(sUI.c_str());
		memcpy(&g_dwLodBiasDefault, &fDefault, sizeof(DWORD));
		memcpy(&g_dwLodBiasUIFlag,  &fUIFlag,  sizeof(DWORD));

		static const DWORD kAnisoLevels[5] = { 1, 2, 4, 8, 16 };
		int idx = getBugOptionINT("RIRENDER__Anisotropy", atoi(INI_DEF("Anisotropy", "4")));  // list index; 4 = 16x
		if (idx < 0) idx = 0;
		if (idx > 4) idx = 4;
		DWORD dwReq = kAnisoLevels[idx];
		g_dwMaxAniso = (dwReq > g_dwAnisoCap) ? g_dwAnisoCap : dwReq;

		// MOD - START - RI - Terrain Detail Mips
		bool bTerrDef = false;
		if (ini.find("Terrain Sharpen") != e)
			bTerrDef = (ini["Terrain Sharpen"] == "True" || ini["Terrain Sharpen"] == "1");
		g_bTerrainSharpen = getBugOptionBOOL("RIRENDER__TerrainSharpen", bTerrDef);
		// MOD - END - RI - Terrain Detail Mips

		// MOD - START - RI - Frame Limiter
		/*	RIRENDER__FrameCap: list index -> fps cap, 0 = Off. Default index 2 = 60. */
		static const int kFrameCaps[8] = { 0, 30, 60, 90, 120, 144, 165, 240 };
		int iCapIdx = getBugOptionINT("RIRENDER__FrameCap", atoi(INI_DEF("Frame Cap", "2")));
		if (iCapIdx < 0) iCapIdx = 0;
		if (iCapIdx > 7) iCapIdx = 7;
		g_iFrameCap = kFrameCaps[iCapIdx];
		// MOD - END - RI - Frame Limiter

		/*	Border-style options (see Realism Render.xml / the Graphics tab).
			BorderEnabled is the master switch (vanilla vs our ps_2_0); Style is
			a list index 0..2; the floats are string text fields atof'd (string
			not float so a partial "-"/"." while typing never crashes the
			setter). Injected into the border PS as c6/c7 on the next frame. The
			INI stores BorderEnabled as "True"/"False"; map it to a bool default. */
		bool bEnDef = true;
		if (ini.find("Border Enabled") != e)
			bEnDef = (ini["Border Enabled"] == "True" || ini["Border Enabled"] == "1");
		g_borderEnabled = getBugOptionBOOL("RIRENDER__BorderEnabled", bEnDef);
		g_borderStyle   = getBugOptionINT("RIRENDER__BorderStyle", atoi(INI_DEF("Border Style", "3")));
		if (g_borderStyle < 0) g_borderStyle = 0;
		if (g_borderStyle > 3) g_borderStyle = 3;	// 0-3: dots / sandwich / diagonal stripes / diagonal dashes
		CvString sFreq = getBugOptionSTRING("RIRENDER__BorderFreq",       INI_DEF("Border Freq", "10.0"));
		CvString sFrac = getBugOptionSTRING("RIRENDER__BorderFraction",   INI_DEF("Border Fraction", "0.2"));
		CvString sThr  = getBugOptionSTRING("RIRENDER__BorderThreshold",  INI_DEF("Border Threshold", "0.5"));
		CvString sTrn  = getBugOptionSTRING("RIRENDER__BorderTransition", INI_DEF("Border Transition", "0.1"));
		CvString sBln  = getBugOptionSTRING("RIRENDER__BorderBlend",      INI_DEF("Border Blend", "1.0"));
		g_borderDotFreq    = (float)atof(sFreq.c_str());
		g_borderDotFrac    = (float)atof(sFrac.c_str());
		g_borderThreshold  = (float)atof(sThr.c_str());
		g_borderTransition = (float)atof(sTrn.c_str());
		g_borderBlend      = (float)atof(sBln.c_str());
		#undef INI_DEF
	}

	static bool patchSlot(DWORD* pVtbl, int iSlot, void* pfnHook, void** ppOrig)
	{
		DWORD* const pSlot = pVtbl + iSlot;
		/*	Already patched by a previous (partially failed) installHooks
			attempt: keep the original captured back then. Capturing the
			current slot value here would store our own hook as the "original"
			and make the hook call itself — infinite recursion on the next
			draw. */
		if (*pSlot == reinterpret_cast<DWORD>(pfnHook))
			return true;
		DWORD dwOld;
		if (!VirtualProtect(pSlot, sizeof(DWORD), PAGE_EXECUTE_READWRITE, &dwOld))
			return false;
		*ppOrig = reinterpret_cast<void*>(*pSlot);
		*pSlot  = reinterpret_cast<DWORD>(pfnHook);
		VirtualProtect(pSlot, sizeof(DWORD), dwOld, &dwOld);
		FlushInstructionCache(GetCurrentProcess(), pSlot, sizeof(DWORD));
		return true;
	}

	/*	Installs Present (17), DrawIndexedPrimitive (82), and DrawPrimitive (81)
		vtable hooks and caches read-only function pointers. */
	static bool installHooks(void* pDev)
	{
		DWORD* const pVtbl  = *reinterpret_cast<DWORD**>(pDev);
		g_pfnGetTexture       = reinterpret_cast<FN_GetTexture     >(pVtbl[64]);
		g_pfnGetRenderTarget  = reinterpret_cast<FN_GetRenderTarget>(pVtbl[38]);
		g_pfnGetBackBuffer    = reinterpret_cast<FN_GetBackBuffer  >(pVtbl[18]);
		g_pfnGetDeviceCaps    = reinterpret_cast<FN_GetDeviceCaps  >(pVtbl[7]);
		g_pfnGetSamplerState  = reinterpret_cast<FN_GetSamplerState  >(pVtbl[68]);
		/*	g_pfnSetSamplerState is captured by patchSlot(69) below, NOT read
			here: on an installHooks retry after a partial failure, pVtbl[69]
			already holds HookedSSS, and caching that would make HookedSSS
			(and applyLodAndAniso) call itself. */
		g_pfnGetPixelShader   = reinterpret_cast<FN_GetPixelShader   >(pVtbl[108]);
		g_pfnCreatePixelShader = reinterpret_cast<FN_CreatePixelShader>(pVtbl[106]);	// border feature
		g_pfnSetPixelShader    = reinterpret_cast<FN_SetPixelShader   >(pVtbl[107]);	// border feature
		g_pfnSetPSConstF       = reinterpret_cast<FN_SetPixelShaderConstantF>(pVtbl[109]);	// border feature
		g_pfnGetPSConstF       = reinterpret_cast<FN_GetPixelShaderConstantF>(pVtbl[110]);	// border feature
		g_pfnSetTexture        = reinterpret_cast<FN_SetTexture       >(pVtbl[65]);	// border dots
		buildColorTable();	// border feature: primary->secondary lookup

		/*	Query the anisotropy cap (needs the GetDeviceCaps pointer just
			cached), then read the BUG render-tuning options into the globals. */
		queryAnisoCap(pDev);
		loadRenderTuning();

		// MOD - START - RI - Frame Limiter
		if (g_llQpcFreq == 0)	// once, even if installHooks is retried
		{
			/*	1 ms scheduler granularity so the limiter's Sleep() is accurate
				(Windows default is ~15.6 ms). winmm is loaded dynamically, like
				shell32 in readRenderIni, to avoid a link dependency; it is not
				freed, since the period request lasts for the process. */
			HMODULE hWinmm = LoadLibraryA("winmm.dll");
			if (hWinmm)
			{
				typedef UINT (__stdcall *FN_timeBeginPeriod)(UINT);
				FN_timeBeginPeriod pBegin = reinterpret_cast<FN_timeBeginPeriod>(
					GetProcAddress(hWinmm, "timeBeginPeriod"));
				if (pBegin)
					pBegin(1);
			}
			LARGE_INTEGER liFreq;
			if (QueryPerformanceFrequency(&liFreq))
				g_llQpcFreq = liFreq.QuadPart;
		}
		// MOD - END - RI - Frame Limiter

		bool bReset = patchSlot(pVtbl, 16, &HookedReset,
			reinterpret_cast<void**>(&g_pfnOrigReset));
		bool bPresent = patchSlot(pVtbl, 17, &HookedPresent,
			reinterpret_cast<void**>(&g_pfnOrigPresent));
		bool bSSS = patchSlot(pVtbl, 69, &HookedSSS,
			reinterpret_cast<void**>(&g_pfnSetSamplerState));
		bool bDIP = patchSlot(pVtbl, 82, &HookedDIP,
			reinterpret_cast<void**>(&g_pfnOrigDIP));
		bool bDP  = patchSlot(pVtbl, 81, &HookedDP,
			reinterpret_cast<void**>(&g_pfnOrigDP));

		/*	Cache the main swap-chain back buffer pointer so we can distinguish	off-screen RT draws (UI flag widget) from main-RT draws (3D map). We only keep the pointer for comparison; the COM reference is	released immediately so we don't pin the surface. */
		if (g_pfnGetBackBuffer)
		{
			void* pBB = NULL;
			HRESULT hr = g_pfnGetBackBuffer(pDev, 0, 0, 0 /*D3DBACKBUFFER_TYPE_MONO*/, &pBB);
			if (hr >= 0 && pBB != NULL)
			{
				g_pMainBackBuffer = pBB;
				reinterpret_cast<ULONG (__stdcall*)(void*)>(
					(*(DWORD**)pBB)[2])(pBB); // Release our ref
				smcLog("Cached main back buffer pointer: 0x%p", pBB);
			}
		}

		return bReset && bPresent && bSSS && bDIP && bDP;
	}

	static void* getD3DDevice()
	{
		/*	Pick the singleton address for the detected EXE version. On an
			unrecognised variant, don't guess: the V1 address can yield a
			garbage non-NULL pointer and the second dereference crashes. The
			D3D9 hooks then simply stay uninstalled. */
		int const iVersion = detectExeVersion();
		if (iVersion == 0)
			return NULL;
		DWORD const addr = (iVersion == 2)
			? kNiRendererSingletonV2
			: kNiRendererSingletonV1;
		BYTE* pRenderer = *reinterpret_cast<BYTE**>(addr);
		if (pRenderer == NULL)
			return NULL;
		/*	The +0x84 device offset is verified on V1 but only assumed on V2
			(see kD3DDeviceOffsetInRenderer); don't read through it blindly. */
		if (!isReadableMem(pRenderer + kD3DDeviceOffsetInRenderer, sizeof(void*)))
			return NULL;
		return *reinterpret_cast<void**>(pRenderer + kD3DDeviceOffsetInRenderer);
	}
}

// MOD - START - RI - Texture Cache Reset
void smc::clearTextureCaches()
{
	g_terrainDetailCache.clear();
	g_borderDotsByTex.clear();
}
// MOD - END - RI - Texture Cache Reset

// MOD - START - RI - Load Pacing
void smc::beginLoadPacing()
{
	g_bLoadPacing = true;
	g_iLoadPacingSkipped = 0;
	g_llLoadPacingStart = 0;
	if (g_llQpcFreq > 0)
	{
		LARGE_INTEGER li;
		QueryPerformanceCounter(&li);
		g_llLoadPacingStart = li.QuadPart;
	}
}

void smc::endLoadPacing()
{
	if (!g_bLoadPacing)
		return;
	g_bLoadPacing = false;
	if (g_llLoadPacingStart > 0)
	{
		LARGE_INTEGER li;
		QueryPerformanceCounter(&li);
		smcLog("LoadPacing: window closed after %d ms, %d early Presents dropped",
			(int)((li.QuadPart - g_llLoadPacingStart) * 1000 / g_llQpcFreq), g_iLoadPacingSkipped);
	}
}
// MOD - END - RI - Load Pacing


/*	Called from Python around the UI flag widget render to gate the D3D9 hook's UI-flag detection.  On the first call, also installs the D3D9 vtable hooks (done here rather than in patchFlagArtKey() so the device is guaranteed to be live).*/
void Civ4BeyondSwordMods::setUIFlagKey(bool bUI)
{
	g_bInUIFlagContext = bUI;

	/*	Re-read the plot-help BUG options here (HUD redraw / options-close
		cadence) so changes on the General options tab apply live without a
		restart. Independent of the D3D9 hooks below — the width write is a cheap
		CPU byte patch. */
	refreshPlotHelp();

	// MOD - RI - kill switch: skip D3D9 render-hook install / re-read
	if (d3d9RenderHooksDisabled())
		return;

	void* const pDev = getD3DDevice();
	if (!g_bHooksInstalled && pDev != NULL)
	{
		g_bHooksInstalled = installHooks(pDev);	// also queries cap + loads tuning
		smcLog(
			"setUIFlagKey: hooks %s (Reset/Present/SSS/DIP/DP slots 16/17/69/82/81), dev=0x%p",
			g_bHooksInstalled ? "installed" : "FAILED", pDev);
	}
	else if (g_bHooksInstalled)
	{
		/*	Re-read the BUG render-tuning options so changes made in the Graphics options tab apply on the next HUD redraw (which calls	this) without a restart. Three Python reads — negligible at HUD	cadence; the per-draw hot path only ever touches cached globals. */
		loadRenderTuning();
	}
}

// MOD - START - RI - Turn Log Placement
/*	The event/turn log (EXE class CvGTurnLog, Ctrl+Tab) is resizable and movable, and keeps its
	rect for the rest of the session, but the EXE never persists it: every restart brings back the
	stock 400x300-ish window. The DLL now stores the rect itself in
	<My Games>\Beyond the Sword\<modName>\Settings\Realism Window Placement.ini ([TurnLog]).

	EXE facts (V1, from Ghidra + a TurnLogProbe memory dump 2026-10-17):
	  - CvInterface (the DLL's own GC.getInterfacePtr()) holds the main log control at +0x218 and a
	    chat-target twin at +0x21C; toggleTurnLog (FUN_0050b7c0) shows one and hides the other.
	  - Both are GFC controls whose GCtrlPlacement record sits at +0x78: flags, then the Area rect at
	    +0x7C as left, top, right, bottom in screen pixels (the GFC load/save serializers
	    FUN_007ad1a1 / FUN_0079a457 read and write exactly this). Hiding keeps the object and rect.
	  - FUN_00791be3 is the control-level setter behind CyGInterfaceScreen::setPanelSize:
	    __thiscall (x, y, w, h, flags), RET 0x14; setPanelSize passes flags = 4.

	updateTurnLogPlacement() is called before each DLL-side toggle/show of the log and on every game
	save. Per control instance it first restores the stored rect (once - the instance may be
	recreated, e.g. on load), then saves the current rect if it changed. Saving only ever happens
	on an instance we have already restored into, so the stock default can never overwrite the
	user's stored rect. Closing with the window's own X button doesn't reach the DLL; that change
	is picked up at the next toggle or save. */
namespace
{
	int const kTurnLogOffsetInInterface = 0x218; // CvInterface -> main CvGTurnLog
	int const kChatLogOffsetInInterface = 0x21C; // CvInterface -> chat-target twin
	int const kTurnLogAreaOffset = 0x7C;         // GCtrlPlacement Area: left, top, right, bottom
	int const kTurnLogMinWidth = 80;             // CvGTurnLog window descriptor minimum (80x50)
	int const kTurnLogMinHeight = 50;
	char const* const kszWindowPlacementIni = "Realism Window Placement.ini";

	// FUN_00791be3: __thiscall emulated with __fastcall + dummy EDX (see SmcTableLookupFn).
	typedef void (__fastcall *SmcCtrlSetRectFn)(void* pCtrl, void* edxDummy,
			int iX, int iY, int iWidth, int iHeight, int iFlags);

	/*	Finds a byte pattern at its V1 or V2 address, else as the single match in [pStart, pEnd).
		NULL if not found or ambiguous. */
	byte* findUniqueSite(byte* pV1, byte* pV2, byte* pStart, byte* pEnd,
			byte const* aPattern, byte const* aMask, int n)
	{
		if (isReadableMem(pV1, n) && matchBytes(pV1, aPattern, aMask, n))
			return pV1;
		if (isReadableMem(pV2, n) && matchBytes(pV2, aPattern, aMask, n))
			return pV2;
		if (!isReadableMem(pStart, static_cast<SIZE_T>(pEnd - pStart)))
			return NULL;
		byte* pSite = findBytes(pStart, pEnd, aPattern, aMask, n);
		if (pSite != NULL && findBytes(pSite + 1, pEnd, aPattern, aMask, n) != NULL)
			return NULL;
		return pSite;
	}

	/*	Locates the setter and confirms the +0x218 interface offset (via toggleTurnLog's own
		MOV ECX,[ESI+0x218]) once per process. NULL = feature off for this EXE. */
	SmcCtrlSetRectFn getTurnLogSetRect()
	{
		static bool s_bDone = false;
		static SmcCtrlSetRectFn s_pfn = NULL;
		if (s_bDone)
			return s_pfn;
		s_bDone = true;
		if (memoryPatchesDisabled())
			return NULL;

		static const byte aSetRect[] = {
			0x55, 0x8B, 0xEC,                         // PUSH EBP; MOV EBP,ESP
			0x8B, 0x45, 0x18,                         // MOV EAX,[EBP+0x18]  (flags)
			0x25, 0xFF, 0xFF, 0x70, 0x00,             // AND EAX,0x0070FFFF
			0x0D, 0x00, 0x00, 0x01, 0x00,             // OR  EAX,0x00010000
			0x50, 0xFF, 0x75, 0x14, 0xFF, 0x75, 0x10, // PUSH EAX; PUSH h; PUSH w
			0xFF, 0x75, 0x0C, 0xFF, 0x75, 0x08,       // PUSH y; PUSH x
			0xE8, 0x00, 0x00, 0x00, 0x00,             // CALL FUN_007ae5ee
			0x5D, 0xC2, 0x14, 0x00                    // POP EBP; RET 0x14
		};
		static const byte aSetRectMask[] = {
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
			0xFF, 0x00, 0x00, 0x00, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF
		};
		static const byte aToggle[] = {
			0x8B, 0x8E, 0x18, 0x02, 0x00, 0x00,       // MOV ECX,[ESI+0x218]
			0x85, 0xC9, 0x74, 0x00,                   // TEST ECX,ECX; JZ
			0x8B, 0x41, 0x24, 0x83, 0xC1, 0x24, 0x53, // MOV EAX,[ECX+0x24]; ADD ECX,0x24; PUSH EBX
			0xFF, 0x90, 0xA8, 0x00, 0x00, 0x00        // CALL [EAX+0xA8]  (isVisible)
		};
		static const byte aToggleMask[] = {
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
			0xFF, 0xFF, 0xFF, 0x00,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
			0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF
		};
		// V1 / V2 sites: setter 0x00791BE3 / 0x00791348, toggle 0x0050B7C3 / 0x0050BB43.
		byte* pSetRect = findUniqueSite(reinterpret_cast<byte*>(0x00791BE3),
				reinterpret_cast<byte*>(0x00791348),
				reinterpret_cast<byte*>(0x00700000), reinterpret_cast<byte*>(0x00880000),
				aSetRect, aSetRectMask, ARRAYSIZE(aSetRect));
		byte* pToggle = findUniqueSite(reinterpret_cast<byte*>(0x0050B7C3),
				reinterpret_cast<byte*>(0x0050BB43),
				reinterpret_cast<byte*>(0x00480000), reinterpret_cast<byte*>(0x00580000),
				aToggle, aToggleMask, ARRAYSIZE(aToggle));

		smcLog("TurnLogPlacement: setter %p, toggle %p -> %s", pSetRect, pToggle,
				(pSetRect != NULL && pToggle != NULL) ? "enabled" : "DISABLED");
		if (pSetRect != NULL && pToggle != NULL)
			s_pfn = reinterpret_cast<SmcCtrlSetRectFn>(pSetRect);
		return s_pfn;
	}

	byte* getTurnLogCtrl(int iOffsetInInterface)
	{
		byte* pInterface = reinterpret_cast<byte*>(GC.getInterfacePtr());
		if (pInterface == NULL || !isReadableMem(pInterface + iOffsetInInterface, sizeof(void*)))
			return NULL;
		byte* pCtrl = *reinterpret_cast<byte**>(pInterface + iOffsetInInterface);
		if (pCtrl == NULL || !isReadableMem(pCtrl, kTurnLogAreaOffset + 4 * sizeof(int)))
			return NULL;
		return pCtrl;
	}

	bool isSaneTurnLogRect(int const* aiRect)
	{
		int const iWidth = aiRect[2] - aiRect[0];
		int const iHeight = aiRect[3] - aiRect[1];
		return iWidth >= kTurnLogMinWidth && iHeight >= kTurnLogMinHeight
				&& iWidth <= 16384 && iHeight <= 16384
				&& aiRect[0] > -16384 && aiRect[1] > -16384;
	}

	bool getWindowPlacementIniPath(char* szPath, int iCap)
	{
		return getRealismSettingsPath(kszWindowPlacementIni, szPath, iCap);
	}

	char const* const kaszRectKeys[4] = { "Left", "Top", "Right", "Bottom" };

	bool readStoredTurnLogRect(int* aiRect)
	{
		char szPath[MAX_PATH * 2];
		if (!getWindowPlacementIniPath(szPath, sizeof(szPath)))
			return false;
		for (int i = 0; i < 4; i++)
		{
			aiRect[i] = (int)GetPrivateProfileIntA("TurnLog", kaszRectKeys[i], -100000, szPath);
			if (aiRect[i] == -100000)
				return false;
		}
		return isSaneTurnLogRect(aiRect);
	}

	void writeStoredTurnLogRect(int const* aiRect)
	{
		char szPath[MAX_PATH * 2];
		if (!getWindowPlacementIniPath(szPath, sizeof(szPath)))
			return;
		for (int i = 0; i < 4; i++)
		{
			char szValue[16];
			sprintf(szValue, "%d", aiRect[i]);
			WritePrivateProfileStringA("TurnLog", kaszRectKeys[i], szValue, szPath);
		}
	}

	/*	Moves/resizes one log control to aiRect, clamped onto the current screen. */
	void applyTurnLogRect(SmcCtrlSetRectFn pfnSetRect, byte* pCtrl, int const* aiRect)
	{
		int iX = aiRect[0];
		int iY = aiRect[1];
		int iWidth = aiRect[2] - aiRect[0];
		int iHeight = aiRect[3] - aiRect[1];
		int const iScreenWidth = GC.getGameINLINE().getScreenWidth();
		int const iScreenHeight = GC.getGameINLINE().getScreenHeight();
		if (iScreenWidth > 0 && iScreenHeight > 0)
		{
			iWidth = std::min(iWidth, iScreenWidth);
			iHeight = std::min(iHeight, iScreenHeight);
			iX = std::max(0, std::min(iX, iScreenWidth - iWidth));
			iY = std::max(0, std::min(iY, iScreenHeight - iHeight));
		}
		__try
		{
			pfnSetRect(pCtrl, NULL, iX, iY, iWidth, iHeight, 4);
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
			smcLog("applyTurnLogRect: setter raised an exception");
		}
	}
}

void smc::updateTurnLogPlacement()
{
	static byte* s_apRestoredCtrl[2] = { NULL, NULL };
	static int s_aiStored[4] = { 0, 0, 0, 0 };
	static bool s_bStoredRead = false;
	static bool s_bStoredValid = false;

	SmcCtrlSetRectFn const pfnSetRect = getTurnLogSetRect();
	if (pfnSetRect == NULL)
		return;

	if (!s_bStoredRead)
	{
		s_bStoredRead = true;
		s_bStoredValid = readStoredTurnLogRect(s_aiStored);
	}

	int const aiOffsets[2] = { kTurnLogOffsetInInterface, kChatLogOffsetInInterface };
	byte* apCtrl[2];
	for (int i = 0; i < 2; i++)
	{
		apCtrl[i] = getTurnLogCtrl(aiOffsets[i]);
		if (apCtrl[i] != NULL && apCtrl[i] != s_apRestoredCtrl[i])
		{
			s_apRestoredCtrl[i] = apCtrl[i];
			if (s_bStoredValid)
				applyTurnLogRect(pfnSetRect, apCtrl[i], s_aiStored);
		}
	}

	// Save whichever log the user changed (main first); both share the one stored rect.
	for (int i = 0; i < 2; i++)
	{
		if (apCtrl[i] == NULL)
			continue;
		int const* aiArea = reinterpret_cast<int const*>(apCtrl[i] + kTurnLogAreaOffset);
		if (!isSaneTurnLogRect(aiArea))
			continue;
		if (s_bStoredValid && aiArea[0] == s_aiStored[0] && aiArea[1] == s_aiStored[1]
				&& aiArea[2] == s_aiStored[2] && aiArea[3] == s_aiStored[3])
		{
			continue;
		}
		for (int j = 0; j < 4; j++)
			s_aiStored[j] = aiArea[j];
		s_bStoredValid = true;
		writeStoredTurnLogRect(s_aiStored);
		break;
	}
}
// MOD - END - RI - Turn Log Placement

// MOD - START - RI - WASD Scroll
/*	True while the multiplayer chat window is shown (uiWantsKeys gate). Same virtual call
	that toggleTurnLog makes on the main log: this = ctrl+0x24, vtable slot +0xA8. Reads the
	live state, so any way of closing the window lets WASD scrolling resume. */
static bool isChatLogVisible()
{
	if (getTurnLogSetRect() == NULL)
		return false;	// EXE layout not confirmed
	byte* pCtrl = getTurnLogCtrl(kChatLogOffsetInInterface);
	if (pCtrl == NULL)
		return false;
	typedef bool (__fastcall *SmcIsVisibleFn)(void* pThis, void* edxDummy);
	__try
	{
		byte* pThis = pCtrl + 0x24;
		byte* pVTable = *reinterpret_cast<byte**>(pThis);
		return (*reinterpret_cast<SmcIsVisibleFn*>(pVTable + 0xA8))(pThis, NULL);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return false;
	}
}
// MOD - END - RI - WASD Scroll

#endif // OPENCIV4
