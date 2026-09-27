## BugUIScalingOptionsTab
##
## "UI scaling" tab on the BUG Options screen: player-facing interface-scaling
## controls. For now it holds the font-size selector; it is meant to gather other
## interface-scaling settings over time.
##
## Font size (RIUISCALE__FontSize) is a Python-only int list (index 0..2 =
## Small / Normal / Large). It does nothing on its own: the player picks a size
## and clicks "Apply font size", which is routed to handleBugApplyFontSize() in
## BugOptionsScreen.py. That routing goes THROUGH the shipped
## handleBugExitButtonInput callback (which branches on this button's name),
## because a newly-added callback NAME never fires on this CyGTabCtrl - the same
## trick the RIRENDER "reset borders" button uses. handleBugApplyFontSize copies
## the matching Scaleform theme preset over Civ4Theme_Common_Active.thm; the new
## font size appears after the game is restarted (glyphs are rasterized once at
## theme load and cannot be resized mid-session).
##
## Icon sizes (RIUISCALE__TechIconSize / PlotIconSize) use the same pattern: an
## "Apply icon sizes" button, routed the same way to handleBugApplyIconSizes(),
## closes the screen and tells the player the change applies after a reload.
##
## Text (tab title, option label/help, list labels, button title/hover) lives in
## Assets/XML/Text/Interface Options.xml under TXT_KEY_..._RIUISCALE...; the
## literals passed here are only fallbacks if a key is missing.

import BugOptionsTab

class BugUIScalingOptionsTab(BugOptionsTab.BugOptionsTab):
	"Realism Invictus UI-scaling options tab"

	def __init__(self, screen):
		BugOptionsTab.BugOptionsTab.__init__(self, "RIUISCALE", "UI scaling")

	def create(self, screen):
		tab = self.createTab(screen)
		panel = self.createMainPanel(screen)
		column = self.addOneColumnLayout(screen, panel)

		# ===== Font size =====
		self.addLabel(screen, column, "RIUISCALE_HdrFont", "Interface font:")
		a, b = self.addTwoColumnLayout(screen, column, "RIUISCALE_FontC")
		self.addTextDropdown(screen, a, b, "RIUISCALE__FontSize")

		# Apply button - see the module header. Routed through the registered
		# handleBugExitButtonInput; it branches on this button's name
		# ("RIUISCALE_ApplyFont...") and calls handleBugApplyFontSize. A left-
		# aligned HBox so the button hugs its label instead of stretching.
		self.addSpacer(screen, column, "RIUISCALE_ApplySp")
		applyRow = "RIUISCALE_ApplyRow"
		screen.attachHBox(column, applyRow)
		screen.setLayoutFlag(applyRow, "LAYOUT_LEFT")
		self.addButton(screen, applyRow, "RIUISCALE_ApplyFont",
				"handleBugExitButtonInput", "Apply font size",
				"Saves the selected font size and closes the Options screen. Restart Beyond the Sword to see the change take effect.")

		# ===== Hover help / tooltips =====
		# DLL-read width options (MainInterface__*), applied by
		# SelfMod.cpp::refreshPlotHelp(): the mouseover tooltip max width
		# (setToolTipWidth, px cap on the widget help box), the tile hover-help
		# width (setPlotHelpWidth, char-unit wrap), and the plot-help max-units cap.
		# Both width knobs are baked operands read when each box is built, so they
		# take full effect on reload; max-units applies on options-close. Labels/help
		# come from each option's definition in Assets/Config/BUG Main Interface.xml.
		self.addSpacer(screen, column, "RIUISCALE_TipSp")
		self.addLabel(screen, column, "RIUISCALE_HdrTip", "Hover help:")
		# labels | edits | expanding spacer, so the narrow edits keep their content
		# width instead of stretching across the tab (same trick as the old panel).
		left, mid, right = self.addThreeColumnLayout(screen, column, "RIUISCALE_TipCols")
		self.addNarrowTextEdit(screen, left, mid, "MainInterface__ToolTipWidth")
		self.addNarrowTextEdit(screen, left, mid, "MainInterface__PlotHelpWidth")
		self.addNarrowTextEdit(screen, left, mid, "MainInterface__PlotHelpMaxIndividualUnits")
		screen.setLayoutFlag(right, "LAYOUT_SIZE_HPREFERREDEXPANDING")

		# ===== Icon sizes =====
		# Python-only int lists read in CvMainInterface (pixels 32/48/64). Baked when the
		# interface is built, so they take effect after the game is reloaded, not live.
		self.addSpacer(screen, column, "RIUISCALE_IconSp")
		self.addLabel(screen, column, "RIUISCALE_HdrIcon", "Icon sizes:")
		ia, ib = self.addTwoColumnLayout(screen, column, "RIUISCALE_IconC")
		self.addTextDropdown(screen, ia, ib, "RIUISCALE__TechIconSize")
		self.addTextDropdown(screen, ia, ib, "RIUISCALE__PlotIconSize")

		# Apply button, same mechanism as the font one: routed through
		# handleBugExitButtonInput, which branches on the name ("RIUISCALE_ApplyIcons...")
		# and calls handleBugApplyIconSizes (close the screen + reload notice).
		self.addSpacer(screen, column, "RIUISCALE_ApplyIconsSp")
		iconRow = "RIUISCALE_ApplyIconsRow"
		screen.attachHBox(column, iconRow)
		screen.setLayoutFlag(iconRow, "LAYOUT_LEFT")
		self.addButton(screen, iconRow, "RIUISCALE_ApplyIcons",
				"handleBugExitButtonInput", "Apply icon sizes",
				"Saves the selected icon sizes and closes the Options screen. Reload your game to see the change take effect.")
