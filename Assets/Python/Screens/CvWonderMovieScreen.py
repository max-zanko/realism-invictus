## Sid Meier's Civilization 4
## Copyright Firaxis Games 2005
from CvPythonExtensions import *
import PyHelpers
import CvUtil
import ScreenInput
import CvScreenEnums
import RIUIScale

PyPlayer = PyHelpers.PyPlayer
PyInfo = PyHelpers.PyInfo

# globals
gc = CyGlobalContext()
ArtFileMgr = CyArtFileMgr()
localText = CyTranslator()

MOVIE_SCREEN_WONDER = 0
MOVIE_SCREEN_RELIGION = 1
MOVIE_SCREEN_PROJECT = 2

# MOD - START - RI - Clickable Static Wonder Images
WONDER_CLICK_AREA_ART = "Art/Interface/Buttons/RI_Transparent.dds"
# MOD - END - RI - Clickable Static Wonder Images

class CvWonderMovieScreen:
	"Wonder Movie Screen"

	def __init__(self):
		self.fDelay = -1.0
		self.fTime = 0.0
		self.bDone = false
		self.bEffectsShown = false
		self.bStaticImage = false

	def interfaceScreen (self, iMovieItem, iCityId, iMovieType):
		# iMovieItem is either the WonderID, the ReligionID, or the ProjectID, depending on iMovieType
		
		if CyUserProfile().getGraphicOption(GraphicOptionTypes.GRAPHICOPTION_NO_MOVIES):
			return
		
		self.Z_CONTROLS = -2.2

		self.X_SCREEN = 0
		self.Y_SCREEN = 0
		self.W_SCREEN = 1024
		self.H_SCREEN = 768

		self.X_WINDOW = 250
		self.Y_WINDOW = 40
		self.W_WINDOW = 760
		self.H_WINDOW = 540 + RIUIScale.scaleUp(50)
		self.Y_TITLE = self.Y_WINDOW + 50 - RIUIScale.scaleUp(30)
		self.iWonderId = iMovieItem
		
		self.X_EXIT = self.X_WINDOW + self.W_WINDOW/2 - 50 
		self.Y_EXIT = self.Y_WINDOW + self.H_WINDOW - 36 - RIUIScale.scaleUp(14)
		self.W_EXIT = 120
		self.H_EXIT = RIUIScale.scaleUp(30)
		
		self.X_MOVIE = 20
		self.Y_MOVIE = 50
		self.W_MOVIE = 720
		self.H_MOVIE = 480
		
		self.iMovieType = iMovieType
		self.fTime = 0.0
		self.fDelay = 1.5
		self.bDone = false
		
		# not all projects have movies
		self.szMovieFile = None
		if self.iMovieType == MOVIE_SCREEN_PROJECT:
			szArtDef = gc.getProjectInfo(iMovieItem).getMovieArtDef()
			if (len(szArtDef) > 0):
				self.szMovieFile = CyArtFileMgr().getMovieArtInfo(szArtDef).getPath()
		elif self.iMovieType == MOVIE_SCREEN_WONDER:
			self.szMovieFile = gc.getBuildingInfo(iMovieItem).getMovie()
		elif self.iMovieType == MOVIE_SCREEN_RELIGION:
			self.szMovieFile = gc.getReligionInfo(iMovieItem).getMovieFile()
		if (self.szMovieFile == None or len(self.szMovieFile) == 0):
			return

		# MOD - START - Static Wonder Images
		if not gc.findAssetFile(self.szMovieFile):
		  if self.szMovieFile.endswith(".bik"):
		  	self.szMovieFile = self.szMovieFile.replace(".bik", ".dds")
		# MOD - END - Static Wonder Images
		# MOD - START - RI - Clickable Static Wonder Images
		self.bStaticImage = self.szMovieFile.lower().endswith(".dds")
		self.bEffectsShown = false
		# MOD - END - RI - Clickable Static Wonder Images

		player = PyPlayer(CyGame().getActivePlayer())
		
		# move the camera and mark the interface camera as dirty so that it gets reset - JW
		if self.iMovieType == MOVIE_SCREEN_WONDER:
			CyInterface().lookAtCityBuilding(iCityId, iMovieItem)
		else:
			CyInterface().lookAtCityBuilding(iCityId, -1)
		CyInterface().setDirty(InterfaceDirtyBits.SelectionCamera_DIRTY_BIT, True)
		
		screen = CyGInterfaceScreen( "WonderMovieScreen" + str(iMovieItem), CvScreenEnums.WONDER_MOVIE_SCREEN )
		screen.addPanel("WonderMoviePanel", "", "", true, true,
			self.X_WINDOW, self.Y_WINDOW, self.W_WINDOW, self.H_WINDOW, PanelStyles.PANEL_STYLE_MAIN)
		
		screen.showWindowBackground( True )
		screen.setDimensions(screen.centerX(self.X_SCREEN), screen.centerY(self.Y_SCREEN), self.W_SCREEN, self.H_SCREEN)
		screen.setRenderInterfaceOnly(False)
		screen.showScreen(PopupStates.POPUPSTATE_IMMEDIATE, False)
		screen.enableWorldSounds( false )
		                		
		# Header...
		szHeaderId = "WonderTitleHeader" + str(iMovieItem)
		if self.iMovieType == MOVIE_SCREEN_RELIGION:
			szHeader = localText.getText("TXT_KEY_MISC_REL_FOUNDED_MOVIE", (gc.getReligionInfo(iMovieItem).getTextKey(), ))
		elif self.iMovieType == MOVIE_SCREEN_WONDER:
			szHeader = gc.getBuildingInfo(iMovieItem).getDescription()
		elif self.iMovieType == MOVIE_SCREEN_PROJECT:
			szHeader = gc.getProjectInfo(iMovieItem).getDescription()

		screen.setLabel(szHeaderId, "Background", u"<font=4b>" + szHeader + "</font>", CvUtil.FONT_CENTER_JUSTIFY,
				self.X_WINDOW + self.W_WINDOW / 2, self.Y_TITLE, self.Z_CONTROLS, FontTypes.TITLE_FONT, WidgetTypes.WIDGET_GENERAL, -1, -1)
				
		screen.hide("Background")

		screen.playMovie("", 0, 0, 0, 0, 0) # dummy call to hide screen if no movies are supposed to be shown

	def playMovie(self):
			
		screen = CyGInterfaceScreen( "WonderMovieScreen" + str(self.iWonderId), CvScreenEnums.WONDER_MOVIE_SCREEN )
		screen.setRenderInterfaceOnly(True)
		screen.show("Background")

		# Play the movie
		if self.iMovieType == MOVIE_SCREEN_RELIGION:
			screen.addReligionMovieWidgetGFC( "ReligionMovie", self.szMovieFile, self.X_WINDOW + self.X_MOVIE, self.Y_WINDOW + self.Y_MOVIE, self.W_MOVIE, self.H_MOVIE, WidgetTypes.WIDGET_GENERAL, -1, -1)
			CyInterface().playGeneralSound(gc.getReligionInfo(self.iWonderId).getMovieSound())
		# MOD - START - RI - Clickable Static Wonder Images
		elif self.bStaticImage:
			screen.addDDSGFC("WonderStaticImage", self.szMovieFile, self.X_WINDOW + self.X_MOVIE, self.Y_WINDOW + self.Y_MOVIE, self.W_MOVIE, self.H_MOVIE, WidgetTypes.WIDGET_GENERAL, -1, -1)
			self.addClickArea(screen)
		# MOD - END - RI - Clickable Static Wonder Images
		else:
			screen.playMovie(self.szMovieFile, self.X_WINDOW + self.X_MOVIE, self.Y_WINDOW + self.Y_MOVIE, self.W_MOVIE, self.H_MOVIE, -2.3 )
			
		screen.setButtonGFC("WonderExit" + str(self.iWonderId), localText.getText("TXT_KEY_MAIN_MENU_OK", ()), "", self.X_EXIT, self.Y_EXIT, self.W_EXIT, self.H_EXIT, WidgetTypes.WIDGET_CLOSE_SCREEN, -1, -1, ButtonStyles.BUTTON_STYLE_STANDARD )

	# Will handle the input for this screen...
	def handleInput (self, inputClass):
		if (inputClass.getNotifyCode() == NotifyCode.NOTIFY_MOVIE_DONE):
			self.showEffects()
		# MOD - START - RI - Clickable Static Wonder Images
		elif (inputClass.getNotifyCode() == NotifyCode.NOTIFY_CLICKED and inputClass.getFunctionName() == "WonderClickArea"):
			self.toggleEffects()
		# MOD - END - RI - Clickable Static Wonder Images

		return 0

	# MOD - START - RI - Clickable Static Wonder Images
	# Invisible button over the image/movie: its press animation can't be seen, unlike an image button showing the picture itself
	def addClickArea(self, screen):
		screen.setImageButton("WonderClickArea", WONDER_CLICK_AREA_ART, self.X_WINDOW + self.X_MOVIE, self.Y_WINDOW + self.Y_MOVIE, self.W_MOVIE, self.H_MOVIE, WidgetTypes.WIDGET_GENERAL, -1, -1)

	def toggleEffects(self):
		if (not self.bDone):
			self.showEffects()
			return
		screen = CyGInterfaceScreen( "WonderMovieScreen" + str(self.iWonderId), CvScreenEnums.WONDER_MOVIE_SCREEN )
		self.bEffectsShown = not self.bEffectsShown
		if self.bEffectsShown:
			screen.show("MonkeyPanel")
			screen.show("MonkeyText")
		else:
			screen.hide("MonkeyPanel")
			screen.hide("MonkeyText")
	# MOD - END - RI - Clickable Static Wonder Images

	def showEffects(self):
		if (not self.bDone):
			screen = CyGInterfaceScreen( "WonderMovieScreen" + str(self.iWonderId), CvScreenEnums.WONDER_MOVIE_SCREEN )
			if self.iMovieType == MOVIE_SCREEN_WONDER:
				szHelp = CyGameTextMgr().getBuildingHelp(self.iWonderId, False, False, False, None)
				# MOD - START - RI - Wonder Movie Built-Out Line
				# The movie announces the build, so the tech-tree "already built" warning is redundant here
				szHelp = szHelp.replace(u"\n" + localText.getText("TXT_KEY_BUILDING_WONDER_ALREADY_BUILT", ()), u"")
				# MOD - END - RI - Wonder Movie Built-Out Line
			elif self.iMovieType == MOVIE_SCREEN_PROJECT:
				szHelp = CyGameTextMgr().getProjectHelp(self.iWonderId, False, None)
				# MOD - START - RI - Wonder Movie Built-Out Line
				szHelp = szHelp.replace(u"\n" + localText.getText("TXT_KEY_PROJECT_ALREADY_BUILT", ()), u"")
				# MOD - END - RI - Wonder Movie Built-Out Line
			else:
				szHelp = ""

			if len(szHelp) > 0:
				# MOD - START - RI - Clickable Static Wonder Images
				# Movies get their click area only once finished, so a click while playing still ends the movie
				if not self.bStaticImage:
					self.addClickArea(screen)
				# Effects overlay inset from the image edges, hand-tuned per font size: Small / Normal / Large / Extra Large
				iMarginX = RIUIScale.tuned(80, 80, 48, 15)
				iMarginY = RIUIScale.tuned(90, 90, 52, 15)
				screen.addPanel("MonkeyPanel", "", "", true, true, self.X_WINDOW + self.X_MOVIE + iMarginX, self.Y_WINDOW + self.Y_MOVIE + iMarginY, self.W_MOVIE - 2 * iMarginX, self.H_MOVIE - 2 * iMarginY, PanelStyles.PANEL_STYLE_MAIN_BLACK50)
				screen.addMultilineText("MonkeyText", szHelp, self.X_WINDOW + self.X_MOVIE + iMarginX + 10, self.Y_WINDOW + self.Y_MOVIE + iMarginY + 10, self.W_MOVIE - 2 * iMarginX - 20, self.H_MOVIE - 2 * iMarginY - 20, WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)
				self.bEffectsShown = true
				# MOD - END - RI - Clickable Static Wonder Images
			self.bDone = true

	def update(self, fDelta):
	
		if self.fDelay > 0:
			self.fTime += fDelta
			if self.fTime > self.fDelay:
				self.playMovie()
				self.fDelay = -1
		return
