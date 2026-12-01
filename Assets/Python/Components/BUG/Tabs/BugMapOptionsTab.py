# BugMapOptionsTab
##
## Tab for the BUG Map Options.
##
## Copyright (c) 2009 The BUG Mod.
##
## Author: EmperorFool

import BugOptionsTab

class BugMapOptionsTab(BugOptionsTab.BugOptionsTab):
	"BUG Nap Options Screen Tab"
	
	def __init__(self, screen):
		BugOptionsTab.BugOptionsTab.__init__(self, "Map", "Map")

	def create(self, screen):
		tab = self.createTab(screen)
		panel = self.createMainPanel(screen)
		column = self.addOneColumnLayout(screen, panel)
		
		left, right = self.addTwoColumnLayout(screen, column, "Top", True)
		
		self.addLabel(screen, left, "StrategyOverlay", "Strategy Layer:")
		self.addCheckbox(screen, left, "StrategyOverlay__Enabled")
		self.addCheckbox(screen, left, "StrategyOverlay__ShowDotMap")
		self.addCheckbox(screen, left, "StrategyOverlay__DotMapDrawDots")
		leftL, leftR = self.addTwoColumnLayout(screen, left, "DotMapBrightness")
		#self.addTextEdit(screen, leftL, leftR, "StrategyOverlay__DotMapDotIcon")
		self.addSlider(screen, leftL, leftR, "StrategyOverlay__DotMapBrightness", False, False, False, "up", 0, 100)
		self.addSlider(screen, leftL, leftR, "StrategyOverlay__DotMapHighlightBrightness", False, False, False, "up", 0, 100)
		
		
		#self.addLabel(screen, center, "CityBar", "CityBar:")
		#self.addCheckbox(screen, center, "CityBar__AirportIcons")
		#self.addCheckbox(screen, center, "CityBar__StarvationTurns")
		
		#self.addLabel(screen, center, "TileHover", "Tile Hover:")
		#self.addCheckbox(screen, center, "MiscHover__LatLongCoords")
		#self.addCheckbox(screen, center, "MiscHover__PartialBuilds")
		
		
		self.addLabel(screen, left, "Minimap", "Minimap:")
		leftL, leftR = self.addTwoColumnLayout(screen, left, "MinimapCols")
		self.addTextDropdown(screen, leftL, leftR, "MainInterface__MinimapWaterMode")

		self.addLabel(screen, left, "Misc", "Misc:")
		self.addCheckbox(screen, left, "MainInterface__FieldOfView")
		self.addCheckbox(screen, left, "MainInterface__FieldOfView_Remember", True)
		self.addCheckbox(screen, left, "EventSigns__Enabled")
		#self.addCheckbox(screen, left, "Actions__IgnoreHarmlessBarbarians")

		# MOD - START - RI - advc.004m - Start with resource icons
		self.addCheckbox(screen, left, "MainInterface__StartWithResourceIcons")
		# MOD - END - RI - advc.004m - Start with resource icons

		self.addLabel(screen, right, "Units", "Units:")

		# MOD - START - RI - Promotion Glow
		self.addCheckbox(screen, right, "MainInterface__PromotionGlowSelectedOnly")
		# MOD - END - RI - Promotion Glow

		# MOD - START - RI - Flag stack count
		self.addCheckbox(screen, right, "MainInterface__FlagStackCount")
		# Position, scale and colours; read by the DLL (SelfMod.cpp::refreshPlotHelp)
		rightL, rightR = self.addTwoColumnLayout(screen, right, "FlagStackCountCols")
		self.addNarrowTextEdit(screen, rightL, rightR, "MainInterface__FlagStackCountX")
		self.addNarrowTextEdit(screen, rightL, rightR, "MainInterface__FlagStackCountY")
		self.addNarrowTextEdit(screen, rightL, rightR, "MainInterface__FlagStackCountScale")
		self.addTextDropdown(screen, rightL, rightR, "MainInterface__FlagStackCountNumberColor")
		self.addTextDropdown(screen, rightL, rightR, "MainInterface__FlagStackCountBackgroundColor")
		self.addTextDropdown(screen, rightL, rightR, "MainInterface__FlagStackCountUnderlayColor")
		# MOD - END - RI - Flag stack count

		# MOD - START - RI - advc.011b - Partial build progress in tile hover
		self.addLabel(screen, right, "TileHover", "Tile Hover:")
		self.addCheckbox(screen, right, "MiscHover__PartialBuilds")
		# MOD - END - RI - advc.011b - Partial build progress in tile hover
		
		
		#screen.attachHSeparator(column, column + "Sep1")
		
		#left, right = self.addTwoColumnLayout(screen, column, "MapFinderEnabled", True)
		#self.addLabel(screen, left, "MapFinder", "MapFinder:")
		#self.addCheckbox(screen, right, "MapFinder__Enabled")
		
		#self.addTextEdit(screen, column, column, "MapFinder__Path")
		#self.addTextEdit(screen, column, column, "MapFinder__SavePath")
		
		#left, right = self.addTwoColumnLayout(screen, column, "MapFinder", True)
		#leftL, leftR = self.addTwoColumnLayout(screen, left, "MapFinderDelays")
		#self.addFloatDropdown(screen, leftL, leftR, "MapFinder__RegenerationDelay")
		#self.addFloatDropdown(screen, leftL, leftR, "MapFinder__SkipDelay")
		#self.addFloatDropdown(screen, leftL, leftR, "MapFinder__SaveDelay")
		
		#rightL, rightR = self.addTwoColumnLayout(screen, right, "MapFinderLimits")
		#self.addTextEdit(screen, rightL, rightR, "MapFinder__RuleFile")
		#self.addTextEdit(screen, rightL, rightR, "MapFinder__RegenerationLimit")
		#self.addTextEdit(screen, rightL, rightR, "MapFinder__SaveLimit")
