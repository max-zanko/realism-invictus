## Sid Meier's Civilization 4
## Copyright Firaxis Games 2005
## MOD - RI - Resource Chain Chart (modelled on CvPediaViewBuildingUpgradeChart)

from CvPythonExtensions import *
from CvPediaView import CvPediaView

# globals
gc = CyGlobalContext()

class CvPediaViewBonusChainChart(CvPediaView):
	"Civilopedia Resource Chain Chart View"

	def __init__(self, section, eView, szTitle, filter = None):
		modes = [
			("TXT_KEY_PEDIA_MODE_DEFAULT_BUILDINGS", CivilopediaModeTypes.CIVILOPEDIA_MODE_GROUPED),
			("TXT_KEY_PEDIA_MODE_CIVILIZATION", CivilopediaModeTypes.CIVILOPEDIA_MODE_CIVILIZATION),
			("TXT_KEY_PEDIA_MODE_ACTIVE_PLAYER", CivilopediaModeTypes.CIVILOPEDIA_MODE_ACTIVE_PLAYER)
		]

		super(CvPediaViewBonusChainChart, self).__init__(section, eView, szTitle, CivilopediaPageTypes.CIVILOPEDIA_PAGE_BONUS_CHAIN_CHART, WidgetTypes.WIDGET_PEDIA_JUMP_TO_BONUS, lambda: [], modes)
