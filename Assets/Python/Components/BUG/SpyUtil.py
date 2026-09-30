## SpyUtil
##
## Tracks each player's espionage point values per player to provide access to spending levels.
##
## Copyright (c) 2009 The BUG Mod.
##
## Author: EmperorFool, ruff_hi

from CvPythonExtensions import *
import BugUtil
import PlayerUtil
import BugData
import BugCore

gc = CyGlobalContext()


## Tracking Values for Previous and Current Turns

g_iTurn = None
g_values = None

# gets the total spending over the prior turn by playerOrID
# limits the spending to players known to 'ActiveplayerOrID' if provided
def getSpending(playerOrID, ActiveplayerOrID=None):
	if ActiveplayerOrID != None:
		pActiveTeam = PlayerUtil.getPlayerTeam(ActiveplayerOrID)

	iTotal = 0
	for targetTeam in PlayerUtil.teams(True, None, False):
		if (ActiveplayerOrID == None
		or pActiveTeam.isHasMet(targetTeam.getID())):
			iTotal += getDifferenceByTeam(PlayerUtil.getPlayerTeam(playerOrID), targetTeam.getID())
	return iTotal

def getDifferenceByPlayer(playerOrID, targetPlayerOrID=None):
	if targetPlayerOrID is None:
		return getDifferenceByTeam(PlayerUtil.getPlayerTeam(playerOrID))
	else:
		return getDifferenceByTeam(PlayerUtil.getPlayerTeam(playerOrID), PlayerUtil.getPlayerTeamID(targetPlayerOrID))

def getDifferenceByTeam(teamOrID, targetTeamOrID=None):
	eTeam, team = PlayerUtil.getTeamAndID(teamOrID)
	if targetTeamOrID is None:
		eTargetTeam = PlayerUtil.getActiveTeamID()
	else:
		eTargetTeam = PlayerUtil.getTeamID(targetTeamOrID)
	iPrevious = getPreviousValueByTeam(eTeam, eTargetTeam)
	if iPrevious is not None:
		return team.getEspionagePointsAgainstTeam(eTargetTeam) - iPrevious
	else:
		return 0

def getPreviousValueByTeam(teamOrID, targetTeamOrID=None):
	global g_values, g_iTurn
	if g_iTurn is None:
		load()
	if g_iTurn == gc.getGame().getGameTurn() - 1 and g_values:
		eTeam = PlayerUtil.getTeamID(teamOrID)
		if targetTeamOrID is None:
			eTargetTeam = PlayerUtil.getActiveTeamID()
		else:
			eTargetTeam = PlayerUtil.getTeamID(targetTeamOrID)
		if eTeam in g_values:
			return g_values[eTeam][eTargetTeam]
	return None

def getCurrentValuesByTeam():
	valuesByTeam = {}
	for team in PlayerUtil.teams(True, None, False):
		valuesByTeam[team.getID()] = values = []
		for targetTeam in PlayerUtil.teams():
			values.append(team.getEspionagePointsAgainstTeam(targetTeam.getID()))
	return valuesByTeam


## Storing Values for Previous Turn

STORAGE_VERSION = 1

SD_MOD_ID = "SpyUtil"
SD_VERSION_ID = "version"
SD_TURN_ID = "turn"
SD_VALUES_ID = "values"

def clear():
	global g_values, g_iTurn
	g_iTurn = gc.getGame().getGameTurn() - 1
	g_values = None

def load():
	global g_values, g_iTurn
	clear()
	data = BugData.getTable(SD_MOD_ID).data
	BugUtil.debug("SpyUtil - loaded: %s", data)
	if SD_VERSION_ID in data:
		if data[SD_VERSION_ID] == 1:
			g_iTurn = data[SD_TURN_ID]
			if g_iTurn != gc.getGame().getGameTurn() - 1:
				BugUtil.warn("SpyUtil - incorrect previous game turn found, ignoring")
			else:
				g_values = data[SD_VALUES_ID]
		elif data[SD_VERSION_ID] > 1:
			BugUtil.warn("SpyUtil - newer format version detected, ignoring")
		print ("SpyUtil scriptdata on load", data)
	else:
		BugUtil.debug("SpyUtil - no data found")

def store():
	global g_values, g_iTurn
	g_iTurn = gc.getGame().getGameTurn()
	g_values = getCurrentValuesByTeam()
	data = {
		SD_VERSION_ID: STORAGE_VERSION,
		SD_TURN_ID: g_iTurn,
		SD_VALUES_ID: g_values
	}
	BugData.getTable(SD_MOD_ID).setData(data)
	BugUtil.debug("SpyUtil - stored: %s", data)
	print ("SpyUtil scriptdata on save", data)


## Event Handlers

def onGameStart(argsList):
	clear()

def onGameLoad(argsList):
	load()

def onPythonReloaded(argsList):
	load()

# MOD - START - RI - Espionage minimum spread
MSG_SET_ESPIONAGE_AUTOMATED = 510	# 500/501 are taken by CvStrategyOverlay

def onModNetMessage(argsList):
	iData1, iData2, iData3, iData4, iData5 = argsList
	if iData1 == MSG_SET_ESPIONAGE_AUTOMATED:
		gc.getPlayer(iData2).setEspionageAutomated(iData3 != 0)
		return 1
	return 0
# MOD - END - RI - Espionage minimum spread

def onBeginPlayerTurn(argsList):
	iGameTurn, iPlayer = argsList
	if iPlayer != PlayerUtil.getActivePlayerID():
		return
	store()
	applyAutomatedEspionageWeights()


## Automated espionage-point allocation
##
## When the "Automate Espionage Weights" advisor toggle is on, run the same AI routine that
## sets per-rival spending weights and push the result through the normal (synced) weight-change
## message path. Only the active player's own machine sends, so this is multiplayer-safe.

def isAutomateWeights():
	try:
		return bool(BugCore.game.BetterEspionage.isAutomateWeights())
	except Exception, e:
		return False

def setAutomateWeights(bValue):
	try:
		BugCore.game.BetterEspionage.setAutomateWeights(bool(bValue))
		import BugOptions
		BugOptions.write()
	except Exception, e:
		BugUtil.warn("SpyUtil - could not set Automate Weights option: %s", e)

def applyAutomatedEspionageWeights():
	iPlayer = PlayerUtil.getActivePlayerID()
	if iPlayer < 0:
		return
	pPlayer = gc.getPlayer(iPlayer)
	if not pPlayer.isAlive() or not pPlayer.isHuman():
		return
	if gc.getGame().isOption(GameOptionTypes.GAMEOPTION_NO_ESPIONAGE):
		return
	# MOD - START - RI - Espionage minimum spread
	# Mirror the per-user toggle into synced game state so the DLL reserves 1 EP per known civ
	# for automated humans only (manual allocation stays untouched).
	bAuto = isAutomateWeights()
	if pPlayer.isEspionageAutomated() != bAuto:
		CyMessageControl().sendModNetMessage(MSG_SET_ESPIONAGE_AUTOMATED, iPlayer, int(bAuto), -1, -1)
	# MOD - END - RI - Espionage minimum spread
	if not bAuto:
		return
	for entry in pPlayer.getEspionageWeightSuggestions():
		iTeam = entry[0]
		iDelta = entry[1] - pPlayer.getEspionageSpendingWeightAgainstTeam(iTeam)
		if iDelta != 0:
			CyMessageControl().sendEspionageSpendingWeightChange(iTeam, iDelta)
