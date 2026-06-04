from CvPythonExtensions import *
import CvScreenEnums
import BugOptions

gc = CyGlobalContext()

_MODE_MAP = {0: 6, 1: 4, 2: 3}  # BUG list index -> MINIMAP_WATER_MODE value


def _getTerritoryColor(pPlot):
	"""Python equivalent of CvPlot::plotMinimapColor() for the territory layer."""
	iActiveTeam = gc.getGame().getActiveTeam()
	pCity = pPlot.getPlotCity()
	if pCity and not pCity.isNone() and pCity.isRevealed(iActiveTeam, True):
		return gc.getInfoTypeForString("COLOR_WHITE")
	iOwner = pPlot.getRevealedOwner(iActiveTeam, True)
	if iOwner != PlayerTypes.NO_PLAYER:
		return gc.getPlayerColorInfo(gc.getPlayer(iOwner).getPlayerColor()).getColorTypePrimary()
	return gc.getInfoTypeForString("COLOR_CLEAR")


def applyWaterModeToScreen(screen, fBaseAlpha):
	"""Correct water plot colours on a minimap screen after a full territory repaint.

	fBaseAlpha is the alpha the caller used for all plots (e.g. 0.6 for the
	military advisor).  We leave Full-colour (mode 4) untouched; for
	Semi-transparent we repaint water at fBaseAlpha/2.3; for Off we clear them.
	"""
	iMode = gc.getDefineINT("MINIMAP_WATER_MODE")
	if iMode == 4:  # Full colour - already correct
		return
	iClear = gc.getInfoTypeForString("COLOR_CLEAR")
	pMap = gc.getMap()
	for i in range(pMap.numPlots()):
		pPlot = pMap.plotByIndex(i)
		if not pPlot.isWater():
			continue
		if iMode == 3:  # Off
			screen.setMinimapColor(MinimapModeTypes.MINIMAPMODE_TERRITORY,
					pPlot.getX(), pPlot.getY(), iClear, 0.0)
		else:  # Semi-transparent (iMode == 6)
			screen.setMinimapColor(MinimapModeTypes.MINIMAPMODE_TERRITORY,
					pPlot.getX(), pPlot.getY(), _getTerritoryColor(pPlot),
					fBaseAlpha / 2.3)


def restorePlotColorOnScreen(screen, pPlot, fBaseAlpha):
	"""Repaint one plot with its base territory colour on a minimap screen.

	Mirrors the per-plot result of updateMinimapColorFromMap + applyWaterModeToScreen
	so a temporary overlay (e.g. a military unit dot) can be erased without punching
	a hole through the owner's territory colour.
	"""
	iX, iY = pPlot.getX(), pPlot.getY()
	if pPlot.isWater():
		iMode = gc.getDefineINT("MINIMAP_WATER_MODE")
		if iMode == 3:  # Off
			screen.setMinimapColor(MinimapModeTypes.MINIMAPMODE_TERRITORY,
					iX, iY, gc.getInfoTypeForString("COLOR_CLEAR"), 0.0)
			return
		if iMode != 4:  # Semi-transparent (6)
			screen.setMinimapColor(MinimapModeTypes.MINIMAPMODE_TERRITORY,
					iX, iY, _getTerritoryColor(pPlot), fBaseAlpha / 2.3)
			return
	screen.setMinimapColor(MinimapModeTypes.MINIMAPMODE_TERRITORY,
			iX, iY, _getTerritoryColor(pPlot), fBaseAlpha)


def paintTerritoryOnScreen(screen, fBaseAlpha):
	"""Paint every plot's territory colour on a minimap screen (debug-aware).

	updateMinimapColorFromMap only colours the active player's explored plots.  In
	debug mode the whole map is revealed, so this repaints all plots using
	_getTerritoryColor (which honours bDebug) to colour owned-but-unexplored land.
	"""
	pMap = gc.getMap()
	for i in range(pMap.numPlots()):
		restorePlotColorOnScreen(screen, pMap.plotByIndex(i), fBaseAlpha)


def applyMinimapWaterMode(*args):
	idx = BugOptions.getOption("MainInterface__MinimapWaterMode").getValue()
	gc.setDefineINT("MINIMAP_WATER_MODE", _MODE_MAP.get(idx, 6))
	# C++ updateMinimapColor handles semi-transparent correctly but returns early
	# for water in Off mode, leaving stale colours.  applyWaterModeToScreen fixes both.
	gc.getMap().updateMinimapColor()
	screen = CyGInterfaceScreen("MainInterface", CvScreenEnums.MAIN_INTERFACE)
	applyWaterModeToScreen(screen, 0.75)  # 0.75 = STANDARD_MINIMAP_ALPHA


def onGameStart(argsList):
	applyMinimapWaterMode()

def onLoad(argsList):
	applyMinimapWaterMode()
