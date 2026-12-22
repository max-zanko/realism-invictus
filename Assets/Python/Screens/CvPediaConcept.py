## Sid Meier's Civilization 4
## Copyright Firaxis Games 2005
from CvPythonExtensions import *
import CvUtil
import CvPediaPage

# globals
gc = CyGlobalContext()
ArtFileMgr = CyArtFileMgr()
localText = CyTranslator()

class CvPediaConcept(CvPediaPage.CvPediaPage):
	"Civilopedia Screen for Concepts"

	def __init__(self, section):
		super(CvPediaConcept, self).__init__(section, CivilopediaPageTypes.CIVILOPEDIA_PAGE_CONCEPT, WidgetTypes.WIDGET_PEDIA_JUMP_TO_CONCEPT, "Concept")
		
		self.eConcept = -1
	
	def getData(self):
		return (self.eConcept, -1)
	
	def setData(self, eConcept, iPageData2):
		if (self.eConcept != eConcept):
			self.clear()
			self.eConcept = eConcept
	
	def getInfo(self):
		return gc.getConceptInfo(self.eConcept)
	
	def calculateLayout(self):
		self.calculateTitleLayout()
		
		self.CIVILOPEDIA_PANEL_X = self.main.PAGE_AREA_X
		self.CIVILOPEDIA_PANEL_Y = self.PAGE_CONTENT_Y
		self.CIVILOPEDIA_PANEL_W = self.main.PAGE_AREA_W
		self.CIVILOPEDIA_PANEL_H = self.main.PAGE_AREA_Y + self.main.PAGE_AREA_H - self.CIVILOPEDIA_PANEL_Y
	
	def draw(self):
		if (not self.isEmpty()):
			return
		
		screen = self.getScreen()
		info = self.getInfo()
		ePlayer = gc.getGame().getActivePlayer()
		
		self.drawTitle(screen, info, ePlayer)
		#self.drawSynopsis(screen, info, ePlayer)
		# MOD - START - RI - Religion Rework
		szIconArt = self.CONCEPT_ICONS.get(info.getType())
		if szIconArt:
			self.drawCivilopediaWithIcon(screen, info, ArtFileMgr.getInterfaceArtInfo(szIconArt).getPath())
		else:
			self.drawCivilopedia(screen, info, "")
		# MOD - END - RI - Religion Rework

	# MOD - START - RI - Religion Rework
	# Concepts with an icon of their own open with it, full size, above the text (ConceptInfo has no Button tag)
	CONCEPT_ICONS = {
		"CONCEPT_RELIGION_ZEAL": "INTERFACE_TECH_RELIGION_ZEAL",
		"CONCEPT_RELIGION_DEVOTION": "INTERFACE_TECH_RELIGION_DEVOTION",
		"CONCEPT_RELIGION_SECULARIZATION": "INTERFACE_TECH_RELIGION_SECULARIZATION",
		"CONCEPT_EPIDEMICS": "INTERFACE_CONCEPT_EPIDEMICS",
		"CONCEPT_SEPARATISM": "INTERFACE_CONCEPT_SEPARATISM",
		"CONCEPT_DIPLOMACY": "INTERFACE_CONCEPT_DIPLOMACY",
		"CONCEPT_TECH_TRANSFER": "INTERFACE_CONCEPT_TECH_TRANSFER",
		"CONCEPT_BARBARIANS": "INTERFACE_CONCEPT_BARBARIANS",
		"CONCEPT_AIDS_DETRIMENTS": "INTERFACE_CONCEPT_AIDS_DETRIMENTS",
		"CONCEPT_GREAT_GENERALS": "INTERFACE_CONCEPT_GREAT_GENERALS",
		"CONCEPT_LOGISTICS": "INTERFACE_CONCEPT_LOGISTICS",
		"CONCEPT_NUKES": "INTERFACE_CONCEPT_NUKES",
		"CONCEPT_PROMOTIONS": "INTERFACE_CONCEPT_PROMOTIONS",
		"CONCEPT_RANGED_SIEGE": "INTERFACE_CONCEPT_RANGED_SIEGE",
		"CONCEPT_TRADITIONS_DOCTRINES": "INTERFACE_CONCEPT_TRADITIONS_DOCTRINES",
		"CONCEPT_CULTURE": "INTERFACE_CONCEPT_CULTURE",
		"CONCEPT_ESPIONAGE": "ESPIONAGE_BUTTON",
		"CONCEPT_DRAFT": "INTERFACE_CONCEPT_DRAFT",
		"CONCEPT_EXPLORATION": "INTERFACE_CONCEPT_EXPLORATION",
		"CONCEPT_GOLDEN_AGE": "INTERFACE_CONCEPT_GOLDEN_AGE",
		"CONCEPT_LEADERS": "INTERFACE_BUTTONS_RANDOM_LEADER",
		"CONCEPT_INQUISITION": "INTERFACE_CONCEPT_INQUISITION",
		"CONCEPT_SLAVERY": "INTERFACE_CONCEPT_SLAVERY",
		"CONCEPT_TECHNOLOGY": "INTERFACE_CONCEPT_TECHNOLOGY",
		"CONCEPT_WEALTH": "INTERFACE_CONCEPT_WEALTH",
	}
	CONCEPT_ICON_SIZE = 64

	def drawCivilopediaWithIcon(self, screen, info, szIconPath):
		screen.addPanel(self.record(self.CIVILOPEDIA_PANEL_ID), "", "", True, True, self.CIVILOPEDIA_PANEL_X, self.CIVILOPEDIA_PANEL_Y, self.CIVILOPEDIA_PANEL_W, self.CIVILOPEDIA_PANEL_H, PanelStyles.PANEL_STYLE_BLUE50)
		screen.attachLabel(self.CIVILOPEDIA_PANEL_ID, "", "  ")
		iIconY = self.CIVILOPEDIA_PANEL_Y + 25
		screen.addDDSGFC(self.record(self.szWidget + "ConceptIcon"), szIconPath, self.CIVILOPEDIA_PANEL_X + (self.CIVILOPEDIA_PANEL_W - self.CONCEPT_ICON_SIZE) / 2, iIconY, self.CONCEPT_ICON_SIZE, self.CONCEPT_ICON_SIZE, WidgetTypes.WIDGET_GENERAL, -1, -1)
		iTextY = iIconY + self.CONCEPT_ICON_SIZE + 5
		screen.addMultilineText(self.record(self.CIVILOPEDIA_TEXT_ID), info.getCivilopedia(), self.CIVILOPEDIA_PANEL_X + 15, iTextY, self.CIVILOPEDIA_PANEL_W - (15 * 2), self.CIVILOPEDIA_PANEL_Y + self.CIVILOPEDIA_PANEL_H - 15 - iTextY, WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)
	# MOD - END - RI - Religion Rework
	