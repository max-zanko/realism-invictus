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
private:
	bool m_bPlotIndicatorSizePatched;
	bool m_bAirMissionOpacityPatched;
	bool m_bBuildingRenderLayerPatched;
	bool m_bPlotHelpWidthPatched;
	bool m_bCityBucketPatched;
	bool m_bFlagArtKeyPatched;
};

namespace smc
{
	extern Civ4BeyondSwordMods BtS_EXE;
};

#endif
