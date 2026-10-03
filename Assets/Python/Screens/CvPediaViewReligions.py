## Sid Meier's Civilization 4
## Copyright Firaxis Games 2005

from CvPythonExtensions import *
from CvPediaView import CvPediaView
import ReligionUtil # MOD - RI - Scenario-Only Religions

# globals
gc = CyGlobalContext()

class CvPediaViewReligions(CvPediaView):
	"Civilopedia Religions View"

	def __init__(self, section, eView, szTitle, filter = None):
		modes = [
			("TXT_KEY_PEDIA_MODE_REGULAR", CivilopediaModeTypes.CIVILOPEDIA_MODE_PLAYABLE),
			("TXT_KEY_PEDIA_MODE_SCENARIO_ONLY", CivilopediaModeTypes.CIVILOPEDIA_MODE_NONPLAYABLE),
			("TXT_KEY_PEDIA_MODE_ALL", CivilopediaModeTypes.CIVILOPEDIA_MODE_ALL)			
		]
		
		super(CvPediaViewReligions, self).__init__(section, eView, szTitle, CivilopediaPageTypes.CIVILOPEDIA_PAGE_RELIGION, WidgetTypes.WIDGET_PEDIA_JUMP_TO_RELIGION, lambda: self.getInfos(gc.getNumReligionInfos(), gc.getReligionInfo, filter), modes)
	
	def getCurrentItems(self):
		
		if (self.eMode == CivilopediaModeTypes.CIVILOPEDIA_MODE_PLAYABLE):
			currentItems = []
			for item in self.items():
				if (not ReligionUtil.isScenarioOnly(item[1])): # MOD - RI - Scenario-Only Religions
					currentItems.append(item)
			return currentItems
		elif (self.eMode == CivilopediaModeTypes.CIVILOPEDIA_MODE_NONPLAYABLE):
			currentItems = []
			for item in self.items():
				if (ReligionUtil.isScenarioOnly(item[1])): # MOD - RI - Scenario-Only Religions
					currentItems.append(item)
			return currentItems
		else:
			return self.items()
