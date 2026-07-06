from CvPythonExtensions import *
import CvUtil
import ScreenInput
import CvScreenEnums
import BugUtil
gc = CyGlobalContext()
gDistance = []

class Revolutions:
	def __init__(self):
		self.iUnit			= gc.getDefineINT("SEPARATISM_UNIT")	## Decreased by X Per Defender
		self.iDistance		= 1	## Decreased by X Per Tile Distance during Uprising
		self.iBaseChance	= gc.getDefineINT("SEPARATISM_BASE") ## Base separatism level
		self.Methods 		= [["BRIBE"], ["REPLACE"],	["HARSH"], ["SERMON"], ["TAX"], ["MARTIAL"], ["ARRESTS"], ["PROPAGANDA"], ["AUTONOMY"]]
		self.iNewDefenders	= 4	## Number of Extra Defenders after Uprising
		self.iCultureXfer	= 80	## X% Culture Transferred after Revolution
		self.iSafeZone		= gc.getDefineINT("SEPARATISM_SAFETHRESHOLD")	## No Revolution Below This Level
		self.iDangerZone	= gc.getDefineINT("SEPARATISM_DANGERTHRESHOLD")	## Can Start Uprising
		self.iMaxZone		= gc.getDefineINT("SEPARATISM_MAXTHRESHOLD")	## 100% Revolution
		self.iLeaderEra 	= gc.getPlayer(CyGame().getRankPlayer(0)).getCurrentEra()
		self.iUnrest 		= gc.getInfoTypeForString("BUILDING_UNREST")
		self.iRiots 		= gc.getInfoTypeForString("BUILDING_RIOTS")
		self.iSubjugation 	= gc.getInfoTypeForString("BUILDING_SUBJUGATION")	
		self.iEnthusiasm 	= gc.getInfoTypeForString("BUILDING_ENTHUSIASM")

	def checkRevolutions(self, iPlayer):
		pPlayer = gc.getPlayer(iPlayer)
		if pPlayer.isBarbarian(): return
		pPlayer.calculateRevModifier() 
		iGlobalModifer = pPlayer.getRevModifier()
		(loopCity, iter) = pPlayer.firstCity(False)
		while(loopCity):
			iRevolution = self.countRevolution(loopCity, iPlayer, iGlobalModifer)
			loopCity.changeCitySeparatism(iRevolution)
			
			if (loopCity.getNumBuilding(self.iUnrest) == 1) and (gc.getGame().isOption(GameOptionTypes.GAMEOPTION_NO_EVENTS)):
				tRevolt = CvUtil.findInfoTypeNum(gc.getEventTriggerInfo, gc.getNumEventTriggerInfos(),'EVENTTRIGGER_REVOLT')
				pPlayer.trigger(tRevolt)
				
			if iRevolution >= self.iDangerZone:
				if pPlayer.getNumCities() < 2: return
				if pPlayer.isAnarchy(): return				
				if CyGame().getSorenRandNum(self.iMaxZone, "Revolution") < iRevolution:
					if loopCity.getNumBuilding(self.iRiots) == 0 and loopCity.getNumBuilding(self.iUnrest) == 0:
						loopCity.setNumRealBuilding(self.iUnrest, 1)
						
						for i in self.Methods:
							sMethod = str(i[0])
							sMethodEffect = str("BUILDING_EFFECT_") + sMethod
							if loopCity.getNumBuilding(gc.getInfoTypeForString(sMethodEffect)) != 0:
								loopCity.setNumRealBuilding(gc.getInfoTypeForString(sMethodEffect), 0)
								sMethodRiotText = str("TXT_KEY_") + sMethod + str("_RIOT_MESSAGE")
								CyInterface().addMessage(iPlayer, true, gc.getEVENT_MESSAGE_TIME(), CyTranslator().getText(sMethodRiotText, (loopCity.getName(),)), "AS2D_REVOLTSTART", InterfaceMessageTypes.MESSAGE_TYPE_INFO, gc.getBuildingInfo(gc.getInfoTypeForString(sMethodEffect)).getButton(), gc.getInfoTypeForString("COLOR_RED"), loopCity.getX(), loopCity.getY(), true, true)

						CyInterface().addMessage(iPlayer, true, gc.getEVENT_MESSAGE_TIME(), CyTranslator().getText("TXT_KEY_UNREST_MESSAGE", (loopCity.getName(),)), "AS2D_REVOLTSTART", InterfaceMessageTypes.MESSAGE_TYPE_INFO, gc.getBuildingInfo(self.iUnrest).getButton(), gc.getInfoTypeForString("COLOR_RED"), loopCity.getX(), loopCity.getY(), true, true)
					elif loopCity.getNumBuilding(self.iRiots) == 1 and loopCity.getPopulation() > 4:
						loopCity.setNumRealBuilding(self.iRiots, 0)
						self.startUprising(loopCity, iPlayer)
						break
			if iRevolution <= 0:
				if loopCity.getNumBuilding(self.iRiots) > 0:
					loopCity.setNumRealBuilding(self.iRiots, 0)
					CyInterface().addMessage(iPlayer, true, gc.getEVENT_MESSAGE_TIME(), CyTranslator().getText("TXT_KEY_UNREST_END_MESSAGE", (loopCity.getName(),)), "AS2D_REVOLTEND", InterfaceMessageTypes.MESSAGE_TYPE_INFO, gc.getBuildingInfo(self.iSubjugation).getButton(), gc.getInfoTypeForString("COLOR_GREEN"), loopCity.getX(), loopCity.getY(), true, true)
			(loopCity, iter) = pPlayer.nextCity(iter, False)

	def countRevolution(self, pCity, iPlayer, iGlobalModifer):
		iRevolution = self.iBaseChance + self.getRevNegatives(pCity, iPlayer, iGlobalModifer) + self.getRevPositives(pCity, iPlayer)
		iRevolution = int(iRevolution)
		return iRevolution
		
	def getRevNegatives(self, pCity, iPlayer, iGlobalModifer):
		iRevolutionNeg = pCity.getCitySeparatismNegatives()
		return int(iRevolutionNeg)
		
	def getRevPositives(self, pCity, iPlayer):
		iRevolutionPos = pCity.getCitySeparatismPositives()
		return int(iRevolutionPos)
		
	def startUprising(self, pCity, iPlayer):
		pPlayer = gc.getPlayer(iPlayer)
		pTeam = gc.getTeam(pPlayer.getTeam())
		iNewPlayer = gc.getBARBARIAN_PLAYER()
		iOldPlayer = gc.getBARBARIAN_PLAYER()
		iCulture = 0
		iMaxCulture = 0
		iNewCiv = -1
		iNewLeader = -1
		bCanNew = False
		bCanOld = False
		bCanFree = False
		lCiv = []
		pCityPlot = pCity.plot()
		bFreeCivSlots = False

		if gc.getMAX_PLAYERS() > CyGame().countCivPlayersEverAlive() + 1:
			bFreeCivSlots = True
		
		if bFreeCivSlots == True:	
			for iPlayerX in xrange(gc.getMAX_PLAYERS()): 				## 			Check if we can return a city to its rightful owner
				pPlayerX = gc.getPlayer(iPlayerX)
				if pPlayerX.getTeam() == pCity.getTeam(): 
					continue
				if pPlayerX.isBarbarian():								##			If the highest culture is barbarian, we'd rather form a new civ if we can
					continue
				if pPlayerX.isEverAlive():
					iCulture = pCityPlot.getCulture(iPlayerX)
					if iCulture > iMaxCulture:
						if (iCulture > pCityPlot.getCulture(iPlayer)) or (pCityPlot.calculateCulturePercent(iPlayerX) > 25):					
							iMaxCulture = iCulture
							bCanNew = False
							if pPlayerX.isAlive() and gc.getTeam(pPlayerX.getTeam()).isAVassal() and (bCanOld == False):
								bCanFree = True
								iOldPlayer = iPlayerX
								pOldPlayer = gc.getPlayer(iOldPlayer)
								iNewCiv = pOldPlayer.getCivilizationType()
							else:
								bCanOld = True
								bCanFree = False
								iNewPlayer = iPlayerX
								pNewPlayer = gc.getPlayer(iNewPlayer)
								iNewCiv = pNewPlayer.getCivilizationType()

		if bCanOld == False and bFreeCivSlots == True:						## 			No suitable rightful owner and enough free player slots
			if bCanFree == False:
				iNewCiv = gc.getCivilizationInfo(pPlayer.getCivilizationType()).getFirstDerivative()
				if iNewCiv == -1:
					bCanNew = False
				else:
					bCanNew = True

				if CyGame().isCivEverActive(iNewCiv) == True:															## 			Check if the best candidate civ is already in use
					iNewCiv = -1
					bCanNew = False
					
				if bCanNew == False: 																					## 			Check the rest of the possible candidates 
					for i in xrange(gc.getCivilizationInfo(pPlayer.getCivilizationType()).getNumDerivativeCivs()):
						iCivAlt = gc.getCivilizationInfo(pPlayer.getCivilizationType()).getNDerivative(i)	
						iNewCiv = iCivAlt
						if CyGame().isCivEverActive(iNewCiv) == True: continue 
						else:
							bCanNew = True 
							break
				
		if bCanOld == True:
			pNewPlayer = gc.getPlayer(iNewPlayer)
			iNewLeader = pNewPlayer.getLeaderType()
			if not pNewPlayer.isAlive():
				CyGame().addPlayer(iNewPlayer, iNewLeader, iNewCiv, true)
			self.doRevolutions(pCity, iPlayer, iNewPlayer)
			pCity1 = pCityPlot.getPlotCity()
			iNewCiv = pNewPlayer.getCivilizationType()
			CivInfo = gc.getCivilizationInfo(iNewCiv)
			if gc.getCivilizationInfo(pNewPlayer.getCivilizationType()) != -1:
				sButton = gc.getCivilizationInfo(pNewPlayer.getCivilizationType()).getButton()
			else:
				sButton = gc.getBuildingInfo(self.iSubjugation).getButton()
			for iPlayerX in xrange(gc.getMAX_PLAYERS()):
				pPlayerX = gc.getPlayer(iPlayerX)
				if pPlayerX.isHuman() and pPlayerX.canContact(iPlayer):
					CyInterface().addMessage(iPlayerX,True,gc.getEVENT_MESSAGE_TIME(),CyTranslator().getText("TXT_KEY_START_REVOLUTION_OLD",(pCity1.getName(),CivInfo.getDescription(),)),"",2, sButton, gc.getInfoTypeForString("COLOR_NEGATIVE_TEXT"), pCity.getX(), pCity.getY(), True, True)
				
		elif bCanOld == False and (bCanNew == True or bCanFree == True) and bFreeCivSlots == True: 		## 			If we can spawn a new civ, time to pick a leader
			lLeader = []
			for iLeader in xrange(gc.getNumLeaderHeadInfos()):
				if CyGame().isLeaderEverActive(iLeader): continue
				if iLeader == gc.getDefineINT("BARBARIAN_LEADER"): continue
				if not CyGame().isOption(GameOptionTypes.GAMEOPTION_LEAD_ANY_CIV):
					if not gc.getCivilizationInfo(iNewCiv).isLeaders(iLeader): continue
				lLeader.append(iLeader)
			if len(lLeader) > 0:
				iNewLeader = lLeader[CyGame().getSorenRandNum(len(lLeader), "Chose Leader")]
			if iNewLeader == -1: 
				bCanNew = False	
				bCanFree = False

			if not (bCanFree or bCanNew): return
				
			if gc.getMAX_PLAYERS() > CyGame().countCivPlayersEverAlive() and (bCanNew == True or bCanFree == True): 

				iNewPlayer = self.getNewID()	
				pNewPlayer = gc.getPlayer(iNewPlayer)

				CyGame().addPlayer(iNewPlayer, iNewLeader, iNewCiv, false)
				CivInfo = gc.getCivilizationInfo(iNewCiv)
				self.doRevolutions(pCity, iPlayer, iNewPlayer)
				pCity1 = pCityPlot.getPlotCity()
				pCity1.setNumRealBuilding(self.iEnthusiasm, 1)

				sDesc = CivInfo.getDescription()
				sShort = CivInfo.getShortDescription(0)
				sAdj = CivInfo.getAdjective(0)
				sFlag = pNewPlayer.getFlagDecal()
				
				sDesc = pCity1.getName() + " Rebels"
				sAdj = sAdj + " Rebel"
				sShort = pCity1.getName()
				sFlag = "Art/Interface/TeamColor/rebel_" + str(iNewCiv) + ".dds"
				
				pNewPlayer.setCivName(sDesc, sShort, sAdj)								## 			Set the name and flag of the new civ to rebels; if it meets the requirements for full civ, it will turn there at the next civic change, irrespective of whether dynamic names/flags are on
				pNewPlayer.setFlagDecal(sFlag, true)
				pNewPlayer.setWhiteFlag(true)
				
				if gc.getCivilizationInfo(pNewPlayer.getCivilizationType()) != -1:
					sButton = gc.getCivilizationInfo(pNewPlayer.getCivilizationType()).getButton()
				else:
					sButton = gc.getBuildingInfo(self.iSubjugation).getButton()
				for iPlayerX in xrange(gc.getMAX_PLAYERS()):
					pPlayerX = gc.getPlayer(iPlayerX)
					if pPlayerX.isHuman() and pPlayerX.canContact(iPlayer):
						CyInterface().addMessage(iPlayerX,True,gc.getEVENT_MESSAGE_TIME(),CyTranslator().getText("TXT_KEY_START_REVOLUTION",(pCity1.getName(),CivInfo.getDescription(),)),"",2, sButton, gc.getInfoTypeForString("COLOR_NEGATIVE_TEXT"), pCity.getX(), pCity.getY(), True, True)
		else:	
			pNewPlayer = gc.getPlayer(iNewPlayer)
			if CyGame().isOption(GameOptionTypes.GAMEOPTION_NO_BARBARIANS) and pNewPlayer.isBarbarian(): return
			pNewTeam = gc.getTeam(pNewPlayer.getTeam())
			if not pNewTeam.isAlive():
				for iTech in xrange(gc.getNumTechInfos()):
					if pNewTeam.isHasTech(iTech): continue
					if pTeam.isHasTech(iTech):
						pNewTeam.setHasTech(iTech, True, iNewPlayer, False, False)
			iCiv = pNewPlayer.getCivilizationType()
			CivInfo = gc.getCivilizationInfo(iCiv)			
			if gc.getCivilizationInfo(pNewPlayer.getCivilizationType()) != -1:
				sButton = gc.getCivilizationInfo(pNewPlayer.getCivilizationType()).getButton()
			else:
				sButton = gc.getBuildingInfo(self.iSubjugation).getButton()
			pCityPlot = pCity.plot()
			pCity1 = pCityPlot.getPlotCity()
			for iPlayerX in xrange(gc.getMAX_PLAYERS()):
				pPlayerX = gc.getPlayer(iPlayerX)
				if pPlayerX.isHuman() and pPlayerX.canContact(iPlayer):
					CyInterface().addMessage(iPlayerX,True,gc.getEVENT_MESSAGE_TIME(),CyTranslator().getText("TXT_KEY_START_REVOLUTION",(pCity1.getName(),CivInfo.getDescription(),)),"",2, sButton, gc.getInfoTypeForString("COLOR_NEGATIVE_TEXT"), pCity.getX(), pCity.getY(), True, True)
			if bCanNew == False: 
				self.doRevolutions(pCity, iPlayer, iNewPlayer)

		lRevolvingCities = []

		(loopCity, iter) = pPlayer.firstCity(False)
		while(loopCity):
			# Cities from other continents should start uprising separately in the future
			# if pCity.getArea() != loopCity.getArea():
			# 	(loopCity, iter) = pPlayer.nextCity(iter, False)
			# 	continue

			iGlobalModifer = pPlayer.getRevModifier()			
			iRevolution = self.countRevolution(loopCity, iPlayer, iGlobalModifer)
			if iRevolution >= self.iSafeZone:
				iTotalCulture = 0
				for iPlayerX in xrange(gc.getMAX_PLAYERS()):
					iTotalCulture += loopCity.getCulture(iPlayerX)
				iCultureModifier = gc.getDefineINT("SEPARATISM_NATIONALITY_TIMES_100") * loopCity.getCulture(iNewPlayer) / (iTotalCulture + 1)
				iRevolution += iCultureModifier
				iDistanceModifier = min(abs(loopCity.getX() - pCity.getX()), abs(loopCity.getY() - pCity.getY()))
				iRevolution -= self.iDistance * iDistanceModifier
				iRevolution *= 5
				if (bCanFree or bCanOld) and (iCultureModifier < 3):
					iRevolution = 0
					# If we're returning to the previous owner or bringing back an old civ, cities with under 5% of relevant culture won't join
				if CyGame().getSorenRandNum(self.iMaxZone, "Revolution") < iRevolution:
					for iPlayerX in xrange(gc.getMAX_PLAYERS()):
						if pPlayerX.isHuman():
							CyInterface().addMessage(iPlayerX,True,10,CyTranslator().getText("TXT_KEY_JOIN_REVOLUTION",(loopCity.getName(),)),"",0, "", -1, -1, -1, True, True)
					lRevolvingCities.append(loopCity.getID())
			(loopCity, iter) = pPlayer.nextCity(iter, False)

		for iCityID in lRevolvingCities:
			loopCity = pPlayer.getCity(iCityID)
			loopCityPlot = loopCity.plot()
			self.doRevolutions(loopCity, iPlayer, iNewPlayer)
			if bCanOld == False and bCanNew == True:
				loopCity1 = loopCityPlot.getPlotCity()
				loopCity1.setNumRealBuilding(self.iEnthusiasm, 1)

	def doRevolutions(self, pCity, iOldPlayer, iNewPlayer):
		pPlayer = gc.getPlayer(iNewPlayer)
		pOldPlayer = gc.getPlayer(iOldPlayer)
		pTeam = gc.getTeam(pPlayer.getTeam())
		pNewTeam = gc.getTeam(pPlayer.getTeam())
		bCameBack = false

		if pPlayer.getNumCities() < 1:
			if not pPlayer.isBarbarian(): 
				bCameBack = true
				pPlayer.killAllDeals()
				for i in xrange(gc.getMAX_CIV_TEAMS()):
					pXTeam = gc.getTeam(i)
					if pNewTeam.isAtWar(i) and not pXTeam.isBarbarian():
						pNewTeam.makePeace(i)
				pPlayer.AI_changeMemoryCount(iOldPlayer, gc.getInfoTypeForString("MEMORY_EVENT_BAD_TO_US"), 3)
				pOldPlayer.AI_changeMemoryCount(iNewPlayer, gc.getInfoTypeForString("MEMORY_EVENT_BAD_TO_US"), 3)
			
		pCityPlot = pCity.plot()
		pCity1 = pCityPlot.getPlotCity()
		iCityPop = pCity1.getPopulation()
		szCityName = pCity.getName()
		iDefenders = CyGame().getSorenRandNum(iCityPop, "Defenders") + self.iNewDefenders
		lUnits = []
		for i in xrange(pCityPlot.getNumUnits()):
			pUnit = pCityPlot.getUnit(i)
			iOwner = pUnit.getOwner()
			if iOwner == -1: continue
			lUnits.append([pUnit.getID(), iOwner])

		iCulture = pCity.getCulture(iOldPlayer)
		iCultureTransfer = self.iCultureXfer * iCulture / 100
		pCity.changeCulture(iNewPlayer, iCultureTransfer, True)
		pCity.changeCulture(iOldPlayer, -iCultureTransfer, True)

		iPlotCulture = pCityPlot.getCulture(iOldPlayer)
		iPlotCultureTransfer = self.iCultureXfer * iPlotCulture / 100
		pCityPlot.changeCulture(iNewPlayer, iPlotCultureTransfer, True)
		pCityPlot.changeCulture(iOldPlayer, -iPlotCultureTransfer, True)
		for x in range(-1,2):
			for y in range(-1,2):
				if (x != 0) or (y != 0):
					if CyMap().isPlot(pCity.getX() + x, pCity.getY() + y):
						pIterPlot = CyMap().plot(pCity.getX() + x, pCity.getY() + y)
						iIterPlotCulture = pIterPlot.getCulture(iOldPlayer)
						iPlotCultureTransfer = self.iCultureXfer * iIterPlotCulture / 100
						pIterPlot.changeCulture(iNewPlayer, iPlotCultureTransfer, True)
						pIterPlot.changeCulture(iOldPlayer, -iPlotCultureTransfer, True)
		for x in range(-1,2):
			if CyMap().isPlot(pCity.getX() + x, pCity.getY() + 2):
				pIterPlot = CyMap().plot(pCity.getX() + x, pCity.getY() + 2)
				iIterPlotCulture = pIterPlot.getCulture(iOldPlayer)
				iPlotCultureTransfer = self.iCultureXfer * iIterPlotCulture / 200
				pIterPlot.changeCulture(iNewPlayer, iPlotCultureTransfer, True)
				pIterPlot.changeCulture(iOldPlayer, -iPlotCultureTransfer, True)			
			if CyMap().isPlot(pCity.getX() + x, pCity.getY() - 2):
				pIterPlot = CyMap().plot(pCity.getX() + x, pCity.getY() - 2)
				iIterPlotCulture = pIterPlot.getCulture(iOldPlayer)
				iPlotCultureTransfer = self.iCultureXfer * iIterPlotCulture / 200
				pIterPlot.changeCulture(iNewPlayer, iPlotCultureTransfer, True)
				pIterPlot.changeCulture(iOldPlayer, -iPlotCultureTransfer, True)
		for y in range(-1,2):
			if CyMap().isPlot(pCity.getX() + 2, pCity.getY() + y):
				pIterPlot = CyMap().plot(pCity.getX() + 2, pCity.getY() + y)
				iIterPlotCulture = pIterPlot.getCulture(iOldPlayer)
				iPlotCultureTransfer = self.iCultureXfer * iIterPlotCulture / 200
				pIterPlot.changeCulture(iNewPlayer, iPlotCultureTransfer, True)
				pIterPlot.changeCulture(iOldPlayer, -iPlotCultureTransfer, True)			
			if CyMap().isPlot(pCity.getX() - 2, pCity.getY() + y):
				pIterPlot = CyMap().plot(pCity.getX() - 2, pCity.getY() + y)
				iIterPlotCulture = pIterPlot.getCulture(iOldPlayer)
				iPlotCultureTransfer = self.iCultureXfer * iIterPlotCulture / 200
				pIterPlot.changeCulture(iNewPlayer, iPlotCultureTransfer, True)
				pIterPlot.changeCulture(iOldPlayer, -iPlotCultureTransfer, True)
				
		pPlayer.acquireCity(pCity, False, False)
		pCity1 = pCityPlot.getPlotCity()
		if pPlayer.getNumCities() == 1 and not pPlayer.isBarbarian():
			pCity1.setNumRealBuilding(gc.getInfoTypeForString("BUILDING_PALACE"), 1)
		pCity1.setNumRealBuilding(self.iSubjugation, 1)
		pCity1.setNumRealBuilding(self.iRiots, 0)
		pCity1.setNumRealBuilding(self.iUnrest, 0)
		pOldCaptial = pOldPlayer.getCapitalCity()
		iTeam = pPlayer.getTeam()
		pTeam = gc.getTeam(iTeam)
		# Create a list of surrounding plots
		iMaxRadius = 3
		iMinRadius = 2
		surroundingPlots = []
		
		if bCameBack == true:
			if not pPlayer.isBarbarian(): 
				for iTech in xrange(gc.getNumTechInfos()):
					if pTeam.isHasTech(iTech): continue
					if pPlayer.canEverResearch(iTech):
						iCost = pTeam.getResearchCost(iTech)
						if gc.getTeam(iOldPlayer).isHasTech(iTech):
							pTeam.changeResearchProgress(iTech, iCost - pTeam.getResearchProgress(iTech), iNewPlayer)
							continue

		global gDistance
		if (len(gDistance) == 0):
			gDistance = [[0] * 11 for i in range(11)]
			for iX in range(11):
				for iY in range(11):
					if iX in [0, 1] and iY in [0, 1]:
						gDistance[iX][iY] = 1
					else:
						gDistance[iX][iY] = int((iX**2 + iY**2)**0.5 + (0.5**2 + 0.5**2)**0.5)

		pMap = gc.getMap()

		iCityPlotX = pCity1.getX()
		iCityPlotY = pCity1.getY()

		iRange = (2 * iMaxRadius) + 1

		for iRangeX in range(iRange):
			for iRangeY in range(iRange):
				iPlotX = iRangeX - iMaxRadius + iCityPlotX
				iPlotY = iRangeY - iMaxRadius + iCityPlotY

				iDistanceX = abs(iRangeX - iMaxRadius)
				iDistanceY = abs(iRangeY - iMaxRadius)
				iDistance = gDistance[iDistanceX][iDistanceY]

				# Find valid plots of appropriate distance
				if (pMap.isPlot(iPlotX, iPlotY) and (iMaxRadius >= iDistance) and (iDistance >= iMinRadius)):
					pPlot = pMap.plot(iPlotX, iPlotY)
					# Make sure it's not a city
					if (not pPlot.isCity()):
						# Only land and hill plots are valid for spawning rebels
						if (pPlot.isFlatlands() or pPlot.isHills()):
							# Don't spawn on tiles with non-barbarian units already on them
							iNumUnits = pPlot.getNumUnits()
							bIsPlotFree = True
							if (iNumUnits > 0):
								for iUnit in range(iNumUnits):
									pUnit = pPlot.getUnit(iUnit)
									if (pUnit.getOwner() != iOldPlayer):
										bIsPlotFree = False
										break
							# If the plot is free then add it to the list
							if bIsPlotFree:
								surroundingPlots.append([iPlotX, iPlotY])

		# If there are no unoccupied tiles around the city then we move the units to owner's capital
		if (len(surroundingPlots) == 0):
			pOldPlot = pOldCaptial.plot()
			iSpawnPlotX = pOldPlot.getX()
			iSpawnPlotY = pOldPlot.getY()
		else:
			iRandPos = gc.getGame().getSorenRandNum(len(surroundingPlots), "Evacuation plot")
			(iSpawnPlotX, iSpawnPlotY) = surroundingPlots[iRandPos]
		
		for i in lUnits:
			pUnit = gc.getPlayer(i[1]).getUnit(i[0])
			if pUnit.isNone(): continue
			pUnit.setXY(iSpawnPlotX, iSpawnPlotY,False,True,False)
		if pPlayer.isBarbarian():
			newUnit = pOldPlayer.getCapitalCity().getConscriptUnit()
			if newUnit == -1:
				newUnit = pCityPlot.getPlotCity().getConscriptUnit()
			dnewUnit = pPlayer.getUnit(newUnit)
		else:		
			newUnit = pCityPlot.getPlotCity().getConscriptUnit()
			dnewUnit = pPlayer.getUnit(newUnit)
		if (pCityPlot.getPlotCity().getConscriptUnit() == UnitTypes.NO_UNIT):
			print "SEPARATIST UNIT ERROR, NO CONSCRIPT UNIT"
		elif newUnit == -1:
			print "SEPARATIST UNIT ERROR, WRONG UNIT CLASS"
		else:
			if pPlayer and newUnit and iCityPlotX and iCityPlotY:
				pCity1 = pCityPlot.getPlotCity()
				i = 0
				if iDefenders > 0:
					while i < iDefenders:
						pDefender = pPlayer.initUnit(newUnit, pCity1.getX(), pCity1.getY(), UnitAITypes.NO_UNITAI, DirectionTypes.NO_DIRECTION)
						i += 1
					pCity1.changeConscriptAngerTimer(-pCity1.getConscriptAngerTimer())
			else: 
				print "Unexpected C++ thingie would be here"

		# for iTeamX in xrange(gc.getMAX_CIV_TEAMS()):
			# if pTeam.getWarWeariness(iTeamX) > 0:
				# pTeam.setWarWeariness(iTeamX, 0) 
		
		## 			The war weariness of the civ that just had a major revolt set to 0 to prevent death spirals		

		if not pOldPlayer.isHuman():
			if pOldPlayer.getPower() > pPlayer.getPower() * 1.2:
				gc.getTeam(pOldPlayer.getTeam()).declareWar(pPlayer.getTeam(), false, WarPlanTypes.WARPLAN_LIMITED) ## 			If AI is reasonably sure it can conquer the rebel cities back, it will declare war

	def interfaceScreen(self):
		screen = CyGInterfaceScreen("RevolutionTracker", CvScreenEnums.REVOLUTION_SCREEN)
		self.nMargin = 10
		self.textMargin = 10
		self.nScreenWidth = screen.getXResolution() - 50
		self.nTableWidth = self.nScreenWidth - 40
		self.nScreenHeight = screen.getYResolution() - 300
		self.nTableHeight = self.nScreenHeight - 150
		self.modHeight = 175
		screen.setRenderInterfaceOnly(True)
		screen.setDimensions(screen.getXResolution()/2 - self.nScreenWidth/2, 100, self.nScreenWidth, self.nScreenHeight)
		screen.showScreen(PopupStates.POPUPSTATE_IMMEDIATE, False)
	
		#screen.addPanel( "RevolutionTrackerBG", u"", u"", True, False, 0, 0, self.nScreenWidth, self.nScreenHeight, PanelStyles.PANEL_STYLE_MAIN )
		screen.addDDSGFC( "RevolutionTrackerBGPic", CyArtFileMgr().getInterfaceArtInfo("MAINMENU_SLIDESHOW_LOAD").getPath(), 0, 0, self.nScreenWidth, self.nScreenHeight, WidgetTypes.WIDGET_GENERAL, -1, -1)
		
		# Top Panel
		screen.addPanel("RevolutionTrackerTop", u"", u"", True, False, 0, 0, self.nScreenWidth, 55, PanelStyles.PANEL_STYLE_TOPBAR)
		
		# Bottom Panel
		screen.addPanel("RevolutionTrackerBottom", u"", u"", True, False, 0, self.nScreenHeight - 55, self.nScreenWidth, 55, PanelStyles.PANEL_STYLE_BOTTOMBAR)
		
		screen.setText("RevolutionExit", "Background", u"<font=4b>" + CyTranslator().getText("TXT_KEY_PEDIA_SCREEN_EXIT", ()).upper() + "</font>", CvUtil.FONT_RIGHT_JUSTIFY, self.nScreenWidth - 25, self.nScreenHeight - 35, -0.1, FontTypes.TITLE_FONT, WidgetTypes.WIDGET_CLOSE_SCREEN, -1, -1 )
		screen.setText("RevolutionHeader", "Background", u"<font=4b>" + CyTranslator().getText("TXT_KEY_REVOLUTION_HEADER", ()) + "</font>", CvUtil.FONT_CENTER_JUSTIFY, self.nScreenWidth/2, 10, -0.1, FontTypes.TITLE_FONT, WidgetTypes.WIDGET_GENERAL, -1, -1)

		iColumns = 14
		screen.addTableControlGFC( "RevolutionTable", iColumns + 1, 20, 60, self.nTableWidth, self.nTableHeight - self.modHeight - self.nMargin, True, False, 24, 24, TableStyles.TABLE_STYLE_STANDARD )
		iWidth = self.nTableWidth/(iColumns + 2)
		screen.setTableColumnHeader( "RevolutionTable", 0, "<font=2>" + CyTranslator().getText("TXT_KEY_DOMESTIC_ADVISOR_NAME", ()) + "</font>", self.nTableWidth - iColumns * iWidth)
		screen.setTableColumnHeader( "RevolutionTable", 1, "<font=2>" + CyTranslator().getText("[ICON_UNHAPPY]", ()) + "</font>", iWidth)
		screen.setTableColumnHeader( "RevolutionTable", 2, "<font=2>" + CyTranslator().getText("[ICON_UNHEALTHY]", ()) + "</font>", iWidth)
		screen.setTableColumnHeader( "RevolutionTable", 3, "<font=2>" + CyTranslator().getText("[ICON_RELIGION]", ()) + "</font>", iWidth)
		screen.setTableColumnHeader( "RevolutionTable", 4, "<font=2>" + CyTranslator().getText("[ICON_CULTURE]", ()) + "</font>", iWidth)
		screen.setTableColumnHeader( "RevolutionTable", 5, "<font=2>" + CyTranslator().getText("[ICON_OCCUPATION]", ()) + "</font>", iWidth)
		screen.setTableColumnHeader( "RevolutionTable", 6, "<font=2>" + CyTranslator().getText("[ICON_DEFENSE]", ()) + "</font>", iWidth)
		screen.setTableColumnHeader( "RevolutionTable", 7, "<font=2>" + CyTranslator().getText("[ICON_ANGRYPOP]", ()) + "</font>", iWidth)
		screen.setTableColumnHeader( "RevolutionTable", 8, "<font=2>" + CyTranslator().getText("[ICON_ESPIONAGE]", ()) + "</font>", iWidth)
		screen.setTableColumnHeader( "RevolutionTable", 9, "<font=2>" + CyTranslator().getText("TXT_KEY_PEDIA_CATEGORY_CIVIC", ()) + "</font>", iWidth)
		screen.setTableColumnHeader( "RevolutionTable", 10, "<font=2>" + CyTranslator().getText("TXT_KEY_PEDIA_CATEGORY_BUILDING", ()) + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_POS_CHAR)) + "</font>", iWidth)
		screen.setTableColumnHeader( "RevolutionTable", 11, "<font=2>" + CyTranslator().getText("TXT_KEY_PEDIA_CATEGORY_BUILDING", ()) + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_NEG_CHAR)) + "</font>", iWidth)
		screen.setTableColumnHeader( "RevolutionTable", 12, "<font=2>" + CyTranslator().getText("TXT_KEY_REVOLUTION_TOTAL", ()) + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_POS_CHAR)) + "</font>", iWidth)
		screen.setTableColumnHeader( "RevolutionTable", 13, "<font=2>" + CyTranslator().getText("TXT_KEY_REVOLUTION_TOTAL", ()) + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_NEG_CHAR)) + "</font>", iWidth)
		screen.setTableColumnHeader( "RevolutionTable", 14, "<font=2>" + CyTranslator().getText("TXT_KEY_REVOLUTION_TOTAL", ()) + "</font>", iWidth)
		screen.enableSort( "RevolutionTable" )
		screen.setStyle("RevolutionTable", "Table_StandardCiv_Style")

		iPlayer = CyGame().getActivePlayer()
		pPlayer = gc.getPlayer(iPlayer)
		iCivilization = pPlayer.getCivilizationType()
		iHandicap = pPlayer.getHandicapType()
		iModifier = 100 - gc.getHandicapInfo(iHandicap).getAIBarbarianCombatModifier() + gc.getHandicapInfo(iHandicap).getBarbarianCombatModifier()
		iGlobalModifer = pPlayer.getRevModifier()
		(pCity, iter) = pPlayer.firstCity(False)
		while(pCity):
			iRow = screen.appendTableRow("RevolutionTable")
			self.iTotal = 0
			sName = pCity.getName()
			sButton = gc.getCivilizationInfo(iCivilization).getButton()
			if pCity.getNumBuilding(self.iRiots) > 0:
				sName += " " + CyTranslator().getText("[COLOR_NEGATIVE_TEXT]", ()) + "(" + gc.getBuildingInfo(self.iRiots).getDescription() + ")</color>"
				sButton = gc.getBuildingInfo(self.iRiots).getButton()
			elif pCity.getNumBuilding(self.iUnrest) > 0:
				sName += " " + CyTranslator().getText("[COLOR_WARNING_TEXT]", ()) + "(" + gc.getBuildingInfo(self.iUnrest).getDescription() + ")</color>"
				sButton = gc.getBuildingInfo(self.iUnrest).getButton()
			screen.setTableText("RevolutionTable", 0, iRow, sName, sButton, WidgetTypes.WIDGET_ZOOM_CITY, pCity.getOwner(), pCity.getID(), CvUtil.FONT_LEFT_JUSTIFY)
			sText = self.addTotal(pCity.getCitySeparatismHappy())
			screen.setTableInt("RevolutionTable", 1, iRow, sText, "", WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)
			sText = self.addTotal(pCity.getCitySeparatismHealth())
			screen.setTableInt("RevolutionTable", 2, iRow, sText, "", WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)
			sText = self.addTotal(pCity.getCitySeparatismReligion())
			screen.setTableInt("RevolutionTable", 3, iRow, sText, "", WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)
			sText = self.addTotal(pCity.getCitySeparatismNationality())
			screen.setTableInt("RevolutionTable", 4, iRow, sText, "", WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)
			sText = self.addTotal(pCity.getCitySeparatismOccupation())
			screen.setTableInt("RevolutionTable", 5, iRow, sText, "", WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)
			sText = self.addTotal(pCity.getCitySeparatismDefenders())
			screen.setTableInt("RevolutionTable", 6, iRow, sText, "", WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)
			sText = self.addTotal(pCity.getCitySeparatismPopulation())
			screen.setTableInt("RevolutionTable", 7, iRow, sText, "", WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)
			sText = self.addTotal(pCity.getCitySeparatismEspionage())
			screen.setTableInt("RevolutionTable", 8, iRow, sText, "", WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)
			sText = self.addTotal(pCity.getCitySeparatismCivics())
			screen.setTableInt("RevolutionTable", 9, iRow, sText, "", WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)
			sText = self.addTotal(pCity.getCitySeparatismBuildingsPositive())
			screen.setTableInt("RevolutionTable", 10, iRow, sText, "", WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)
			sText = self.addTotal(pCity.getCitySeparatismBuildingsNegative())
			screen.setTableInt("RevolutionTable", 11, iRow, sText, "", WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)
			sText = self.addTotal(pCity.getCitySeparatismPositives())
			screen.setTableInt("RevolutionTable", 12, iRow, sText, "", WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)
			sText = self.addTotal(pCity.getCitySeparatismNegatives())
			screen.setTableInt("RevolutionTable", 13, iRow, sText, "", WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)
			sColor = CyTranslator().getText("[COLOR_YELLOW]", ())
			if self.iTotal < self.iSafeZone:
				sColor = CyTranslator().getText("[COLOR_POSITIVE_TEXT]", ())
			elif self.iTotal >= self.iDangerZone:
				sColor = CyTranslator().getText("[COLOR_NEGATIVE_TEXT]", ())
			sText = "<font=3>" + sColor + str(self.countRevolution(pCity, iPlayer, iGlobalModifer)) + "</color></font>"
			screen.setTableInt("RevolutionTable", 14, iRow, sText, "", WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)
			(pCity, iter) = pPlayer.nextCity(iter, False)
		
		screen.addPanel( "GlobalModifiers", u"", u"", True, False, 20, self.nTableHeight + 60 - self.modHeight, (self.nTableWidth/2) - (self.nMargin*2), self.modHeight, PanelStyles.PANEL_STYLE_MAIN )
		if iGlobalModifer < 0:
			sText1 = u"<font=3>" + CyTranslator().getText("TXT_KEY_SEPARATISM_GLOBAL_NEG", (iGlobalModifer,)) + "</font>"
		else:	
			sText1 = u"<font=3>" + CyTranslator().getText("TXT_KEY_SEPARATISM_GLOBAL", (iGlobalModifer,)) + "</font>"
		if pPlayer.getRevModifierScore() != 0:
			sText1 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + CyTranslator().getText("TXT_KEY_SEPARATISM_GLOBAL_DOMINATION", (pPlayer.getRevModifierScore(),)) + "</font>"
		if pPlayer.getRevModifierPower() != 0:
			sText1 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + CyTranslator().getText("TXT_KEY_SEPARATISM_GLOBAL_MILITARISM", (pPlayer.getRevModifierPower(),)) + "</font>"
		if pPlayer.getRevModifierWarExhaustion() != 0:
			sText1 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + CyTranslator().getText("TXT_KEY_SEPARATISM_GLOBAL_WE", (pPlayer.getRevModifierWarExhaustion(),)) + "</font>"
		if pPlayer.getRevModifierEndOfHistory() != 0:
			if pPlayer.getRevModifierScore() != 0:
				sText1 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + CyTranslator().getText("TXT_KEY_SEPARATISM_GLOBAL_EOH", (pPlayer.getRevModifierEndOfHistory(),)) + "</font>"
			else:
				sText1 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + CyTranslator().getText("TXT_KEY_SEPARATISM_GLOBAL_EOH_OTHER", (pPlayer.getRevModifierEndOfHistory(),)) + "</font>"
				
		screen.addMultilineText( "GlobalModifiersTitle", sText1, 20 + self.textMargin, self.nTableHeight + 60 - self.modHeight + self.textMargin, (self.nTableWidth/2) - (self.nMargin*2), self.modHeight, WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)

		screen.addPanel( "EraModifiers", u"", u"", True, False, 20 + (self.nTableWidth/2) + (self.nMargin*2), self.nTableHeight + 60 - self.modHeight, (self.nTableWidth/2) - (self.nMargin*2), self.modHeight, PanelStyles.PANEL_STYLE_MAIN )
		sText2 = str()
		if CyGame().getSeparatismEra() == 0:
			sText2 = u"<font=3>" + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_SOVEREIGNTY1", ()) + "</font>"
			sText2 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + "-50%" + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_CHAR)) + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_FROM_CULTURE", ()) + "</font>"
			sText2 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + "-50%" + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_CHAR)) + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_FROM_RELIGION", ()) + "</font>"
			sText2 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + str(self.iUnit*2) + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_CHAR)) + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_FROM_UNITS", ()) + "</font>"
		elif CyGame().getSeparatismEra() == 1:
			sText2 = u"<font=3>" + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_SOVEREIGNTY2", ()) + "</font>"
			sText2 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + "-50%" + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_CHAR)) + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_FROM_RELIGION", ()) + "</font>"
			sText2 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + str(self.iUnit*2) + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_CHAR)) + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_FROM_UNITS", ()) + "</font>"
		elif CyGame().getSeparatismEra() == 2:
			sText2 = u"<font=3>" + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_SOVEREIGNTY3", ()) + "</font>"
			sText2 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + str(self.iUnit*2) + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_CHAR)) + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_FROM_UNITS", ()) + "</font>"
		elif CyGame().getSeparatismEra() == 3:
			sText2 = u"<font=3>" + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_SOVEREIGNTY4", ()) + "</font>"
			sText2 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + str(self.iUnit) + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_CHAR)) + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_FROM_UNITS", ()) + "</font>"
		elif CyGame().getSeparatismEra() == 4:
			sText2 = u"<font=3>" + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_SOVEREIGNTY5", ()) + "</font>"
			sText2 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + "+50%" + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_CHAR)) + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_FROM_CULTURE", ()) + "</font>"
			sText2 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + "-50%" + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_CHAR)) + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_FROM_RELIGION", ()) + "</font>"
			sText2 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + str(self.iUnit) + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_CHAR)) + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_FROM_UNITS", ()) + "</font>"
			sText2 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + "+100%" + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_CHAR)) + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_FROM_LANDMASS", ()) + "</font>"
		elif CyGame().getSeparatismEra() == 5:
			sText2 = u"<font=3>" + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_SOVEREIGNTY6", ()) + "</font>"
			sText2 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + str(self.iUnit) + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_CHAR)) + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_FROM_UNITS", ()) + "</font>"
			sText2 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + "-50%" + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_CHAR)) + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_FROM_RELIGION", ()) + "</font>"
			sText2 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + "-50%" + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_CHAR)) + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_FROM_UNHAPPINESS", ()) + "</font>"
			sText2 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + "+100%" + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_CHAR)) + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_FROM_LANDMASS", ()) + "</font>"
		else:
			sText2 = u"<font=3>" + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_SOVEREIGNTY7", ()) + "</font>"
			sText2 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + "-50%" + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_CHAR)) + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_FROM_CULTURE", ()) + "</font>"
			sText2 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + "-50%" + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_CHAR)) + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_FROM_RELIGION", ()) + "</font>"
			sText2 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + str(self.iUnit) + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_CHAR)) + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_FROM_UNITS", ()) + "</font>"
			sText2 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + "-50%" + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_CHAR)) + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_FROM_UNHAPPINESS", ()) + "</font>"
			sText2 += u"<font=2>" + "\n" + CyTranslator().getText("[ICON_BULLET]", ()) + "+100%" + u" %c" %(CyGame().getSymbolID(FontSymbols.SEPARATISM_CHAR)) + CyTranslator().getText("TXT_KEY_SEPARATISM_ADVISOR_FROM_LANDMASS", ()) + "</font>"
			
		screen.addMultilineText( "EraModifiersTitle", sText2, 20 + (self.nTableWidth/2) + (self.nMargin*2) + self.textMargin, self.nTableHeight + 60 - self.modHeight + self.textMargin, (self.nTableWidth/2) - (self.nMargin*2), self.modHeight, WidgetTypes.WIDGET_GENERAL, -1, -1, CvUtil.FONT_LEFT_JUSTIFY)
	
	def addTotal(self, iCount):
		self.iTotal += iCount
		sColor = ""
		if iCount < 0:
			sColor = CyTranslator().getText("[COLOR_POSITIVE_TEXT]", ())
		elif iCount > 0:
			sColor = CyTranslator().getText("[COLOR_NEGATIVE_TEXT]", ())
		return "<font=3>" + sColor + str(iCount) + "</color></font>"
		
	def handleInput (self, inputClass):
		if ( inputClass.getNotifyCode() == NotifyCode.NOTIFY_LISTBOX_ITEM_SELECTED ):
			if (inputClass.getMouseX() == 0):
				screen = CyGInterfaceScreen("RevolutionTracker", CvScreenEnums.REVOLUTION_SCREEN)
				screen.hideScreen()				
				CyInterface().selectCity(gc.getPlayer(inputClass.getData1()).getCity(inputClass.getData2()), true);
				popupInfo = CyPopupInfo()
				popupInfo.setButtonPopupType(ButtonPopupTypes.BUTTONPOPUP_PYTHON_SCREEN)
				popupInfo.setText(u"showRevolutionTracker")
				popupInfo.addPopup(inputClass.getData1())
		return 0

	def update(self, fDelta):
		return 1
		
	def getNewID(self):
		for iPlayerX in xrange(gc.getMAX_CIV_PLAYERS()):
			pPlayerX = gc.getPlayer(iPlayerX)
			if pPlayerX.isAlive(): continue
			if pPlayerX.isEverAlive(): continue
			else:
				return iPlayerX
		return -1