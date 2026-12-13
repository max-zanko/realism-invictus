## Sid Meier's Civilization 4
## Copyright Firaxis Games 2005
from CvPythonExtensions import *
import CvUtil
import CvPediaPage
import RIUIScale
import ReligionUtil # MOD - RI - Scenario-Only Religions

# globals
gc = CyGlobalContext()
ArtFileMgr = CyArtFileMgr()
localText = CyTranslator()

class CvPediaTech(CvPediaPage.CvPediaPage):
	"Civilopedia Screen for Techs"

	def __init__(self, section):
		super(CvPediaTech, self).__init__(section, CivilopediaPageTypes.CIVILOPEDIA_PAGE_TECHNOLOGY, WidgetTypes.WIDGET_PEDIA_JUMP_TO_TECH, "Tech")

		self.eTech = -1

		self.eMode = CivilopediaModeTypes.CIVILOPEDIA_MODE_ALL
		self.eCivilization = 0

		self.COST_ID = self.szWidget + "Cost"
		self.COST_BASE_ID = self.szWidget + "CostBase"  # MOD - RI - Pedia base values
		self.QUOTE_PANEL_ID = self.szWidget + "QuotePanel"
		self.QUOTE_TEXT_ID = self.szWidget + "QuoteText"
		self.PREREQ_PANEL_ID = self.szWidget + "PrereqPanel"
		self.LEADS_TO_PANEL_ID = self.szWidget + "LeadsToPanel"
		self.UNIT_PANEL_ID = self.szWidget + "UnitsPanel"
		self.BUILDING_PANEL_ID = self.szWidget + "BuildingsPanel"
		self.IMPROVEMENT_PANEL_ID = self.szWidget + "ImprovementsPanel"
		self.SPECIAL_PANEL_ID = self.szWidget + "SpecialPanel"
		self.SPECIAL_TEXT_ID = self.szWidget + "SpecialText"

	def getData(self):
		return (self.eTech, -1)

	def setData(self, eTech, iPageData2):
		if (self.eTech != eTech):
			self.clear()
			self.eTech = eTech

	def getInfo(self):
		return gc.getTechInfo(self.eTech)

	def setMode(self, eMode):
		if (gc.getGame().getActivePlayer() == -1 and eMode == CivilopediaModeTypes.CIVILOPEDIA_MODE_ACTIVE_PLAYER):
			eMode = CivilopediaModeTypes.CIVILOPEDIA_MODE_ALL

		if (self.eMode == eMode):
			return

		self.eMode = eMode

		if (not self.isEmpty()):
			self.clear()
			self.calculateLayout()
			if (self.getScreen().isActive()):
				self.draw()

	def setCivilization(self, eCivilization):
		if (self.eCivilization == eCivilization):
			return

		self.eCivilization = eCivilization

		if (self.eMode == CivilopediaModeTypes.CIVILOPEDIA_MODE_CIVILIZATION and not self.isEmpty()):
			self.clear()
			self.calculateLayout()
			if (self.getScreen().isActive()):
				self.draw()

	def updatePlayerContext(self):
		ePlayer = gc.getGame().getActivePlayer()
		if (ePlayer != -1):
			self.setMode(CivilopediaModeTypes.CIVILOPEDIA_MODE_ACTIVE_PLAYER)
		else:
			self.setMode(CivilopediaModeTypes.CIVILOPEDIA_MODE_ALL)

	def getEffectivePlayer(self):
		if (self.eMode == CivilopediaModeTypes.CIVILOPEDIA_MODE_ACTIVE_PLAYER):
			return gc.getGame().getActivePlayer()
		return -1

	def getEffectiveCivilizationInfo(self):
		if (self.eMode == CivilopediaModeTypes.CIVILOPEDIA_MODE_ACTIVE_PLAYER):
			ePlayer = gc.getGame().getActivePlayer()
			if (ePlayer != -1):
				return gc.getCivilizationInfo(gc.getPlayer(ePlayer).getCivilizationType())
		elif (self.eMode == CivilopediaModeTypes.CIVILOPEDIA_MODE_CIVILIZATION):
			return gc.getCivilizationInfo(self.eCivilization)
		return None

	def getSpecialText(self):
		if (self.eMode == CivilopediaModeTypes.CIVILOPEDIA_MODE_ACTIVE_PLAYER):
			return CyGameTextMgr().getTechHelp(self.eTech, True, True, False, False, -1)[1:]
		elif (self.eMode == CivilopediaModeTypes.CIVILOPEDIA_MODE_CIVILIZATION):
			return CyGameTextMgr().getTechHelpCiv(self.eTech, True, False, False, -1, self.eCivilization)[1:]
		return CyGameTextMgr().getTechHelp(self.eTech, True, False, False, False, -1)[1:]

	def calculateLayout(self):
		self.calculateTitleLayout()
		self.calculateTwoColumnLayout(50 + RIUIScale.scaleUp(368), 0)
		self.calculateSynopsisLayout(self.COLUMN1_W)

		self.COST_X = self.STATS_X
		self.COST_Y = self.STATS_Y

		self.QUOTE_PANEL_X = self.COLUMN2_X
		self.QUOTE_PANEL_Y = self.PAGE_CONTENT_Y
		self.QUOTE_PANEL_W = self.COLUMN2_W
		self.QUOTE_PANEL_H = self.SYNOPSIS_PANEL_H

		self.PREREQ_PANEL_X = self.COLUMN1_X
		self.PREREQ_PANEL_Y = self.SYNOPSIS_PANEL_Y + self.SYNOPSIS_PANEL_H + self.main.COMMON_MARGIN_H
		self.PREREQ_PANEL_W = self.COLUMN1_W
		self.PREREQ_PANEL_H = self.main.COMMON_ICON_PANEL_SIZE

		self.LEADS_TO_PANEL_X = self.COLUMN2_X
		self.LEADS_TO_PANEL_Y = self.QUOTE_PANEL_Y + self.QUOTE_PANEL_H + self.main.COMMON_MARGIN_H
		self.LEADS_TO_PANEL_W = self.COLUMN2_W
		self.LEADS_TO_PANEL_H = self.main.COMMON_ICON_PANEL_SIZE

		self.BUILDING_PANEL_X = self.COLUMN1_X
		self.BUILDING_PANEL_Y = self.PREREQ_PANEL_Y + self.PREREQ_PANEL_H + self.main.COMMON_MARGIN_H
		self.BUILDING_PANEL_W = self.COLUMN1_W
		self.BUILDING_PANEL_H = self.main.COMMON_ICON_PANEL_SIZE

		self.UNIT_PANEL_X = self.COLUMN2_X
		self.UNIT_PANEL_Y = self.LEADS_TO_PANEL_Y + self.LEADS_TO_PANEL_H + self.main.COMMON_MARGIN_H
		self.UNIT_PANEL_W = self.COLUMN2_W
		self.UNIT_PANEL_H = self.main.COMMON_ICON_PANEL_SIZE

		self.SPECIAL_PANEL_X = self.COLUMN1_X
		self.SPECIAL_PANEL_Y = self.BUILDING_PANEL_Y + self.BUILDING_PANEL_H + self.main.COMMON_MARGIN_H
		self.SPECIAL_PANEL_W = self.COLUMN1_W
		self.SPECIAL_PANEL_H = self.main.PAGE_AREA_H - (self.SPECIAL_PANEL_Y - self.main.PAGE_AREA_Y)

		self.IMPROVEMENT_PANEL_X = self.COLUMN2_X
		self.IMPROVEMENT_PANEL_Y = self.UNIT_PANEL_Y + self.UNIT_PANEL_H + self.main.COMMON_MARGIN_H
		self.IMPROVEMENT_PANEL_W = self.COLUMN2_W
		self.IMPROVEMENT_PANEL_H = self.main.COMMON_ICON_PANEL_SIZE

		self.CIVILOPEDIA_PANEL_X = self.COLUMN2_X
		self.CIVILOPEDIA_PANEL_Y = self.IMPROVEMENT_PANEL_Y + self.IMPROVEMENT_PANEL_H + self.main.COMMON_MARGIN_H
		self.CIVILOPEDIA_PANEL_W = self.COLUMN2_W
		self.CIVILOPEDIA_PANEL_H = self.main.PAGE_AREA_Y + self.main.PAGE_AREA_H - self.CIVILOPEDIA_PANEL_Y

	def draw(self):
		if (not self.isEmpty()):
			return

		screen = self.getScreen()
		info = self.getInfo()
		ePlayer = self.getEffectivePlayer()

		self.drawTitle(screen, info, ePlayer)
		self.drawSynopsis(screen, info, ePlayer)
		self.drawPrereqs(screen, info)
		self.drawLeadsTo(screen)
		self.drawUnits(screen)
		self.drawBuildings(screen)
		self.drawImprovements(screen)
		self.drawSpecial(screen, self.getSpecialText())
		self.drawQuote(screen, info)
		self.drawCivilopedia(screen, info, "TXT_KEY_CIVILOPEDIA_HISTORY")

	def drawStats(self, screen, info, ePlayer):
		# MOD - START - RI - Pedia base values
		iBaseCost = info.getResearchCost()
		iCost = iBaseCost
		if (ePlayer != -1):
			iCost = gc.getTeam(gc.getGame().getActiveTeam()).getResearchCost(self.eTech)
		szCostText = localText.getText("TXT_KEY_PEDIA_COST", (iCost,)) + u"%c" % (gc.getCommerceInfo(CommerceTypes.COMMERCE_RESEARCH).getChar())
		screen.setLabel(self.record(self.COST_ID), "Background", u"<font=4>" + szCostText.upper() + u"</font>", CvUtil.FONT_LEFT_JUSTIFY, self.COST_X + 25, self.COST_Y, 0, FontTypes.TITLE_FONT, WidgetTypes.WIDGET_GENERAL, -1, -1)
		# Base value on its own line: appended to the cost it overflows the synopsis panel
		szBaseText = self.getModifiedSuffix(iCost, iBaseCost).strip()
		if (szBaseText):
			screen.setLabel(self.record(self.COST_BASE_ID), "Background", u"<font=4>" + szBaseText + u"</font>", CvUtil.FONT_LEFT_JUSTIFY, self.COST_X + 25, self.COST_Y + RIUIScale.scaleUp(30), 0, FontTypes.TITLE_FONT, WidgetTypes.WIDGET_GENERAL, -1, -1)
		# MOD - END - RI - Pedia base values

	def drawPrereqs(self, screen, info):
		szRequires = localText.getText("TXT_KEY_PEDIA_REQUIRES", ())

		screen.addPanel(self.record(self.PREREQ_PANEL_ID), szRequires, "", false, true, self.PREREQ_PANEL_X, self.PREREQ_PANEL_Y, self.PREREQ_PANEL_W, self.PREREQ_PANEL_H, PanelStyles.PANEL_STYLE_BLUE50)

		screen.attachLabel(self.PREREQ_PANEL_ID, "", "  ")

		bFirst = True
		for j in range(gc.getNUM_AND_TECH_PREREQS()):
			eTech = info.getPrereqAndTechs(j)
			if (eTech > -1):
				if (not bFirst):
					screen.attachLabel(self.PREREQ_PANEL_ID, "", localText.getText("TXT_KEY_AND", ()))
				else:
					bFirst = False
				screen.attachImageButton(self.PREREQ_PANEL_ID, "", gc.getTechInfo(eTech).getButton(), self.main.COMMON_ICON_SIZE, WidgetTypes.WIDGET_PEDIA_JUMP_TO_REQUIRED_TECH, eTech, j, False)

		# count the number of OR techs
		nOrTechs = 0
		for j in range(gc.getNUM_OR_TECH_PREREQS()):
			if (info.getPrereqOrTechs(j) > -1):
				nOrTechs += 1

		szLeftDelimeter = ""
		szRightDelimeter = ""
		#  Display a bracket if we have more than one OR tech and at least one AND tech
		if (not bFirst):
			if (nOrTechs > 1):
				szLeftDelimeter = localText.getText("TXT_KEY_AND", ()) + "( "
				szRightDelimeter = " ) "
			elif (nOrTechs > 0):
				szLeftDelimeter = localText.getText("TXT_KEY_AND", ())
			else:
				return

		if len(szLeftDelimeter) > 0:
			screen.attachLabel(self.PREREQ_PANEL_ID, "", szLeftDelimeter)

		bFirst = True
		for j in range(gc.getNUM_OR_TECH_PREREQS()):
			eTech = info.getPrereqOrTechs(j)
			if (eTech > -1):
				if (not bFirst):
					screen.attachLabel(self.PREREQ_PANEL_ID, "", localText.getText("TXT_KEY_OR", ()))
				else:
					bFirst = False
				screen.attachImageButton(self.PREREQ_PANEL_ID, "", gc.getTechInfo(eTech).getButton(), self.main.COMMON_ICON_SIZE, WidgetTypes.WIDGET_PEDIA_JUMP_TO_REQUIRED_TECH, eTech, j, False)

		if len(szRightDelimeter) > 0:
			screen.attachLabel(self.PREREQ_PANEL_ID, "", szRightDelimeter)

	def drawLeadsTo(self, screen):
		screen = self.getScreen()

		# add pane and text
		szLeadsTo = localText.getText("TXT_KEY_PEDIA_LEADS_TO", ())

		screen.addPanel(self.record(self.LEADS_TO_PANEL_ID), szLeadsTo, "", false, true, self.LEADS_TO_PANEL_X, self.LEADS_TO_PANEL_Y, self.LEADS_TO_PANEL_W, self.LEADS_TO_PANEL_H, PanelStyles.PANEL_STYLE_BLUE50 )

		screen.attachLabel(self.LEADS_TO_PANEL_ID, "", "  ")

		for j in range(gc.getNumTechInfos()):
			for k in range(gc.getNUM_OR_TECH_PREREQS()):
				iPrereq = gc.getTechInfo(j).getPrereqOrTechs(k)
				if (iPrereq == self.eTech):
					screen.attachImageButton( self.LEADS_TO_PANEL_ID, "", gc.getTechInfo(j).getButton(), self.main.COMMON_ICON_SIZE, WidgetTypes.WIDGET_PEDIA_JUMP_TO_DERIVED_TECH, j, self.eTech, False )
			for k in range(gc.getNUM_AND_TECH_PREREQS()):
				iPrereq = gc.getTechInfo(j).getPrereqAndTechs(k)
				if (iPrereq == self.eTech):
					screen.attachImageButton( self.LEADS_TO_PANEL_ID, "", gc.getTechInfo(j).getButton(), self.main.COMMON_ICON_SIZE, WidgetTypes.WIDGET_PEDIA_JUMP_TO_DERIVED_TECH, j, self.eTech, False )

	def drawUnits(self, screen):
		screen.addPanel(self.record(self.UNIT_PANEL_ID), localText.getText("TXT_KEY_PEDIA_UNITS_ENABLED", ()), "", false, true, self.UNIT_PANEL_X, self.UNIT_PANEL_Y, self.UNIT_PANEL_W, self.UNIT_PANEL_H, PanelStyles.PANEL_STYLE_BLUE50)

		screen.attachLabel(self.UNIT_PANEL_ID, "", "  ")

		ePlayer = self.getEffectivePlayer()
		pCivilization = self.getEffectiveCivilizationInfo()

		for eLoopUnitClass in range(gc.getNumUnitClassInfos()):
			if (pCivilization != None):
				eLoopUnit = pCivilization.getCivilizationUnits(eLoopUnitClass)
			else:
				eLoopUnit = gc.getUnitClassInfo(eLoopUnitClass).getRepresentativeUnit()

			if (eLoopUnit != -1):
				if (isTechRequiredForUnit(self.eTech, eLoopUnit) and not ReligionUtil.isHiddenUnitInGame(gc.getUnitInfo(eLoopUnit))): # MOD - RI - Scenario-Only Religions
					if (ePlayer != -1):
						szButton = gc.getPlayer(ePlayer).getUnitButton(eLoopUnit)
					else:
						szButton = gc.getUnitInfo(eLoopUnit).getButton()
					screen.attachImageButton(self.UNIT_PANEL_ID, "", szButton, self.main.COMMON_ICON_SIZE, WidgetTypes.WIDGET_PEDIA_JUMP_TO_UNIT, eLoopUnit, 1, False)

	def drawBuildings(self, screen):
		screen.addPanel(self.record(self.BUILDING_PANEL_ID), localText.getText("TXT_KEY_PEDIA_BUILDINGS_ENABLED", ()), "", false, true, self.BUILDING_PANEL_X, self.BUILDING_PANEL_Y, self.BUILDING_PANEL_W, self.BUILDING_PANEL_H, PanelStyles.PANEL_STYLE_BLUE50)

		screen.attachLabel(self.BUILDING_PANEL_ID, "", "  ")

		pCivilization = self.getEffectiveCivilizationInfo()

		for eLoopBuildingClass in range(gc.getNumBuildingClassInfos()):
			if (pCivilization != None):
				eLoopBuilding = pCivilization.getCivilizationBuildings(eLoopBuildingClass)
			else:
				eLoopBuilding = gc.getBuildingClassInfo(eLoopBuildingClass).getRepresentativeBuilding()

			if (eLoopBuilding != -1):
				if (isTechRequiredForBuilding(self.eTech, eLoopBuilding) and not ReligionUtil.isHiddenBuildingInGame(gc.getBuildingInfo(eLoopBuilding))): # MOD - RI - Scenario-Only Religions
					screen.attachImageButton(self.BUILDING_PANEL_ID, "", gc.getBuildingInfo(eLoopBuilding).getButton(), self.main.COMMON_ICON_SIZE, WidgetTypes.WIDGET_PEDIA_JUMP_TO_BUILDING, eLoopBuilding, 1, False)

		for eLoopProject in range(gc.getNumProjectInfos()):
			if (isTechRequiredForProject(self.eTech, eLoopProject)):
				screen.attachImageButton(self.BUILDING_PANEL_ID, "", gc.getProjectInfo(eLoopProject).getButton(), self.main.COMMON_ICON_SIZE, WidgetTypes.WIDGET_PEDIA_JUMP_TO_PROJECT, eLoopProject, 1, False)

	def drawImprovements(self, screen):
		screen.addPanel(self.record(self.IMPROVEMENT_PANEL_ID), localText.getText("TXT_KEY_PEDIA_IMPROVEMENTS_ENABLED", ()), "", false, true, self.IMPROVEMENT_PANEL_X, self.IMPROVEMENT_PANEL_Y, self.IMPROVEMENT_PANEL_W, self.IMPROVEMENT_PANEL_H, PanelStyles.PANEL_STYLE_BLUE50)

		screen.attachLabel(self.IMPROVEMENT_PANEL_ID, "", "  ")

		pCivilization = self.getEffectiveCivilizationInfo()

		if (pCivilization != None):
			iWorkerClass = gc.getInfoTypeForString("UNITCLASS_WORKER")
			if (iWorkerClass >= 0):
				eCivWorker = pCivilization.getCivilizationUnits(iWorkerClass)
			else:
				eCivWorker = -1
		else:
			eCivWorker = -1

		shownImprovements = set()
		for iBuild in range(gc.getNumBuildInfos()):
			buildInfo = gc.getBuildInfo(iBuild)
			if (buildInfo.getTechPrereq() != self.eTech):
				continue
			eImprovement = buildInfo.getImprovement()
			if (eImprovement == -1 or eImprovement in shownImprovements):
				continue
			if (eCivWorker != -1 and not gc.getUnitInfo(eCivWorker).getBuilds(iBuild)):
				continue
			shownImprovements.add(eImprovement)
			screen.attachImageButton(self.IMPROVEMENT_PANEL_ID, "", gc.getImprovementInfo(eImprovement).getButton(), self.main.COMMON_ICON_SIZE, WidgetTypes.WIDGET_PEDIA_JUMP_TO_IMPROVEMENT, eImprovement, 1, False)

	"""
	def drawSpecial(self, screen):
		screen.addPanel( self.record(self.SPECIAL_PANEL_ID), localText.getText("TXT_KEY_PEDIA_SPECIAL_ABILITIES", ()), "", true, false, self.SPECIAL_PANEL_X, self.SPECIAL_PANEL_Y, self.SPECIAL_PANEL_W, self.SPECIAL_PANEL_H, PanelStyles.PANEL_STYLE_BLUE50 )

		szSpecialText = CyGameTextMgr().getTechHelp(self.eTech, True, False, False, False, -1)[1:]
		screen.addMultilineText(self.record(self.SPECIAL_TEXT_ID), szSpecialText, self.SPECIAL_PANEL_X+5, self.SPECIAL_PANEL_Y+38, self.SPECIAL_PANEL_W-35, self.SPECIAL_PANEL_H-18, WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)
	"""

	def drawQuote(self, screen, info):
		screen.addPanel(self.record(self.QUOTE_PANEL_ID), "", "", true, true, self.QUOTE_PANEL_X, self.QUOTE_PANEL_Y, self.QUOTE_PANEL_W, self.QUOTE_PANEL_H, PanelStyles.PANEL_STYLE_BLUE50)

		szQuote = info.getQuote()
		#szQuote += u"\n\n" + info.getCivilopedia()

		screen.addMultilineText( self.record(self.QUOTE_TEXT_ID), szQuote, self.QUOTE_PANEL_X + 15, self.QUOTE_PANEL_Y + 15, self.QUOTE_PANEL_W - (15 * 2), self.QUOTE_PANEL_H - (15 * 2), WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)

	"""
	def placeLinks(self, bRedraw):
		screen = self.top.getScreen()

		if bRedraw:
			screen.clearListBoxGFC(self.top.LIST_ID)

		techsList = self.getSortedList( gc.getNumTechInfos(), gc.getTechInfo )

		iSelected = 0
		i = 0
		for iI in range(gc.getNumTechInfos()):
			if (not gc.getTechInfo(techsList[iI][1]).isGraphicalOnly()):
				if bRedraw:
					screen.appendListBoxStringNoUpdate(self.top.LIST_ID, techsList[iI][0], WidgetTypes.WIDGET_PEDIA_JUMP_TO_TECH, techsList[iI][1], 0, CvUtil.FONT_LEFT_JUSTIFY )
				if techsList[iI][1] == self.eTech:
					iSelected = i
				i += 1

		if bRedraw:
			screen.updateListBox(self.top.LIST_ID)

		screen.setSelectedListBoxStringGFC(self.top.LIST_ID, iSelected)

	# Will handle the input for this screen...
	def handleInput (self, inputClass):
		return 0
	"""
