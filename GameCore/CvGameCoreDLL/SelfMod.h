#pragma once
#ifndef SELF_MOD_H
#define SELF_MOD_H

/*	smcpoc: All runtime patches for Civ4BeyondSword.exe (v3.19) in a single
	place. Supports two EXE variants: V1 = GoG / non-Steam 3.19, V2 = Steam /
	beta Steam (see detectExeVersion in SelfMod.cpp). */

// MOD - RI - Religion Rework: the UI font size baked into the active theme
// (0 Small, 1 Normal, 2 Large, 3 Extra Large; Normal if unreadable). Safe at startup.
int readActiveThemeFontIndex();

// MOD - RI - Colourblind Mode: the Colour Vision option from Realism Render Config.ini
// (0 Off, 1 Protanopia, 2 Deuteranopia, 3 Tritanopia; Off if unreadable). Safe at startup.
int readColourVisionMode();

class Civ4BeyondSwordMods
{
public:
	Civ4BeyondSwordMods();
	// (Unused for now)
	bool isPlotIndicatorSizePatched() const { return m_bPlotIndicatorSizePatched; }
	void patchPlotIndicatorSize();
	void patchAirMissionFigureOpacity();
	void patchBuildingRenderLayer();
	// Reads the MainInterface__PlotHelp* BUG options (General options tab) and
	// applies them: writes the tile-hover help width into the EXE (idempotent
	// byte patch) and caches the max-individual-units value. Safe to call
	// repeatedly; called from the screen-dims hook and from setUIFlagKey().
	// Max-units changes apply live (read per-tooltip). The width byte is
	// rewritten too, but the EXE only reads it when it builds the help-panel
	// widget (at interface load), so width changes take visible effect only
	// after a reload/restart, not on options-close.
	void refreshPlotHelp();
	// Max units listed individually in plot help before grouping by unit class.
	// Refreshed by refreshPlotHelp(); read by CvGameTextMgr::setPlotHelp.
	int getPlotHelpMaxIndividualUnits() const { return m_iPlotHelpMaxIndividualUnits; }
	void patchCityBucket();
	// Redirects the EXE's flag-NIF art-key selector to a mutable buffer.
	// Call once after gDLL is valid (e.g. from setScreenDimensions).
	void patchFlagArtKey();
	// Write "ART_UNITGROUP_FLAG_xxx_WAR" (true) or restore (false).
	// No-op until patchFlagArtKey() has succeeded.
	void setWarFlagKey(bool bWar);
	// Gates the D3D9 hook's UI-flag detection: true while the flag widget
	// renders, false at the top of the next frame (called from Python).
	// First call installs the D3D9 vtable hooks; every call re-reads the
	// BUG render-tuning and plot-help options so they apply live.
	void setUIFlagKey(bool bUI);
	// Routes per-tile bridge art through g_pBridgeArtKey so all six Realism
	// route types reach their correct bridge NIF slot instead of defaulting
	// to ROUTE_BRIDGE.  Call once after gDLL is valid.
	void patchBridgeRouteType();
	// Subclasses the game window and translates bare W/A/S/D key messages
	// into arrow-key messages, so the engine's native camera scroll responds
	// to WASD. Gated by the MainInterface__WASDScroll BUG option and skipped
	// during text entry (see uiWantsKeys in SelfMod.cpp). Call from
	// setScreenDimensions; re-subclasses after window recreation.
	void patchWASDScroll();
	// Revives the engine's dead setTableRowHeight (it drops its height arg, leaving
	// table rows stuck at a fixed, font-independent 24) by detouring it to rewrite
	// each row's inline height. Backs RIUIScale.applyTableRowHeight so table rows
	// track the UI font size (taller for Large, shorter for Small).
	void patchTableRowHeight();
	// MOD - RI - City Billboard Width: widens the GFC city billboard name/production texture and quad
	// (CITY_BILLBOARD_TEXTURE_WIDTH / CITY_BILLBOARD_HALF_WIDTH); only matters when CITY_BILLBOARDS fScale < 0.
	void patchCityBillboardWidth();
	// MOD - RI - Per-font-size GameFont: points FONTS_GAMEFONT / FONTS_SMALLFONT at GameFont[_75]_<Small|Large|XL>.tga
	// for the active theme font size (Normal keeps the XML path). Call right after the art defines load.
	void applyGameFontSizePaths();
	// MOD - RI - UI scaling: rewrites the shared pre-game setup-screen getSize
	// (FUN_0059acf0) so the Custom Game / Play Now "Final Setup" / MP-staging /
	// scenario window grows for Large/XL UI fonts. Reads the baked theme font size
	// and applies the matching width/height; Normal/Small keep the stock 850x569.
	// Call once at startup (XML post-load), before the front-end setup screens open.
	void patchSetupScreenSize();
	// MOD - RI - UI scaling: inline-detours the shared world-picker (globe) creator
	// (FUN_004d2b90/FUN_004d2fe0) to scale its width/height args at Large/XL, so the 3D
	// globe grows with the enlarged setup window instead of letterboxing. Installs the hook
	// only at Large/XL (Normal/Small leave the EXE untouched). Call once at XML post-load.
	void patchWorldPickerSize();
	// MOD - RI - message bullet: hooks the engine's CvDLLInterfaceIFaceBase::getSymbolID
	// in the live interface vtable so the on-screen-message bullet (drawn by the EXE via
	// getSymbolID(BULLET_CHAR), a path the DLL-side CvGame::getSymbolID kill switch can't
	// reach) returns the CP1252 bullet 0x95 at normal text height instead of the tall
	// gamefont glyph. One-shot; call from setScreenDimensions (interface must be live).
	void patchMessageBullet();
	// MOD - RI - UI scaling: rescales the diplomacy screen's hardcoded 1024x768 design
	// canvas (ten panels, 60 immediates across three EXE functions). Height follows the
	// UI font size; width additionally takes whatever the resolution affords, capped at
	// 1.5x the font scale. Sites are located by byte signature (covers both EXE variants)
	// and applied all-or-nothing. Idempotent - safe to re-call on resolution change.
	// Call from CvGame::setScreenDimensions (needs the screen dims to be set).
	void patchDiploScreenSize();
	// MOD - RI - Map-centering camera distance: stops the engine recalculating the max
	// camera distance (FUN_00429e60) when the globe's "round" state flips mid-game (map
	// centering / circumnavigation), which moved the camera; the load-time value is kept.
	// Six bytes NOPped in FUN_0042a530, both EXE variants via signature. Call once at XML
	// post-load, before any camera exists.
	void patchCameraMaxDistance();
	// MOD - RI - Pedia coastal model order: makes the Civilopedia's coastal backdrop insert
	// the building/unit model as the scene's first child, as the all-water backdrop already
	// does, so the model draws before the backdrop water and its underwater parts show
	// through it. One 4-byte jump retarget in FUN_0045e940, both EXE variants via signature.
	// Call once at XML post-load (the pedia can open from the main menu).
	void patchPediaAmphibModelOrder();
	// MOD - RI - Wall Outline Smoothing: retargets the wall builder's call to the outline
	// tracer (FUN_004cae40) through a hook that turns its 1/3-cell staircases into diagonals
	// and bridges shallow inward notches, outward-only (see SelfMod.cpp). Tuned by the
	// WALL_SMOOTH_* GlobalDefines. Call once at XML post-load, before any city is drawn.
	void patchWallOutline();
	// MOD - RI - Aqueduct Same Area: reroutes the aqueduct source picker's call to
	// CvPlot::getAqueductSourceWeight through a cave that also passes the city being laid
	// out, so sources across water score 0 (see SelfMod.cpp). Both EXE variants via
	// signature. Call once at XML post-load, before any city is drawn.
	void patchAqueductSource();
	// MOD - RI - Farm growth jitter: repoints the plot LSystem priority's 0.0001 random-term
	// multiplier at LSYSTEM_PLOT_PRIORITY_JITTER so crop budgets fill irregularly (see
	// SelfMod.cpp). Both EXE variants via signature. Call once at XML post-load.
	void patchLSystemPlotJitter();
	// MOD - RI - Farm growth offset: subtracts LSYSTEM_CROP_AREA_OFFSET from each goal's
	// yield x iCropAreaMultiplier crop budget (clamped at 0) in the plot LSystem's doLayout,
	// so farms start as just the farmhouse (see SelfMod.cpp). Located by signature. Call
	// once at XML post-load.
	void patchLSystemCropAreaOffset();
	// MOD - RI - Griot flag badge: the unit-flag medallion shows sequence 97 (GriotMedallion)
	// instead of the Great General's 96 when a stack's only leaders are trained ones (see
	// SelfMod.cpp). Call once after gDLL is valid.
	void patchFlagLeaderBadge();
	// MOD - RI - Plot Indicator Bounds: off-screen unit/selection arrows clamp to the current RI HUD
	// instead of the EXE's vanilla 50/165 px margins, with taller corner zones for the lower-left block
	// and the minimap (see SelfMod.cpp). Pixels from the screen edge; a zone with height 0 is off.
	// Installs the patch on the first call; later calls only update the values (read live).
	void setPlotIndicatorBounds(int iTop, int iBottom, int iLeftZoneRight, int iLeftZoneHeight,
			int iRightZoneLeft, int iRightZoneHeight);
private:
	// Writes iCharUnits (clamped 1..127) into the EXE plot-help width push.
	// Locates the operand once, caches its address, then re-applies idempotently.
	void setPlotHelpWidth(int iCharUnits);
	// Writes iPixels (clamped 120..2000) into the EXE mouseover widget-tooltip
	// max-width push (FUN_00616280's PUSH 0x104). Locates the operand once, caches
	// it, re-applies idempotently. Driven by the MainInterface__ToolTipWidth BUG
	// option via refreshPlotHelp(); applies to tooltips built after the change.
	void setToolTipWidth(int iPixels);
	// MOD - RI - recent-events message width: writes iCharUnits (clamped 1..127) into
	// the PUSH 0x3C wrap width of the on-screen event-message text (FUN_00503760).
	// Driven by MainInterface__EventMessageWidth via refreshPlotHelp(); also sets the
	// live control (interface +0x108, vtable-checked) so it applies on the next message.
	void setEventMessageWidth(int iCharUnits);

	// MOD - RI - UI scaling: per-font popup right-margin so widened button-popups
	// stay on-screen (see setPopupXMargin in SelfMod.cpp).
	void setPopupXMargin(int iMarginPx);
	// MOD - RI - UI scaling: per-font popup HEADER font size - rewrites the '4' digit in the
	// EXE's hardcoded "<font=4>%s</font>" popup-header template (see setPopupHeaderFont in SelfMod.cpp).
	void setPopupHeaderFont(int iAsciiDigit);
	// MOD - RI - UI scaling: per-font popup CONTENT reserve - rewrites the hardcoded +200px
	// that the engine (FUN_007c4a73) adds to a bodyless popup's content height (the header/body
	// gap). See setPopupContentReserve in SelfMod.cpp.
	void setPopupContentReserve(int iPx);
	// MOD - RI - UI scaling: per-font popup header/body wrap width - fixes the header/body gap by
	// overriding the header/body label's fixed wrap width [inner+0x168] (seeded to the natural content
	// width) so its preferred height is measured at the widened popup width. See setPopupHeaderWrap.
	void setPopupHeaderWrap(int iWidthPx);
	// MOD - RI - UI scaling: writes width/height imm32s into the shared setup-screen
	// getSize (FUN_0059acf0). Locates the operand pair once, caches it, re-applies
	// idempotently. Driven by patchSetupScreenSize() from the font read.
	void setSetupScreenSize(int iWidth, int iHeight);
	bool m_bPlotIndicatorSizePatched;
	bool m_bAirMissionOpacityPatched;
	bool m_bBuildingRenderLayerPatched;
	unsigned char* m_pPlotHelpWidthOperand; // cached push-imm operand addr (NULL until located)
	int m_iPlotHelpMaxIndividualUnits;
	bool m_bCityBucketPatched;
	bool m_bFlagArtKeyPatched;
	bool m_bBridgeRouteTypePatched;
	bool m_bWASDScrollPatched;
	bool m_bTableRowHeightPatched;
	bool m_bCityBillboardWidthPatched; // MOD - RI - City Billboard Width
	unsigned char* m_pToolTipWidthOperand; // cached tooltip-width push-imm32 operand (NULL until located)
	unsigned char* m_pEventMessageWidthOperand; // MOD - RI - cached event-message PUSH 0x3C imm8 operand (NULL until located)
	unsigned char* m_pEventMessageSetWrap; // MOD - RI - wrap-width setter (FUN_007bc5d3 on V1), from the CALL after the PUSH
	DWORD m_uiEventMessageCtrlVtable; // MOD - RI - vtable the builder installs on the message text control (0 = unknown)
	bool m_bEventMessageLiveWarned; // MOD - RI - vtable-mismatch logged once
	unsigned char* m_pPopupXMarginOperand; // cached SUB EAX,0x14 popup right-margin operand (NULL until located)
	unsigned char* m_pPopupHeaderFontOperand; // cached '4' byte in the "<font=4>%s</font>" popup-header template (NULL until located)
	unsigned char* m_pPopupContentReserveOperand; // cached MOV EAX,0xC8 (+200) imm in FUN_007c4a73 (NULL until located)
	bool m_bPopupMarginCavePatched; // SUB EAX,0x14 -> SUB EAX,[g_iPopupXMargin] imm32 cave installed (one-shot)
	bool m_bPopupMarginCaveFailed;  // cave install was attempted and failed; use the imm8 (cap-127) fallback
	bool m_bPopupHeaderWrapCavePatched; // FUN_00577090 header/body wrap-width override cave installed (one-shot)
	bool m_bPopupHeaderWrapCaveFailed;  // header/body wrap-width cave install attempted and failed
	unsigned char* m_pSetupSizeWidthOperand; // cached setup-screen getSize width imm32 (NULL until located; height = +7)
	bool m_bWorldPickerPatched; // world-picker (globe) size detour installed (one-shot)
	bool m_bMessageBulletPatched; // engine getSymbolID vtable hook installed (one-shot)
	bool m_bCameraMaxDistancePatched; // MOD - RI - map-centering camera distance flip-recalc skip applied (one-shot)
	bool m_bPediaAmphibModelOrderPatched; // MOD - RI - pedia coastal model-order jump retarget applied (one-shot)
	bool m_bWallOutlinePatched; // MOD - RI - Wall Outline Smoothing: tracer hook installed (one-shot)
	bool m_bAqueductSourcePatched; // MOD - RI - Aqueduct Same Area: source-picker cave installed (one-shot)
	bool m_bLSystemPlotJitterPatched; // MOD - RI - Farm growth jitter: priority jitter operand repointed (one-shot)
	bool m_bLSystemCropAreaOffsetPatched; // MOD - RI - Farm growth offset: crop budget cave installed (one-shot)
	bool m_bFlagLeaderBadgePatched; // MOD - RI - Griot flag badge: leader test + badge id patched (one-shot)
	bool m_bPlotIndicatorBoundsPatched; // MOD - RI - Plot Indicator Bounds: install attempted (one-shot)
};

namespace smc
{
	extern Civ4BeyondSwordMods BtS_EXE;
	// True while the native save/load screen is up: set in CvGame::doControl's
	// save/load cases, cleared by any other control.  Gates WASD scroll so
	// W/A/S/D type into the filename field instead of acting as arrows.
	extern bool g_bInSaveLoad;
	// MOD - START - RI - Bug Report
	// Read by RIBugReport.py via CyGame. EXE variant: 0 = unrecognised, 1 = V1
	// (GoG / non-Steam 3.19), 2 = V2 (Steam); see detectExeVersion in SelfMod.cpp.
	int getExeVersion();
	// Link timestamp from this DLL's own PE header (seconds since 1970, UTC).
	// Unlike __DATE__ it changes on every link, not only when one .cpp recompiles.
	int getDLLLinkTime();
	// MOD - END - RI - Bug Report
	// MOD - RI - Turn Log Placement: restores the event log's stored rect onto each new log
	// control instance, then stores the current rect if it changed (Realism Window
	// Placement.ini). Call before every DLL-side toggleTurnLog/showTurnLog and on game save.
	void updateTurnLogPlacement();
	// MOD - START - RI - Gate Wonder
	// Called by CvCity::getBuildingArtInfo: the EXE asks for a building's art right before it
	// places the building's model, so this names the building the next placement is for.
	void wallNoteBuildingArt(CvCity const* pCity, int iBuilding);
	// Called by CvGame::update: lays out again the cities whose gate wonder's gate changed.
	void wallUpdateGateWonders();
	// MOD - END - RI - Gate Wonder
	// MOD - START - RI - Texture Cache Reset
	// Called by CvGame::reset: forgets the D3D hooks' per-texture-pointer verdicts (terrain
	// detail marker, border-dot companion). A load frees the previous map's textures, and a
	// new texture can reuse a freed address and inherit the stale verdict.
	void clearTextureCaches();
	// MOD - END - RI - Texture Cache Reset
	// MOD - START - RI - Load Pacing
	// CvGame::reset opens a load window; the first CvGame::update closes it. Inside it the
	// frame limiter drops early Presents instead of sleeping, so a load runs at full speed
	// while the screen still flips no faster than the cap (no uncapped coil whine).
	void beginLoadPacing();
	void endLoadPacing();
	// MOD - END - RI - Load Pacing
};

#endif
