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
	void patchPlotHelpWidth();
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
private:
	bool m_bPlotIndicatorSizePatched;
	bool m_bAirMissionOpacityPatched;
	bool m_bBuildingRenderLayerPatched;
	bool m_bPlotHelpWidthPatched;
	bool m_bCityBucketPatched;
	bool m_bFlagArtKeyPatched;
	bool m_bBridgeRouteTypePatched;
};

namespace smc
{
	extern Civ4BeyondSwordMods BtS_EXE;
};

#endif
