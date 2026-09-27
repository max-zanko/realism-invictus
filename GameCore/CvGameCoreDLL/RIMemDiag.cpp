// MOD - START - RI - Memory diagnostics
/*	See RIMemDiag.h. Everything here is read-only inspection of the process
	(VirtualQuery, GetProcessMemoryInfo, heap queries); the only thing that
	modifies the EXE's behaviour is the optional D3D9 resource hook install,
	which lives in SelfMod.cpp next to the other device-vtable hooks. */
#include "CvGameCoreDLL.h"
#include "RIMemDiag.h"
#include "SelfMod.h"
#include "CvReplayMessage.h"
#include "CvTalkingHeadMessage.h"
#include "CvUnitAI.h"
#include "CvCityAI.h"
#include "CvSelectionGroupAI.h"
#include "CvPlotGroup.h"
#include <psapi.h>
#include <string>

namespace
{
	const char* const kLogFile = "RI_Memory.log";

	int   g_iLevel             = -1;	// cached RI_MEMORY_DIAG; -1 = not read yet
	bool  g_bInAutoSave        = false;
	bool  g_bPendingAfterSave  = false;
	bool  g_bPendingAfterLoad  = false;
	DWORD g_dwStartTick        = 0;
	DWORD g_dwMinLargestFreeMB = 0xFFFFFFFFu;
	DWORD g_dwLastSampleTick   = 0;
	int   g_iIntervalSec       = 0;	// RI_MEMORY_DIAG_INTERVAL_SEC; 0 = no timed snapshots

	DWORD toMB(unsigned __int64 uiBytes)
	{
		return (DWORD)(uiBytes >> 20);
	}

	struct AddressSpaceStats
	{
		unsigned __int64 uiTotal;
		unsigned __int64 uiFree;
		unsigned __int64 uiReserved;
		unsigned __int64 uiCommitPrivate;
		unsigned __int64 uiCommitMapped;
		unsigned __int64 uiCommitImage;
		unsigned __int64 uiLargestFree;
		int iFreeBlocks16MB;
		int iFreeBlocks64MB;
	};

	void walkAddressSpace(AddressSpaceStats& s)
	{
		memset(&s, 0, sizeof(s));
		SYSTEM_INFO si;
		GetSystemInfo(&si);
		BYTE* p = static_cast<BYTE*>(si.lpMinimumApplicationAddress);
		BYTE* const pEnd = static_cast<BYTE*>(si.lpMaximumApplicationAddress);
		MEMORY_BASIC_INFORMATION mbi;
		while (p < pEnd && VirtualQuery(p, &mbi, sizeof(mbi)) == sizeof(mbi))
		{
			unsigned __int64 const uiSize = mbi.RegionSize;
			s.uiTotal += uiSize;
			if (mbi.State == MEM_FREE)
			{
				s.uiFree += uiSize;
				if (uiSize > s.uiLargestFree)
					s.uiLargestFree = uiSize;
				if (uiSize >= ((unsigned __int64)16 << 20))
					s.iFreeBlocks16MB++;
				if (uiSize >= ((unsigned __int64)64 << 20))
					s.iFreeBlocks64MB++;
			}
			else if (mbi.State == MEM_RESERVE)
				s.uiReserved += uiSize;
			else if (mbi.Type == MEM_IMAGE)
				s.uiCommitImage += uiSize;
			else if (mbi.Type == MEM_MAPPED)
				s.uiCommitMapped += uiSize;
			else
				s.uiCommitPrivate += uiSize;
			BYTE* const pNext = static_cast<BYTE*>(mbi.BaseAddress) + mbi.RegionSize;
			if (pNext <= p)	// wrapped at the top of the address space
				break;
			p = pNext;
		}
	}

	/*	HeapQueryInformation is resolved at runtime rather than through the SDK
		declaration, so the build does not depend on the _WIN32_WINNT level. */
	typedef BOOL (WINAPI *FN_HeapQueryInformation)(HANDLE, int, PVOID, SIZE_T, PSIZE_T);
	typedef BOOL (WINAPI *FN_IsWow64Process)(HANDLE, PBOOL);
	typedef INT_PTR (__cdecl *FN_get_heap_handle)();

	/*	One line listing every process heap with its front-end type
		(HeapCompatibilityInformation: 0 = standard, 1 = look-aside, 2 = LFH).
		Answers whether enabling the low-fragmentation heap could change anything. */
	void logHeaps(const char* szWhere)
	{
		FN_HeapQueryInformation const pfnQuery = reinterpret_cast<FN_HeapQueryInformation>(
				GetProcAddress(GetModuleHandleA("kernel32.dll"), "HeapQueryInformation"));
		HANDLE const hProcessHeap = GetProcessHeap();
		HANDLE hCrtHeap = NULL;
		HMODULE const hCrt = GetModuleHandleA("msvcr71.dll");
		if (hCrt != NULL)
		{
			FN_get_heap_handle const pfnCrt = reinterpret_cast<FN_get_heap_handle>(
					GetProcAddress(hCrt, "_get_heap_handle"));
			if (pfnCrt != NULL)
				hCrtHeap = reinterpret_cast<HANDLE>(pfnCrt());
		}

		std::vector<HANDLE> aHeaps(256);
		DWORD uiNumHeaps = GetProcessHeaps((DWORD)aHeaps.size(), &aHeaps[0]);
		bool const bTruncated = (uiNumHeaps > aHeaps.size());
		if (bTruncated)
			uiNumHeaps = (DWORD)aHeaps.size();

		std::string szLine;
		char szItem[96];
		sprintf(szItem, "heaps %s: %u%s%s |", szWhere, uiNumHeaps,
				bTruncated ? "+ (truncated)" : "",
				hCrtHeap == NULL ? " (msvcr71 heap handle unavailable)" : "");
		szLine += szItem;
		int iLFH = 0;
		for (DWORD i = 0; i < uiNumHeaps; i++)
		{
			ULONG ulCompat = 99;
			if (pfnQuery == NULL ||
				!pfnQuery(aHeaps[i], 0 /*HeapCompatibilityInformation*/, &ulCompat, sizeof(ulCompat), NULL))
			{
				ulCompat = 99;
			}
			if (ulCompat == 2)
				iLFH++;
			sprintf(szItem, " %p=%s%s", aHeaps[i],
					ulCompat == 0 ? "std" : ulCompat == 1 ? "LAL" : ulCompat == 2 ? "LFH" : "?",
					aHeaps[i] == hProcessHeap ? "(process)" : aHeaps[i] == hCrtHeap ? "(crt)" : "");
			szLine += szItem;
		}
		sprintf(szItem, " | %d of %u LFH", iLFH, uiNumHeaps);
		szLine += szItem;
		gDLL->logMsg(kLogFile, szLine.c_str());
	}

	void logHeader()
	{
		HMODULE const hExe = GetModuleHandle(NULL);
		IMAGE_DOS_HEADER const* const pDos = reinterpret_cast<IMAGE_DOS_HEADER const*>(hExe);
		IMAGE_NT_HEADERS const* const pNt = reinterpret_cast<IMAGE_NT_HEADERS const*>(
				reinterpret_cast<BYTE const*>(hExe) + pDos->e_lfanew);
		bool const bLAA = (pNt->FileHeader.Characteristics & IMAGE_FILE_LARGE_ADDRESS_AWARE) != 0;

		BOOL bWow64 = FALSE;
		FN_IsWow64Process const pfnWow = reinterpret_cast<FN_IsWow64Process>(
				GetProcAddress(GetModuleHandleA("kernel32.dll"), "IsWow64Process"));
		if (pfnWow != NULL)
			pfnWow(GetCurrentProcess(), &bWow64);

		MEMORYSTATUSEX ms;
		ms.dwLength = sizeof(ms);
		GlobalMemoryStatusEx(&ms);

		char szMsg[256];
		sprintf(szMsg, "==== RI memory diagnostics (level %d) | EXE LAA=%d WOW64=%d | user VA %u MB | phys %u MB (avail %u) ====",
				g_iLevel, bLAA ? 1 : 0, bWow64 ? 1 : 0,
				toMB(ms.ullTotalVirtual), toMB(ms.ullTotalPhys), toMB(ms.ullAvailPhys));
		gDLL->logMsg(kLogFile, szMsg);
		gDLL->logMsg(kLogFile, "Columns (MB): VA used/free, largest free block (+ session minimum), free blocks >=16/64 MB, "
				"committed private/mapped/image, reserved, pagefile(private commit), working set, graphical paging, "
				"D3D resources per pool (D=default M=managed S=sysmem): LIVE now, peak live managed textures, CREATED cumulative");
		logHeaps("startup");
		// Fixed per-object sizes, to turn the object counts on the "state" lines into
		// rough MB. Excludes each object's dynamically allocated arrays.
		sprintf(szMsg, "object sizes (bytes): CvUnitAI %u, CvCityAI %u, CvSelectionGroupAI %u, CvPlotGroup %u, CvReplayMessage %u, CvTalkingHeadMessage %u",
				(unsigned int)sizeof(CvUnitAI), (unsigned int)sizeof(CvCityAI),
				(unsigned int)sizeof(CvSelectionGroupAI), (unsigned int)sizeof(CvPlotGroup),
				(unsigned int)sizeof(CvReplayMessage), (unsigned int)sizeof(CvTalkingHeadMessage));
		gDLL->logMsg(kLogFile, szMsg);
	}
}

bool RIMemDiag::isEnabled()
{
	if (g_iLevel < 0)
		g_iLevel = GC.getDefineINT("RI_MEMORY_DIAG", 0);
	return g_iLevel > 0;
}

void RIMemDiag::init()
{
	if (!isEnabled())
		return;
	g_dwStartTick = GetTickCount();
	g_iIntervalSec = GC.getDefineINT("RI_MEMORY_DIAG_INTERVAL_SEC", 0);
	logHeader();
	if (g_iLevel >= 2)
		smc::installD3DResourceHooks();
	sample("startup");
}

void RIMemDiag::sample(const char* szWhere, int iTurn)
{
	if (!isEnabled())
		return;

	AddressSpaceStats s;
	walkAddressSpace(s);
	DWORD const uiLargestMB = toMB(s.uiLargestFree);
	if (uiLargestMB < g_dwMinLargestFreeMB)
		g_dwMinLargestFreeMB = uiLargestMB;

	PROCESS_MEMORY_COUNTERS pmc;
	memset(&pmc, 0, sizeof(pmc));
	pmc.cb = sizeof(pmc);
	GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc));

	char szPaging[64];
	if (iTurn >= 0)
	{
		sprintf(szPaging, "paging %s %d plots evicted %d",
				GC.getGraphicOption(GRAPHICOPTION_GRAPHICAL_PAGING) ? "on" : "off",
				CvPlot::getNumPagedInPlots(), CvPlot::getNumPagingEvictions());
	}
	else
		strcpy(szPaging, "paging n/a");

	char szD3D[512];
	szD3D[0] = '\0';
	if (g_iLevel >= 2)
		smc::formatD3DResourceStats(szD3D, sizeof(szD3D));

	char szMsg[1024];
	_snprintf(szMsg, sizeof(szMsg),
			"[%6us] turn %4d %-20s | VA used %4u free %4u largest %4u (min %4u) blk>=16 %2d >=64 %2d"
			" | commit priv %4u map %3u img %3u resv %4u | pf %4u ws %4u | %s | %s",
			(GetTickCount() - g_dwStartTick) / 1000, iTurn, szWhere,
			toMB(s.uiTotal - s.uiFree), toMB(s.uiFree), uiLargestMB, g_dwMinLargestFreeMB,
			s.iFreeBlocks16MB, s.iFreeBlocks64MB,
			toMB(s.uiCommitPrivate), toMB(s.uiCommitMapped), toMB(s.uiCommitImage), toMB(s.uiReserved),
			toMB(pmc.PagefileUsage), toMB(pmc.WorkingSetSize),
			szPaging, szD3D);
	szMsg[sizeof(szMsg) - 1] = '\0';
	gDLL->logMsg(kLogFile, szMsg);
	g_dwLastSampleTick = GetTickCount();
}

/*	Sizes of the DLL game-state containers that can grow turn by turn, to find the
	non-graphics growth (~1.5-1.8 MB/turn in late-game autoplay with paging on).
	Replay messages are never trimmed; player game messages expire. Byte figures are
	estimates: object size + allocator overhead + text. */
void RIMemDiag::logGameState(int iTurn)
{
	if (!isEnabled())
		return;
	CvGame& kGame = GC.getGameINLINE();

	uint const uiReplay = kGame.getNumReplayMessages();
	unsigned __int64 uiReplayChars = 0;
	for (uint i = 0; i < uiReplay; i++)
	{
		LPCWSTR szText = kGame.getReplayMessageText(i);
		if (szText != NULL)
			uiReplayChars += wcslen(szText);
	}

	int iMessages = 0;
	unsigned __int64 uiMessageChars = 0;
	int iUnits = 0, iCities = 0, iGroups = 0, iPlotGroups = 0, iEventsTriggered = 0;
	for (int iPlayer = 0; iPlayer < MAX_PLAYERS; iPlayer++)
	{
		CvPlayer const& kPlayer = GET_PLAYER((PlayerTypes)iPlayer);
		if (!kPlayer.isEverAlive())
			continue;
		CvMessageQueue const& kMessages = kPlayer.getGameMessages();
		for (CvMessageQueue::const_iterator it = kMessages.begin(); it != kMessages.end(); ++it)
		{
			iMessages++;
			wchar const* szText = it->getDescription();
			if (szText != NULL)
				uiMessageChars += wcslen(szText);
		}
		iUnits += kPlayer.getNumUnits();
		iCities += kPlayer.getNumCities();
		iGroups += kPlayer.getNumSelectionGroups();
		iPlotGroups += kPlayer.getNumPlotGroups();
		iEventsTriggered += kPlayer.getNumEventsTriggered();
	}

	unsigned __int64 const uiReplayBytes = (unsigned __int64)uiReplay *
			(sizeof(CvReplayMessage) + sizeof(void*) + 16) + uiReplayChars * sizeof(wchar);
	unsigned __int64 const uiMessageBytes = (unsigned __int64)iMessages *
			(sizeof(CvTalkingHeadMessage) + 2 * sizeof(void*) + 16) + uiMessageChars * sizeof(wchar);
	unsigned __int64 const uiObjectBytes =
			(unsigned __int64)iUnits * sizeof(CvUnitAI) + (unsigned __int64)iCities * sizeof(CvCityAI) +
			(unsigned __int64)iGroups * sizeof(CvSelectionGroupAI) + (unsigned __int64)iPlotGroups * sizeof(CvPlotGroup);

	char szMsg[512];
	_snprintf(szMsg, sizeof(szMsg),
			"[%6us] turn %4d state                | replay msgs %u (~%u KB) | player msgs %d (~%u KB)"
			" | units %d cities %d groups %d plotgroups %d events %d areas %d deals %d | fixed object parts ~%u KB",
			(GetTickCount() - g_dwStartTick) / 1000, iTurn,
			uiReplay, (DWORD)(uiReplayBytes >> 10), iMessages, (DWORD)(uiMessageBytes >> 10),
			iUnits, iCities, iGroups, iPlotGroups, iEventsTriggered,
			GC.getMapINLINE().getNumAreas(), kGame.getNumDeals(), (DWORD)(uiObjectBytes >> 10));
	szMsg[sizeof(szMsg) - 1] = '\0';
	gDLL->logMsg(kLogFile, szMsg);
}

void RIMemDiag::onUpdate(int iTurn)
{
	if (g_iLevel <= 0)	// init() has read the define by the time any game updates
		return;
	if (g_iLevel >= 2)
		smc::installD3DResourceHooks();	// no-op once installed
	if (g_bPendingAfterLoad)
	{
		g_bPendingAfterLoad = false;
		logHeaps("after load");
		sample("load:first-update", iTurn);
	}
	if (g_bPendingAfterSave)
	{
		g_bPendingAfterSave = false;
		sample("save:first-update", iTurn);
	}
	// Timed snapshot, so tests without turns or saves (e.g. camera panning) still log.
	// Any other snapshot resets the timer.
	if (g_iIntervalSec > 0 &&
		GetTickCount() - g_dwLastSampleTick >= (DWORD)g_iIntervalSec * 1000)
	{
		sample("timer", iTurn);
	}
}

void RIMemDiag::noteLoad()
{
	if (!isEnabled())
		return;
	if (g_iLevel >= 2)
		smc::installD3DResourceHooks();
	sample("load:read-begin");
	g_bPendingAfterLoad = true;
}

void RIMemDiag::noteGameInit()
{
	if (!isEnabled())
		return;
	if (g_iLevel >= 2)
		smc::installD3DResourceHooks();
	sample("game:init");
	g_bPendingAfterLoad = true;
}

void RIMemDiag::noteSaveWrite(int iTurn)
{
	if (!isEnabled())
		return;
	sample("save:write-begin", iTurn);
	if (!g_bInAutoSave)
		g_bPendingAfterSave = true;
}

void RIMemDiag::autoSaveBegin(int iTurn)
{
	if (!isEnabled())
		return;
	sample("autosave:pre", iTurn);
	g_bInAutoSave = true;
}

void RIMemDiag::autoSaveEnd(int iTurn)
{
	if (!isEnabled())
		return;
	g_bInAutoSave = false;
	sample("autosave:post", iTurn);
}
// MOD - END - RI - Memory diagnostics
