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
