#pragma once
#ifndef SELF_MOD_H
#define SELF_MOD_H

/*	smcpoc: Let's put all runtime patches for Civ4BeyondSword.exe (v3.19)
	in a single place. (But, so far, there's only one.) */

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
	// Write "ART_UNITGROUP_FLAG_xxx_UI" (true) or restore (false).
	// No-op until patchFlagArtKey() has succeeded.
	void setUIFlagKey(bool bUI);
	// Routes per-tile bridge art through g_pBridgeArtKey so all six Realism
	// route types reach their correct bridge NIF slot instead of defaulting
	// to ROUTE_BRIDGE.  Call once after gDLL is valid.
	void patchBridgeRouteType();
	// Mirrors WASD onto the arrow keys via an IAT hook on GetKeyState/
	// GetAsyncKeyState, so the engine's native camera scroll responds to WASD.
	void patchWASDScroll();
private:
	// Writes iCharUnits (clamped 1..127) into the EXE plot-help width push.
	// Locates the operand once, caches its address, then re-applies idempotently.
	void setPlotHelpWidth(int iCharUnits);
	bool m_bPlotIndicatorSizePatched;
	bool m_bAirMissionOpacityPatched;
	bool m_bBuildingRenderLayerPatched;
	unsigned char* m_pPlotHelpWidthOperand; // cached push-imm operand addr (NULL until located)
	int m_iPlotHelpMaxIndividualUnits;
	bool m_bCityBucketPatched;
	bool m_bFlagArtKeyPatched;
	bool m_bBridgeRouteTypePatched;
	bool m_bWASDScrollPatched;
};

namespace smc
{
	extern Civ4BeyondSwordMods BtS_EXE;
	// True while the native save/load screen is up: set in CvGame::doControl's
	// save/load cases, cleared by any other control.  Gates WASD scroll so
	// W/A/S/D type into the filename field instead of acting as arrows.
	extern bool g_bInSaveLoad;
};

#endif
