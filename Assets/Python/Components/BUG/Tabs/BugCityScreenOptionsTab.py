## BugCityScreenOptionsTab
##
## Tab for the BUG City Screen Options.
##
## Copyright (c) 2007-2008 The BUG Mod.
##
## Author: EmperorFool

import BugOptionsTab

class BugCityScreenOptionsTab(BugOptionsTab.BugOptionsTab):
	"BUG City Screen Options Screen Tab"
	
	def __init__(self, screen):
		BugOptionsTab.BugOptionsTab.__init__(self, "CityScreen", "City Screen")

	def create(self, screen):
		tab = self.createTab(screen)
		panel = self.createMainPanel(screen)
		column = self.addOneColumnLayout(screen, panel)
		
		#left, right = self.addTwoColumnLayout(screen, column, "Page", True)
		left, middle, right = self.addThreeColumnLayout(screen, column, "Page", True) # K-Mod
		
		self.createRawYieldsPanel(screen, left)
		self.addSpacer(screen, left, "CityScreen1")
		self.createHurryDetailPanel(screen, left)
		self.addSpacer(screen, left, "CityScreen2")
		self.createNewCityEmphasisPanel(screen, left)
		self.addSpacer(screen, left, "CityScreen3")
		self.createProductionQueuePanel(screen, left) # was middle; swapped with the Governor group (2 lines out for 3 in leaves the middle column one line shorter, matching the extra line New Cities added on the left)

		self.createBuildingActualEffectsPanel(screen, middle) # was left
		self.addSpacer(screen, middle, "CityScreen4") # was left
		self.createProductionSelectorPanel(screen, middle)
		self.addSpacer(screen, middle, "CityScreen5")
		self.createGovernorPanel(screen, middle)

		#self.createCityBarPanel(screen, right)
		self.createGreatPersonBarPanel(screen, right) # was left
		self.addSpacer(screen, right, "CityScreen6")
		self.createMiscellaneousPanel(screen, right)
		
	def createRawYieldsPanel(self, screen, panel):
		self.addLabel(screen, panel, "TradeRoutesTable", "Trade Routes Table:")
		###self.addCheckboxTextDropdown(screen, left, left, "CityScreen__RawYields", "CityScreen__RawYields_View")
		self.addCheckbox(screen, panel, "CityScreen__RawYields")
		#self.addTextDropdown(screen, panel, panel, "CityScreen__RawYieldsView", True)
		#self.addTextDropdown(screen, panel, panel, "CityScreen__RawYieldsTiles", True)
		
	def createHurryDetailPanel(self, screen, panel):
		self.addLabel(screen, panel, "HurryDetail", "Hurry Detail:")
		left, right = self.addTwoColumnLayout(screen, panel, "HurryDetail", False)
		#self.addCheckbox(screen, left, "CityBar__HurryAssist")
		#self.addCheckbox(screen, right, "CityBar__HurryAssistIncludeCurrent")
		self.addCheckbox(screen, left, "CityScreen__WhipAssist")
		self.addCheckbox(screen, right, "CityScreen__WhipAssistOverflowCountCurrentProduction")
		#self.addCheckbox(screen, left, "MiscHover__HurryOverflow")
		#self.addCheckbox(screen, right, "MiscHover__HurryOverflowIncludeCurrent")
		
	def createBuildingActualEffectsPanel(self, screen, panel):
		self.addLabel(screen, panel, "BuildingEffects", "Building Actual Effects in Hovers:")
		left, right = self.addTwoColumnLayout(screen, panel, "BuildingEffects", False)
		self.addCheckbox(screen, left, "MiscHover__BuildingActualEffects")
		#self.addCheckbox(screen, left, "MiscHover__BuildingAdditionalFood")
		self.addCheckbox(screen, left, "MiscHover__BuildingAdditionalProduction")
		self.addCheckbox(screen, left, "MiscHover__BuildingAdditionalCommerce")
		self.addCheckbox(screen, left, "MiscHover__BuildingSavedMaintenance")
		self.addSpacer(screen, right, "CityScreen2a")
		self.addCheckbox(screen, right, "MiscHover__BuildingAdditionalHealth")
		self.addCheckbox(screen, right, "MiscHover__BuildingAdditionalHappiness")
		self.addCheckbox(screen, right, "MiscHover__BuildingAdditionalGreatPeople")
		#self.addCheckbox(screen, right, "MiscHover__BuildingAdditionalDefense")
		
	def createGreatPersonBarPanel(self, screen, panel):
		self.addLabel(screen, panel, "GreatPersonBar", "Great Person Bar:")
		self.addCheckbox(screen, panel, "CityScreen__GreatPersonTurns")
		self.addCheckbox(screen, panel, "CityScreen__GreatPersonInfo")
		#self.addCheckbox(screen, panel, "MiscHover__GreatPeopleRateBreakdown")
		
	def createProductionQueuePanel(self, screen, panel):
		self.addLabel(screen, panel, "ProductionQueue", "Production Queue:")
		# Side by side (like Hurry Detail): stacked, they made the left page column a row
		# taller than the page, which forced the vertical scrollbar (and then the horizontal one).
		left, right = self.addTwoColumnLayout(screen, panel, "ProductionQueue", False)
		self.addCheckbox(screen, left, "CityScreen__ProductionStarted")
		self.addCheckbox(screen, right, "CityScreen__GroupQueueItems")
		#left, center, right = self.addThreeColumnLayout(screen, panel, "ProductionDecay")
		#self.addLabel(screen, left, "ProductionDecay", "Decay:")
		#self.addCheckbox(screen, center, "CityScreen__ProductionDecayQueue")
		#self.addCheckbox(screen, right, "CityScreen__ProductionDecayHover")
		#self.addIntDropdown(screen, left, center, "CityScreen__ProductionDecayQueueUnitThreshold", True)
		#self.addIntDropdown(screen, left, center, "CityScreen__ProductionDecayQueueBuildingThreshold", True)
		#self.addIntDropdown(screen, None, right, "CityScreen__ProductionDecayHoverUnitThreshold")
		#self.addIntDropdown(screen, None, right, "CityScreen__ProductionDecayHoverBuildingThreshold")
		
	def createProductionSelectorPanel(self, screen, panel):
		self.addLabel(screen, panel, "ProductionSelector", "Production Selector:")
		self.addCheckbox(screen, panel, "CityScreen__SortedIcons")	
		self.addTextDropdown(screen, panel, panel, "CityScreen__IconSize", True)
		
	#def createCityBarPanel(self, screen, panel):
		#self.addLabel(screen, panel, "CitybarHover", "City Bar Hover:")
		#left, right = self.addTwoColumnLayout(screen, panel, "CityBarHover", False)
		
		#self.addCheckbox(screen, left, "CityBar__BaseValues")
		#self.addCheckbox(screen, left, "CityBar__Health")
		#self.addCheckbox(screen, left, "CityBar__Happiness")
		#self.addCheckbox(screen, left, "CityBar__FoodAssist")
		#self.addCheckbox(screen, left, "CityBar__BaseProduction")
		#self.addCheckbox(screen, left, "CityBar__TradeDetail")
		#self.addCheckbox(screen, left, "CityBar__Commerce")
		#self.addCheckbox(screen, left, "CityBar__CultureTurns")
		#self.addCheckbox(screen, left, "CityBar__GreatPersonTurns")
		
		#self.addLabel(screen, right, "Cityanger", "City Anger:")
		#self.addCheckbox(screen, right, "CityBar__HurryAnger")
		#self.addCheckbox(screen, right, "CityBar__DraftAnger")
		
		#self.addSpacer(screen, right, "CityScreen5")
		#self.addCheckbox(screen, right, "CityBar__BuildingActualEffects")
		#self.addCheckbox(screen, right, "CityBar__BuildingIcons")
		#self.addCheckbox(screen, right, "CityBar__Specialists")
		#self.addCheckbox(screen, right, "CityBar__RevoltChance")
		#self.addCheckbox(screen, right, "CityBar__HideInstructions")
		# EF: Airport Icons option is on Map tab
		###self.addCheckbox(screen, right, "CityBar__AirportIcons")
		
	def createNewCityEmphasisPanel(self, screen, panel):
		self.addLabel(screen, panel, "NewCityEmphasis", "New Cities:")
		self.addCheckbox(screen, panel, "CityScreen__NewCityAvoidUnhappy")
		self.addCheckbox(screen, panel, "CityScreen__NewCityAvoidUnhealth")
		self.addCheckbox(screen, panel, "CityScreen__NewCityAvoidEpidemics")

	def createGovernorPanel(self, screen, panel):
		# Lives at the bottom of the MIDDLE page column, swapped there with the
		# Production Queue group (2 lines): all three columns sit at the height
		# budget, and the left one runs a line over it with a 3-line group, so
		# the swap must shed a net line from the left. One extra row in a column
		# forces the vertical scrollbar (which then forces the horizontal one).
		self.addLabel(screen, panel, "Governor", "Governor:")
		# The edit control has a hard ~180px engine-side minimum width (not in
		# the theme - Civ4Theme_Edit.thm says 64px - and it survives HMIN and
		# LAYOUT_LEFT cages, so it comes from the EXE's attachEdit). Stack the
		# edit UNDER its label in a left-aligned row so the label|edit sum can
		# not widen this page column past its other content. Attached inline
		# (not via addNarrowTextEdit) so the label lands ABOVE the row: widgets
		# stack in attach order, and the row must be attached after the label.
		name = "CityScreen__AvoidEpidemicsLimit"
		option = self.getOption(name)
		if (option is None):
			self.addMissingOption(screen, panel, name)
		else:
			label = name + "Label"
			screen.attachLabel(panel, label, option.getTitle())
			screen.setControlFlag(label, "CF_LABEL_DEFAULTSIZE")
			row = "GovernorRow"
			screen.attachHBox(panel, row)
			screen.setLayoutFlag(row, "LAYOUT_LEFT")
			control = name + "Edit"
			screen.attachEdit(row, control, str(option.getValue()),
					self.callbackIFace, "handleBugTextEditChange", name)
			screen.setToolTip(control, option.getTooltip())
			screen.setLayoutFlag(control, "LAYOUT_SIZE_HMIN")
			if not option.isEnabled():
				screen.setEnabled(control, False)

	def createMiscellaneousPanel(self, screen, panel):
		self.addLabel(screen, panel, "Misc", "Miscellaneous:")
		self.addCheckbox(screen, panel, "MiscHover__BaseCommerce")
		self.addCheckbox(screen, panel, "CityScreen__FoodAssist")
		self.addCheckbox(screen, panel, "CityScreen__Anger_Counter")
		self.addCheckbox(screen, panel, "CityScreen__TooltipReasons") # MOD - RI - Tooltip Reasons
		self.addCheckbox(screen, panel, "CityScreen__CultureTurns")
		self.addCheckbox(screen, panel, "MainInterface__ProgressBarsTickMarks")
		self.addCheckbox(screen, panel, "CityScreen__OnlyPresentReligions")
		#self.addCheckbox(screen, panel, "CityScreen__OnlyPresentCorporations")
		#self.addCheckbox(screen, panel, "CityScreen__Specialists")
		self.addTextDropdown(screen, panel, panel, "CityScreen__Specialists", True)
		#self.addCheckbox(screen, panel, "MiscHover__RemoveSpecialist")
		
		#self.addCheckbox(screen, panel, "MiscHover__UnitExperience")
		#self.addCheckbox(screen, panel, "MiscHover__UnitExperienceModifiers")
		#self.addCheckbox(screen, panel, "MiscHover__ConscriptUnit")
		#self.addCheckbox(screen, panel, "MiscHover__ConscriptLimit")
		#self.addCheckbox(screen, panel, "CityScreen__ProductionPopupTrainCivilianUnitsForever")
		#self.addCheckbox(screen, panel, "CityScreen__ProductionPopupTrainMilitaryUnitsForever")
