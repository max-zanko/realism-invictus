from CvPythonExtensions import *
import CvUtil
import ScreenInput
import CvScreenEnums
import WBGameDataScreen
import WBCityEditScreen
import CvPlatyBuilderScreen
import RIUIScale
gc = CyGlobalContext()

iScriptPlayer = 0
bHeadquarter = False
iOwnerType = 0
lCities = []

class WBCorporationScreen:

	def __init__(self):
		self.iTable_Y = RIUIScale.wbRowY(2)

	def interfaceScreen(self, iPlayerX):
		screen = CyGInterfaceScreen("WBCorporationScreen", CvScreenEnums.WB_CORPORATION)
		global iScriptPlayer
		iScriptPlayer = iPlayerX

		screen.setRenderInterfaceOnly(True)
		screen.addPanel("MainBG", u"", u"", True, False, -10, -10, screen.getXResolution() + 20, screen.getYResolution() + 20, PanelStyles.PANEL_STYLE_MAIN)
		screen.showScreen(PopupStates.POPUPSTATE_IMMEDIATE, False)
		screen.setText("WBScriptExit", "Background", "<font=4>" + CyTranslator().getText("TXT_KEY_PEDIA_SCREEN_EXIT", ()).upper() + "</font>", CvUtil.FONT_RIGHT_JUSTIFY, screen.getXResolution() - 30, screen.getYResolution() - RIUIScale.wbBottomBar(), -0.1, FontTypes.TITLE_FONT, WidgetTypes.WIDGET_CLOSE_SCREEN, -1, -1)

		screen.addDropDownBoxGFC("CurrentPage", 20, screen.getYResolution() - RIUIScale.wbBottomBar(), screen.getXResolution()/5, WidgetTypes.WIDGET_GENERAL, -1, -1, FontTypes.GAME_FONT)
		screen.addPullDownString("CurrentPage", CyTranslator().getText("TXT_KEY_WB_PLAYER_DATA", ()), 0, 0, False)
		screen.addPullDownString("CurrentPage", CyTranslator().getText("TXT_KEY_WB_TEAM_DATA", ()), 1, 1, False)
		screen.addPullDownString("CurrentPage", CyTranslator().getText("TXT_KEY_PEDIA_CATEGORY_RELIGION", ()), 8, 8, False)
		screen.addPullDownString("CurrentPage", CyTranslator().getText("TXT_KEY_WB_SCRIPT_DATA", ()), 9, 9, True)
		screen.addPullDownString("CurrentPage", CyTranslator().getText("TXT_KEY_INFO_SCREEN", ()), 11, 11, False)

		screen.addDropDownBoxGFC("CurrentPlayer", 20, 20, screen.getXResolution()/5, WidgetTypes.WIDGET_GENERAL, -1, -1, FontTypes.GAME_FONT)
		for i in xrange(gc.getMAX_PLAYERS()):
			pPlayerX = gc.getPlayer(i)
			if pPlayerX.isEverAlive():
				sText = pPlayerX.getName()
				if not pPlayerX.isAlive():
					sText = "*" + sText
				if pPlayerX.isTurnActive():
					sText = "[" + sText + "]"
				screen.addPullDownString("CurrentPlayer", sText, i, i, i == iScriptPlayer)

		self.placeScript()

	def placeScript(self):
		screen = CyGInterfaceScreen("WBCorporationScreen", CvScreenEnums.WB_CORPORATION)
		pPlayer = gc.getPlayer(iScriptPlayer)

		iX = 20
		iY = RIUIScale.wbRowY(1) + 10
		iWidth = screen.getXResolution() - 40
		iHeight = screen.getYResolution() - iY - 80

		sLabel = CyTranslator().getText("[COLOR_SELECTED_TEXT]", ()) + "<font=3b>" + CyTranslator().getText("TXT_KEY_WB_SCRIPT_DATA", ()) + "</color></font>"
		screen.setText("EditScriptLabel", "Background", sLabel, CvUtil.FONT_CENTER_JUSTIFY, screen.getXResolution()/2, iY, -0.1, FontTypes.TITLE_FONT, WidgetTypes.WIDGET_GENERAL, -1, -1)

		iY += RIUIScale.scaleUp(25)
		iHeight -= RIUIScale.scaleUp(25)
		screen.addPanel("ScriptPanel", "", "", False, False, iX, iY, iWidth, iHeight, PanelStyles.PANEL_STYLE_IN)
		screen.addMultilineText("ScriptText", pPlayer.getScriptData().decode("latin-1"), iX + 4, iY + 4, iWidth - 8, iHeight - 8, WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)

	def handleInput(self, inputClass):
		screen = CyGInterfaceScreen("WBCorporationScreen", CvScreenEnums.WB_CORPORATION)
		global iScriptPlayer

		if inputClass.getFunctionName() == "CurrentPage":
			iIndex = screen.getPullDownData("CurrentPage", screen.getSelectedPullDownID("CurrentPage"))
			if iIndex == 0:
				import WBPlayerScreen
				WBPlayerScreen.WBPlayerScreen().interfaceScreen(iScriptPlayer)
			elif iIndex == 1:
				import WBTeamScreen
				WBTeamScreen.WBTeamScreen().interfaceScreen(gc.getPlayer(iScriptPlayer).getTeam())
			elif iIndex == 8:
				import WBReligionScreen
				WBReligionScreen.WBReligionScreen().interfaceScreen(iScriptPlayer)
			elif iIndex == 11:
				import WBInfoScreen
				WBInfoScreen.WBInfoScreen().interfaceScreen(iScriptPlayer)

		elif inputClass.getFunctionName() == "CurrentPlayer":
			iScriptPlayer = screen.getPullDownData("CurrentPlayer", screen.getSelectedPullDownID("CurrentPlayer"))
			self.placeScript()

		elif inputClass.getFunctionName() == "EditScriptLabel":
			import Popup
			pPlayer = gc.getPlayer(iScriptPlayer)
			raw = pPlayer.getScriptData()
			safe_parts = []
			for c in raw:
				bval = ord(c)
				if bval < 32 or bval > 126 or c == "%":
					safe_parts.append("%%%02X" % bval)
				else:
					safe_parts.append(c)
			safe = "".join(safe_parts)
			if len(safe) > 250:
				import Popup
				popup = Popup.PyPopup(1112, EventContextTypes.EVENTCONTEXT_ALL)
				popup.setHeaderString(CyTranslator().getText("TXT_KEY_WB_SCRIPT_DATA", ()))
				popup.setBodyString(CyTranslator().getText("TXT_KEY_WB_SCRIPT_DATA_TOO_LARGE", (str(len(raw)),)))
				popup.scaleForFont(400, 175)   # MOD - RI - UI scaling: font-adaptive resize+reposition (no-op at Small/Normal)
				popup.launch()
				return
			popup = Popup.PyPopup(1111, EventContextTypes.EVENTCONTEXT_ALL)
			popup.setHeaderString(CyTranslator().getText("TXT_KEY_WB_SCRIPT_DATA", ()))
			popup.setUserData((iScriptPlayer,))
			popup.createEditBox(safe)
			popup.scaleForFont(400, 175)   # MOD - RI - UI scaling: font-adaptive resize+reposition (no-op at Small/Normal)
			popup.launch()
			return

		return 1

	def update(self, fDelta):
		return 1
