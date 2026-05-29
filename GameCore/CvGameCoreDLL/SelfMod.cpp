// smcpoc: New implementation file; see comment in header.
#include "CvGameCoreDLL.h"
#include "SelfMod.h"
// This should arguably go in CvGameCoreDLL.h instead ...
#include <algorithm>
#include <map>
#include <vector>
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

/*	Detected BtS EXE variant: 0 = not yet detected, 1 = V1 (GoG / non-Steam
	BtS 3.19), 2 = V2 (Steam / beta Steam).  Populated by FlagArtKeyPatch
	(or BridgeRouteTypePatch, whichever runs first); read by getD3DDevice()
	to choose the correct NiDX9Renderer singleton address.  At file scope
	because the two anonymous namespaces in this file (patches block vs.
	D3D9-hook block) can't share variables otherwise. */
static int g_iExeVersion = 0;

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
		g_iExeVersion = iVersion;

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
		g_iExeVersion = iVersion;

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


/*	D3D9 runtime hook to sharpen the UI flag-widget rendering — no d3d9.h /
	DirectX SDK dependency needed.  All vtable slot numbers and constants
	are from the public D3D9 API spec.

	Problem:
	  Civ4 BtS treats the UI flag widget as a 3D object at a virtual
	  distance.  The GPU's automatic mip selection picks mip 1–2 of the
	  9-mip civ-insignia texture, making the UI flag noticeably blurrier
	  than its source resolution would imply.  Stripping mips from the DDS
	  is not an option — the same texture is also sampled by 3D world unit
	  flags, where the full mip chain is needed to avoid shimmer at
	  distance.

	Architecture:
	  1.  setUIFlagKey() (called from Python around the flag-widget render)
	      toggles g_bInUIFlagContext.  First invocation also lazily installs
	      the D3D9 vtable hooks on the live IDirect3DDevice9.
	  2.  HookedDIP (slot 82) intercepts every DrawIndexedPrimitive.  For
	      each draw it calls CheckAndInjectFlagDecalBias to decide whether
	      to apply the UI-flag override.
	  3.  Detection has two paths in CheckAndInjectFlagDecalBias:
	        Path A — PS-based.  If the bound pixel shader's CTAB contains
	          the string "DecalSampler", it's FlagPS_11.  Currently dormant
	          on the test hardware (the engine falls back to the
	          fixed-function technique and never compiles FlagPS_11), but
	          retained for portability.
	        Path B — fixed-function fingerprint.  If pShader == NULL,
	          g_bInUIFlagContext is true, AND the texture on stage 1 has
	          ≥9 mip levels, we have an insignia draw via the
	          TFlagShader_2TPP_01 technique (FF fallback).
	      Either path must additionally pass the off-screen-RT
	      discriminator: the current render target pointer must NOT equal
	      g_pMainBackBuffer.  The UI flag widget renders to a small
	      off-screen RT (~96x350); 3D world unit flags render directly to
	      the main back buffer.  Without this check, every map flag draw
	      that happens while g_bInUIFlagContext is true would also be
	      affected — the widget stays "open" for the lifetime of the
	      panel, far longer than the actual flag paint.
	  4.  Every DIP/DP gets sampler overrides on stages 0–3 before forwarding
	      to the original call, restored afterwards:
	        - MIPMAPLODBIAS: g_dwLodBiasDefault (LOD_BIAS_DEFAULT) on every
	          draw; g_dwLodBiasUIFlag (LOD_BIAS_UI_FLAG) instead when
	          CheckAndInjectFlagDecalBias returns true. Civ4's automatic mip
	          selection is generally too aggressive, so a mild negative bias
	          sharpens scene-wide and a stronger one sharpens the UI flag.
	        - MINFILTER → anisotropic at g_dwMaxAniso (LOD_ANISOTROPY) on
	          stages whose bound texture has mip levels. Anisotropy reduces
	          the shimmer that the negative bias would otherwise amplify,
	          without rolling back to a coarser mip. 1-mip stages are left
	          untouched (no shimmer, often deliberately point-sampled).
	      All three values load once at install from GlobalDefines XML
	      (loadRenderTuningFromDefines); missing/zero entries leave the
	      corresponding override inert, so the DLL ships opinion-free.
	      HookedSSS (slot 69) holds the UI-flag MIPMAPLODBIAS override in
	      place if anything inside origDIP rewrites it (gated by
	      g_bInFlagDraw). NOTE: the analogous protection for the scene-wide
	      bias/aniso on shader (D3DX-effect) draws is not yet in place —
	      the EngineDefault/FilterPersist one-shot diagnostics measure
	      whether it's needed.
	  5.  HookedReset (slot 16) re-acquires g_pMainBackBuffer after device
	      resets (resolution change, fullscreen toggle), so the off-screen
	      RT discriminator survives those events.
	  6.  HookedPresent (slot 17) and HookedDP (slot 81) are pure
	      pass-throughs; the slots are patched only so they exist as
	      intercept points if needed in the future.

	Why this design:
	  - Hooking at DrawIndexedPrimitive (not SetPixelShader) because D3DX
	    effects cache the current PS and skip redundant SetPixelShader
	    calls, so a slot-107 hook misses redraws.
	  - Hooking SetSamplerState in addition to writing the bias before
	    origDIP because some rendering paths re-write sampler states inside
	    origDIP (e.g. D3DX effect BeginPass state blocks).  HookedSSS
	    catches those overwrites and keeps the bias in place.
	  - Comparing render target pointer rather than dimensions for the
	    UI-widget vs main-RT discriminator because pointer comparison is
	    O(1) and unambiguous; dimension thresholds break at unusual screen
	    resolutions.

	EXE addresses (V1 = GoG/non-Steam BtS 3.19; V2 = Steam/beta Steam):
	  V1: 0x00BCA6F0  NiDX9Renderer* ms_pkRenderer  (confirmed via Ghidra)
	  V2: 0x00B80FE8  NiDX9Renderer* ms_pkRenderer  (located by Ghidra
	                                                 byte-pattern match)
	  Both:  +0x84   IDirect3DDevice9*    (assumed same offset; flag any
	                                       NULL-device crashes if not)
	Version is published in g_iExeVersion by FlagArtKeyPatch /
	BridgeRouteTypePatch (whichever runs first); getD3DDevice() picks
	the matching singleton address. */
namespace
{
	static const DWORD kD3DSAMP_MAGFILTER         = 5;
	static const DWORD kD3DSAMP_MINFILTER         = 6;
	static const DWORD kD3DSAMP_MIPFILTER         = 7;
	static const DWORD kD3DSAMP_MIPMAPLODBIAS     = 8;	// D3DSAMPLERSTATETYPE
	static const DWORD kD3DSAMP_MAXANISOTROPY     = 10;
	static const DWORD kD3DTEXF_LINEAR            = 2;	// D3DTEXTUREFILTERTYPE
	static const DWORD kD3DTEXF_ANISOTROPIC       = 3;
	/*	Runtime render-tuning values, populated once at install time by loadRenderTuningFromDefines() from GlobalDefines XML:
		  LOD_BIAS_DEFAULT  — MIPMAPLODBIAS applied to every DIP/DP
		  LOD_BIAS_UI_FLAG  — MIPMAPLODBIAS for the UI flag DIP, overrides default
		  LOD_ANISOTROPY    — MAXANISOTROPY applied to every mipped stage (1 = off)
		Bias initial 0 (DWORD) == 0.0f == "no bias"; aniso initial 1 == disabled. Missing/zero XML entries leave the mod a pass-through. Tuning lives in XML; the C++ side has no opinion about the right values. */
	static DWORD                    g_dwLodBiasDefault       = 0;
	static DWORD                    g_dwLodBiasUIFlag        = 0;
	static DWORD                    g_dwMaxAniso             = 1;
	static const DWORD kNiRendererSingletonV1     = 0x00BCA6F0u;
	static const DWORD kNiRendererSingletonV2     = 0x00B80FE8u;
	/*	Byte offset of the IDirect3DDevice9* field inside the NiDX9Renderer
		struct.  Assumed identical between V1 and V2 since both BtS builds
		ship the same Gamebryo binary; verify by running the mod on V2 — a
		mismatch shows up as immediate crashes / NULL device on flag widget. */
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

	static FN_DrawIndexedPrimitive  g_pfnOrigDIP            = NULL;
	static FN_DrawPrimitive         g_pfnOrigDP              = NULL;
	static FN_GetTexture            g_pfnGetTexture          = NULL;
	static FN_GetRenderTarget       g_pfnGetRenderTarget     = NULL;
	static FN_GetBackBuffer         g_pfnGetBackBuffer       = NULL;
	static FN_GetDeviceCaps         g_pfnGetDeviceCaps       = NULL;
	/*	Cached pointer (no refcount held) of the swap chain back buffer surface.  Stable for the device lifetime barring a Reset call. Used to distinguish off-screen RT (UI widget) from main RT (map). */
	static void*                    g_pMainBackBuffer        = NULL;
	static FN_GetPixelShader        g_pfnGetPixelShader      = NULL;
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

	/*	Cache of shader-object pointer -> isFlagDecal, populated lazily. Fires at most once per unique PS handle per game session. */
	static std::map<void*, bool> g_psHandleCache;

	/*	Returns true if pShader is FlagPS_11 from Civ4FlagDecal.fx.
		Searches the bytecode for "DecalSampler", which is one of FlagPS_11's sampler variable names and is embedded in the compiled D3DX constant table.  Other Civ4 shaders use different sampler names ("DecalBase", "WaveBase", "TerrainBase0", etc.) — only FlagPS_11 contains the exact "DecalSampler" string. This path is currently dormant on the test hardware (the engine compiles only the fixed-function fallback technique for the flag and never compiles FlagPS_11), but kept in place for portability. Result is cached so each unique PS handle is scanned at most once. */
	static bool IsFlagDecalShader(void* pShader)
	{
		if (!pShader) return false;
		std::map<void*, bool>::iterator it = g_psHandleCache.find(pShader);
		if (it != g_psHandleCache.end()) return it->second;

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
			static const char kTag[] = "DecalSampler";
			static const UINT kTagLen = sizeof(kTag) - 1;
			for (UINT i = 0; i + kTagLen <= sz; ++i)
			{
				if (memcmp(&buf[i], kTag, kTagLen) == 0)
				{
					bResult = true;
					break;
				}
			}
		}
		g_psHandleCache[pShader] = bResult;
		return bResult;
	}

	/*	Core identification — returns true when the caller should apply the MIPMAPLODBIAS override for this draw.

		Two detection paths, evaluated in order:
		  (A) Legacy PS-based.  If a pixel shader is bound and its compiled D3DX constant table contains the string "DecalSampler", treat it as FlagPS_11.  Currently dormant on the test hardware (the engine compiles only fixed-function fallback techniques for the flag and never binds FlagPS_11), retained for portability.
		  (B) Fixed-function fingerprint.  If pShader == NULL, g_bInUIFlagContext is true, and the texture on stage 1 has ≥9 mip levels — this is the TFlagShader_2TPP_01 binding, with the 9-mip DecalTexture insignia on stage 1 (Civ4FlagDecal.fx lines 392-395).
		Path B additionally requires the current RT to be off-screen (not the main back buffer) — without that check, every 3D map flag draw also fires while g_bInUIFlagContext stays open. Both paths require g_bInUIFlagContext == true before returning true. */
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
		else if (g_bInUIFlagContext && g_pfnGetTexture)
		{
			// Path (B) — fixed-function fingerprint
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
						static bool s_bSkipDiag = false;
						if (!s_bSkipDiag)
						{
							s_bSkipDiag = true;
							gDLL->logMsg("SelfMod.log",
								"FFFlagSkipMainBB: map-flag draw on main back "
								"buffer skipped (left at natural mip selection)");
						}
						// fall through with bIsFlag still false
					}
					else
					{
						bIsFlag = true;
						static bool s_bFFDiag = false;
						if (!s_bFFDiag)
						{
							s_bFFDiag = true;
							char sz[128];
							sprintf(sz,
								"Ctx1FFFlagDIP: fixed-function UI flag draw "
								"detected (s1 Levels=%lu, off-screen RT)",
								nLevels);
							gDLL->logMsg("SelfMod.log", sz);
						}
					}
				}
			}
		}

		if (!bIsFlag) return false;

		/*	Path B already gates on g_bInUIFlagContext (and on the off-screen RT discriminator).  This check covers path A — if FlagPS_11 is ever compiled and matched, we still only want to override UI draws, not 3D world flag draws using the same PS. */
		if (!g_bInUIFlagContext) return false;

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
			g_pfnSetSamplerState(pDev, st, kD3DSAMP_MIPMAPLODBIAS, dwBias);
			bAniso[st] = false;
			if (g_dwMaxAniso > 1 && g_pfnGetTexture && g_pfnGetSamplerState)
			{
				void* pTex = NULL;
				g_pfnGetTexture(pDev, st, &pTex);
				if (pTex)
				{
					DWORD nLevels = reinterpret_cast<DWORD (__stdcall*)(void*)>(
						(*(DWORD**)pTex)[13])(pTex);            // GetLevelCount
					reinterpret_cast<ULONG (__stdcall*)(void*)>(
						(*(DWORD**)pTex)[2])(pTex);             // Release
					if (nLevels > 1)
					{
						g_pfnGetSamplerState(pDev, st, kD3DSAMP_MINFILTER, &origMin[st]);
						g_pfnGetSamplerState(pDev, st, kD3DSAMP_MAXANISOTROPY, &origAniso[st]);
						g_pfnSetSamplerState(pDev, st, kD3DSAMP_MINFILTER, kD3DTEXF_ANISOTROPIC);
						g_pfnSetSamplerState(pDev, st, kD3DSAMP_MAXANISOTROPY, g_dwMaxAniso);
						bAniso[st] = true;
					}
				}
			}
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

	/*	DrawIndexedPrimitive hook (slot 82).
		On every DIP: set MIPMAPLODBIAS on stages 0–3 (UI flag → g_dwLodBiasUIFlag,
		everything else → g_dwLodBiasDefault) and, when LOD_ANISOTROPY > 1,
		switch mipped stages to anisotropic filtering. Restored after origDIP.
		For flag draws, g_bInFlagDraw is held true around origDIP so HookedSSS
		rewrites any MIPMAPLODBIAS the engine sets inside (e.g. D3DX BeginPass). */
	static HRESULT __stdcall HookedDIP(
		void* pDev, DWORD Type, INT BaseVertexIndex,
		UINT MinVertexIndex, UINT NumVertices,
		UINT StartIndex, UINT PrimitiveCount)
	{
		bool bFlagDecal = CheckAndInjectFlagDecalBias(pDev);

		/*	One-shot: log the engine's untouched sampler defaults for the first
			non-flag mipped draw (terrain/units), read at hook entry before we
			override anything. The engine sets its sampler/texture state then
			calls DIP, so this is the genuine pre-override state. Resolves
			whether the 3D scene is plain trilinear / no-aniso (as inferred
			from the .fx sampler declarations) or something else. */
		static bool s_bEngineDefaultDiag = false;
		if (!s_bEngineDefaultDiag && !bFlagDecal &&
			g_pfnGetTexture && g_pfnGetSamplerState)
		{
			void* pTex = NULL;
			g_pfnGetTexture(pDev, 0, &pTex);
			if (pTex)
			{
				DWORD nLevels = reinterpret_cast<DWORD (__stdcall*)(void*)>(
					(*(DWORD**)pTex)[13])(pTex);
				reinterpret_cast<ULONG (__stdcall*)(void*)>(
					(*(DWORD**)pTex)[2])(pTex);
				if (nLevels > 1)
				{
					s_bEngineDefaultDiag = true;
					DWORD mn=99, mp=99, mg=99, an=99, bs=0;
					g_pfnGetSamplerState(pDev, 0, kD3DSAMP_MINFILTER, &mn);
					g_pfnGetSamplerState(pDev, 0, kD3DSAMP_MIPFILTER, &mp);
					g_pfnGetSamplerState(pDev, 0, kD3DSAMP_MAGFILTER, &mg);
					g_pfnGetSamplerState(pDev, 0, kD3DSAMP_MAXANISOTROPY, &an);
					g_pfnGetSamplerState(pDev, 0, kD3DSAMP_MIPMAPLODBIAS, &bs);
					char sz[200];
					sprintf(sz,
						"EngineDefault(s0 Levels=%lu): MIN=%lu MIP=%lu MAG=%lu "
						"MAXANISO=%lu BIAS=0x%08lX",
						nLevels, mn, mp, mg, an, bs);
					gDLL->logMsg("SelfMod.log", sz);
				}
			}
		}

		DWORD origMin[4] = { 0, 0, 0, 0 }, origAniso[4] = { 0, 0, 0, 0 };
		bool  bAniso[4]  = { false, false, false, false };

		if (g_pfnSetSamplerState)
		{
			if (bFlagDecal) g_bInFlagDraw = true;
			applyLodAndAniso(pDev,
				bFlagDecal ? g_dwLodBiasUIFlag : g_dwLodBiasDefault,
				origMin, origAniso, bAniso);
		}

		HRESULT hr = g_pfnOrigDIP(pDev, Type, BaseVertexIndex,
			MinVertexIndex, NumVertices, StartIndex, PrimitiveCount);

		if (g_pfnSetSamplerState)
		{
			if (bFlagDecal)
			{
				g_bInFlagDraw = false;
				/*	One-shot: read MIPMAPLODBIAS on all 4 stages after origDIP to confirm the UI flag override persists into the draw. */
				static bool s_bPersistDiag = false;
				if (!s_bPersistDiag)
				{
					s_bPersistDiag = true;
					DWORD rb[4] = { 0, 0, 0, 0 };
					for (DWORD st = 0; st < 4; ++st)
						g_pfnGetSamplerState(pDev, st, kD3DSAMP_MIPMAPLODBIAS, &rb[st]);
					char sz[160];
					sprintf(sz,
						"BiasPersist: 0x%08lX/0x%08lX/0x%08lX/0x%08lX (want 0x%08lX)",
						rb[0], rb[1], rb[2], rb[3], g_dwLodBiasUIFlag);
					gDLL->logMsg("SelfMod.log", sz);
				}
			}
			else
			{
				/*	One-shot: first non-flag draw where we applied aniso to
					stage 0. Reads MINFILTER/MAXANISO/BIAS back after origDIP to
					see whether the engine's own per-draw sampler setup (e.g. a
					D3DX BeginPass on shader draws) overwrote our overrides
					before the GPU sampled — the open question for 3D draws. */
				static bool s_bFilterPersistDiag = false;
				if (!s_bFilterPersistDiag && bAniso[0] && g_pfnGetSamplerState)
				{
					s_bFilterPersistDiag = true;
					DWORD mn = 99, an = 99, bs = 0;
					g_pfnGetSamplerState(pDev, 0, kD3DSAMP_MINFILTER, &mn);
					g_pfnGetSamplerState(pDev, 0, kD3DSAMP_MAXANISOTROPY, &an);
					g_pfnGetSamplerState(pDev, 0, kD3DSAMP_MIPMAPLODBIAS, &bs);
					char sz[200];
					sprintf(sz,
						"FilterPersist(s0): MINFILTER=%lu (want %lu) MAXANISO=%lu (want %lu) "
						"BIAS=0x%08lX (want 0x%08lX)",
						mn, kD3DTEXF_ANISOTROPIC, an, g_dwMaxAniso, bs, g_dwLodBiasDefault);
					gDLL->logMsg("SelfMod.log", sz);
				}
			}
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

	/*	Present hook (slot 17) — pure pass-through.
		Kept installed so the vtable slot remains patched (removing it would require un-patching logic we don't have).  Bias injection now happens per-draw in HookedDIP so it targets the flag draw call precisely rather than globally. */
	static HRESULT __stdcall HookedPresent(
		void* pDev,
		const RECT* pSrcRect, const RECT* pDstRect,
		HWND hWnd, const void* pDirty)
	{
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
				char sz[96];
				sprintf(sz, "Re-cached main back buffer after Reset: 0x%p", pBB);
				gDLL->logMsg("SelfMod.log", sz);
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

	/*	Reads the render-tuning GlobalDefines once at install time.
		LOD_BIAS_DEFAULT / LOD_BIAS_UI_FLAG are stored as DWORDs (the raw IEEE
		754 float bit pattern, which is the format SetSamplerState expects for
		MIPMAPLODBIAS). LOD_ANISOTROPY is clamped to the device's MaxAnisotropy
		cap. Missing or 0.0/0 entries leave the corresponding override inert. */
	static void loadRenderTuningFromDefines(void* pDev)
	{
		float fDefault = GC.getDefineFLOAT("LOD_BIAS_DEFAULT");
		float fUIFlag  = GC.getDefineFLOAT("LOD_BIAS_UI_FLAG");
		memcpy(&g_dwLodBiasDefault, &fDefault, sizeof(DWORD));
		memcpy(&g_dwLodBiasUIFlag,  &fUIFlag,  sizeof(DWORD));

		/*	Anisotropy: requested level from XML, clamped to the device cap.
			GetDeviceCaps (vtable slot 7) fills a D3DCAPS9; MaxAnisotropy is at
			offset 0x6C. The cap is itself clamped to [1,16] so even a wrong
			offset read can't feed an absurd value into SetSamplerState. */
		int iReqAniso = GC.getDefineINT("LOD_ANISOTROPY");  // 0/1 = off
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
		if (iReqAniso < 1) iReqAniso = 1;
		g_dwMaxAniso = (DWORD)iReqAniso;
		if (g_dwMaxAniso > dwCap) g_dwMaxAniso = dwCap;

		char sz[224];
		sprintf(sz,
			"Render tuning: LOD default=%.3f (0x%08lX), UI flag=%.3f (0x%08lX); "
			"anisotropy req=%d cap=%lu effective=%lu",
			fDefault, g_dwLodBiasDefault, fUIFlag, g_dwLodBiasUIFlag,
			iReqAniso, dwCap, g_dwMaxAniso);
		gDLL->logMsg("SelfMod.log", sz);
	}

	static bool patchSlot(DWORD* pVtbl, int iSlot, void* pfnHook, void** ppOrig)
	{
		DWORD* const pSlot = pVtbl + iSlot;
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
		g_pfnSetSamplerState  = reinterpret_cast<FN_SetSamplerState  >(pVtbl[69]);
		g_pfnGetPixelShader   = reinterpret_cast<FN_GetPixelShader   >(pVtbl[108]);

		/*	Read XML tuning now that the GetDeviceCaps pointer is cached
			(loadRenderTuningFromDefines queries the anisotropy cap). */
		loadRenderTuningFromDefines(pDev);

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
				char sz[96];
				sprintf(sz, "Cached main back buffer pointer: 0x%p", pBB);
				gDLL->logMsg("SelfMod.log", sz);
			}
		}

		return bReset && bPresent && bSSS && bDIP && bDP;
	}

	static void* getD3DDevice()
	{
		/*	Pick the singleton address for the detected EXE version.  If
			detection hasn't run yet (g_iExeVersion == 0), fall back to V1
			— that's the historical default and preserves the original
			behavior for pre-V2 testing. */
		DWORD addr = (g_iExeVersion == 2)
			? kNiRendererSingletonV2
			: kNiRendererSingletonV1;
		BYTE* pRenderer = *reinterpret_cast<BYTE**>(addr);
		if (pRenderer == NULL)
			return NULL;
		return *reinterpret_cast<void**>(pRenderer + kD3DDeviceOffsetInRenderer);
	}
}


/*	Called from Python around the UI flag widget render to gate the D3D9 hook's UI-flag detection.  On the first call, also installs the D3D9 vtable hooks (done here rather than in patchFlagArtKey() so the device is guaranteed to be live).*/
void Civ4BeyondSwordMods::setUIFlagKey(bool bUI)
{
	g_bInUIFlagContext = bUI;
	{ char szCtx[64];
	  sprintf(szCtx, "setUIFlagKey: context -> %d", bUI ? 1 : 0);
	  gDLL->logMsg("SelfMod.log", szCtx); }

	void* const pDev = getD3DDevice();
	if (!g_bHooksInstalled && pDev != NULL)
	{
		g_bHooksInstalled = installHooks(pDev);
		char szMsg[128];
		sprintf(szMsg,
			"setUIFlagKey: hooks %s (Reset/Present/SSS/DIP/DP slots 16/17/69/82/81), dev=0x%p",
			g_bHooksInstalled ? "installed" : "FAILED", pDev);
		gDLL->logMsg("SelfMod.log", szMsg);
	}
}
