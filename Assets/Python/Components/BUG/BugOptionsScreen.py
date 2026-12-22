## BugOptionsScreen
##
## Displays the BUG Options Screen and its tabs.
##
## For input handlers see CvOptionsScreenCallbackInterface in Python/EntryPoints.
##
## Notes
##   - Must be initialized when the module loads
##
## Copyright (c) 2007 The BUG Mod.
##
## Author: EmperorFool

from CvPythonExtensions import *
import CvEventInterface
import BugConfig
import BugCore
import BugErrorOptionsTab
import BugHelp
import BugOptions
import BugUtil
import CvModName
import RIUIScale


## Globals

g_optionsScreen = None

CoreOpt = BugCore.game.Core
MainOpt = BugCore.game.MainInterface


## Using and Showing

def getOptionsScreen():
	return g_optionsScreen

def showOptionsScreen(argsList=None):
	if not CoreOpt.isOptionsScreenOpened():
		# the first time the Options screen is opened, disable the shortcut reminder
		CoreOpt.setOptionsScreenOpened(True)
		MainOpt.setShowOptionsKeyReminder(False)
	getOptionsScreen().interfaceScreen()


## Event Handlers

def clearAllTranslations(argsList=None):
	g_optionsScreen.clearAllTranslations()


## Control Callback Handlers

def handleBugExitButtonInput(argsList):
	"Exits the screen after saving the options to disk"
	# RI: the border "reset to defaults" button is routed here on purpose. The
	# BtS button bridge only fires callback NAMES that existed when the options
	# screen registered its handlers, so a newly-added handler name never fires.
	# Piggyback on this shipped handler instead and branch on the clicked
	# button's name (the callback passes it as argsList[0], e.g.
	# 'RIRENDER_ResetBorders_Button').
	if argsList and str(argsList[0]).startswith("RIRENDER_ResetBorders"):
		handleBugResetBorderDefaults(argsList)
		return 1
	# RI: the "UI scaling" tab's Apply button is routed here too (same reason as
	# the border reset above), branching on its name to write the font theme file.
	if argsList and str(argsList[0]).startswith("RIUISCALE_ApplyFont"):
		handleBugApplyFontSize(argsList)
		return 1
	# RI: likewise the "Apply icon sizes" button on the same tab.
	if argsList and str(argsList[0]).startswith("RIUISCALE_ApplyIcons"):
		handleBugApplyIconSizes(argsList)
		return 1
	# RI: likewise the "Apply billboard size" button on the same tab.
	if argsList and str(argsList[0]).startswith("RIUISCALE_ApplyBillboard"):
		handleBugApplyBillboardSize(argsList)
		return 1
	# RI: likewise the Graphics tab's "Apply colour mode" button.
	if argsList and str(argsList[0]).startswith("RIRENDER_ApplyColour"):
		handleBugApplyColourVision(argsList)
		return 1
	# RI: likewise the System tab's "Open bug report folder" button.
	if argsList and str(argsList[0]).startswith("RIBUGREPORT_Open"):
		import RIBugReport
		RIBugReport.writeAndOpenFolder()
		return 1
	getOptionsScreen().close()
	return 1
		
def handleBugHelpButtonInput(argsList):
	"Opens the BUG help file"
	#szName = argsList[0]
	BugHelp.launch()
	return 1

def handleBugCheckboxClicked(argsList):
	value, name = argsList
	getOptionsScreen().setOptionValue(name, value)
	return 1

def handleBugTextEditChange(argsList):
	value, name = argsList
	getOptionsScreen().setOptionValue(name, value)
	return 1

def handleBugDropdownChange(argsList):
	iIndex, name = argsList
	getOptionsScreen().setOptionIndex(name, iIndex)
	return 1

def handleBugIntDropdownChange(argsList):
	iIndex, name = argsList
	getOptionsScreen().setOptionIndex(name, iIndex)
	return 1

def handleBugFloatDropdownChange(argsList):
	iIndex, name = argsList
	getOptionsScreen().setOptionIndex(name, iIndex)
	return 1

def handleBugColorDropdownChange(argsList):
	iIndex, name = argsList
	getOptionsScreen().setOptionIndex(name, iIndex)
	return 1

def handleBugSliderChanged(argsList):
	value, name = argsList
	getOptionsScreen().setOptionValue(name, value)
	return 1

## RI: reset the Realism Invictus border options to their XML defaults.
## Resets the option values, then closes and re-opens the Options screen so the
## controls redraw with the defaults (BUG has no working in-place refresh - the
## reopen flag/createTabs i%2 path is dead code). The Graphics-tab close hook
## (setUIFlagMode) then re-applies the render tuning, so the map updates too.
RIRENDER_BORDER_OPTION_IDS = (
	"RIRENDER__BorderEnabled",
	"RIRENDER__BorderStyle",
	"RIRENDER__BorderFreq",
	"RIRENDER__BorderFraction",
	"RIRENDER__BorderThreshold",
	"RIRENDER__BorderTransition",
	"RIRENDER__BorderBlend",
)

def handleBugResetBorderDefaults(argsList):
	# Reset the RI border options to their XML defaults, then close the screen:
	# close() writes the INI and fires the Graphics close hook (setUIFlagMode ->
	# the DLL re-reads), so the map updates and the controls show the defaults on
	# the next open. (BUG has no reliable in-place refresh.)
	import BugOptions
	opts = BugOptions.getOptions()
	for sId in RIRENDER_BORDER_OPTION_IDS:
		try:
			opts.getOption(sId).resetValue()
		except Exception, e:
			pass
	try:
		getOptionsScreen().close()
	except Exception, e:
		pass
	return 1

## RI: apply the interface font size chosen on the "UI scaling" tab. Font point
## sizes are baked into the Scaleform theme when it loads at startup, so this
## cannot change live: instead we copy the chosen preset .thm over the file the
## engine actually reads (Civ4Theme_Common_Active.thm) and ask the player to
## restart. The preset source files themselves are never modified. The preset
## file of each size comes from the size registry in RIUIScale.py (_SIZES), whose
## row order matches the RIUISCALE__FontSize list in Assets/Config/UI Scaling.xml.
RIUISCALE_THEME_SUBDIR = ("Resource", "Themes", CvModName.modName)
RIUISCALE_ACTIVE_THEME = "Civ4Theme_Common_Active.thm"

def handleBugApplyFontSize(argsList):
	# Reached from handleBugExitButtonInput when the "Apply font size" button is
	# clicked. Reads the chosen index, copies that preset theme over the active
	# theme file, closes the Options screen, then shows a restart-required (or
	# write-failed) message. Everything is guarded so it can never break the close.
	import os
	import shutil
	import BugPath
	bOK = False
	try:
		iIndex = BugOptions.getOptions().getOption("RIUISCALE__FontSize").getIndex()
	except Exception, e:
		BugUtil.trace("UI scaling: cannot read RIUISCALE__FontSize (%s)", e)
		iIndex = RIUIScale.getNormalIndex()
	if iIndex < 0 or iIndex >= RIUIScale.getSizeCount():
		iIndex = RIUIScale.getNormalIndex()
	modDir = BugPath.getModDir()
	if modDir:
		themeDir = os.path.join(modDir, RIUISCALE_THEME_SUBDIR[0],
				RIUISCALE_THEME_SUBDIR[1], RIUISCALE_THEME_SUBDIR[2])
		src = os.path.join(themeDir, RIUIScale.themePreset(iIndex))
		dst = os.path.join(themeDir, RIUISCALE_ACTIVE_THEME)
		try:
			shutil.copyfile(src, dst)
			bOK = True
		except Exception, e:
			BugUtil.trace("UI scaling: failed to write '%s' (%s)", dst, e)
		# MOD - RI - UI scaling: city automation button backgrounds. Civ4Theme_HUD.thm always reads
		# city_btnNN.tga; swap that file's content per font (like the Common_Active theme swap) so
		# the sizes flagged for it in the RIUIScale size registry (Extra Large) use the wider city_btnNN_wide.tga backgrounds and every other size uses the
		# pristine regular kept aside as city_btnNN_normal.tga. CvMainInterface spaces the buttons
		# out to match at XL. Guarded so it can never break the Options-screen close.
		try:
			hudDir = os.path.join(modDir, "Resource", "Civ4", "HUD")
			if RIUIScale.hasWideCityButtons(iIndex):
				szBtnSuffix = "_wide"
			else:
				szBtnSuffix = "_normal"
			for iBtn in range(1, 12):
				szBase = os.path.join(hudDir, "city_btn%02d" % iBtn)
				szBtnSrc = szBase + szBtnSuffix + ".tga"
				if os.path.exists(szBtnSrc):
					shutil.copyfile(szBtnSrc, szBase + ".tga")
			# The foreground icon atlas (city_icons.tga, referenced only by these CityC/CityB button
			# styles) is drawn to the control size too, so swap it to a matching _wide atlas at XL so the
			# icons render at the wider aspect instead of stretched.
			szIconBase = os.path.join(hudDir, "city_icons")
			szIconSrc = szIconBase + szBtnSuffix + ".tga"
			if os.path.exists(szIconSrc):
				shutil.copyfile(szIconSrc, szIconBase + ".tga")
		except Exception, e:
			BugUtil.trace("UI scaling: city button skin swap failed (%s)", e)
	else:
		BugUtil.trace("UI scaling: BugPath.getModDir() returned None")
	# Close the screen first so the message is not hidden behind the modal.
	try:
		getOptionsScreen().close()
	except Exception, e:
		pass
	if bOK:
		szMsg = BugUtil.getPlainText("TXT_KEY_BUG_RIUISCALE_FONT_APPLIED",
				"The interface font size will change the next time you restart Beyond the Sword.")
		# Large / Extra Large at a small resolution may not fit some screens; caution the player.
		# getScreenWidth() is not exposed to Python, so read the render resolution
		# from the main interface screen handle (as CvMainInterface does).
		if RIUIScale.bodyPt(iIndex) > RIUIScale.bodyPt(RIUIScale.getNormalIndex()):
			iScreenW = 0
			try:
				import CvScreenEnums
				iScreenW = CyGInterfaceScreen("MainInterface", CvScreenEnums.MAIN_INTERFACE).getXResolution()
			except Exception, e:
				iScreenW = 0
			if iScreenW > 0 and iScreenW < 1280:
				szMsg = szMsg + "  " + BugUtil.getPlainText("TXT_KEY_BUG_RIUISCALE_FONT_LOWRES",
						"Note: at your current screen resolution the Large font may not fit every screen well - a higher resolution is recommended for the Large size.")
	else:
		szMsg = BugUtil.getPlainText("TXT_KEY_BUG_RIUISCALE_FONT_FAILED",
				"Could not update the font files. Your mod folder may be read-only (for example if the game is installed under Program Files).")
	try:
		CyInterface().addImmediateMessage(szMsg, "")
	except Exception, e:
		pass
	return 1

## RI: "Apply icon sizes" on the "UI scaling" tab. The icon-size dropdowns already
## hold the chosen values; the sizes are baked when the interface is built, so they
## take effect after a reload. Same UX as the font button: close the screen (which
## writes the INI), then tell the player.
def handleBugApplyIconSizes(argsList):
	try:
		getOptionsScreen().close()
	except Exception, e:
		pass
	szMsg = BugUtil.getPlainText("TXT_KEY_BUG_RIUISCALE_ICONS_APPLIED",
			"The new icon sizes will take effect the next time you load a game.")
	try:
		CyInterface().addImmediateMessage(szMsg, "")
	except Exception, e:
		pass
	return 1

def handleBugApplyBillboardSize(argsList):
	# RI: "Apply billboard size" on the UI Scaling tab (routed from handleBugExitButtonInput).
	# Closing the screen writes the option to UI Scaling Config.ini, which the DLL reads at
	# startup (SelfMod.cpp cityBillboardModelPercent), so the change needs a restart.
	try:
		getOptionsScreen().close()
	except Exception, e:
		pass
	szMsg = BugUtil.getPlainText("TXT_KEY_BUG_RIUISCALE_BILLBOARD_APPLIED",
			"The new city billboard size will take effect the next time you restart Beyond the Sword.")
	try:
		CyInterface().addImmediateMessage(szMsg, "")
	except Exception, e:
		pass
	return 1

def handleBugApplyColourVision(argsList):
	# RI: "Apply colour mode" on the Graphics tab (routed from handleBugExitButtonInput).
	# Closing the screen writes the option to Realism Render Config.ini; the DLL reads it when the
	# colour XML loads at startup (SelfMod.cpp readColourVisionMode), so the change needs a restart.
	try:
		getOptionsScreen().close()
	except Exception, e:
		pass
	szMsg = BugUtil.getPlainText("TXT_KEY_BUG_RIRENDER_COLOUR_APPLIED",
			"The new colour vision mode will take effect the next time you restart Beyond the Sword.")
	try:
		CyInterface().addImmediateMessage(szMsg, "")
	except Exception, e:
		pass
	return 1

def handleLanguagesDropdownBoxInput(argsList):
	value, name = argsList
	CvEventInterface.getEventManager().fireEvent("LanguageChanged", value)
	return 1

def handleResolutionDropdownInput(argsList):
	value, name = argsList
	CvEventInterface.getEventManager().fireEvent("ResolutionChanged", value)
	return 1


## Class

class BugOptionsScreen:
	"BUG Mod Options Screen"
	
	def __init__(self):
		self.iScreenHeight = 50
		self.options = BugOptions.getOptions()
		self.tabs = []
		self.reopen = False

	def addTab(self, tab):
		self.tabs.append(tab)
		tab.setOptions(self.options)

	def getTabControl(self):
		return self.pTabControl

	def refreshScreen(self):
		return 1		

	def interfaceScreen(self):
		"Initial creation of the screen"
		title = BugUtil.getPlainText("TXT_KEY_BUG_OPT_TITLE", "BUG Mod Options")
		self.pTabControl = CyGTabCtrl(title, False, False)
		self.pTabControl.setModal(1)
		self.pTabControl.setSize(RIUIScale.scaleUp(950), RIUIScale.scaleUp(715))   # MOD - RI - UI scaling: grow the options window with the font (increase-only) so larger fonts don't force scrollbars; stock 950x715 at Normal/Small
		self.pTabControl.setControlsExpanding(False)
		self.pTabControl.setColumnLength(self.iScreenHeight)
		
		if self.options.isLoaded():
			self.createTabs()
		else:
			BugErrorOptionsTab.BugErrorOptionsTab(self).create(self.pTabControl)

	def createTabs(self):
		for i, tab in enumerate(self.tabs):
			if not self.reopen or i % 2:
				tab.create(self.pTabControl)

	def clearAllTranslations(self):
		"Clear the translations of all tabs in response to the user choosing a language"
		for tab in self.tabs:
			tab.clearTranslation()
	
	def close(self):
		# TODO: check for error
		self.options.write()
		# RI: re-apply runtime render tuning (LOD bias / anisotropy from the
		# Graphics tab) when the options screen closes. The DLL caches these
		# and re-reads them in setUIFlagMode; without this nudge a change only
		# takes effect after some other screen (e.g. Civilopedia) triggers the
		# re-read. Guarded so it can never break the options screen close.
		try:
			CyGlobalContext().getGame().setUIFlagMode(False)
		except:
			pass
		self.pTabControl.destroy()
		self.pTabControl = None
		if self.reopen:
			self.reopen = False
			self.interfaceScreen()
	
	def setOptionValue(self, name, value):
		option = self.options.getOption(name)
		if (option is not None):
			option.setValue(value)
	
	def setOptionIndex(self, name, index):
		option = self.options.getOption(name)
		if (option is not None):
			option.setIndex(index)


## Configuration

class ScreenConfig:
	
	def __init__(self, id):
		self.id = id
		self.tabs = []
	
	def addTab(self, tab):
		self.tabs.append(tab)

class ScreenHandler(BugConfig.Handler):
	
	TAG = "screen"
	
	def __init__(self):
		BugConfig.Handler.__init__(self, ScreenHandler.TAG, "id", TabHandler.TAG)
		self.addAttribute("id", True)
	
	def handle(self, element, id):
		screen = ScreenConfig(id)
		element.setState("options-screen", screen)
		BugCore.game._addScreen(screen)

class TabHandler(BugConfig.Handler):
	
	TAG = "tab"
	
	def __init__(self):
		BugConfig.Handler.__init__(self, TabHandler.TAG, "id screen module class")
		self.addAttribute("screen")
		self.addAttribute("module", True, True)
		self.addAttribute("class", True, False, None, "module")
		self.addAttribute("id", True, False, None, "module")
	
	def handle(self, element, screenId, module, clazz, id):
		if screenId:
			screen = BugCore.game._getScreen(screenId)
		else:
			screen = element.getState("options-screen")
		if not screen:
			raise BugUtil.ConfigError("Element <%s> %s must be in <screen> or have screen attribute", id, element.tag)
		screen.addTab(id)
		tab = BugUtil.callFunction(module, clazz, g_optionsScreen)
		g_optionsScreen.addTab(tab)


## Initialization

def init():
	global g_optionsScreen
	g_optionsScreen = BugOptionsScreen()

init()
