## BugUIScalingOptionsTab
##
## "UI scaling" tab on the BUG Options screen: player-facing interface-scaling
## controls. For now it holds the font-size selector; it is meant to gather other
## interface-scaling settings over time.
##
## Layout mirrors the Graphics tab: font size + hover help in the left column,
## icon sizes in the right, each Apply button directly under its dropdowns.
##
## Font size (RIUISCALE__FontSize) is a Python-only int list (index = row of the
## size registry in RIUIScale.py: Small / Normal / Large / Extra Large). It does nothing on its own: the player picks a size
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

		# Layout mirrors the Graphics tab (BugRealismRenderOptionsTab): two main
		# columns defined once at the top, split by the vertical separator - font
		# size and hover help on the left, icon sizes and city billboards on the
		# right (sections divided by horizontal separators). Each section's fields
		# sit in an indentBlock under its header. Dropdown sections use one HBox per
		# option (label beside its dropdown); the hover-help edits share a nested
		# two-column layout. Each Apply button sits directly under its dropdowns.
		left, right = self.addTwoColumnLayout(screen, column, "RIUISCALE_Page", True)

		# ===== LEFT: font size =====
		self.addLabel(screen, left, "RIUISCALE_HdrFont", "Interface font:")
		ind = self.indentBlock(screen, left, "RIUISCALE_Font")
		# One HBox per option (label and dropdown in the same row, via addDropdown's
		# labelPanel == controlPanel path) instead of a shared two-column layout: a
		# label row is shorter than a dropdown row, so separate label/control stacks
		# drift apart row by row at large fonts. Per-row boxes keep each label beside
		# its dropdown; the cost is that dropdowns start right after their labels.
		self.addTextDropdown(screen, ind, ind, "RIUISCALE__FontSize")

		# Apply button - see the module header. Routed through the registered
		# handleBugExitButtonInput; it branches on this button's name
		# ("RIUISCALE_ApplyFont...") and calls handleBugApplyFontSize. A left-
		# aligned HBox so the button hugs its label instead of stretching.
		applyRow = "RIUISCALE_ApplyRow"
		screen.attachHBox(ind, applyRow)
		screen.setLayoutFlag(applyRow, "LAYOUT_LEFT")
		self.addButton(screen, applyRow, "RIUISCALE_ApplyFont",
				"handleBugExitButtonInput", "Apply font size",
				"Saves the selected font size and closes the Options screen. Restart Beyond the Sword to see the change take effect.")

		# ===== LEFT: hover help / tooltips =====
		# DLL-read width options (MainInterface__*), applied by
		# SelfMod.cpp::refreshPlotHelp(): the mouseover tooltip max width
		# (setToolTipWidth, px cap on the widget help box), the tile hover-help
		# width (setPlotHelpWidth, char-unit wrap), and the plot-help max-units cap.
		# Both width knobs are baked operands read when each box is built, so they
		# take full effect on reload; max-units applies on options-close. Labels/help
		# come from each option's definition in Assets/Config/BUG Main Interface.xml.
		# addNarrowTextEdit keeps the edits at content width (LAYOUT_SIZE_HMIN).
		screen.attachHSeparator(left, "RIUISCALE_SepTip")
		self.addLabel(screen, left, "RIUISCALE_HdrTip", "Hover help:")
		ind = self.indentBlock(screen, left, "RIUISCALE_Tip")
		a, b = self.addTwoColumnLayout(screen, ind, "RIUISCALE_TipC")
		self.addNarrowTextEdit(screen, a, b, "MainInterface__ToolTipWidth")
		self.addNarrowTextEdit(screen, a, b, "MainInterface__PlotHelpWidth")
		self.addNarrowTextEdit(screen, a, b, "MainInterface__PlotHelpMaxIndividualUnits")
		# Recent-events message box wrap width (setEventMessageWidth, char units; reload).
		self.addNarrowTextEdit(screen, a, b, "MainInterface__EventMessageWidth")

		# ===== RIGHT: icon sizes =====
		# Python-only int lists read in CvMainInterface (pixels 32/48/64). Baked when the
		# interface is built, so they take effect after the game is reloaded, not live.
		self.addLabel(screen, right, "RIUISCALE_HdrIcon", "Icon sizes:")
		ind = self.indentBlock(screen, right, "RIUISCALE_Icon")
		# Per-row boxes, as in the font block (keeps each label level with its dropdown).
		self.addTextDropdown(screen, ind, ind, "RIUISCALE__TechIconSize")
		self.addTextDropdown(screen, ind, ind, "RIUISCALE__PlotIconSize")

		# Apply button, same mechanism as the font one: routed through
		# handleBugExitButtonInput, which branches on the name ("RIUISCALE_ApplyIcons...")
		# and calls handleBugApplyIconSizes (close the screen + reload notice).
		iconRow = "RIUISCALE_ApplyIconsRow"
		screen.attachHBox(ind, iconRow)
		screen.setLayoutFlag(iconRow, "LAYOUT_LEFT")
		self.addButton(screen, iconRow, "RIUISCALE_ApplyIcons",
				"handleBugExitButtonInput", "Apply icon sizes",
				"Saves the selected icon sizes and closes the Options screen. Reload your game to see the change take effect.")

		# ===== RIGHT: city billboards =====
		# DLL-read from the INI at startup (SelfMod.cpp cityBillboardModelPercent), so it takes
		# effect after a restart. Apply button routed like the others: handleBugExitButtonInput
		# branches on "RIUISCALE_ApplyBillboard..." and calls handleBugApplyBillboardSize.
		screen.attachHSeparator(right, "RIUISCALE_SepBillboard")
		self.addLabel(screen, right, "RIUISCALE_HdrBillboard", "City billboards:")
		ind = self.indentBlock(screen, right, "RIUISCALE_Billboard")
		self.addTextDropdown(screen, ind, ind, "RIUISCALE__BillboardSize")
		billboardRow = "RIUISCALE_ApplyBillboardRow"
		screen.attachHBox(ind, billboardRow)
		screen.setLayoutFlag(billboardRow, "LAYOUT_LEFT")
		self.addButton(screen, billboardRow, "RIUISCALE_ApplyBillboard",
				"handleBugExitButtonInput", "Apply billboard size",
				"Saves the selected city billboard size and closes the Options screen. Restart Beyond the Sword to see the change take effect.")
