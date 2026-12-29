## Sid Meier's Civilization 4
## Copyright Firaxis Games 2005
from CvPythonExtensions import *
import RIUIScale
import CvUtil
import CvPediaPage
import ReligionUtil # MOD - RI - Scenario-Only Religions
import ScreenInput
import CvScreenEnums

# globals
gc = CyGlobalContext()
ArtFileMgr = CyArtFileMgr()
localText = CyTranslator()

class CvPediaUnit(CvPediaPage.CvPediaPage):
	"Civilopedia Screen for Units"

	def __init__(self, section):
		super(CvPediaUnit, self).__init__(section, CivilopediaPageTypes.CIVILOPEDIA_PAGE_UNIT, WidgetTypes.WIDGET_PEDIA_JUMP_TO_UNIT, "Unit")

		self.eUnit = -1
		self.eCivilization = -1
		self.eMode = CivilopediaModeTypes.CIVILOPEDIA_MODE_ALL	# MOD - RI - Pedia Unit Civilization Context

		self.REQUIRES_PANEL_ID = self.szWidget + "RequiresPanel"
		self.UPGRADES_TO_PANEL_ID = self.szWidget + "UpgradesToPanel"
		self.PROMOTIONS_PANEL_ID = self.szWidget + "PromotionsPanel"
		self.PROMOTIONS_LIST_ID = self.szWidget + "PromotionsList"
		self.ANIMATION_BACKGROUND_ID = self.szWidget + "AnimationBackground"
		# MOD - START - RI - Pedia model selection
		self.STYLE_DROPDOWN_ID = self.szWidget + "StyleDropdown"
		self.ERA_DROPDOWN_ID = self.szWidget + "EraDropdown"
		self.FIGURE_DROPDOWN_ID = self.szWidget + "FigureDropdown"

		self.iModelStyle = -1
		self.iModelEra = 0
		self.iModelFigure = 0
		# MOD - END - RI - Pedia model selection

	def getData(self):
		return (self.eUnit, -1)

	def setData(self, eUnit, iPageData2):
		if (self.eUnit != eUnit):
			self.clear()
			self.eUnit = eUnit
			self.resetModelSelection()

	def setCivilization(self, eCivilization):
		if (self.eCivilization == eCivilization):
			return

		self.eCivilization = eCivilization

		# MOD - START - RI - Pedia model selection
		# The art style decides which era tags resolve, so the selection has to be rebuilt.
		self.resetModelSelection()
		# MOD - END - RI - Pedia model selection

		# The ability lists and upgrades depend on the civilization too, so redraw the whole page.
		self.redraw()	# MOD - RI - Pedia Unit Civilization Context

	# MOD - START - RI - Pedia Unit Civilization Context
	def setMode(self, eMode):
		if (gc.getGame().getActivePlayer() == -1 and eMode == CivilopediaModeTypes.CIVILOPEDIA_MODE_ACTIVE_PLAYER):
			eMode = CivilopediaModeTypes.CIVILOPEDIA_MODE_ALL

		if (self.eMode == eMode):
			return

		self.eMode = eMode
		self.redraw()

	def updatePlayerContext(self):
		if (gc.getGame().getActivePlayer() != -1):
			self.setMode(CivilopediaModeTypes.CIVILOPEDIA_MODE_ACTIVE_PLAYER)
		else:
			self.setMode(CivilopediaModeTypes.CIVILOPEDIA_MODE_ALL)

	def redraw(self):
		if (not self.isEmpty()):
			self.clear()
			self.calculateLayout()
			if (self.getScreen().isActive()):
				self.draw()

	def getEffectiveCivilization(self):
		"Civilization whose units and buildings the ability lists show; -1 lists the class defaults"
		if (self.eMode == CivilopediaModeTypes.CIVILOPEDIA_MODE_CIVILIZATION):
			# The view's dropdown starts on civilization 0 without notifying the pages
			return max(0, self.eCivilization)
		elif (self.eMode == CivilopediaModeTypes.CIVILOPEDIA_MODE_ACTIVE_PLAYER):
			ePlayer = gc.getGame().getActivePlayer()
			if (ePlayer != -1):
				return gc.getPlayer(ePlayer).getCivilizationType()
		return -1
	# MOD - END - RI - Pedia Unit Civilization Context

	def getInfo(self):
		return gc.getUnitInfo(self.eUnit)
	
	def getButton(self, info, ePlayer):
		if (self.eCivilization != -1):
			return gc.getUnitInfo(self.eUnit).getStyledButton(self.eCivilization)
		elif (ePlayer != -1):
			return gc.getPlayer(ePlayer).getUnitButton(self.eUnit)
		else:
			return self.getInfo().getButton()

	# MOD - START - RI - Pedia model selection
	def getModelCivilization(self):
		"Civilization whose art style the displayed model resolves through - mirrors drawAnimation()"
		if (self.eCivilization != -1):
			return self.eCivilization

		ePlayer = gc.getGame().getActivePlayer()
		if (ePlayer != -1):
			return gc.getPlayer(ePlayer).getCivilizationType()

		return -1

	def getStyleOptions(self):
		"Art styles that render this unit differently; -1 is its own art"
		if (self.eUnit == -1):
			return []

		info = self.getInfo()
		options = [-1]

		for iStyle in range(gc.getNumUnitArtStyleTypeInfos()):
			bDistinct = True
			for iListed in options:
				if (not info.isDistinctArtStyle(iStyle, iListed)):
					bDistinct = False
					break
			if (bDistinct):
				options.append(iStyle)

		return options

	def getStyleRepresentative(self, iStyle):
		"""Maps any style onto the entry that stands for it in the deduped list - a civ's
		style is usually not listed itself, because it renders the same as the unit's own art."""
		info = self.getInfo()

		for iListed in self.getStyleOptions():
			if (not info.isDistinctArtStyle(iStyle, iListed)):
				return iListed

		return -1

	def getEraOptions(self):
		"Eras that actually introduce a new model, taken across every figure"
		if (self.eUnit == -1):
			return []

		info = self.getInfo()

		options = []
		for iEra in range(gc.getNumEraInfos()):
			if (info.isNewEraArt(iEra, self.iModelStyle)):
				options.append(iEra)

		return options

	def clampModelEra(self):
		"Snaps the era down to the nearest one the current style actually changes art at"
		iEra = 0

		for iOption in self.getEraOptions():
			if (iOption > self.iModelEra):
				break
			iEra = iOption

		self.iModelEra = iEra

	def resetModelSelection(self):
		"Default to what the page would have shown before these controls existed"
		self.iModelFigure = 0
		self.iModelStyle = -1
		self.iModelEra = 0

		if (self.eUnit == -1):
			return

		# The civilization control sets the default; the style dropdown then overrides it.
		iCivilization = self.getModelCivilization()
		if (iCivilization != -1):
			self.iModelStyle = self.getStyleRepresentative(gc.getCivilizationInfo(iCivilization).getUnitArtStyleType())

		ePlayer = gc.getGame().getActivePlayer()
		if (ePlayer != -1):
			self.iModelEra = max(0, gc.getPlayer(ePlayer).getCurrentEra())

		self.clampModelEra()
	# MOD - END - RI - Pedia model selection

	def calculateLayout(self):
		# MOD - RI - UI scaling (Large/XL only; Normal/Small stay identity):
		#  - iColGrow widens the left column (Requires / Special abilities / Promotions); the right
		#    column (3D render / Upgrades to / History) derives off COLUMN1_W and the synopsis' right
		#    edge, so it shifts + shrinks to match.
		#  - iSpecialDrop grows the Special abilities panel downward; Promotions below it is computed
		#    from SPECIAL_PANEL_H, so it moves down and shrinks to match, bottom staying pinned.
		#  - iSynGrow grows the synopsis (and the 3D render beside it) taller; see below.
		# Hand-tuned per size: Small / Normal / Large / Extra Large.
		iColGrow = RIUIScale.tuned(0, 0, 85, 170)
		iSpecialDrop = RIUIScale.tuned(0, 0, 10, 20)
		iSynGrow = RIUIScale.tuned(0, 0, 25, 50)

		self.calculateTitleLayout()
		# Left column takes a share of the page rather than a fixed width, with today's 433 as the floor
		# so low resolutions are unchanged; iColGrow still widens it at Large/XL on top of that.
		iAvailableW = self.main.PAGE_AREA_W - self.main.COMMON_MARGIN_W
		iColumn1W = max(433, iAvailableW * 30 / 100) + iColGrow
		self.calculateTwoColumnLayout(iColumn1W, 0)
		self.calculateSynopsisLayout(self.COLUMN1_W)
		# Grow the synopsis taller at Large/XL AND grow the stats text field inside it by the same
		# amount (the field's final height is set in calculateModelSelectLayout, which reads iSynGrow).
		# The 3D render height = synopsis height so it grows to match; the left-column panels below
		# shift down. Runs before the animation + panel layout so all of them pick up the taller synopsis.
		self.iSynGrow = iSynGrow
		self.SYNOPSIS_PANEL_H = self.SYNOPSIS_PANEL_H + iSynGrow
		self.calculateAnimationLayout(1.0)

		self.PROMOTION_ICON_SIZE = 32
		
		self.REQUIRES_PANEL_X = self.COLUMN1_X
		self.REQUIRES_PANEL_Y = self.SYNOPSIS_PANEL_Y + self.SYNOPSIS_PANEL_H + self.main.COMMON_MARGIN_H
		self.REQUIRES_PANEL_W = self.COLUMN1_W
		self.REQUIRES_PANEL_H = self.main.COMMON_ICON_PANEL_SIZE
		
		self.UPGRADES_TO_PANEL_X = self.COLUMN2_X
		self.UPGRADES_TO_PANEL_Y = self.SYNOPSIS_PANEL_Y + self.SYNOPSIS_PANEL_H + self.main.COMMON_MARGIN_H
		self.UPGRADES_TO_PANEL_W = self.COLUMN2_W
		self.UPGRADES_TO_PANEL_H = self.main.COMMON_ICON_PANEL_SIZE
		
		self.SPECIAL_PANEL_X = self.COLUMN1_X
		self.SPECIAL_PANEL_Y = self.REQUIRES_PANEL_Y + self.REQUIRES_PANEL_H + self.main.COMMON_MARGIN_H
		self.SPECIAL_PANEL_W = self.COLUMN1_W
		self.SPECIAL_PANEL_H = (self.main.PAGE_AREA_Y + self.main.PAGE_AREA_H - self.SPECIAL_PANEL_Y - self.main.COMMON_MARGIN_H) / 2 + iSpecialDrop
		
		self.CIVILOPEDIA_PANEL_X = self.COLUMN2_X
		self.CIVILOPEDIA_PANEL_Y = self.UPGRADES_TO_PANEL_Y + self.UPGRADES_TO_PANEL_H + self.main.COMMON_MARGIN_H
		self.CIVILOPEDIA_PANEL_W = self.COLUMN2_W
		self.CIVILOPEDIA_PANEL_H = self.main.PAGE_AREA_Y + self.main.PAGE_AREA_H - self.CIVILOPEDIA_PANEL_Y
		
		self.PROMOTIONS_PANEL_X = self.COLUMN1_X
		self.PROMOTIONS_PANEL_Y = self.SPECIAL_PANEL_Y + self.SPECIAL_PANEL_H + self.main.COMMON_MARGIN_H
		self.PROMOTIONS_PANEL_W = self.COLUMN1_W
		self.PROMOTIONS_PANEL_H = self.main.PAGE_AREA_Y + self.main.PAGE_AREA_H - self.PROMOTIONS_PANEL_Y

		self.calculateModelSelectLayout()

	# MOD - START - RI - Pedia model selection
	def calculateModelSelectLayout(self):
		"""Places the dropdown row without any panel giving up space for it. Where the
		synopsis panel carries spare height - roughly 1080p and up - the row uses that,
		since it is wasted otherwise. Where it does not, the row goes in the Requires
		panel's caption band, empty to the right of its label at every size. Runs last,
		once REQUIRES_PANEL_Y is known."""
		self.MODEL_SELECT_H = 28
		self.MODEL_SELECT_GAP = 10

		# drawStats() emits up to five lines; 552 units (anything with an air range) really do
		# use all five. Measured row pitch is ~28.7, so reserve 29 - at 28 the five-line
		# reservation comes up 4px short and the list scrolls on those units.
		iStatsRowH = 29
		iStatsMaxRows = 5

		# Requires panel's title band, measured - the label sits in the top of its rect.
		iRequiresCaptionH = 32

		# Start the stat lines level with the icon panel rather than the base class's 15px
		# drop. Below 1024px tall the base class's SYNOPSIS_PANEL_H - 30 leaves 114px for
		# four lines that need ~115, so the list scrolled for want of a pixel.
		self.STATS_Y = self.ICON_PANEL_Y + 2

		iPadding = self.ICON_PANEL_X - self.SYNOPSIS_PANEL_X
		iContentBottom = max(self.ICON_PANEL_Y + self.ICON_PANEL_H, self.STATS_Y + iStatsRowH * iStatsMaxRows)
		iRowY = iContentBottom + self.main.COMMON_MARGIN_H

		if (iRowY + self.MODEL_SELECT_H + iPadding <= self.SYNOPSIS_PANEL_Y + self.SYNOPSIS_PANEL_H):
			# Under the icon and stats block, in the panel's own spare height. Grow the stats text field
			# by iSynGrow into the taller synopsis and push the dropdown row down the same, keeping their gap.
			self.MODEL_SELECT_Y = iRowY + getattr(self, "iSynGrow", 0)
			self.STATS_H = iRowY - self.main.COMMON_MARGIN_H - self.STATS_Y + getattr(self, "iSynGrow", 0)
			iBlockW = self.SYNOPSIS_PANEL_W - iPadding * 2
			iX = self.SYNOPSIS_PANEL_X + iPadding
		else:
			# Centred in the gap between the synopsis panel and the Requires icons, and
			# aligned with the stats text above, which starts clear of the Requires label.
			self.STATS_H = self.SYNOPSIS_PANEL_Y + self.SYNOPSIS_PANEL_H - self.STATS_Y - 2
			iGapTop = self.SYNOPSIS_PANEL_Y + self.SYNOPSIS_PANEL_H
			iGapBottom = self.REQUIRES_PANEL_Y + iRequiresCaptionH
			self.MODEL_SELECT_Y = iGapTop + (iGapBottom - iGapTop - self.MODEL_SELECT_H) / 2
			iX = self.STATS_X
			iBlockW = self.COLUMN1_X + self.COLUMN1_W - iX

		self.MODEL_SELECT_X = iX
		self.MODEL_SELECT_W = iBlockW
	# MOD - END - RI - Pedia model selection

	def draw(self):
		if (not self.isEmpty()):
			return
		
		screen = self.getScreen()
		info = self.getInfo()
		ePlayer = gc.getGame().getActivePlayer()
		
		self.drawTitle(screen, info, ePlayer)
		self.drawSynopsis(screen, info, ePlayer)
		self.drawAnimation(screen)
		self.drawRequires(screen, info, ePlayer)
		self.drawUpgradesTo(screen, info, ePlayer)
		self.drawSpecial(screen, CyGameTextMgr().getUnitHelpCiv(self.eUnit, True, False, False, None, self.getEffectiveCivilization())[1:])	# MOD - RI - Pedia Unit Civilization Context
		self.drawCivilopedia(screen, info, "TXT_KEY_CIVILOPEDIA_HISTORY")
		self.drawPromotions(screen)
	
	def drawAnimation(self, screen):
		screen.addPanel(self.record(self.ANIMATION_BACKGROUND_ID),"", "", True, False, self.BACKGROUND_X, self.BACKGROUND_Y, self.BACKGROUND_W, self.BACKGROUND_H, PanelStyles.PANEL_STYLE_BLUE50)
		self.syncAnimation(screen)
		self.syncModelSelect(screen)

	# MOD - START - RI - Pedia model selection
	def syncAnimation(self, screen):
		"Redraws just the model, so changing a dropdown does not rebuild the page"
		if (self.ANIMATION_ID in self.widgets):
			screen.deleteWidget(self.ANIMATION_ID)
			self.widgets.remove(self.ANIMATION_ID)

		if self.eCivilization != -1:
			gc.getGame().setForcedStyle(self.eCivilization)
		gc.getGame().setForcedEra(self.iModelEra)
		gc.getGame().setForcedMeshGroup(self.iModelFigure)
		gc.getGame().setForcedUnitArtStyle(self.iModelStyle)

		screen.addUnitGraphicGFC(self.record(self.ANIMATION_ID), self.eUnit, self.ANIMATION_X, self.ANIMATION_Y, self.ANIMATION_W, self.ANIMATION_H, WidgetTypes.WIDGET_GENERAL, -1, -1, self.ANIMATION_ROTATION_X, self.ANIMATION_ROTATION_Z, self.ANIMATION_SCALE, True)

		# FORCED_UNIT_ARTSTYLE_NONE, which -1 cannot mean here - that is a real style choice.
		gc.getGame().setForcedUnitArtStyle(-2)
		gc.getGame().setForcedMeshGroup(-1)
		gc.getGame().setForcedEra(-1)
		gc.getGame().setForcedStyle(-1)

	def getEraOptionLabel(self, iEra, options):
		"""The first slot covers every era up to the next change, so it is only really
		'Ancient' when Classical brings its own art; otherwise it spans more than that."""
		if (iEra == 0 and not 1 in options):
			return localText.getText("TXT_KEY_PEDIA_UNIT_ERA_EARLY", ())

		return gc.getEraInfo(iEra).getDescription()

	def getStyleOptionLabel(self, iStyle):
		if (iStyle < 0):
			return localText.getText("TXT_KEY_PEDIA_UNIT_ARTSTYLE_DEFAULT", ())

		# UnitArtStyleTypeInfo carries no Description and its schema forbids adding one,
		# so the label comes from a text key named after the type.
		szType = gc.getUnitArtStyleTypeInfo(iStyle).getType()
		szLabel = localText.getText("TXT_KEY_" + szType, ())

		# An art style added without a matching text key would otherwise show the raw key.
		if (szLabel.startswith("TXT_KEY_")):
			return szType.replace("UNIT_ARTSTYLE_", "").replace("_", " ").capitalize()

		return szLabel

	def syncModelSelect(self, screen):
		styleOptions = []
		for iStyle in self.getStyleOptions():
			styleOptions.append((self.getStyleOptionLabel(iStyle), iStyle))

		eraOptions = []
		options = self.getEraOptions()
		for iEra in options:
			eraOptions.append((self.getEraOptionLabel(iEra, options), iEra))

		figureOptions = []
		if (self.eUnit != -1):
			for iFigure in range(self.getInfo().getGroupDefinitions()):
				figureOptions.append((localText.getText("TXT_KEY_PEDIA_UNIT_FIGURE", (iFigure + 1, )), iFigure))

		# A dropdown with nothing to pick between is left out rather than shown dead, so the
		# ones that remain are packed from the left - most units have only the figure one,
		# and it should not sit in a later slot with a hole beside it.
		shown = []
		if (len(styleOptions) > 1):
			shown.append((self.STYLE_DROPDOWN_ID, styleOptions, self.iModelStyle))
		if (len(eraOptions) > 1):
			shown.append((self.ERA_DROPDOWN_ID, eraOptions, self.iModelEra))
		if (len(figureOptions) > 1):
			shown.append((self.FIGURE_DROPDOWN_ID, figureOptions, self.iModelFigure))

		self.syncModelDropdowns(screen, shown)

	def syncModelDropdowns(self, screen, shown):
		for szDropdownID in (self.STYLE_DROPDOWN_ID, self.ERA_DROPDOWN_ID, self.FIGURE_DROPDOWN_ID):
			if (szDropdownID in self.widgets):
				screen.deleteWidget(szDropdownID)
				self.widgets.remove(szDropdownID)

		if (len(shown) == 0):
			return

		# No unit in the mod needs all three at once, so two stay at half width; a third
		# would only ever appear if the art data grew one, and shrinks the row rather than
		# running off the end of it.
		iSlots = max(2, len(shown))
		iSlotW = (self.MODEL_SELECT_W - self.MODEL_SELECT_GAP * (iSlots - 1)) / iSlots

		for iSlot in range(len(shown)):
			(szDropdownID, options, iSelected) = shown[iSlot]
			iX = self.MODEL_SELECT_X + iSlot * (iSlotW + self.MODEL_SELECT_GAP)

			screen.addDropDownBoxGFC(self.record(szDropdownID), iX, self.MODEL_SELECT_Y, iSlotW, WidgetTypes.WIDGET_GENERAL, -1, -1, FontTypes.GAME_FONT)

			for (szText, iValue) in options:
				screen.addPullDownString(szDropdownID, szText, iValue, iValue, iValue == iSelected)

	def handleInput(self, input):
		if (input.getNotifyCode() == NotifyCode.NOTIFY_LISTBOX_ITEM_SELECTED):
			screen = self.getScreen()

			if (input.getFunctionName() == self.STYLE_DROPDOWN_ID):
				iSelection = screen.getSelectedPullDownID(self.STYLE_DROPDOWN_ID)
				self.iModelStyle = screen.getPullDownData(self.STYLE_DROPDOWN_ID, iSelection)
				# Styles can change art at different eras, so the era list is rebuilt too.
				self.clampModelEra()
				self.syncModelSelect(screen)
				self.syncAnimation(screen)
				return 1

			if (input.getFunctionName() == self.ERA_DROPDOWN_ID):
				iSelection = screen.getSelectedPullDownID(self.ERA_DROPDOWN_ID)
				self.iModelEra = screen.getPullDownData(self.ERA_DROPDOWN_ID, iSelection)
				self.syncAnimation(screen)
				return 1

			if (input.getFunctionName() == self.FIGURE_DROPDOWN_ID):
				iSelection = screen.getSelectedPullDownID(self.FIGURE_DROPDOWN_ID)
				self.iModelFigure = screen.getPullDownData(self.FIGURE_DROPDOWN_ID, iSelection)
				self.syncAnimation(screen)
				return 1

		return 0
	# MOD - END - RI - Pedia model selection

	# Place strength/movement
	def drawStats(self, screen, info, ePlayer):
		# Unit combat group
		"""
		iCombatType = info.getUnitCombatType()
		if (iCombatType != -1):
			screen.setImageButton(self.top.getNextWidgetName(), gc.getUnitCombatInfo(iCombatType).getButton(), self.STATS_PANEL_X, self.STATS_PANEL_Y - 40, 32, 32, WidgetTypes.WIDGET_PEDIA_JUMP_TO_UNIT_COMBAT, iCombatType, 0)
			screen.setText(self.top.getNextWidgetName(), "", u"<font=3>" + gc.getUnitCombatInfo(iCombatType).getDescription() + u"</font>", CvUtil.FONT_LEFT_JUSTIFY, self.STATS_PANEL_X + 37, self.STATS_PANEL_Y - 35, 0, FontTypes.TITLE_FONT, WidgetTypes.WIDGET_PEDIA_JUMP_TO_UNIT_COMBAT, iCombatType, 0)
		"""
		
		screen.addListBoxGFC(self.record(self.STATS_ID), "", self.STATS_X, self.STATS_Y, self.STATS_W, self.STATS_H, TableStyles.TABLE_STYLE_EMPTY)
		screen.enableSelect(self.STATS_ID, False)

		# MOD - START - RI - Scenario-Only Religions
		if (ReligionUtil.isScenarioOnlyUnit(info)):
			screen.appendListBoxStringNoUpdate(self.STATS_ID, u"<font=3>" + localText.getText("TXT_KEY_PEDIA_MODE_SCENARIO_ONLY", ()).upper() + u"</font>", WidgetTypes.WIDGET_GENERAL, 0, 0, CvUtil.FONT_LEFT_JUSTIFY)
		# MOD - END - RI - Scenario-Only Religions

		if (info.getAirCombat() > 0 and info.getCombat() == 0):
			iStrength = info.getAirCombat()
		else:
			iStrength = info.getCombat()
			
		# MOD - START - RI - Hide zero strength in Pedia
		# Mirrors the main interface, which omits the strength row for non-combat units
		if iStrength > 0:
		# MOD - END - RI - Hide zero strength in Pedia
			szStrength = localText.getText("TXT_KEY_PEDIA_STRENGTH", ( iStrength, ) )
			screen.appendListBoxStringNoUpdate(self.STATS_ID, u"<font=3>" + szStrength.upper() + u"%c" % CyGame().getSymbolID(FontSymbols.STRENGTH_CHAR) + u"</font>", WidgetTypes.WIDGET_GENERAL, 0, 0, CvUtil.FONT_LEFT_JUSTIFY)
		
		# MOD - START - RI - Unit panel actions label
		eDomain = info.getDomainType()
		if eDomain == DomainTypes.DOMAIN_AIR or eDomain == DomainTypes.DOMAIN_IMMOBILE:
			szMovement = localText.getText("TXT_KEY_RI_PEDIA_ACTIONS", ( info.getMoves(), ) )
		else:
			szMovement = localText.getText("TXT_KEY_PEDIA_MOVEMENT", ( info.getMoves(), ) )
		# MOD - END - RI - Unit panel actions label
		screen.appendListBoxStringNoUpdate(self.STATS_ID, u"<font=3>" + szMovement.upper() + u"%c" % CyGame().getSymbolID(FontSymbols.MOVES_CHAR) + u"</font>", WidgetTypes.WIDGET_GENERAL, 0, 0, CvUtil.FONT_LEFT_JUSTIFY)

		if (info.getProductionCost() >= 0 and not info.isFound()):
			# MOD - START - RI - Pedia base values
			iBaseCost = (info.getProductionCost() * gc.getDefineINT("UNIT_PRODUCTION_PERCENT"))/100
			iCost = iBaseCost
			if ePlayer != -1:
				iCost = gc.getPlayer(ePlayer).getUnitProductionNeeded(self.eUnit)
			szCost = localText.getText("TXT_KEY_PEDIA_COST", (iCost,))
			screen.appendListBoxStringNoUpdate(self.STATS_ID, u"<font=3>" + szCost.upper() + u"%c" % gc.getYieldInfo(YieldTypes.YIELD_PRODUCTION).getChar() + self.getModifiedSuffix(iCost, iBaseCost) + u"</font>", WidgetTypes.WIDGET_GENERAL, 0, 0, CvUtil.FONT_LEFT_JUSTIFY)
			# MOD - END - RI - Pedia base values

		if (info.getAirRange() > 0):
			szRange = localText.getText("TXT_KEY_PEDIA_RANGE", ( info.getAirRange(), ) )
			screen.appendListBoxStringNoUpdate(self.STATS_ID, u"<font=3>" + szRange.upper() + u"</font>", WidgetTypes.WIDGET_GENERAL, 0, 0, CvUtil.FONT_LEFT_JUSTIFY)

		iPower = info.getPowerValue()
		if iPower > 0:
			szPower = localText.getText("TXT_KEY_PEDIA_POWER", (iPower,))
			screen.appendListBoxStringNoUpdate(self.STATS_ID, u"<font=3>" + szPower.upper() + u"</font>", WidgetTypes.WIDGET_GENERAL, 0, 0, CvUtil.FONT_LEFT_JUSTIFY)

		screen.updateListBox(self.STATS_ID)

	def drawRequires(self, screen, info, ePlayer):
		screen.addPanel(self.record(self.REQUIRES_PANEL_ID), localText.getText("TXT_KEY_PEDIA_REQUIRES", ()), "", False, True, self.REQUIRES_PANEL_X, self.REQUIRES_PANEL_Y, self.REQUIRES_PANEL_W, self.REQUIRES_PANEL_H, PanelStyles.PANEL_STYLE_BLUE50)
		
		screen.attachLabel(self.REQUIRES_PANEL_ID, "", "  ")
		
		bFirst = True
		
		# Techs
		for iPrereq in range(info.getNumPrereqAndTechs()):
			if (not bFirst):
				screen.attachLabel(self.REQUIRES_PANEL_ID, "", localText.getText("TXT_KEY_AND", ()))
			
			bFirst = False
			
			eLoopTech = info.getPrereqAndTechs(iPrereq)
			screen.attachImageButton(self.REQUIRES_PANEL_ID, "", gc.getTechInfo(eLoopTech).getButton(), self.main.COMMON_ICON_SIZE, WidgetTypes.WIDGET_PEDIA_JUMP_TO_TECH, eLoopTech, -1, False)
		
		# Religions
		eReligion = info.getPrereqReligion()
		if (eReligion >= 0):
			if (not bFirst):
				screen.attachLabel(self.REQUIRES_PANEL_ID, "", localText.getText("TXT_KEY_AND", ()))
			
			bFirst = False
			
			screen.attachImageButton(self.REQUIRES_PANEL_ID, "", gc.getReligionInfo(eReligion).getButton(), self.main.COMMON_ICON_SIZE, WidgetTypes.WIDGET_PEDIA_JUMP_TO_RELIGION, eReligion, -1, False)
		else:
			eReligion = info.getStateReligion()
			if (eReligion >= 0):
				if (not bFirst):
					screen.attachLabel(self.REQUIRES_PANEL_ID, "", localText.getText("TXT_KEY_AND", ()))
				
				bFirst = False
				
				screen.attachImageButton(self.REQUIRES_PANEL_ID, "", gc.getReligionInfo(eReligion).getButton(), self.main.COMMON_ICON_SIZE, WidgetTypes.WIDGET_PEDIA_JUMP_TO_RELIGION, eReligion, -1, False)
		
		# Civics
		eCivic = info.getPrereqCivic()
		if (eCivic >= 0):
			if (not bFirst):
				screen.attachLabel(self.REQUIRES_PANEL_ID, "", localText.getText("TXT_KEY_AND", ()))
			
			bFirst = False
			
			screen.attachImageButton(self.REQUIRES_PANEL_ID, "", gc.getCivicInfo(eCivic).getButton(), self.main.COMMON_ICON_SIZE, WidgetTypes.WIDGET_PEDIA_JUMP_TO_CIVIC, eCivic, -1, False)
		
		# Bonuses
		for iPrereq in range(info.getNumPrereqAndBonuses()):
			if (not bFirst):
				screen.attachLabel(self.REQUIRES_PANEL_ID, "", localText.getText("TXT_KEY_AND", ()))
			
			bFirst = False
			
			eLoopBonus = info.getPrereqAndBonuses(iPrereq)
			sButton = gc.getBonusInfo(eLoopBonus).getButton()
			sButton = sButton[:-4] + "_x64.dds"
			screen.attachImageButton(self.REQUIRES_PANEL_ID, "", sButton, self.main.COMMON_ICON_SIZE, WidgetTypes.WIDGET_PEDIA_JUMP_TO_BONUS, eLoopBonus, -1, False)
		
		if (not bFirst and info.getNumPrereqOrBonuses() > 0):
			bFirst = False
			
			screen.attachLabel(self.REQUIRES_PANEL_ID, "", localText.getText("TXT_KEY_AND", ()))
			
			if (info.getNumPrereqOrBonuses() > 1):
				screen.attachLabel(self.REQUIRES_PANEL_ID, "", "( ")
		
		for iPrereq in range(info.getNumPrereqOrBonuses()):
			eLoopBonus = info.getPrereqOrBonuses(iPrereq)
			sButton = gc.getBonusInfo(eLoopBonus).getButton()
			sButton = sButton[:-4] + "_x64.dds"
			if (iPrereq > 0):
				screen.attachLabel(self.REQUIRES_PANEL_ID, "", localText.getText("TXT_KEY_OR", ()))
			screen.attachImageButton(self.REQUIRES_PANEL_ID, "", sButton, self.main.COMMON_ICON_SIZE, WidgetTypes.WIDGET_PEDIA_JUMP_TO_BONUS, eLoopBonus, -1, False)
		
		if (info.getNumPrereqOrBonuses() > 1):
			screen.attachLabel(self.REQUIRES_PANEL_ID, "", " ) ")
		
		# Buildings
		for iPrereq in range(info.getNumPrereqAndBuildingClasses()):
			eLoopBuildingClass = info.getPrereqAndBuildingClasses(iPrereq)
			
			if (ePlayer == -1):
				eLoopBuilding = gc.getBuildingClassInfo(eLoopBuildingClass).getDefaultBuildingIndex()
			else:
				eLoopBuilding = gc.getCivilizationInfo(gc.getPlayer(ePlayer).getCivilizationType()).getCivilizationBuildings(eLoopBuildingClass)
			
			if (eLoopBuilding >= 0):
				if (not bFirst):
					screen.attachLabel(self.REQUIRES_PANEL_ID, "", localText.getText("TXT_KEY_AND", ()))
				
				bFirst = False
				
				screen.attachImageButton(self.REQUIRES_PANEL_ID, "", gc.getBuildingInfo(eLoopBuilding).getButton(), self.main.COMMON_ICON_SIZE, WidgetTypes.WIDGET_PEDIA_JUMP_TO_BUILDING, eLoopBuilding, -1, False)
		
		if (not bFirst and info.getNumPrereqOrBuildingClasses() > 0):
			bFirst = False
			
			screen.attachLabel(self.REQUIRES_PANEL_ID, "", localText.getText("TXT_KEY_AND", ()))
			
			if (info.getNumPrereqOrBuildingClasses() > 1):
				screen.attachLabel(self.REQUIRES_PANEL_ID, "", "( ")
		
		for iPrereq in range(info.getNumPrereqOrBuildingClasses()):
			eLoopBuildingClass = info.getPrereqOrBuildingClasses(iPrereq)
			
			if (ePlayer == -1):
				eLoopBuilding = gc.getBuildingClassInfo(eLoopBuildingClass).getDefaultBuildingIndex()
			else:
				eLoopBuilding = gc.getCivilizationInfo(gc.getPlayer(ePlayer).getCivilizationType()).getCivilizationBuildings(eLoopBuildingClass)
			
			if (eLoopBuilding >= 0):
				if (iPrereq > 0):
					screen.attachLabel(self.REQUIRES_PANEL_ID, "", localText.getText("TXT_KEY_OR", ()))
				screen.attachImageButton(self.REQUIRES_PANEL_ID, "", gc.getBuildingInfo(eLoopBuilding).getButton(), self.main.COMMON_ICON_SIZE, WidgetTypes.WIDGET_PEDIA_JUMP_TO_BUILDING, eLoopBuilding, -1, False)					
		
		if (info.getNumPrereqOrBuildingClasses() > 1):
			screen.attachLabel(self.REQUIRES_PANEL_ID, "", " ) ")
	
	# MOD - START - RI - Pedia national unit upgrades
	def getUpgradeOwner(self, info, eUpgradeClass, eViewCiv):
		"""National unit classes have no default unit, so an upgrade into one resolves only for
		the civ that owns it. Returns a civ that has both this unit and the upgrade, or -1.
		If the viewing civ trains this unit itself, its own (lack of an) upgrade stands."""
		if (gc.getUnitClassInfo(eUpgradeClass).getDefaultUnitIndex() != -1):
			return -1
		eUnitClass = info.getUnitClassType()
		if (eViewCiv != -1 and gc.getCivilizationInfo(eViewCiv).getCivilizationUnits(eUnitClass) == self.eUnit):
			return -1
		for eLoopCiv in range(gc.getNumCivilizationInfos()):
			kLoopCiv = gc.getCivilizationInfo(eLoopCiv)
			if (kLoopCiv.getCivilizationUnits(eUnitClass) == self.eUnit and kLoopCiv.getCivilizationUnits(eUpgradeClass) != -1):
				return eLoopCiv
		return -1
	# MOD - END - RI - Pedia national unit upgrades

	def drawUpgradesTo(self, screen, info, ePlayer):
		screen.addPanel(self.record(self.UPGRADES_TO_PANEL_ID), localText.getText("TXT_KEY_PEDIA_UPGRADES_TO", ()), "", False, True, self.UPGRADES_TO_PANEL_X, self.UPGRADES_TO_PANEL_Y, self.UPGRADES_TO_PANEL_W, self.UPGRADES_TO_PANEL_H, PanelStyles.PANEL_STYLE_BLUE50)
		
		screen.attachLabel(self.UPGRADES_TO_PANEL_ID, "", "  ")
		
		for eLoopUnitClass in range(gc.getNumUnitClassInfos()):
			if (not info.getUpgradeUnitClass(eLoopUnitClass)):
				continue
			eUpgradeOwner = -1
			if (self.eCivilization != -1):
				eLoopUnit = gc.getCivilizationInfo(self.eCivilization).getCivilizationUnits(eLoopUnitClass)
			elif ePlayer == -1:
				eLoopUnit = gc.getUnitClassInfo(eLoopUnitClass).getDefaultUnitIndex()
			else:
				eLoopUnit = gc.getCivilizationInfo(gc.getPlayer(ePlayer).getCivilizationType()).getCivilizationUnits(eLoopUnitClass)
			
			# MOD - START - RI - Pedia national unit upgrades
			if (eLoopUnit < 0):
				eUpgradeOwner = self.getUpgradeOwner(info, eLoopUnitClass, self.getModelCivilization())
				if (eUpgradeOwner != -1):
					eLoopUnit = gc.getCivilizationInfo(eUpgradeOwner).getCivilizationUnits(eLoopUnitClass)
			# MOD - END - RI - Pedia national unit upgrades
			
			if (eLoopUnit >= 0):
				if (eUpgradeOwner != -1):
					szButton = gc.getUnitInfo(eLoopUnit).getStyledButton(eUpgradeOwner)
				elif (self.eCivilization != -1):
					szButton = gc.getUnitInfo(eLoopUnit).getStyledButton(self.eCivilization)
				elif ePlayer != -1:
					szButton = gc.getPlayer(ePlayer).getUnitButton(eLoopUnit)
				else:
					szButton = gc.getUnitInfo(eLoopUnit).getButton()
				screen.attachImageButton(self.UPGRADES_TO_PANEL_ID, "", szButton, self.main.COMMON_ICON_SIZE, WidgetTypes.WIDGET_PEDIA_JUMP_TO_UNIT, eLoopUnit, 1, False)

	# Place Special abilities
	def placeSpecial(self, screen):
		panelName = self.top.getNextWidgetName()
		screen.addPanel( panelName, localText.getText("TXT_KEY_PEDIA_SPECIAL_ABILITIES", ()), "", true, false, self.SPECIAL_PANEL_X, self.SPECIAL_PANEL_Y, self.SPECIAL_PANEL_W, self.SPECIAL_PANEL_H, PanelStyles.PANEL_STYLE_BLUE50 )
		
		listName = self.top.getNextWidgetName()
		
		szSpecialText = CyGameTextMgr().getUnitHelp( self.eUnit, True, False, False, None )[1:]
		# MOD - RI - UI scaling (Pedia #4): push the ability text below the taller panel title at Large (0 at Normal).
		# scale(45)-45 lands on +10 at Large -> +40 total, matching the History/Promotions panels which read fine.
		iTitlePad = RIUIScale.grow(45)
		screen.addMultilineText(listName, szSpecialText, self.SPECIAL_PANEL_X+5, self.SPECIAL_PANEL_Y+38+iTitlePad, self.SPECIAL_PANEL_W-10, self.SPECIAL_PANEL_H-43-iTitlePad, WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)	

	def drawCivilopedia(self, screen, info, szHeadingKey):
		screen.addPanel(self.record(self.CIVILOPEDIA_PANEL_ID), localText.getText(szHeadingKey, ()), "", True, True, self.CIVILOPEDIA_PANEL_X, self.CIVILOPEDIA_PANEL_Y, self.CIVILOPEDIA_PANEL_W, self.CIVILOPEDIA_PANEL_H, PanelStyles.PANEL_STYLE_BLUE50)
		
		szText = u"" 
		if len(info.getStrategy()) > 0:
			szText += localText.getText("TXT_KEY_CIVILOPEDIA_STRATEGY", ())
			szText += info.getStrategy()
			szText += u"\n\n"
		szText += localText.getText("TXT_KEY_CIVILOPEDIA_BACKGROUND", ())
		szText += info.getCivilopedia()
		
		screen.addMultilineText(self.record(self.CIVILOPEDIA_TEXT_ID), szText, self.CIVILOPEDIA_PANEL_X + 15, self.CIVILOPEDIA_PANEL_Y + 40, self.CIVILOPEDIA_PANEL_W - (15 * 2), self.CIVILOPEDIA_PANEL_H - (15 * 2) - 25, WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)
	
	def drawPromotions(self, screen):
		screen.addPanel(self.record(self.PROMOTIONS_PANEL_ID), localText.getText("TXT_KEY_PEDIA_CATEGORY_PROMOTION", ()), "", True, True, self.PROMOTIONS_PANEL_X, self.PROMOTIONS_PANEL_Y, self.PROMOTIONS_PANEL_W, self.PROMOTIONS_PANEL_H, PanelStyles.PANEL_STYLE_BLUE50)
		
		# MOD - RI - UI scaling: drop the icon list further below the panel title at larger fonts so the
		# icons clear the taller "Promotions" heading (same title-pad formula as the Special panel: 0 at
		# Normal, +10/+20 at Large/XL). List height trims by the same amount to keep it inside the panel.
		iTitlePad = RIUIScale.grow(45)
		screen.addMultiListControlGFC(self.record(self.PROMOTIONS_LIST_ID), "", self.PROMOTIONS_PANEL_X+15, self.PROMOTIONS_PANEL_Y+40+iTitlePad, self.PROMOTIONS_PANEL_W-20, self.PROMOTIONS_PANEL_H-40-iTitlePad, 1, self.PROMOTION_ICON_SIZE, self.PROMOTION_ICON_SIZE, TableStyles.TABLE_STYLE_STANDARD)
		
		for eLoopPromotion in range(gc.getNumPromotionInfos()):
			if (isPromotionValid(eLoopPromotion, self.eUnit, False)):
				pLoopPromotion = gc.getPromotionInfo(eLoopPromotion)
				if (not pLoopPromotion.isGraphicalOnly() and not pLoopPromotion.isSpecial() and not pLoopPromotion.isTemporary()):
					screen.appendMultiListButton(self.PROMOTIONS_LIST_ID, gc.getPromotionInfo(eLoopPromotion).getButton(), 0, WidgetTypes.WIDGET_PEDIA_JUMP_TO_PROMOTION, eLoopPromotion, -1, False)
