## BugScoreOptionsTab
##
## Tab for the BUG Scoreboard Options.
##
## Copyright (c) 2007-2008 The BUG Mod.
##
## Author: EmperorFool

import BugOptionsTab

class BugScoreOptionsTab(BugOptionsTab.BugOptionsTab):
	"BUG Scores Options Screen Tab"
	
	def __init__(self, screen):
		BugOptionsTab.BugOptionsTab.__init__(self, "Scores", "Scoreboard")

	def create(self, screen):
		tab = self.createTab(screen)
		panel = self.createMainPanel(screen)
		column = self.addOneColumnLayout(screen, panel)
		
		left, right = self.addTwoColumnLayout(screen, column, "Alerts", True)
		self.addLabel(screen, left, "Scores_General", "General:")
		self.addTextDropdown(screen, left, left, "Scores__DisplayName")
		self.addCheckbox(screen, left, "Scores__UsePlayerName")
		self.addCheckbox(screen, left, "Scores__ShowMinor")
		
		#self.addLabel(screen, left, "Scores_Dead_Civs", "Dead Civilizations:")
		self.addCheckbox(screen, left, "Scores__ShowDead")
		self.addCheckbox(screen, left, "Scores__TagDead")
		self.addCheckbox(screen, left, "Scores__GreyDead")
		self.addCheckbox(screen, left, "Scores__AttitudeReasons") # MOD - RI - Tooltip Reasons
		
		self.addLabel(screen, right, "Scores_New_Columns", "Additional Columns:")
		col1L, col1R, col2, col3 = self.addMultiColumnLayout(screen, right, 4, "Scores_Power_Column")
		self.addCheckboxTextDropdown(screen, col1L, col1R, "Scores__Power", "Scores__PowerFormula", "LAYOUT_LEFT")
		self.addIntDropdown(screen, col1L, col1R, "Scores__PowerDecimals", True, "LAYOUT_LEFT")
		self.addColorDropdown(screen, col1L, col1R, "Scores__PowerColor", True, "LAYOUT_LEFT")
		self.addFloatDropdown(screen, col1L, col1R, "Scores__PowerHighRatio", True, "LAYOUT_LEFT")
		self.addColorDropdown(screen, col1L, col1R, "Scores__PowerHighColor", True, "LAYOUT_LEFT")
		self.addFloatDropdown(screen, col1L, col1R, "Scores__PowerLowRatio", True, "LAYOUT_LEFT")
		self.addColorDropdown(screen, col1L, col1R, "Scores__PowerLowColor", True, "LAYOUT_LEFT")
		
		self.addSpacer(screen, col2, "Scores_New_Columns", 3)
		
		self.addCheckbox(screen, col3, "Scores__Delta")
		self.addCheckbox(screen, col3, "Scores__DeltaIncludeCurrent")
		self.addLabel(screen, col3, "Scores_Icons", "Icons:")
		self.addCheckbox(screen, col3, "Scores__Attitude")
		self.addCheckbox(screen, col3, "Scores__WorstEnemy")
		self.addCheckbox(screen, col3, "Scores__WHEOOH") # disabled by K-Mod
		self.addCheckbox(screen, col3, "Scores__Cities")
		self.addCheckbox(screen, col3, "Scores__GoldTrade") # MOD - RI - Gold Trade Scoreboard
		
		screen.attachHSeparator(column, column + "Sep")
		
		left, space, center, right = self.addMultiColumnLayout(screen, column, 4, "Advanced_Scores_Column")
		#self.addLabel(screen, left, "Scores_Grid", "Advanced Layout:")
		self.addCheckbox(screen, left, "Scores__AlignIcons")
		self.addCheckbox(screen, left, "Scores__GroupVassals")
		self.addCheckbox(screen, left, "Scores__LeftAlignName")
		self.addCheckboxIntDropdown(screen, left, left, "Scores__ResearchIcons", "Scores__ResearchIconSize")
		
		self.addSpacer(screen, space, "Scores_Grid", 3)
		
		#self.addSpacer(screen, center, "Scoreboard_Tab")
		#self.addLabel(screen, center, "Scores_Order", "Column Order:")		
		self.addTextEdit(screen, center, center, "Scores__DisplayOrder")
		centerL, centerR = self.addTwoColumnLayout(screen, center, "Scores")
		self.addIntDropdown(screen, centerL, centerR, "Scores__DefaultSpacing", True, "LAYOUT_LEFT")
		self.addIntDropdown(screen, centerL, centerR, "Scores__MaxPlayers", True, "LAYOUT_LEFT")
		self.addIntDropdown(screen, centerL, centerR, "Scores__LineHeight", True, "LAYOUT_LEFT")
		# MOD - START - RI - Scoreboard options layout
		# A label is shorter than a dropdown, so the label column stacked tighter than the dropdowns and each label
		# rode higher than its own dropdown, more so row by row. Stretch the label column to the dropdown column's
		# height, share it out evenly between the labels, and centre each label in its share.
		# NO_VEXPAND_PARENT: the label column fills its row but must not grow it; without it the row (and the label
		# column with it) stretched to the full height of the panel and the labels spread twice as far as the dropdowns.
		screen.setLayoutFlag(centerL, "LAYOUT_SIZE_VEXPANDING")
		screen.setLayoutFlag(centerL, "LAYOUT_SIZE_NO_VEXPAND_PARENT")
		screen.setLayoutFlag(centerL, "LAYOUT_VEVENSTRETCH")
		# Both columns sat a few pixels above the left column's rows: give their row box the theme's form margin
		# (Size_OuterMargin, 8px), which moves labels and dropdowns down together.
		screen.setLayoutFlag("ScoresHBox", "LAYOUT_SPACING_FORM")
		for szOption in ("Scores__DefaultSpacing", "Scores__MaxPlayers", "Scores__LineHeight"):
			screen.setLayoutFlag(szOption + "Label", "LAYOUT_VCENTER")
			screen.setControlFlag(szOption + "Label", "CF_LABEL_TEXT_VCENTER")
		# MOD - END - RI - Scoreboard options layout
		#Platy Scoreboard
		#screen.attachHSeparator(column, column + "platy")
		#left, space, center, right = self.addMultiColumnLayout(screen, column, 4, "platy")
		#self.addCheckbox(screen, left, "Scores__Platy")
		#self.addCheckbox(screen, right, "Scores__Platy")
	        #Platy Scoreboard
