## Sid Meier's Civilization 4
## Copyright Firaxis Games 2005
from CvPythonExtensions import *
import CvUtil
import CvPediaPage
import RIUIScale
import ReligionUtil # MOD - RI - Scenario-Only Religions
#import ScreenInput

# globals
gc = CyGlobalContext()
ArtFileMgr = CyArtFileMgr()
localText = CyTranslator()

class CvPediaLeader(CvPediaPage.CvPediaPage):
	"Civilopedia Screen for Leaders"

	def __init__(self, section):
		super(CvPediaLeader, self).__init__(section, CivilopediaPageTypes.CIVILOPEDIA_PAGE_LEADER, WidgetTypes.WIDGET_PEDIA_JUMP_TO_LEADER, "Leader")
		
		self.eLeader = -1
		
		self.LEADER_PANEL_ID = self.szWidget + "LeaderPanel"
		self.LEADER_GRAPHIC_ID = self.szWidget + "LeaderGraphic"
		self.TRAITS_PANEL_ID = self.szWidget + "TraitsPanel"
		self.TRAITS_TEXT_ID = self.szWidget + "TraitsText"
		self.CIVILIZATION_PANEL_ID = self.szWidget + "CivilizationPanel"
		#self.CIVILIZATION_ICON_ID = self.szWidget + "CivilizationIcon"
		self.FAVORITE_CIVIC_PANEL_ID = self.szWidget + "FavoriteCivicPanel"
		#self.FAVORITE_CIVIC_TEXT_ID = self.szWidget + "FavoriteCivicText"
		self.FAVORITE_RELIGION_PANEL_ID = self.szWidget + "FavoriteReligionPanel"
		self.AI_PANEL_ID = self.szWidget + "AIPanel"
		self.AI_TEXT_ID = self.szWidget + "AIText"
	
	def getData(self):
		return (self.eLeader, -1)
	
	def setData(self, eLeader, iPageData2):
		if (self.eLeader != eLeader):
			self.clear()
			self.eLeader = eLeader
	
	def getInfo(self):
		return gc.getLeaderHeadInfo(self.eLeader)
	
	def calculateLayout(self):
		self.calculateTitleLayout()
		self.calculateThreeColumnLayout(RIUIScale.scaleUp(287), 0, 40, 50, 140, 50)
		
		iLeaderGraphicPadding = 16
		
		self.LEADERHEAD_PANEL_X = self.COLUMN1_X
		self.LEADERHEAD_PANEL_Y = self.PAGE_CONTENT_Y
		self.LEADERHEAD_PANEL_W = self.COLUMN1_W
		self.LEADERHEAD_PANEL_H = RIUIScale.scaleUp(360)
		
		self.LEADERHEAD_W = self.LEADERHEAD_PANEL_W - iLeaderGraphicPadding * 2
		self.LEADERHEAD_H = self.LEADERHEAD_PANEL_H - (iLeaderGraphicPadding * 2 + 4) # Fudge factor
		self.LEADERHEAD_X = self.LEADERHEAD_PANEL_X + (self.LEADERHEAD_PANEL_W - self.LEADERHEAD_W) / 2
		self.LEADERHEAD_Y = self.LEADERHEAD_PANEL_Y + (self.LEADERHEAD_PANEL_H - self.LEADERHEAD_H) / 2 + 2
		
		self.CIVILIZATION_PANEL_X = self.COLUMN2_X
		self.CIVILIZATION_PANEL_Y = self.PAGE_CONTENT_Y
		self.CIVILIZATION_PANEL_W = self.COLUMN2_W
		self.CIVILIZATION_PANEL_H = int((self.LEADERHEAD_PANEL_H - self.main.COMMON_MARGIN_H * 2) / 3)
		
		self.FAVORITE_CIVIC_PANEL_X = self.COLUMN2_X
		self.FAVORITE_CIVIC_PANEL_Y = self.CIVILIZATION_PANEL_Y + self.CIVILIZATION_PANEL_H + self.main.COMMON_MARGIN_H
		self.FAVORITE_CIVIC_PANEL_W = self.COLUMN2_W
		self.FAVORITE_CIVIC_PANEL_H = self.CIVILIZATION_PANEL_H
		
		self.FAVORITE_RELIGION_PANEL_X = self.COLUMN2_X
		self.FAVORITE_RELIGION_PANEL_Y = self.FAVORITE_CIVIC_PANEL_Y + self.FAVORITE_CIVIC_PANEL_H + self.main.COMMON_MARGIN_H
		self.FAVORITE_RELIGION_PANEL_W = self.COLUMN2_W
		self.FAVORITE_RELIGION_PANEL_H = self.CIVILIZATION_PANEL_H
		
		self.TRAITS_PANEL_X = self.COLUMN3_X
		self.TRAITS_PANEL_Y = self.PAGE_CONTENT_Y
		self.TRAITS_PANEL_W = self.COLUMN3_W
		self.TRAITS_PANEL_H = self.FAVORITE_RELIGION_PANEL_Y + self.FAVORITE_RELIGION_PANEL_H - self.TRAITS_PANEL_Y
		
		self.CIVILOPEDIA_PANEL_X = self.COLUMN1_X
		self.CIVILOPEDIA_PANEL_Y = self.LEADERHEAD_PANEL_Y + self.LEADERHEAD_PANEL_H + self.main.COMMON_MARGIN_H
		self.CIVILOPEDIA_PANEL_W = self.COLUMN1_W + self.main.COMMON_MARGIN_W + self.COLUMN2_W
		self.CIVILOPEDIA_PANEL_H = self.main.PAGE_AREA_Y + self.main.PAGE_AREA_H - self.CIVILOPEDIA_PANEL_Y
		
		self.AI_PANEL_X = self.COLUMN3_X
		self.AI_PANEL_Y = self.LEADERHEAD_PANEL_Y + self.LEADERHEAD_PANEL_H + self.main.COMMON_MARGIN_H
		self.AI_PANEL_W = self.COLUMN3_W
		self.AI_PANEL_H = self.main.PAGE_AREA_Y + self.main.PAGE_AREA_H - self.CIVILOPEDIA_PANEL_Y

	def draw(self):
		if (not self.isEmpty()):
			return
		
		screen = self.getScreen()
		info = self.getInfo()
		ePlayer = gc.getGame().getActivePlayer()
		
		self.drawTitle(screen, info, ePlayer)
		self.drawLeader(screen)
		self.drawTraits(screen)
		self.drawCivilization(screen)
		self.drawFavoriteCivic(screen, info)
		self.drawFavoriteReligion(screen, info)
		self.drawAI(screen, info)
		self.drawCivilopedia(screen, info, "TXT_KEY_PEDIA_BACKGROUND")
	
	def drawLeader(self, screen):
		screen.addPanel(self.record(self.LEADER_PANEL_ID), "", "", True, True, self.LEADERHEAD_PANEL_X, self.LEADERHEAD_PANEL_Y, self.LEADERHEAD_PANEL_W, self.LEADERHEAD_PANEL_H, PanelStyles.PANEL_STYLE_BLUE50)
		screen.addLeaderheadGFC(self.record(self.LEADER_GRAPHIC_ID), self.eLeader, AttitudeTypes.ATTITUDE_PLEASED, self.LEADERHEAD_X, self.LEADERHEAD_Y, self.LEADERHEAD_W, self.LEADERHEAD_H, WidgetTypes.WIDGET_GENERAL, -1, -1)
	
	def drawCivilization(self, screen):
		screen.addPanel(self.record(self.CIVILIZATION_PANEL_ID), localText.getText("TXT_KEY_PEDIA_CATEGORY_CIV", ()), "", False, True, self.CIVILIZATION_PANEL_X, self.CIVILIZATION_PANEL_Y, self.CIVILIZATION_PANEL_W, self.CIVILIZATION_PANEL_H, PanelStyles.PANEL_STYLE_BLUE50)
		screen.attachLabel(self.CIVILIZATION_PANEL_ID, "", "  ")
		
		for eCiv in range(gc.getNumCivilizationInfos()):
			pCiv = gc.getCivilizationInfo(eCiv)
			if pCiv.isLeaders(self.eLeader):
				screen.attachImageButton(self.CIVILIZATION_PANEL_ID, "", pCiv.getButton(), GenericButtonSizes.BUTTON_SIZE_CUSTOM, WidgetTypes.WIDGET_PEDIA_JUMP_TO_CIV, eCiv, -1, False)
				#screen.setImageButton(self.record(self.CIVILIZATION_ICON_ID), pCiv.getButton(), self.CIVILIZATION_ICON_X, self.CIVILIZATION_ICON_Y, self.CIVILIZATION_ICON_W, self.CIVILIZATION_ICON_H, WidgetTypes.WIDGET_PEDIA_JUMP_TO_CIV, eCiv, 1)
	
	def drawFavoriteCivic(self, screen, info):
		screen.addPanel(self.record(self.FAVORITE_CIVIC_PANEL_ID), localText.getText("TXT_KEY_PEDIA_FAV_CIVIC", ()), "", False, True, self.FAVORITE_CIVIC_PANEL_X, self.FAVORITE_CIVIC_PANEL_Y, self.FAVORITE_CIVIC_PANEL_W, self.FAVORITE_CIVIC_PANEL_H, PanelStyles.PANEL_STYLE_BLUE50)
		screen.attachLabel(self.FAVORITE_CIVIC_PANEL_ID, "", "  ")
		
		eCivic = info.getFavoriteCivic()
		if (eCivic != -1):
			screen.attachImageButton(self.FAVORITE_CIVIC_PANEL_ID, "", gc.getCivicInfo(eCivic).getButton(), GenericButtonSizes.BUTTON_SIZE_CUSTOM, WidgetTypes.WIDGET_PEDIA_JUMP_TO_CIVIC, eCivic, -1, False)
			#szCivicText = u"<link=literal>" + gc.getCivicInfo(eCivic).getDescription() + u"</link>"
			#screen.addMultilineText(self.record(self.FAVORITE_CIVIC_TEXT_ID), szCivicText, self.FAVORITE_CIVIC_PANEL_X+5, self.FAVORITE_CIVIC_PANEL_Y+30, self.FAVORITE_CIVIC_PANEL_W-10, self.FAVORITE_CIVIC_PANEL_H-10, WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)
	
	def drawFavoriteReligion(self, screen, info):
		screen.addPanel(self.record(self.FAVORITE_RELIGION_PANEL_ID), localText.getText("TXT_KEY_PEDIA_FAV_RELIGION", ()), "", False, True, self.FAVORITE_RELIGION_PANEL_X, self.FAVORITE_RELIGION_PANEL_Y, self.FAVORITE_RELIGION_PANEL_W, self.FAVORITE_RELIGION_PANEL_H, PanelStyles.PANEL_STYLE_BLUE50)
		screen.attachLabel(self.FAVORITE_RELIGION_PANEL_ID, "", "  ")
		
		eReligion = ReligionUtil.getFavoriteReligion(self.eLeader) # MOD - RI - Scenario-Only Religions
		if (eReligion != -1):
			screen.attachImageButton(self.FAVORITE_RELIGION_PANEL_ID, "", gc.getReligionInfo(eReligion).getButton(), GenericButtonSizes.BUTTON_SIZE_CUSTOM, WidgetTypes.WIDGET_PEDIA_JUMP_TO_RELIGION, eReligion, -1, False)
	
	def drawTraits(self, screen):
		screen.addPanel(self.record(self.TRAITS_PANEL_ID), localText.getText("TXT_KEY_PEDIA_TRAITS", ()), "", True, False, self.TRAITS_PANEL_X, self.TRAITS_PANEL_Y, self.TRAITS_PANEL_W, self.TRAITS_PANEL_H, PanelStyles.PANEL_STYLE_BLUE50)
		szSpecialText = CyGameTextMgr().parseLeaderTraits(self.eLeader, -1, False, True)[1:]
		screen.addMultilineText(self.record(self.TRAITS_TEXT_ID), szSpecialText, self.TRAITS_PANEL_X+5, self.TRAITS_PANEL_Y+38, self.TRAITS_PANEL_W-10, self.TRAITS_PANEL_H-43, WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)

	def drawAI(self, screen, info):
		screen.addPanel(self.record(self.AI_PANEL_ID), localText.getText("TXT_KEY_PEDIA_AI", ()), "", True, False, self.AI_PANEL_X, self.AI_PANEL_Y, self.AI_PANEL_W, self.AI_PANEL_H, PanelStyles.PANEL_STYLE_BLUE50)
		szSpecialText = localText.getText("TXT_KEY_LEADER_AI", ())

		szSpecialText += u"<font=3>" + "\n" + "\n" + localText.getText("TXT_KEY_LEADER_AI_ECONOMY", ()) + "</font>"
		
		if info.getWonderConstructRand() == 0:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_WONDERS0", ()) + "</font>"
		elif info.getWonderConstructRand() < 20:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_WONDERS1", ()) + "</font>"
		elif info.getWonderConstructRand() > 40:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_WONDERS2", ()) + "</font>"	
		elif info.getWonderConstructRand() > 30:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_WONDERS3", ()) + "</font>"		
		elif info.getWonderConstructRand() > 20:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_WONDERS4", ()) + "</font>"
		else:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_WONDERS5", ()) + "</font>"
			
		if info.getBuildUnitProb() < 8:		
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_UNITS0", ()) + "</font>"
		elif info.getBuildUnitProb() > 18:		
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_UNITS1", ()) + "</font>"
		elif info.getBuildUnitProb() > 13:		
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_UNITS2", ()) + "</font>"
					
		if info.getMaxGoldTradePercent() < 6:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_MAXGOLD0", ()) + "</font>"	
		elif info.getMaxGoldTradePercent() > 11:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_MAXGOLD1", ()) + "</font>"	
			
		if info.getMaxGoldPerTurnTradePercent() < 6:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_MAXGOLDPT0", ()) + "</font>"
		elif info.getMaxGoldPerTurnTradePercent() < 6:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_MAXGOLDPT1", ()) + "</font>"	
			
		for iImprovement in xrange(gc.getNumImprovementInfos()):
			if info.getImprovementWeightModifier(iImprovement) > 0:
				szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_IMPROVEMENT", ()) + gc.getImprovementInfo(iImprovement).getDescription() + "</font>"	

		szSpecialText += u"<font=3>" + "\n" + "\n" + localText.getText("TXT_KEY_LEADER_AI_DIPLOMACY", ()) + "</font>"			
		
		if info.getBaseAttitude() == -1:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_BASEATTITUDE0", ()) + "</font>"	
		elif info.getBaseAttitude() == 1:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_BASEATTITUDE1", ()) + "</font>"	
		elif info.getBaseAttitude() > 1:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_BASEATTITUDE2", ()) + "</font>"	
		else: 
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_BASEATTITUDE3", ()) + "</font>"
			
		if info.getBasePeaceWeight() < 3:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_BASEPEACE0", ()) + "</font>"
		elif info.getBasePeaceWeight() > 8:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_BASEPEACE1", ()) + "</font>"	
		elif info.getBasePeaceWeight() < 5:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_BASEPEACE2", ()) + "</font>"
		elif info.getBasePeaceWeight() > 6:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_BASEPEACE3", ()) + "</font>"

		if info.getPeaceWeightRand() > 5:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_PEACEWEIGHTRAND0", ()) + "</font>"
		elif info.getPeaceWeightRand() > 3:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_PEACEWEIGHTRAND1", ()) + "</font>"
			
		if info.getRefuseToTalkWarThreshold() < 7:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_REFUSETALK0", ()) + "</font>"	
		elif info.getRefuseToTalkWarThreshold() > 10:			
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_REFUSETALK1", ()) + "</font>"	
			
		if info.getMakePeaceRand() < 21:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_MAKEPEACE0", ()) + "</font>"	
		elif info.getMakePeaceRand() < 31:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_MAKEPEACE1", ()) + "</font>"	
		elif info.getMakePeaceRand() > 79:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_MAKEPEACE2", ()) + "</font>"
		elif info.getMakePeaceRand() > 59:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_MAKEPEACE3", ()) + "</font>"	

		if info.getWorseRankDifferenceAttitudeChange() < -3:	
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_WORSERANK0", ()) + "</font>"			
		elif info.getWorseRankDifferenceAttitudeChange() < 0:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_WORSERANK1", ()) + "</font>"
		elif info.getWorseRankDifferenceAttitudeChange() == 0:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_WORSERANK2", ()) + "</font>"
		elif info.getWorseRankDifferenceAttitudeChange() > 0:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_WORSERANK3", ()) + "</font>"
			
		if info.getBetterRankDifferenceAttitudeChange() < -2:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_BETTERRANK0", ()) + "</font>"
		elif info.getBetterRankDifferenceAttitudeChange() < -1:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_BETTERRANK1", ()) + "</font>"
		elif info.getBetterRankDifferenceAttitudeChange() < 1:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_BETTERRANK2", ()) + "</font>"
		else:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_BETTERRANK3", ()) + "</font>"
			
		if info.getCloseBordersAttitudeChange() < -4:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_CLOSEBORDER0", ()) + "</font>"
		elif info.getCloseBordersAttitudeChange() < -3:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_CLOSEBORDER1", ()) + "</font>"
		elif info.getCloseBordersAttitudeChange() < -2:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_CLOSEBORDER2", ()) + "</font>"
		elif info.getCloseBordersAttitudeChange() < -1:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_CLOSEBORDER3", ()) + "</font>"
		elif info.getCloseBordersAttitudeChange() > -2:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_CLOSEBORDER4", ()) + "</font>"
			
		if info.getSameReligionAttitudeChangeLimit() < 3:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_SAMERELIGION0", ()) + "</font>"
		elif info.getSameReligionAttitudeChangeLimit() > 4:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_SAMERELIGION1", ()) + "</font>"
			
		if info.getDifferentReligionAttitudeChange() < -1:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_DIFFERENTRELIGION0", ()) + "</font>"
		elif info.getDifferentReligionAttitudeChange() < 0:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_DIFFERENTRELIGION0", ()) + "</font>"
		elif info.getDifferentReligionAttitudeChange() < 1:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_DIFFERENTRELIGION0", ()) + "</font>"
			
		if info.getDifferentIdeologyAttitudeChangeLimit() == 1:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_DIFFERENTIDEO0", ()) + "</font>"
		elif info.getDifferentIdeologyAttitudeChangeLimit() == 3:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_DIFFERENTIDEO1", ()) + "</font>"
		elif info.getDifferentIdeologyAttitudeChangeLimit() == 5:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_DIFFERENTIDEO2", ()) + "</font>"			
			
		if info.getFavoriteCivicAttitudeChangeLimit() < 2:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_FAVORITECIVIC0", ()) + "</font>"
		elif info.getFavoriteCivicAttitudeChangeLimit() < 3:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_FAVORITECIVIC1", ()) + "</font>"
		elif info.getFavoriteCivicAttitudeChangeLimit() > 6:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_FAVORITECIVIC2", ()) + "</font>"
		elif info.getFavoriteCivicAttitudeChangeLimit() > 5:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_FAVORITECIVIC3", ()) + "</font>"
			
		if info.getOpenBordersRefuseAttitudeThreshold() < 1:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_OPENBORDERS0", ()) + "</font>"
		elif info.getOpenBordersRefuseAttitudeThreshold() < 2:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_OPENBORDERS1", ()) + "</font>"
		elif info.getOpenBordersRefuseAttitudeThreshold() < 4:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_OPENBORDERS2", ()) + "</font>"
		elif info.getOpenBordersRefuseAttitudeThreshold() < 5:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_OPENBORDERS3", ()) + "</font>"
			
		if info.getStrategicBonusRefuseAttitudeThreshold() < 2:	
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_STRATEGICBONUS0", ()) + "</font>"
		elif info.getStrategicBonusRefuseAttitudeThreshold() < 4:	
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_STRATEGICBONUS1", ()) + "</font>"
		elif info.getStrategicBonusRefuseAttitudeThreshold() < 5:	
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_STRATEGICBONUS2", ()) + "</font>"
			
		if info.getHappinessBonusRefuseAttitudeThreshold() < 1:	
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_LUXURYBONUS0", ()) + "</font>"
		elif info.getHappinessBonusRefuseAttitudeThreshold() < 2:	
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_LUXURYBONUS1", ()) + "</font>"
		elif info.getHappinessBonusRefuseAttitudeThreshold() < 5:	
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_LUXURYBONUS2", ()) + "</font>"
			
		if info.getMapRefuseAttitudeThreshold() < 2:	
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_MAPTRADE0", ()) + "</font>"
		elif info.getMapRefuseAttitudeThreshold() < 4:	
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_MAPTRADE1", ()) + "</font>"
		elif info.getMapRefuseAttitudeThreshold() < 5:	
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_MAPTRADE2", ()) + "</font>"
			
		szSpecialText += u"<font=3>" + "\n" + "\n" + localText.getText("TXT_KEY_LEADER_AI_WARFARE", ()) + "</font>"		
		
		if info.getMaxWarRand() < 26:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_WARRAND0", ()) + "</font>"
		elif info.getMaxWarRand() > 399:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_WARRAND1", ()) + "</font>"
		elif info.getMaxWarRand() < 51:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_WARRAND2", ()) + "</font>"
		elif info.getMaxWarRand() > 299:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_WARRAND3", ()) + "</font>"
		elif info.getMaxWarRand() < 101:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_WARRAND4", ()) + "</font>"
		elif info.getMaxWarRand() > 199:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_WARRAND5", ()) + "</font>"
		else:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_WARRAND6", ()) + "</font>"
			
		if info.getMaxWarNearbyPowerRatio() < 55:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_MAXWARNEARBY0", ()) + "</font>"
		elif info.getMaxWarNearbyPowerRatio() < 70:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_MAXWARNEARBY1", ()) + "</font>"		
		elif info.getMaxWarNearbyPowerRatio() > 95:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_MAXWARNEARBY2", ()) + "</font>"		
		elif info.getMaxWarNearbyPowerRatio() > 75:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_MAXWARNEARBY3", ()) + "</font>"	

		if info.getMaxWarDistantPowerRatio() < 25:	
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_MAXWARDISTANT0", ()) + "</font>"
		elif info.getMaxWarDistantPowerRatio() < 45:	
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_MAXWARDISTANT1", ()) + "</font>"
		elif info.getMaxWarDistantPowerRatio() > 75:	
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_MAXWARDISTANT2", ()) + "</font>"
			
		if info.getMaxWarMinAdjacentLandPercent() < 2:	
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_LANDPERCENT0", ()) + "</font>"
		elif info.getMaxWarMinAdjacentLandPercent() > 3:	
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_LANDPERCENT1", ()) + "</font>"
			
		if info.getDogpileWarRand() < 20:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_DOGPILE0", ()) + "</font>"
		elif info.getDogpileWarRand() < 30:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_DOGPILE1", ()) + "</font>"
		elif info.getDogpileWarRand() > 100:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_DOGPILE2", ()) + "</font>"
		elif info.getDogpileWarRand() > 90:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_DOGPILE3", ()) + "</font>"
			
		if info.getDemandRebukedWarProb() < 10:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_REBUKEDWAR0", ()) + "</font>"	
		elif info.getDemandRebukedWarProb() < 26:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_REBUKEDWAR1", ()) + "</font>"
		elif info.getDemandRebukedWarProb() > 49:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_REBUKEDWAR2", ()) + "</font>"	
		
		if info.getDemandRebukedSneakProb() < 10:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_REBUKEDSNEAK0", ()) + "</font>"
		elif info.getDemandRebukedSneakProb() < 26:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_REBUKEDSNEAK1", ()) + "</font>"
		elif info.getDemandRebukedSneakProb() > 51:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_REBUKEDSNEAK2", ()) + "</font>"	
		elif info.getDemandRebukedSneakProb() > 79:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_REBUKEDSNEAK3", ()) + "</font>"			
			
		if info.getRazeCityProb() < -99:	
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_RAZE0", ()) + "</font>"
		elif info.getRazeCityProb() < -49:	
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_RAZE1", ()) + "</font>"
		elif info.getRazeCityProb() > -26:	
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_RAZE2", ()) + "</font>"
		elif info.getRazeCityProb() > -1:	
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_RAZE3", ()) + "</font>"
			
		if info.getBaseAttackOddsChange() > 0:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_OVERCONFIDENT", ()) + "</font>"
			
		if info.getAttackOddsChangeRand() > 12:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_ATTACKODDS0", ()) + "</font>"
		elif info.getAttackOddsChangeRand() > 8:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_ATTACKODDS1", ()) + "</font>"
			
		if info.getNoWarAttitudeProb(4) < 100:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_NOWAR0", ()) + "</font>"
		else:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_NOWAR1", ()) + "</font>"
		
		if info.getNoWarAttitudeProb(3) == 100:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_NOWARPLEASED", ()) + "</font>"
			
		if info.getUnitAIWeightModifier(4) > 0:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_UNITPREFS0", ()) + "</font>"
			
		if info.getUnitAIWeightModifier(5) > 0:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_UNITPREFS1", ()) + "</font>"
			
		if info.getUnitAIWeightModifier(6) > 0:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_UNITPREFS2", ()) + "</font>"
			
		if info.getUnitAIWeightModifier(7) > 0:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_UNITPREFS3", ()) + "</font>"
			
		if info.getUnitAIWeightModifier(9) > 0:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_UNITPREFS4", ()) + "</font>"
			
		if info.getUnitAIWeightModifier(10) > 0:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_UNITPREFS5", ()) + "</font>"
			
		if info.getUnitAIWeightModifier(11) > 0:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_UNITPREFS6", ()) + "</font>"
			
		if info.getUnitAIWeightModifier(13) > 0:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_UNITPREFS7", ()) + "</font>"
			
		if info.getUnitAIWeightModifier(24) > 0:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_UNITPREFS8", ()) + "</font>"
			
		if info.getUnitAIWeightModifier(28) > 0:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_UNITPREFS9", ()) + "</font>"
		
		szSpecialText += u"<font=3>" + "\n" + "\n" + localText.getText("TXT_KEY_LEADER_AI_OTHER", ()) + "</font>"	

		if info.getEspionageWeight() < 60:	
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_ESPIONAGE0", ()) + "</font>"
		elif info.getEspionageWeight() > 130:	
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_ESPIONAGE1", ()) + "</font>"
		elif info.getEspionageWeight() < 80:	
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_ESPIONAGE2", ()) + "</font>"	
		elif info.getEspionageWeight() > 110:	
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_ESPIONAGE3", ()) + "</font>"			
		
		if info.getFlavorValue(0) > 5:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_MILITARY0", ()) + "</font>"
		elif info.getFlavorValue(0) > 3:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_MILITARY1", ()) + "</font>"
		elif info.getFlavorValue(0) > 1:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_MILITARY2", ()) + "</font>"

		if info.getFlavorValue(1) > 5:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_RELIGION0", ()) + "</font>"			
		elif info.getFlavorValue(1) > 3:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_RELIGION1", ()) + "</font>"
		elif info.getFlavorValue(1) > 1:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_RELIGION2", ()) + "</font>"
			
		if info.getFlavorValue(2) > 5:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_PRODUCTION0", ()) + "</font>"
		elif info.getFlavorValue(2) > 3:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_PRODUCTION1", ()) + "</font>"
		elif info.getFlavorValue(2) > 1:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_PRODUCTION2", ()) + "</font>"
			
		if info.getFlavorValue(3) > 5:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_ECONOMY0", ()) + "</font>"
		elif info.getFlavorValue(3) > 3:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_ECONOMY1", ()) + "</font>"
		elif info.getFlavorValue(3) > 1:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_ECONOMY2", ()) + "</font>"
			
		if info.getFlavorValue(4) > 5:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_RESEARCH0", ()) + "</font>"
		elif info.getFlavorValue(4) > 3:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_RESEARCH1", ()) + "</font>"
		elif info.getFlavorValue(4) > 1:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_RESEARCH2", ()) + "</font>"
			
		if info.getFlavorValue(5) > 5:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_CULTURE0", ()) + "</font>"
		elif info.getFlavorValue(5) > 3:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_CULTURE1", ()) + "</font>"
		elif info.getFlavorValue(5) > 1:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_CULTURE2", ()) + "</font>"
			
		if info.getFlavorValue(6) > 5:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_GROWTH0", ()) + "</font>"
		elif info.getFlavorValue(6) > 3:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_GROWTH1", ()) + "</font>"
		elif info.getFlavorValue(6) > 1:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_GROWTH2", ()) + "</font>"
			
		if info.getFlavorValue(7) > 5:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_ESPIONAGECIVIC0", ()) + "</font>"
		elif info.getFlavorValue(7) > 3:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_ESPIONAGECIVIC1", ()) + "</font>"
		elif info.getFlavorValue(7) > 1:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_ESPIONAGECIVIC2", ()) + "</font>"
			
		if info.getFlavorValue(10) == 5:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_COMMIE0", ()) + "</font>"
		elif info.getFlavorValue(10) == 2:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_COMMIE1", ()) + "</font>"
		elif info.getFlavorValue(10) == -2:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_COMMIE2", ()) + "</font>"	
		elif info.getFlavorValue(10) == -5:
			szSpecialText += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + localText.getText("TXT_KEY_LEADER_AI_COMMIE3", ()) + "</font>"						
 
		screen.addMultilineText(self.record(self.AI_TEXT_ID), szSpecialText, self.AI_PANEL_X+5, self.AI_PANEL_Y+38, self.AI_PANEL_W-10, self.AI_PANEL_H-43, WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)
		
	"""
	def drawHistory(self):
		screen = self.top.getScreen()
		
		panelName = self.top.getNextWidgetName()
		screen.addPanel( panelName, "", "", true, true,
			self.HISTORY_X, self.HISTORY_Y, self.HISTORY_W, self.HISTORY_H, PanelStyles.PANEL_STYLE_BLUE50 )
		
		historyTextName = self.top.getNextWidgetName()
		CivilopediaText = gc.getLeaderHeadInfo(self.eLeader).getCivilopedia()
		CivilopediaText = u"<font=2>" + CivilopediaText + u"</font>"
		screen.attachMultilineText( panelName, historyTextName, CivilopediaText,
			WidgetTypes.WIDGET_GENERAL,-1,-1, CvUtil.FONT_LEFT_JUSTIFY )
	"""

	"""
	def placeLinks(self, bRedraw):
		screen = self.top.getScreen()
		
		if bRedraw:
			screen.clearListBoxGFC(self.top.LIST_ID)

		# sort leaders alphabetically
		rowListName=[(0,0)]*gc.getNumLeaderHeadInfos()
		for j in range(gc.getNumLeaderHeadInfos()):
			rowListName[j] = (gc.getLeaderHeadInfo(j).getDescription(), j)
		rowListName.sort()	
		
		i = 0
		iSelected = 0
		for iI in range(gc.getNumLeaderHeadInfos()):
			if (rowListName[iI][1] != gc.getDefineINT("BARBARIAN_LEADER") and not gc.getLeaderHeadInfo(rowListName[iI][1]).isGraphicalOnly()):
				if (not gc.getDefineINT("CIVILOPEDIA_SHOW_ACTIVE_CIVS_ONLY") or not gc.getGame().isFinalInitialized() or gc.getGame().isLeaderEverActive(rowListName[iI][1])):
					if bRedraw:
						screen.appendListBoxStringNoUpdate(self.top.LIST_ID, rowListName[iI][0], WidgetTypes.WIDGET_PEDIA_JUMP_TO_LEADER, rowListName[iI][1], -1, CvUtil.FONT_LEFT_JUSTIFY)
					if rowListName[iI][1] == self.eLeader:
						iSelected = i
					i += 1
					
		if bRedraw:
			screen.updateListBox(self.top.LIST_ID)
		
		screen.setSelectedListBoxStringGFC(self.top.LIST_ID, iSelected)
	"""

	# Will handle the input for this screen...
	def handleInput (self, input):
		if (input.getNotifyCode() == NotifyCode.NOTIFY_CHARACTER):
			if (input.getData() == int(InputTypes.KB_0)):
				self.getScreen().performLeaderheadAction(self.LEADER_GRAPHIC_ID, LeaderheadAction.LEADERANIM_GREETING)
			elif (input.getData() == int(InputTypes.KB_6)):
				self.getScreen().performLeaderheadAction(self.LEADER_GRAPHIC_ID, LeaderheadAction.LEADERANIM_DISAGREE)
			elif (input.getData() == int(InputTypes.KB_7)):
				self.getScreen().performLeaderheadAction(self.LEADER_GRAPHIC_ID, LeaderheadAction.LEADERANIM_AGREE)
			elif (input.getData() == int(InputTypes.KB_1)):
				self.getScreen().setLeaderheadMood(self.LEADER_GRAPHIC_ID, AttitudeTypes.ATTITUDE_FRIENDLY)
				self.getScreen().performLeaderheadAction(self.LEADER_GRAPHIC_ID, LeaderheadAction.NO_LEADERANIM)
			elif (input.getData() == int(InputTypes.KB_2)):
				self.getScreen().setLeaderheadMood(self.LEADER_GRAPHIC_ID, AttitudeTypes.ATTITUDE_PLEASED)
				self.getScreen().performLeaderheadAction(self.LEADER_GRAPHIC_ID, LeaderheadAction.NO_LEADERANIM)
			elif (input.getData() == int(InputTypes.KB_3)):
				self.getScreen().setLeaderheadMood(self.LEADER_GRAPHIC_ID, AttitudeTypes.ATTITUDE_CAUTIOUS)
				self.getScreen().performLeaderheadAction(self.LEADER_GRAPHIC_ID, LeaderheadAction.NO_LEADERANIM)
			elif (input.getData() == int(InputTypes.KB_4)):
				self.getScreen().setLeaderheadMood(self.LEADER_GRAPHIC_ID, AttitudeTypes.ATTITUDE_ANNOYED)
				self.getScreen().performLeaderheadAction(self.LEADER_GRAPHIC_ID, LeaderheadAction.NO_LEADERANIM)
			elif (input.getData() == int(InputTypes.KB_5)):
				self.getScreen().setLeaderheadMood(self.LEADER_GRAPHIC_ID, AttitudeTypes.ATTITUDE_FURIOUS)
				self.getScreen().performLeaderheadAction(self.LEADER_GRAPHIC_ID, LeaderheadAction.NO_LEADERANIM)
			else:
				self.getScreen().leaderheadKeyInput(self.LEADER_GRAPHIC_ID, input.getData())
		return 0


