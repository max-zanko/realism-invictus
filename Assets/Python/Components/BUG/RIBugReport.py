## RIBugReport
##
## Writes RI_BugReport.txt into the mod's user data folder
## (My Games\Beyond the Sword\<mod folder name>\), next to Settings\. It records the
## mod version and SVN revision, EXE/DLL identity, system and graphics settings, the
## game setup, map, options, players and every non-default BUG option, so bug
## reporters can attach one file instead of answering a dozen questions.
##
## Plain Python file I/O: works with LoggingEnabled = 0 in CivilizationIV.ini.
## Rewritten (overwritten) at game start, on load, at the start of every active
## player turn, and on demand from the BUG System tab button. Every entry point
## swallows its own exceptions; a failed report must never break the game.
##
## The report is a diagnostic file read by the maintainer, not player-facing UI,
## so its contents are deliberately plain English with no TXT_KEYs.

from CvPythonExtensions import *
import os
import sys
import time
import BugPath
import BugOptions
import CvModName

gc = CyGlobalContext()

REPORT_FILE = "RI_BugReport.txt"

# Dropdown index -> label, matching the vanilla Options screen (CvOptionsScreen.py).
LEVEL_LABELS = ("High", "Medium", "Low")
AA_LABELS = ("Off", "2x", "4x", "8x", "16x")

# BUG options that track internal state rather than a user choice.
SKIP_BUG_OPTIONS = ("Core__OptionsScreenOpened",)

# CivilizationIV.ini keys worth seeing in a report. CheatCode is reported as
# set/unset only.
INI_KEYS = ("LoggingEnabled", "MessageLog", "SynchLog", "RandLog", "OverwriteLogs",
			"FullScreen", "ScreenWidth", "ScreenHeight", "Mod")


## Event handlers (wired in Assets/Config/init.xml)

def onGameStart(argsList):
	write("game start")

def onLoad(argsList):
	write("game load")

def onBeginActivePlayerTurn(argsList):
	write("turn start")


## Public API

def getReportDir():
	return BugPath.getDataDir()

def getReportPath():
	return BugPath.join(getReportDir(), REPORT_FILE)

def write(szContext):
	"""Builds and writes the report. Returns the file path, or None on failure."""
	try:
		lines = buildReport(szContext)
		szPath = getReportPath()
		f = open(szPath, "wb")
		try:
			f.write("\r\n".join([_enc(s) for s in lines]) + "\r\n")
		finally:
			f.close()
		return szPath
	except:
		_trace("RIBugReport.write failed")
		return None

def writeAndOpenFolder():
	"""Options-screen button: refresh the report, then open its folder in Explorer."""
	szPath = write("options screen")
	# Never os.startfile here: ShellExecute pumps window messages for seconds with the
	# GIL released, the game's window proc re-enters Python, and python24.dll crashes
	# (access violation, 0xC000041D). A separate explorer.exe process returns at once.
	try:
		szExplorer = BugPath.join(os.environ.get("WINDIR", r"C:\Windows"), "explorer.exe")
		if szPath:
			szArg = '/select,"%s"' % szPath
		else:
			szArg = '"%s"' % getReportDir()
		# _spawnv joins args with spaces and does no quoting of its own.
		os.spawnv(os.P_NOWAIT, szExplorer, ["explorer.exe", szArg])
	except:
		_trace("RIBugReport.writeAndOpenFolder: cannot open folder")


## Report construction

def buildReport(szContext):
	lines = []
	lines.append("Realism Invictus bug report")
	lines.append("Generated: %s (local time), on %s" % (time.strftime("%Y-%m-%d %H:%M:%S"), szContext))
	lines.append("Please attach this whole file, together with your save, when reporting a bug.")
	for section in (_sectionVersion, _sectionSystem, _sectionGraphics, _sectionGame,
					_sectionMap, _sectionOptions, _sectionPlayers, _sectionPlayerOptions,
					_sectionBugOptions):
		lines.append("")
		try:
			section(lines)
		except:
			lines.append("  !! section failed: %s" % _excText())
	return lines

def _header(lines, szTitle):
	lines.append("== %s ==" % szTitle)

def _kv(lines, szKey, value):
	lines.append("  %-28s %s" % (szKey + ":", _u(value)))

def _sectionVersion(lines):
	_header(lines, "Version")
	_kv(lines, "Mod", CvModName.getDisplayNameAndVersion())
	_kv(lines, "Mod folder", BugPath.getModFolder())
	_kv(lines, "Mod name (data folder)", BugPath.getModName())
	_kv(lines, "Mod directory", BugPath.getModDir())
	_kv(lines, "SVN revision on disk", CvModName.getRevision())
	game = gc.getGame()
	if _isGameRunning():
		_kv(lines, "Game started at revision", _rev(game.getStartedRevision()))
		_kv(lines, "Save last written at rev", _rev(game.getSavedRevision()))
		_kv(lines, "Current session revision", _rev(game.getCurrentRevision()))
	_kv(lines, "BtS version", gc.getDefineINT("CIV4_VERSION"))
	fn = getattr(game, "getExeVersion", None)
	if fn is None:
		_kv(lines, "EXE variant", "unknown (DLL lacks getExeVersion - outdated DLL?)")
	else:
		iExe = fn()
		if iExe == 1:
			szExe = "V1 (GoG / non-Steam 3.19)"
		elif iExe == 2:
			szExe = "V2 (Steam)"
		else:
			szExe = "not recognised (%d)" % iExe
		_kv(lines, "EXE variant", szExe)
	szExePath = BugPath.join(BugPath.getAppDir(), "Civ4BeyondSword.exe")
	if BugPath.isfile(szExePath):
		_kv(lines, "EXE size", "%d bytes" % os.path.getsize(szExePath))
	fn = getattr(game, "getDLLLinkTime", None)
	if fn is None:
		_kv(lines, "DLL build", "unknown (DLL lacks getDLLLinkTime - outdated DLL?)")
	else:
		_kv(lines, "DLL build", time.strftime("%Y-%m-%d %H:%M:%S UTC", time.gmtime(fn())))

def _sectionSystem(lines):
	_header(lines, "System")
	_kv(lines, "Windows", _windowsVersion())
	_kv(lines, "Python", sys.version.split()[0])
	_kv(lines, "User folder", BugPath.getRootDir())
	_kv(lines, "Report folder", getReportDir())
	_kv(lines, "NoCustomAssets", BugPath.isNoCustomAssets())
	szCustom = BugPath.join(BugPath.getRootDir(), "CustomAssets")
	if BugPath.isdir(szCustom):
		iFiles = 0
		for root, dirs, files in os.walk(szCustom):
			iFiles += len(files)
		_kv(lines, "CustomAssets files", iFiles)
	else:
		_kv(lines, "CustomAssets files", "no folder")
	ini = _readIni(BugPath.join(BugPath.getRootDir(), "CivilizationIV.ini"))
	if ini is None:
		_kv(lines, "CivilizationIV.ini", "not found")
		return
	for szKey in INI_KEYS:
		if ini.has_key(szKey.lower()):
			_kv(lines, "ini " + szKey, ini[szKey.lower()])
	_kv(lines, "ini CheatCode set", ini.get("cheatcode", "") not in ("", "0"))

def _sectionGraphics(lines):
	_header(lines, "Graphics")
	profile = CyUserProfile()
	_kv(lines, "Resolution", profile.getResolutionString(profile.getResolution()))
	_kv(lines, "Graphics level", _label(LEVEL_LABELS, profile.getGraphicsLevel()))
	_kv(lines, "Render quality", _label(LEVEL_LABELS, profile.getRenderQualityLevel()))
	_kv(lines, "Globe view", _label(LEVEL_LABELS, profile.getGlobeViewRenderLevel()))
	_kv(lines, "Anti-aliasing", _label(AA_LABELS, profile.getAntiAliasing()))
	on = []
	# No getNumGraphicOptionInfos binding; CvOptionsScreen loops over the enum count too.
	for i in range(GraphicOptionTypes.NUM_GRAPHICOPTION_TYPES):
		if profile.getGraphicOption(i):
			on.append(gc.getGraphicOptionsInfoByIndex(i).getType())
	_kv(lines, "Graphic options on", _join(on))

def _sectionGame(lines):
	_header(lines, "Game")
	if not _isGameRunning():
		lines.append("  (no game in progress)")
		return
	game = gc.getGame()
	_kv(lines, "Turn", "%d (year %d), started on turn %d" % (game.getGameTurn(), game.getGameTurnYear(), game.getStartTurn()))
	_kv(lines, "Max turns", game.getMaxTurns())
	_kv(lines, "Difficulty", _type(gc.getHandicapInfo, game.getHandicapType()))
	_kv(lines, "Game speed", _type(gc.getGameSpeedInfo, game.getGameSpeedType()))
	_kv(lines, "Start era", _type(gc.getEraInfo, game.getStartEra()))
	_kv(lines, "Start year", game.getStartYear())
	if game.isPitboss():
		szMode = "Pitboss"
	elif game.isPbem():
		szMode = "PBEM"
	elif game.isHotSeat():
		szMode = "Hotseat"
	elif game.isNetworkMultiPlayer():
		szMode = "Network multiplayer"
	else:
		szMode = "Single player"
	_kv(lines, "Game type", szMode)
	_kv(lines, "Teams at start", game.getInitialNumPlayers())

def _sectionMap(lines):
	_header(lines, "Map")
	if not _isGameRunning():
		lines.append("  (no game in progress)")
		return
	pMap = gc.getMap()
	_kv(lines, "Map script", pMap.getMapScriptName())
	_kv(lines, "Size", "%s (%d x %d)" % (_type(gc.getWorldInfo, pMap.getWorldSize()), pMap.getGridWidth(), pMap.getGridHeight()))
	_kv(lines, "Wrap", "X=%s Y=%s" % (pMap.isWrapX(), pMap.isWrapY()))
	_kv(lines, "Climate", _type(gc.getClimateInfo, pMap.getClimate()))
	_kv(lines, "Sea level", _type(gc.getSeaLevelInfo, pMap.getSeaLevel()))
	# Labels belong to the map script module, so only the selected indices are shown.
	custom = []
	for i in range(pMap.getNumCustomMapOptions()):
		custom.append("%d" % int(pMap.getCustomMapOption(i)))
	_kv(lines, "Custom map options", _join(custom))

def _sectionOptions(lines):
	_header(lines, "Game options")
	if not _isGameRunning():
		lines.append("  (no game in progress)")
		return
	game = gc.getGame()
	on = []
	for i in range(gc.getNumGameOptionInfos()):
		info = gc.getGameOptionInfo(i)
		if info.getVisible() and game.isOption(i):
			on.append(info.getType())
	_kv(lines, "Game options on", _join(on))
	on = []
	for i in range(gc.getNumMPOptionInfos()):
		if game.isMPOption(i):
			on.append(gc.getMPOptionInfo(i).getType())
	_kv(lines, "MP options on", _join(on))
	on = []
	for i in range(gc.getNumVictoryInfos()):
		if game.isVictoryValid(i):
			on.append(gc.getVictoryInfo(i).getType())
	_kv(lines, "Victories enabled", _join(on))

def _sectionPlayers(lines):
	_header(lines, "Players")
	if not _isGameRunning():
		lines.append("  (no game in progress)")
		return
	iActive = gc.getGame().getActivePlayer()
	for i in range(gc.getMAX_CIV_PLAYERS()):
		player = gc.getPlayer(i)
		if not player.isEverAlive():
			continue
		if player.isHuman():
			szWho = "HUMAN"
		else:
			szWho = "AI"
		if i == iActive:
			szWho += " (active)"
		if player.isAlive():
			szAlive = "alive"
		else:
			szAlive = "dead"
		lines.append("  %2d  team %2d  %-14s %-6s %s / %s / %s" % (i, player.getTeam(), szWho, szAlive,
				_type(gc.getCivilizationInfo, player.getCivilizationType()),
				_type(gc.getLeaderHeadInfo, player.getLeaderType()),
				_type(gc.getHandicapInfo, player.getHandicapType())))

def _sectionPlayerOptions(lines):
	_header(lines, "Player options (Options screen, Game tab)")
	profile = CyUserProfile()
	on = []
	for i in range(gc.getNumPlayerOptionInfos()):
		if profile.getPlayerOption(i):
			on.append(gc.getPlayerOptionsInfoByIndex(i).getType())
	_kv(lines, "On", _join(on))

def _sectionBugOptions(lines):
	_header(lines, "BUG options differing from default")
	options = BugOptions.getOptions().options
	ids = options.keys()
	ids.sort()
	iCount = 0
	for szId in ids:
		option = options[szId]
		# Only options stored in an INI file; linked/unsaved ones mirror or reset.
		if not isinstance(option, BugOptions.IniMixin) or szId in SKIP_BUG_OPTIONS:
			continue
		try:
			value = option.getRealValue()
			default = option.getDefault()
		except:
			continue
		if value != default:
			lines.append("  %s = %s (default %s)" % (szId, _u(value), _u(default)))
			iCount += 1
	if iCount == 0:
		lines.append("  (all at defaults)")


## Helpers

def _isGameRunning():
	try:
		return gc.getMap().numPlots() > 0 and gc.getGame().getActivePlayer() >= 0
	except:
		return False

def _label(labels, iIndex):
	if 0 <= iIndex < len(labels):
		return "%s (%d)" % (labels[iIndex], iIndex)
	return "unknown (%d)" % iIndex

def _rev(iRev):
	if iRev < 0:
		return "unknown"
	return iRev

def _type(getter, iIndex):
	iIndex = int(iIndex)
	if iIndex < 0:
		return "none"
	return getter(iIndex).getType()

def _join(items):
	if not items:
		return "(none)"
	return ", ".join([_u(s) for s in items])

def _u(value):
	if isinstance(value, unicode):
		return value
	if isinstance(value, str):
		return value.decode("latin-1")
	return unicode(str(value))

def _enc(s):
	return _u(s).encode("utf-8", "replace")

def _readIni(szPath):
	"""Returns {lowercased key: value} for a flat Civ4-style ini, or None."""
	if not BugPath.isfile(szPath):
		return None
	result = {}
	f = open(szPath, "r")
	try:
		for szLine in f.readlines():
			szLine = szLine.split(";", 1)[0].strip()
			if not szLine or szLine.startswith("[") or "=" not in szLine:
				continue
			szKey, szValue = szLine.split("=", 1)
			result[szKey.strip().lower()] = szValue.strip()
	finally:
		f.close()
	return result

def _windowsVersion():
	# sys.getwindowsversion() lies (6.2) on Win8.1+ for the unmanifested Civ4 EXE,
	# so read the real values from the registry.
	try:
		import _winreg
		key = _winreg.OpenKey(_winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\Microsoft\Windows NT\CurrentVersion")
		values = {}
		try:
			for szName in ("ProductName", "DisplayVersion", "CurrentBuild"):
				try:
					values[szName] = str(_winreg.QueryValueEx(key, szName)[0])
				except:
					values[szName] = ""
		finally:
			_winreg.CloseKey(key)
		szProduct = values["ProductName"]
		# Windows 11 still reports "Windows 10" as ProductName; build 22000+ is Windows 11.
		try:
			if int(values["CurrentBuild"]) >= 22000:
				szProduct = szProduct.replace("Windows 10", "Windows 11")
		except ValueError:
			pass
		return "%s %s (build %s)" % (szProduct, values["DisplayVersion"], values["CurrentBuild"])
	except:
		return "unknown"

def _excText():
	info = sys.exc_info()
	return "%s: %s" % (info[0], info[1])

def _trace(szMsg):
	try:
		import BugUtil
		BugUtil.trace(szMsg)
	except:
		pass
