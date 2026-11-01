## Sid Meier's Civilization 4
## Copyright Firaxis Games 2005
##
## TechConquest by Bhruic
##

from CvPythonExtensions import *
import Popup as PyPopup


## Globals

gc = CyGlobalContext()


## Tech Conquest

def onCityAcquired(argsList):
	eOldOwner, ePlayer, pOldCity, bConquest, bTrade = argsList
	if (bConquest and not gc.getPlayer(eOldOwner).isBarbarian()):
		pOldTeam = gc.getTeam(gc.getPlayer(eOldOwner).getTeam())
		pNewOwner = gc.getPlayer(ePlayer)
		pNewTeam = gc.getTeam(pNewOwner.getTeam())
		lTechDiff = []
		for iLoopTech in range(gc.getNumTechInfos()):
			if ((pOldTeam.isHasTech(iLoopTech)) and (not pNewTeam.isHasTech(iLoopTech)) and (pNewOwner.canResearch(iLoopTech, False))):
				lTechDiff.append(iLoopTech)
		if (len(lTechDiff) > 0):
			iRandTech = gc.getGame().getSorenRandNum(len(lTechDiff), "TechConquest")
			eTech = lTechDiff[iRandTech]
			iTechCost = pNewTeam.getResearchCost(eTech)

			iPercent = pOldCity.getPopulation() * 10
			iPercent = gc.getGame().getSorenRandNum(iPercent, "TechConquest")
			iBaseTechPoints  = iTechCost * 30 / 100
			iExtraTechPoints = iTechCost * iPercent / 100
			iTechPoints = iBaseTechPoints + iExtraTechPoints

			iCurrentTechPoints = pNewTeam.getResearchProgress(eTech)
			if ((iCurrentTechPoints + iTechPoints) > iTechCost):
				iTechPoints = iTechCost - iCurrentTechPoints

			pNewTeam.changeResearchProgress(eTech, iTechPoints, ePlayer)

			pActivePlayer = gc.getActivePlayer()
			if (pActivePlayer.getTeam() == pNewOwner.getTeam()):
				if (pActivePlayer.isHuman()):
					popup = PyPopup.PyPopup()
					popup.setBodyString(CyTranslator().getText("TXT_KEY_TECH_CONQUEST_MESSAGE", (pOldCity.getName(), gc.getTechInfo(eTech).getDescription())))
					popup.scaleForFont(400, 175)   # MOD - RI - UI scaling: font-adaptive resize+reposition (no-op at Small/Normal)
					popup.launch()



