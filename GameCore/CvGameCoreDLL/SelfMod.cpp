// smcpoc: New implementation file; see comment in header.
#include "CvGameCoreDLL.h"
#include "SelfMod.h"
// This should arguably go in CvGameCoreDLL.h instead ...
#include <algorithm>
// ... and this in FAssert.h, but let's try to keep our changes local. */
#define FErrorMsg(msg) FAssertMsg(false, msg)

Civ4BeyondSwordMods::Civ4BeyondSwordMods()
	: m_bPlotIndicatorSizePatched(false)
	, m_bAirMissionOpacityPatched(false)
	, m_bBuildingRenderLayerPatched(false)
	, m_bPlotHelpWidthPatched(false)
	, m_bCityBucketPatched(false)
	, m_bFlagArtKeyPatched(false)
	, m_bBridgeRouteTypePatched(false)
{
}

Civ4BeyondSwordMods smc::BtS_EXE;

/*	One mutable buffer per era.  After patchFlagArtKey() succeeds the EXE's
	era-selector function reads from these buffers instead of its own .rdata
	literals, so setWarFlagKey() can swap all three on the fly. */
static char g_flagArtAncient[64]  = "ART_UNITGROUP_FLAG_ANCIENT";
static char g_flagArtMedieval[64] = "ART_UNITGROUP_FLAG_MEDIEVAL";
static char g_flagArtModern[64]   = "ART_UNITGROUP_FLAG_MODERN";

/*	One 64-byte art-key buffer per route type (indices match CIV4RouteInfos.xml).
	FUN_005f89a0 reads through g_pBridgeArtKey, which code caves in FUN_005f8ef0
	update to point at the right row before each bridge NIF lookup. */
static char g_bridgeArtKeys[6][64] = {
	"WOOD_BRIDGE",     // 0  ROUTE_TRACK
	"WOOD_BRIDGE",     // 1  ROUTE_ROAD
	"ROUTE_BRIDGE",     // 2  ROUTE_PAVED
	"RAILROAD_BRIDGE",  // 3  ROUTE_RAILROAD
	"AUTO_BRIDGE",  // 4  ROUTE_RAILROAD_ELECTRIC
	"AB_BRIDGE",     // 5  ROUTE_MODERN_ROAD
};
static char* g_pBridgeArtKey = g_bridgeArtKeys[0];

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
				int const iHaystackBytes = iMaxSubtrahend + iMaxAddend;
				byte* pHaystackBytes = new byte[iHaystackBytes];
				for (int iOffset = -iMaxSubtrahend; iOffset < iMaxAddend; iOffset++)
				{
					pHaystackBytes[iOffset + iMaxSubtrahend] =
							reinterpret_cast<byte*>(uiStartAddress)[iOffset];
				}
				// No std::begin, std::end until C++11
				byte* const pHaystackEnd = pHaystackBytes + iHaystackBytes;
				byte* pos = std::search(
						pHaystackBytes, pHaystackEnd,
						aNeedleBytes, aNeedleBytes + ARRAYSIZE(aNeedleBytes));
				if (pos == pHaystackEnd)
				{
					FErrorMsg("Failed to locate plot indicator code bytes in EXE");
					return;
				}
				iNeedleOffset = ((int)std::distance(pHaystackBytes, pos))
						- iMaxSubtrahend;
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
	for DOMAIN_LAND units (e.g. SAM infantry) reaches VA 0x4044E6, where it
	allocates an 8-byte opacity command and stores its result field as:

	      [0xB16780]  ×  [ESP+28h]

	[0xB16780] is a runtime float multiplier; [ESP+28h] holds the target
	opacity for non-active figures.  If [0xB16780] is near zero at animation
	build time the product is ~0.0, making figures 1 and 2 fully transparent
	at animation start.  (Figure 0 is the active attacker and takes a
	different branch, so it stays visible.)

	Code layout at VA 0x4044E6 (validation window) / 0x4044F4 (patch site):
	  6A 08               PUSH 8h                     ; allocate 8 bytes
	  E8 33 FE 4E 00      CALL <allocator>
	  83 C4 04            ADD  ESP, 4
	  3B C3               CMP  EAX, EBX               ; null check
	  74 17               JZ   0x40450B               ; skip if null
	  D9 05 80 67 B1 00   FLD  [0x00B16780]           ; ← patch target (+0Eh)
	  C7 00 18 90 AE 00   MOV  [EAX], 0AE9018h        ; set vtable
	  D8 64 24 28         FMUL DWORD PTR [ESP+28h]
	  8B F0               MOV  ESI, EAX
	  D9 58 04            FSTP DWORD PTR [EAX+4]      ; store opacity

	Patch: replace the 6-byte FLD [0xB16780] with FLD1 (D9 E8) + 4 NOPs so
	the FMUL always sees 1.0 on the FPU stack, producing 1.0 × [ESP+28h]
	as the opacity — keeping non-active SAM figures visible from T=0. */
class AirMissionFigureHidePatch : RuntimePatch
{
public:
	void apply() // override
	{
		byte aExpected[] = {
			// 0x4044E6 — allocation:
			0x6A, 0x08,                            // PUSH 8h
			0xE8, 0x33, 0xFE, 0x4E, 0x00,         // CALL <allocator>
			0x83, 0xC4, 0x04,                      // ADD  ESP, 4
			// 0x4044F0 — null check:
			0x3B, 0xC3,                            // CMP  EAX, EBX
			0x74, 0x17,                            // JZ   0x40450B
			// 0x4044F4 — FLD [abs] (offset 0x0E: the 6 bytes we change):
			0xD9, 0x05, 0x80, 0x67, 0xB1, 0x00,   // FLD  DWORD PTR [abs] (primary: 0x00B16780)
			// 0x4044FA — vtable store:
			0xC7, 0x00, 0x18, 0x90, 0xAE, 0x00,   // MOV  [EAX], 0AE9018h
			// 0x404500 — FMUL / MOV ESI / FSTP:
			0xD8, 0x64, 0x24, 0x28,               // FMUL DWORD PTR [ESP+28h]
			0x8B, 0xF0,                            // MOV  ESI, EAX
			0xD9, 0x58, 0x04                       // FSTP DWORD PTR [EAX+4]
		};
		byte* pCode = reinterpret_cast<byte*>(0x004044E6);
		bool bValidated = true;
		for (int i = 0; i < ARRAYSIZE(aExpected); i++)
		{
			if (pCode[i] != aExpected[i])
			{
				bValidated = false;
				break;
			}
		}
		if (!bValidated)
		{
			/*	Needle: position-independent tail of the expected sequence
				(FMUL/MOV/FSTP — no abs addresses). Primary location: 0x404500.
				pCode = needle - 26 restores the base used by the patch offsets. */
			byte aNeedle[] = {
				0xD8, 0x64, 0x24, 0x28,  // FMUL DWORD PTR [ESP+28h]
				0x8B, 0xF0,              // MOV  ESI, EAX
				0xD9, 0x58, 0x04         // FSTP DWORD PTR [EAX+4]
			};
			int const iRange = 64 * 1024;
			int const iLowBound = 0x00400000;
			byte* pBase = reinterpret_cast<byte*>(0x00404500);
			int const iSubtrahend = std::min(iRange,
					static_cast<int>((int)pBase - iLowBound));
			byte* pSearchStart = pBase - iSubtrahend;
			byte* pSearchEnd   = pBase + iRange;
			byte* pos = std::search(pSearchStart, pSearchEnd,
					aNeedle, aNeedle + ARRAYSIZE(aNeedle));
			if (pos == pSearchEnd)
			{
				FErrorMsg("AirMissionFigureHidePatch: could not locate code");
				return;
			}
			pCode = pos - 26;
		}
		gDLL->logMsg("SelfMod.log",
			"AirMissionFigureHidePatch: validation passed; unprotecting...");
		//	Unprotect from FLD site (pCode+0x0E) through end of FMUL (16 bytes):
		if (!unprotectPage(reinterpret_cast<LPVOID>(pCode + 0x0E), 16))
		{
			gDLL->logMsg("SelfMod.log",
				"AirMissionFigureHidePatch: unprotectPage FAILED");
			return;
		}
		//	Read the FLD source address before overwriting (for the log):
		uint uiFLDAddr = *reinterpret_cast<uint*>(pCode + 0x10);
		//	Replace FLD [abs] (offset +0x0E, 6 bytes) with FLD1 + 4 NOPs:
		pCode[0x0E] = 0xD9; pCode[0x0F] = 0xE8;  // FLD1
		pCode[0x10] = 0x90; pCode[0x11] = 0x90;  // NOP; NOP
		pCode[0x12] = 0x90; pCode[0x13] = 0x90;  // NOP; NOP
		//	NOP out FMUL [ESP+28h] (offset +0x1A, 4 bytes) so ST(0)=1.0 from
		//	FLD1 above is stored directly as the opacity instead of being
		//	multiplied by [ESP+28h] (which is ~0.0 at animation start):
		pCode[0x1A] = 0x90; pCode[0x1B] = 0x90;  // NOP; NOP
		pCode[0x1C] = 0x90; pCode[0x1D] = 0x90;  // NOP; NOP
		char szResult[128];
		float fMult = *reinterpret_cast<float*>(uiFLDAddr);
		sprintf(szResult,
			"AirMissionFigureHidePatch: patched FLD1 + NOP-FMUL;"
			" [0x%08X]=%.4f", uiFLDAddr, fMult);
		gDLL->logMsg("SelfMod.log", szResult);
	}
};

/*	In FUN_00403a80 (air-mission animation loop), the EXE assigns a near-zero
	opacity to non-active figures of the attacking unit.  For multi-figure
	DOMAIN_LAND units (e.g. SAM infantry) this makes idle figures disappear.

	Code at 0x404011:
	  C7 44 24 38 [f1]  MOV [ESP+38h], 0x3DF5C28F  ; ~0.12
	  C7 44 24 3C [f2]  MOV [ESP+3Ch], 0x3E3851EC  ; ~0.18

	Patch: replace f1 and f2 with 1.0f so non-active ground-unit figures stay
	at full opacity.  Works in tandem with AirMissionFigureHidePatch above. */
class AirMissionFigureOpacityPatch : RuntimePatch
{
public:
	void apply() // override
	{
		byte aExpected[] = {
			0x83, 0xF8, 0x01,              // CMP EAX, 1
			0x74, 0x10,                    // JE +0x10
			0xC7, 0x44, 0x24, 0x38,        // MOV [ESP+38h],
			0x8F, 0xC2, 0xF5, 0x3D,        // 0x3DF5C28F (~0.12)
			0xC7, 0x44, 0x24, 0x3C,        // MOV [ESP+3Ch],
			0xEC, 0x51, 0x38, 0x3E         // 0x3E3851EC (~0.18)
		};
		byte* pCode = reinterpret_cast<byte*>(0x00404011);
		bool bValidated = true;
		for (int i = 0; i < ARRAYSIZE(aExpected); i++)
		{
			if (pCode[i] != aExpected[i])
			{
				bValidated = false;
				break;
			}
		}
		if (!bValidated)
		{
			/*	All bytes are position-independent; aExpected doubles as the needle. */
			int const iRange = 64 * 1024;
			int const iLowBound = 0x00400000;
			byte* pBase = reinterpret_cast<byte*>(0x00404011);
			int const iSubtrahend = std::min(iRange,
					static_cast<int>((int)pBase - iLowBound));
			byte* pSearchStart = pBase - iSubtrahend;
			byte* pSearchEnd   = pBase + iRange;
			byte* pos = std::search(pSearchStart, pSearchEnd,
					aExpected, aExpected + ARRAYSIZE(aExpected));
			if (pos == pSearchEnd)
			{
				FErrorMsg("AirMissionFigureOpacityPatch: could not locate code");
				return;
			}
			pCode = pos;
		}
		// Both floats live on the same 4 KB page; one unprotect call covers both.
		if (!unprotectPage(reinterpret_cast<LPVOID>(pCode + 9), 12))
			return;
		*reinterpret_cast<float*>(pCode + 9)  = 1.0f;  // was ~0.12
		*reinterpret_cast<float*>(pCode + 17) = 1.0f;  // was ~0.18
		gDLL->logMsg("SelfMod.log",
			"AirMissionFigureOpacityPatch: patched opacity floats to 1.0");
	}
};
/*	In the PARADROP handler of FUN_00402EA0, each SAM figure is
	lock/hidden (byte=1) then unlock/restored (byte=0) in sequence,
	causing a visible cycling effect.  The lock command is at:
		004032EE  C7 00 F0 8E AE 00  MOV [EAX], PTR_LAB_00ae8ef0
		004032F4  C6 40 08 01        MOV BYTE PTR [EAX+8], 0x1   <- hide
	Patching the immediate 0x01->0x00 at 0x4032F7 makes the "lock"
	command a no-op unlock, so figures are never hidden.              */
class AirMissionSingleFigurePatch : RuntimePatch
{
public:
	void apply() // override
	{
		// Validate the MOV BYTE PTR [EAX+8], 0x1 at 0x4032F4
		byte aExpected[] = { 0xC6, 0x40, 0x08, 0x01 };
		byte* pInstr = reinterpret_cast<byte*>(0x004032F4);
		bool bValidated = true;
		for (int i = 0; i < ARRAYSIZE(aExpected); i++)
		{
			if (pInstr[i] != aExpected[i])
			{
				bValidated = false;
				break;
			}
		}
		if (!bValidated)
		{
			/*	4-byte needle; use a narrow ±8 KB window to reduce false-positive risk. */
			int const iRange = 8 * 1024;
			int const iLowBound = 0x00400000;
			byte* pBase = reinterpret_cast<byte*>(0x004032F4);
			int const iSubtrahend = std::min(iRange,
					static_cast<int>((int)pBase - iLowBound));
			byte* pSearchStart = pBase - iSubtrahend;
			byte* pSearchEnd   = pBase + iRange;
			byte* pos = std::search(pSearchStart, pSearchEnd,
					aExpected, aExpected + ARRAYSIZE(aExpected));
			if (pos == pSearchEnd)
			{
				gDLL->logMsg("SelfMod.log",
					"AirMissionSingleFigurePatch: could not locate"
					" MOV BYTE PTR [EAX+8],1 near 0x004032F4");
				return;
			}
			pInstr = pos;
		}
		byte* pImmediate = pInstr + 3;
		if (!unprotectPage(pImmediate, 1))
		{
			gDLL->logMsg("SelfMod.log",
				"AirMissionSingleFigurePatch: unprotectPage FAILED");
			return;
		}
		*pImmediate = 0x00;  // lock byte 1->0: figures never hidden
		char szMsg[128];
		sprintf(szMsg,
			"AirMissionSingleFigurePatch: patched lock byte at 0x%p"
			" from 0x01 to 0x00", pImmediate);
		gDLL->logMsg("SelfMod.log", szMsg);
	}
};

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
				char szMsg[256];
				sprintf(szMsg,
					"BuildingRenderLayerPatch: validation FAILED at byte %d"
					" (expected 0x%02X, got 0x%02X)",
					i, aExpected[i], pPatch[i]);
				gDLL->logMsg("SelfMod.log", szMsg);
				FErrorMsg("BuildingRenderLayerPatch: unexpected code layout");
				return;
			}
		}

		//	Allocate executable code cave
		byte* pCave = reinterpret_cast<byte*>(
			VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
		if (pCave == NULL)
		{
			gDLL->logMsg("SelfMod.log", "BuildingRenderLayerPatch: VirtualAlloc FAILED");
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
			gDLL->logMsg("SelfMod.log", "BuildingRenderLayerPatch: unprotectPage FAILED");
			VirtualFree(pCave, 0, MEM_RELEASE);
			return;
		}
		INT32 iRel = static_cast<INT32>(pCave - (pPatch + 5));
		pPatch[0] = 0xE9;
		*reinterpret_cast<INT32*>(pPatch + 1) = iRel;
		pPatch[5] = 0x90;  // NOP
		pPatch[6] = 0x90;  // NOP

		char szMsg[128];
		sprintf(szMsg, "BuildingRenderLayerPatch: applied; cave at 0x%p", pCave);
		gDLL->logMsg("SelfMod.log", szMsg);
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
class PlotHelpWidthPatch : RuntimePatch
{
public:
	PlotHelpWidthPatch(int iCharUnits) : m_iCharUnits(iCharUnits) {}
	void apply() // override
	{
		byte const iStockVal = 0x1D;
		byte const iNewVal = static_cast<byte>(std::max(1, std::min(m_iCharUnits, 127)));
		if (iNewVal == iStockVal)
			return;

		byte* pInstr = NULL;
		uint const aInstrAddresses[] = { 0x00559A91, 0x0055AD51 };
		for (int i = 0; i < ARRAYSIZE(aInstrAddresses); i++)
		{
			byte* p = reinterpret_cast<byte*>(aInstrAddresses[i]);
			if (p[0] == 0x6A && p[1] == iStockVal)
			{
				pInstr = p;
				break;
			}
		}
		if (pInstr == NULL)
		{
			FErrorMsg("PlotHelpWidthPatch: could not locate push instruction");
			return;
		}
		if (!unprotectPage(reinterpret_cast<LPVOID>(pInstr + 1), 1))
			return;
		pInstr[1] = iNewVal;
		char szMsg[128];
		sprintf(szMsg, "PlotHelpWidthPatch: patched 0x1D -> 0x%02X at 0x%p",
				iNewVal, pInstr + 1);
		gDLL->logMsg("SelfMod.log", szMsg);
	}
private:
	int m_iCharUnits;
};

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
			if (*p == uiExpected)
			{
				pBucket = p;
				break;
			}
		}
		if (pBucket == NULL)
		{
			char szMsg[256];
			sprintf(szMsg,
				"CityBucketPatch: could not locate city bucket global"
				" (checked 0x%08X, 0x%08X); skipping",
				aCandidates[0], aCandidates[1]);
			gDLL->logMsg("SelfMod.log", szMsg);
			return;
		}
		*pBucket = 0x04;
		char szMsg[128];
		sprintf(szMsg, "CityBucketPatch: city bucket 0x10 -> 0x04 at 0x%p", pBucket);
		gDLL->logMsg("SelfMod.log", szMsg);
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

		// Detect EXE version via the MEDIEVAL entry (idx 1); patch site = xref + 1
		const DWORD* kXrefs = NULL;
		const DWORD* kStrs  = NULL;
		int iVersion = -1;
		if (*reinterpret_cast<DWORD*>(kXrefsV1[1] + 1) == kStrsV1[1])
		{
			kXrefs = kXrefsV1; kStrs = kStrsV1; iVersion = 1;
		}
		else if (*reinterpret_cast<DWORD*>(kXrefsV2[1] + 1) == kStrsV2[1])
		{
			kXrefs = kXrefsV2; kStrs = kStrsV2; iVersion = 2;
		}

		if (!kXrefs)
		{
			gDLL->logMsg("SelfMod.log",
				"FlagArtKeyPatch: EXE version not recognised; aborting");
			return;
		}

		char szMsg[256];
		sprintf(szMsg, "FlagArtKeyPatch: V%d detected", iVersion);
		gDLL->logMsg("SelfMod.log", szMsg);

		for (int e = 0; e < 3; ++e)
		{
			DWORD* pSite = reinterpret_cast<DWORD*>(kXrefs[e] + 1);

			if (*pSite != kStrs[e])
			{
				sprintf(szMsg,
					"FlagArtKeyPatch: %s validation FAILED"
					" (expected 0x%08X at 0x%p, got 0x%08X)",
					kNames[e], kStrs[e], pSite, *pSite);
				gDLL->logMsg("SelfMod.log", szMsg);
				continue;
			}

			if (!unprotectPage(reinterpret_cast<LPVOID>(pSite), sizeof(DWORD)))
			{
				sprintf(szMsg, "FlagArtKeyPatch: unprotectPage FAILED for %s", kNames[e]);
				gDLL->logMsg("SelfMod.log", szMsg);
				continue;
			}

			*pSite = reinterpret_cast<DWORD>(kBufs[e]);
			FlushInstructionCache(GetCurrentProcess(), pSite, sizeof(DWORD));

			sprintf(szMsg,
				"FlagArtKeyPatch: %s xref+1 at 0x%p (was 0x%08X) -> buffer 0x%p",
				kNames[e], pSite, kStrs[e], kBufs[e]);
			gDLL->logMsg("SelfMod.log", szMsg);
		}
	}
};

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
	FUN_005f8ef0 caves (40 bytes EBP, 43 bytes EDI).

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
	               005f91fa EDI 16b → 005f920a                                  */
class BridgeRouteTypePatch : public RuntimePatch
{
public:
	void apply() // override
	{
		char szMsg[256];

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

		//	Version detection via PUSH site 0
		const uint*  kPushSites = NULL;
		const DWORD* kPushImms  = NULL;
		const uint*  kEfPatch   = NULL;
		const uint*  kEfReturn  = NULL;
		int iVersion = 0;
		{
			byte* p1 = reinterpret_cast<byte*>(kPushSitesV1[0]);
			if (p1[0] == 0x68 && *reinterpret_cast<DWORD*>(p1 + 1) == kPushImmsV1[0])
			{
				kPushSites = kPushSitesV1; kPushImms = kPushImmsV1;
				kEfPatch   = kEfPatchV1;   kEfReturn = kEfReturnV1;
				iVersion   = 1;
			}
			else
			{
				byte* p2 = reinterpret_cast<byte*>(kPushSitesV2[0]);
				if (p2[0] == 0x68 && *reinterpret_cast<DWORD*>(p2 + 1) == kPushImmsV2[0])
				{
					kPushSites = kPushSitesV2; kPushImms = kPushImmsV2;
					kEfPatch   = kEfPatchV2;   kEfReturn = kEfReturnV2;
					iVersion   = 2;
				}
			}
		}
		if (!kPushSites)
		{
			gDLL->logMsg("SelfMod.log",
				"BridgeRouteTypePatch: PUSH sites not recognised (V1/V2); aborting");
			return;
		}
		sprintf(szMsg, "BridgeRouteTypePatch: V%d detected", iVersion);
		gDLL->logMsg("SelfMod.log", szMsg);

		DWORD const uiPtrAddr     = reinterpret_cast<DWORD>(&g_pBridgeArtKey);
		DWORD const uiArtKeysBase = reinterpret_cast<DWORD>(g_bridgeArtKeys);

		//	Single allocation: 4×16 PUSH caves then 4×48 EF caves = 256 bytes
		static const int kPushCaveStride = 16;  // 14 bytes used
		static const int kEfCaveStride   = 48;  // 43 bytes used (EDI max)
		byte* const pCaveBlock = reinterpret_cast<byte*>(VirtualAlloc(
			NULL,
			4 * kPushCaveStride + 4 * kEfCaveStride,
			MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
		if (!pCaveBlock)
		{
			gDLL->logMsg("SelfMod.log",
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
				sprintf(szMsg,
					"BridgeRouteTypePatch: PUSH site %d at 0x%08X:"
					" unexpected bytes; skipping", i, kPushSites[i]);
				gDLL->logMsg("SelfMod.log", szMsg);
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
				sprintf(szMsg,
					"BridgeRouteTypePatch: unprotectPage FAILED for PUSH site %d"
					" at 0x%08X", i, kPushSites[i]);
				gDLL->logMsg("SelfMod.log", szMsg);
				continue;
			}
			pSite[0] = 0xE9;
			*reinterpret_cast<INT32*>(pSite + 1) = static_cast<INT32>(
				reinterpret_cast<DWORD>(pCave) - (kPushSites[i] + 5));
			FlushInstructionCache(GetCurrentProcess(), pSite, 5);

			sprintf(szMsg,
				"BridgeRouteTypePatch: PUSH cave %d at 0x%p, patch 0x%08X,"
				" return 0x%08X", i, pCave, kPushSites[i], uiRetPush);
			gDLL->logMsg("SelfMod.log", szMsg);
			iPushPatched++;
		}
		sprintf(szMsg, "BridgeRouteTypePatch: installed %d/4 PUSH caves in FUN_005f89a0",
				iPushPatched);
		gDLL->logMsg("SelfMod.log", szMsg);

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

			bool bValid = true;
			for (int j = 0; j < iDisplace && bValid; j++)
				bValid = (pPatch[j] == pExpected[j]);
			if (!bValid)
			{
				sprintf(szMsg,
					"BridgeRouteTypePatch: EF cave %d at 0x%08X:"
					" validation FAILED; skipping", i, kEfPatch[i]);
				gDLL->logMsg("SelfMod.log", szMsg);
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
				sprintf(szMsg,
					"BridgeRouteTypePatch: unprotectPage FAILED for EF cave %d"
					" at 0x%08X", i, kEfPatch[i]);
				gDLL->logMsg("SelfMod.log", szMsg);
				continue;
			}
			INT32 iRel = static_cast<INT32>(
				reinterpret_cast<DWORD>(pCave) - (kEfPatch[i] + 5));
			pPatch[0] = 0xE9;
			*reinterpret_cast<INT32*>(pPatch + 1) = iRel;
			for (int j = 5; j < iDisplace; j++)
				pPatch[j] = 0x90;
			FlushInstructionCache(GetCurrentProcess(), pPatch, iDisplace);

			sprintf(szMsg,
				"BridgeRouteTypePatch: EF cave %d at 0x%p, patch 0x%08X"
				" (%d bytes), return 0x%08X",
				i, pCave, kEfPatch[i], iDisplace, kEfReturn[i]);
			gDLL->logMsg("SelfMod.log", szMsg);
			iEfPatched++;
		}
		sprintf(szMsg, "BridgeRouteTypePatch: installed %d/4 caves in FUN_005f8ef0",
				iEfPatched);
		gDLL->logMsg("SelfMod.log", szMsg);
	}
};

} // (end of unnamed namespace)


void Civ4BeyondSwordMods::patchPlotIndicatorSize()
{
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
	if (m_bBuildingRenderLayerPatched)
		return;
	m_bBuildingRenderLayerPatched = true;
	BuildingRenderLayerPatch patch;
	patch.apply();
}


void Civ4BeyondSwordMods::patchPlotHelpWidth()
{
	if (m_bPlotHelpWidthPatched)
		return;
	m_bPlotHelpWidthPatched = true;
	int const iCharUnits = GC.getDefineINT("PLOT_HELP_WIDTH");
	if (iCharUnits <= 0)
		return;
	PlotHelpWidthPatch patch(iCharUnits);
	patch.apply();
}


void Civ4BeyondSwordMods::patchCityBucket()
{
	if (m_bCityBucketPatched)
		return;
	m_bCityBucketPatched = true;
	CityBucketPatch patch;
	patch.apply();
}


void Civ4BeyondSwordMods::patchAirMissionFigureOpacity()
{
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
}


void Civ4BeyondSwordMods::patchFlagArtKey()
{
	if (m_bFlagArtKeyPatched)
		return;
	m_bFlagArtKeyPatched = true;
	FlagArtKeyPatch patch;
	patch.apply();
}


void Civ4BeyondSwordMods::patchBridgeRouteType()
{
	if (m_bBridgeRouteTypePatched)
		return;
	m_bBridgeRouteTypePatched = true;
	BridgeRouteTypePatch patch;
	patch.apply();
}


void Civ4BeyondSwordMods::setWarFlagKey(bool bWar)
{
	if (!m_bFlagArtKeyPatched)
		return;
	strcpy(g_flagArtAncient,  bWar ? "ART_UNITGROUP_FLAG_ANCIENT_WAR"  : "ART_UNITGROUP_FLAG_ANCIENT");
	strcpy(g_flagArtMedieval, bWar ? "ART_UNITGROUP_FLAG_MEDIEVAL_WAR" : "ART_UNITGROUP_FLAG_MEDIEVAL");
	strcpy(g_flagArtModern,   bWar ? "ART_UNITGROUP_FLAG_MODERN_WAR"   : "ART_UNITGROUP_FLAG_MODERN");
}
