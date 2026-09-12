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

import os
import re
import BugOptions
import BugUtil

# Reference body-font (Scaleform Size3) point sizes, indexed by the RIUISCALE__FontSize
# list order: 0 Small / 1 Normal / 2 Large / 3 Extra Large. Must stay in sync with the
# theme presets (Civ4Theme_Common*_.thm) and the option's choice order. isLarge() is
# ">Normal", so index 3 automatically inherits every Large layout path; factor() = pt/18.
_BODY_PT = (14, 18, 22, 26)
_NORMAL_INDEX = 1

_iIndex = None   # cached font-size index (None until first successful read)
_bThemeLogged = False   # one-time diagnostic: log the resolved theme path once

# The engine bakes one of the three theme presets into Civ4Theme_Common_Active.thm
# at startup (see the "UI Scaling" Apply button). Its .Size3_Normal point size -
# 14 Small / 18 Normal / 22 Large - IS the on-screen body font. Reading it is
# authoritative and, unlike the BUG option, works from the main menu too (where
# BUG options are not loaded), so the layout matches the real font everywhere.
_THEME_SUBDIR = ("Resource", "Themes", "Realism")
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
	if "Realism" not in folders:
		folders.append("Realism")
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
	"""Font-size index (0/1/2) from the point size baked into the active theme, or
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
	"Applied font-size index: 0 Small, 1 Normal, 2 Large, 3 Extra Large (cached)."
	return _index()

def isNormal():
	return _index() == _NORMAL_INDEX

def isLarge():
	return _index() > _NORMAL_INDEX
	
def isXL():
	return _index() > _NORMAL_INDEX + 1

def isSmall():
	return _index() < _NORMAL_INDEX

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

ENGINE_TABLE_ROW_H = 24                            # the theme's default (.Size.ListItem) at Normal
_TABLE_ROW_H = (20, ENGINE_TABLE_ROW_H, 32, 40)    # per index: Small / Normal / Large / Extra Large (mirror of the theme presets)

def tableRowHeight():
	"Tuned table row height for the current font size (px)."
	return _TABLE_ROW_H[_index()]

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
