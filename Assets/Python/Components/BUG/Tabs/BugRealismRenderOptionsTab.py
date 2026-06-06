## BugRealismRenderOptionsTab
##
## Tab for Realism Invictus render-tuning options (mip LOD bias and
## anisotropic filtering). The values are read by the DLL in
## SelfMod.cpp::loadRenderTuning() via getBugOptionINT("RIRENDER__...").
##
## Option encoding (see Realism Render.xml):
##   LodBiasDefault / LodBiasUIFlag : string text fields holding the literal
##       LOD bias (string, not float, so partial input like "-" while typing
##       a negative does not crash the float() setter; DLL atof's it).
##   Anisotropy : int dropdown, stored as the selected index (0..4).
##
## Layout mirrors the stock BUG tabs (e.g. the General tab): two main columns
## defined once at the top via addTwoColumnLayout(..., True) - texture settings
## left, culture-border settings right. Fields within a column share ONE nested
## addTwoColumnLayout so their labels/edits line up (the per-row approach drifts
## because each row hugs its own width). Two columns is the most that fits given
## the long labels - a third (paired) column inside a main column overflows the
## tab width. Field blocks are indented (_indent) so their labels line up with
## the checkbox text. Headers use addLabel with a literal title; getPlainText
## returns that title when the (absent) TXT_KEY_BUG_OPTLABEL_<NAME> key isn't
## found, so no text keys needed.
##
## NOTE: the per-style sub-labels (Pattern / Line position / Colour blend) were
## dropped - interspersing them breaks the shared columns and misaligns edits.
## Which knob applies to which style is in each option's tooltip (help=).

import BugOptionsTab

class BugRealismRenderOptionsTab(BugOptionsTab.BugOptionsTab):
	"Realism Invictus Graphics / render-tuning options tab"

	# Per-block indent so field labels line up with the checkbox text. PLAIN
	# ASCII spaces only; whole-space granularity is the ceiling for a BUG
	# options-tab label. CONFIRMED by testing - both finer tricks fail in the
	# CyGTabCtrl attachLabel path: a Unicode thin space (U+2009) renders as a
	# caret/box artifact, and <font=N> markup renders LITERALLY ("<font=1>")
	# with OR without CF_LABEL_DEFAULTSIZE. (That markup DOES work in other Civ4
	# text - setTableText, hover text, CyGInterfaceScreen labels - just not this
	# label widget.) Pixel-exact alignment with the checkbox isn't achievable.
	INDENT = "     "   # 5 spaces

	def __init__(self, screen):
		BugOptionsTab.BugOptionsTab.__init__(self, "RIRENDER", "Graphics")

	def addNarrowTextEdit(self, screen, labelPanel, controlPanel, name):
		"""Like addTextEdit, but the edit hugs its content (LAYOUT_SIZE_HMIN)
		instead of LAYOUT_SIZE_HPREFERREDEXPANDING, so short numeric values
		don't stretch a full-width box. Label and control go in separate panels
		(the two-column layout)."""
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

	def _indent(self, screen, parent, name):
		"""Returns a VBox indented from the parent's left edge by INDENT (a mix
		of regular + thin spaces), so the labels inside line up with the checkbox
		text (the checkbox sits at the column margin and its box supplies the
		matching offset). Tune the INDENT constant if they don't quite line up."""
		hbox = name + "IndHB"
		screen.attachHBox(parent, hbox)
		screen.setLayoutFlag(hbox, "LAYOUT_SIZE_HPREFERREDEXPANDING")
		sp = name + "IndSp"
		screen.attachLabel(hbox, sp, self.INDENT)
		screen.setControlFlag(sp, "CF_LABEL_DEFAULTSIZE")
		vbox = name + "IndVB"
		screen.attachVBox(hbox, vbox)
		return vbox

	def create(self, screen):
		tab = self.createTab(screen)
		panel = self.createMainPanel(screen)
		column = self.addOneColumnLayout(screen, panel)

		# Two main columns defined once at the top (like the General/ACO tabs):
		# texture settings on the left, culture-border settings on the right,
		# split by the vertical separator. Fields within a column share ONE
		# nested addTwoColumnLayout so their labels/edits line up. Field blocks
		# are indented (_indent) so their labels line up with the checkbox text.
		left, right = self.addTwoColumnLayout(screen, column, "RIRENDER_Page", True)

		# ===== LEFT: texture sharpening, then anisotropy =====
		# Header/button text lives in Assets/XML/Text/Graphics Options.xml
		# (TXT_KEY_BUG_OPTLABEL_<NAME> / TXT_KEY_BUG_OPTBUTTON_<NAME>[_HOVER]),
		# which addLabel/addButton resolve from the control name; the literal
		# passed here is only the fallback if the key is missing.
		self.addLabel(screen, left, "RIRENDER_HdrSharp", "Texture sharpening:")
		ind = self._indent(screen, left, "RIRENDER_Sharp")
		a, b = self.addTwoColumnLayout(screen, ind, "RIRENDER_SharpC")
		self.addNarrowTextEdit(screen, a, b, "RIRENDER__LodBiasDefault")
		self.addNarrowTextEdit(screen, a, b, "RIRENDER__LodBiasUIFlag")

		screen.attachHSeparator(left, "RIRENDER_SepLeft")
		ind = self._indent(screen, left, "RIRENDER_Aniso")
		a, b = self.addTwoColumnLayout(screen, ind, "RIRENDER_AnisoC")
		self.addTextDropdown(screen, a, b, "RIRENDER__Anisotropy")

		# ===== RIGHT: culture borders =====
		# All border fields stack in ONE shared two-column so their labels and
		# edits line up. (A paired left|right grid in here would make this column
		# ~twice as wide and overflow the tab next to the left column.)
		self.addLabel(screen, right, "RIRENDER_HdrBorders", "Culture borders:")
		self.addCheckbox(screen, right, "RIRENDER__BorderEnabled")
		ind = self._indent(screen, right, "RIRENDER_Bord")
		a, b = self.addTwoColumnLayout(screen, ind, "RIRENDER_BordC")
		self.addTextDropdown(screen, a, b, "RIRENDER__BorderStyle")
		self.addNarrowTextEdit(screen, a, b, "RIRENDER__BorderFreq")
		self.addNarrowTextEdit(screen, a, b, "RIRENDER__BorderFraction")
		self.addNarrowTextEdit(screen, a, b, "RIRENDER__BorderThreshold")
		self.addNarrowTextEdit(screen, a, b, "RIRENDER__BorderTransition")
		self.addNarrowTextEdit(screen, a, b, "RIRENDER__BorderBlend")

		# Reset-to-defaults button, placed in the border column under its fields.
		# Routed through handleBugExitButtonInput (an EXISTING, registered callback
		# - a newly-added callback NAME never fires on this CyGTabCtrl), which
		# branches on this button's name ("...ResetBorders...") to run the reset.
		# (The earlier belief that scroll-panel buttons don't click was a red
		# herring - that test used the unregistered callback; with the registered
		# one a button in this column works.)
		# Title + tooltip come from TXT_KEY_BUG_OPTBUTTON_RIRENDER_RESETBORDERS
		# [_HOVER] in Graphics Options.xml; the literals here are only fallbacks.
		self.addSpacer(screen, right, "RIRENDER_ResetSp")
		# Indent via the same _indent helper as the fields above (so the button
		# lines up with them), then a left-aligned HBox inside it so the button
		# hugs its label instead of stretching the full column width.
		ind = self._indent(screen, right, "RIRENDER_Reset")
		resetRow = "RIRENDER_ResetRow"
		screen.attachHBox(ind, resetRow)
		screen.setLayoutFlag(resetRow, "LAYOUT_LEFT")
		self.addButton(screen, resetRow, "RIRENDER_ResetBorders",
				"handleBugExitButtonInput", "Reset settings to defaults",
				"Restores the culture-border options to their default values. Closes the Options screen; reopen to see the reset values.")
