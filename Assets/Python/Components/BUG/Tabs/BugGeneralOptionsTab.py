## BugGeneralOptionsTab
##
## Tab for the BUG General Options (Main and City Screens).
##
## Copyright (c) 2007-2008 The BUG Mod.
##
## Author: EmperorFool

import BugOptionsTab

class BugGeneralOptionsTab(BugOptionsTab.BugOptionsTab):
	"BUG General Options Screen Tab"
	
	def __init__(self, screen):
		BugOptionsTab.BugOptionsTab.__init__(self, "General", "General")

	def create(self, screen):
		tab = self.createTab(screen)
		panel = self.createMainPanel(screen)
		column = self.addOneColumnLayout(screen, panel)

		left, center, right = self.addThreeColumnLayout(screen, column, "Top", True)
		
		self.createGreatPersonGeneralPanel(screen, left)
		self.addSpacer(screen, left, "General1")
		self.createTechSplashPanel(screen, left)
		self.addSpacer(screen, left, "General2")
		#self.createLeaderheadPanel(screen, left)

		#self.createAutoSavePanel(screen, center)
		#self.addSpacer(screen, center, "General3")
		#self.createActionsPanel(screen, center)

		self.createInfoPanePanel(screen, center)
		self.addSpacer(screen, center, "General4")
		self.createPlotTooltipPanel(screen, center)
		self.createMiscellaneousPanel(screen, right)
#		if Buffy.isEnabled():
#			self.addSpacer(screen, right, "General5")
#			self.createBuffyPanel(screen, right)

	def createGreatPersonGeneralPanel(self, screen, panel):
		self.addLabel(screen, panel, "ProgressBars", "Progress Bars:")
		self.addCheckboxTextDropdown(screen, panel, panel, "MainInterface__GPBar", "MainInterface__GPBar_Types")
		#self.addCheckbox(screen, panel, "MainInterface__GPBar")
		#self.addTextDropdown(screen, panel, panel, "MainInterface__GPBar_Types", True)
		self.addCheckbox(screen, panel, "MainInterface__Combat_Counter")
		
#	def createLeaderheadPanel(self, screen, panel):
#		self.addLabel(screen, panel, "Leaderheads", "Leaderheads:")
#		self.addCheckbox(screen, panel, "MiscHover__LeaderheadHiddenAttitude")
#		self.addCheckbox(screen, panel, "MiscHover__LeaderheadWorstEnemy")
#		self.addCheckbox(screen, panel, "MiscHover__LeaderheadDefensivePacts")
		
	def createAutoSavePanel(self, screen, panel):
		self.addLabel(screen, panel, "AutoSave", "AutoSave:")
		self.addCheckbox(screen, panel, "AutoSave__CreateStartSave")
		self.addCheckbox(screen, panel, "AutoSave__CreateEndSave")
		self.addCheckbox(screen, panel, "AutoSave__CreateExitSave")
		self.addCheckbox(screen, panel, "AutoSave__UsePlayerName")
		
	def createActionsPanel(self, screen, panel):
		self.addLabel(screen, panel, "Actions", "Actions:")
		self.addCheckbox(screen, panel, "Actions__AskDeclareWarUnits")
		self.addCheckbox(screen, panel, "Actions__SentryHealing")
		self.addCheckbox(screen, panel, "Actions__SentryHealingOnlyNeutral", True)
		self.addCheckbox(screen, panel, "Actions__PreChopForests")
		self.addCheckbox(screen, panel, "Actions__PreChopImprovements")
		
	def createTechSplashPanel(self, screen, panel):
		self.addLabel(screen, panel, "TechWindow", "Tech Splash Screen:")
		self.addTextDropdown(screen, panel, panel, "TechWindow__ViewType", True)
		self.addCheckbox(screen, panel, "TechWindow__CivilopediaText")

#	def createBuffyPanel(self, screen, panel):
#		self.addLabel(screen, panel, "BUFFY", "BUFFY:")
#		self.addCheckbox(screen, panel, "BUFFY__WarningsDawnOfMan")
#		self.addCheckbox(screen, panel, "BUFFY__WarningsSettings")

	def addNarrowTextEdit(self, screen, labelPanel, controlPanel, name):
		# Like addTextEdit, but the edit box hugs its content (LAYOUT_SIZE_HMIN)
		# instead of stretching full width, so short numeric values get a tight
		# box. Mirrors BugRealismRenderOptionsTab.addNarrowTextEdit; the option is
		# type="string" so partial input while typing never crashes the setter
		# (the DLL validates the text and reverts nonsense to the engine default).
		# Label and edit go in separate panels (two column layout) so they line up.
		option = self.getOption(name)
		if (option is None):
			self.addMissingOption(screen, labelPanel, name)
			return
		label = name + "Label"
		screen.attachLabel(labelPanel, label, option.getTitle())
		screen.setControlFlag(label, "CF_LABEL_DEFAULTSIZE")
		control = name + "Edit"
		screen.attachEdit(controlPanel, control, str(option.getValue()),
				self.callbackIFace, "handleBugTextEditChange", name)
		screen.setToolTip(control, option.getTooltip())
		screen.setLayoutFlag(control, "LAYOUT_SIZE_HMIN")
		if not option.isEnabled():
			screen.setEnabled(control, False)
		return control

	def createPlotTooltipPanel(self, screen, panel):
		# Tile (plot) hover help tunables, formerly the GlobalDefines
		# PLOT_HELP_WIDTH / PLOT_HELP_MAX_INDIVIDUAL_UNITS. Read by the DLL via
		# getBugOptionSTRING("MainInterface__...") in SelfMod.cpp::refreshPlotHelp().
		# Max-units applies on options-close (read per-tooltip); width takes
		# effect only on reload (the EXE caches the help-box width at interface
		# load), so its help text tells the user a reload is needed.
		self.addLabel(screen, panel, "PlotTooltip", "Plot Tooltip:")
		# Three columns: labels | edits | spacer. The column hbox is
		# HPREFERREDEXPANDING, so without a spacer the leftover width is dumped
		# into the last (edit) column and stretches the boxes wide enough to
		# overflow the tab. Making the empty third column the expanding one soaks
		# up that slack, leaving the labels and edits at their content width.
		left, mid, right = self.addThreeColumnLayout(screen, panel, "PlotTooltipCols")
		self.addNarrowTextEdit(screen, left, mid, "MainInterface__PlotHelpWidth")
		self.addNarrowTextEdit(screen, left, mid, "MainInterface__PlotHelpMaxIndividualUnits")
		screen.setLayoutFlag(right, "LAYOUT_SIZE_HPREFERREDEXPANDING")

	def createInfoPanePanel(self, screen, panel):
		self.addLabel(screen, panel, "InfoPane", "Unit/Stack Info:")
		self.addCheckbox(screen, panel, "MainInterface__UnitMovementPointsFraction")
		self.addCheckbox(screen, panel, "MainInterface__StackMovementPoints")
		self.addCheckbox(screen, panel, "MainInterface__StackPromotions")
		left, center, right = self.addThreeColumnLayout(screen, panel, "StackPromotionColors")
		self.addCheckbox(screen, left, "MainInterface__StackPromotionCounts", True)
		self.addColorDropdown(screen, center, right, "MainInterface__StackPromotionColor", False)
		self.addColorDropdown(screen, center, right, "MainInterface__StackPromotionColorAll", False)
		
	def createMiscellaneousPanel(self, screen, panel):
		self.addLabel(screen, panel, "Misc", "Misc:")
		self.addCheckbox(screen, panel, "MainInterface__GoldRateWarning")
		self.addCheckbox(screen, panel, "MainInterface__MinMax_Commerce")
		self.addCheckbox(screen, panel, "MainInterface__ProgressBarsTickMarks")
		#self.addTextDropdown(screen, panel, panel, "MainInterface__BuildIconSize", True)
		self.addCheckbox(screen, panel, "MainInterface__CityArrows")
		self.addCheckbox(screen, panel, "MainInterface__RapidUnitCycling")
		self.addCheckbox(screen, panel, "MainInterface__SimpleSelection")
		self.addCheckbox(screen, panel, "MainInterface__BiggerLowerRight")
		self.addCheckbox(screen, panel, "MainInterface__WarIndicators")
		self.addCheckbox(screen, panel, "MainInterface__WASDScroll")
