## Sid Meier's Civilization 4
## Copyright Firaxis Games 2005
from CvPythonExtensions import *
import string
import CvUtil
import ScreenInput
import CvScreenEnums

from CvPediaSection import CvPediaSection
from CvPediaView import CvPediaView
from CvPediaViewImprovements import CvPediaViewImprovements
from CvPediaTerrain import CvPediaTerrain
from CvPediaFeature import CvPediaFeature
from CvPediaBonus import CvPediaBonus
from CvPediaImprovement import CvPediaImprovement
from CvPediaWorld import CvPediaWorld
from CvPediaRoute import CvPediaRoute
from CvPediaHandicap import CvPediaHandicap
from CvPediaViewBonusChainChart import CvPediaViewBonusChainChart	# MOD - RI - Resource Chain Chart
from CvPediaBonusChainChart import CvPediaBonusChainChart	# MOD - RI - Resource Chain Chart

# globals
gc = CyGlobalContext()
ArtFileMgr = CyArtFileMgr()
localText = CyTranslator()

class CvPediaSectionWorld(CvPediaSection):
	"Civilopedia Section for World"
	
	def __init__(self, main):
		super(CvPediaSectionWorld, self).__init__(main, CivilopediaSectionTypes.CIVILOPEDIA_SECTION_WORLD, "TXT_KEY_PEDIA_SECTION_WORLD", "World")
		
		# MOD - START - RI - Pedia Resource Civilization Context
		# Every civ sees every resource, so these modes leave the list alone and only change the page's units and buildings
		bonusModes = [
			("TXT_KEY_PEDIA_MODE_ALL", CivilopediaModeTypes.CIVILOPEDIA_MODE_ALL),
			("TXT_KEY_PEDIA_MODE_CIVILIZATION", CivilopediaModeTypes.CIVILOPEDIA_MODE_CIVILIZATION),
			("TXT_KEY_PEDIA_MODE_ACTIVE_PLAYER", CivilopediaModeTypes.CIVILOPEDIA_MODE_ACTIVE_PLAYER)
		]
		# MOD - END - RI - Pedia Resource Civilization Context
		
		self.views = [
			CvPediaView(self, CivilopediaViewTypes.CIVILOPEDIA_VIEW_WORLD_BASE_TERRAIN, "TXT_KEY_PEDIA_VIEW_WORLD_BASE_TERRAIN", CivilopediaPageTypes.CIVILOPEDIA_PAGE_TERRAIN, WidgetTypes.WIDGET_PEDIA_JUMP_TO_TERRAIN, lambda: self.getTerrainInfos()),	# MOD - RI - Hills/Peak pedia entries
			CvPediaView(self, CivilopediaViewTypes.CIVILOPEDIA_VIEW_WORLD_TERRAIN_FEATURES, "TXT_KEY_PEDIA_VIEW_WORLD_TERRAIN_FEATURES", CivilopediaPageTypes.CIVILOPEDIA_PAGE_FEATURE, WidgetTypes.WIDGET_PEDIA_JUMP_TO_FEATURE, lambda: self.getInfos(gc.getNumFeatureInfos(), gc.getFeatureInfo)),
			CvPediaView(self, CivilopediaViewTypes.CIVILOPEDIA_VIEW_WORLD_RESOURCES, "TXT_KEY_PEDIA_VIEW_WORLD_RESOURCES", CivilopediaPageTypes.CIVILOPEDIA_PAGE_BONUS, WidgetTypes.WIDGET_PEDIA_JUMP_TO_BONUS, lambda: self.getInfos(gc.getNumBonusInfos(), gc.getBonusInfo), bonusModes),	# MOD - RI - Pedia Resource Civilization Context
			CvPediaViewBonusChainChart(self, CivilopediaViewTypes.CIVILOPEDIA_VIEW_WORLD_RESOURCE_CHAINS, "TXT_KEY_PEDIA_VIEW_WORLD_RESOURCE_CHAINS"),	# MOD - RI - Resource Chain Chart
			CvPediaViewImprovements(self, CivilopediaViewTypes.CIVILOPEDIA_VIEW_WORLD_IMPROVEMENTS, "TXT_KEY_PEDIA_VIEW_WORLD_IMPROVEMENTS"),
			CvPediaView(self, CivilopediaViewTypes.CIVILOPEDIA_VIEW_WORLD_MAP_SIZES, "TXT_KEY_PEDIA_VIEW_WORLD_MAP_SIZES", CivilopediaPageTypes.CIVILOPEDIA_PAGE_WORLD, WidgetTypes.WIDGET_PEDIA_JUMP_TO_WORLD, lambda: self.getInfos(gc.getNumWorldInfos(), gc.getWorldInfo), [], []),
			CvPediaView(self, CivilopediaViewTypes.CIVILOPEDIA_VIEW_WORLD_ROUTES, "TXT_KEY_PEDIA_VIEW_WORLD_ROUTES", CivilopediaPageTypes.CIVILOPEDIA_PAGE_ROUTE, WidgetTypes.WIDGET_PEDIA_JUMP_TO_ROUTE, lambda: self.getInfos(gc.getNumRouteInfos(), gc.getRouteInfo), [], []),
			CvPediaView(self, CivilopediaViewTypes.CIVILOPEDIA_VIEW_WORLD_DIFFICULTY_LEVELS, "TXT_KEY_PEDIA_VIEW_DIFFICULTY_LEVELS", CivilopediaPageTypes.CIVILOPEDIA_PAGE_HANDICAP, WidgetTypes.WIDGET_PEDIA_JUMP_TO_HANDICAP, lambda: self.getInfos(gc.getNumHandicapInfos(), gc.getHandicapInfo), [], []),
		]
		
		self.pages = {
			CivilopediaPageTypes.CIVILOPEDIA_PAGE_TERRAIN : CvPediaTerrain(self),
			CivilopediaPageTypes.CIVILOPEDIA_PAGE_FEATURE : CvPediaFeature(self),
			CivilopediaPageTypes.CIVILOPEDIA_PAGE_BONUS : CvPediaBonus(self),
			CivilopediaPageTypes.CIVILOPEDIA_PAGE_BONUS_CHAIN_CHART : CvPediaBonusChainChart(self),	# MOD - RI - Resource Chain Chart
			CivilopediaPageTypes.CIVILOPEDIA_PAGE_IMPROVEMENT : CvPediaImprovement(self),
			CivilopediaPageTypes.CIVILOPEDIA_PAGE_WORLD : CvPediaWorld(self),
			CivilopediaPageTypes.CIVILOPEDIA_PAGE_ROUTE : CvPediaRoute(self),
			CivilopediaPageTypes.CIVILOPEDIA_PAGE_HANDICAP : CvPediaHandicap(self)
		}
		
		self.setDefaults()
	
	# MOD - START - RI - Hills/Peak pedia entries
	def getTerrainInfos(self):
		# Hills and Peak are bGraphicalOnly (plot types rather than terrains), so getInfos drops them
		items = self.getInfos(gc.getNumTerrainInfos(), gc.getTerrainInfo)
		for szType in ("TERRAIN_HILL", "TERRAIN_PEAK"):
			eTerrain = gc.getInfoTypeForString(szType)
			if eTerrain != -1:
				info = gc.getTerrainInfo(eTerrain)
				items.append((info.getDescription(), eTerrain, info.getButton()))
		return items
	# MOD - END - RI - Hills/Peak pedia entries
