## RIUIScale
##
## Proportional UI-layout scaling tied to the "UI scaling" font-size option
## (RIUISCALE__FontSize, see Assets/Config/UI Scaling.xml + BugUIScalingOptionsTab).
##
## ANCHORED AT NORMAL. The scale factor is exactly 1.0 for Normal, and scale()
## returns its argument UNCHANGED at Normal (no float, no rounding). So every
## screen that wraps a Normal-baseline pixel constant in RIUIScale.scale(...)
## renders byte-for-byte identically at Normal - the Normal layout needs no
## revalidation. The other sizes scale by the ratio of the reference body font
## (Scaleform "Size3": Small 14 / Normal 18 / Large 22 / Extra Large 26), i.e.
## ~0.78x (Small), ~1.22x (Large), ~1.44x (Extra Large).
##
## The applied index is read ONCE and cached, so all layout math reflects the
## font that was actually rasterized when the theme loaded at game start (the
## .thm the engine read), NOT a dropdown value the player may have changed in the
## Options screen without restarting. (Font glyphs cannot be resized mid-session;
## the layout must match what is really on screen this session.)
##
## Typical use in a screen:
##     import RIUIScale
##     W = RIUIScale.scale(1024)          # panel width grows with the font
##     y += RIUIScale.scale(LINE_HEIGHT)  # row pitch grows with the font
## Wrap the constants that BOUND TEXT (widths, heights, row pitch, min lengths,
## edge margins). Do NOT wrap fixed art sizes (icon buttons, border art) that
## should stay put.
##
## THE THREE WAYS A LAYOUT VALUE MAY DEPEND ON THE FONT SIZE - use nothing else:
##   1. proportional  scale(px) / scaleUp(px) / grow(px) / growUp(px)
##   2. hand-tuned    tuned(small, normal, large, xl) - a nudge that does not follow the
##                    font; exact at the four tuned sizes, interpolated at any other
##   3. either/or     isSmall() / isLarge() / isXL() / hasWideCityButtons() - which art
##                    variant, which text form; never for a pixel value
## Screens never compare getFontIndex() against a literal, index a tuple by it, or do
## arithmetic on it. The list of sizes itself lives in ONE table, _SIZES, below.

import os
import re
import BugOptions
import BugUtil
import CvModName

## ------ Size registry ------------------------------------------------------
## THE one place that lists the font sizes. One row per size, in the order of the
## RIUISCALE__FontSize list in Assets/Config/UI Scaling.xml (the option stores the row
## index). Columns:
##   body pt       - reference body font (Scaleform "Size3") point size in the preset
##   table row h   - mirror of the preset's .Size.ListItem (table row height, px)
##   theme preset  - file copied over Civ4Theme_Common_Active.thm by "Apply font size"
##   wide buttons  - True = the wide city automation button skins (city_btnNN_wide.tga)
## Rows must stay sorted by body pt. To add a size: add a row here, ship its theme
## preset, add the choice to UI Scaling.xml (+ its _LIST text key). Every layout value
## in the screens then follows from scale() / tuned() / the predicates below - a new
## size needs no per-screen code, only tuning where the interpolated value looks off.
_SIZES = (
	# body pt, table row h, theme preset,                             wide buttons
	(14,       20,          "Civ4Theme_Common_Small_Fonts.thm",       False),   # 0 Small
	(18,       24,          "Civ4Theme_Common.thm",                   False),   # 1 Normal (default)
	(22,       32,          "Civ4Theme_Common_Large_Fonts.thm",       False),   # 2 Large
	(26,       40,          "Civ4Theme_Common_ExtraLarge_Fonts.thm",  True),    # 3 Extra Large
)
_NORMAL_INDEX = 1
_BODY_PT = tuple([row[0] for row in _SIZES])
_NORMAL_PT = _BODY_PT[_NORMAL_INDEX]

# The four body point sizes that every tuned() value was hand-tuned at (Small / Normal /
# Large / Extra Large). FIXED: these are the knots of tuned()'s curve, not the list of
# available sizes - do not extend this when adding a size to _SIZES.
_TUNED_PT = (14, 18, 22, 26)
# isXL() threshold: the Extra Large tuning knot.
_XL_PT = _TUNED_PT[3]

_iIndex = None   # cached font-size index (None until first successful read)
_bThemeLogged = False   # one-time diagnostic: log the resolved theme path once

# The engine bakes one of the theme presets into Civ4Theme_Common_Active.thm
# at startup (see the "UI Scaling" Apply button). Its .Size3_Normal point size -
# the "body pt" column of _SIZES - IS the on-screen body font. Reading it is
# authoritative and, unlike the BUG option, works from the main menu too (where
# BUG options are not loaded), so the layout matches the real font everywhere.
# The theme folder is named after the mod: the installer renames it along with modName.
_THEME_SUBDIR = ("Resource", "Themes", CvModName.modName)
_ACTIVE_THEME = "Civ4Theme_Common_Active.thm"
_SIZE3_RE = re.compile(r'\.Size3_Normal\b.*?GFont\(\s*"[^"]*"\s*,\s*"[^"]*"\s*,\s*(\d+)')


def _findActiveTheme():
	"""Absolute path to Civ4Theme_Common_Active.thm, or None. Must work from the MAIN
	MENU, where BugPath.getModDir() returns None (it reads the mod name off the replay,
	which isn't ready yet) and where sys.path entries may be relative. Builds mod-root
	candidates from every source that IS available that early - getRootDir()+Mods/<folder>
	(getRootDir finds CivilizationIV.ini, works at the menu), this module's __file__, and
	sys.path walked up a few levels - and returns the first that actually holds the theme."""
	global _bThemeLogged
	cands = []
	# Mod folder name(s) - pull any ".../Mods/<folder>/..." segment out of sys.path.
	folders = []
	try:
		import sys
		for p in sys.path:
			if not p:
				continue
			s = str(p).replace("\\", "/")
			i = s.lower().find("/mods/")
			if i >= 0:
				folder = s[i + 6:].split("/")[0]
				if folder and folder not in folders:
					folders.append(folder)
	except:
		pass
	if CvModName.modName not in folders:
		folders.append(CvModName.modName)
	# getModDir() (in-game) + getRootDir()/Mods/<folder> (works at the main menu).
	try:
		import BugPath
		d = BugPath.getModDir()
		if d:
			cands.append(d)
		root = BugPath.getRootDir()
		if root:
			for folder in folders:
				cands.append(os.path.join(root, "Mods", folder))
	except:
		pass
	# Install dir from the game exe (available at the main menu; this is how getModDir
	# itself locates the install) + Mods/<folder>.
	try:
		import sys
		exe = getattr(sys, "executable", None)
		if exe:
			exeDir = os.path.dirname(os.path.abspath(exe))
			cands.append(exeDir)
			for folder in folders:
				cands.append(os.path.join(exeDir, "Mods", folder))
	except:
		pass
	# This module's own path: <mod>/Assets/Python/RIUIScale.py -> up 3.
	try:
		here = os.path.abspath(__file__)
		cands.append(os.path.dirname(os.path.dirname(os.path.dirname(here))))
	except:
		pass
	# sys.path entries, walked up 0..3 levels.
	try:
		import sys
		for p in sys.path:
			if not p:
				continue
			try:
				d = os.path.abspath(p)
			except:
				continue
			for _up in range(4):
				cands.append(d)
				d = os.path.dirname(d)
	except:
		pass
	seen = {}
	found = None
	for d in cands:
		if (not d) or (d in seen):
			continue
		seen[d] = 1
		try:
			path = os.path.join(d, _THEME_SUBDIR[0], _THEME_SUBDIR[1], _THEME_SUBDIR[2], _ACTIVE_THEME)
			if os.path.exists(path):
				found = path
				break
		except:
			continue
	if not _bThemeLogged:
		_bThemeLogged = True
		try:
			import CvUtil, sys as _sys
			_exe = getattr(_sys, "executable", None)
			_root = None
			try:
				import BugPath as _bp
				_root = _bp.getRootDir()
			except:
				_root = None
			_file = globals().get("__file__", None)
			CvUtil.pyPrint("RIUIScale: theme=%s exe=%s root=%s file=%s folders=%s (checked %d dirs)"
					% (str(found), str(_exe), str(_root), str(_file), str(folders), len(seen)))
		except:
			pass
	return found


def _themeIndex():
	"""Font-size index (row of _SIZES) from the point size baked into the active theme, or
	None if it can't be located/read/parsed (caller falls back to the BUG option)."""
	path = _findActiveTheme()
	if not path:
		return None
	data = None
	try:
		f = open(path, "r")
		try:
			data = f.read()
		finally:
			f.close()
	except:
		return None
	m = _SIZE3_RE.search(data)
	if m is None:
		return None
	pt = int(m.group(1))
	# Map to the nearest known preset size (exact for the shipped presets).
	iBest = _NORMAL_INDEX
	iBestDelta = None
	for i in range(len(_BODY_PT)):
		d = abs(_BODY_PT[i] - pt)
		if iBestDelta is None or d < iBestDelta:
			iBestDelta = d
			iBest = i
	return iBest


def _index():
	global _iIndex
	if _iIndex is not None:
		return _iIndex
	# PRIMARY: the size actually baked into the theme (the real on-screen font).
	# Works from the main menu, where BUG options are not loaded. Caches only on
	# success, so an early call (before the mod dir resolves) falls through and a
	# later call picks up the real value.
	iTheme = None
	try:
		iTheme = _themeIndex()
	except:
		iTheme = None
	if iTheme is not None:
		_iIndex = iTheme
		return _iIndex
	# FALLBACK: the BUG option, once BUG has loaded it in-game. findOption() returns
	# None instead of raising before options load (getOption raises ConfigError, which
	# at early init derailed entry-point loading), and a miss is NOT cached so it
	# self-heals. Bare except: everything here must be non-fatal to the caller.
	opt = None
	try:
		opt = BugOptions.getOptions().findOption("RIUISCALE__FontSize")
	except:
		opt = None
	if opt is None:
		return _NORMAL_INDEX
	try:
		idx = int(opt.getIndex())
	except:
		idx = _NORMAL_INDEX
	if idx < 0 or idx >= len(_BODY_PT):
		idx = _NORMAL_INDEX
	_iIndex = idx
	return _iIndex


def getFontIndex():
	"""Applied font-size index into _SIZES (cached). For change detection and registry
	lookups ONLY - screens must not compare it against a literal or do arithmetic on it;
	use tuned() for per-size pixel values and the predicates below for either/or choices."""
	return _index()

def getSizeCount():
	return len(_SIZES)

def getNormalIndex():
	return _NORMAL_INDEX

def bodyPt(iIndex=None):
	"Body font point size of size iIndex (default: the applied size)."
	if iIndex is None:
		iIndex = _index()
	if iIndex < 0 or iIndex >= len(_SIZES):
		iIndex = _NORMAL_INDEX
	return _BODY_PT[iIndex]

def themePreset(iIndex):
	"Theme preset file name of size iIndex (the Normal preset if out of range)."
	if iIndex < 0 or iIndex >= len(_SIZES):
		iIndex = _NORMAL_INDEX
	return _SIZES[iIndex][2]

def hasWideCityButtons(iIndex=None):
	"""True if size iIndex (default: the applied size) uses the wide city automation
	button skins. The skins are swapped on disk by "Apply font size" and the button
	controls are widened to match in CvMainInterface - both ask here."""
	if iIndex is None:
		iIndex = _index()
	if iIndex < 0 or iIndex >= len(_SIZES):
		iIndex = _NORMAL_INDEX
	return _SIZES[iIndex][3]

## Size-class predicates, for EITHER/OR choices only (which art variant, short or long
## month names, wrap in <font=3> or not). They compare point sizes, so a size added to
## _SIZES lands in the right class by itself. Pixel values belong in tuned().
def isNormal():
	return bodyPt() == _NORMAL_PT

def isLarge():
	"Larger than Normal (Large AND Extra Large)."
	return bodyPt() > _NORMAL_PT

def isXL():
	"Extra Large or bigger."
	return bodyPt() >= _XL_PT

def isSmall():
	return bodyPt() < _NORMAL_PT

def factor():
	"Scale factor vs Normal. Exactly 1.0 at Normal."
	i = _index()
	if i == _NORMAL_INDEX:
		return 1.0
	return float(_BODY_PT[i]) / float(_BODY_PT[_NORMAL_INDEX])

def scale(px):
	"""Scale a Normal-baseline pixel measurement. Returns px UNCHANGED at Normal
	(identity - no rounding drift); scales by factor() otherwise. Accepts and
	returns an int for pixel use."""
	i = _index()
	if i == _NORMAL_INDEX:
		return px
	return int(round(px * factor()))

def scaleUp(px):
	"""Like scale() but never returns less than px. Use for lower-bound sizes
	(e.g. a minimum panel/box length) that should grow for Large but not shrink
	for Small."""
	v = scale(px)
	if v < px:
		return px
	return v

def unscale(px):
	"""Inverse of scale() - map a scaled measurement back toward the Normal
	baseline. Handy when a value is derived from an already-scaled dimension and
	must be re-expressed at Normal baseline. Identity at Normal."""
	i = _index()
	if i == _NORMAL_INDEX:
		return px
	f = factor()
	if f == 0.0:
		return px
	return int(round(px / f))

def grow(px):
	"""How much scale(px) adds to px: the growth of a Normal-baseline measurement.
	0 at Normal, negative at Small. For shifting or extending something by the amount a
	scaled neighbour grew, e.g. y = 80 + RIUIScale.grow(60)."""
	return scale(px) - px

def growUp(px):
	"Like grow() but never negative (the growth of scaleUp(px)): 0 at Small and Normal."
	return scaleUp(px) - px

def tuned(small, normal, large, xl):
	"""A hand-tuned per-size pixel value that does NOT follow the font proportionally
	(a nudge, a widening, a margin). Give the value at Small / Normal / Large / Extra
	Large; exactly that value comes back at those four sizes. At any other size it is
	interpolated linearly by body point size between the two nearest of the four (past
	either end, the last segment is extended), so a newly added size starts from a
	sensible value instead of needing a new branch in every screen.
	Use scale()/scaleUp()/grow() instead whenever the value IS proportional."""
	aVal = (small, normal, large, xl)
	pt = bodyPt()
	for i in range(len(_TUNED_PT)):
		if pt == _TUNED_PT[i]:
			return aVal[i]
	# Segment to interpolate on: the one containing pt, else the first / last.
	iSeg = len(_TUNED_PT) - 2
	for i in range(len(_TUNED_PT) - 1):
		if pt < _TUNED_PT[i + 1]:
			iSeg = i
			break
	fT = float(pt - _TUNED_PT[iSeg]) / float(_TUNED_PT[iSeg + 1] - _TUNED_PT[iSeg])
	return int(round(aVal[iSeg] + fT * (aVal[iSeg + 1] - aVal[iSeg])))


## ------ Shared HUD metrics -------------------------------------------------
## Values that more than one module must agree on, defined once here.

def hudLowerLeftGrow():
	"""How much wider the lower-left (unit info) HUD panel is than stock. The central
	cluster (plot list, filter buttons, bottom-centre background) shifts right by the
	same amount in all three plot-list renderers: CvMainInterface, PLE, BugUnitPlot."""
	return tuned(0, 0, 0, 90)


## ------ WorldBuilder metrics -----------------------------------------------
## The WorldBuilder (PlatyBuilder/WB*.py) screens share one layout grid. Every value
## below equals the original constant at Normal, so the Normal layout is unchanged.
##   header rows   dropdowns / header texts stacked from the top: Y 20, 50, 80, 110 ...
##   button rows   a 24px +/- button pair with a <font=3> label beside it
##   bottom bar    the Exit text and the page dropdown
##   tables        a whole number of theme-height rows plus a 2px border

def wbRowStep():
	"Pitch of the header rows (a dropdown or a header text per row). 30 at Normal."
	return scaleUp(30)

def wbRowY(iRow):
	"Y of header row iRow (0-based): 20, 50, 80, 110 ... at Normal."
	return 20 + iRow * wbRowStep()

def wbButtonRowStep():
	"Pitch of the +/- button rows: the 24px buttons do not grow, only the text does. 30 at Normal."
	return 20 + scaleUp(10)

def wbLabelDY():
	"Y offset of a <font=3> label from the top of the 24px +/- buttons on its row. 1 at Normal."
	return 15 - scaleUp(14)

def wbBottomBar():
	"Distance of the bottom bar (Exit text, page dropdown) from the screen bottom. 42 at Normal."
	return scaleUp(42)

def wbTableBottom():
	"How far above the screen bottom a full-height table stops. 40 at Normal."
	return wbBottomBar() - 2

def wbRowsHeight(iRows):
	"Height of a table showing iRows rows."
	return iRows * tableRowHeight() + 2

def wbTableHeight(iSpace):
	"Height of the tallest whole-row table that fits in iSpace px."
	return wbRowsHeight(iSpace / tableRowHeight())


## ------ Table row height ---------------------------------------------------
## The default table row height comes FROM THE THEME: Civ4Theme_Table.thm sets the
## table .CellHeight to GFC_Control_Size_ListItem, i.e. the .Size.ListItem value in
## the swapped Civ4Theme_Common_Active.thm. So the row height is now made font-specific
## right there - .ListItem = 20 / 24 / 32 in the Small / Normal / Large presets - and
## every table tracks the font automatically at load, with NO Python patching needed.
## (This corrects the earlier belief that the 24 was a fixed, theme-independent value;
## it wasn't - it was simply 24 in all presets.)
##
## applyTableRowHeight() below + the SelfMod setTableRowHeight detour are KEPT only as a
## targeted tool for overriding a SPECIFIC table's rows at runtime (the theme value is a
## global default); they are no longer called to drive the general font scaling.

ENGINE_TABLE_ROW_H = _SIZES[_NORMAL_INDEX][1]      # the theme's default (.Size.ListItem) at Normal: 24

def tableRowHeight():
	"Table row height for the current font size (px): the registry's mirror of the theme preset."
	return _SIZES[_index()][1]

def applyTableRowHeight(screen, szTableName):
	"""Rescale a just-built table's rows to tableRowHeight() for the current font,
	through the SelfMod-patched setTableRowHeight (which rewrites every row still at
	the engine default 24). No-op at Normal, and harmless if the DLL patch is absent
	(the stock engine method is a dead stub). Call once after the table AND all of
	its rows are built."""
	if isNormal():
		return
	try:
		screen.setTableRowHeight(szTableName, ENGINE_TABLE_ROW_H, tableRowHeight())
	except:
		pass
