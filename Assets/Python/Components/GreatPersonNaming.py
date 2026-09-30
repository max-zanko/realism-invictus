## Sid Meier's Civilization 4
## Copyright Firaxis Games 2005
##
## GreatPersonNaming by Mexico
##

from CvPythonExtensions import *
import RandomNameUtils


## Globals

gc = CyGlobalContext()


## Great Person Naming

def onGreatPersonBorn(argsList):
	'Great Person Born'
	pUnit, iPlayer, pCity = argsList
	player = gc.getPlayer(iPlayer)

	# Check if we should even show the popup:
	if pUnit.isNone() or pCity.isNone():
		return

	#If Person doesn't have unique name, give him a random one
	if(len(pUnit.getNameNoDesc()) == 0):
		iCivilizationType = player.getCivilizationType()
		pUnit.setName(RandomNameUtils.getRandomCivilizationName(iCivilizationType))

	#Show fancy lil popup if *we* got the great person:
	iActivePlayer = CyGame().getActivePlayer()
	if iActivePlayer == iPlayer:
		# updated by Mexico , based on Gaurav modification
		# now pop-up screen is shown with all others pop-up, so no more cover battles
		if player.isHuman():

			# MOD - START - RI: pass IDs through the popup data (saved with the popup queue)
			# instead of an in-memory dict that is lost on save/load or Python reload
			popupInfo = CyPopupInfo()
			popupInfo.setButtonPopupType(ButtonPopupTypes.BUTTONPOPUP_PYTHON_SCREEN)
			popupInfo.setData1(pUnit.getID())
			popupInfo.setData2(iPlayer)
			popupInfo.setData3(pCity.getID())
			# MOD - END - RI
			popupInfo.setText(u"showGreatPersonScreen")
			popupInfo.addPopup(iPlayer)
	# GreatPerson Mod -------- end

