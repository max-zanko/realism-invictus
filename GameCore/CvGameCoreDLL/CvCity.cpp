// city.cpp

#include "CvGameCoreDLL.h"
#include "SelfMod.h"
#include "CvGlobals.h"
#include "CvCity.h"
#include "CvArea.h"
#include "CvGameAI.h"
#include "CvMap.h"
#include "CvPlot.h"
#include "CvTeamAI.h"
#include "CvGameCoreUtils.h"
#include "CvPlayerAI.h"
#include "CvUnit.h"
#include "CvInfos.h"
#include "CvRandom.h"
#include "CvArtFileMgr.h"
#include "CvPopupInfo.h"
#include "CyCity.h"
#include "CyArgsList.h"
#include "FProfiler.h"
#include "CvGameTextMgr.h"
// interfaces used
#include "CvDLLEngineIFaceBase.h"
#include "CvDLLPythonIFaceBase.h"
#include "CvDLLEntityIFaceBase.h"
#include "CvDLLInterfaceIFaceBase.h"
#include "CvEventReporter.h"
// MOD - START - RI - New City Emphasis
#include "CvMessageControl.h"
#include "CvBugOptions.h"
// MOD - END - RI - New City Emphasis

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      10/02/09                                jdog5000      */
/*                                                                                              */
/* AI logging                                                                                   */
/************************************************************************************************/
#include "BetterBTSAI.h"
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/


// Public Functions...

CvCity::CvCity()
{
	m_aiSeaPlotYield = new int[NUM_YIELD_TYPES];
	m_aiRiverPlotYield = new int[NUM_YIELD_TYPES];
	// MOD - START - Negative Yield Acceptance
	m_aiActualBaseYieldRate = new int[NUM_YIELD_TYPES];
	// MOD - END - Negative Yield Acceptance
	m_aiBaseYieldRate = new int[NUM_YIELD_TYPES];
	m_aiYieldRateModifier = new int[NUM_YIELD_TYPES];
	m_aiPowerYieldRateModifier = new int[NUM_YIELD_TYPES];
	m_aiBonusYieldRateModifier = new int[NUM_YIELD_TYPES];
	m_aiTradeYield = new int[NUM_YIELD_TYPES];
	m_aiCorporationYield = new int[NUM_YIELD_TYPES];
	// MOD - START - Advanced Yield and Commerce Effects
	//m_aiExtraSpecialistYield = new int[NUM_YIELD_TYPES];
	m_aiSpecialistYield = new int[NUM_YIELD_TYPES];
	// MOD - END - Advanced Yield and Commerce Effects
	m_aiCommerceRate = new int[NUM_COMMERCE_TYPES];
	m_aiProductionToCommerceModifier = new int[NUM_COMMERCE_TYPES];
	m_aiBuildingCommerce = new int[NUM_COMMERCE_TYPES];
	m_aiSpecialistCommerce = new int[NUM_COMMERCE_TYPES];
	m_aiReligionCommerce = new int[NUM_COMMERCE_TYPES];
	m_aiCorporationCommerce = new int[NUM_COMMERCE_TYPES];
	m_aiCommerceRateModifier = new int[NUM_COMMERCE_TYPES];
	m_aiCommerceHappinessPer = new int[NUM_COMMERCE_TYPES];
	m_aiDomainFreeExperience = new int[NUM_DOMAIN_TYPES];
	m_aiDomainProductionModifier = new int[NUM_DOMAIN_TYPES];

	m_aiCulture = new int[MAX_PLAYERS];
	m_aiNumRevolts = new int[MAX_PLAYERS];
	m_abEverOwned = new bool[MAX_PLAYERS];
	m_abTradeRoute = new bool[MAX_PLAYERS];
	m_abRevealed = new bool[MAX_TEAMS];
	m_abEspionageVisibility = new bool[MAX_TEAMS];

	m_paiNoBonus = NULL;
	m_paiFreeBonus = NULL;
	m_paiNumBonuses = NULL;
	m_paiNumCorpProducedBonuses = NULL;
	m_paiProjectProduction = NULL;
	m_paiBuildingProduction = NULL;
	m_paiBuildingProductionTime = NULL;
	m_paiBuildingOriginalOwner = NULL;
	m_paiBuildingOriginalTime = NULL;
	m_paiBuildingOriginalTurn = NULL;
	// MOD - START - Building Replacement
	m_paiBuildingReplacementCount = NULL;
	// MOD - END - Building Replacement
	// MOD - START - Building Disablement
	m_paiBuildingDisablementCount = NULL;
	// MOD - END - Building Disablement
	m_paiUnitProduction = NULL;
	m_paiUnitProductionTime = NULL;
	m_paiGreatPeopleUnitRate = NULL;
	m_paiGreatPeopleUnitProgress = NULL;
	m_paiSpecialistCount = NULL;
	m_paiMaxSpecialistCount = NULL;
	m_paiForceSpecialistCount = NULL;
	m_paiFreeSpecialistCount = NULL;
	m_paiImprovementFreeSpecialists = NULL;
	m_paiReligionInfluence = NULL;
	// MOD - START - RI - Religion Rework
	m_paiReligionLocalZealModifier = NULL;
	m_paiReligionLocalDevotionModifier = NULL;
	m_paiReligionZealChange = NULL;
	m_paiReligionDevotionChange = NULL;
	m_paiReligionArrivalTurn = NULL;
	// MOD - END - RI - Religion Rework
	m_paiStateReligionHappiness = NULL;
	m_paiUnitCombatFreeExperience = NULL;
	m_paiFreePromotionCount = NULL;

	// MOD - START - Defense Modifiers
	m_paiUnitCombatDefenseModifier = NULL;
	m_paiUnitClassDefenseModifier = NULL;
	// MOD - END - Defense Modifiers

	// MOD - START - Building Heal Rate
	m_piDomainHealRate = NULL;
	m_piUnitClassHealRate = NULL;
	m_piUnitCombatHealRate = NULL;
	// MOD - END - Building Heal Rate

	m_paiNumRealBuilding = NULL;
	m_paiNumFreeBuilding = NULL;
	// MOD - START - Building Activation
	m_paiNumActiveBuilding = NULL;
	// MOD - END - Building Activation
	// MOD - START - City Messages
	m_paiNumActiveBuildingChange = NULL;
	// MOD - END - City Messages

	m_pabWorkingPlot = NULL;
	m_pabHasReligion = NULL;
	m_pabHasCorporation = NULL;

	m_paTradeCities = NULL;

	CvDLLEntity::createCityEntity(this);		// create and attach entity to city

	m_aiBaseYieldRank = new int[NUM_YIELD_TYPES];
	m_abBaseYieldRankValid = new bool[NUM_YIELD_TYPES];
	m_aiYieldRank = new int[NUM_YIELD_TYPES];
	m_abYieldRankValid = new bool[NUM_YIELD_TYPES];
	m_aiCommerceRank = new int[NUM_COMMERCE_TYPES];
	m_abCommerceRankValid = new bool[NUM_COMMERCE_TYPES];

	reset(0, NO_PLAYER, 0, 0, true);
}

CvCity::~CvCity()
{
	CvDLLEntity::removeEntity();			// remove entity from engine
	CvDLLEntity::destroyEntity();			// delete CvCityEntity and detach from us

	uninit();

	SAFE_DELETE_ARRAY(m_aiBaseYieldRank);
	SAFE_DELETE_ARRAY(m_abBaseYieldRankValid);
	SAFE_DELETE_ARRAY(m_aiYieldRank);
	SAFE_DELETE_ARRAY(m_abYieldRankValid);
	SAFE_DELETE_ARRAY(m_aiCommerceRank);
	SAFE_DELETE_ARRAY(m_abCommerceRankValid);

	SAFE_DELETE_ARRAY(m_aiSeaPlotYield);
	SAFE_DELETE_ARRAY(m_aiRiverPlotYield);
	// MOD - START - Negative Yield Acceptance
	SAFE_DELETE_ARRAY(m_aiActualBaseYieldRate);
	// MOD - END - Negative Yield Acceptance
	SAFE_DELETE_ARRAY(m_aiBaseYieldRate);
	SAFE_DELETE_ARRAY(m_aiYieldRateModifier);
	SAFE_DELETE_ARRAY(m_aiPowerYieldRateModifier);
	SAFE_DELETE_ARRAY(m_aiBonusYieldRateModifier);
	SAFE_DELETE_ARRAY(m_aiTradeYield);
	SAFE_DELETE_ARRAY(m_aiCorporationYield);
	// MOD - START - Advanced Yield and Commerce Effects
	//SAFE_DELETE_ARRAY(m_aiExtraSpecialistYield);
	SAFE_DELETE_ARRAY(m_aiSpecialistYield);
	// MOD - END - Advanced Yield and Commerce Effects
	SAFE_DELETE_ARRAY(m_aiCommerceRate);
	SAFE_DELETE_ARRAY(m_aiProductionToCommerceModifier);
	SAFE_DELETE_ARRAY(m_aiBuildingCommerce);
	SAFE_DELETE_ARRAY(m_aiSpecialistCommerce);
	SAFE_DELETE_ARRAY(m_aiReligionCommerce);
	SAFE_DELETE_ARRAY(m_aiCorporationCommerce);
	SAFE_DELETE_ARRAY(m_aiCommerceRateModifier);
	SAFE_DELETE_ARRAY(m_aiCommerceHappinessPer);
	SAFE_DELETE_ARRAY(m_aiDomainFreeExperience);
	SAFE_DELETE_ARRAY(m_aiDomainProductionModifier);
	SAFE_DELETE_ARRAY(m_aiCulture);
	SAFE_DELETE_ARRAY(m_aiNumRevolts);
	SAFE_DELETE_ARRAY(m_abEverOwned);
	SAFE_DELETE_ARRAY(m_abTradeRoute);
	SAFE_DELETE_ARRAY(m_abRevealed);
	SAFE_DELETE_ARRAY(m_abEspionageVisibility);
}


// MOD - START - Captured City Highest Culture Art (DPII 2008-07-28)
/*
void CvCity::init(int iID, PlayerTypes eOwner, int iX, int iY, bool bBumpUnits, bool bUpdatePlotGroups)
*/
void CvCity::init(int iID, PlayerTypes eOwner, PlayerTypes eHighestCulturePlayer, int iX, int iY, bool bBumpUnits, bool bUpdatePlotGroups)
// MOD - END - Captured City Highest Culture Art (DPII 2008-07-28)
{
	CvPlot* pAdjacentPlot;
	BuildingTypes eLoopBuilding;
	int iI;

	CvPlot* pPlot = GC.getMapINLINE().plotINLINE(iX, iY);
	CvPlayer& kOwner = GET_PLAYER(eOwner);

	//--------------------------------
	// Log this event
	if (GC.getLogging())
	{
		if (gDLL->getChtLvl() > 0)
		{
			TCHAR szOut[1024];
			sprintf(szOut, "Player %d City %d built at %d:%d\n", eOwner, iID, iX, iY);
			gDLL->messageControlLog(szOut);
		}
	}

	//--------------------------------
	// Init saved data
	reset(iID, eOwner, pPlot->getX_INLINE(), pPlot->getY_INLINE());

	// MOD - START - Captured City Highest Culture Art (DPII 2008-07-28)
	if ((eHighestCulturePlayer != NO_PLAYER) && (eHighestCulturePlayer != eOwner))
	{
		setArtStyleType(GET_PLAYER(eHighestCulturePlayer).getArtStyleType());
	}
	else
	{
		setArtStyleType(kOwner.getArtStyleType());
	}
	// MOD - END - Captured City Highest Culture Art (DPII 2008-07-28)

	//--------------------------------
	// Init non-saved data
	setupGraphical();

	//--------------------------------
	// Init other game data
	// MOD - START - City Name Preservation
	//setName(GET_PLAYER(getOwnerINLINE()).getNewCityName());
	CvWString szCityName = kOwner.getPlotCityName(pPlot);
	if (szCityName.empty())
	{
		// MOD - START - RI - Barbarian Regional City Names
		//szCityName = kOwner.getNewCityName();
		szCityName = kOwner.getNewCityName(kOwner.isBarbarian() ? pPlot->getBarbarianUnitArtStyle() : FORCED_UNIT_ARTSTYLE_NONE);
		// MOD - END - RI - Barbarian Regional City Names
	}
	setName(szCityName);
	// MOD - END - City Name Preservation

	setEverOwned(getOwnerINLINE(), true);

	updateCultureLevel(false);

	if (pPlot->getCulture(getOwnerINLINE()) < GC.getCachedINT(GD_FREE_CITY_CULTURE))
	{
		pPlot->setCulture(getOwnerINLINE(), GC.getCachedINT(GD_FREE_CITY_CULTURE), bBumpUnits, false);
	}
	pPlot->setOwner(getOwnerINLINE(), bBumpUnits, false);
	pPlot->setPlotCity(this);

	for (iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		pAdjacentPlot = plotDirection(getX_INLINE(), getY_INLINE(), ((DirectionTypes)iI));

		if (pAdjacentPlot != NULL)
		{
			if (pAdjacentPlot->getCulture(getOwnerINLINE()) < GC.getCachedINT(GD_FREE_CITY_ADJACENT_CULTURE))
			{
				pAdjacentPlot->setCulture(getOwnerINLINE(), GC.getCachedINT(GD_FREE_CITY_ADJACENT_CULTURE), bBumpUnits, false);
			}
			pAdjacentPlot->updateCulture(bBumpUnits, false, true);
		}
	}

	for (iI = 0; iI < MAX_TEAMS; iI++)
	{
		if (GET_TEAM(getTeam()).isVassal((TeamTypes)iI))
		{
			pPlot->changeAdjacentSight((TeamTypes)iI, GC.getCachedINT(GD_PLOT_VISIBILITY_RANGE), true, NULL, false);
		}
	}

	CyArgsList argsList;
	argsList.add(iX);
	argsList.add(iY);
	long lResult=0;
	gDLL->getPythonIFace()->callFunction(PYGameModule, "citiesDestroyFeatures", argsList.makeFunctionArgs(), &lResult);

	if (lResult == 1)
	{
		if (pPlot->getFeatureType() != NO_FEATURE)
		{
			pPlot->setFeatureType(NO_FEATURE);
		}
	}

	pPlot->setImprovementType(NO_IMPROVEMENT);
	pPlot->updateCityRoute(false);

	for (iI = 0; iI < MAX_TEAMS; iI++)
	{
		if (GET_TEAM((TeamTypes)iI).isAlive())
		{
			if (pPlot->isVisible(((TeamTypes)iI), false))
			{
				setRevealed(((TeamTypes)iI), true);
			}
		}
	}

	changeMilitaryHappinessUnits(pPlot->plotCount(PUF_isMilitaryHappiness));

	for (iI = 0; iI < NUM_COMMERCE_TYPES; iI++)
	{
		changeCommerceHappinessPer(((CommerceTypes)iI), GC.getCommerceInfo((CommerceTypes)iI).getInitialHappiness());
	}

	for (iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		if (GET_PLAYER(getOwnerINLINE()).isBuildingFree((BuildingTypes)iI))
		{
			setNumFreeBuilding(((BuildingTypes)iI), 1);
		}
	}

	area()->changeCitiesPerPlayer(getOwnerINLINE(), 1);

	GET_TEAM(getTeam()).changeNumCities(1);

	GC.getGameINLINE().changeNumCities(1);

	setGameTurnFounded(GC.getGameINLINE().getGameTurn());
	setGameTurnAcquired(GC.getGameINLINE().getGameTurn());

	changePopulation(GC.getCachedINT(GD_INITIAL_CITY_POPULATION) + GC.getEraInfo(GC.getGameINLINE().getStartEra()).getFreePopulation());

	changeAirUnitCapacity(GC.getCachedINT(GD_CITY_AIR_UNIT_CAPACITY));

	updateFreshWaterHealth();
	updateFeatureHealth();
	updateFeatureHappiness();
	updatePowerHealth();

	GET_PLAYER(getOwnerINLINE()).updateMaintenance();

	GC.getMapINLINE().updateWorkingCity();

	GC.getGameINLINE().AI_makeAssignWorkDirty();

	GET_PLAYER(getOwnerINLINE()).setFoundedFirstCity(true);

	if (GC.getGameINLINE().isFinalInitialized())
	{
		if (GET_PLAYER(getOwnerINLINE()).getNumCities() == 1)
		{
			for (iI = 0; iI < GC.getNumBuildingClassInfos(); iI++)
			{
				if (GC.getCivilizationInfo(getCivilizationType()).isCivilizationFreeBuildingClass(iI))
				{
					eLoopBuilding = ((BuildingTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(iI)));

					if (eLoopBuilding != NO_BUILDING)
					{
						setNumRealBuilding(eLoopBuilding, true);
					}
				}
			}

			if (!isHuman())
			{
				changeOverflowProduction(GC.getCachedINT(GD_INITIAL_AI_CITY_PRODUCTION), 0);
			}
		}
	}

	updateEspionageVisibility(false);

	if (bUpdatePlotGroups)
	{
		GC.getGameINLINE().updatePlotGroups();
	}

	AI_init();

	// MOD - START - RI - New City Emphasis
	// Turn on the "avoid" toggles chosen in the BUG options for cities acquired by the
	// active human player. Sent as the same net task the governor buttons send, so the
	// emphasize state stays synchronized in multiplayer.
	if (GC.getGameINLINE().isFinalInitialized())
	{
		if (isHuman() && (getOwnerINLINE() == GC.getGameINLINE().getActivePlayer()))
		{
			// MOD - START - RI - Avoid Epidemics Limit
			kOwner.syncAcceptableEpidemicPercent();
			// MOD - END - RI - Avoid Epidemics Limit
			for (iI = 0; iI < GC.getNumEmphasizeInfos(); iI++)
			{
				CvEmphasizeInfo& kEmphasize = GC.getEmphasizeInfo((EmphasizeTypes)iI);
				if ((kEmphasize.isAvoidUnhappy() && getBugOptionBOOL("CityScreen__NewCityAvoidUnhappy", false))
					|| (kEmphasize.isAvoidUnhealth() && getBugOptionBOOL("CityScreen__NewCityAvoidUnhealth", false))
					|| (kEmphasize.isAvoidEpidemics() && getBugOptionBOOL("CityScreen__NewCityAvoidEpidemics", false)))
				{
					CvMessageControl::getInstance().sendDoTask(getID(), TASK_SET_EMPHASIZE, iI, -1, true, false, false, false);
				}
			}
		}
	}
	// MOD - END - RI - New City Emphasis
}


void CvCity::uninit()
{
	SAFE_DELETE_ARRAY(m_paiNoBonus);
	SAFE_DELETE_ARRAY(m_paiFreeBonus);
	SAFE_DELETE_ARRAY(m_paiNumBonuses);
	SAFE_DELETE_ARRAY(m_paiNumCorpProducedBonuses);
	SAFE_DELETE_ARRAY(m_paiProjectProduction);
	SAFE_DELETE_ARRAY(m_paiBuildingProduction);
	SAFE_DELETE_ARRAY(m_paiBuildingProductionTime);
	SAFE_DELETE_ARRAY(m_paiBuildingOriginalOwner);
	SAFE_DELETE_ARRAY(m_paiBuildingOriginalTime);
	SAFE_DELETE_ARRAY(m_paiBuildingOriginalTurn);
	// MOD - START - Building Replacement
	SAFE_DELETE_ARRAY(m_paiBuildingReplacementCount);
	// MOD - END - Building Replacement
	// MOD - START - Building Disablement
	SAFE_DELETE_ARRAY(m_paiBuildingDisablementCount);
	// MOD - END - Building Disablement
	SAFE_DELETE_ARRAY(m_paiUnitProduction);
	SAFE_DELETE_ARRAY(m_paiUnitProductionTime);
	SAFE_DELETE_ARRAY(m_paiGreatPeopleUnitRate);
	SAFE_DELETE_ARRAY(m_paiGreatPeopleUnitProgress);
	SAFE_DELETE_ARRAY(m_paiSpecialistCount);
	SAFE_DELETE_ARRAY(m_paiMaxSpecialistCount);
	SAFE_DELETE_ARRAY(m_paiForceSpecialistCount);
	SAFE_DELETE_ARRAY(m_paiFreeSpecialistCount);
	SAFE_DELETE_ARRAY(m_paiImprovementFreeSpecialists);
	SAFE_DELETE_ARRAY(m_paiReligionInfluence);
	// MOD - START - RI - Religion Rework
	SAFE_DELETE_ARRAY(m_paiReligionLocalZealModifier);
	SAFE_DELETE_ARRAY(m_paiReligionLocalDevotionModifier);
	SAFE_DELETE_ARRAY(m_paiReligionZealChange);
	SAFE_DELETE_ARRAY(m_paiReligionDevotionChange);
	SAFE_DELETE_ARRAY(m_paiReligionArrivalTurn);
	// MOD - END - RI - Religion Rework
	SAFE_DELETE_ARRAY(m_paiStateReligionHappiness);
	SAFE_DELETE_ARRAY(m_paiUnitCombatFreeExperience);
	SAFE_DELETE_ARRAY(m_paiFreePromotionCount);
	// MOD - START - Defense Modifiers
	SAFE_DELETE_ARRAY(m_paiUnitCombatDefenseModifier);
	SAFE_DELETE_ARRAY(m_paiUnitClassDefenseModifier);
	// MOD - END - Defense Modifiers
	// MOD - START - Building Heal Rate
	SAFE_DELETE_ARRAY(m_piDomainHealRate);
	SAFE_DELETE_ARRAY(m_piUnitClassHealRate);
	SAFE_DELETE_ARRAY(m_piUnitCombatHealRate);
	// MOD - END - Building Heal Rate End
	SAFE_DELETE_ARRAY(m_paiNumRealBuilding);
	SAFE_DELETE_ARRAY(m_paiNumFreeBuilding);
	// MOD - START - Building Activation
	SAFE_DELETE_ARRAY(m_paiNumActiveBuilding);
	// MOD - END - Building Activation
	// MOD - START - City Messages
	SAFE_DELETE_ARRAY(m_paiNumActiveBuildingChange);
	// MOD - END - City Messages
	SAFE_DELETE_ARRAY(m_pabWorkingPlot);
	SAFE_DELETE_ARRAY(m_pabHasReligion);
	SAFE_DELETE_ARRAY(m_pabHasCorporation);

	SAFE_DELETE_ARRAY(m_paTradeCities);

	m_orderQueue.clear();
}

// FUNCTION: reset()
// Initializes data members that are serialized.
void CvCity::reset(int iID, PlayerTypes eOwner, int iX, int iY, bool bConstructorCall)
{
	int iI;

	//--------------------------------
	// Uninit class
	uninit();

	m_iID = iID;
	m_iX = iX;
	m_iY = iY;
	m_iRallyX = INVALID_PLOT_COORD;
	m_iRallyY = INVALID_PLOT_COORD;
	m_iGameTurnFounded = 0;
	m_iGameTurnAcquired = 0;
	m_iPopulation = 0;
	m_iHighestPopulation = 0;
	m_iWorkingPopulation = 0;
	m_iSpecialistPopulation = 0;
	m_iNumGreatPeople = 0;
	m_iBaseGreatPeopleRate = 0;
	m_iGreatPeopleRateModifier = 0;
	m_iGreatPeopleProgress = 0;
	m_iNumWorldWonders = 0;
	m_iNumTeamWonders = 0;
	m_iNumNationalWonders = 0;
	m_iNumBuildings = 0;
	m_iGovernmentCenterCount = 0;
	m_iMaintenance = 0;
	m_iMaintenanceModifier = 0;
	m_iWarWearinessModifier = 0;
	m_iConscriptAngerModifier = 0; // MOD - RI - Religion Rework
	// MOD - START - Wartime Conscription
	m_iWarConscript = 0;
	// MOD - END - Wartime Conscription
	m_iHurryAngerModifier = 0;
	m_iHealRate = 0;
	m_iEspionageHealthCounter = 0;
	m_iEspionageHappinessCounter = 0;
	m_iFreshWaterGoodHealth = 0;
	m_iFreshWaterBadHealth = 0;
	m_iFeatureGoodHealth = 0;
	m_iFeatureBadHealth = 0;
	m_iBuildingGoodHealth = 0;
	m_iBuildingBadHealth = 0;
	m_iPowerGoodHealth = 0;
	m_iPowerBadHealth = 0;
	m_iBonusGoodHealth = 0;
	m_iBonusBadHealth = 0;
	m_iHurryAngerTimer = 0;
	m_iConscriptAngerTimer = 0;
	m_iDefyResolutionAngerTimer = 0;
	m_iPersecutionAngerTimer = 0; // MOD - RI - Religion Rework
	m_iHappinessTimer = 0;
	m_iMilitaryHappinessUnits = 0;
	m_iBuildingGoodHappiness = 0;
	m_iBuildingBadHappiness = 0;
	m_iExtraBuildingGoodHappiness = 0;
	m_iExtraBuildingBadHappiness = 0;
	m_iExtraBuildingGoodHealth = 0;
	m_iExtraBuildingBadHealth = 0;
	m_iFeatureGoodHappiness = 0;
	m_iFeatureBadHappiness = 0;
	m_iBonusGoodHappiness = 0;
	m_iBonusBadHappiness = 0;
	m_iReligionGoodHappiness = 0;
	m_iReligionBadHappiness = 0;
	m_iExtraHappiness = 0;
	m_iExtraHealth = 0;
	m_iNoUnhappinessCount = 0;
	//m_iNoUnhealthyPopulationCount = 0;
	m_iUnhealthyPopulationModifier = 0; // K-Mod
	m_iEpidemicPopulationModifier = 0; 
	m_iBuildingOnlyHealthyCount = 0;
	m_iFood = 0;
	m_iFoodKept = 0;
	m_iMaxFoodKeptPercent = 0;
	m_iOverflowProduction = 0;
	m_iFeatureProduction = 0;
	m_iMilitaryProductionModifier = 0;
	m_iSpaceProductionModifier = 0;
	m_iExtraTradeRoutes = 0;
	m_iTradeRouteModifier = 0;
	m_iForeignTradeRouteModifier = 0;
	m_iBuildingDefense = 0;
	m_iBuildingNaturalDefense = 0;	
	m_iBuildingBombardDefense = 0;
	m_iFreeExperience = 0;
	// MOD - START - RI - Slavery in DLL
	m_iSlaveRebellionChance = 0;
	m_iSlaveRebellionModifier = 0;
	m_iPeasantRebellionChance = 0;
	// MOD - END - RI - Slavery in DLL
	m_iCurrAirlift = 0;
	m_iMaxAirlift = 0;
	m_iAirModifier = 0;
	m_iAirUnitCapacity = 0;
	m_iNukeModifier = 0;
	m_iFreeSpecialist = 0;
	m_iPowerCount = 0;
	m_iDirtyPowerCount = 0;
	m_iCleanPowerCount = 0;
	m_iDefenseDamage = 0;
	m_iLastDefenseDamage = 0;
	m_iOccupationTimer = 0;
	m_iCultureUpdateTimer = 0;
	m_iCitySizeBoost = 0;
	m_iSpecialistFreeExperience = 0;
	m_iEspionageDefenseModifier = 0;
	// MOD - START - Fresh Water Aquifers
	m_iFreshWaterSourceCount = 0;
	// MOD - END - Fresh Water Aquifers
	// MOD - START - Epidemics
	// Epidemic system by Mexico
	m_iEpidemicTurns = 0;
	m_iEpidemicStaticModifier = 0;
	m_bEpidemicStaticModifierValid = false;
	// MOD - END - Epidemics
	m_aDecimalTradeRouteCommerce = 0;

	m_bNeverLost = true;
	m_bBombarded = false;
	m_bDrafted = false;
	m_bAirliftTargeted = false;
	m_bWeLoveTheKingDay = false;
	m_bCitizensAutomated = true;
	m_bProductionAutomated = false;
	m_bWallOverride = false;
	m_bInfoDirty = true;
	m_bLayoutDirty = false;
	m_bPlundered = false;
	// MOD - START - RI - Exclusive power plants
	m_bUpdatingPowerPlants = false;
	m_bPowerPlantsDirty = false;
	// MOD - END - RI - Exclusive power plants

	m_eOwner = eOwner;
	m_ePreviousOwner = NO_PLAYER;
	m_eOriginalOwner = eOwner;
	m_eCultureLevel = NO_CULTURELEVEL;
	// MOD - START - Captured City Highest Culture Art (DPII 2008-07-28)
	m_eArtStyleType = NO_ARTSTYLE;
	// MOD - END - Captured City Highest Culture Art (DPII 2008-07-28)

	for (iI = 0; iI < NUM_YIELD_TYPES; iI++)
	{
		m_aiSeaPlotYield[iI] = 0;
		m_aiRiverPlotYield[iI] = 0;
		// MOD - START - Negative Yield Acceptance
		m_aiActualBaseYieldRate[iI] = 0;
		// MOD - END - Negative Yield Acceptance
		m_aiBaseYieldRate[iI] = 0;
		m_aiYieldRateModifier[iI] = 0;
		m_aiPowerYieldRateModifier[iI] = 0;
		m_aiBonusYieldRateModifier[iI] = 0;
		m_aiTradeYield[iI] = 0;
		m_aiCorporationYield[iI] = 0;
		// MOD - START - Advanced Yield and Commerce Effects
		//m_aiExtraSpecialistYield[iI] = 0;
		m_aiSpecialistYield[iI] = 0;
		// MOD - END - Advanced Yield and Commerce Effects
	}

	for (iI = 0; iI < NUM_COMMERCE_TYPES; iI++)
	{
		m_aiCommerceRate[iI] = 0;
		m_aiProductionToCommerceModifier[iI] = 0;
		m_aiBuildingCommerce[iI] = 0;
		m_aiSpecialistCommerce[iI] = 0;
		m_aiReligionCommerce[iI] = 0;
		m_aiCorporationCommerce[iI] = 0;
		m_aiCommerceRateModifier[iI] = 0;
		m_aiCommerceHappinessPer[iI] = 0;
	}

	for (iI = 0; iI < NUM_DOMAIN_TYPES; iI++)
	{
		m_aiDomainFreeExperience[iI] = 0;
		m_aiDomainProductionModifier[iI] = 0;
	}

	for (iI = 0; iI < MAX_PLAYERS; iI++)
	{
		m_aiCulture[iI] = 0;
		m_aiNumRevolts[iI] = 0;
	}

	for (iI = 0; iI < MAX_PLAYERS; iI++)
	{
		m_abEverOwned[iI] = false;
		m_abTradeRoute[iI] = false;
	}

	for (iI = 0; iI < MAX_TEAMS; iI++)
	{
		m_abRevealed[iI] = false;
	}

	for (iI = 0; iI < MAX_TEAMS; iI++)
	{
		m_abEspionageVisibility[iI] = false;
	}

	m_szName.clear();
	m_szScriptData = "";

	m_bPopulationRankValid = false;
	m_iPopulationRank = -1;

	for (iI = 0; iI < NUM_YIELD_TYPES; iI++)
	{
		m_abBaseYieldRankValid[iI] = false;
		m_abYieldRankValid[iI] = false;
		m_aiBaseYieldRank[iI] = -1;
		m_aiYieldRank[iI] = -1;
	}

	for (iI = 0; iI < NUM_COMMERCE_TYPES; iI++)
	{
		m_abCommerceRankValid[iI] = false;
		m_aiCommerceRank[iI] = -1;
	}

	if (!bConstructorCall)
	{
		FAssertMsg((0 < GC.getNumBonusInfos()),  "GC.getNumBonusInfos() is not greater than zero but an array is being allocated in CvCity::reset");
		m_paiNoBonus = new int[GC.getNumBonusInfos()];
		m_paiFreeBonus = new int[GC.getNumBonusInfos()];
		m_paiNumBonuses = new int[GC.getNumBonusInfos()];
		m_paiNumCorpProducedBonuses = new int[GC.getNumBonusInfos()];
		for (iI = 0; iI < GC.getNumBonusInfos(); iI++)
		{
			m_paiNoBonus[iI] = 0;
			m_paiFreeBonus[iI] = 0;
			m_paiNumBonuses[iI] = 0;
			m_paiNumCorpProducedBonuses[iI] = 0;
		}

		m_paiProjectProduction = new int[GC.getNumProjectInfos()];
		for (iI = 0; iI < GC.getNumProjectInfos(); iI++)
		{
			m_paiProjectProduction[iI] = 0;
		}

		FAssertMsg((0 < GC.getNumBuildingInfos()),  "GC.getNumBuildingInfos() is not greater than zero but an array is being allocated in CvCity::reset");
		//m_ppBuildings = new CvBuilding *[GC.getNumBuildingInfos()];
		m_paiBuildingProduction = new int[GC.getNumBuildingInfos()];
		m_paiBuildingProductionTime = new int[GC.getNumBuildingInfos()];
		m_paiBuildingOriginalOwner = new int[GC.getNumBuildingInfos()];
		m_paiBuildingOriginalTime = new int[GC.getNumBuildingInfos()];
		m_paiBuildingOriginalTurn = new int[GC.getNumBuildingInfos()];
		// MOD - START - Building Replacement
		m_paiBuildingReplacementCount = new int[GC.getNumBuildingInfos()];
		// MOD - END - Building Replacement
		// MOD - START - Building Disablement
		m_paiBuildingDisablementCount = new int[GC.getNumBuildingInfos()];
		// MOD - END - Building Disablement
		m_paiNumRealBuilding = new int[GC.getNumBuildingInfos()];
		m_paiNumFreeBuilding = new int[GC.getNumBuildingInfos()];
		// MOD - START - Building Activation
		m_paiNumActiveBuilding = new int[GC.getNumBuildingInfos()];
		// MOD - END - Building Activation
		// MOD - START - City Messages
		m_paiNumActiveBuildingChange = new int[GC.getNumBuildingInfos()];
		// MOD - END - City Messages
		for (iI = 0; iI < GC.getNumBuildingInfos(); iI++)
		{
			//m_ppBuildings[iI] = NULL;
			m_paiBuildingProduction[iI] = 0;
			m_paiBuildingProductionTime[iI] = 0;
			m_paiBuildingOriginalOwner[iI] = -1;
			m_paiBuildingOriginalTime[iI] = MIN_INT;
			m_paiBuildingOriginalTurn[iI] = 0;
			// MOD - START - Building Replacement
			m_paiBuildingReplacementCount[iI] = 0;
			// MOD - END - Building Replacement
			// MOD - START - Building Disablement
			m_paiBuildingDisablementCount[iI] = 0;
			// MOD - END - Building Disablement
			m_paiNumRealBuilding[iI] = 0;
			m_paiNumFreeBuilding[iI] = 0;
			// MOD - START - Building Activation
			m_paiNumActiveBuilding[iI] = 0;
			// MOD - END - Building Activation
			// MOD - START - City Messages
			m_paiNumActiveBuildingChange[iI] = 0;
			// MOD - END - City Messages
		}

		FAssertMsg((0 < GC.getNumUnitInfos()),  "GC.getNumUnitInfos() is not greater than zero but an array is being allocated in CvCity::reset");
		m_paiUnitProduction = new int[GC.getNumUnitInfos()];
		m_paiUnitProductionTime = new int[GC.getNumUnitInfos()];
		m_paiGreatPeopleUnitRate = new int[GC.getNumUnitInfos()];
		m_paiGreatPeopleUnitProgress = new int[GC.getNumUnitInfos()];
		for (iI = 0;iI < GC.getNumUnitInfos();iI++)
		{
			m_paiUnitProduction[iI] = 0;
			m_paiUnitProductionTime[iI] = 0;
			m_paiGreatPeopleUnitRate[iI] = 0;
			m_paiGreatPeopleUnitProgress[iI] = 0;
		}

		FAssertMsg((0 < GC.getNumSpecialistInfos()),  "GC.getNumSpecialistInfos() is not greater than zero but an array is being allocated in CvCity::reset");
		m_paiSpecialistCount = new int[GC.getNumSpecialistInfos()];
		m_paiMaxSpecialistCount = new int[GC.getNumSpecialistInfos()];
		m_paiForceSpecialistCount = new int[GC.getNumSpecialistInfos()];
		m_paiFreeSpecialistCount = new int[GC.getNumSpecialistInfos()];
		for (iI = 0; iI < GC.getNumSpecialistInfos(); iI++)
		{
			m_paiSpecialistCount[iI] = 0;
			m_paiMaxSpecialistCount[iI] = 0;
			m_paiForceSpecialistCount[iI] = 0;
			m_paiFreeSpecialistCount[iI] = 0;
		}

		FAssertMsg((0 < GC.getNumImprovementInfos()),  "GC.getNumImprovementInfos() is not greater than zero but an array is being allocated in CvCity::reset");
		m_paiImprovementFreeSpecialists = new int[GC.getNumImprovementInfos()];
		for (iI = 0; iI < GC.getNumImprovementInfos(); iI++)
		{
			m_paiImprovementFreeSpecialists[iI] = 0;
		}

		m_paiReligionInfluence = new int[GC.getNumReligionInfos()];
		// MOD - START - RI - Religion Rework
		m_paiReligionLocalZealModifier = new int[GC.getNumReligionInfos()];
		m_paiReligionLocalDevotionModifier = new int[GC.getNumReligionInfos()];
		m_paiReligionZealChange = new int[GC.getNumReligionInfos()];
		m_paiReligionDevotionChange = new int[GC.getNumReligionInfos()];
		m_paiReligionArrivalTurn = new int[GC.getNumReligionInfos()];
		for (iI = 0; iI < NUM_RELIGION_STAT_TARGETS; iI++)
		{
			m_aiReligionLocalTargetZeal[iI] = 0;
			m_aiReligionLocalTargetDevotion[iI] = 0;
		}
		// MOD - END - RI - Religion Rework
		m_paiStateReligionHappiness = new int[GC.getNumReligionInfos()];
		m_pabHasReligion = new bool[GC.getNumReligionInfos()];
		for (iI = 0; iI < GC.getNumReligionInfos(); iI++)
		{
			m_paiReligionInfluence[iI] = 0;
			// MOD - START - RI - Religion Rework
			m_paiReligionLocalZealModifier[iI] = 0;
			m_paiReligionLocalDevotionModifier[iI] = 0;
			m_paiReligionZealChange[iI] = 0;
			m_paiReligionDevotionChange[iI] = 0;
			m_paiReligionArrivalTurn[iI] = -1;
			// MOD - END - RI - Religion Rework
			m_paiStateReligionHappiness[iI] = 0;
			m_pabHasReligion[iI] = false;
		}

		m_pabHasCorporation = new bool[GC.getNumCorporationInfos()];
		for (iI = 0; iI < GC.getNumCorporationInfos(); iI++)
		{
			m_pabHasCorporation[iI] = false;
		}

		FAssertMsg((0 < GC.getNumUnitCombatInfos()),  "GC.getNumUnitCombatInfos() is not greater than zero but an array is being allocated in CvCity::reset");
		m_paiUnitCombatFreeExperience = new int[GC.getNumUnitCombatInfos()];
		for (iI = 0; iI < GC.getNumUnitCombatInfos(); iI++)
		{
			m_paiUnitCombatFreeExperience[iI] = 0;
		}

		FAssertMsg((0 < GC.getNumPromotionInfos()),  "GC.getNumPromotionInfos() is not greater than zero but an array is being allocated in CvCity::reset");
		m_paiFreePromotionCount = new int[GC.getNumPromotionInfos()];
		for (iI = 0; iI < GC.getNumPromotionInfos(); iI++)
		{
			m_paiFreePromotionCount[iI] = 0;
		}

		// MOD - START - Defense Modifiers
		FAssertMsg((0 < GC.getNumUnitCombatInfos()),  "GC.getNumUnitCombatInfos() is not greater than zero but an array is being allocated in CvCity::reset");
		m_paiUnitCombatDefenseModifier = new int[GC.getNumUnitCombatInfos()];
		for (iI = 0; iI < GC.getNumUnitCombatInfos(); iI++)
		{
			m_paiUnitCombatDefenseModifier[iI] = 0;
		}

		FAssertMsg((0 < GC.getNumUnitClassInfos()),  "GC.getNumUnitClassInfos() is not greater than zero but an array is being allocated in CvCity::reset");
		m_paiUnitClassDefenseModifier = new int[GC.getNumUnitClassInfos()];
		for (iI = 0; iI < GC.getNumUnitClassInfos(); iI++)
		{
			m_paiUnitClassDefenseModifier[iI] = 0;
		}
		// MOD - END - Defense Modifiers

		// MOD - START - Building Heal Rate
		FAssertMsg((0 < NUM_DOMAIN_TYPES),  "NUM_DOMAIN_TYPES is not greater than zero but an array is being allocated in CvCity::reset");
		m_piDomainHealRate = new int[NUM_DOMAIN_TYPES];
		for (iI = 0; iI < NUM_DOMAIN_TYPES; iI++)
		{
			m_piDomainHealRate[iI] = 0;
		}

		FAssertMsg((0 < GC.getNumUnitClassInfos()),  "GC.getNumUnitClassInfos() is not greater than zero but an array is being allocated in CvCity::reset");
		m_piUnitClassHealRate = new int[GC.getNumUnitClassInfos()];
		for (iI = 0; iI < GC.getNumUnitClassInfos(); iI++)
		{
			m_piUnitClassHealRate[iI] = 0;
		}

		FAssertMsg((0 < GC.getNumUnitCombatInfos()),  "GC.getNumUnitCombatInfos() is not greater than zero but an array is being allocated in CvCity::reset");
		m_piUnitCombatHealRate = new int[GC.getNumUnitCombatInfos()];
		for (iI = 0; iI < GC.getNumUnitCombatInfos(); iI++)
		{
			m_piUnitCombatHealRate[iI] = 0;
		}
		// MOD - END - Building Heal Rate

		FAssertMsg((0 < NUM_CITY_PLOTS),  "NUM_CITY_PLOTS is not greater than zero but an array is being allocated in CvCity::reset");
		m_pabWorkingPlot = new bool[NUM_CITY_PLOTS];
		for (iI = 0; iI < NUM_CITY_PLOTS; iI++)
		{
			m_pabWorkingPlot[iI] = false;
		}

		FAssertMsg((0 < GC.getCachedINT(GD_MAX_TRADE_ROUTES)),  "GC.getMAX_TRADE_ROUTES() is not greater than zero but an array is being allocated in CvCity::reset");
		m_paTradeCities = new IDInfo[GC.getCachedINT(GD_MAX_TRADE_ROUTES)];
		for (iI = 0; iI < GC.getCachedINT(GD_MAX_TRADE_ROUTES); iI++)
		{
			m_paTradeCities[iI].reset();
		}

		// MOD - START - Bonus Converters
		m_bonusConverters.clear();
		// MOD - END - Bonus Converters
		m_aEventsOccured.clear();
		// MOD - START - Advanced Yield and Commerce Effects
		m_aSpecialistYieldChange.clear();
		m_aSpecialistCommerceChange.clear();
		m_aImprovementYieldChange.clear();
		// MOD - END - Advanced Yield and Commerce Effects
		m_aBuildingYieldChange.clear();
		m_aBuildingCommerceChange.clear();
		m_aBuildingHappyChange.clear();
		m_aBuildingHealthChange.clear();
	}

	if (!bConstructorCall)
	{
		AI_reset();
	}
	
	m_iCitySeparatism = 0;
}


//////////////////////////////////////
// graphical only setup
//////////////////////////////////////
void CvCity::setupGraphical()
{
	if (!GC.IsGraphicsInitialized())
	{
		return;
	}

	CvDLLEntity::setup();

	smc::BtS_EXE.patchCityBucket();

	setInfoDirty(true);
	setLayoutDirty(true);
}

void CvCity::kill(bool bUpdatePlotGroups)
{
	CvPlot* pPlot;
	CvPlot* pAdjacentPlot;
	CvPlot* pLoopPlot;
	PlayerTypes eOwner;
	bool bCapital;
	int iI;

	if (isCitySelected())
	{
		gDLL->getInterfaceIFace()->clearSelectedCities();
	}

	pPlot = plot();

	for (iI = 0; iI < NUM_CITY_PLOTS; iI++)
	{
		pLoopPlot = getCityIndexPlot(iI);

		if (pLoopPlot != NULL)
		{
			if (pLoopPlot->getWorkingCityOverride() == this)
			{
				pLoopPlot->setWorkingCityOverride(NULL);
			}
		}
	}

	setCultureLevel(NO_CULTURELEVEL, false, true);

	for (iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		setNumRealBuilding(((BuildingTypes)iI), 0);
		setNumFreeBuilding(((BuildingTypes)iI), 0);
	}

	for (iI = 0; iI < GC.getNumSpecialistInfos(); iI++)
	{
		setFreeSpecialistCount(((SpecialistTypes)iI), 0);
	}

	for (iI = 0; iI < NUM_YIELD_TYPES; iI++)
	{
		setTradeYield(((YieldTypes)iI), 0);
		setCorporationYield(((YieldTypes) iI), 0);
	}

	for (iI = 0; iI < GC.getNumReligionInfos(); iI++)
	{
		setHasReligion(((ReligionTypes)iI), false, false, true);

		if (isHolyCity((ReligionTypes)iI))
		{
			GC.getGameINLINE().setHolyCity(((ReligionTypes)iI), NULL, false);
		}

		// MOD - START - Holy City Migration
		if (GC.getGameINLINE().isOption(GAMEOPTION_HOLY_CITY_MIGRATION))
		{
			if (isHolyCityCandidate((ReligionTypes)iI))
			{
				GET_PLAYER(getOwnerINLINE()).updateHolyCityCandidate((ReligionTypes)iI, this);
			}
		}
		// MOD - END - Holy City Migration
	}

	for (iI = 0; iI < GC.getNumCorporationInfos(); iI++)
	{
		setHasCorporation(((CorporationTypes)iI), false, false);

		if (isHeadquarters((CorporationTypes)iI))
		{
			GC.getGameINLINE().setHeadquarters(((CorporationTypes)iI), NULL, false);
		}
	}

	setPopulation(0);

	AI_assignWorkingPlots();

	clearOrderQueue();

	// remember the visibility before we take away the city from the plot below
	std::vector<bool> abEspionageVisibility;
	for (iI = 0; iI < MAX_TEAMS; iI++)
	{
		abEspionageVisibility.push_back(getEspionageVisibility((TeamTypes)iI));
	}

/************************************************************************************************/
/* UNOFFICIAL_PATCH                       08/04/09                                jdog5000      */
/*                                                                                              */
/* Bugfix                                                                                       */
/************************************************************************************************/
	// Need to clear trade routes of dead city, else they'll be claimed for the owner forever
	clearTradeRoutes();
/************************************************************************************************/
/* UNOFFICIAL_PATCH                        END                                                  */
/************************************************************************************************/

	pPlot->setPlotCity(NULL);
	// MOD - START - RI - advc.005c - Named city ruins
	pPlot->setFormerCityOwner(getOwnerINLINE()); // advc.005c
	// MOD - END - RI - advc.005c - Named city ruins

/************************************************************************************************/
/* UNOFFICIAL_PATCH                       03/04/10                                jdog5000      */
/*                                                                                              */
/* Bugfix                                                                                       */
/************************************************************************************************/
	// Replace floodplains after city is removed
	if (pPlot->getBonusType() == NO_BONUS)
	{
		for (int iJ = 0; iJ < GC.getNumFeatureInfos(); iJ++)
		{
			if (GC.getFeatureInfo((FeatureTypes)iJ).isRequiresRiver())
			{
				if (pPlot->canHaveFeature((FeatureTypes)iJ))
				{
					if (GC.getFeatureInfo((FeatureTypes)iJ).getAppearanceProbability() == 10000)
					{
						pPlot->setFeatureType((FeatureTypes)iJ);
						break;
					}
				}
			}
		}
	}
/************************************************************************************************/
/* UNOFFICIAL_PATCH                        END                                                  */
/************************************************************************************************/

	area()->changeCitiesPerPlayer(getOwnerINLINE(), -1);

	GET_TEAM(getTeam()).changeNumCities(-1);

	GC.getGameINLINE().changeNumCities(-1);

	FAssertMsg(getWorkingPopulation() == 0, "getWorkingPopulation is expected to be 0");
	FAssertMsg(!isWorkingPlot(CITY_HOME_PLOT), "isWorkingPlot(CITY_HOME_PLOT) is expected to be false");
	FAssertMsg(getSpecialistPopulation() == 0, "getSpecialistPopulation is expected to be 0");
	FAssertMsg(getNumGreatPeople() == 0, "getNumGreatPeople is expected to be 0");
	FAssertMsg(getBaseYieldRate(YIELD_FOOD) == 0, "getBaseYieldRate(YIELD_FOOD) is expected to be 0");
	FAssertMsg(getBaseYieldRate(YIELD_PRODUCTION) == 0, "getBaseYieldRate(YIELD_PRODUCTION) is expected to be 0");
	FAssertMsg(getBaseYieldRate(YIELD_COMMERCE) == 0, "getBaseYieldRate(YIELD_COMMERCE) is expected to be 0");
	FAssertMsg(!isProduction(), "isProduction is expected to be false");

	eOwner = getOwnerINLINE();

	bCapital = isCapital();

	pPlot->setImprovementType((ImprovementTypes)(GC.getCachedINT(GD_RUINS_IMPROVEMENT)));

	CvEventReporter::getInstance().cityLost(this);

	GET_PLAYER(getOwnerINLINE()).deleteCity(getID());

	pPlot->updateCulture(true, false);

	for (iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		pAdjacentPlot = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), ((DirectionTypes)iI));

		if (pAdjacentPlot != NULL)
		{
			pAdjacentPlot->updateCulture(true, false);
		}
	}

	for (iI = 0; iI < MAX_TEAMS; iI++)
	{
		if (GET_TEAM(GET_PLAYER(eOwner).getTeam()).isVassal((TeamTypes)iI))
		{
			pPlot->changeAdjacentSight((TeamTypes)iI, GC.getCachedINT(GD_PLOT_VISIBILITY_RANGE), false, NULL, false);
		}
	}

	for (iI = 0; iI < MAX_TEAMS; iI++)
	{
		if (abEspionageVisibility[iI])
		{
			pPlot->changeAdjacentSight((TeamTypes)iI, GC.getCachedINT(GD_PLOT_VISIBILITY_RANGE), false, NULL, false);
		}
	}

	GET_PLAYER(eOwner).updateMaintenance();

	GC.getMapINLINE().updateWorkingCity();

	GC.getGameINLINE().AI_makeAssignWorkDirty();

	if (bCapital)
	{
		GET_PLAYER(eOwner).findNewCapital();

		GET_TEAM(GET_PLAYER(eOwner).getTeam()).resetVictoryProgress();
	}

	if (bUpdatePlotGroups)
	{
		GC.getGameINLINE().updatePlotGroups();
	}

	if (eOwner == GC.getGameINLINE().getActivePlayer())
	{
		gDLL->getInterfaceIFace()->setDirty(SelectionButtons_DIRTY_BIT, true);
	}
}


void CvCity::doTurn()
{
	PROFILE("CvCity::doTurn()");

	CvPlot* pLoopPlot;

	if (!isBombarded())
	{
		changeDefenseDamage(-(GC.getCachedINT(GD_CITY_DEFENSE_DAMAGE_HEAL_RATE)));
	}

	setLastDefenseDamage(getDefenseDamage());
	setBombarded(false);
	setPlundered(false);
	setDrafted(false);
	setAirliftTargeted(false);
	setCurrAirlift(0);
	doBuildingTimed();

	// MOD - START - Core Game Events
	applyGameEvent(GAMEEVENT_TURN);
	// MOD - END - Core Game Events

	// MOD - START - Epidemics
	// Epidemic system by Mexico
	invalidateEpidemicStaticModifier();
	doEpidemic();
	// MOD - END - Epidemics

	// MOD - START - RI - City Route Prereqs
	// Upgrade the city tile once a resource the better route needs has connected
	if (plot()->getRouteType() != NO_ROUTE)
	{
		plot()->updateCityRoute(true);
	}
	// MOD - END - RI - City Route Prereqs

	// MOD - START - RI - Exclusive power plants
	// A copy of fuel released by a plant in another city doesn't notify this one
	updatePowerPlantBuildings();
	// MOD - END - RI - Exclusive power plants

	AI_doTurn();

	bool bAllowNoProduction = !doCheckProduction();

	doGrowth();

	doCulture();

	// MOD - START - RI - Dynamic City Art Style
	updateArtStyleType();
	// MOD - END - RI - Dynamic City Art Style

	//doPlotCulture(false, getOwnerINLINE(), getCommerceRate(COMMERCE_CULTURE));
	doPlotCultureTimes100(false, getOwnerINLINE(), getCommerceRateTimes100(COMMERCE_CULTURE), true); // K-Mod

	doProduction(bAllowNoProduction);

	doDecay();

	doReligion();

	doGreatPeople();

	doMeltdown();

	updateEspionageVisibility(true);

	if (!isDisorder())
	{
		for (int iI = 0; iI < NUM_CITY_PLOTS; iI++)
		{
			pLoopPlot = getCityIndexPlot(iI);

			if (pLoopPlot != NULL)
			{
				if (pLoopPlot->getWorkingCity() == this)
				{
					if (pLoopPlot->isBeingWorked())
					{
						pLoopPlot->doImprovement();
					}
				}
			}
		}
	}

	if (getCultureUpdateTimer() > 0)
	{
		changeCultureUpdateTimer(-1);
	}

	if (getOccupationTimer() > 0)
	{
		changeOccupationTimer(-1);
	}

	if (getHurryAngerTimer() > 0)
	{
		changeHurryAngerTimer(-1);
	}

	if (getConscriptAngerTimer() > 0)
	{
		changeConscriptAngerTimer(-1);
	}

	if (getDefyResolutionAngerTimer() > 0)
	{
		changeDefyResolutionAngerTimer(-1);
	}

	// MOD - START - RI - Religion Rework
	if (getPersecutionAngerTimer() > 0)
	{
		changePersecutionAngerTimer(-1);
	}
	// MOD - END - RI - Religion Rework

	if (getHappinessTimer() > 0)
	{
		changeHappinessTimer(-1);
	}

	if (getEspionageHealthCounter() > 0)
	{
		changeEspionageHealthCounter(-1);
	}

	if (getEspionageHappinessCounter() > 0)
	{
		changeEspionageHappinessCounter(-1);
	}

	if (isOccupation() || (angryPopulation() > 0) || (healthRate() < 0))
	{
		setWeLoveTheKingDay(false);
	}
	else if ((getPopulation() >= GC.getCachedINT(GD_WE_LOVE_THE_KING_POPULATION_MIN_POPULATION)) && (GC.getGameINLINE().getSorenRandNum(GC.getCachedINT(GD_WE_LOVE_THE_KING_RAND), "Do We Love The King?") < getPopulation()))
	{
		setWeLoveTheKingDay(true);
	}
	else
	{
		setWeLoveTheKingDay(false);
	}

	// MOD - START - RI - Slavery in DLL
	doSlaveRebellion();
	// MOD - END - RI - Slavery in DLL

	// ONEVENT - Do turn
	CvEventReporter::getInstance().cityDoTurn(this, getOwnerINLINE());

	// XXX
#ifdef _DEBUG
	{
		CvPlot* pPlot;
		int iCount;

		for (int iI = 0; iI < NUM_YIELD_TYPES; iI++)
		{
			YieldTypes eLoopYield = (YieldTypes)iI;

			FAssert(getBaseYieldRate(eLoopYield) >= 0);
			FAssert(getYieldRate(eLoopYield) >= 0);

			iCount = 0;

			for (int iJ = 0; iJ < NUM_CITY_PLOTS; iJ++)
			{
				if (isWorkingPlot(iJ))
				{
					pPlot = getCityIndexPlot(iJ);

					if (pPlot != NULL)
					{
						iCount += pPlot->getYield(eLoopYield);
					}
				}
			}

			for (int iJ = 0; iJ < GC.getNumSpecialistInfos(); iJ++)
			{
				// MOD - START - Advanced Yield and Commerce Effects
				//iCount += (GET_PLAYER(getOwnerINLINE()).specialistYield(((SpecialistTypes)iJ), eLoopYield) * (getSpecialistCount((SpecialistTypes)iJ) + getFreeSpecialistCount((SpecialistTypes)iJ)));
				SpecialistTypes eLoopSpecialist = (SpecialistTypes)iJ;
				int iNumSpecialists = getSpecialistCount(eLoopSpecialist) + getFreeSpecialistCount(eLoopSpecialist);
				int iYieldPerSpecialist = getYieldPerSpecialist(eLoopSpecialist, eLoopYield);
				iCount += iNumSpecialists * iYieldPerSpecialist;
				// MOD - END - Advanced Yield and Commerce Effects
			}

			for (int iJ = 0; iJ < GC.getNumBuildingInfos(); iJ++)
			{
				BuildingTypes eLoopBuilding = (BuildingTypes)iJ;
				int iNumActiveBuildings = getNumActiveBuilding(eLoopBuilding);
				int iYieldPerBuilding = getYieldPerBuilding(eLoopBuilding, eLoopYield);
				iCount += iNumActiveBuildings * iYieldPerBuilding;
			}

			iCount += getTradeYield(eLoopYield);
			iCount += getCorporationYield(eLoopYield);

			// MOD - START - Negative Yield Acceptance
			//FAssert(iCount == getBaseYieldRate(eLoopYield));
			FAssert(iCount == getActualBaseYieldRate(eLoopYield));
			// MOD - END - Negative Yield Acceptance
		}

		for (int iI = 0; iI < NUM_COMMERCE_TYPES; iI++)
		{
			CommerceTypes eLoopCommerce = (CommerceTypes)iI;

			// MOD - START - Negative Commerce Buildings
			//FAssert(getBuildingCommerce(eLoopCommerce) >= 0);
			// MOD - END - Negative Commerce Buildings
			// MOD - START - Negative Commerce Specialists
			//FAssert(getSpecialistCommerce(eLoopCommerce) >= 0);
			// MOD - END - Negative Commerce Specialists
			FAssert(getReligionCommerce(eLoopCommerce) >= 0);
			FAssert(getCorporationCommerce(eLoopCommerce) >= 0);
			FAssert(GET_PLAYER(getOwnerINLINE()).getFreeCityCommerce(eLoopCommerce) >= 0);
		}

		for (int iI = 0; iI < GC.getNumBonusInfos(); iI++)
		{
			BonusTypes eLoopBonus = (BonusTypes)iI;
			FAssert(isNoBonus(eLoopBonus) || getNumBonuses(eLoopBonus) >= ((isConnectedToCapital()) ? (GET_PLAYER(getOwnerINLINE()).getBonusImport(eLoopBonus) - GET_PLAYER(getOwnerINLINE()).getBonusExport(eLoopBonus)) : 0));
		}
	}
#endif
	// XXX
}


bool CvCity::isCitySelected()
{
	return gDLL->getInterfaceIFace()->isCitySelected(this);
}


bool CvCity::canBeSelected() const
{
	if ((getTeam() == GC.getGameINLINE().getActiveTeam()) || GC.getGameINLINE().isDebugMode())
	{
		return true;
	}

	if (GC.getGameINLINE().getActiveTeam() != NO_TEAM)
	{
		if (plot()->isInvestigate(GC.getGameINLINE().getActiveTeam()))
		{
			return true;
		}
	}

	// EspionageEffect
	for (int iLoop = 0; iLoop < GC.getNumEspionageMissionInfos(); iLoop++)
	{
		// Check the XML
		if (GC.getEspionageMissionInfo((EspionageMissionTypes)iLoop).isPassive() && GC.getEspionageMissionInfo((EspionageMissionTypes)iLoop).isInvestigateCity())
		{
			// Is Mission good?
			if (GET_PLAYER(GC.getGameINLINE().getActivePlayer()).canDoEspionageMission((EspionageMissionTypes)iLoop, getOwnerINLINE(), plot(), -1, NULL))
			{
				return true;
			}
		}
	}

	return false;
}


void CvCity::updateSelectedCity(bool bTestProduction)
{
	for (int iI = 0; iI < NUM_CITY_PLOTS; iI++)
	{
		CvPlot* pLoopPlot = getCityIndexPlot(iI);
		if (pLoopPlot != NULL)
		{
			pLoopPlot->updateShowCitySymbols();
		}
	}

	if (bTestProduction)
	{
		//if ((getOwnerINLINE() == GC.getGameINLINE().getActivePlayer()) && !isProduction())
		if ((getOwnerINLINE() == GC.getGameINLINE().getActivePlayer()) && !isProduction() && !isProductionAutomated()) // K-Mod
		{
			chooseProduction(NO_UNIT, NO_BUILDING, NO_PROJECT, false, true);
		}
	}
}


void CvCity::updateYield()
{
	CvPlot* pLoopPlot;
	int iI;

	for (iI = 0; iI < NUM_CITY_PLOTS; iI++)
	{
		pLoopPlot = getCityIndexPlot(iI);

		if (pLoopPlot != NULL)
		{
			pLoopPlot->updateYield();
		}
	}
}


// XXX kill this?
void CvCity::updateVisibility()
{
	PROFILE_FUNC();

	if (!GC.IsGraphicsInitialized())
	{
		return;
	}

	FAssert(GC.getGameINLINE().getActiveTeam() != NO_TEAM);

	CvDLLEntity::setVisible(isRevealed(GC.getGameINLINE().getActiveTeam(), true));
}


void CvCity::createGreatPeople(UnitTypes eGreatPersonUnit, bool bIncrementThreshold, bool bIncrementExperience)
{
	GET_PLAYER(getOwnerINLINE()).createGreatPeople(eGreatPersonUnit, bIncrementThreshold, bIncrementExperience, getX_INLINE(), getY_INLINE());
}


void CvCity::doTask(TaskTypes eTask, int iData1, int iData2, bool bOption, bool bAlt, bool bShift, bool bCtrl)
{
	switch (eTask)
	{
	case TASK_RAZE:
		GET_PLAYER(getOwnerINLINE()).raze(this);
		break;

	case TASK_DISBAND:
		GET_PLAYER(getOwnerINLINE()).disband(this);
		break;

	case TASK_GIFT:
		// bOption carries the manual vassal-gift flag (set by the conquest popup;
		// false for trade-deal gifts), so a conquest gift to a never-owned vassal
		// runs full liberation while trades stay strict.
		if (getLiberationPlayer(false, bOption) == iData1)
		{
			liberate(false, bOption);
		}
		else
		{
			GET_PLAYER((PlayerTypes)iData1).acquireCity(this, false, true, true);
		}
		break;

	case TASK_LIBERATE:
		liberate(iData1 != 0, true);
		break;

	case TASK_SET_AUTOMATED_CITIZENS:
		setCitizensAutomated(bOption);
		break;

	case TASK_SET_AUTOMATED_PRODUCTION:
		setProductionAutomated(bOption, bAlt && bShift && bCtrl);
		break;

	case TASK_SET_EMPHASIZE:
		AI_setEmphasize(((EmphasizeTypes)iData1), bOption);
		break;

	// MOD - START - RI - Barbarian City Renaming
	// iData1: 1 = take a name from the owner's city list, 0 = keep the traditional name
	case TASK_NAME_ACQUIRED_CITY:
		if (isRenameableBarbarianCity())
		{
			nameAcquiredBarbarianCity(iData1 != 0);
		}
		break;
	// MOD - END - RI - Barbarian City Renaming

	// MOD - START - RI - Avoid Epidemics Limit
	case TASK_SET_ACCEPTABLE_EPIDEMIC_PERCENT:
		GET_PLAYER(getOwnerINLINE()).setAcceptableEpidemicPercent(range(iData1, 0, 100));
		break;
	// MOD - END - RI - Avoid Epidemics Limit

	case TASK_CHANGE_SPECIALIST:
		alterSpecialistCount(((SpecialistTypes)iData1), iData2);
		break;

	case TASK_CHANGE_WORKING_PLOT:
		alterWorkingPlot(iData1);
		break;

	case TASK_CLEAR_WORKING_OVERRIDE:
		clearWorkingOverride(iData1);
		break;

	case TASK_HURRY:
		hurry((HurryTypes)iData1);
		break;

	case TASK_CONSCRIPT:
		conscript();
		break;

	case TASK_CLEAR_ORDERS:
		clearOrderQueue();
		break;

	case TASK_RALLY_PLOT:
		setRallyPlot(GC.getMapINLINE().plotINLINE(iData1, iData2));
		break;

	case TASK_CLEAR_RALLY_PLOT:
		setRallyPlot(NULL);
		break;

	default:
		FAssertMsg(false, "eTask failed to match a valid option");
		break;
	}
}


void CvCity::chooseProduction(UnitTypes eTrainUnit, BuildingTypes eConstructBuilding, ProjectTypes eCreateProject, bool bFinish, bool bFront)
{
	// K-Mod. don't create the popup if the city is in disorder
	FAssert(isHuman() && !isProductionAutomated());
	if (isDisorder())
	{
		AI_setChooseProductionDirty(true);
		return;
	}
	AI_setChooseProductionDirty(false);
	// K-Mod end
	CvPopupInfo* pPopupInfo = new CvPopupInfo(BUTTONPOPUP_CHOOSEPRODUCTION);
	if (NULL == pPopupInfo)
	{
		return;
	}
	pPopupInfo->setData1(getID());
	pPopupInfo->setOption1(bFinish);

	if (eTrainUnit != NO_UNIT)
	{
		pPopupInfo->setData2(ORDER_TRAIN);
		pPopupInfo->setData3(eTrainUnit);
	}
	else if (eConstructBuilding != NO_BUILDING)
	{
		pPopupInfo->setData2(ORDER_CONSTRUCT);
		pPopupInfo->setData3(eConstructBuilding);
	}
	else if (eCreateProject != NO_PROJECT)
	{
		pPopupInfo->setData2(ORDER_CREATE);
		pPopupInfo->setData3(eCreateProject);
	}
	else
	{
		pPopupInfo->setData2(NO_ORDER);
		pPopupInfo->setData3(NO_UNIT);
	}

	gDLL->getInterfaceIFace()->addPopup(pPopupInfo, getOwnerINLINE(), false, bFront);
}


int CvCity::getCityPlotIndex(const CvPlot* pPlot) const
{
	return plotCityXY(this, pPlot);
}


CvPlot* CvCity::getCityIndexPlot(int iIndex) const
{
	return plotCity(getX_INLINE(), getY_INLINE(), iIndex);
}


bool CvCity::canWork(CvPlot* pPlot) const
{
	if (pPlot->getWorkingCity() != this)
	{
		return false;
	}

	FAssertMsg(getCityPlotIndex(pPlot) != -1, "getCityPlotIndex(pPlot) is expected to be assigned (not -1)");

	if (pPlot->plotCheck(PUF_canSiege, getOwnerINLINE()) != NULL)
	{
		return false;
	}

	if (pPlot->isWater())
	{
		if (!(GET_TEAM(getTeam()).isWaterWork()))
		{
			return false;
		}

		if (pPlot->getBlockadedCount(getTeam()) > 0)
		{
			return false;
		}

		/* Replaced by blockade mission, above
		if (!(pPlot->plotCheck(PUF_canDefend, -1, -1, NO_PLAYER, getTeam())))
		{
			for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
			{
				CvPlot* pLoopPlot = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), ((DirectionTypes)iI));

				if (pLoopPlot != NULL)
				{
					if (pLoopPlot->isWater())
					{
						if (pLoopPlot->plotCheck(PUF_canSiege, getOwnerINLINE()) != NULL)
						{
							return false;
						}
					}
				}
			}
		}
		*/
	}

	if (!(pPlot->hasYield()))
	{
		return false;
	}

	return true;
}


void CvCity::verifyWorkingPlot(int iIndex)
{
	CvPlot* pPlot;

	FAssertMsg(iIndex >= 0, "iIndex expected to be >= 0");
	FAssertMsg(iIndex < NUM_CITY_PLOTS, "iIndex expected to be < NUM_CITY_PLOTS");

	if (isWorkingPlot(iIndex))
	{
		pPlot = getCityIndexPlot(iIndex);

		if (pPlot != NULL)
		{
			if (!canWork(pPlot))
			{
				setWorkingPlot(iIndex, false);

				AI_setAssignWorkDirty(true);
			}
		}
	}
}


void CvCity::verifyWorkingPlots()
{
	int iI;

	for (iI = 0; iI < NUM_CITY_PLOTS; iI++)
	{
		verifyWorkingPlot(iI);
	}
}


void CvCity::clearWorkingOverride(int iIndex)
{
	CvPlot* pPlot;

	pPlot = getCityIndexPlot(iIndex);

	if (pPlot != NULL)
	{
		pPlot->setWorkingCityOverride(NULL);
	}
}


int CvCity::countNumImprovedPlots(ImprovementTypes eImprovement, bool bPotential) const
{
	CvPlot* pLoopPlot;
	int iCount;
	int iI;

	iCount = 0;

	for (iI = 0; iI < NUM_CITY_PLOTS; iI++)
	{
		pLoopPlot = getCityIndexPlot(iI);

		if (pLoopPlot != NULL)
		{
			if (pLoopPlot->getWorkingCity() == this)
			{
				if (eImprovement != NO_IMPROVEMENT)
				{
					if (pLoopPlot->getImprovementType() == eImprovement || 
						(bPotential && pLoopPlot->canHaveImprovement(eImprovement, getTeam())))
					{
						++iCount;
					}
				}
				else if (pLoopPlot->getImprovementType() != NO_IMPROVEMENT)
				{
					iCount++;
				}
			}
		}
	}

	return iCount;
}


int CvCity::countNumWaterPlots() const
{
	CvPlot* pLoopPlot;
	int iCount;
	int iI;

	iCount = 0;

	for (iI = 0; iI < NUM_CITY_PLOTS; iI++)
	{
		pLoopPlot = getCityIndexPlot(iI);

		if (pLoopPlot != NULL)
		{
			if (pLoopPlot->getWorkingCity() == this)
			{
				if (pLoopPlot->isWater())
				{
					iCount++;
				}
			}
		}
	}

	return iCount;
}

int CvCity::countNumRiverPlots() const
{
	int iCount = 0;

	for (int iI = 0; iI < NUM_CITY_PLOTS; iI++)
	{
		CvPlot* pLoopPlot = getCityIndexPlot(iI);

		if (pLoopPlot != NULL)
		{
			if (pLoopPlot->getWorkingCity() == this)
			{
				if (pLoopPlot->isRiver())
				{
					++iCount;
				}
			}
		}
	}

	return iCount;
}


int CvCity::findPopulationRank() const
{
	if (!m_bPopulationRankValid)
	{
		/* original bts code
		int iRank = 1;

		int iLoop;
		CvCity* pLoopCity;
		for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
		{
			if ((pLoopCity->getPopulation() > getPopulation()) ||
				((pLoopCity->getPopulation() == getPopulation()) && (pLoopCity->getID() < getID())))
			{
				iRank++;
			}
		}

		// shenanigans are to get around the const check
		m_bPopulationRankValid = true;
		m_iPopulationRank = iRank; */
		// K-Mod. Set all ranks at the same time.
		const CvPlayer& kPlayer = GET_PLAYER(getOwnerINLINE());

		std::vector<std::pair<int, int> > city_scores;
		int iLoop;
		for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity; pLoopCity = kPlayer.nextCity(&iLoop))
		{
			city_scores.push_back(std::make_pair(-pLoopCity->getPopulation(), pLoopCity->getID()));
		}
		// note: we are sorting by minimum of _negative_ score, and then by min cityID.
		std::sort(city_scores.begin(), city_scores.end());
		FAssert(city_scores.size() == kPlayer.getNumCities());
		for (size_t i = 0; i < city_scores.size(); i++)
		{
			CvCity* pLoopCity = kPlayer.getCity(city_scores[i].second);
			pLoopCity->m_iPopulationRank = i+1;
			pLoopCity->m_bPopulationRankValid = true;
			// (It's strange that this is allowed. Aren't these values protected or something?)
		}
		FAssert(m_bPopulationRankValid);
		// K-Mod end
	}

	return m_iPopulationRank;
}


int CvCity::findBaseYieldRateRank(YieldTypes eYield) const
{
	if (!m_abBaseYieldRankValid[eYield])
	{
		/* original bts code
		int iRate = getBaseYieldRate(eYield);

		int iRank = 1;

		int iLoop;
		CvCity* pLoopCity;
		for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
		{
			if ((pLoopCity->getBaseYieldRate(eYield) > iRate) ||
				((pLoopCity->getBaseYieldRate(eYield) == iRate) && (pLoopCity->getID() < getID())))
			{
				iRank++;
			}
		}

		m_abBaseYieldRankValid[eYield] = true;
		m_aiBaseYieldRank[eYield] = iRank; */
		// K-Mod. Set all ranks at the same time.
		const CvPlayer& kPlayer = GET_PLAYER(getOwnerINLINE());

		std::vector<std::pair<int, int> > city_scores;
		int iLoop;
		for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity; pLoopCity = kPlayer.nextCity(&iLoop))
		{
			city_scores.push_back(std::make_pair(-pLoopCity->getBaseYieldRate(eYield), pLoopCity->getID()));
		}
		// note: we are sorting by minimum of _negative_ score, and then by min cityID.
		std::sort(city_scores.begin(), city_scores.end());
		FAssert(city_scores.size() == kPlayer.getNumCities());
		for (size_t i = 0; i < city_scores.size(); i++)
		{
			CvCity* pLoopCity = kPlayer.getCity(city_scores[i].second);
			pLoopCity->m_aiBaseYieldRank[eYield] = i+1;
			pLoopCity->m_abBaseYieldRankValid[eYield] = true;
			// (It's strange that this is allowed. Aren't these values protected or something?)
		}
		FAssert(m_abBaseYieldRankValid[eYield]);
		// K-Mod end
	}

	return m_aiBaseYieldRank[eYield];
}


int CvCity::findYieldRateRank(YieldTypes eYield) const
{
	if (!m_abYieldRankValid[eYield])
	{
		/* original bts code
		int iRate = getYieldRate(eYield);

		int iRank = 1;

		int iLoop;
		CvCity* pLoopCity;
		for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
		{
			if ((pLoopCity->getYieldRate(eYield) > iRate) ||
				((pLoopCity->getYieldRate(eYield) == iRate) && (pLoopCity->getID() < getID())))
			{
				iRank++;
			}
		}

		m_abYieldRankValid[eYield] = true;
		m_aiYieldRank[eYield] = iRank; */
		// K-Mod. Set all ranks at the same time.
		const CvPlayer& kPlayer = GET_PLAYER(getOwnerINLINE());

		std::vector<std::pair<int, int> > city_scores;
		int iLoop;
		for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity; pLoopCity = kPlayer.nextCity(&iLoop))
		{
			city_scores.push_back(std::make_pair(-pLoopCity->getYieldRate(eYield), pLoopCity->getID()));
		}
		// note: we are sorting by minimum of _negative_ score, and then by min cityID.
		std::sort(city_scores.begin(), city_scores.end());
		FAssert(city_scores.size() == kPlayer.getNumCities());
		for (size_t i = 0; i < city_scores.size(); i++)
		{
			CvCity* pLoopCity = kPlayer.getCity(city_scores[i].second);
			pLoopCity->m_aiYieldRank[eYield] = i+1;
			pLoopCity->m_abYieldRankValid[eYield] = true;
			// (It's strange that this is allowed. Aren't these values protected or something?)
		}
		FAssert(m_abYieldRankValid[eYield]);
		// K-Mod end
	}

	return m_aiYieldRank[eYield];
}


int CvCity::findCommerceRateRank(CommerceTypes eCommerce) const
{
	if (!m_abCommerceRankValid[eCommerce])
	{
		/* original bts code
		int iRate = getCommerceRateTimes100(eCommerce);

		int iRank = 1;

		int iLoop;
		CvCity* pLoopCity;
		for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
		{
			if ((pLoopCity->getCommerceRateTimes100(eCommerce) > iRate) ||
					((pLoopCity->getCommerceRateTimes100(eCommerce) == iRate) && (pLoopCity->getID() < getID())))
			{
				iRank++;
			}
		}

		m_abCommerceRankValid[eCommerce] = true;
		m_aiCommerceRank[eCommerce] = iRank; */
		// K-Mod. Set all ranks at the same time.
		const CvPlayer& kPlayer = GET_PLAYER(getOwnerINLINE());

		std::vector<std::pair<int, int> > city_scores;
		int iLoop;
		for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity; pLoopCity = kPlayer.nextCity(&iLoop))
		{
			city_scores.push_back(std::make_pair(-pLoopCity->getCommerceRateTimes100(eCommerce), pLoopCity->getID()));
		}
		// note: we are sorting by minimum of _negative_ score, and then by min cityID.
		std::sort(city_scores.begin(), city_scores.end());
		FAssert(city_scores.size() == kPlayer.getNumCities());
		for (size_t i = 0; i < city_scores.size(); i++)
		{
			CvCity* pLoopCity = kPlayer.getCity(city_scores[i].second);
			pLoopCity->m_aiCommerceRank[eCommerce] = i+1;
			pLoopCity->m_abCommerceRankValid[eCommerce] = true;
			// (It's strange that this is allowed. Aren't these values protected or something?)
		}
		FAssert(m_abCommerceRankValid[eCommerce]);
		// K-Mod end
	}

	return m_aiCommerceRank[eCommerce];
}


// Returns one of the upgrades...
UnitTypes CvCity::allUpgradesAvailable(UnitTypes eUnit, int iUpgradeCount) const
{
	UnitTypes eUpgradeUnit;
	UnitTypes eTempUnit;
	UnitTypes eLoopUnit;
	bool bUpgradeFound;
	bool bUpgradeAvailable;
	bool bUpgradeUnavailable;

	FAssertMsg(eUnit != NO_UNIT, "eUnit is expected to be assigned (not NO_UNIT)");

	if (iUpgradeCount > GC.getNumUnitClassInfos())
	{
		return NO_UNIT;
	}

	eUpgradeUnit = NO_UNIT;

	bUpgradeFound = false;
	bUpgradeAvailable = false;
	bUpgradeUnavailable = false;

	// MOD - START - Unit Upgrade Cache
	/*
	for (iI = 0; iI < GC.getNumUnitClassInfos(); iI++)
	{
		if (GC.getUnitInfo(eUnit).getUpgradeUnitClass(iI))
		{
			eLoopUnit = (UnitTypes)GC.getCivilizationInfo(getCivilizationType()).getCivilizationUnits(iI);
	*/
	const std::vector<UnitClassTypes>& upgradeClasses = GC.getUnitInfo(eUnit).getUpgradeUnitClassTypes();
	for (std::vector<UnitClassTypes>::const_iterator it = upgradeClasses.begin(); it != upgradeClasses.end(); ++it)
	{
		eLoopUnit = ((UnitTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationUnits(*it)));
	// MOD - END - Unit Upgrade Cache

		if (eLoopUnit != NO_UNIT)
		{
			bUpgradeFound = true;

			eTempUnit = allUpgradesAvailable(eLoopUnit, (iUpgradeCount + 1));

			if (eTempUnit != NO_UNIT)
			{
				eUpgradeUnit = eTempUnit;
				bUpgradeAvailable = true;
			}
			else
			{
				bUpgradeUnavailable = true;
			}
		}
	}

	if (iUpgradeCount > 0)
	{
		if (bUpgradeFound && bUpgradeAvailable)
		{
			FAssertMsg(eUpgradeUnit != NO_UNIT, "eUpgradeUnit is expected to be assigned (not NO_UNIT)");
			return eUpgradeUnit;
		}

		if (canTrain(eUnit, false, false, false, true))
		{
			return eUnit;
		}
	}
	else
	{
		if (bUpgradeFound && !bUpgradeUnavailable)
		{
			return eUpgradeUnit;
		}
	}

	return NO_UNIT;
}


bool CvCity::isWorldWondersMaxed() const
{
	if (GC.getGameINLINE().isOption(GAMEOPTION_ONE_CITY_CHALLENGE) && isHuman())
	{
		return false;
	}

	if (GC.getCachedINT(GD_MAX_WORLD_WONDERS_PER_CITY) == -1)
	{
		return false;
	}

	if (getNumWorldWonders() >= GC.getCachedINT(GD_MAX_WORLD_WONDERS_PER_CITY))
	{
		return true;
	}

	return false;
}


bool CvCity::isTeamWondersMaxed() const
{
	if (GC.getGameINLINE().isOption(GAMEOPTION_ONE_CITY_CHALLENGE) && isHuman())
	{
		return false;
	}

	if (GC.getCachedINT(GD_MAX_TEAM_WONDERS_PER_CITY) == -1)
	{
		return false;
	}

	if (getNumTeamWonders() >= GC.getCachedINT(GD_MAX_TEAM_WONDERS_PER_CITY))
	{
		return true;
	}

	return false;
}


bool CvCity::isNationalWondersMaxed() const
{
	int iMaxNumWonders = (GC.getGameINLINE().isOption(GAMEOPTION_ONE_CITY_CHALLENGE) && isHuman()) ? GC.getCachedINT(GD_MAX_NATIONAL_WONDERS_PER_CITY_FOR_OCC) : GC.getCachedINT(GD_MAX_NATIONAL_WONDERS_PER_CITY);

	if (iMaxNumWonders == -1)
	{
		return false;
	}

	if (getNumNationalWonders() >= iMaxNumWonders)
	{
		return true;
	}

	return false;
}


bool CvCity::isBuildingsMaxed() const
{
	if (GC.getGameINLINE().isOption(GAMEOPTION_ONE_CITY_CHALLENGE) && isHuman())
	{
		return false;
	}

	if (GC.getCachedINT(GD_MAX_BUILDINGS_PER_CITY) == -1)
	{
		return false;
	}

	if (getNumBuildings() >= GC.getCachedINT(GD_MAX_BUILDINGS_PER_CITY))
	{
		return true;
	}

	return false;
}


// MOD - START - Building Replacement
bool CvCity::isObsoleteBuilding(BuildingTypes eIndex) const
{
	return isBuildingReplaced(eIndex) || GET_TEAM(getTeam()).isObsoleteBuilding(eIndex);
}
// MOD - END - Building Replacement


// MOD - START - Building Disablement
bool CvCity::isDisabledBuilding(BuildingTypes eIndex, bool bIgnorePower, bool bIgnoreReligion, bool bIgnoreCivic) const
{
	CvBuildingInfo& kBuilding = GC.getBuildingInfo(eIndex);

	// MOD - START - Advanced Building Prerequisites (Power)
	if (!bIgnorePower)
	{
		if (kBuilding.isInactiveWithoutPower())
		{
			if (!isPower())
			{
				return true;
			}
		}
	}
	// MOD - END - Advanced Building Prerequisites (Power)

	// MOD - START - Advanced Building Prerequisites (Religion)
	if (!bIgnoreReligion)
	{
		if (kBuilding.isInactiveWithoutPrereqStateReligion())
		{
			ReligionTypes eReligion = GET_PLAYER(getOwnerINLINE()).getStateReligion();
			if (eReligion != kBuilding.getStateReligion())
			{
				return true;
			}
		}
	}
	// MOD - END - Advanced Building Prerequisites (Religion)

	// MOD - START - Advanced Building Prerequisites (Civic)
	if (!bIgnoreCivic)
	{
		if (kBuilding.isInactiveWithoutCivicPrereqs())
		{
			for (int iPre = 0; iPre < kBuilding.getNumPrereqAndCivics(); iPre++)
			{
				CivicTypes ePrereqAndCivic = (CivicTypes)kBuilding.getPrereqAndCivics(iPre);
				if (!GET_PLAYER(getOwnerINLINE()).isCivic(ePrereqAndCivic))
				{
					return true;
				}
			}
		}
	}
	// MOD - END - Advanced Building Prerequisites (Civic)

	// MOD - START - Holy City Migration
	if (kBuilding.getHolyCity() != NO_RELIGION)
	{
		if (!isHolyCity((ReligionTypes)(kBuilding.getHolyCity())))
		{
			return true;
		}
	}
	// MOD - END - Holy City Migration

	// MOD - START - RI - Exclusive power plants
	// Kept last: getActivePowerPlant() reads getBuildingDisablementCount() directly
	// rather than calling back into this function.
	if (isSupersededPowerPlant(eIndex))
	{
		return true;
	}
	// MOD - END - RI - Exclusive power plants

	return (getBuildingDisablementCount(eIndex) > 0);
}
// MOD - END - Building Disablement


bool CvCity::canTrain(UnitTypes eUnit, bool bContinue, bool bTestVisible, bool bIgnoreCost, bool bIgnoreUpgrades, bool bForUpgrade, bool bIgnoreCivic) const
{
	if (eUnit == NO_UNIT)
	{
		return false;
	}

	if(GC.getUSE_CAN_TRAIN_CALLBACK())
	{
		CyCity* pyCity = new CyCity((CvCity*)this);
		CyArgsList argsList;
		argsList.add(gDLL->getPythonIFace()->makePythonObject(pyCity));	// pass in city class
		argsList.add(eUnit);
		argsList.add(bContinue);
		argsList.add(bTestVisible);
		argsList.add(bIgnoreCost);
		argsList.add(bIgnoreUpgrades);
		long lResult=0;
		gDLL->getPythonIFace()->callFunction(PYGameModule, "canTrain", argsList.makeFunctionArgs(), &lResult);
		delete pyCity;	// python fxn must not hold on to this pointer 
		if (lResult == 1)
		{
			return true;
		}
	}

	if (!(GET_PLAYER(getOwnerINLINE()).canTrain(eUnit, bContinue, bTestVisible, bIgnoreCost, bForUpgrade, bIgnoreCivic)))
	{
		return false;
	}

	// MOD - START - RI - No mounted barbs without horses
	// Same rule as the barbarian spawn loop in CvGame::createBarbarianCombatUnits: no mounted barbarians on a landmass
	// that has no horse resource. RI mounted units carry no horse prereq of their own, so without this a New World
	// barbarian city simply trains horse archers. Cheap tests first - this only reaches the lookups for barbarians.
	if (isBarbarian())
	{
		const UnitCombatTypes eUnitCombat = (UnitCombatTypes)GC.getUnitInfo(eUnit).getUnitCombatType();
		if (eUnitCombat != NO_UNITCOMBAT &&
			(eUnitCombat == (UnitCombatTypes)GC.getInfoTypeForString("UNITCOMBAT_MOUNTED") ||
			 eUnitCombat == (UnitCombatTypes)GC.getInfoTypeForString("UNITCOMBAT_MOUNTED_LIGHT")))
		{
			const BonusTypes eHorse = (BonusTypes)GC.getInfoTypeForString("BONUS_HORSE");
			if (eHorse != NO_BONUS && area() != NULL && area()->getNumBonuses(eHorse) == 0)
			{
				return false;
			}
		}
	}
	// MOD - END - RI - No mounted barbs without horses

	if (!GC.getUnitInfo(eUnit).isIgnoreUpgrades())
	{	
		if (!bIgnoreUpgrades)
		{
			if (allUpgradesAvailable(eUnit) != NO_UNIT)
			{
				return false;
			}
		}
	}
	
	if (!plot()->canTrain(eUnit, bContinue, bTestVisible))
	{
		return false;
	}

	if(GC.getUSE_CANNOT_TRAIN_CALLBACK())
	{
		CyCity *pyCity = new CyCity((CvCity*)this);
		CyArgsList argsList2; // XXX
		argsList2.add(gDLL->getPythonIFace()->makePythonObject(pyCity));	// pass in city class
		argsList2.add(eUnit);
		argsList2.add(bContinue);
		argsList2.add(bTestVisible);
		argsList2.add(bIgnoreCost);
		argsList2.add(bIgnoreUpgrades);
		long lResult=0;
		gDLL->getPythonIFace()->callFunction(PYGameModule, "cannotTrain", argsList2.makeFunctionArgs(), &lResult);
		delete pyCity;	// python fxn must not hold on to this pointer 
		if (lResult == 1)
		{
			return false;
		}
	}

	return true;
}

bool CvCity::canTrain(UnitCombatTypes eUnitCombat) const
{
	for (int i = 0; i < GC.getNumUnitClassInfos(); i++)
	{
		UnitTypes eUnit = (UnitTypes)GC.getCivilizationInfo(getCivilizationType()).getCivilizationUnits(i);

		if (NO_UNIT != eUnit)
		{
			if (GC.getUnitInfo(eUnit).getUnitCombatType() == eUnitCombat)
			{
				if (canTrain(eUnit))
				{
					return true;
				}
			}
		}
	}

	return false;
}


// MOD - START - Advanced Building Prerequisites (Civic)
//bool CvCity::canConstruct(BuildingTypes eBuilding, bool bContinue, bool bTestVisible, bool bIgnoreCost, bool bIgnoreTech) const
bool CvCity::canConstruct(BuildingTypes eBuilding, bool bContinue, bool bTestVisible, bool bIgnoreCost, bool bIgnoreTech, bool bIgnoreCivic) const
// MOD - END - Advanced Building Prerequisites (Civic)
{
	CorporationTypes eCorporation;

	if (eBuilding == NO_BUILDING)
	{
		return false;
	}

	if(GC.getUSE_CAN_CONSTRUCT_CALLBACK())
	{
		CyCity* pyCity = new CyCity((CvCity*)this);
		CyArgsList argsList;
		argsList.add(gDLL->getPythonIFace()->makePythonObject(pyCity));	// pass in city class
		argsList.add(eBuilding);
		argsList.add(bContinue);
		argsList.add(bTestVisible);
		argsList.add(bIgnoreCost);
		long lResult=0;
		gDLL->getPythonIFace()->callFunction(PYGameModule, "canConstruct", argsList.makeFunctionArgs(), &lResult);
		delete pyCity;	// python fxn must not hold on to this pointer 
		if (lResult == 1)
		{
			return true;
		}
	}

	const CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);

	// MOD - START - Advanced Building Prerequisites (Civic)
	//if (!(GET_PLAYER(getOwnerINLINE()).canConstruct(eBuilding, bContinue, bTestVisible, bIgnoreCost, bIgnoreTech)))
	if (!(GET_PLAYER(getOwnerINLINE()).canConstruct(eBuilding, bContinue, bTestVisible, bIgnoreCost, bIgnoreTech, bIgnoreCivic)))
	// MOD - END - Advanced Building Prerequisites (Civic)
	{
		return false;
	}

	if (getNumBuilding(eBuilding) >= GC.getCITY_MAX_NUM_BUILDINGS())
	{
		return false;
	}

	// MOD - START - Building Replacement
	if (isBuildingReplaced(eBuilding))
	{
		return false;
	}
	// MOD - END - Building Replacement

	if (kBuilding.isStateReligion())
	{
		ReligionTypes eStateReligion = GET_PLAYER(getOwnerINLINE()).getStateReligion();
		if (NO_RELIGION == eStateReligion || !isHasReligion(eStateReligion))
		{
			return false;
		}
	}

	if (kBuilding.getPrereqReligion() != NO_RELIGION)
	{
		if (!(isHasReligion((ReligionTypes)(kBuilding.getPrereqReligion()))))
		{
			return false;
		}
	}

	// MOD - START - RI - Religion Rework
	// Monasteries and the like need a zealous enough clergy to found them; existing ones keep working.
	// Checked only for actual building, so the building stays listed with the reason shown - and not for
	// the building under construction right now, so one started on a rally survives the rally fading.
	if (!bTestVisible && kBuilding.getPrereqLocalReligionZeal() > 0 && getProductionBuilding() != eBuilding)
	{
		ReligionTypes eZealReligion = kBuilding.getReligionForStats();
		if (eZealReligion == NO_RELIGION || getReligionZeal(eZealReligion) < kBuilding.getPrereqLocalReligionZeal())
		{
			return false;
		}
	}
	// MOD - END - RI - Religion Rework
	
	if (kBuilding.getNukeModifier() > 0)
	{
		if (!(GC.getGameINLINE().isNukesValid()))
		{
			return false;
		}
	}	

	eCorporation = (CorporationTypes)kBuilding.getPrereqCorporation();
	if (eCorporation != NO_CORPORATION)
	{
		if (!isHasCorporation(eCorporation))
		{
			return false;
		}
	}

	eCorporation = (CorporationTypes)kBuilding.getFoundsCorporation();
	if (eCorporation != NO_CORPORATION)
	{
		if (GC.getGameINLINE().isCorporationFounded(eCorporation))
		{
			return false;
		}

		for (int iCorporation = 0; iCorporation < GC.getNumCorporationInfos(); ++iCorporation)
		{
			if (isHeadquarters((CorporationTypes)iCorporation))
			{
				if (GC.getGameINLINE().isCompetingCorporation((CorporationTypes)iCorporation, eCorporation))
				{
					return false;
				}
			}
		}
	}

	if (!isValidBuildingLocation(eBuilding))
	{
		return false;
	}

	if (kBuilding.isGovernmentCenter())
	{
		if (isGovernmentCenter())
		{
			return false;
		}
	}

	if (kBuilding.getSpecialBuildingType() != NO_SPECIALBUILDING)
	{	
		const CvSpecialBuildingInfo& kSpecialBuilding = GC.getSpecialBuildingInfo((SpecialBuildingTypes) kBuilding.getSpecialBuildingType());
		// MOD - START - RI - Visible exclusive science works
		// Science works have no production cost, so only a great person's button sees this: it stays listed and greys out
		//if (kSpecialBuilding.isExclusive())
		if (kSpecialBuilding.isExclusive() && !(bTestVisible && kSpecialBuilding.isScientific()))
		// MOD - END - RI - Visible exclusive science works
		{
			if (!(kSpecialBuilding.isScientific() && GET_PLAYER(getOwnerINLINE()).isUnlimitedScienceWorks()))
			{
				int iI;
				for (iI = 0; iI < GC.getNumBuildingInfos(); iI++)
				{
					if (getNumActiveBuilding((BuildingTypes)iI) > 0)
					{
						if (GC.getBuildingInfo((BuildingTypes)iI).getSpecialBuildingType() == kBuilding.getSpecialBuildingType())
						{
							return false;
						}
					}
				}
			}
		}
		if (kSpecialBuilding.isFeudal())
		{
			if (GET_PLAYER(getOwnerINLINE()).getFeudalBuildingsBuilt() >= GET_PLAYER(getOwnerINLINE()).getBaseFeudalBuildings())
			{
				return false;
			}
			if (isGovernmentCenter())
			{
				return false;
			}
		}
	}

	// MOD - START - RI - Bonus In Radius
	// Hidden when the resource is nowhere in the radius; greyed out below when it is there but not owned
	if (kBuilding.isPrereqBonusInRadius() && !hasPrereqBonusInRadius(eBuilding, false))
	{
		return false;
	}
	// MOD - END - RI - Bonus In Radius

	if (!bTestVisible)
	{
		if (!bContinue)
		{
			if (getFirstBuildingOrder(eBuilding) != -1)
			{
				return false;
			}
		}

		if (!(GC.getBuildingClassInfo((BuildingClassTypes)(kBuilding.getBuildingClassType())).isNoLimit()))
		{
			if (isWorldWonderClass((BuildingClassTypes)(kBuilding.getBuildingClassType())))
			{
				if (isWorldWondersMaxed())
				{
					return false;
				}
			}
			else if (isTeamWonderClass((BuildingClassTypes)(kBuilding.getBuildingClassType())))
			{
				if (isTeamWondersMaxed())
				{
					return false;
				}
			}
			else if (isNationalWonderClass((BuildingClassTypes)(kBuilding.getBuildingClassType())))
			{
				if (isNationalWondersMaxed())
				{
					return false;
				}
			}
			else
			{
				if (isBuildingsMaxed())
				{
					return false;
				}
			}
		}

		if (kBuilding.getHolyCity() != NO_RELIGION)
		{
			if (!isHolyCity(((ReligionTypes)(kBuilding.getHolyCity()))))
			{
				return false;
			}
		}

		// MOD - START - Advanced Building Prerequisites (Bonus)
		for (int iPre = 0; iPre < kBuilding.getNumPrereqAndBonuses(); iPre++)
		{
			if (!hasBonus((BonusTypes)kBuilding.getPrereqAndBonuses(iPre)))
			{
				return false;
			}
		}
		// MOD - END - Advanced Building Prerequisites (Bonus)

		// MOD - START - Advanced Building Prerequisites (Power)
		if (kBuilding.isPrereqPower())
		{
			if (!isPower())
			{
				return false;
			}
		}
		// MOD - END - Advanced Building Prerequisites (Power)


		if (kBuilding.isPrereqNoReligion())
		{
			ReligionTypes eStateReligion = GET_PLAYER(getOwnerINLINE()).getStateReligion();
			if (!(NO_RELIGION == eStateReligion))
			{
				return false;
			}
		}

		eCorporation = (CorporationTypes)kBuilding.getFoundsCorporation();
		if (eCorporation != NO_CORPORATION)
		{
			if (GC.getGameINLINE().isCorporationFounded(eCorporation))
			{
				return false;
			}

			if (GET_PLAYER(getOwnerINLINE()).isNoCorporations())
			{
				return false;
			}

			bool bValid = false;
			for (int i = 0; i < GC.getNUM_CORPORATION_PREREQ_BONUSES(); ++i)
			{
				BonusTypes eBonus = (BonusTypes)GC.getCorporationInfo(eCorporation).getPrereqBonus(i);
				if (NO_BONUS != eBonus)
				{
					if (hasBonus(eBonus))
					{
						bValid = true;
						break;
					}
				}
			}

			if (!bValid)
			{
				return false;
			}
		}

		if (plot()->getLatitude() > kBuilding.getMaxLatitude())
		{
			return false;
		}

		if (plot()->getLatitude() < kBuilding.getMinLatitude())
		{
			return false;
		}

		// MOD - START - Advanced Building Prerequisites (Bonus)
		if (kBuilding.getNumPrereqOrBonuses() > 0)
		{
			bool bNeedsBonus = true;

			for (int iPre = 0; iPre < kBuilding.getNumPrereqOrBonuses(); iPre++)
			{
				if (hasBonus((BonusTypes)kBuilding.getPrereqOrBonuses(iPre)))
				{
					bNeedsBonus = false;
					break;
				}
			}

			if (bNeedsBonus)
			{
				return false;
			}
		}
		// MOD - END - Advanced Building Prerequisites (Bonus)

		// MOD - START - RI - Bonus In Radius
		if (kBuilding.isPrereqBonusInRadius() && !hasPrereqBonusInRadius(eBuilding))
		{
			return false;
		}
		// MOD - END - RI - Bonus In Radius

		// MOD - START - Bonus Converters
		if (kBuilding.isBonusConverter())
		{
			if (!canConstructBonusConverter(eBuilding))
			{
				return false;
			}
		}
		// MOD - END - Bonus Converters

		// MOD - START - Advanced Building Prerequisites
		const CvCivilizationInfo& kCivilization = GC.getCivilizationInfo(getCivilizationType());
		for (int iPre = 0; iPre < kBuilding.getNumPrereqAndBuildingClasses(); iPre++)
		{
			BuildingClassTypes eLoopBuildingClass = (BuildingClassTypes)kBuilding.getPrereqAndBuildingClasses(iPre);
			BuildingTypes eLoopBuilding = (BuildingTypes)(kCivilization.getCivilizationBuildings(eLoopBuildingClass));

			if (eLoopBuilding != NO_BUILDING)
			{
				if (getNumBuilding(eLoopBuilding) == 0 /* && (bContinue || (getFirstBuildingOrder(ePrereqBuilding) == -1))*/)
				{
					return false;
				}
			}
		}
		// MOD - END - Advanced Building Prerequisites
	}

	if(GC.getUSE_CANNOT_CONSTRUCT_CALLBACK())
	{
		CyCity *pyCity = new CyCity((CvCity*)this);
		CyArgsList argsList2; // XXX
		argsList2.add(gDLL->getPythonIFace()->makePythonObject(pyCity));	// pass in city class
		argsList2.add(eBuilding);
		argsList2.add(bContinue);
		argsList2.add(bTestVisible);
		argsList2.add(bIgnoreCost);
		long lResult=0;
		gDLL->getPythonIFace()->callFunction(PYGameModule, "cannotConstruct", argsList2.makeFunctionArgs(), &lResult);
		delete pyCity;	// python fxn must not hold on to this pointer 
		if (lResult == 1)
		{
			return false;
		}
	}

	return true;
}


bool CvCity::canCreate(ProjectTypes eProject, bool bContinue, bool bTestVisible) const
{
	CyCity* pyCity = new CyCity((CvCity*)this);
	CyArgsList argsList;
	argsList.add(gDLL->getPythonIFace()->makePythonObject(pyCity));	// pass in city class
	argsList.add(eProject);
	argsList.add(bContinue);
	argsList.add(bTestVisible);
	long lResult=0;
	gDLL->getPythonIFace()->callFunction(PYGameModule, "canCreate", argsList.makeFunctionArgs(), &lResult);
	delete pyCity;	// python fxn must not hold on to this pointer 
	if (lResult == 1)
	{
		return true;
	}

	if (!(GET_PLAYER(getOwnerINLINE()).canCreate(eProject, bContinue, bTestVisible)))
	{
		return false;
	}

	pyCity = new CyCity((CvCity*)this);
	CyArgsList argsList2; // XXX
	argsList2.add(gDLL->getPythonIFace()->makePythonObject(pyCity));	// pass in city class
	argsList2.add(eProject);
	argsList2.add(bContinue);
	argsList2.add(bTestVisible);
	lResult=0;
	gDLL->getPythonIFace()->callFunction(PYGameModule, "cannotCreate", argsList2.makeFunctionArgs(), &lResult);
	delete pyCity;	// python fxn must not hold on to this pointer 
	if (lResult == 1)
	{
		return false;
	}

	return true;
}


bool CvCity::canMaintain(ProcessTypes eProcess, bool bContinue) const
{
	CyCity* pyCity = new CyCity((CvCity*)this);
	CyArgsList argsList;
	argsList.add(gDLL->getPythonIFace()->makePythonObject(pyCity));	// pass in city class
	argsList.add(eProcess);
	argsList.add(bContinue);
	long lResult=0;
	gDLL->getPythonIFace()->callFunction(PYGameModule, "canMaintain", argsList.makeFunctionArgs(), &lResult);
	delete pyCity;	// python fxn must not hold on to this pointer 
	if (lResult == 1)
	{
		return true;
	}

	if (!(GET_PLAYER(getOwnerINLINE()).canMaintain(eProcess, bContinue)))
	{
		return false;
	}

	pyCity = new CyCity((CvCity*)this);
	CyArgsList argsList2; // XXX
	argsList2.add(gDLL->getPythonIFace()->makePythonObject(pyCity));	// pass in city class
	argsList2.add(eProcess);
	argsList2.add(bContinue);
	lResult=0;
	gDLL->getPythonIFace()->callFunction(PYGameModule, "cannotMaintain", argsList2.makeFunctionArgs(), &lResult);
	delete pyCity;	// python fxn must not hold on to this pointer 
	if (lResult == 1)
	{
		return false;
	}

	return true;
}


bool CvCity::canJoin() const
{
	return true;
}


int CvCity::getFoodTurnsLeft() const
{
	int iFoodLeft;
	int iTurnsLeft;

	iFoodLeft = (growthThreshold() - getFood());

	if (foodDifference() <= 0)
	{
		return iFoodLeft;
	}

	iTurnsLeft = (iFoodLeft / foodDifference());

	if ((iTurnsLeft * foodDifference()) <  iFoodLeft)
	{
		iTurnsLeft++;
	}

	return std::max(1, iTurnsLeft);
}


bool CvCity::isProduction() const
{
	return (headOrderQueueNode() != NULL);
}


bool CvCity::isProductionLimited() const
{
	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	if (pOrderNode != NULL)
	{
		switch (pOrderNode->m_data.eOrderType)
		{
		case ORDER_TRAIN:
			return isLimitedUnitClass((UnitClassTypes)(GC.getUnitInfo((UnitTypes)(pOrderNode->m_data.iData1)).getUnitClassType()));
			break;

		case ORDER_CONSTRUCT:
			return isLimitedWonderClass((BuildingClassTypes)(GC.getBuildingInfo((BuildingTypes)(pOrderNode->m_data.iData1)).getBuildingClassType()));
			break;

		case ORDER_CREATE:
			return isLimitedProject((ProjectTypes)(pOrderNode->m_data.iData1));
			break;

		case ORDER_MAINTAIN:
			break;

		default:
			FAssertMsg(false, "pOrderNode->m_data.eOrderType failed to match a valid option");
			break;
		}
	}

	return false;
}


bool CvCity::isProductionUnit() const
{
	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	if (pOrderNode != NULL)
	{
		return (pOrderNode->m_data.eOrderType == ORDER_TRAIN);
	}

	return false;
}


bool CvCity::isProductionBuilding() const
{
	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	if (pOrderNode != NULL)
	{
		return (pOrderNode->m_data.eOrderType == ORDER_CONSTRUCT);
	}

	return false;
}


bool CvCity::isProductionProject() const
{
	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	if (pOrderNode != NULL)
	{
		return (pOrderNode->m_data.eOrderType == ORDER_CREATE);
	}

	return false;
}


bool CvCity::isProductionProcess() const
{
	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	if (pOrderNode != NULL)
	{
		return (pOrderNode->m_data.eOrderType == ORDER_MAINTAIN);
	}

	return false;
}


bool CvCity::canContinueProduction(OrderData order)
{
	switch (order.eOrderType)
	{
	case ORDER_TRAIN:
		return canTrain((UnitTypes)(order.iData1), true);
		break;

	case ORDER_CONSTRUCT:
		return canConstruct((BuildingTypes)(order.iData1), true);
		break;

	case ORDER_CREATE:
		return canCreate((ProjectTypes)(order.iData1), true);
		break;

	case ORDER_MAINTAIN:
		return canMaintain((ProcessTypes)(order.iData1), true);
		break;

	default:
		FAssertMsg(false, "order.eOrderType failed to match a valid option");
		break;
	}

	return false;
}


int CvCity::getProductionExperience(UnitTypes eUnit) const
{
	int iExperience;

	iExperience = getFreeExperience();
	iExperience += GET_PLAYER(getOwnerINLINE()).getFreeExperience();
	iExperience += getSpecialistFreeExperience(); // K-Mod (moved from below)

	if (eUnit != NO_UNIT)
	{
		if (GC.getUnitInfo(eUnit).getUnitCombatType() != NO_UNITCOMBAT)
		{
			iExperience += getUnitCombatFreeExperience((UnitCombatTypes)(GC.getUnitInfo(eUnit).getUnitCombatType()));
			// MOD - START - Player UnitCombat Free Experience
			iExperience += GET_PLAYER(getOwnerINLINE()).getUnitCombatFreeExperience((UnitCombatTypes)(GC.getUnitInfo(eUnit).getUnitCombatType()));
			// MOD - END - Player UnitCombat Free Experience
		}
		iExperience += getDomainFreeExperience((DomainTypes)(GC.getUnitInfo(eUnit).getDomainType()));

		//iExperience += getSpecialistFreeExperience();
	}

	if (GET_PLAYER(getOwnerINLINE()).getStateReligion() != NO_RELIGION)
	{
		if (isHasReligion(GET_PLAYER(getOwnerINLINE()).getStateReligion()))
		{
			iExperience += GET_PLAYER(getOwnerINLINE()).getStateReligionFreeExperience();
		}
	}

	return std::max(0, iExperience);
}


void CvCity::addProductionExperience(CvUnit* pUnit, bool bConscript)
{
	int iI;

	if (pUnit->canAcquirePromotionAny())
	{
		pUnit->changeExperience(getProductionExperience(pUnit->getUnitType()) / ((bConscript) ? 2 : 1));
	}

	for (iI = 0; iI < GC.getNumPromotionInfos(); iI++)
	{
		if (isFreePromotion((PromotionTypes)iI))
		{
			if ((pUnit->getUnitCombatType() != NO_UNITCOMBAT) && GC.getPromotionInfo((PromotionTypes)iI).getUnitCombat(pUnit->getUnitCombatType()))
			{
				pUnit->setHasPromotion(((PromotionTypes)iI), true);
			}
		}
	}

	pUnit->testPromotionReady();
}


UnitTypes CvCity::getProductionUnit() const
{
	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	if (pOrderNode != NULL)
	{
		switch (pOrderNode->m_data.eOrderType)
		{
		case ORDER_TRAIN:
			return ((UnitTypes)(pOrderNode->m_data.iData1));
			break;

		case ORDER_CONSTRUCT:
		case ORDER_CREATE:
		case ORDER_MAINTAIN:
			break;

		default:
			FAssertMsg(false, "pOrderNode->m_data.eOrderType failed to match a valid option");
			break;
		}
	}

	return NO_UNIT;
}


UnitAITypes CvCity::getProductionUnitAI() const
{
	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	if (pOrderNode != NULL)
	{
		switch (pOrderNode->m_data.eOrderType)
		{
		case ORDER_TRAIN:
			return ((UnitAITypes)(pOrderNode->m_data.iData2));
			break;

		case ORDER_CONSTRUCT:
		case ORDER_CREATE:
		case ORDER_MAINTAIN:
			break;

		default:
			FAssertMsg(false, "pOrderNode->m_data.eOrderType failed to match a valid option");
			break;
		}
	}

	return NO_UNITAI;
}


BuildingTypes CvCity::getProductionBuilding() const
{
	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	if (pOrderNode != NULL)
	{
		switch (pOrderNode->m_data.eOrderType)
		{
		case ORDER_TRAIN:
			break;

		case ORDER_CONSTRUCT:
			return ((BuildingTypes)(pOrderNode->m_data.iData1));
			break;

		case ORDER_CREATE:
		case ORDER_MAINTAIN:
			break;

		default:
			FAssertMsg(false, "pOrderNode->m_data.eOrderType failed to match a valid option");
			break;
		}
	}

	return NO_BUILDING;
}


ProjectTypes CvCity::getProductionProject() const
{
	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	if (pOrderNode != NULL)
	{
		switch (pOrderNode->m_data.eOrderType)
		{
		case ORDER_TRAIN:
		case ORDER_CONSTRUCT:
			break;

		case ORDER_CREATE:
			return ((ProjectTypes)(pOrderNode->m_data.iData1));
			break;

		case ORDER_MAINTAIN:
			break;

		default:
			FAssertMsg(false, "pOrderNode->m_data.eOrderType failed to match a valid option");
			break;
		}
	}

	return NO_PROJECT;
}


ProcessTypes CvCity::getProductionProcess() const
{
	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	if (pOrderNode != NULL)
	{
		switch (pOrderNode->m_data.eOrderType)
		{
		case ORDER_TRAIN:
		case ORDER_CONSTRUCT:
		case ORDER_CREATE:
			break;

		case ORDER_MAINTAIN:
			return ((ProcessTypes)(pOrderNode->m_data.iData1));
			break;

		default:
			FAssertMsg(false, "pOrderNode->m_data.eOrderType failed to match a valid option");
			break;
		}
	}

	return NO_PROCESS;
}


const wchar* CvCity::getProductionName() const
{
	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	if (pOrderNode != NULL)
	{
		switch (pOrderNode->m_data.eOrderType)
		{
		case ORDER_TRAIN:
			return GC.getUnitInfo((UnitTypes) pOrderNode->m_data.iData1).getDescription();
			break;

		case ORDER_CONSTRUCT:
			return GC.getBuildingInfo((BuildingTypes) pOrderNode->m_data.iData1).getDescription();
			break;

		case ORDER_CREATE:
			return GC.getProjectInfo((ProjectTypes) pOrderNode->m_data.iData1).getDescription();
			break;

		case ORDER_MAINTAIN:
			return GC.getProcessInfo((ProcessTypes) pOrderNode->m_data.iData1).getDescription();
			break;

		default:
			FAssertMsg(false, "pOrderNode->m_data.eOrderType failed to match a valid option");
			break;
		}
	}

	return L"";
}


int CvCity::getGeneralProductionTurnsLeft() const
{
	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	if (pOrderNode != NULL)
	{
		switch (pOrderNode->m_data.eOrderType)
		{
		case ORDER_TRAIN:
			return getProductionTurnsLeft((UnitTypes)pOrderNode->m_data.iData1, 0);
			break;

		case ORDER_CONSTRUCT:
			return getProductionTurnsLeft((BuildingTypes)pOrderNode->m_data.iData1, 0);
			break;

		case ORDER_CREATE:
			return getProductionTurnsLeft((ProjectTypes)pOrderNode->m_data.iData1, 0);
			break;

		case ORDER_MAINTAIN:
			return 0;
			break;

		default:
			FAssertMsg(false, "pOrderNode->m_data.eOrderType failed to match a valid option");
			break;
		}
	}

	return 0;
}


const wchar* CvCity::getProductionNameKey() const
{
	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	if (pOrderNode != NULL)
	{
		switch (pOrderNode->m_data.eOrderType)
		{
		case ORDER_TRAIN:
			return GC.getUnitInfo((UnitTypes) pOrderNode->m_data.iData1).getTextKeyWide();
			break;

		case ORDER_CONSTRUCT:
			return GC.getBuildingInfo((BuildingTypes) pOrderNode->m_data.iData1).getTextKeyWide();
			break;

		case ORDER_CREATE:
			return GC.getProjectInfo((ProjectTypes) pOrderNode->m_data.iData1).getTextKeyWide();
			break;

		case ORDER_MAINTAIN:
			return GC.getProcessInfo((ProcessTypes) pOrderNode->m_data.iData1).getTextKeyWide();
			break;

		default:
			FAssertMsg(false, "pOrderNode->m_data.eOrderType failed to match a valid option");
			break;
		}
	}

	return L"";
}


bool CvCity::isFoodProduction() const
{
	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	if (pOrderNode != NULL)
	{
		switch (pOrderNode->m_data.eOrderType)
		{
		case ORDER_TRAIN:
			return isFoodProduction((UnitTypes)(pOrderNode->m_data.iData1));
			break;

		case ORDER_CONSTRUCT:
		case ORDER_CREATE:
		case ORDER_MAINTAIN:
			break;

		default:
			FAssertMsg(false, "pOrderNode->m_data.eOrderType failed to match a valid option");
			break;
		}
	}

	return false;
}


bool CvCity::isFoodProduction(UnitTypes eUnit) const
{
	if (GC.getUnitInfo(eUnit).isFoodProduction())
	{
		return true;
	}

	if (GET_PLAYER(getOwnerINLINE()).isMilitaryFoodProduction())
	{
		if (GC.getUnitInfo(eUnit).isMilitaryProduction())
		{
			return true;
		}
	}

	return false;
}


int CvCity::getFirstUnitOrder(UnitTypes eUnit) const
{
	int iCount = 0;

	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	while (pOrderNode != NULL)
	{
		if (pOrderNode->m_data.eOrderType == ORDER_TRAIN)
		{
			if (pOrderNode->m_data.iData1 == eUnit)
			{
				return iCount;
			}
		}

		iCount++;

		pOrderNode = nextOrderQueueNode(pOrderNode);
	}

	return -1;
}


int CvCity::getFirstBuildingOrder(BuildingTypes eBuilding) const
{
	int iCount = 0;

	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	while (pOrderNode != NULL)
	{
		if (pOrderNode->m_data.eOrderType == ORDER_CONSTRUCT)
		{
			if (pOrderNode->m_data.iData1 == eBuilding)
			{
				return iCount;
			}
		}

		iCount++;

		pOrderNode = nextOrderQueueNode(pOrderNode);
	}

	return -1;
}


int CvCity::getFirstProjectOrder(ProjectTypes eProject) const
{
	int iCount = 0;

	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	while (pOrderNode != NULL)
	{
		if (pOrderNode->m_data.eOrderType == ORDER_CREATE)
		{
			if (pOrderNode->m_data.iData1 == eProject)
			{
				return iCount;
			}
		}

		iCount++;

		pOrderNode = nextOrderQueueNode(pOrderNode);
	}

	return -1;
}


int CvCity::getNumTrainUnitAI(UnitAITypes eUnitAI) const
{
	int iCount = 0;

	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	while (pOrderNode != NULL)
	{
		if (pOrderNode->m_data.eOrderType == ORDER_TRAIN)
		{
			if (pOrderNode->m_data.iData2 == eUnitAI)
			{
				iCount++;
			}
		}

		pOrderNode = nextOrderQueueNode(pOrderNode);
	}

	return iCount;
}


int CvCity::getProduction() const
{
	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	if (pOrderNode != NULL)
	{
		switch (pOrderNode->m_data.eOrderType)
		{
		case ORDER_TRAIN:
			return getUnitProduction((UnitTypes)(pOrderNode->m_data.iData1));
			break;

		case ORDER_CONSTRUCT:
			return getBuildingProduction((BuildingTypes)(pOrderNode->m_data.iData1));
			break;

		case ORDER_CREATE:
			return getProjectProduction((ProjectTypes)(pOrderNode->m_data.iData1));
			break;

		case ORDER_MAINTAIN:
			break;

		default:
			FAssertMsg(false, "pOrderNode->m_data.eOrderType failed to match a valid option");
			break;
		}
	}

	return 0;
}


int CvCity::getProductionNeeded() const
{
	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	if (pOrderNode != NULL)
	{
		switch (pOrderNode->m_data.eOrderType)
		{
		case ORDER_TRAIN:
			return getProductionNeeded((UnitTypes)(pOrderNode->m_data.iData1));
			break;

		case ORDER_CONSTRUCT:
			return getProductionNeeded((BuildingTypes)(pOrderNode->m_data.iData1));
			break;

		case ORDER_CREATE:
			return getProductionNeeded((ProjectTypes)(pOrderNode->m_data.iData1));
			break;

		case ORDER_MAINTAIN:
			break;

		default:
			FAssertMsg(false, "pOrderNode->m_data.eOrderType failed to match a valid option");
			break;
		}
	}

	return MAX_INT;
}

int CvCity::getProductionNeeded(UnitTypes eUnit) const
{
	return GET_PLAYER(getOwnerINLINE()).getProductionNeeded(eUnit);
}

int CvCity::getProductionNeeded(BuildingTypes eBuilding) const
{
	int iProductionNeeded = GET_PLAYER(getOwnerINLINE()).getProductionNeeded(eBuilding);

	// Python cost modifier
	if (GC.getUSE_GET_BUILDING_COST_MOD_CALLBACK())
	{
		CyArgsList argsList;
		argsList.add(getOwnerINLINE());	// Player ID
		argsList.add(getID());	// City ID
		argsList.add(eBuilding);	// Building ID
		long lResult=0;
		gDLL->getPythonIFace()->callFunction(PYGameModule, "getBuildingCostMod", argsList.makeFunctionArgs(), &lResult);

		if (lResult > 1)
		{
			iProductionNeeded *= lResult;
			iProductionNeeded /= 100;
		}
	}

	return iProductionNeeded;
}

int CvCity::getProductionNeeded(ProjectTypes eProject) const
{
	return GET_PLAYER(getOwnerINLINE()).getProductionNeeded(eProject);
}

int CvCity::getProductionTurnsLeft() const
{
	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	if (pOrderNode != NULL)
	{
		switch (pOrderNode->m_data.eOrderType)
		{
		case ORDER_TRAIN:
			return getProductionTurnsLeft(((UnitTypes)(pOrderNode->m_data.iData1)), 0);
			break;

		case ORDER_CONSTRUCT:
			return getProductionTurnsLeft(((BuildingTypes)(pOrderNode->m_data.iData1)), 0);
			break;

		case ORDER_CREATE:
			return getProductionTurnsLeft(((ProjectTypes)(pOrderNode->m_data.iData1)), 0);
			break;

		case ORDER_MAINTAIN:
			break;

		default:
			FAssertMsg(false, "pOrderNode->m_data.eOrderType failed to match a valid option");
			break;
		}
	}

	return MAX_INT;
}


int CvCity::getProductionTurnsLeft(UnitTypes eUnit, int iNum) const
{
	int iProduction;
	int iFirstUnitOrder;
	int iProductionNeeded;
	int iProductionModifier;

	iProduction = 0;

	iFirstUnitOrder = getFirstUnitOrder(eUnit);

	if ((iFirstUnitOrder == -1) || (iFirstUnitOrder == iNum))
	{
		iProduction += getUnitProduction(eUnit);
	}

	iProductionNeeded = getProductionNeeded(eUnit);
	iProductionModifier = getProductionModifier(eUnit);

	return getProductionTurnsLeft(iProductionNeeded, iProduction, getProductionDifference(iProductionNeeded, iProduction, iProductionModifier, isFoodProduction(eUnit), (iNum == 0)), getProductionDifference(iProductionNeeded, iProduction, iProductionModifier, isFoodProduction(eUnit), false));
}


int CvCity::getProductionTurnsLeft(BuildingTypes eBuilding, int iNum) const
{
	int iProduction;
	int iFirstBuildingOrder;
	int iProductionNeeded;
	int iProductionModifier;

	iProduction = 0;

	iFirstBuildingOrder = getFirstBuildingOrder(eBuilding);

	if ((iFirstBuildingOrder == -1) || (iFirstBuildingOrder == iNum))
	{
		iProduction += getBuildingProduction(eBuilding);
	}

	iProductionNeeded = getProductionNeeded(eBuilding);

	iProductionModifier = getProductionModifier(eBuilding);

	return getProductionTurnsLeft(iProductionNeeded, iProduction, getProductionDifference(iProductionNeeded, iProduction, iProductionModifier, false, (iNum == 0)), getProductionDifference(iProductionNeeded, iProduction, iProductionModifier, false, false));
}


int CvCity::getProductionTurnsLeft(ProjectTypes eProject, int iNum) const
{
	int iProduction;
	int iFirstProjectOrder;
	int iProductionNeeded;
	int iProductionModifier;

	iProduction = 0;

	iFirstProjectOrder = getFirstProjectOrder(eProject);

	if ((iFirstProjectOrder == -1) || (iFirstProjectOrder == iNum))
	{
		iProduction += getProjectProduction(eProject);
	}

	iProductionNeeded = getProductionNeeded(eProject);
	iProductionModifier = getProductionModifier(eProject);

	return getProductionTurnsLeft(iProductionNeeded, iProduction, getProductionDifference(iProductionNeeded, iProduction, iProductionModifier, false, (iNum == 0)), getProductionDifference(iProductionNeeded, iProduction, iProductionModifier, false, false));
}


int CvCity::getProductionTurnsLeft(int iProductionNeeded, int iProduction, int iFirstProductionDifference, int iProductionDifference) const
{
	int iProductionLeft;
	int iTurnsLeft;

	iProductionLeft = std::max(0, (iProductionNeeded - iProduction - iFirstProductionDifference));

	if (iProductionDifference == 0)
	{
		return iProductionLeft + 1;
	}

	iTurnsLeft = (iProductionLeft / iProductionDifference);

	if ((iTurnsLeft * iProductionDifference) < iProductionLeft)
	{
		iTurnsLeft++;
	}

	iTurnsLeft++;

	return std::max(1, iTurnsLeft);
}


void CvCity::setProduction(int iNewValue)
{
	if (isProductionUnit())
	{
		setUnitProduction(getProductionUnit(), iNewValue);
	}
	else if (isProductionBuilding())
	{
		setBuildingProduction(getProductionBuilding(), iNewValue);
	}
	else if (isProductionProject())
	{
		setProjectProduction(getProductionProject(), iNewValue);
	}
}


void CvCity::changeProduction(int iChange)
{
	if (isProductionUnit())
	{
		changeUnitProduction(getProductionUnit(), iChange);
	}
	else if (isProductionBuilding())
	{
		changeBuildingProduction(getProductionBuilding(), iChange);
	}
	else if (isProductionProject())
	{
		changeProjectProduction(getProductionProject(), iChange);
	}
}


int CvCity::getProductionModifier() const
{
	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	if (pOrderNode != NULL)
	{
		switch (pOrderNode->m_data.eOrderType)
		{
		case ORDER_TRAIN:
			return getProductionModifier((UnitTypes)(pOrderNode->m_data.iData1));
			break;

		case ORDER_CONSTRUCT:
			return getProductionModifier((BuildingTypes)(pOrderNode->m_data.iData1));
			break;

		case ORDER_CREATE:
			return getProductionModifier((ProjectTypes)(pOrderNode->m_data.iData1));
			break;

		case ORDER_MAINTAIN:
			break;

		default:
			FAssertMsg(false, "pOrderNode->m_data.eOrderType failed to match a valid option");
			break;
		}
	}

	return 0;
}


int CvCity::getProductionModifier(UnitTypes eUnit) const
{
	const CvUnitInfo& kUnit = GC.getUnitInfo(eUnit);

	int iMultiplier = GET_PLAYER(getOwnerINLINE()).getProductionModifier(eUnit);

	iMultiplier += getDomainProductionModifier((DomainTypes)(kUnit.getDomainType()));

	if (kUnit.isMilitaryProduction())
	{
		iMultiplier += getMilitaryProductionModifier();
	}

	// MOD - START - Relation Caching
	for (int iRel = 0; iRel < kUnit.getNumRelatedBonuses(); iRel++)
	{
		BonusTypes eLoopBonus = (BonusTypes)kUnit.getRelatedBonuses(iRel);

		if (hasBonus(eLoopBonus))
		{
			iMultiplier += kUnit.getBonusProductionModifier(eLoopBonus);
		}
	}
	// MOD - END - Relation Caching

	if (GET_PLAYER(getOwnerINLINE()).getStateReligion() != NO_RELIGION)
	{
		if (isHasReligion(GET_PLAYER(getOwnerINLINE()).getStateReligion()))
		{
			iMultiplier += GET_PLAYER(getOwnerINLINE()).getStateReligionUnitProductionModifier();
		}
	}

/************************************************************************************************/
/* UNOFFICIAL_PATCH                       05/10/10                             jdog5000         */
/*                                                                                              */
/* For mods                                                                                     */
/************************************************************************************************/
//	return std::max(0, iMultiplier);
	return std::max(-50, iMultiplier);
/************************************************************************************************/
/* UNOFFICIAL_PATCH                        END                                                  */
/************************************************************************************************/
}


int CvCity::getProductionModifier(BuildingTypes eBuilding) const
{
	const CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);

	int iMultiplier = GET_PLAYER(getOwnerINLINE()).getProductionModifier(eBuilding);

	// MOD - START - Relation Caching
	for (int iRel = 0; iRel < kBuilding.getNumRelatedBonuses(); iRel++)
	{
		BonusTypes eLoopBonus = (BonusTypes)kBuilding.getRelatedBonuses(iRel);

		if (hasBonus(eLoopBonus))
		{
			iMultiplier += kBuilding.getBonusProductionModifier(eLoopBonus);
		}
	}
	// MOD - END - Relation Caching

	if (GET_PLAYER(getOwnerINLINE()).getStateReligion() != NO_RELIGION)
	{
		if (isHasReligion(GET_PLAYER(getOwnerINLINE()).getStateReligion()))
		{
			iMultiplier += GET_PLAYER(getOwnerINLINE()).getStateReligionBuildingProductionModifier();
		}
	}

/************************************************************************************************/
/* UNOFFICIAL_PATCH                       05/10/10                             jdog5000         */
/*                                                                                              */
/* For mods                                                                                     */
/************************************************************************************************/
//	return std::max(0, iMultiplier);
	return std::max(-50, iMultiplier);
/************************************************************************************************/
/* UNOFFICIAL_PATCH                        END                                                  */
/************************************************************************************************/
}


int CvCity::getProductionModifier(ProjectTypes eProject) const
{
	int iMultiplier = GET_PLAYER(getOwnerINLINE()).getProductionModifier(eProject);

	if (GC.getProjectInfo(eProject).isSpaceship())
	{
		iMultiplier += getSpaceProductionModifier();
	}

	for (int iI = 0; iI < GC.getNumBonusInfos(); iI++)
	{
		if (hasBonus((BonusTypes)iI))
		{
			iMultiplier += GC.getProjectInfo(eProject).getBonusProductionModifier(iI);
		}
	}

/************************************************************************************************/
/* UNOFFICIAL_PATCH                       05/10/10                             jdog5000         */
/*                                                                                              */
/* For mods                                                                                     */
/************************************************************************************************/
//	return std::max(0, iMultiplier);
	return std::max(-50, iMultiplier);
/************************************************************************************************/
/* UNOFFICIAL_PATCH                        END                                                  */
/************************************************************************************************/
}


int CvCity::getProductionDifference(int iProductionNeeded, int iProduction, int iProductionModifier, bool bFoodProduction, bool bOverflow) const
{
	if (isDisorder())
	{
		return 0;
	}

	int iFoodProduction = bFoodProduction ? std::max(0, getYieldRate(YIELD_FOOD) - foodConsumption()) : 0;

	int iOverflow = ((bOverflow) ? (getOverflowProduction() + getFeatureProduction()) : 0);

	return (((getBaseYieldRate(YIELD_PRODUCTION) + iOverflow) * getBaseYieldRateModifier(YIELD_PRODUCTION, iProductionModifier)) / 100 + iFoodProduction);

}


int CvCity::getCurrentProductionDifference(bool bIgnoreFood, bool bOverflow) const
{
	return getProductionDifference(getProductionNeeded(), getProduction(), getProductionModifier(), (!bIgnoreFood && isFoodProduction()), bOverflow);
}


int CvCity::getExtraProductionDifference(int iExtra) const
{
	return getExtraProductionDifference(iExtra, getProductionModifier());
}

int CvCity::getExtraProductionDifference(int iExtra, UnitTypes eUnit) const
{
	return getExtraProductionDifference(iExtra, getProductionModifier(eUnit));
}

int CvCity::getExtraProductionDifference(int iExtra, BuildingTypes eBuilding) const
{
	return getExtraProductionDifference(iExtra, getProductionModifier(eBuilding));
}

int CvCity::getExtraProductionDifference(int iExtra, ProjectTypes eProject) const
{
	return getExtraProductionDifference(iExtra, getProductionModifier(eProject));
}

int CvCity::getExtraProductionDifference(int iExtra, int iModifier) const
{
	return ((iExtra * getBaseYieldRateModifier(YIELD_PRODUCTION, iModifier)) / 100);
}


bool CvCity::canHurry(HurryTypes eHurry, bool bTestVisible) const
{
	if (!(GET_PLAYER(getOwnerINLINE()).canHurry(eHurry)))
	{
		return false;
	}

	if (isDisorder())
	{
		return false;
	}

	if (getProduction() >= getProductionNeeded())
	{
		return false;
	}

	// K-Mod. moved this check outside of !bTestVisible.
	if (!isProductionUnit() && !isProductionBuilding())
	{
		return false;
	}
	if (!bTestVisible)
	{
		/*if (!isProductionUnit() && !isProductionBuilding())
		{
			return false;
		}*/

		if (GET_PLAYER(getOwnerINLINE()).getGold() < hurryGold(eHurry))
		{
			return false;
		}

		if (maxHurryPopulation() < hurryPopulation(eHurry))
		{
			return false;
		}
	}

	return true;
}

bool CvCity::canHurryUnit(HurryTypes eHurry, UnitTypes eUnit, bool bIgnoreNew) const
{
	if (!(GET_PLAYER(getOwnerINLINE()).canHurry(eHurry)))
	{
		return false;
	}

	if (isDisorder())
	{
		return false;
	}

	if (getUnitProduction(eUnit) >= getProductionNeeded(eUnit))
	{
		return false;
	}

	if (GET_PLAYER(getOwnerINLINE()).getGold() < getHurryGold(eHurry, getHurryCost(false, eUnit, bIgnoreNew)))
	{
		return false;
	}

	if (maxHurryPopulation() < getHurryPopulation(eHurry, getHurryCost(true, eUnit, bIgnoreNew)))
	{
		return false;
	}

	return true;
}

bool CvCity::canHurryBuilding(HurryTypes eHurry, BuildingTypes eBuilding, bool bIgnoreNew) const
{
	if (!(GET_PLAYER(getOwnerINLINE()).canHurry(eHurry)))
	{
		return false;
	}

	if (isDisorder())
	{
		return false;
	}

	if (getBuildingProduction(eBuilding) >= getProductionNeeded(eBuilding))
	{
		return false;
	}

	if (GET_PLAYER(getOwnerINLINE()).getGold() < getHurryGold(eHurry, getHurryCost(false, eBuilding, bIgnoreNew)))
	{
		return false;
	}

	if (maxHurryPopulation() < getHurryPopulation(eHurry, getHurryCost(true, eBuilding, bIgnoreNew)))
	{
		return false;
	}

	return true;
}


void CvCity::hurry(HurryTypes eHurry)
{
	int iHurryGold;
	int iHurryPopulation;
	int iHurryAngerLength;

	if (!canHurry(eHurry))
	{
		return;
	}

	iHurryGold = hurryGold(eHurry);
	iHurryPopulation = hurryPopulation(eHurry);
	iHurryAngerLength = hurryAngerLength(eHurry);

	changeProduction(hurryProduction(eHurry));

	GET_PLAYER(getOwnerINLINE()).changeGold(-(iHurryGold));
	changePopulation(-(iHurryPopulation));

	changeHurryAngerTimer(iHurryAngerLength);

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      10/02/09                                jdog5000      */
/*                                                                                              */
/* AI logging                                                                                   */
/************************************************************************************************/
	if( gCityLogLevel >= 2 )
	{
		CvWStringBuffer szBuffer;
		CvWString szString;
		if (isProductionUnit())
		{
			szString = GC.getUnitInfo(getProductionUnit()).getDescription();
		}
		else if (isProductionBuilding())
		{
			szString = GC.getBuildingInfo(getProductionBuilding()).getDescription();
		}
		else if (isProductionProject())
		{
			szString = GC.getProjectInfo(getProductionProject()).getDescription();
		}

		logBBAI("    City %S hurrying production of %S at cost of %d pop, %d gold, %d anger length", getName().GetCString(), szString.GetCString(), iHurryPopulation, iHurryGold, iHurryAngerLength );
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

	if ((getOwnerINLINE() == GC.getGameINLINE().getActivePlayer()) && isCitySelected())
	{
		gDLL->getInterfaceIFace()->setDirty(SelectionButtons_DIRTY_BIT, true);
	}

	// MOD - START - Core Game Events
	applyGameEvent(GAMEEVENT_HURRY, eHurry);
	// MOD - END - Core Game Events

	// Python Event
	CvEventReporter::getInstance().cityHurry(this, eHurry);
}


UnitTypes CvCity::getConscriptUnit() const
{
	UnitTypes eLoopUnit;
	UnitTypes eBestUnit;
	int iValue;
	int iBestValue;
	int iI;

	long lConscriptUnit;
	
	iBestValue = 0;
	eBestUnit = NO_UNIT;

	for (iI = 0; iI < GC.getNumUnitClassInfos(); iI++)
	{
		eLoopUnit = (UnitTypes)GC.getCivilizationInfo(getCivilizationType()).getCivilizationUnits(iI);

		if (eLoopUnit != NO_UNIT)
		{
			if (canTrain(eLoopUnit))
			{
				iValue = GC.getUnitInfo(eLoopUnit).getConscriptionValue();

				if (iValue > iBestValue)
				{
					iBestValue = iValue;
					eBestUnit = eLoopUnit;
				}
			}
		}
	}

	// Allow the player to determine the conscripted unit type
	CyArgsList argsList;
	argsList.add(getOwnerINLINE());	// pass in player
	lConscriptUnit = -1;
	gDLL->getPythonIFace()->callFunction(PYGameModule, "getConscriptUnitType", argsList.makeFunctionArgs(),&lConscriptUnit);
	
	if (lConscriptUnit != -1)
	{
		eBestUnit = ((UnitTypes)lConscriptUnit);
	}

	return eBestUnit;
}


int CvCity::getConscriptPopulation() const
{
	UnitTypes eConscriptUnit;

	eConscriptUnit = getConscriptUnit();

	if (eConscriptUnit == NO_UNIT)
	{
		return 0;
	}

	if (GC.getCachedINT(GD_CONSCRIPT_POPULATION_PER_COST) == 0)
	{
		return 0;
	}

	return std::max(1, ((GC.getUnitInfo(eConscriptUnit).getProductionCost()) / GC.getCachedINT(GD_CONSCRIPT_POPULATION_PER_COST)));
}


int CvCity::conscriptMinCityPopulation() const
{
	int iPopulation;

	iPopulation = GC.getCachedINT(GD_CONSCRIPT_MIN_CITY_POPULATION);

	iPopulation += getConscriptPopulation();

	return iPopulation;
}


int CvCity::flatConscriptAngerLength() const
{
	int iAnger;

	iAnger = GC.getCachedINT(GD_CONSCRIPT_ANGER_DIVISOR);

	iAnger *= GC.getGameSpeedInfo(GC.getGameINLINE().getGameSpeedType()).getHurryConscriptAngerPercent();
	iAnger /= 100;

	return std::max(1, iAnger);
}


// MOD - START - Wartime Conscription
//bool CvCity::canConscript() const
bool CvCity::canConscript(bool bWarConscript) const
// MOD - END - Wartime Conscription
{
	if (isDisorder())
	{
		return false;
	}

	// MOD - START - Wartime Conscription
	if (!bWarConscript)
	{
	// MOD - END - Wartime Conscription
		// MOD - START - RI - Multiple drafts per city
		//if (isDrafted())
		//{
		//	return false;
		//}
		// MOD - END - RI - Multiple drafts per city

		// MOD - START - RI - Unlimited Conscription
		// Unlimited conscription lifts the per-turn draft limit, and with it the need for a civic that grants one
		//if (GET_PLAYER(getOwnerINLINE()).getConscriptCount() >= GET_PLAYER(getOwnerINLINE()).getMaxConscript())
		if (!GET_PLAYER(getOwnerINLINE()).isUnlimitedConscript() && GET_PLAYER(getOwnerINLINE()).getConscriptCount() >= GET_PLAYER(getOwnerINLINE()).getMaxConscript())
		// MOD - END - RI - Unlimited Conscription
		{
			return false;
		}

		if (getPopulation() <= getConscriptPopulation())
		{
			return false;
		}

		if (getPopulation() < conscriptMinCityPopulation())
		{
			return false;
		}
	// MOD - START - Wartime Conscription
	}
	// MOD - END - Wartime Conscription

	if (plot()->calculateTeamCulturePercent(getTeam()) < GC.getCachedINT(GD_CONSCRIPT_MIN_CULTURE_PERCENT))
	{
		return false;
	}

	if (getConscriptUnit() == NO_UNIT)
	{
		return false;
	}

	return true;
}

CvUnit* CvCity::initConscriptedUnit()
{
	UnitAITypes eCityAI = NO_UNITAI;
	UnitTypes eConscriptUnit = getConscriptUnit();

	if (NO_UNIT == eConscriptUnit)
	{
		return NULL;
	}

	if (GET_PLAYER(getOwnerINLINE()).AI_unitValue(eConscriptUnit, UNITAI_ATTACK, area()) > 0) 
	{ 
		eCityAI = UNITAI_ATTACK; 
	} 
	else if (GET_PLAYER(getOwnerINLINE()).AI_unitValue(eConscriptUnit, UNITAI_CITY_DEFENSE, area()) > 0) 
	{ 
		eCityAI = UNITAI_CITY_DEFENSE; 
	} 
	else if (GET_PLAYER(getOwnerINLINE()).AI_unitValue(eConscriptUnit, UNITAI_CITY_COUNTER, area()) > 0)
	{
		eCityAI = UNITAI_CITY_COUNTER;
	}
	else if (GET_PLAYER(getOwnerINLINE()).AI_unitValue(eConscriptUnit, UNITAI_CITY_SPECIAL, area()) > 0)
	{
		eCityAI = UNITAI_CITY_SPECIAL;
	}
	else
	{
		eCityAI = NO_UNITAI;
	}

	CvUnit* pUnit = GET_PLAYER(getOwnerINLINE()).initUnit(eConscriptUnit, getX_INLINE(), getY_INLINE(), eCityAI);
	FAssertMsg(pUnit != NULL, "pUnit expected to be assigned (not NULL)");

	if (NULL != pUnit)
	{
		addProductionExperience(pUnit, true);

		pUnit->setMoves(0);
// K-Mod, karadoc, 26/Jun/2011: Conscription counts as building the unit
		CvEventReporter::getInstance().unitBuilt(this, pUnit);
// K-Mod end
	}

	return pUnit;
}


void CvCity::conscript()
{
	if (!canConscript())
	{
		return;
	}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      10/02/09                                jdog5000      */
/*                                                                                              */
/* AI logging                                                                                   */
/************************************************************************************************/
	int iPopChange = -(getConscriptPopulation());
	int iAngerLength = getConscriptAngerLength(); // MOD - RI - Religion Rework
	changePopulation(iPopChange);
	changeConscriptAngerTimer(iAngerLength);

	setDrafted(true);

	GET_PLAYER(getOwnerINLINE()).changeConscriptCount(1);

	CvUnit* pUnit = initConscriptedUnit();
	FAssertMsg(pUnit != NULL, "pUnit expected to be assigned (not NULL)");

	if (NULL != pUnit)
	{
		if (GC.getGameINLINE().getActivePlayer() == getOwnerINLINE())
		{
			gDLL->getInterfaceIFace()->lookAt(plot()->getPoint(), CAMERALOOKAT_NORMAL); // K-Mod
			gDLL->getInterfaceIFace()->selectUnit(pUnit, true, false, true);
		}
		if (gCityLogLevel >= 2 && !isHuman())
		{
			logBBAI("      City %S does conscript of a %S at cost of %d pop, %d anger", getName().GetCString(), pUnit->getName().GetCString(), iPopChange, iAngerLength );
		}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
	}

	// MOD - START - Core Game Events
	applyGameEvent(GAMEEVENT_CONSCRIPTION);
	// MOD - END - Core Game Events
}


int CvCity::getBonusHealth(BonusTypes eBonus) const
{
	const CvBonusInfo& kBonus = GC.getBonusInfo(eBonus);
	const CvCivilizationInfo& kCivilization = GC.getCivilizationInfo(getCivilizationType());

	// MOD - START - Religion Affected Bonuses
	if (GET_PLAYER(getOwnerINLINE()).isReligionNoBonusHealthiness(eBonus))
	{
		return 0;
	}
	// MOD - END - Religion Affected Bonuses

	int iHealth = GC.getBonusInfo(eBonus).getHealth();

	// MOD - START - Relation Caching
	for (int iRel = 0; iRel < kBonus.getNumRelatedBuildingClasses(); iRel++)
	{
		BuildingClassTypes eLoopBuildingClass = (BuildingClassTypes)kBonus.getRelatedBuildingClasses(iRel);
		BuildingTypes eLoopBuilding = (BuildingTypes)(kCivilization.getCivilizationBuildings(eLoopBuildingClass));

		if (eLoopBuilding != NO_BUILDING)
		{
			iHealth += getNumActiveBuilding(eLoopBuilding) * GC.getBuildingInfo(eLoopBuilding).getBonusHealthChanges(eBonus);
		}
	}
	// MOD - END - Relation Caching

	return iHealth;
}


int CvCity::getBonusHappiness(BonusTypes eBonus) const
{
	const CvBonusInfo& kBonus = GC.getBonusInfo(eBonus);
	const CvCivilizationInfo& kCivilization = GC.getCivilizationInfo(getCivilizationType());

	// MOD - START - Religion Affected Bonuses
	if (GET_PLAYER(getOwnerINLINE()).isReligionNoBonusHappiness(eBonus))
	{
		return 0;
	}
	// MOD - END - Religion Affected Bonuses

	int iHappiness = GC.getBonusInfo(eBonus).getHappiness();

	// MOD - START - Relation Caching
	for (int iRel = 0; iRel < kBonus.getNumRelatedBuildingClasses(); iRel++)
	{
		BuildingClassTypes eLoopBuildingClass = (BuildingClassTypes)kBonus.getRelatedBuildingClasses(iRel);
		BuildingTypes eLoopBuilding = (BuildingTypes)(kCivilization.getCivilizationBuildings(eLoopBuildingClass));

		if (eLoopBuilding != NO_BUILDING)
		{
			iHappiness += getNumActiveBuilding(eLoopBuilding) * GC.getBuildingInfo(eLoopBuilding).getBonusHappinessChanges(eBonus);
		}
	}
	// MOD - END - Relation Caching

	return iHappiness;
}


// MOD - START - Epidemics
// Epidemic system by Mexico
int CvCity::getBonusEpidemicModifier(BonusTypes eBonus) const
{
	// MOD - START - Religion Affected Bonuses
	if (GET_PLAYER(getOwnerINLINE()).isReligionNoBonusHealthiness(eBonus))
	{
		return 0;
	}
	// MOD - END - Religion Affected Bonuses

	return GC.getBonusInfo(eBonus).getEpidemicModifier();
}
// MOD - END - Epidemics


int CvCity::getBonusPower(BonusTypes eBonus, bool bDirty) const
{
	const CvBonusInfo& kBonus = GC.getBonusInfo(eBonus);
	const CvCivilizationInfo& kCivilization = GC.getCivilizationInfo(getCivilizationType());

	int iCount = 0;

	// MOD - START - Relation Caching
	for (int iRel = 0; iRel < kBonus.getNumRelatedBuildingClasses(); iRel++)
	{
		BuildingClassTypes eLoopBuildingClass = (BuildingClassTypes)kBonus.getRelatedBuildingClasses(iRel);
		BuildingTypes eLoopBuilding = (BuildingTypes)(kCivilization.getCivilizationBuildings(eLoopBuildingClass));

		if (eLoopBuilding != NO_BUILDING)
		{
			int iNumBuildings = getNumActiveBuilding(eLoopBuilding);
			if (iNumBuildings > 0)
			{
				const CvBuildingInfo& kLoopBuilding = GC.getBuildingInfo(eLoopBuilding);
				if (kLoopBuilding.getPowerBonus() == eBonus && !kLoopBuilding.isCleanPower())
				{
					if (kLoopBuilding.isDirtyPower() == bDirty)
					{
						iCount += iNumBuildings;
					}
				}
			}
		}
	}
	// MOD - END - Relation Caching

	return iCount;
}


// MOD - START - Advanced Yield and Commerce Effects
/*
int CvCity::getBonusYieldRateModifier(YieldTypes eIndex, BonusTypes eBonus) const
{
	int iModifier;
	int iI;

	iModifier = 0;

	for (iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		iModifier += getNumActiveBuilding((BuildingTypes)iI) * GC.getBuildingInfo((BuildingTypes) iI).getBonusYieldModifier(eBonus, eIndex);
	}

	return iModifier;
}
*/

int CvCity::getBonusYieldRateModifier(YieldTypes eIndex, BonusTypes eBonus) const
{
	const CvBonusInfo& kBonus = GC.getBonusInfo(eBonus);
	const CvCivilizationInfo& kCivilization = GC.getCivilizationInfo(getCivilizationType());

	int iModifier = 0;

	// MOD - START - Relation Caching
	for (int iRel = 0; iRel < kBonus.getNumRelatedBuildingClasses(); iRel++)
	{
		BuildingClassTypes eLoopBuildingClass = (BuildingClassTypes)kBonus.getRelatedBuildingClasses(iRel);
		BuildingTypes eLoopBuilding = (BuildingTypes)(kCivilization.getCivilizationBuildings(eLoopBuildingClass));

		if (eLoopBuilding != NO_BUILDING)
		{
			int iNumBuildings = getNumActiveBuilding(eLoopBuilding);
			if (iNumBuildings > 0)
			{
				CvBuildingInfo& kLoopBuilding = GC.getBuildingInfo(eLoopBuilding);
				
				for (int iMem = 0; iMem < kLoopBuilding.getNumBonusYieldModifiers(); iMem++)
				{
					if (kLoopBuilding.getBonusYieldModifierBonus(iMem) == eBonus && kLoopBuilding.getBonusYieldModifierYield(iMem) == eIndex)
					{
						iModifier += iNumBuildings * kLoopBuilding.getBonusYieldModifierValue(iMem);
					}
				}
			}
		}
	}
	// MOD - END - Relation Caching

	return iModifier;
}
// MOD - END - Advanced Yield and Commerce Effects


int CvCity::getBonusCleanPower(BonusTypes eBonus) const
{
	const CvBonusInfo& kBonus = GC.getBonusInfo(eBonus);
	const CvCivilizationInfo& kCivilization = GC.getCivilizationInfo(getCivilizationType());

	int iCount = 0;

	// MOD - START - Relation Caching
	for (int iRel = 0; iRel < kBonus.getNumRelatedBuildingClasses(); iRel++)
	{
		BuildingClassTypes eLoopBuildingClass = (BuildingClassTypes)kBonus.getRelatedBuildingClasses(iRel);
		BuildingTypes eLoopBuilding = (BuildingTypes)(kCivilization.getCivilizationBuildings(eLoopBuildingClass));

		if (eLoopBuilding != NO_BUILDING)
		{
			int iNumBuildings = getNumActiveBuilding(eLoopBuilding);
			if (iNumBuildings > 0)
			{
				const CvBuildingInfo& kLoopBuilding = GC.getBuildingInfo(eLoopBuilding);
				if (kLoopBuilding.getPowerBonus() == eBonus && kLoopBuilding.isCleanPower())
				{
					iCount += iNumBuildings;
				}
			}
		}
	}
	// MOD - END - Relation Caching

	return iCount;
}


void CvCity::processBonus(BonusTypes eBonus, int iChange)
{
	const CvBonusInfo& kBonus = GC.getBonusInfo(eBonus);
	const CvCivilizationInfo& kCivilization = GC.getCivilizationInfo(getCivilizationType());

	CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());

	// MOD - START - Religion Affected Bonuses
	// Note: Original code moved to processBonusHealthiness
	if (!kOwner.isReligionNoBonusHealthiness(eBonus))
	{
		processBonusHealthiness(eBonus, iChange);
	}
	// MOD - END - Religion Affected Bonuses

	// MOD - START - Religion Affected Bonuses
	// Note: Original code moved to processBonusHappiness
	if (!kOwner.isReligionNoBonusHappiness(eBonus))
	{
		processBonusHappiness(eBonus, iChange);
	}
	// MOD - END - Religion Affected Bonuses

	changePowerCount((getBonusPower(eBonus, true) * iChange), true);
	changePowerCount((getBonusPower(eBonus, false) * iChange), false);
	changeCleanPowerCount(getBonusCleanPower(eBonus) * iChange);

	// MOD - START - RI - Exclusive power plants
	// Connecting or losing a bonus can change which plants are able to supply power,
	// and hence which one should be active. This must run AFTER the power deltas
	// above: those are computed from getBonusPower(), which reads getNumActiveBuilding(),
	// so re-deciding activation first would make a disconnect subtract nothing and
	// strand the count.
	updatePowerPlantBuildings();
	// MOD - END - RI - Exclusive power plants

	// MOD - START - Advanced Yield and Commerce Effects
	/*
	for (iI = 0; iI < NUM_YIELD_TYPES; iI++)
	{
		changeBonusYieldRateModifier(((YieldTypes)iI), (getBonusYieldRateModifier(((YieldTypes)iI), eBonus) * iChange));
	}
	*/

	int aiYieldChanges[NUM_YIELD_TYPES] = {};

	// MOD - START - Relation Caching
	for (int iRel = 0; iRel < kBonus.getNumRelatedBuildingClasses(); iRel++)
	{
		BuildingClassTypes eLoopBuildingClass = (BuildingClassTypes)kBonus.getRelatedBuildingClasses(iRel);
		BuildingTypes eLoopBuilding = (BuildingTypes)(kCivilization.getCivilizationBuildings(eLoopBuildingClass));

		if (eLoopBuilding != NO_BUILDING)
		{
			int iNumBuildings = getNumActiveBuilding(eLoopBuilding);
			if (iNumBuildings > 0)
			{
				CvBuildingInfo& kLoopBuilding = GC.getBuildingInfo(eLoopBuilding);

				for (int iMem = 0; iMem < kLoopBuilding.getNumBonusYieldModifiers(); iMem++)
				{
					if (kLoopBuilding.getBonusYieldModifierBonus(iMem) == eBonus)
					{
						aiYieldChanges[kLoopBuilding.getBonusYieldModifierYield(iMem)] += iNumBuildings * kLoopBuilding.getBonusYieldModifierValue(iMem) * iChange;
					}
				}
			}
		}
	}
	// MOD - END - Relation Caching

	for (int iI = 0; iI < NUM_YIELD_TYPES; iI++)
	{
		changeBonusYieldRateModifier((YieldTypes)iI, aiYieldChanges[iI]);
	}
	// MOD - END - Advanced Yield and Commerce Effects
}


// MOD - START - Religion Affected Bonuses
void CvCity::processBonusHealthiness(BonusTypes eBonus, int iChange)
{
	const CvBonusInfo& kBonus = GC.getBonusInfo(eBonus);
	const CvCivilizationInfo& kCivilization = GC.getCivilizationInfo(getCivilizationType());

	int iValue = GC.getBonusInfo(eBonus).getHealth();
	int iGoodValue = std::max(0, iValue);
	int iBadValue = std::min(0, iValue);

	// MOD - START - Relation Caching
	for (int iRel = 0; iRel < kBonus.getNumRelatedBuildingClasses(); iRel++)
	{
		BuildingClassTypes eLoopBuildingClass = (BuildingClassTypes)kBonus.getRelatedBuildingClasses(iRel);
		BuildingTypes eLoopBuilding = (BuildingTypes)(kCivilization.getCivilizationBuildings(eLoopBuildingClass));

		if (eLoopBuilding != NO_BUILDING)
		{
			iValue = GC.getBuildingInfo(eLoopBuilding).getBonusHealthChanges(eBonus) * getNumActiveBuilding(eLoopBuilding);

			if (iValue >= 0)
			{
				iGoodValue += iValue;
			}
			else
			{
				iBadValue += iValue;
			}
		}
	}
	// MOD - END - Relation Caching

	changeBonusGoodHealth(iGoodValue * iChange);
	changeBonusBadHealth(iBadValue * iChange);
}

void CvCity::processBonusHappiness(BonusTypes eBonus, int iChange)
{
	const CvBonusInfo& kBonus = GC.getBonusInfo(eBonus);
	const CvCivilizationInfo& kCivilization = GC.getCivilizationInfo(getCivilizationType());

	int iValue = GC.getBonusInfo(eBonus).getHappiness();
	int iGoodValue = std::max(0, iValue);
	int iBadValue = std::min(0, iValue);

	// MOD - START - Relation Caching
	for (int iRel = 0; iRel < kBonus.getNumRelatedBuildingClasses(); iRel++)
	{
		BuildingClassTypes eLoopBuildingClass = (BuildingClassTypes)kBonus.getRelatedBuildingClasses(iRel);
		BuildingTypes eLoopBuilding = (BuildingTypes)(kCivilization.getCivilizationBuildings(eLoopBuildingClass));

		if (eLoopBuilding != NO_BUILDING)
		{
			iValue = getNumActiveBuilding(eLoopBuilding) * GC.getBuildingInfo(eLoopBuilding).getBonusHappinessChanges(eBonus);

			if (iValue >= 0)
			{
				iGoodValue += iValue;
			}
			else
			{
				iBadValue += iValue;
			}
		}
	}
	// MOD - END - Relation Caching

	changeBonusGoodHappiness(iGoodValue * iChange);
	changeBonusBadHappiness(iBadValue * iChange);
}
// MOD - END - Religion Affected Bonuses


// MOD - START - Building Activation
void CvCity::processBuildingExistence(BuildingTypes eBuilding, int iChange)
{
	UnitTypes eGreatPeopleUnit;
	CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);
	BuildingClassTypes eBuildingClass = (BuildingClassTypes)kBuilding.getBuildingClassType();

	// MOD - START - Bonus Converters
	if (kBuilding.isBonusConverter())
	{
		if (getNumBuilding(eBuilding) > 0)
		{
			setBonusConverterIsPresent(eBuilding, true);	// Can safely be called repeatedly
		}
		else
		{
			setBonusConverterIsPresent(eBuilding, false);	// Can safely be called repeatedly
		}
	}
	// MOD - END - Bonus Converters

	// MOD - START - Obsolete Defense
	//changeBuildingDefense(GC.getBuildingInfo(eBuilding).getDefenseModifier() * iChange);
	//changeBuildingBombardDefense(GC.getBuildingInfo(eBuilding).getBombardDefenseModifier() * iChange);
	changeBuildingDefense(kBuilding.getObsoleteSafeDefenseModifier() * iChange);
	changeBuildingBombardDefense(kBuilding.getObsoleteSafeBombardDefenseModifier() * iChange);
	// MOD - END - Obsolete Defense
	changeBuildingNaturalDefense(kBuilding.getNaturalDefenseModifier() * iChange);

	changeBaseGreatPeopleRate(kBuilding.getGreatPeopleRateChange() * iChange);

	if (kBuilding.getGreatPeopleUnitClass() != NO_UNITCLASS)
	{
		eGreatPeopleUnit = ((UnitTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationUnits(kBuilding.getGreatPeopleUnitClass())));

		if (eGreatPeopleUnit != NO_UNIT)
		{
			changeGreatPeopleUnitRate(eGreatPeopleUnit, kBuilding.getGreatPeopleRateChange() * iChange);
		}
	}

	GET_TEAM(getTeam()).changeBuildingClassCount(eBuildingClass, iChange);
	GET_PLAYER(getOwnerINLINE()).changeBuildingClassCount(eBuildingClass, iChange);

	GET_PLAYER(getOwnerINLINE()).changeWondersScore(getWonderScore(eBuildingClass) * iChange);
	
	if (iChange == -1 && eBuilding == ((BuildingTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(GC.getCachedINT(GD_CAPITAL_BUILDINGCLASS)))))
	{
		
		const CvCivilizationInfo& kCivilization = GC.getCivilizationInfo(getCivilizationType()); 
		const CvBuildingInfo& kCapitalBuilding = GC.getBuildingInfo(eBuilding);
		for (int iRel = 0; iRel < kCapitalBuilding.getNumRelatedBuildingClasses(); iRel++)
		{
			BuildingClassTypes eRelatedBuildingClass = (BuildingClassTypes)kCapitalBuilding.getRelatedBuildingClasses(iRel);
			BuildingTypes eRelatedBuilding = (BuildingTypes)(kCivilization.getCivilizationBuildings(eRelatedBuildingClass));

			if (eRelatedBuilding != NO_BUILDING)
			{
				if (getNumBuilding(eRelatedBuilding) > 0)
				{
					// Loop through present Building's requirements
					// MOD - START - Advanced Building Prerequisites
					const CvBuildingInfo& kRelatedBuilding = GC.getBuildingInfo(eRelatedBuilding);
					for (int iPre = 0; iPre < kRelatedBuilding.getNumPrereqAndBuildingClasses(); iPre++)
					{
						BuildingClassTypes ePrereqBuildingClass = (BuildingClassTypes)kRelatedBuilding.getPrereqAndBuildingClasses(iPre);
						BuildingTypes ePrereqBuilding = (BuildingTypes)(kCivilization.getCivilizationBuildings(ePrereqBuildingClass));
						if (ePrereqBuilding == eBuilding)
						{
							setNumRealBuilding(eRelatedBuilding, 0);
						}
					}
					// MOD - END - Advanced Building Prerequisites
				}
			}
		}
	}

	if (iChange == 1 && eBuilding == ((BuildingTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(GC.getCachedINT(GD_CAPITAL_BUILDINGCLASS)))))
	{
		for (int iI = 0; iI < GC.getNumBuildingClassInfos(); iI++)
		{
			BuildingTypes eLoopBuilding = ((BuildingTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(iI)));

			if (eLoopBuilding != NO_BUILDING)
			{	
				const CvBuildingInfo& kLoopBuilding = GC.getBuildingInfo(eLoopBuilding);
				SpecialBuildingTypes eSpecial = (SpecialBuildingTypes)kLoopBuilding.getSpecialBuildingType();	
				
				if (eSpecial != NO_SPECIALBUILDING)
				{					
					if (getNumBuilding(eLoopBuilding) > 0)
					{
						if (GC.getSpecialBuildingInfo(eSpecial).isFeudal())
						{
							setNumRealBuilding(eLoopBuilding, 0);
						}
					}
				}
			}
		}		
	}	

	updateBuildingCommerce();

	setLayoutDirty(true);
}


//void CvCity::processBuilding(BuildingTypes eBuilding, int iChange, bool bObsolete)
void CvCity::processBuildingActivation(BuildingTypes eBuilding, int iChange)
// MOD - END - Building Activation
{
	// MOD - START - Building Activation
	//UnitTypes eGreatPeopleUnit;
	// MOD - END - Building Activation

	const CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);
	CvPlayer& kPlayer = GET_PLAYER(getOwnerINLINE());

	BuildingClassTypes eBuildingClass = (BuildingClassTypes)kBuilding.getBuildingClassType();

	// MOD - START - Building Activation
	//if (!(GET_TEAM(getTeam()).isObsoleteBuilding(eBuilding)) || bObsolete)
	//{
		changeNumActiveBuilding(eBuilding, iChange);
	// MOD - END - Building Activation

		if (iChange > 0)
		{
			CorporationTypes eCorporation = (CorporationTypes)kBuilding.getFoundsCorporation();
			if (NO_CORPORATION != eCorporation && !GC.getGameINLINE().isCorporationFounded(eCorporation))
			{
				setHeadquarters(eCorporation);
			}
		}

		if (kBuilding.getNoBonus() != NO_BONUS)
		{
			changeNoBonusCount(((BonusTypes)(kBuilding.getNoBonus())), iChange);
		}

		// MOD - START - PlotGroup Bonus Efficiency
		std::vector<CvBonusAmountChange> aFreeBonusChanges;
		// MOD - END - PlotGroup Bonus Efficiency

		// MOD - START - Bonus Converters
		if (kBuilding.isBonusConverter())
		{
			for (int iI = 0; iI < kBuilding.getNumConsumedBonuses(); iI++)
			{
				plot()->changeNumPlotGroupBonusConverterConsumedBonuses( eBuilding, (BonusTypes)kBuilding.getConsumedBonusType(iI), (kBuilding.getConsumedBonusAmount(iI) * iChange) );
			}

			for (int iI = 0; iI < kBuilding.getNumProducedBonuses(); iI++)
			{
				aFreeBonusChanges.push_back(CvBonusAmountChange( (BonusTypes)kBuilding.getProducedBonusType(iI), (kBuilding.getProducedBonusAmount(iI) * iChange) ));
			}

			kPlayer.setCityMessagesDirty(true);
		}
		// MOD - END - Bonus Converters

		if (kBuilding.getFreeBonus() != NO_BONUS)
		{
			// MOD - START - PlotGroup Bonus Efficiency
			//changeFreeBonus(((BonusTypes)(kBuilding.getFreeBonus())), (GC.getGameINLINE().getNumFreeBonuses(eBuilding) * iChange));
			aFreeBonusChanges.push_back(CvBonusAmountChange( ((BonusTypes)(kBuilding.getFreeBonus())), (GC.getGameINLINE().getNumFreeBonuses(eBuilding) * iChange) ));
			// MOD - END - PlotGroup Bonus Efficiency
		}

		// MOD - START - PlotGroup Bonus Efficiency
		changeFreeBonus(aFreeBonusChanges);
		// MOD - END - PlotGroup Bonus Efficiency

		if (kBuilding.getFreePromotion() != NO_PROMOTION)
		{
			changeFreePromotionCount(((PromotionTypes)(kBuilding.getFreePromotion())), iChange);
		}

		if (kBuilding.getSpecialBuildingType() != NO_SPECIALBUILDING)
		{	
			const CvSpecialBuildingInfo& kSpecialBuilding = GC.getSpecialBuildingInfo((SpecialBuildingTypes) kBuilding.getSpecialBuildingType());
			if (kSpecialBuilding.isFeudal())
			{
				kPlayer.changeFeudalBuildingsBuilt(iChange);
			}
		}

		changeEspionageDefenseModifier(kBuilding.getEspionageDefenseModifier() * iChange);
		changeGreatPeopleRateModifier(kBuilding.getGreatPeopleRateModifier() * iChange);
		changeFreeExperience(kBuilding.getFreeExperience() * iChange);
		// MOD - START - RI - Slavery in DLL
		changeSlaveRebellionChance(kBuilding.getSlaveRebellionChance() * iChange);
		changeSlaveRebellionModifier(kBuilding.getSlaveRebellionModifier() * iChange);
		changePeasantRebellionChance(kBuilding.getPeasantRebellionChance() * iChange);
		kPlayer.changeSlaveCaptureModifier(kBuilding.getSlaveCaptureModifier() * iChange);
		// MOD - END - RI - Slavery in DLL
		changeMaxFoodKeptPercent(kBuilding.getFoodKept() * iChange);
		changeMaxAirlift(kBuilding.getAirlift() * iChange);
		changeAirModifier(kBuilding.getAirModifier() * iChange);
		changeAirUnitCapacity(kBuilding.getAirUnitCapacity() * iChange);
		changeNukeModifier(kBuilding.getNukeModifier() * iChange);
		changeFreeSpecialist(kBuilding.getFreeSpecialist() * iChange);
		changeMaintenanceModifier(kBuilding.getMaintenanceModifier() * iChange);
		changeWarWearinessModifier(kBuilding.getWarWearinessModifier() * iChange);
		changeConscriptAngerModifier(kBuilding.getConscriptAngerModifier() * iChange); // MOD - RI - Religion Rework
		// MOD - START - Wartime Conscription
		changeWarConscript(kBuilding.getWarConscript() * iChange);
		// MOD - END - Wartime Conscription
		changeHurryAngerModifier(kBuilding.getHurryAngerModifier() * iChange);
		changeHealRate(kBuilding.getHealRateChange() * iChange);
		if (kBuilding.getHealth() > 0)
		{
			changeBuildingGoodHealth(kBuilding.getHealth() * iChange);
		}
		else
		{
			changeBuildingBadHealth(kBuilding.getHealth() * iChange);
		}
		if (kBuilding.getHappiness() > 0)
		{
			changeBuildingGoodHappiness(kBuilding.getHappiness() * iChange);
		}
		else
		{
			changeBuildingBadHappiness(kBuilding.getHappiness() * iChange);
		}
		if (kBuilding.getReligionType() != NO_RELIGION)
		{
			changeStateReligionHappiness(((ReligionTypes)(kBuilding.getReligionType())), (kBuilding.getStateReligionHappiness() * iChange));
		}
		changeMilitaryProductionModifier(kBuilding.getMilitaryProductionModifier() * iChange);
		changeSpaceProductionModifier(kBuilding.getSpaceProductionModifier() * iChange);
		changeExtraTradeRoutes(kBuilding.getTradeRoutes() * iChange);
		changeTradeRouteModifier(kBuilding.getTradeRouteModifier() * iChange);
		changeForeignTradeRouteModifier(kBuilding.getForeignTradeRouteModifier() * iChange);
		// MOD - START - Fresh Water Aquifers
		changeFreshWaterSourceCount(kBuilding.isFreshWaterSource() ? iChange : 0);
		// MOD - END - Fresh Water Aquifers
		changePowerCount(((kBuilding.isPower()) ? iChange : 0), kBuilding.isDirtyPower());
		if (kBuilding.isCleanPower() && kBuilding.getPowerBonus() == NO_BONUS)
		{
			changeCleanPowerCount(iChange);
		}
		changeGovernmentCenterCount((kBuilding.isGovernmentCenter()) ? iChange : 0);
		changeNoUnhappinessCount((kBuilding.isNoUnhappiness()) ? iChange : 0);
		//changeNoUnhealthyPopulationCount((kBuilding.isNoUnhealthyPopulation()) ? iChange : 0);
		changeUnhealthyPopulationModifier(kBuilding.getUnhealthyPopulationModifier() * iChange); // K-Mod
		changeEpidemicPopulationModifier(kBuilding.getEpidemicPopulationModifier() * iChange);		
		changeBuildingOnlyHealthyCount((kBuilding.isBuildingOnlyHealthy()) ? iChange : 0);

		for (int iI = 0; iI < NUM_YIELD_TYPES; iI++)
		{
			YieldTypes eYield = (YieldTypes)iI;

			changeSeaPlotYield(eYield, (kBuilding.getSeaPlotYieldChange(iI) * iChange));
			changeRiverPlotYield(eYield, (kBuilding.getRiverPlotYieldChange(iI) * iChange));
			// MOD - START - Advanced Yield and Commerce Effects
			// MOD - START - Negative Yield Acceptance
			//changeBaseYieldRate(eYield, (kBuilding.getYieldChange(iI) + getBuildingYieldChange(eBuildingClass, eYield))* iChange);
			changeActualBaseYieldRate(eYield, getYieldPerBuilding(eBuilding, eYield) * iChange);
			// MOD - END - Negative Yield Acceptance
			// MOD - END - Advanced Yield and Commerce Effects
			changeYieldRateModifier(eYield, (kBuilding.getYieldModifier(iI) * iChange));
			changePowerYieldRateModifier(eYield, (kBuilding.getPowerYieldModifier(iI) * iChange));
		}

		// MOD - START - Advanced Yield and Commerce Effects
		/*
		const std::vector<BonusYieldChange>& aBonusYieldChanges = kBuilding.getBonusYieldChanges();
		for (std::vector<BonusYieldChange>::const_iterator it = aBonusYieldChanges.begin(); it != aBonusYieldChanges.end(); ++it)
		{
			changeBonusYieldChange((*it).eBonus, (*it).eYield, (*it).iChange * iChange);
		}
		*/

		for (int iMem = 0; iMem < kBuilding.getNumImprovementYieldChanges(); iMem++)
		{
			changeImprovementYieldChange((ImprovementTypes)kBuilding.getImprovementYieldChangeImprovement(iMem), (YieldTypes)kBuilding.getImprovementYieldChangeYield(iMem), kBuilding.getImprovementYieldChangeValue(iMem) * iChange);
		}

		for (int iMem = 0; iMem < kBuilding.getNumSpecialistYieldChanges(); iMem++)
		{
			changeSpecialistYieldChange((SpecialistTypes)kBuilding.getSpecialistYieldChangeSpecialist(iMem), (YieldTypes)kBuilding.getSpecialistYieldChangeYield(iMem), kBuilding.getSpecialistYieldChangeValue(iMem) * iChange);
		}

		for (int iMem = 0; iMem < kBuilding.getNumSpecialistCommerceChanges(); iMem++)
		{
			changeSpecialistCommerceChange((SpecialistTypes)kBuilding.getSpecialistCommerceChangeSpecialist(iMem), (CommerceTypes)kBuilding.getSpecialistCommerceChangeCommerce(iMem), kBuilding.getSpecialistCommerceChangeValue(iMem) * iChange);
		}

		for (int iMem = 0; iMem < kBuilding.getNumBuildingYieldChanges(); iMem++)
		{
			changeBuildingYieldChange((BuildingClassTypes)kBuilding.getBuildingYieldChangeBuildingClass(iMem), (YieldTypes)kBuilding.getBuildingYieldChangeYield(iMem), kBuilding.getBuildingYieldChangeValue(iMem) * iChange);
		}

		for (int iMem = 0; iMem < kBuilding.getNumBuildingCommerceChanges(); iMem++)
		{
			changeBuildingCommerceChange((BuildingClassTypes)kBuilding.getBuildingCommerceChangeBuildingClass(iMem), (CommerceTypes)kBuilding.getBuildingCommerceChangeCommerce(iMem), kBuilding.getBuildingCommerceChangeValue(iMem) * iChange);
		}
		// MOD - END - Advanced Yield and Commerce Effects

		for (int iI = 0; iI < NUM_COMMERCE_TYPES; iI++)
		{
			changeCommerceRateModifier(((CommerceTypes)iI), (kBuilding.getCommerceModifier(iI) * iChange));
			changeCommerceHappinessPer(((CommerceTypes)iI), (kBuilding.getCommerceHappiness(iI) * iChange));
		}

		// MOD - START - Relation Caching
		for (int iRel = 0; iRel < kBuilding.getNumRelatedReligions(); iRel++)
		{
			ReligionTypes eLoopReligion = (ReligionTypes)kBuilding.getRelatedReligions(iRel);

			changeReligionInfluence(eLoopReligion, (kBuilding.getReligionChange(eLoopReligion) * iChange));
		}

		// MOD - START - RI - Religion Rework
		if (kBuilding.isAnyReligionStat())
		{
			ReligionStatTargetTypes eTarget = kBuilding.getReligionStatTarget();
			ReligionTypes eStatReligion = kBuilding.getReligionForStats();
			if (eTarget != RELIGION_STAT_TARGET_OWN)
			{
				// State/non-state/all-religion buildings: plain counters, resolved when read.
				changeReligionLocalTargetZealModifier(eTarget, kBuilding.getLocalReligionZeal() * iChange);
				changeReligionLocalTargetDevotionModifier(eTarget, kBuilding.getLocalReligionDevotion() * iChange);
				kPlayer.changeReligionTargetZealModifier(eTarget, kBuilding.getPlayerReligionZeal() * iChange);
				kPlayer.changeReligionTargetDevotionModifier(eTarget, kBuilding.getPlayerReligionDevotion() * iChange);
			}
			else if (eStatReligion != NO_RELIGION)
			{
				changeReligionLocalZealModifier(eStatReligion, kBuilding.getLocalReligionZeal() * iChange);
				changeReligionLocalDevotionModifier(eStatReligion, kBuilding.getLocalReligionDevotion() * iChange);
				kPlayer.changeReligionZealModifier(eStatReligion, kBuilding.getPlayerReligionZeal() * iChange);
				kPlayer.changeReligionDevotionModifier(eStatReligion, kBuilding.getPlayerReligionDevotion() * iChange);
				// Religion-wide: applies for every civ, whoever owns the building.
				GC.getGameINLINE().changeReligionZealModifier(eStatReligion, kBuilding.getGlobalReligionZeal() * iChange);
				GC.getGameINLINE().changeReligionDevotionModifier(eStatReligion, kBuilding.getGlobalReligionDevotion() * iChange);
			}
			updateReligionHappiness(); // other cities catch up in their next doReligion
		}
		// MOD - END - RI - Religion Rework

		for (int iRel = 0; iRel < kBuilding.getNumRelatedSpecialists(); iRel++)
		{
			SpecialistTypes eLoopSpecialist = (SpecialistTypes)kBuilding.getRelatedSpecialists(iRel);

			changeMaxSpecialistCount(eLoopSpecialist, kBuilding.getSpecialistCount(eLoopSpecialist) * iChange);
			changeFreeSpecialistCount(eLoopSpecialist, kBuilding.getFreeSpecialistCount(eLoopSpecialist) * iChange);
		}

		for (int iRel = 0; iRel < kBuilding.getNumRelatedImprovements(); iRel++)
		{
			ImprovementTypes eLoopImprovement = (ImprovementTypes)kBuilding.getRelatedImprovements(iRel);

			changeImprovementFreeSpecialists(eLoopImprovement, kBuilding.getImprovementFreeSpecialist(eLoopImprovement) * iChange);
		}

		for (int iRel = 0; iRel < kBuilding.getNumRelatedBonuses(); iRel++)
		{
			BonusTypes eLoopBonus = (BonusTypes)kBuilding.getRelatedBonuses(iRel);

			if (hasBonus(eLoopBonus))
			{
				CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());
    
				if (!kOwner.isReligionNoBonusHealthiness(eLoopBonus))
				{
					if (kBuilding.getBonusHealthChanges(eLoopBonus) > 0)
					{
						changeBonusGoodHealth(kBuilding.getBonusHealthChanges(eLoopBonus) * iChange);
					}
					else
					{
						changeBonusBadHealth(kBuilding.getBonusHealthChanges(eLoopBonus) * iChange);
					}
				}
				
				if (!kOwner.isReligionNoBonusHappiness(eLoopBonus))  // <-- NEW
				{				
					if (kBuilding.getBonusHappinessChanges(eLoopBonus) > 0)
					{
						changeBonusGoodHappiness(kBuilding.getBonusHappinessChanges(eLoopBonus) * iChange);
					}
					else
					{
						changeBonusBadHappiness(kBuilding.getBonusHappinessChanges(eLoopBonus) * iChange);
					}
				}

				if (kBuilding.getPowerBonus() == eLoopBonus)
				{
					if (kBuilding.isCleanPower())
						changeCleanPowerCount(iChange);
					else
						changePowerCount(iChange, kBuilding.isDirtyPower());
				}

				// MOD - START - Advanced Yield and Commerce Effects
				/*
				for (iJ = 0; iJ < NUM_YIELD_TYPES; iJ++)
				{
					changeBonusYieldRateModifier(((YieldTypes)iJ), (kBuilding.getBonusYieldModifier(iI, iJ) * iChange));
				}
				*/
				// MOD - END - Advanced Yield and Commerce Effects
			}
		}
		// MOD - END - Relation Caching

		// MOD - START - Advanced Yield and Commerce Effects
		for (int iMem = 0; iMem < kBuilding.getNumBonusYieldModifiers(); iMem++)
		{
			if (hasBonus((BonusTypes)kBuilding.getBonusYieldModifierBonus(iMem)))
			{
				changeBonusYieldRateModifier((YieldTypes)kBuilding.getBonusYieldModifierYield(iMem), kBuilding.getBonusYieldModifierValue(iMem) * iChange);
			}
		}
		// MOD - END - Advanced Yield and Commerce Effects

		// MOD - START - Relation Caching
		for (int iRel = 0; iRel < kBuilding.getNumRelatedUnitCombats(); iRel++)
		{
			UnitCombatTypes eLoopUnitCombat = (UnitCombatTypes)kBuilding.getRelatedUnitCombats(iRel);

			changeUnitCombatFreeExperience(eLoopUnitCombat, kBuilding.getUnitCombatFreeExperience(eLoopUnitCombat) * iChange);
			// MOD - START - Defense Modifiers
			changeUnitCombatDefenseModifier(eLoopUnitCombat, kBuilding.getUnitCombatDefenseModifier(eLoopUnitCombat) * iChange);
			// MOD - END - Defense Modifiers
			// MOD - START - Building Heal Rate
			changeUnitCombatHealRate(eLoopUnitCombat, kBuilding.getUnitCombatHealRateChanges(eLoopUnitCombat) * iChange);
			// MOD - END - Building Heal Rate
		}
		// MOD - END - Relation Caching

		for (int iI = 0; iI < NUM_DOMAIN_TYPES; iI++)
		{
			changeDomainFreeExperience(((DomainTypes)iI), kBuilding.getDomainFreeExperience(iI) * iChange);
			changeDomainProductionModifier(((DomainTypes)iI), kBuilding.getDomainProductionModifier(iI) * iChange);
			// MOD - START - Building Heal Rate
			changeDomainHealRate(((DomainTypes)iI), kBuilding.getDomainHealRateChanges(iI) * iChange);
			// MOD - END - Building Heal Rate
		}

		// MOD - START - Relation Caching
		for (int iRel = 0; iRel < kBuilding.getNumRelatedUnitClasses(); iRel++)
		{
			UnitClassTypes eLoopUnitClass = (UnitClassTypes)kBuilding.getRelatedUnitClasses(iRel);

			// MOD - START - Defense Modifiers
			changeUnitClassDefenseModifier(eLoopUnitClass, kBuilding.getUnitClassDefenseModifier(eLoopUnitClass) * iChange);
			// MOD - END - Defense Modifiers
			// MOD - START - Building Heal Rate
			changeUnitClassHealRate(eLoopUnitClass, kBuilding.getUnitClassHealRateChanges(eLoopUnitClass) * iChange);
			// MOD - END - Building Heal Rate
		}
		// MOD - END - Relation Caching

		updateExtraBuildingHappiness();
		updateExtraBuildingHealth();

		kPlayer.changeAssets(kBuilding.getAssetValue() * iChange);

		area()->changePower(getOwnerINLINE(), (kBuilding.getPowerValue() * iChange));
		kPlayer.changePower(kBuilding.getPowerValue() * iChange);

		for (int iI = 0; iI < MAX_PLAYERS; iI++)
		{
			if (GET_PLAYER((PlayerTypes)iI).getTeam() == getTeam())
			{
				if (kBuilding.isTeamShare() || (iI == getOwnerINLINE()))
				{
					GET_PLAYER((PlayerTypes)iI).processBuilding(eBuilding, iChange, area());
				}
			}
		}

		GET_TEAM(getTeam()).processBuilding(eBuilding, iChange);

		GC.getGameINLINE().processBuilding(eBuilding, iChange);

		// MOD - START - Building Replacement
		const CvBuildingClassInfo& kBuildingClass = GC.getBuildingClassInfo(eBuildingClass);
		for (int iRep = 0; iRep < kBuildingClass.getNumReplacedBuildings(); iRep++)
		{
			BuildingTypes eReplacedBuilding = (BuildingTypes)kBuildingClass.getReplacedBuildings(iRep);
			changeBuildingReplacementCount(eReplacedBuilding, iChange);
		}
		// MOD - END - Building Replacement

		// MOD - START - Obsolete Defense
		changeBuildingDefense(kBuilding.getDefenseModifier() * iChange);
		changeBuildingBombardDefense(kBuilding.getBombardDefenseModifier() * iChange);
		// MOD - END - Obsolete Defense
	// MOD - START - Building Activation
	//}

	// Code moved to processBuildingExistence
	/*
	if (!bObsolete)
	{
		// MOD - START - Obsolete Defense
		//changeBuildingDefense(kBuilding.getDefenseModifier() * iChange);
		//changeBuildingBombardDefense(kBuilding.getBombardDefenseModifier() * iChange);
		changeBuildingDefense(kBuilding.getObsoleteSafeDefenseModifier() * iChange);
		changeBuildingBombardDefense(kBuilding.getObsoleteSafeBombardDefenseModifier() * iChange);
		// MOD - END - Obsolete Defense

		changeBaseGreatPeopleRate(kBuilding.getGreatPeopleRateChange() * iChange);

		if (kBuilding.getGreatPeopleUnitClass() != NO_UNITCLASS)
		{
			eGreatPeopleUnit = ((UnitTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationUnits(kBuilding.getGreatPeopleUnitClass())));

			if (eGreatPeopleUnit != NO_UNIT)
			{
				changeGreatPeopleUnitRate(eGreatPeopleUnit, kBuilding.getGreatPeopleRateChange() * iChange);
			}
		}

		GET_TEAM(getTeam()).changeBuildingClassCount((BuildingClassTypes)kBuilding.getBuildingClassType(), iChange);
		kPlayer.changeBuildingClassCount((BuildingClassTypes)kBuilding.getBuildingClassType(), iChange);

		GET_PLAYER(getOwnerINLINE()).changeWondersScore(getWonderScore((BuildingClassTypes)(kBuilding.getBuildingClassType())) * iChange);
	}
	*/
	// MOD - END - Building Activation

	updateBuildingCommerce();

	setLayoutDirty(true);
}


void CvCity::processProcess(ProcessTypes eProcess, int iChange)
{
	int iI;

	for (iI = 0; iI < NUM_COMMERCE_TYPES; iI++)
	{
		changeProductionToCommerceModifier(((CommerceTypes)iI), (GC.getProcessInfo(eProcess).getProductionToCommerceModifier(iI) * iChange));
	}
}


void CvCity::processSpecialist(SpecialistTypes eSpecialist, int iChange)
{
	UnitTypes eGreatPeopleUnit;

	if (GC.getSpecialistInfo(eSpecialist).getGreatPeopleUnitClass() != NO_UNITCLASS)
	{
		eGreatPeopleUnit = ((UnitTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationUnits(GC.getSpecialistInfo(eSpecialist).getGreatPeopleUnitClass())));

		if (eGreatPeopleUnit != NO_UNIT)
		{
			changeGreatPeopleUnitRate(eGreatPeopleUnit, GC.getSpecialistInfo(eSpecialist).getGreatPeopleRateChange() * iChange);
		}
	}

	changeBaseGreatPeopleRate(GC.getSpecialistInfo(eSpecialist).getGreatPeopleRateChange() * iChange);

	// MOD - START - Advanced Yield and Commerce Effects
	/*
	for (iI = 0; iI < NUM_YIELD_TYPES; iI++)
	{
		// MOD - START - Negative Yield Acceptance
		//changeBaseYieldRate(((YieldTypes)iI), (GC.getSpecialistInfo(eSpecialist).getYieldChange(iI) * iChange));
		changeActualBaseYieldRate(((YieldTypes)iI), (GC.getSpecialistInfo(eSpecialist).getYieldChange(iI) * iChange));
		// MOD - END - Negative Yield Acceptance
	}

	for (iI = 0; iI < NUM_COMMERCE_TYPES; iI++)
	{
		changeSpecialistCommerce(((CommerceTypes)iI), (GC.getSpecialistInfo(eSpecialist).getCommerceChange(iI) * iChange));
	}

	updateExtraSpecialistYield();
	*/

	updateSpecialistYield();
	updateSpecialistCommerce();
	// MOD - END - Advanced Yield and Commerce Effects

	changeSpecialistFreeExperience(GC.getSpecialistInfo(eSpecialist).getExperience() * iChange);
}


HandicapTypes CvCity::getHandicapType() const
{
	return GET_PLAYER(getOwnerINLINE()).getHandicapType();
}


CivilizationTypes CvCity::getCivilizationType() const
{
	return GET_PLAYER(getOwnerINLINE()).getCivilizationType();
}


LeaderHeadTypes CvCity::getPersonalityType() const
{
	return GET_PLAYER(getOwnerINLINE()).getPersonalityType();
}


ArtStyleTypes CvCity::getArtStyleType() const
{
	// MOD - START - RI - Barbarian Regional Art Styles
	// Barbarian cities are built in the style of the barbarian region they stand in
	if (isBarbarian())
	{
		ArtStyleTypes eRegionStyle = plot()->getBarbarianCityArtStyle();
		if (eRegionStyle != NO_ARTSTYLE)
		{
			return eRegionStyle;
		}
	}
	// MOD - END - RI - Barbarian Regional Art Styles

	// MOD - START - Captured City Highest Culture Art (DPII 2008-07-28)
	/*
	return GET_PLAYER(getOwnerINLINE()).getArtStyleType();
	*/
	return m_eArtStyleType;
	// MOD - END - Captured City Highest Culture Art (DPII 2008-07-28)
}

// MOD - START - Captured City Highest Culture Art (DPII 2008-07-28)
void CvCity::setArtStyleType(ArtStyleTypes eArtStyle)
{
    m_eArtStyleType = eArtStyle;
}
/***************************************************************************/
// MOD - END - Captured City Highest Culture Art (DPII 2008-07-28)

// MOD - START - RI - Dynamic City Art Style
// Re-evaluate the city's visual style each turn: the city takes the art style
// of whoever currently holds the most culture in it. Once a conqueror's culture
// overtakes the previous owner's, the architecture flips to match. Setting the
// layout dirty makes the EXE re-lay the buildings, re-reading getArtStyleType()
// to pick the new NIFs.
//
// The switch is sticky: a challenging style must beat the culture backing the
// current (incumbent) style by ART_STYLE_FLIP_GRACE_PERCENT before the city
// re-skins, so two near-even cultures don't flip-flop the architecture turn
// after turn. The incumbent's backing is the strongest single culture sharing
// its style. City culture never decays in BtS, so that backing is a permanent
// floor (a wiped civ still keeps its culture here, and isEverAlive counts it):
// the style only flips when a rival out-accumulates it past the grace margin,
// and having flipped, effectively won't flip back.
void CvCity::updateArtStyleType()
{
	// MOD - START - RI - Barbarian Regional Art Styles
	// A barbarian city's look comes from its region (getArtStyleType); comparing that with the barbarians' own style
	// here would re-skin the city every turn
	if (isBarbarian())
	{
		return;
	}
	// MOD - END - RI - Barbarian Regional Art Styles

	const int iGracePercent = 10; // ART_STYLE_FLIP_GRACE_PERCENT

	ArtStyleTypes eCurrentStyle = getArtStyleType();

	int iIncumbentCulture = 0;  // best culture backing the current style
	int iChallengerCulture = 0; // best culture of any *other* style
	PlayerTypes eChallenger = NO_PLAYER;

	for (int iI = 0; iI < MAX_PLAYERS; iI++)
	{
		const CvPlayer& kPlayer = GET_PLAYER((PlayerTypes)iI);
		if (!kPlayer.isEverAlive())
		{
			continue;
		}

		int iCulture = getCultureTimes100((PlayerTypes)iI);
		if (iCulture <= 0)
		{
			continue;
		}

		if (kPlayer.getArtStyleType() == eCurrentStyle)
		{
			if (iCulture > iIncumbentCulture)
			{
				iIncumbentCulture = iCulture;
			}
		}
		else if (iCulture > iChallengerCulture)
		{
			iChallengerCulture = iCulture;
			eChallenger = (PlayerTypes)iI;
		}
	}

	if ((eChallenger != NO_PLAYER) &&
		(iChallengerCulture * 100 > iIncumbentCulture * (100 + iGracePercent)))
	{
		setArtStyleType(GET_PLAYER(eChallenger).getArtStyleType());
		setLayoutDirty(true);
	}
}
// MOD - END - RI - Dynamic City Art Style

CitySizeTypes CvCity::getCitySizeType() const
{
	return ((CitySizeTypes)(range((getPopulation() / 7), 0, (NUM_CITYSIZE_TYPES - 1))));
}

const CvArtInfoBuilding* CvCity::getBuildingArtInfo(BuildingTypes eBuilding) const
{
	smc::wallNoteBuildingArt(this, (int)eBuilding);	// MOD - RI - Gate Wonder (see SelfMod.cpp)
	return GC.getBuildingInfo(eBuilding).getArtInfo();
}

float CvCity::getBuildingVisibilityPriority(BuildingTypes eBuilding) const
{
	return GC.getBuildingInfo(eBuilding).getVisibilityPriority();
}

bool CvCity::hasTrait(TraitTypes eTrait) const
{
	return GET_PLAYER(getOwnerINLINE()).hasTrait(eTrait);
}


bool CvCity::isBarbarian() const
{
	return GET_PLAYER(getOwnerINLINE()).isBarbarian();
}


bool CvCity::isHuman() const
{
	return GET_PLAYER(getOwnerINLINE()).isHuman();
}


bool CvCity::isVisible(TeamTypes eTeam, bool bDebug) const
{
	return plot()->isVisible(eTeam, bDebug);
}


bool CvCity::isCapital() const
{
	return (GET_PLAYER(getOwnerINLINE()).getCapitalCity() == this);
}


bool CvCity::isCoastal(int iMinWaterSize) const
{
	return plot()->isCoastalLand(iMinWaterSize);
}


bool CvCity::isDisorder() const
{
	return (isOccupation() || GET_PLAYER(getOwnerINLINE()).isAnarchy());
}


bool CvCity::isHolyCity(ReligionTypes eIndex) const
{
	return (GC.getGameINLINE().getHolyCity(eIndex) == this);
}


bool CvCity::isHolyCity() const
{
	int iI;

	for (iI = 0; iI < GC.getNumReligionInfos(); iI++)
	{
		if (isHolyCity((ReligionTypes)iI))
		{
			return true;
		}
	}

	return false;
}

// MOD - START - Holy City Migration
int CvCity::getHolyCityCandidateValue(ReligionTypes eReligion) const
{
	if (isHasReligion(eReligion))
	{
		int iValue = getPopulation();

		// MOD - START - Holy City Migration
		// A city that already contains this religion's shrine gets absolute
		// priority as the holy-city location, so the holy city stays anchored
		// to its shrine whenever all other conditions are met. The bonus far
		// exceeds any achievable population, so a shrine city always outranks a
		// shrineless rival; only one shrine per religion can exist, so two
		// shrine cities can never tie.
		for (int iBuilding = 0; iBuilding < GC.getNumBuildingInfos(); iBuilding++)
		{
			if (getNumBuilding((BuildingTypes)iBuilding) > 0 &&
				GC.getBuildingInfo((BuildingTypes)iBuilding).getGlobalReligionCommerce() == eReligion)
			{
				iValue += 100000;
				break;
			}
		}
		// MOD - END - Holy City Migration

		return iValue;
	}

	return 0;
}

bool CvCity::isHolyCityCandidate(ReligionTypes eReligion) const
{
	return (GET_PLAYER(getOwnerINLINE()).getHolyCityCandidate(eReligion) == this);
}

bool CvCity::isHolyCityCandidate() const
{
	int iI;

	for (iI = 0; iI < GC.getNumReligionInfos(); iI++)
	{
		if (isHolyCityCandidate((ReligionTypes)iI))
		{
			return true;
		}
	}

	return false;
}
// MOD - END - Holy City Migration


bool CvCity::isHeadquarters(CorporationTypes eIndex) const
{
	return (GC.getGameINLINE().getHeadquarters(eIndex) == this);
}

void CvCity::setHeadquarters(CorporationTypes eIndex)
{
	GC.getGameINLINE().setHeadquarters(eIndex, this, true);

	if (GC.getCorporationInfo(eIndex).getFreeUnitClass() != NO_UNITCLASS)
	{
		UnitTypes eFreeUnit = ((UnitTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationUnits(GC.getCorporationInfo(eIndex).getFreeUnitClass())));

		if (eFreeUnit != NO_UNIT)
		{
			GET_PLAYER(getOwnerINLINE()).initUnit(eFreeUnit, getX_INLINE(), getY_INLINE());
		}
	}
}

bool CvCity::isHeadquarters() const
{
	int iI;

	for (iI = 0; iI < GC.getNumCorporationInfos(); iI++)
	{
		if (isHeadquarters((CorporationTypes)iI))
		{
			return true;
		}
	}

	return false;
}


int CvCity::getOvercrowdingPercentAnger(int iExtra) const
{
	int iOvercrowding;
	int iAnger;

	iAnger = 0;

	iOvercrowding = (getPopulation() + iExtra);

	if (iOvercrowding > 0)
	{
		iAnger += (((iOvercrowding * GC.getPERCENT_ANGER_DIVISOR()) / std::max(1, (getPopulation() + iExtra))) + 1);
	}

	return iAnger;
}


int CvCity::getNoMilitaryPercentAnger() const
{
	int iAnger;

	iAnger = 0;

	if (getMilitaryHappinessUnits() == 0)
	{
		iAnger += GC.getCachedINT(GD_NO_MILITARY_PERCENT_ANGER);
	}

	return iAnger;
}


int CvCity::getCulturePercentAnger() const
{
	int iTotalCulture;
	int iAngryCulture;
	int iCulture;
	int iI;

	iTotalCulture = plot()->countTotalCulture();

	if (iTotalCulture == 0)
	{
		return 0;
	}

	iAngryCulture = 0;

	for (iI = 0; iI < MAX_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).isEverAlive())
		{
			if (GET_PLAYER((PlayerTypes)iI).getTeam() != getTeam())
			{
				iCulture = plot()->getCulture((PlayerTypes)iI);

				if (iCulture > 0)
				{
					if (atWar(GET_PLAYER((PlayerTypes)iI).getTeam(), getTeam()))
					{
						iCulture *= std::max(0, (GC.getCachedINT(GD_AT_WAR_CULTURE_ANGER_MODIFIER) + 100));
						iCulture /= 100;
					}

					iAngryCulture += iCulture;
				}
			}
		}
	}

	return ((GC.getCachedINT(GD_CULTURE_PERCENT_ANGER) * iAngryCulture) / iTotalCulture);
}


int CvCity::getReligionPercentAnger() const
{
	int iCount;
	int iAnger;
	int iI;

	if (GC.getGameINLINE().getNumCities() == 0)
	{
		return 0;
	}

	if (getReligionCount() == 0)
	{
		return 0;
	}

	iCount = 0;

	for (iI = 0; iI < MAX_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).isAlive())
		{
			if (atWar(GET_PLAYER((PlayerTypes)iI).getTeam(), getTeam()))
			{
				FAssertMsg(GET_PLAYER((PlayerTypes)iI).getTeam() != getTeam(), "Player is at war with himself! :O");

				if (GET_PLAYER((PlayerTypes)iI).getStateReligion() != NO_RELIGION)
				{
					if (isHasReligion(GET_PLAYER((PlayerTypes)iI).getStateReligion()))
					{
						iCount += GET_PLAYER((PlayerTypes)iI).getHasReligionCount(GET_PLAYER((PlayerTypes)iI).getStateReligion());
					}
				}
			}
		}
	}

	iAnger = GC.getCachedINT(GD_RELIGION_PERCENT_ANGER);

	iAnger *= iCount;
	iAnger /= GC.getGameINLINE().getNumCities();

	iAnger /= getReligionCount();

	return iAnger;
}


int CvCity::getHurryPercentAnger(int iExtra) const
{
	if (getHurryAngerTimer() == 0)
	{
		return 0;
	}

	return ((((((getHurryAngerTimer() - 1) / flatHurryAngerLength()) + 1) * GC.getCachedINT(GD_HURRY_POP_ANGER) * GC.getPERCENT_ANGER_DIVISOR()) / std::max(1, getPopulation() + iExtra)) + 1);
}


int CvCity::getConscriptPercentAnger(int iExtra) const
{
	if (getConscriptAngerTimer() == 0)
	{
		return 0;
	}

	// MOD - START - RI - Religion Rework: buildings can soften draft unhappiness (-100: none while they stand)
	int iAnger = ((((((getConscriptAngerTimer() - 1) / flatConscriptAngerLength()) + 1) * GC.getCachedINT(GD_CONSCRIPT_POP_ANGER) * GC.getPERCENT_ANGER_DIVISOR()) / std::max(1, getPopulation() + iExtra)) + 1);
	return iAnger * std::max(0, 100 + getConscriptAngerModifier()) / 100;
	// MOD - END - RI - Religion Rework
}

int CvCity::getDefyResolutionPercentAnger(int iExtra) const
{
	if (getDefyResolutionAngerTimer() == 0)
	{
		return 0;
	}

	return ((((((getDefyResolutionAngerTimer() - 1) / flatDefyResolutionAngerLength()) + 1) * GC.getCachedINT(GD_DEFY_RESOLUTION_POP_ANGER) * GC.getPERCENT_ANGER_DIVISOR()) / std::max(1, getPopulation() + iExtra)) + 1);
}


int CvCity::getWarWearinessPercentAnger(int iExtra) const
{
	int iAnger;

	iAnger = GET_PLAYER(getOwnerINLINE()).getWarWearinessPercentAnger();

	iAnger *= std::max(0, (getWarWearinessModifier() + iExtra + GET_PLAYER(getOwnerINLINE()).getWarWearinessModifier() + 100));
	iAnger /= 200;

	return iAnger;
}


int CvCity::getLargestCityHappiness() const
{
	if (findPopulationRank() <= GC.getWorldInfo(GC.getMapINLINE().getWorldSize()).getTargetNumCities())
	{
		return GET_PLAYER(getOwnerINLINE()).getLargestCityHappiness();
	}

	return 0;
}

int CvCity::getVassalHappiness() const
{
	int iHappy = 0;

	for (int i = 0; i < MAX_TEAMS; i++)
	{
		if (getTeam() != i)
		{
			if (GET_TEAM((TeamTypes)i).isVassal(getTeam()))
			{
				iHappy += GC.getCachedINT(GD_VASSAL_HAPPINESS);
			}
		}
	}

	return iHappy;
}

int CvCity::getVassalUnhappiness() const
{
	int iUnhappy = 0;

	for (int i = 0; i < MAX_TEAMS; i++)
	{
		if (getTeam() != i)
		{
			if (GET_TEAM(getTeam()).isVassal((TeamTypes)i))
			{
				iUnhappy += GC.getCachedINT(GD_VASSAL_HAPPINESS);
			}
		}
	}

	return iUnhappy;
}


// MOD - START - Building Additional Happiness
//int CvCity::unhappyLevel(int iExtra) const
int CvCity::unhappyLevel(int iExtra, bool bIgnoreNoUnhappiness) const
// MOD - END - Building Additional Happiness
{
	int iAngerPercent;
	int iUnhappiness;
	int iI;

	iUnhappiness = 0;

	// MOD - START - Building Additional Happiness
	//if (!isNoUnhappiness())
	if (!isNoUnhappiness() || bIgnoreNoUnhappiness)
	// MOD - END - Building Additional Happiness
	{
		iAngerPercent = 0;

		iAngerPercent += getOvercrowdingPercentAnger(iExtra);
		iAngerPercent += getNoMilitaryPercentAnger();
		iAngerPercent += getCulturePercentAnger();
		iAngerPercent += getReligionPercentAnger();
		iAngerPercent += getHurryPercentAnger(iExtra);
		iAngerPercent += getConscriptPercentAnger(iExtra);
		iAngerPercent += getDefyResolutionPercentAnger(iExtra);
		iAngerPercent += getPersecutionPercentAnger(iExtra); // MOD - RI - Religion Rework
		iAngerPercent += getWarWearinessPercentAnger();
/*
** K-Mod, 5/jan/11, karadoc
** global warming anger _percent_; as part per 100.
** Unfortunately, people who made the rest of the game used anger percent to mean part per 1000
** so I have to multiply my GwPercentAnger by 10 to make it fit in.
*/
		// MOD - START - Stock Global Warming
		// TODO: Consider enabling the new global warming system
		//iAngerPercent += std::max(0, GET_PLAYER(getOwnerINLINE()).getGwPercentAnger()*10);
		// MOD - END - Stock Global Warming
// K-Mod end

		for (iI = 0; iI < GC.getNumCivicInfos(); iI++)
		{
			iAngerPercent += GET_PLAYER(getOwnerINLINE()).getCivicPercentAnger((CivicTypes)iI);
		}

		iUnhappiness = ((iAngerPercent * (getPopulation() + iExtra)) / GC.getPERCENT_ANGER_DIVISOR());

		iUnhappiness -= std::min(0, getLargestCityHappiness());
		iUnhappiness -= std::min(0, getMilitaryHappiness());
		iUnhappiness -= std::min(0, getCurrentStateReligionHappiness());
		iUnhappiness -= std::min(0, getBuildingBadHappiness());
		iUnhappiness -= std::min(0, getExtraBuildingBadHappiness());
		iUnhappiness -= std::min(0, getFeatureBadHappiness());
		iUnhappiness -= std::min(0, getBonusBadHappiness());
		iUnhappiness -= std::min(0, getReligionBadHappiness());
		iUnhappiness -= std::min(0, getCommerceHappiness());
		iUnhappiness -= std::min(0, area()->getBuildingHappiness(getOwnerINLINE()));
		iUnhappiness -= std::min(0, GET_PLAYER(getOwnerINLINE()).getBuildingHappiness());
		iUnhappiness -= std::min(0, (getExtraHappiness() + GET_PLAYER(getOwnerINLINE()).getExtraHappiness()));
		iUnhappiness -= std::min(0, GC.getHandicapInfo(getHandicapType()).getHappyBonus());
		iUnhappiness += std::max(0, getVassalUnhappiness());
		iUnhappiness += std::max(0, getEspionageHappinessCounter());
		// MOD - START - Era Effects
		iUnhappiness -= std::min(0, GET_PLAYER(getOwnerINLINE()).getEraUnhappiness());
		// MOD - END - Era Effects
	}

	return std::max(0, iUnhappiness);
}


int CvCity::happyLevel() const
{
	int iHappiness;

	iHappiness = 0;

	iHappiness += std::max(0, getLargestCityHappiness());
	iHappiness += std::max(0, getMilitaryHappiness());
	iHappiness += std::max(0, getCurrentStateReligionHappiness());
	iHappiness += std::max(0, getBuildingGoodHappiness());
	iHappiness += std::max(0, getExtraBuildingGoodHappiness());
	iHappiness += std::max(0, getFeatureGoodHappiness());
	iHappiness += std::max(0, getBonusGoodHappiness());
	iHappiness += std::max(0, getReligionGoodHappiness());
	iHappiness += std::max(0, getCommerceHappiness());
	iHappiness += std::max(0, area()->getBuildingHappiness(getOwnerINLINE()));
	iHappiness += std::max(0, GET_PLAYER(getOwnerINLINE()).getBuildingHappiness());
	iHappiness += std::max(0, (getExtraHappiness() + GET_PLAYER(getOwnerINLINE()).getExtraHappiness()));
	iHappiness += std::max(0, GC.getHandicapInfo(getHandicapType()).getHappyBonus());
	iHappiness += std::max(0, getVassalHappiness());
	// MOD - START - Era Effects
	iHappiness += std::max(0, GET_PLAYER(getOwnerINLINE()).getEraHappiness());
	// MOD - END - Era Effects

	if (getHappinessTimer() > 0)
	{
		iHappiness += GC.getCachedINT(GD_TEMP_HAPPY);
	}


	return std::max(0, iHappiness);
}


int CvCity::angryPopulation(int iExtra) const
{
	PROFILE("CvCityAI::angryPopulation");

	return range((unhappyLevel(iExtra) - happyLevel()), 0, (getPopulation() + iExtra));
}


int CvCity::visiblePopulation() const
{
	return (getPopulation() - angryPopulation() - getWorkingPopulation());
}


int CvCity::totalFreeSpecialists() const
{
	int iCount = 0;
	if (getPopulation() > 0)
	{
		iCount += getFreeSpecialist();
		iCount += area()->getFreeSpecialist(getOwnerINLINE());
		iCount += GET_PLAYER(getOwnerINLINE()).getFreeSpecialist();

		for (int iImprovement = 0; iImprovement < GC.getNumImprovementInfos(); ++iImprovement)
		{
			int iNumSpecialistsPerImprovement = getImprovementFreeSpecialists((ImprovementTypes)iImprovement);
			if (iNumSpecialistsPerImprovement > 0)
			{
				iCount += iNumSpecialistsPerImprovement * countNumImprovedPlots((ImprovementTypes)iImprovement);
			}
		}
	}

	return iCount;
}


int CvCity::extraPopulation() const
{
	return (visiblePopulation() + std::min(0, extraFreeSpecialists()));
}


int CvCity::extraSpecialists() const
{
	return (visiblePopulation() + extraFreeSpecialists());
}


int CvCity::extraFreeSpecialists() const
{
	return (totalFreeSpecialists() - getSpecialistPopulation());
}


int CvCity::unhealthyPopulation(bool bNoAngry, int iExtra) const
{
/*
** K-Mod, 27/dec/10, karadoc
** replaced NoUnhealthyPopulation with UnhealthyPopulationModifier
*/
	/* original bts code
	if (isNoUnhealthyPopulation())
	{
		return 0;
	}

	return std::max(0, ((getPopulation() + iExtra - ((bNoAngry) ? angryPopulation(iExtra) : 0))));
	*/
	int iUnhealth = getPopulation() + iExtra - ((bNoAngry)? angryPopulation(iExtra) : 0);
	iUnhealth *= std::max(0, 100+getUnhealthyPopulationModifier());
	iUnhealth = ROUND_DIVIDE(iUnhealth, 100);
	return std::max(0, iUnhealth);
/*
** K-Mod end
*/
}


int CvCity::totalGoodBuildingHealth() const
{
	return (getBuildingGoodHealth() + area()->getBuildingGoodHealth(getOwnerINLINE()) + GET_PLAYER(getOwnerINLINE()).getBuildingGoodHealth() + getExtraBuildingGoodHealth());
}


// MOD - START - Building Additional Healthiness
//int CvCity::totalBadBuildingHealth() const
int CvCity::totalBadBuildingHealth(bool bIgnoreBuildingOnlyHealthy) const
{
	//if (!isBuildingOnlyHealthy())
	if (!isBuildingOnlyHealthy() || bIgnoreBuildingOnlyHealthy)
	{
		return (getBuildingBadHealth() + area()->getBuildingBadHealth(getOwnerINLINE()) + GET_PLAYER(getOwnerINLINE()).getBuildingBadHealth() + getExtraBuildingBadHealth());
	}

	return 0;
}
// MOD - END - Building Additional Healthiness


int CvCity::goodHealth() const
{
	int iTotalHealth;
	int iHealth;

	iTotalHealth = 0;

	iHealth = getFreshWaterGoodHealth();
	if (iHealth > 0)
	{
		iTotalHealth += iHealth;
	}

	iHealth = getFeatureGoodHealth();
	if (iHealth > 0)
	{
		iTotalHealth += iHealth;
	}

	iHealth = getPowerGoodHealth();
	if (iHealth > 0)
	{
		iTotalHealth += iHealth;
	}

	iHealth = getBonusGoodHealth();
	if (iHealth > 0)
	{
		iTotalHealth += iHealth;
	}

	iHealth = totalGoodBuildingHealth();
	if (iHealth > 0)
	{
		iTotalHealth += iHealth;
	}

	iHealth = GET_PLAYER(getOwnerINLINE()).getExtraHealth() + getExtraHealth();
	if (iHealth > 0)
	{
		iTotalHealth += iHealth;
	}

	iHealth = GC.getHandicapInfo(getHandicapType()).getHealthBonus();
	if (iHealth > 0)
	{
		iTotalHealth += iHealth;
	}

	// MOD - START - Era Effects
	iHealth = GET_PLAYER(getOwnerINLINE()).getEraHealthiness();
	if (iHealth > 0)
	{
		iTotalHealth += iHealth;
	}
	// MOD - END - Era Effects
	
	return iTotalHealth;
}


int CvCity::badHealth(bool bNoAngry, int iExtra) const
{
	int iTotalHealth;
	int iHealth;

	iTotalHealth = 0;

	iHealth = getEspionageHealthCounter();
	if (iHealth > 0)
	{
		iTotalHealth -= iHealth;
	}

	iHealth = getFreshWaterBadHealth();
	if (iHealth < 0)
	{
		iTotalHealth += iHealth;
	}

	iHealth = getFeatureBadHealth();
	if (iHealth < 0)
	{
		iTotalHealth += iHealth;
	}

	iHealth = getPowerBadHealth();
	if (iHealth < 0)
	{
		iTotalHealth += iHealth;
	}

	iHealth = getBonusBadHealth();
	if (iHealth < 0)
	{
		iTotalHealth += iHealth;
	}

	iHealth = totalBadBuildingHealth();
	if (iHealth < 0)
	{
		iTotalHealth += iHealth;
	}

	iHealth = GET_PLAYER(getOwnerINLINE()).getExtraHealth() + getExtraHealth();
	if (iHealth < 0)
	{
		iTotalHealth += iHealth;
	}

	iHealth = GC.getHandicapInfo(getHandicapType()).getHealthBonus();
	if (iHealth < 0)
	{
		iTotalHealth += iHealth;
	}

	iHealth = getExtraBuildingBadHealth();
	if (iHealth < 0)
	{
		iTotalHealth += iHealth;
	}

	// MOD - START - Era Effects
	iHealth = GET_PLAYER(getOwnerINLINE()).getEraUnhealthiness();
	if (iHealth < 0)
	{
		iTotalHealth += iHealth;
	}
	// MOD - END - Era Effects

	// MOD - START - Better Nukes
	iHealth = GC.getGameINLINE().getNuclearWinterUnhealthiness();
	if (iHealth > 0)
	{
		iTotalHealth -= iHealth;
	}
	// MOD - END - Better Nukes

	return (unhealthyPopulation(bNoAngry, iExtra) - iTotalHealth);
}


int CvCity::healthRate(bool bNoAngry, int iExtra) const
{
	return std::min(0, (goodHealth() - badHealth(bNoAngry, iExtra)));
}


int CvCity::foodConsumption(bool bNoAngry, int iExtra) const
{
	return ((((getPopulation() + iExtra) - ((bNoAngry) ? angryPopulation(iExtra) : 0)) * GC.getFOOD_CONSUMPTION_PER_POPULATION()) - healthRate(bNoAngry, iExtra));
}


int CvCity::foodDifference(bool bBottom, bool bIgnoreProduction) const
{
	int iDifference;

	if (isDisorder())
	{
		return 0;
	}

	//if (isFoodProduction())
	if (!bIgnoreProduction && isFoodProduction()) // K-Mod
	{
		iDifference = std::min(0, (getYieldRate(YIELD_FOOD) - foodConsumption()));
	}
	else
	{
		iDifference = (getYieldRate(YIELD_FOOD) - foodConsumption());
	}

	if (bBottom)
	{
		if ((getPopulation() == 1) && (getFood() == 0))
		{
			iDifference = std::max(0, iDifference);
		}
	}

	return iDifference;
}


int CvCity::growthThreshold() const
{
	return (GET_PLAYER(getOwnerINLINE()).getGrowthThreshold(getPopulation()));
}


int CvCity::productionLeft() const
{
	return (getProductionNeeded() - getProduction());
}

int CvCity::getHurryCostModifier(bool bIgnoreNew) const
{
	int iModifier = 100;
	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	if (pOrderNode != NULL)
	{
		switch (pOrderNode->m_data.eOrderType)
		{
		case ORDER_TRAIN:
			iModifier = getHurryCostModifier((UnitTypes) pOrderNode->m_data.iData1, bIgnoreNew);
			break;

		case ORDER_CONSTRUCT:
			iModifier = getHurryCostModifier((BuildingTypes) pOrderNode->m_data.iData1, bIgnoreNew);
			break;

		case ORDER_CREATE:
		case ORDER_MAINTAIN:
			break;

		default:
			FAssertMsg(false, "pOrderNode->m_data.eOrderType did not match a valid option");
			break;
		}
	}

	return iModifier;
}

int CvCity::getHurryCostModifier(UnitTypes eUnit, bool bIgnoreNew) const
{
	return getHurryCostModifier(GC.getUnitInfo(eUnit).getHurryCostModifier(), getUnitProduction(eUnit), bIgnoreNew);
}

int CvCity::getHurryCostModifier(BuildingTypes eBuilding, bool bIgnoreNew) const
{
	return getHurryCostModifier(GC.getBuildingInfo(eBuilding).getHurryCostModifier(), getBuildingProduction(eBuilding), bIgnoreNew);
}

int CvCity::getHurryCostModifier(int iBaseModifier, int iProduction, bool bIgnoreNew) const
{
	int iModifier = 100;
	iModifier *= std::max(0, iBaseModifier + 100);
	iModifier /= 100;

	if (iProduction == 0 && !bIgnoreNew)
	{
		iModifier *= std::max(0, (GC.getCachedINT(GD_NEW_HURRY_MODIFIER) + 100));
		iModifier /= 100;
	}

	iModifier *= std::max(0, (GET_PLAYER(getOwnerINLINE()).getHurryModifier() + 100));
	iModifier /= 100;

	return iModifier;
}


int CvCity::hurryCost(bool bExtra) const
{
	return (getHurryCost(bExtra, productionLeft(), getHurryCostModifier(), getProductionModifier()));
}

int CvCity::getHurryCost(bool bExtra, UnitTypes eUnit, bool bIgnoreNew) const
{
	int iProductionLeft = getProductionNeeded(eUnit) - getUnitProduction(eUnit);

	return getHurryCost(bExtra, iProductionLeft, getHurryCostModifier(eUnit, bIgnoreNew), getProductionModifier(eUnit));
}

int CvCity::getHurryCost(bool bExtra, BuildingTypes eBuilding, bool bIgnoreNew) const
{
	int iProductionLeft = getProductionNeeded(eBuilding) - getBuildingProduction(eBuilding);

	return getHurryCost(bExtra, iProductionLeft, getHurryCostModifier(eBuilding, bIgnoreNew), getProductionModifier(eBuilding));
}

int CvCity::getHurryCost(bool bExtra, int iProductionLeft, int iHurryModifier, int iModifier) const
{
	int iProduction = (iProductionLeft * iHurryModifier + 99) / 100; // round up

	if (bExtra)
	{
		int iExtraProduction = getExtraProductionDifference(iProduction, iModifier);
		if (iExtraProduction > 0)
		{
			int iAdjustedProd = iProduction * iProduction;
			
			// round up
			iProduction = (iAdjustedProd + (iExtraProduction - 1)) / iExtraProduction;
		}
	}

	return std::max(0, iProduction);
}

int CvCity::hurryGold(HurryTypes eHurry) const
{
	return getHurryGold(eHurry, hurryCost(false));
}

int CvCity::getHurryGold(HurryTypes eHurry, int iHurryCost) const
{
	int iGold;

	if (GC.getHurryInfo(eHurry).getGoldPerProduction() == 0)
	{
		return 0;
	}

	iGold = (iHurryCost * GC.getHurryInfo(eHurry).getGoldPerProduction());

	return std::max(1, iGold);
}


int CvCity::hurryPopulation(HurryTypes eHurry) const
{
	return (getHurryPopulation(eHurry, hurryCost(true)));
}

int CvCity::getHurryPopulation(HurryTypes eHurry, int iHurryCost) const
{
	if (GC.getHurryInfo(eHurry).getProductionPerPopulation() == 0)
	{
		return 0;
	}

	int iPopulation = (iHurryCost - 1) / GC.getGameINLINE().getProductionPerPopulation(eHurry);

	return std::max(1, (iPopulation + 1));
}

int CvCity::hurryProduction(HurryTypes eHurry) const
{
	int iProduction;

	if (GC.getHurryInfo(eHurry).getProductionPerPopulation() > 0)
	{
		iProduction = (100 * getExtraProductionDifference(hurryPopulation(eHurry) * GC.getGameINLINE().getProductionPerPopulation(eHurry))) / std::max(1, getHurryCostModifier());
		FAssert(iProduction >= productionLeft());
	}
	else
	{
		iProduction = productionLeft();
	}

	return iProduction;
}


int CvCity::flatHurryAngerLength() const
{
	int iAnger;

	iAnger = GC.getCachedINT(GD_HURRY_ANGER_DIVISOR);
	iAnger *= GC.getGameSpeedInfo(GC.getGameINLINE().getGameSpeedType()).getHurryConscriptAngerPercent();
	iAnger /= 100;
	iAnger *= std::max(0, 100 + getHurryAngerModifier());
	iAnger /= 100;

	return std::max(1, iAnger);
}


int CvCity::hurryAngerLength(HurryTypes eHurry) const
{
	if (GC.getHurryInfo(eHurry).isAnger())
	{
		return flatHurryAngerLength();
	}
	else
	{
		return 0;
	}
}


int CvCity::maxHurryPopulation() const
{
	return (getPopulation() / 2);
}


int CvCity::cultureDistance(int iDX, int iDY) const
{
	return std::max(1, plotDistance(0, 0, iDX, iDY));
}


int CvCity::cultureStrength(PlayerTypes ePlayer) const
{
	CvPlot* pLoopPlot;
	int iStrength;
	int iI;

	iStrength = 1;

	iStrength += (getHighestPopulation() * 2);

	for (iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		pLoopPlot = plotDirection(getX_INLINE(), getY_INLINE(), ((DirectionTypes)iI));

		if (pLoopPlot != NULL)
		{
			if (pLoopPlot->getOwnerINLINE() == ePlayer)
			{
				iStrength += (GC.getGameINLINE().getCurrentEra() + 1);
			}
		}
	}

/*
** K-Mod, 7/jan/11, karadoc
** changed so that culture strength asymptotes as the attacking culture approaches 100%
*/
	/* original bts code
	iStrength *= std::max(0, (((GC.getCachedINT(GD_REVOLT_TOTAL_CULTURE_MODIFIER) * (plot()->getCulture(ePlayer) - plot()->getCulture(getOwnerINLINE()) + 1)) / (plot()->getCulture(ePlayer) + 1)) + 100));
	*/
	iStrength *= std::max(0, (GC.getCachedINT(GD_REVOLT_TOTAL_CULTURE_MODIFIER) * (plot()->getCulture(ePlayer) - plot()->getCulture(getOwnerINLINE()))) / (plot()->getCulture(getOwnerINLINE()) + 1) + 100);
/*
** K-Mod end
*/
	iStrength /= 100;

	if (GET_PLAYER(ePlayer).getStateReligion() != NO_RELIGION)
	{
		if (isHasReligion(GET_PLAYER(ePlayer).getStateReligion()))
		{
			iStrength *= std::max(0, (GC.getCachedINT(GD_REVOLT_OFFENSE_STATE_RELIGION_MODIFIER) + 100));
			iStrength /= 100;
		}
	}

	if (GET_PLAYER(getOwnerINLINE()).getStateReligion() != NO_RELIGION)
	{
		if (isHasReligion(GET_PLAYER(getOwnerINLINE()).getStateReligion()))
		{
			iStrength *= std::max(0, (GC.getCachedINT(GD_REVOLT_DEFENSE_STATE_RELIGION_MODIFIER) + 100));
			iStrength /= 100;
		}
	}

	return iStrength;
}


int CvCity::cultureGarrison(PlayerTypes ePlayer) const
{
	CLLNode<IDInfo>* pUnitNode;
	CvUnit* pLoopUnit;
	int iGarrison;

	iGarrison = 1;

	pUnitNode = plot()->headUnitNode();

	while (pUnitNode != NULL)
	{
		pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = plot()->nextUnitNode(pUnitNode);

		if (pLoopUnit->getTeam() == getTeam()) // f1rpo
			iGarrison += pLoopUnit->getUnitInfo().getCultureGarrisonValue();
	}

	if (atWar(GET_PLAYER(ePlayer).getTeam(), getTeam()))
	{
		iGarrison *= 2;
	}

	return iGarrison;
}

// K-Mod
int CvCity::culturePressureFactor() const
{
	int iAnswer = 0;
	const int iDivisor = 60;

	for (int iI = 0; iI < NUM_CITY_PLOTS; iI++)
	{
		CvPlot* pLoopPlot = getCityIndexPlot(iI);

		if (pLoopPlot != NULL && pLoopPlot->isWithinCultureRange(getOwner()))
		{
			for (int iP = 0; iP < MAX_CIV_PLAYERS; iP++)
			{
				const CvPlayer &kPlayer = GET_PLAYER((PlayerTypes)iP);
				if (kPlayer.isAlive() && kPlayer.getTeam() != getTeam() && !kPlayer.isBarbarian())
				{
					int iForeignCulture = pLoopPlot->getCulture((PlayerTypes)iP);
					// scale it by how it compares to our culture
					iForeignCulture = 100 * iForeignCulture / std::max(1, iForeignCulture + pLoopPlot->getCulture(getOwner()));
					// lower the value if the foreign culture is not allowed take control of the plot
					// lower the value if the foreign culture is not allowed to flip the city
					iForeignCulture *= 2;
					iForeignCulture /= 2 + ((!pLoopPlot->isWithinCultureRange((PlayerTypes)iP) || GET_TEAM(kPlayer.getTeam()).isVassal(getTeam()))?2 :0) + (!canCultureFlip((PlayerTypes)iP)?1 : 0);
					iAnswer += iForeignCulture * iForeignCulture;
				}
			}
		}
	}
	// dull the effects in the late-game.
	/*iAnswer *= GC.getNumEraInfos();
	iAnswer /= GET_PLAYER(getOwnerINLINE()).getCurrentEra() + GC.getNumEraInfos();*/
	iAnswer *= GC.getGameINLINE().getEstimateEndTurn();
	iAnswer /= GC.getGameINLINE().getGameTurn() + GC.getGameINLINE().getEstimateEndTurn();

	return std::min(500, 100 + iAnswer / iDivisor); // capped to avoid overly distorting the value of buildings and great people points.
}

int CvCity::getNumBuilding(BuildingTypes eIndex) const
{
	FAssertMsg(eIndex != NO_BUILDING, "BuildingType eIndex is expected to not be NO_BUILDING");

	return std::min(GC.getCITY_MAX_NUM_BUILDINGS(), getNumRealBuilding(eIndex) + getNumFreeBuilding(eIndex));
}


// MOD - START - Bonus Converters
int CvCity::getNumNonObsoleteBuilding(BuildingTypes eIndex) const
{
	FAssertMsg(eIndex != NO_BUILDING, "BuildingType eIndex is expected to not be NO_BUILDING");

	// MOD - START - Building Replacement
	//if (GET_TEAM(getTeam()).isObsoleteBuilding(eIndex))
	if (isObsoleteBuilding(eIndex))
	// MOD - END - Building Replacement
	{
		return 0;
	}

	return (getNumBuilding(eIndex));
}
// MOD - END - Bonus Converters


int CvCity::getNumActiveBuilding(BuildingTypes eIndex) const
{
	// MOD - START - Building Activation
	/*
	FAssertMsg(eIndex != NO_BUILDING, "BuildingType eIndex is expected to not be NO_BUILDING");

	// MOD - START - Building Replacement
	//if (GET_TEAM(getTeam()).isObsoleteBuilding(eIndex))
	if (isObsoleteBuilding(eIndex))
	// MOD - END - Building Replacement
	{
		return 0;
	}

	return (getNumBuilding(eIndex));
	*/
	// MOD - END - Building Activation

	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumBuildingInfos(), "eIndex expected to be < GC.getNumBuildingInfos()");
	return m_paiNumActiveBuilding[eIndex];
}


// MOD - START - Building Activation
int CvCity::calculateNumActiveBuilding(BuildingTypes eBuilding, bool bIgnorePower, bool bIgnoreReligion, bool bIgnoreCivic) const
{
	FAssertMsg(eBuilding >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eBuilding < GC.getNumBuildingInfos(), "eIndex expected to be < GC.getNumBuildingInfos()");

	int iNumBuilding = getNumBuilding(eBuilding);
	if (iNumBuilding == 0)
	{
		return 0;
	}

	// MOD - START - Building Replacement
	//if (GET_TEAM(getTeam()).isObsoleteBuilding(eIndex))
	if (isObsoleteBuilding(eBuilding))
	// MOD - END - Building Replacement
	{
		return 0;
	}

	// MOD - START - Building Disablement
	if (isDisabledBuilding(eBuilding, bIgnorePower, bIgnoreReligion, bIgnoreCivic))
	{
		return 0;
	}
	// MOD - END - Building Disablement

	// MOD - START - Bonus Converters
	//return iNumBuilding;
	CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);

	if (kBuilding.isBonusConverter())
	{
		// MOD - START - RI - Exclusive power plants
		// Moved to getNumFueledConverters
		return getNumFueledConverters(eBuilding, iNumBuilding);
		// MOD - END - RI - Exclusive power plants
	}
	else
	{
		return iNumBuilding;
	}
	// MOD - END - Bonus Converters
}


// MOD - START - RI - Exclusive power plants
// How many of iNumBuilding copies of this converter could run here right now, given what the
// converters of the same type elsewhere in the plot group have already claimed. Shared by
// calculateNumActiveBuilding() and isPowerPlantSupplying(), so that a power plant is never
// chosen as the active one when it can't actually get its fuel.
int CvCity::getNumFueledConverters(BuildingTypes eBuilding, int iNumBuilding) const
{
	const CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);

	if (plot()->isPlotGroupBonusDisabled())
	{
		// Converters shut off when the plot's bonuses have been removed
		return 0;
	}

	CvPlotGroup* pPlotGroup = plot()->getOwnerPlotGroup();

	if (pPlotGroup != NULL)
	{
		int iOldNumActiveBuilding = getNumActiveBuilding(eBuilding);
		int iNumAvailableBonus;
		int iNewNumActiveBuilding = 0;

		for (int iI = 0; iI < iNumBuilding; iI++)
		{
			for (int iConsumedBonusIndex = 0; iConsumedBonusIndex < kBuilding.getNumConsumedBonuses(); iConsumedBonusIndex++)
			{
				BonusTypes eConsumedBonus = (BonusTypes)kBuilding.getConsumedBonusType(iConsumedBonusIndex);
				int iConsumedAmount = kBuilding.getConsumedBonusAmount(iConsumedBonusIndex);

				// Calculate the number of bonuses available by starting with the number in this city
				iNumAvailableBonus = getNumBonuses(eConsumedBonus);	// This will be zero if the city has a NoBonus

				// Subtract the number of bonsues already consumed by any instances of this
				// building anywhere in the entire plot group
				iNumAvailableBonus -= pPlotGroup->getNumBonusConverterConsumedBonusesByIndex(eBuilding, iConsumedBonusIndex);

				// Some of those bonuses may have been consumed by this city;
				// to compensate for this we add them back in so that our count reflects
				// all of the bonuses available for this city.
				iNumAvailableBonus += iConsumedAmount * iOldNumActiveBuilding;

				if ((iConsumedAmount * (iI + 1)) > iNumAvailableBonus)
				{
					return iNewNumActiveBuilding;
				}
			}

			iNewNumActiveBuilding++;
		}

		return iNewNumActiveBuilding;
	}
	else
	{
		return 0;
	}
}
// MOD - END - RI - Exclusive power plants


void CvCity::changeNumActiveBuilding(BuildingTypes eBuilding, int iChange)
{
	FAssertMsg(eBuilding >= 0, "eBuilding is expected to be non-negative (invalid Index)");
	FAssertMsg(eBuilding < GC.getNumBuildingInfos(), "eBuilding is expected to be within maximum bounds (invalid Index)");

	m_paiNumActiveBuilding[eBuilding] += iChange;

	FAssert(getNumActiveBuilding(eBuilding) >= 0);
	FAssert(getNumActiveBuilding(eBuilding) <= getNumBuilding(eBuilding));

	// MOD - START - Epidemics
	invalidateEpidemicStaticModifier();
	// MOD - END - Epidemics

	// MOD - START - City Messages
	changeNumActiveBuildingChange(eBuilding, iChange);
	// MOD - END - City Messages
}


void CvCity::updateNumActiveBuilding(BuildingTypes eBuilding)
{
	FAssertMsg(eBuilding >= 0, "eBuilding expected to be >= 0");
	FAssertMsg(eBuilding < GC.getNumBuildingInfos(), "eBuilding expected to be < GC.getNumBuildingInfos()");

	int iChange = calculateNumActiveBuilding(eBuilding) - getNumActiveBuilding(eBuilding);
	if (iChange != 0)
	{
		processBuildingActivation(eBuilding, iChange);
	}
}


void CvCity::updateNumActiveBuilding(std::vector<BuildingTypes>& aeBuildings)
{
	for (std::vector<BuildingTypes>::const_iterator it = aeBuildings.begin(); it != aeBuildings.end(); ++it)
	{
		updateNumActiveBuilding((*it));
	}
}
// MOD - END - Building Activation


// MOD - START - City Messages
int CvCity::getNumActiveBuildingChange(BuildingTypes eBuilding) const
{
	FAssertMsg(eBuilding >= 0, "eBuilding expected to be >= 0");
	FAssertMsg(eBuilding < GC.getNumBuildingInfos(), "eBuilding expected to be < GC.getNumBuildingInfos()");

	return m_paiNumActiveBuildingChange[eBuilding];
}


void CvCity::setNumActiveBuildingChange(BuildingTypes eBuilding, int iNewValue)
{
	FAssertMsg(eBuilding >= 0, "eBuilding expected to be >= 0");
	FAssertMsg(eBuilding < GC.getNumBuildingInfos(), "eBuilding expected to be < GC.getNumBuildingInfos()");

	m_paiNumActiveBuildingChange[eBuilding] = iNewValue;
}


void CvCity::changeNumActiveBuildingChange(BuildingTypes eBuilding, int iChange)
{
	setNumActiveBuildingChange(eBuilding, getNumActiveBuildingChange(eBuilding) + iChange);
}
// MOD - END - City Messages


bool CvCity::hasActiveWorldWonder() const
{
	int iI;

	for (iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		if (isWorldWonderClass((BuildingClassTypes)(GC.getBuildingInfo((BuildingTypes)iI).getBuildingClassType())))
		{
			// MOD - START - Building Replacement
			//if (getNumRealBuilding((BuildingTypes)iI) > 0 && !(GET_TEAM(getTeam()).isObsoleteBuilding((BuildingTypes)iI)))
			if (getNumActiveBuilding((BuildingTypes)iI) > 0)
			// MOD - END - Building Replacement
			{
				return true;
			}
		}
	}

	return false;
}

/************************************************************************************************/
/* UNOFFICIAL_PATCH                       03/04/10                     Mongoose & jdog5000      */
/*                                                                                              */
/* Bugfix                                                                                       */
/************************************************************************************************/
// From Mongoose SDK
int CvCity::getNumActiveWorldWonders() const
{
	int iI;
	int iCount = 0;

	for (iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		if (isWorldWonderClass((BuildingClassTypes)(GC.getBuildingInfo((BuildingTypes)iI).getBuildingClassType())))
		{
			// MOD - START - Building Activation
			//if (getNumRealBuilding((BuildingTypes)iI) > 0 && !(GET_TEAM(getTeam()).isObsoleteBuilding((BuildingTypes)iI)))
			if (getNumActiveBuilding((BuildingTypes)iI) > 0)
			// MOD - END - Building Activation
			{
				iCount++;
			}
		}
	}

	return iCount;
}
/************************************************************************************************/
/* UNOFFICIAL_PATCH                        END                                                  */
/************************************************************************************************/


int CvCity::getReligionCount() const
{
	int iCount;
	int iI;

	iCount = 0;

	for (iI = 0; iI < GC.getNumReligionInfos(); iI++)
	{
		if (isHasReligion((ReligionTypes)iI))
		{
			iCount++;
		}
	}

	return iCount;
}

int CvCity::getCorporationCount() const
{
	int iCount;
	int iI;

	iCount = 0;

	for (iI = 0; iI < GC.getNumCorporationInfos(); iI++)
	{
		if (isHasCorporation((CorporationTypes)iI))
		{
			iCount++;
		}
	}

	return iCount;
}


int CvCity::getID() const
{
	return m_iID;
}


int CvCity::getIndex() const
{
	return (getID() & FLTA_INDEX_MASK);
}


IDInfo CvCity::getIDInfo() const
{
	IDInfo city(getOwnerINLINE(), getID());
	return city;
}


void CvCity::setID(int iID)
{
	m_iID = iID;
}


int CvCity::getX() const
{
	return m_iX;
}


int CvCity::getY() const
{
	return m_iY;
}


bool CvCity::at(int iX,  int iY) const
{
	return ((getX_INLINE() == iX) && (getY_INLINE() == iY));
}


bool CvCity::at(CvPlot* pPlot) const
{
	return (plot() == pPlot);
}


CvPlot* CvCity::plot() const
{
	return GC.getMapINLINE().plotSorenINLINE(getX_INLINE(), getY_INLINE());
}


CvPlotGroup* CvCity::plotGroup(PlayerTypes ePlayer) const
{
	return plot()->getPlotGroup(ePlayer);
}


bool CvCity::isConnectedTo(CvCity* pCity) const
{
	return plot()->isConnectedTo(pCity);
}


bool CvCity::isConnectedToCapital(PlayerTypes ePlayer) const
{
	return plot()->isConnectedToCapital(ePlayer);
}


int CvCity::getArea() const
{
	return plot()->getArea();
}

CvArea* CvCity::area() const
{
	return plot()->area();
}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      01/02/09                                jdog5000      */
/*                                                                                              */
/* General AI                                                                                   */
/************************************************************************************************/
CvArea* CvCity::waterArea(bool bNoImpassable) const
{
	return plot()->waterArea(bNoImpassable);
}

// Expose plot function through city
// MOD - START - Multiple City Water Areas
/*
CvArea* CvCity::secondWaterArea(bool bNoImpassable) const
{
	return plot()->secondWaterArea(bNoImpassable);
}
*/

void CvCity::waterAreas(CvArea* (&aWaterAreas)[MAX_CITY_WATER_AREAS], int &iNumWaterAreas, bool bNoImpassable, TeamTypes eRelevantTeam) const
{
	return plot()->waterAreas(aWaterAreas, iNumWaterAreas, bNoImpassable, eRelevantTeam);
}
// MOD - END - Multiple City Water Areas

// Find the largest water area shared by this city and other city, if any
CvArea* CvCity::sharedWaterArea(CvCity* pOtherCity) const
{
	// MOD - START - Multiple City Water Areas
	/*
	CvArea* pWaterArea = waterArea(true);
	if( pWaterArea != NULL )
	{
		CvArea* pOtherWaterArea = pOtherCity->waterArea(true);
		if( pOtherWaterArea != NULL )
		{
			if( pWaterArea == pOtherWaterArea )
			{
				return pWaterArea;
			}
			else
			{
				CvArea* pSecondWaterArea = secondWaterArea();
				CvArea* pOtherSecondWaterArea = pOtherCity->secondWaterArea();

				if( pSecondWaterArea != NULL && pSecondWaterArea == pOtherWaterArea )
				{
					return pSecondWaterArea;
				}
				else if( pOtherSecondWaterArea != NULL && pWaterArea == pOtherSecondWaterArea )
				{
					return pWaterArea;
				}
				else if( pSecondWaterArea != NULL && pOtherSecondWaterArea != NULL && pSecondWaterArea == pOtherSecondWaterArea )
				{
					return pSecondWaterArea;
				}
			}
		}
	}
	*/

	int iNumWaterAreas;
	CvArea* aWaterAreas[MAX_CITY_WATER_AREAS];
	waterAreas(aWaterAreas, iNumWaterAreas, true);
	if (iNumWaterAreas > 0)
	{
		int iNumOtherWaterAreas;
		CvArea* aOtherWaterAreas[MAX_CITY_WATER_AREAS];
		pOtherCity->waterAreas(aOtherWaterAreas, iNumOtherWaterAreas, true);
		if (iNumOtherWaterAreas > 0)
		{
			for (int iI = 0; iI < iNumWaterAreas; iI++)
			{
				for (int iJ = 0; iJ < iNumOtherWaterAreas; iJ++)
				{
					if (aWaterAreas[iI] == aOtherWaterAreas[iJ])
					{
						return aWaterAreas[iI];
					}
				}
			}
		}
	}
	// MOD - END - Multiple City Water Areas

	return NULL;
}

bool CvCity::isBlockaded() const
{
	int iI;
	CvPlot* pAdjacentPlot;

	for (iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		pAdjacentPlot = plotDirection(getX_INLINE(), getY_INLINE(), ((DirectionTypes)iI));

		if (pAdjacentPlot != NULL)
		{
			if( pAdjacentPlot->getBlockadedCount(getTeam()) > 0 )
			{
				return true;
			}
		}
	}

	return false;
}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

CvPlot* CvCity::getRallyPlot() const
{
	return GC.getMapINLINE().plotSorenINLINE(m_iRallyX, m_iRallyY);
}


void CvCity::setRallyPlot(CvPlot* pPlot)
{
	if (getRallyPlot() != pPlot)
	{
		if (pPlot != NULL)
		{
			m_iRallyX = pPlot->getX_INLINE();
			m_iRallyY = pPlot->getY_INLINE();
		}
		else
		{
			m_iRallyX = INVALID_PLOT_COORD;
			m_iRallyY = INVALID_PLOT_COORD;
		}

		if (isCitySelected())
		{
			gDLL->getInterfaceIFace()->setDirty(ColoredPlots_DIRTY_BIT, true);
		}
	}
}


int CvCity::getGameTurnFounded() const
{
	return m_iGameTurnFounded;
}


void CvCity::setGameTurnFounded(int iNewValue)
{
	if (getGameTurnFounded() != iNewValue)
	{
		m_iGameTurnFounded = iNewValue;
		FAssert(getGameTurnFounded() >= 0);

		GC.getMapINLINE().updateWorkingCity();
	}
}


int CvCity::getGameTurnAcquired() const
{
	return m_iGameTurnAcquired;
}


void CvCity::setGameTurnAcquired(int iNewValue)
{
	m_iGameTurnAcquired = iNewValue;
	FAssert(getGameTurnAcquired() >= 0);
}


int CvCity::getPopulation() const
{
	return m_iPopulation;
}


void CvCity::setPopulation(int iNewValue)
{
	int iOldPopulation;

	iOldPopulation = getPopulation();

	if (iOldPopulation != iNewValue)
	{
		m_iPopulation = iNewValue;

		FAssert(getPopulation() >= 0);

		GET_PLAYER(getOwnerINLINE()).invalidatePopulationRankCache();

		if (getPopulation() > getHighestPopulation())
		{
			setHighestPopulation(getPopulation());
		}

		area()->changePopulationPerPlayer(getOwnerINLINE(), (getPopulation() - iOldPopulation));
		GET_PLAYER(getOwnerINLINE()).changeTotalPopulation(getPopulation() - iOldPopulation);
		GET_TEAM(getTeam()).changeTotalPopulation(getPopulation() - iOldPopulation);
		GC.getGameINLINE().changeTotalPopulation(getPopulation() - iOldPopulation);

		if (iOldPopulation > 0)
		{
			area()->changePower(getOwnerINLINE(), -(getPopulationPower(iOldPopulation)));
		}
		if (getPopulation() > 0)
		{
			area()->changePower(getOwnerINLINE(), getPopulationPower(getPopulation()));
		}

		plot()->updateYield();

		updateMaintenance();

		if (((iOldPopulation == 1) && (getPopulation() > 1)) ||
			  ((getPopulation() == 1) && (iOldPopulation > 1))
			  || ((getPopulation() > iOldPopulation) && (GET_PLAYER(getOwnerINLINE()).getNumCities() <= 2)))
		{
			if (!isHuman())
			{
				AI_setChooseProductionDirty(true);
			}
		}

		GET_PLAYER(getOwnerINLINE()).AI_makeAssignWorkDirty();

		setInfoDirty(true);
		setLayoutDirty(true);

		plot()->plotAction(PUF_makeInfoBarDirty);

		if ((getOwnerINLINE() == GC.getGameINLINE().getActivePlayer()) && isCitySelected())
		{
			gDLL->getInterfaceIFace()->setDirty(SelectionButtons_DIRTY_BIT, true);
			gDLL->getInterfaceIFace()->setDirty(CityScreen_DIRTY_BIT, true);
		}

		//updateGenericBuildings();
	}
}


void CvCity::changePopulation(int iChange)
{
	setPopulation(getPopulation() + iChange);
}


long CvCity::getRealPopulation() const
{
	return (((long)(pow((float)getPopulation(), 2.8f))) * 1000);
}

int CvCity::getHighestPopulation() const
{
	return m_iHighestPopulation;
}


void CvCity::setHighestPopulation(int iNewValue)
{
 	m_iHighestPopulation = iNewValue;
	FAssert(getHighestPopulation() >= 0);
}


int CvCity::getWorkingPopulation() const
{
	return m_iWorkingPopulation;
}


void CvCity::changeWorkingPopulation(int iChange)														
{
	m_iWorkingPopulation = (m_iWorkingPopulation + iChange);
	FAssert(getWorkingPopulation() >= 0);
}


int CvCity::getSpecialistPopulation() const
{
	return m_iSpecialistPopulation;
}


void CvCity::changeSpecialistPopulation(int iChange)													
{
	if (iChange != 0)
	{
		m_iSpecialistPopulation = (m_iSpecialistPopulation + iChange);
		FAssert(getSpecialistPopulation() >= 0);

		GET_PLAYER(getOwnerINLINE()).invalidateYieldRankCache();

		updateCommerce();
	}
}


int CvCity::getNumGreatPeople() const
{
	return m_iNumGreatPeople;
}


void CvCity::changeNumGreatPeople(int iChange)															
{
	if (iChange != 0)
	{
		m_iNumGreatPeople = (m_iNumGreatPeople + iChange);
		FAssert(getNumGreatPeople() >= 0);

		updateCommerce();
	}
}


int CvCity::getBaseGreatPeopleRate() const
{
	return m_iBaseGreatPeopleRate;
}


long CvCity::getGreatPeopleRate() const
{
	if (isDisorder())
	{
		return 0;
	}

	return ((getBaseGreatPeopleRate() * getTotalGreatPeopleRateModifier()));
}


int CvCity::getTotalGreatPeopleRateModifier() const
{
	int iModifier;

	iModifier = getGreatPeopleRateModifier();

	iModifier += GET_PLAYER(getOwnerINLINE()).getGreatPeopleRateModifier();

	if (GET_PLAYER(getOwnerINLINE()).getStateReligion() != NO_RELIGION)
	{
		if (isHasReligion(GET_PLAYER(getOwnerINLINE()).getStateReligion()))
		{
			iModifier += GET_PLAYER(getOwnerINLINE()).getStateReligionGreatPeopleRateModifier();
		}
	}

	if (GET_PLAYER(getOwnerINLINE()).isGoldenAge())
	{
		iModifier += GC.getCachedINT(GD_GOLDEN_AGE_GREAT_PEOPLE_MODIFIER);
	}

	return std::max(0, (iModifier + 100));
}


void CvCity::changeBaseGreatPeopleRate(int iChange)
{
	m_iBaseGreatPeopleRate = (m_iBaseGreatPeopleRate + iChange);
	FAssert(getBaseGreatPeopleRate() >= 0);
}


int CvCity::getGreatPeopleRateModifier() const
{
	return m_iGreatPeopleRateModifier;
}


void CvCity::changeGreatPeopleRateModifier(int iChange)
{
	m_iGreatPeopleRateModifier = (m_iGreatPeopleRateModifier + iChange);
}

// BUG - Building Additional Great People - start
/*
 * Returns the total additional great people rate that adding one of the given buildings will provide.
 *
 * Doesn't check if the building can be constructed in this city.
 */
int CvCity::getAdditionalGreatPeopleRateByBuilding(BuildingTypes eBuilding) const
{
	FAssertMsg(eBuilding >= 0, "eBuilding expected to be >= 0");
	FAssertMsg(eBuilding < GC.getNumBuildingInfos(), "eBuilding expected to be < GC.getNumBuildingInfos()");

	int iRate = getBaseGreatPeopleRate();
	int iModifier = getTotalGreatPeopleRateModifier();
	int iExtra = ((iRate + getAdditionalBaseGreatPeopleRateByBuilding(eBuilding)) * (iModifier + getAdditionalGreatPeopleRateModifierByBuilding(eBuilding)) / 100) - (iRate * iModifier / 100);

	return iExtra;
}

/*
 * Returns the additional great people rate that adding one of the given buildings will provide.
 *
 * Doesn't check if the building can be constructed in this city.
 */
int CvCity::getAdditionalBaseGreatPeopleRateByBuilding(BuildingTypes eBuilding) const
{
	FAssertMsg(eBuilding >= 0, "eBuilding expected to be >= 0");
	FAssertMsg(eBuilding < GC.getNumBuildingInfos(), "eBuilding expected to be < GC.getNumBuildingInfos()");

	CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);
	// MOD - START - Building Replacement
	//bool bObsolete = GET_TEAM(getTeam()).isObsoleteBuilding(eBuilding);
	bool bObsolete = isObsoleteBuilding(eBuilding);
	// MOD - END - Building Replacement
	int iExtraRate = 0;

	iExtraRate += kBuilding.getGreatPeopleRateChange();

	// Specialists
	if (!bObsolete)
	{
		for (int iI = 0; iI < GC.getNumSpecialistInfos(); ++iI)
		{
			if (kBuilding.getFreeSpecialistCount((SpecialistTypes)iI) != 0)
			{
				iExtraRate += getAdditionalBaseGreatPeopleRateBySpecialist((SpecialistTypes)iI, kBuilding.getFreeSpecialistCount((SpecialistTypes)iI));
			}
		}
	}

	return iExtraRate;
}

/*
 * Returns the additional great people rate modifier that adding one of the given buildings will provide.
 *
 * Doesn't check if the building can be constructed in this city.
 */
int CvCity::getAdditionalGreatPeopleRateModifierByBuilding(BuildingTypes eBuilding) const
{
	FAssertMsg(eBuilding >= 0, "eBuilding expected to be >= 0");
	FAssertMsg(eBuilding < GC.getNumBuildingInfos(), "eBuilding expected to be < GC.getNumBuildingInfos()");

	CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);
	// MOD - START - Building Replacement
	//bool bObsolete = GET_TEAM(getTeam()).isObsoleteBuilding(eBuilding);
	bool bObsolete = isObsoleteBuilding(eBuilding);
	// MOD - END - Building Replacement
	int iExtraModifier = 0;

	if (!bObsolete)
	{
		iExtraModifier += kBuilding.getGreatPeopleRateModifier();
		iExtraModifier += kBuilding.getGlobalGreatPeopleRateModifier();
	}

	return iExtraModifier;
}
// BUG - Building Additional Great People - end


// BUG - Specialist Additional Great People - start
/*
 * Returns the total additional great people rate that changing the number of the given specialist will provide/remove.
 */
int CvCity::getAdditionalGreatPeopleRateBySpecialist(SpecialistTypes eSpecialist, int iChange) const
{
	int iRate = getBaseGreatPeopleRate();
	int iModifier = getTotalGreatPeopleRateModifier();
	int iExtraRate = getAdditionalBaseGreatPeopleRateBySpecialist(eSpecialist, iChange);

	int iExtra = ((iRate + iExtraRate) * iModifier / 100) - (iRate * iModifier / 100);

	return iExtra;
}

/*
 * Returns the additional great people rate that changing the number of the given specialist will provide/remove.
 */
int CvCity::getAdditionalBaseGreatPeopleRateBySpecialist(SpecialistTypes eSpecialist, int iChange) const
{
	FAssertMsg(eSpecialist >= 0, "eSpecialist expected to be >= 0");
	FAssertMsg(eSpecialist < GC.getNumSpecialistInfos(), "eSpecialist expected to be < GC.getNumSpecialistInfos()");

	return iChange * GC.getSpecialistInfo(eSpecialist).getGreatPeopleRateChange();
}
// BUG - Specialist Additional Great People - end


int CvCity::getGreatPeopleProgress() const
{
	return (m_iGreatPeopleProgress / 100);
}


void CvCity::changeGreatPeopleProgress(int iChange)
{
	m_iGreatPeopleProgress = (m_iGreatPeopleProgress + iChange);
	FAssert(getGreatPeopleProgress() >= 0);
}


int CvCity::getNumWorldWonders() const
{
	return m_iNumWorldWonders;
}


void CvCity::changeNumWorldWonders(int iChange)
{
	m_iNumWorldWonders = (m_iNumWorldWonders + iChange);
	FAssert(getNumWorldWonders() >= 0);
}


int CvCity::getNumTeamWonders() const
{
	return m_iNumTeamWonders;
}


void CvCity::changeNumTeamWonders(int iChange)
{
	m_iNumTeamWonders = (m_iNumTeamWonders + iChange);
	FAssert(getNumTeamWonders() >= 0);
}


int CvCity::getNumNationalWonders() const
{
	return m_iNumNationalWonders;
}


void CvCity::changeNumNationalWonders(int iChange)
{
	m_iNumNationalWonders = (m_iNumNationalWonders + iChange);
	FAssert(getNumNationalWonders() >= 0);
}


int CvCity::getNumBuildings() const
{
	return m_iNumBuildings;
}


void CvCity::changeNumBuildings(int iChange)
{
	m_iNumBuildings = (m_iNumBuildings + iChange);
	FAssert(getNumBuildings() >= 0);
}


int CvCity::getGovernmentCenterCount() const																
{
	return m_iGovernmentCenterCount;
}


bool CvCity::isGovernmentCenter() const
{
	return (getGovernmentCenterCount() > 0);
}


void CvCity::changeGovernmentCenterCount(int iChange)
{
	if (iChange != 0)
	{
		m_iGovernmentCenterCount = (m_iGovernmentCenterCount + iChange);
		FAssert(getGovernmentCenterCount() >= 0);

		GET_PLAYER(getOwnerINLINE()).updateMaintenance();
	}
}


// BUG - Building Saved Maintenance - start
/*
 * Returns the total additional gold from saved maintenance times 100 that adding one of the given buildings will provide.
 *
 * Doesn't check if the building can be constructed in this city.
 */
int CvCity::getSavedMaintenanceTimes100ByBuilding(BuildingTypes eBuilding) const
{
	FAssertMsg(eBuilding >= 0, "eBuilding expected to be >= 0");
	FAssertMsg(eBuilding < GC.getNumBuildingInfos(), "eBuilding expected to be < GC.getNumBuildingInfos()");

	CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);
	int iModifier = kBuilding.getMaintenanceModifier();
	if (iModifier != 0 && !isDisorder() && !isWeLoveTheKingDay() && (getPopulation() > 0))
	{
		int iNewMaintenance = calculateBaseMaintenanceTimes100() * std::max(0, getMaintenanceModifier() + iModifier + 100) / 100;
		//return getMaintenanceTimes100() - iNewMaintenance;
		return ROUND_DIVIDE((getMaintenanceTimes100() - iNewMaintenance)*(100+GET_PLAYER(getOwnerINLINE()).getInflationRate()), 100); // K-Mod
	}

	return 0;
}
// BUG - Building Saved Maintenance - end

int CvCity::getMaintenance() const
{
	return m_iMaintenance / 100;
}

int CvCity::getMaintenanceTimes100() const
{
	return m_iMaintenance;
}


void CvCity::updateMaintenance()
{
	PROFILE_FUNC();

	long iOldMaintenance;
	long iNewMaintenance;

	iOldMaintenance = getMaintenanceTimes100();

	iNewMaintenance = 0;

	if (!isDisorder() && !isWeLoveTheKingDay() && (getPopulation() > 0))
	{
		iNewMaintenance = (calculateBaseMaintenanceTimes100() * std::max(0, (getMaintenanceModifier() + 100))) / 100;
	}

	if (iOldMaintenance != iNewMaintenance)
	{
		FAssert(iOldMaintenance >= 0);
		FAssert(iNewMaintenance >= 0);

		m_iMaintenance = iNewMaintenance;
		FAssert(getMaintenance() >= 0);

		GET_PLAYER(getOwnerINLINE()).changeTotalMaintenance(getMaintenanceTimes100() - iOldMaintenance);
	}
}

// K-Mod. new function to help with maintenance calculations
int CvCity::calculateMaintenanceDistance() const
{
	CvCity* pLoopCity;
	int iLoop;

	int iLongest = 0;
	int iShortestGovernment = INT_MAX;

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		iLongest = std::max(iLongest, plotDistance(getX_INLINE(), getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()));

		if (pLoopCity->isGovernmentCenter())
			iShortestGovernment = std::min(iShortestGovernment, plotDistance(getX_INLINE(), getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()));
	}
	return std::min(iLongest, iShortestGovernment);
}
// K-mod end

int CvCity::calculateDistanceMaintenance() const
{
	return (calculateDistanceMaintenanceTimes100() / 100);
}

int CvCity::calculateDistanceMaintenanceTimes100() const
{
/*
** K-Mod, 17/dec/10
** Moved the search for maintenance distance to a separate function and improved the efficiency
*/
	/* original bts code
	CvCity* pLoopCity;
	int iWorstCityMaintenance;
	int iBestCapitalMaintenance;
	int iTempMaintenance;
	int iLoop;

	iWorstCityMaintenance = 0;
	iBestCapitalMaintenance = MAX_INT;

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		iTempMaintenance = 100 * (GC.getCachedINT(GD_MAX_DISTANCE_CITY_MAINTENANCE) * plotDistance(getX_INLINE(), getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()));
	*/
		int iTempMaintenance = 100 * GC.getCachedINT(GD_MAX_DISTANCE_CITY_MAINTENANCE) * calculateMaintenanceDistance(); //K-mod

	// unaltered bts code
		iTempMaintenance *= (getPopulation() + 7);
		iTempMaintenance /= 10;

		iTempMaintenance *= std::max(0, (GET_PLAYER(getOwnerINLINE()).getDistanceMaintenanceModifier() + 100));
		iTempMaintenance /= 100;

		iTempMaintenance *= GC.getWorldInfo(GC.getMapINLINE().getWorldSize()).getDistanceMaintenancePercent();
		iTempMaintenance /= 100;

		iTempMaintenance *= GC.getHandicapInfo(getHandicapType()).getDistanceMaintenancePercent();
		iTempMaintenance /= 100;

		iTempMaintenance /= GC.getMapINLINE().maxPlotDistance();

	/* original bts code
		iWorstCityMaintenance = std::max(iWorstCityMaintenance, iTempMaintenance);

		if (pLoopCity->isGovernmentCenter())
		{
			iBestCapitalMaintenance = std::min(iBestCapitalMaintenance, iTempMaintenance);
		}
	}

	iTempMaintenance = std::min(iWorstCityMaintenance, iBestCapitalMaintenance);
	*/
/*
** K-Mod end
*/
	FAssert(iTempMaintenance >= 0);

	return iTempMaintenance;
}

int CvCity::calculateNumCitiesMaintenance() const
{
	return (calculateNumCitiesMaintenanceTimes100() / 100);
}

int CvCity::calculateNumCitiesMaintenanceTimes100() const
{
	int iNumCitiesPercent = 100;

	iNumCitiesPercent *= (getPopulation() + 17);
	iNumCitiesPercent /= 18;

	iNumCitiesPercent *= GC.getWorldInfo(GC.getMapINLINE().getWorldSize()).getNumCitiesMaintenancePercent();
	iNumCitiesPercent /= 100;

	iNumCitiesPercent *= GC.getHandicapInfo(getHandicapType()).getNumCitiesMaintenancePercent();
	iNumCitiesPercent /= 100;


		int iNumVassalCities = 0;
		for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; iPlayer++)
		{
			CvPlayer& kLoopPlayer = GET_PLAYER((PlayerTypes)iPlayer);
			if (kLoopPlayer.getTeam() != getTeam() && GET_TEAM(kLoopPlayer.getTeam()).isVassal(getTeam()))
			{
				iNumVassalCities += kLoopPlayer.getNumCities();
			}
		}

		iNumVassalCities /= std::max(1, GET_TEAM(getTeam()).getNumMembers());
		if (GET_PLAYER(getOwnerINLINE()).isNoVassalUpkeep())
		{
			iNumVassalCities = 0;
		}
	/*
	** K-Mod, 04/sep/10, karadoc
	** Reduced vassal maintenace and removed maintenace cap
	*/
		/* original BTS code
		int iNumCitiesMaintenance = (GET_PLAYER(getOwnerINLINE()).getNumCities() + iNumVassalCities) * iNumCitiesPercent;
		iNumCitiesMaintenance = std::min(iNumCitiesMaintenance, GC.getHandicapInfo(getHandicapType()).getMaxNumCitiesMaintenance() * 100); */
		int iNumCitiesMaintenance = (GET_PLAYER(getOwnerINLINE()).getNumCities() + iNumVassalCities / 2) * iNumCitiesPercent;
/*
** K-Mod end
*/

	iNumCitiesMaintenance *= std::max(0, (GET_PLAYER(getOwnerINLINE()).getNumCitiesMaintenanceModifier() + 100));
	iNumCitiesMaintenance /= 100;

	FAssert(iNumCitiesMaintenance >= 0);

	return iNumCitiesMaintenance;
}


int CvCity::calculateColonyMaintenance() const
{
	return (calculateColonyMaintenanceTimes100() / 100);
}

int CvCity::calculateColonyMaintenanceTimes100() const
{
	if (GC.getGameINLINE().isOption(GAMEOPTION_NO_VASSAL_STATES))
	{
		return 0;
	}

	CvCity* pCapital = GET_PLAYER(getOwnerINLINE()).getCapitalCity();
	if (pCapital && pCapital->area() == area())
	{
		return 0;
	}

	int iNumCitiesPercent = 100;

	iNumCitiesPercent *= (getPopulation() + 17);
	iNumCitiesPercent /= 18;

	iNumCitiesPercent *= GC.getWorldInfo(GC.getMapINLINE().getWorldSize()).getColonyMaintenancePercent();
	iNumCitiesPercent /= 100;

	iNumCitiesPercent *= GC.getHandicapInfo(getHandicapType()).getColonyMaintenancePercent();
	iNumCitiesPercent /= 100;

	int iNumCities = (area()->getCitiesPerPlayer(getOwnerINLINE()) - 1) * iNumCitiesPercent;
	
	int iMaintenance = (iNumCities * iNumCities) / 100;
	
	if (iMaintenance > 0)
	{
		iMaintenance *= (100 + GET_PLAYER(getOwnerINLINE()).getColonialModifier());
		iMaintenance /= 100;
	}

/**
*** K-Mod, 17/dec/10, karadoc
*** Changed colony maintenance cap to not include distance maintenance modifiers (such as state property)
**/
	/* original bts code
	iMaintenance = std::min(iMaintenance, (GC.getHandicapInfo(getHandicapType()).getMaxColonyMaintenance() * calculateDistanceMaintenanceTimes100()) / 100);
	*/

	int iMaintenanceCap = 100 * GC.getCachedINT(GD_MAX_DISTANCE_CITY_MAINTENANCE) * calculateMaintenanceDistance();

	iMaintenanceCap *= (getPopulation() + 7);
	iMaintenanceCap /= 10;

	iMaintenanceCap *= GC.getWorldInfo(GC.getMapINLINE().getWorldSize()).getDistanceMaintenancePercent();
	iMaintenanceCap /= 100;

	iMaintenanceCap *= GC.getHandicapInfo(getHandicapType()).getDistanceMaintenancePercent();
	iMaintenanceCap /= 100;

	iMaintenanceCap /= GC.getMapINLINE().maxPlotDistance();

	iMaintenanceCap *= GC.getHandicapInfo(getHandicapType()).getMaxColonyMaintenance();
	iMaintenanceCap /= 100;

	iMaintenance = std::min(iMaintenance, iMaintenanceCap);
/**
*** K-Mod end
**/

	FAssert(iMaintenance >= 0);

	return iMaintenance;
}


int CvCity::calculateCorporationMaintenance() const
{
	return (calculateCorporationMaintenanceTimes100() / 100);
}

int CvCity::calculateCorporationMaintenanceTimes100() const
{
	int iMaintenance = 0;

	for (int iCorporation = 0; iCorporation < GC.getNumCorporationInfos(); ++iCorporation)
	{
		if (isActiveCorporation((CorporationTypes)iCorporation))
		{
			iMaintenance += calculateCorporationMaintenanceTimes100((CorporationTypes)iCorporation);
		}
	}

	FAssert(iMaintenance >= 0);

	return iMaintenance;
}

int CvCity::calculateCorporationMaintenanceTimes100(CorporationTypes eCorporation) const
{
	int iMaintenance = 0;

	for (int iCommerce = 0; iCommerce < NUM_COMMERCE_TYPES; ++iCommerce)
	{
		iMaintenance += 100 * GC.getCorporationInfo(eCorporation).getHeadquarterCommerce(iCommerce);
	}

	int iNumBonuses = 0;
	for (int i = 0; i < GC.getNUM_CORPORATION_PREREQ_BONUSES(); ++i)
	{
		BonusTypes eBonus = (BonusTypes)GC.getCorporationInfo(eCorporation).getPrereqBonus(i);
		if (NO_BONUS != eBonus)
		{
			iNumBonuses += getNumBonuses(eBonus);
		}
	}

	int iBonusMaintenance = GC.getCorporationInfo(eCorporation).getMaintenance() * iNumBonuses;
	iBonusMaintenance *= GC.getWorldInfo(GC.getMapINLINE().getWorldSize()).getCorporationMaintenancePercent();
	iBonusMaintenance /= 100;
	iMaintenance += iBonusMaintenance;

	iMaintenance *= (getPopulation() + 17);
	iMaintenance /= 18;

	iMaintenance *= GC.getHandicapInfo(getHandicapType()).getCorporationMaintenancePercent();
	iMaintenance /= 100;

	iMaintenance *= std::max(0, (GET_PLAYER(getOwnerINLINE()).getCorporationMaintenanceModifier() + 100));
	iMaintenance /= 100;

	// K-Mod note. This division by inflation effectively cancels with the inflation factor in calculateInflatedCosts.
	// However, since city maintenance is cached and is only updated in particular situations; this adjustment
	// may result in corporation maintenance sometimes being higher than it should be - as inflation grows and
	// the correction factor to counter inflation remains unchanged.
	// This is obviously a bug; but I'm not going to worry about it right now.
	int iInflation = GET_PLAYER(getOwnerINLINE()).getInflationRate() + 100;
	if (iInflation > 0)
	{
		iMaintenance *= 100;
		iMaintenance /= iInflation;
	}

	FAssert(iMaintenance >= 0);
	// K-Mod note. This assert (and others like it) can fail sometimes during the process or updating plot groups; because the # of bonuses can be temporarily negative.

	return iMaintenance;
}


int CvCity::calculateBaseMaintenanceTimes100() const
{
	return (calculateDistanceMaintenanceTimes100() + calculateNumCitiesMaintenanceTimes100() + calculateColonyMaintenanceTimes100() + calculateCorporationMaintenanceTimes100());
}


int CvCity::getMaintenanceModifier() const
{
	return m_iMaintenanceModifier;
}


void CvCity::changeMaintenanceModifier(int iChange)
{
	if (iChange != 0)
	{
		m_iMaintenanceModifier = (m_iMaintenanceModifier + iChange);

		updateMaintenance();
	}
}


int CvCity::getWarWearinessModifier() const
{
	return m_iWarWearinessModifier;
}


void CvCity::changeWarWearinessModifier(int iChange)
{
	if (iChange != 0)
	{
		m_iWarWearinessModifier = (m_iWarWearinessModifier + iChange);

		AI_setAssignWorkDirty(true);
	}
}

// MOD - START - RI - Religion Rework
int CvCity::getConscriptAngerModifier() const
{
	return m_iConscriptAngerModifier;
}

void CvCity::changeConscriptAngerModifier(int iChange)
{
	if (iChange != 0)
	{
		m_iConscriptAngerModifier += iChange;

		AI_setAssignWorkDirty(true);
	}
}

int CvCity::getConscriptAngerLength() const
{
	return flatConscriptAngerLength() * std::max(0, 100 + getConscriptAngerModifier()) / 100;
}
// MOD - END - RI - Religion Rework


// MOD - START - Wartime Conscription
int CvCity::getWarConscript() const
{
	return m_iWarConscript;
}


void CvCity::changeWarConscript(int iChange)
{
	if (iChange != 0)
	{
		m_iWarConscript = (m_iWarConscript + iChange);
	}
}
// MOD - END - Wartime Conscription


int CvCity::getHurryAngerModifier() const
{
	return m_iHurryAngerModifier;
}


void CvCity::changeHurryAngerModifier(int iChange)
{
	if (0 != iChange)
	{
		int iRatio = 0;

		if (m_iHurryAngerTimer > 0)
		{
			iRatio = (100 * (m_iHurryAngerTimer - 1)) / std::max(1, 100 + getHurryAngerModifier());
		}

		m_iHurryAngerModifier += iChange;

		if (m_iHurryAngerTimer > 0)
		{
			m_iHurryAngerTimer = (iRatio * std::max(1, 100 + getHurryAngerModifier())) / 100 + 1;
		}
	}
}


int CvCity::getHealRate() const
{
	return m_iHealRate;
}


void CvCity::changeHealRate(int iChange)
{
	m_iHealRate = (m_iHealRate + iChange);
	FAssert(getHealRate() >= 0);
}

int CvCity::getEspionageHealthCounter() const
{
	return m_iEspionageHealthCounter;
}


void CvCity::changeEspionageHealthCounter(int iChange)
{
	if (iChange != 0)
	{
		m_iEspionageHealthCounter += iChange;
	}
}

int CvCity::getEspionageHappinessCounter() const
{
	return m_iEspionageHappinessCounter;
}


void CvCity::changeEspionageHappinessCounter(int iChange)
{
	if (iChange != 0)
	{
		m_iEspionageHappinessCounter += iChange;
	}
}


int CvCity::getFreshWaterGoodHealth() const
{
	return m_iFreshWaterGoodHealth;
}


int CvCity::getFreshWaterBadHealth() const
{
	return m_iFreshWaterBadHealth;
}


void CvCity::updateFreshWaterHealth()
{
	int iNewGoodHealth;
	int iNewBadHealth;

	iNewGoodHealth = 0;
	iNewBadHealth = 0;

	if (plot()->isFreshWater())
	{
		if (GC.getCachedINT(GD_FRESH_WATER_HEALTH_CHANGE) > 0)
		{
			iNewGoodHealth += GC.getCachedINT(GD_FRESH_WATER_HEALTH_CHANGE);
		}
		else
		{
			iNewBadHealth += GC.getCachedINT(GD_FRESH_WATER_HEALTH_CHANGE);
		}
	}

	if ((getFreshWaterGoodHealth() != iNewGoodHealth) || (getFreshWaterBadHealth() != iNewBadHealth))
	{
		m_iFreshWaterGoodHealth = iNewGoodHealth;
		m_iFreshWaterBadHealth = iNewBadHealth;
		FAssert(getFreshWaterGoodHealth() >= 0);
		FAssert(getFreshWaterBadHealth() <= 0);

		AI_setAssignWorkDirty(true);

		if (getTeam() == GC.getGameINLINE().getActiveTeam())
		{
			setInfoDirty(true);
		}
	}
}


int CvCity::getFeatureGoodHealth() const
{
	return m_iFeatureGoodHealth;
}


int CvCity::getFeatureBadHealth() const
{
	return m_iFeatureBadHealth;
}


void CvCity::updateFeatureHealth()
{
	CvPlot* pLoopPlot;
	FeatureTypes eFeature;
	int iNewGoodHealth;
	int iNewBadHealth;
	int iI;

	iNewGoodHealth = 0;
	iNewBadHealth = 0;

	// MOD - START - RI - Antimalarial Drugs
	bool bNoMalarialUnhealth = GET_TEAM(getTeam()).isNoMalarialEpidemic();
	// MOD - END - RI - Antimalarial Drugs

	for (iI = 0; iI < NUM_CITY_PLOTS; iI++)
	{
		pLoopPlot = getCityIndexPlot(iI);

		if (pLoopPlot != NULL)
		{
			eFeature = pLoopPlot->getFeatureType();

			if (eFeature != NO_FEATURE)
			{
				if (GC.getFeatureInfo(eFeature).getHealthPercent() > 0)
				{
					iNewGoodHealth += GC.getFeatureInfo(eFeature).getHealthPercent();
				}
				// MOD - START - RI - Antimalarial Drugs
				//else
				else if (!(bNoMalarialUnhealth && GC.getFeatureInfo(eFeature).isMalarial()))
				// MOD - END - RI - Antimalarial Drugs
				{
					iNewBadHealth += GC.getFeatureInfo(eFeature).getHealthPercent();
				}
			}
		}
	}

	iNewGoodHealth /= 100;
	iNewBadHealth /= 100;

	if ((getFeatureGoodHealth() != iNewGoodHealth) || (getFeatureBadHealth() != iNewBadHealth))
	{
		m_iFeatureGoodHealth = iNewGoodHealth;
		m_iFeatureBadHealth = iNewBadHealth;
		FAssert(getFeatureGoodHealth() >= 0);
		FAssert(getFeatureBadHealth() <= 0);

		AI_setAssignWorkDirty(true);

		if (getTeam() == GC.getGameINLINE().getActiveTeam())
		{
			setInfoDirty(true);
		}
	}
}

// BUG - Actual Effects - start
/*
 * Returns the additional angry population caused by the given happiness changes.
 *
 * Positive values for iBad mean an increase in unhappiness.
 */
int CvCity::getAdditionalAngryPopuplation(int iGood, int iBad) const
{
	int iHappy = happyLevel();
	int iUnhappy = unhappyLevel();
	int iPop = getPopulation();

	return range((iUnhappy + iBad) - (iHappy + iGood), 0, iPop) - range(iUnhappy - iHappy, 0, iPop);
}

/*
 * Returns the additional spoiled food caused by the given health changes.
 *
 * Positive values for iBad mean an increase in unhealthiness.
 */
int CvCity::getAdditionalSpoiledFood(int iGood, int iBad) const
{
	int iHealthy = goodHealth();
	int iUnhealthy = badHealth();
	int iRate = iHealthy - iUnhealthy;

	return std::min(0, iRate) - std::min(0, iRate + iGood - iBad);
}

/*
 * Returns the additional starvation caused by the given spoiled food.
 */
int CvCity::getAdditionalStarvation(int iSpoiledFood) const
{
	int iFood = getYieldRate(YIELD_FOOD) - foodConsumption();

	if (iSpoiledFood > 0)
	{
		if (iFood <= 0)
		{
			return iSpoiledFood;
		}
		else if (iSpoiledFood > iFood)
		{
			return iSpoiledFood - iFood;
		}
	}
	else if (iSpoiledFood < 0)
	{
		if (iFood < 0)
		{
			return std::max(iFood, iSpoiledFood);
		}
	}

	return 0;
}
// BUG - Actual Effects - end

// <advc.001c> These two functions are based on code extracted from
//   CvGameTextMgr::parseGreatPeopleHelp.
int CvCity::GPTurnsLeft() const
{
	long iRate = getGreatPeopleRate(); // base * totalModifier (100x scaled)
	if (iRate <= 0)
		return -1;
	int iGPPLeft = GET_PLAYER(getOwnerINLINE()).greatPeopleThreshold(false) - getGreatPeopleProgress();
	if (iGPPLeft <= 0)
		return 0;
	long iResult = (long)iGPPLeft * 100 / iRate;
	if (iResult * iRate < (long)iGPPLeft * 100)
		iResult++;
	return (int)iResult;
}

void CvCity::GPProjection(std::vector<std::pair<UnitTypes,int> >& aeiProjection) const
{
	if (isDisorder())
		return;
	int iTurnsLeft = GPTurnsLeft();
	if (iTurnsLeft < 0) // no GP rate
		return;
	// Sum current per-unit progress (can't use getGreatPeopleProgress() because
	// old saves may have accumulated per-unit totals without the modifier fix).
	int iTotalUnitProgress = 0;
	for (int iI = 0; iI < GC.getNumUnitInfos(); iI++)
		iTotalUnitProgress += getGreatPeopleUnitProgress((UnitTypes)iI);
	int iModifier = getTotalGreatPeopleRateModifier();
	// Projected GPP total at the birth turn (per-unit progress is 100x scaled, matching getGreatPeopleRate)
	int iProjectedTotal = iTotalUnitProgress + iTurnsLeft * getBaseGreatPeopleRate() * iModifier;
	if (iProjectedTotal <= 0)
		return;
	int iRoundedPercentages = 0;
	for (int iI = 0; iI < GC.getNumUnitInfos(); iI++)
	{
		UnitTypes eUnit = (UnitTypes)iI;
		int iUnitProjected = getGreatPeopleUnitProgress(eUnit)
				+ iTurnsLeft * getGreatPeopleUnitRate(eUnit) * iModifier;
		if (iUnitProjected > 0)
		{
			int iPercent = std::min(100, iUnitProjected * 100 / iProjectedTotal);
			iRoundedPercentages += iPercent;
			aeiProjection.push_back(std::make_pair(eUnit, iPercent));
		}
	}
	// Assign any rounding shortfall to the GP type with the largest projected share
	if (!aeiProjection.empty() && iRoundedPercentages < 100)
	{
		int iTotalError = 100 - iRoundedPercentages;
		size_t iArgmax = 0;
		int iMax = 0;
		for (size_t i = 0; i < aeiProjection.size(); i++)
		{
			if (aeiProjection[i].second > iMax)
			{
				iMax = aeiProjection[i].second;
				iArgmax = i;
			}
		}
		aeiProjection[iArgmax].second += iTotalError;
	}
} // </advc.001c>

int CvCity::getBuildingGoodHealth() const
{
	return m_iBuildingGoodHealth;
}


int CvCity::getBuildingBadHealth() const
{
	return m_iBuildingBadHealth;
}


int CvCity::getBuildingHealth(BuildingTypes eBuilding) const
{
	int iHealth = getBuildingGoodHealth(eBuilding);

	if (!isBuildingOnlyHealthy())
	{
		iHealth += getBuildingBadHealth(eBuilding);
	}

	return iHealth;
}

int CvCity::getBuildingGoodHealth(BuildingTypes eBuilding) const
{
	int iHealth = std::max(0, GC.getBuildingInfo(eBuilding).getHealth());
	iHealth += std::max(0, getBuildingHealthChange((BuildingClassTypes)GC.getBuildingInfo(eBuilding).getBuildingClassType()));
	iHealth += std::max(0, GET_PLAYER(getOwnerINLINE()).getExtraBuildingHealth(eBuilding));

	return iHealth;
}

int CvCity::getBuildingBadHealth(BuildingTypes eBuilding) const
{
	if (isBuildingOnlyHealthy())
	{
		return 0;
	}

	int iHealth = std::min(0, GC.getBuildingInfo(eBuilding).getHealth());
	iHealth += std::min(0, getBuildingHealthChange((BuildingClassTypes)GC.getBuildingInfo(eBuilding).getBuildingClassType()));
	iHealth += std::min(0, GET_PLAYER(getOwnerINLINE()).getExtraBuildingHealth(eBuilding));

	return iHealth;
}

void CvCity::changeBuildingGoodHealth(int iChange)
{
	if (iChange != 0)
	{
		m_iBuildingGoodHealth = (m_iBuildingGoodHealth + iChange);
		FAssert(getBuildingGoodHealth() >= 0);

		AI_setAssignWorkDirty(true);

		if (getTeam() == GC.getGameINLINE().getActiveTeam())
		{
			setInfoDirty(true);
		}
	}
}


void CvCity::changeBuildingBadHealth(int iChange)
{
	if (iChange != 0)
	{
		m_iBuildingBadHealth += iChange;
		FAssert(getBuildingBadHealth() <= 0);

		AI_setAssignWorkDirty(true);

		if (getTeam() == GC.getGameINLINE().getActiveTeam())
		{
			setInfoDirty(true);
		}
	}
}


int CvCity::getPowerGoodHealth() const
{
	return m_iPowerGoodHealth;
}


int CvCity::getPowerBadHealth() const
{
	return m_iPowerBadHealth;
}


void CvCity::updatePowerHealth()
{
	int iNewGoodHealth;
	int iNewBadHealth;

	iNewGoodHealth = 0;
	iNewBadHealth = 0;

	if (getPowerCount() > 0)
	{
		int iPowerHealth = GC.getCachedINT(GD_POWER_HEALTH_CHANGE);
		if (iPowerHealth > 0)
		{
			iNewGoodHealth += iPowerHealth;
		}
		else
		{
			iNewBadHealth += iPowerHealth;
		}
	}

	if (isDirtyPower())
	{
		int iDirtyPowerHealth = GC.getCachedINT(GD_DIRTY_POWER_HEALTH_CHANGE);
		if (iDirtyPowerHealth > 0)
		{
			iNewGoodHealth += iDirtyPowerHealth;
		}
		else
		{
			iNewBadHealth += iDirtyPowerHealth;
		}
	}

	if ((getPowerGoodHealth() != iNewGoodHealth) || (getPowerBadHealth() != iNewBadHealth))
	{
		m_iPowerGoodHealth = iNewGoodHealth;
		m_iPowerBadHealth = iNewBadHealth;
		FAssert(getPowerGoodHealth() >= 0);
		FAssert(getPowerBadHealth() <= 0);

		AI_setAssignWorkDirty(true);

		if (getTeam() == GC.getGameINLINE().getActiveTeam())
		{
			setInfoDirty(true);
		}
	}
}


// MOD - START - Advanced Building Prerequisites (Power)
void CvCity::updatePowerBuildings()
{
	// MOD - START - Attribute Caching
	for (int iMem = 0; iMem < GC.getNumBuildingClassesInactiveWithoutPower(); iMem++)
	{
		BuildingClassTypes eLoopBuildingClass = GC.getBuildingClassesInactiveWithoutPower(iMem);
		BuildingTypes eLoopBuilding = (BuildingTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(eLoopBuildingClass));

		if (eLoopBuilding != NO_BUILDING)
		{
			updateNumActiveBuilding(eLoopBuilding);
		}
	}
	// MOD - END - Attribute Caching
}
// MOD - END - Advanced Building Prerequisites (Power)


// MOD - START - RI - Exclusive power plants
// True if this plant would actually supply power to this city right now. A plant
// gated on a PowerBonus supplies nothing while that bonus is disconnected, or while
// every copy it could consume is claimed by plants in other cities.
bool CvCity::isPowerPlantSupplying(BuildingTypes eBuilding) const
{
	FAssertMsg(eBuilding >= 0, "eBuilding expected to be >= 0");
	FAssertMsg(eBuilding < GC.getNumBuildingInfos(), "eBuilding expected to be < GC.getNumBuildingInfos()");

	const CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);

	// A plant that consumes its fuel needs an unclaimed copy, not just a connection
	if (kBuilding.isBonusConverter() && getNumFueledConverters(eBuilding, 1) < 1)
	{
		return false;
	}

	if (kBuilding.getPowerBonus() != NO_BONUS)
	{
		return hasBonus((BonusTypes)kBuilding.getPowerBonus());
	}

	return (kBuilding.isPower() || kBuilding.isCleanPower());
}


// Health cost of running this plant, on the mod's own good/bad health scale.
// Used only to break ties between plants acquired on the same turn - i.e. the
// buildings that survived a city capture, which setNumRealBuildingTimed all
// stamps with the capture turn.
int CvCity::getPowerPlantUnhealth(BuildingTypes eBuilding) const
{
	FAssertMsg(eBuilding >= 0, "eBuilding expected to be >= 0");
	FAssertMsg(eBuilding < GC.getNumBuildingInfos(), "eBuilding expected to be < GC.getNumBuildingInfos()");

	const CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);

	int iUnhealth = 0;

	// Non-clean power costs the city POWER_HEALTH_CHANGE as a whole
	bool bSuppliesDirtyPower = (kBuilding.isPower()
		|| (kBuilding.getPowerBonus() != NO_BONUS && hasBonus((BonusTypes)kBuilding.getPowerBonus())))
		&& !kBuilding.isCleanPower();

	if (bSuppliesDirtyPower)
	{
		iUnhealth -= GC.getCachedINT(GD_POWER_HEALTH_CHANGE);
	}

	// The plant's own health, and its contribution to epidemic risk
	// (/10 matches the scale used by getAdditionalEpidemicModifierByBuilding)
	iUnhealth -= kBuilding.getHealth();
	iUnhealth += kBuilding.getEpidemicModifier() / 10;

	// Meltdown risk ranks a nuclear plant below the other clean plants
	if (kBuilding.getNukeExplosionRand() > 0)
	{
		iUnhealth++;
	}

	return iUnhealth;
}


// The single power plant that is allowed to be active in this city:
//   1. a plant that can supply power beats one that cannot
//   2. then the most recently acquired plant (a player-built swap wins)
//   3. then the least unhealthy plant (the city-acquisition tie)
//   4. then the lowest building class index (the loop keeps the incumbent)
// Note: deliberately avoids isDisabledBuilding(), which calls back into
// isSupersededPowerPlant() and hence into this function. No power plant carries
// any of the flag-based disablement reasons (isInactiveWithout*, HolyCity), so
// testing obsolescence and the explicit disablement counter here is sufficient.
BuildingTypes CvCity::getActivePowerPlant() const
{
	const CvCivilizationInfo& kCivilization = GC.getCivilizationInfo(getCivilizationType());

	BuildingTypes eBest = NO_BUILDING;
	bool bBestSupplying = false;
	int iBestTurn = MIN_INT;
	int iBestUnhealth = MAX_INT;

	for (int iMem = 0; iMem < GC.getNumPowerPlantBuildingClasses(); iMem++)
	{
		BuildingTypes eLoopBuilding = (BuildingTypes)kCivilization.getCivilizationBuildings(GC.getPowerPlantBuildingClasses(iMem));

		if (eLoopBuilding == NO_BUILDING || getNumBuilding(eLoopBuilding) <= 0)
		{
			continue;
		}

		if (isObsoleteBuilding(eLoopBuilding) || getBuildingDisablementCount(eLoopBuilding) > 0)
		{
			continue;
		}

		bool bSupplying = isPowerPlantSupplying(eLoopBuilding);
		int iTurn = getBuildingOriginalTurn(eLoopBuilding);
		int iUnhealth = getPowerPlantUnhealth(eLoopBuilding);

		bool bBetter;
		if (eBest == NO_BUILDING)
		{
			bBetter = true;
		}
		else if (bSupplying != bBestSupplying)
		{
			bBetter = bSupplying;
		}
		else if (iTurn != iBestTurn)
		{
			bBetter = (iTurn > iBestTurn);
		}
		else
		{
			bBetter = (iUnhealth < iBestUnhealth);
		}

		if (bBetter)
		{
			eBest = eLoopBuilding;
			bBestSupplying = bSupplying;
			iBestTurn = iTurn;
			iBestUnhealth = iUnhealth;
		}
	}

	return eBest;
}


bool CvCity::isSupersededPowerPlant(BuildingTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumBuildingInfos(), "eIndex expected to be < GC.getNumBuildingInfos()");

	if (!GC.getBuildingInfo(eIndex).isPowerPlant())
	{
		return false;
	}

	BuildingTypes eActive = getActivePowerPlant();
	return (eActive != NO_BUILDING && eActive != eIndex);
}


void CvCity::updatePowerPlantBuildings()
{
	// A plant swap ripples through power-dependent bonus converters back into processBonus,
	// which calls here again for this city. Re-entering mid-swap recursed without bound
	// (coal off -> converter off -> fuel gone -> coal on ...), so a nested call only marks
	// the city dirty and the outer call re-runs until activation settles.
	if (m_bUpdatingPowerPlants)
	{
		m_bPowerPlantsDirty = true;
		return;
	}

	const int iMaxPasses = 8;
	const CvCivilizationInfo& kCivilization = GC.getCivilizationInfo(getCivilizationType());

	m_bUpdatingPowerPlants = true;

	int iPass = 0;
	do
	{
		m_bPowerPlantsDirty = false;

		// Make before break: switch on the plant taking over before switching off the one it
		// supersedes, so the city never passes through an unpowered state mid-swap
		for (int iSign = 1; iSign >= -1; iSign -= 2)
		{
			for (int iMem = 0; iMem < GC.getNumPowerPlantBuildingClasses(); iMem++)
			{
				BuildingTypes eLoopBuilding = (BuildingTypes)kCivilization.getCivilizationBuildings(GC.getPowerPlantBuildingClasses(iMem));

				if (eLoopBuilding != NO_BUILDING)
				{
					int iChange = calculateNumActiveBuilding(eLoopBuilding) - getNumActiveBuilding(eLoopBuilding);
					if (iChange * iSign > 0)
					{
						updateNumActiveBuilding(eLoopBuilding);
					}
				}
			}

			// Switching a plant on rippled back here and may have changed which plant should run.
			// Decide again before switching anything off: the plant now preferred may not be on
			// yet, and dropping the old one first would cut the power that feeds it.
			if (iSign == 1 && m_bPowerPlantsDirty)
			{
				break;
			}
		}

		iPass++;
	} while (m_bPowerPlantsDirty && iPass < iMaxPasses);

	FAssertMsg(!m_bPowerPlantsDirty, "Power plant activation did not settle");

	m_bPowerPlantsDirty = false;
	m_bUpdatingPowerPlants = false;
}


// Buildings that adding eBuilding would deactivate: its static replacement chain,
// plus - for a power plant that would take over - every other plant currently
// active in this city. Fills a caller-supplied array so the projection helpers
// (getAdditional*ByBuilding, called per candidate building by the AI) allocate
// nothing. Returns the number written.
int CvCity::getBuildingsDeactivatedBy(BuildingTypes eBuilding, BuildingTypes* aeBuildings, int iMaxBuildings) const
{
	FAssertMsg(eBuilding >= 0, "eBuilding expected to be >= 0");
	FAssertMsg(eBuilding < GC.getNumBuildingInfos(), "eBuilding expected to be < GC.getNumBuildingInfos()");

	const CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);
	const CvBuildingClassInfo& kBuildingClass = GC.getBuildingClassInfo((BuildingClassTypes)kBuilding.getBuildingClassType());

	int iNum = 0;

	for (int iRep = 0; iRep < kBuildingClass.getNumReplacedBuildings() && iNum < iMaxBuildings; iRep++)
	{
		aeBuildings[iNum++] = (BuildingTypes)kBuildingClass.getReplacedBuildings(iRep);
	}

	if (kBuilding.isPowerPlant())
	{
		const CvCivilizationInfo& kCivilization = GC.getCivilizationInfo(getCivilizationType());

		for (int iMem = 0; iMem < GC.getNumPowerPlantBuildingClasses() && iNum < iMaxBuildings; iMem++)
		{
			BuildingTypes eLoopBuilding = (BuildingTypes)kCivilization.getCivilizationBuildings(GC.getPowerPlantBuildingClasses(iMem));

			if (eLoopBuilding == NO_BUILDING || eLoopBuilding == eBuilding || getNumActiveBuilding(eLoopBuilding) <= 0)
			{
				continue;
			}

			// The new plant only takes over if it would rank ahead of the incumbent
			if (!isPowerPlantSupplying(eBuilding) && isPowerPlantSupplying(eLoopBuilding))
			{
				continue;
			}

			bool bDuplicate = false;
			for (int iI = 0; iI < iNum; iI++)
			{
				if (aeBuildings[iI] == eLoopBuilding)
				{
					bDuplicate = true;
					break;
				}
			}

			if (!bDuplicate)
			{
				aeBuildings[iNum++] = eLoopBuilding;
			}
		}
	}

	FAssertMsg(iNum < iMaxBuildings, "MAX_DEACTIVATED_BUILDINGS is too small");

	return iNum;
}
// MOD - END - RI - Exclusive power plants


int CvCity::getBonusGoodHealth() const
{
	return m_iBonusGoodHealth;
}


int CvCity::getBonusBadHealth() const
{
	return m_iBonusBadHealth;
}


void CvCity::changeBonusGoodHealth(int iChange)
{
	if (iChange != 0)
	{
		m_iBonusGoodHealth += iChange;
		FAssert(getBonusGoodHealth() >= 0);

		FAssertMsg(getBonusGoodHealth() >= 0, "getBonusGoodHealth is expected to be >= 0");

		AI_setAssignWorkDirty(true);

		if (getTeam() == GC.getGameINLINE().getActiveTeam())
		{
			setInfoDirty(true);
		}
	}
}


void CvCity::changeBonusBadHealth(int iChange)
{
	if (iChange != 0)
	{
		m_iBonusBadHealth += iChange;
		FAssert(getBonusBadHealth() <= 0);

		FAssertMsg(getBonusBadHealth() <= 0, "getBonusBadHealth is expected to be <= 0");

		AI_setAssignWorkDirty(true);

		if (getTeam() == GC.getGameINLINE().getActiveTeam())
		{
			setInfoDirty(true);
		}
	}
}


int CvCity::getMilitaryHappinessUnits() const
{
	return m_iMilitaryHappinessUnits;
}


int CvCity::getMilitaryHappiness() const
{
	return (getMilitaryHappinessUnits() * GET_PLAYER(getOwnerINLINE()).getHappyPerMilitaryUnit());
}


void CvCity::changeMilitaryHappinessUnits(int iChange)
{
	if (iChange != 0)
	{
		m_iMilitaryHappinessUnits = (m_iMilitaryHappinessUnits + iChange);
		FAssert(getMilitaryHappinessUnits() >= 0);

		AI_setAssignWorkDirty(true);
	}
}


int CvCity::getBuildingGoodHappiness() const
{
	return m_iBuildingGoodHappiness;
}


int CvCity::getBuildingBadHappiness() const
{
	return m_iBuildingBadHappiness;
}


int CvCity::getBuildingHappiness(BuildingTypes eBuilding) const
{
	int iHappiness;
	int iI;

	iHappiness = GC.getBuildingInfo(eBuilding).getHappiness();

	if (GC.getBuildingInfo(eBuilding).getReligionType() != NO_RELIGION)
	{
		if (GC.getBuildingInfo(eBuilding).getReligionType() == GET_PLAYER(getOwnerINLINE()).getStateReligion())
		{
			iHappiness += GC.getBuildingInfo(eBuilding).getStateReligionHappiness();
		}
	}

	iHappiness += GET_PLAYER(getOwnerINLINE()).getExtraBuildingHappiness(eBuilding);

	for (iI = 0; iI < NUM_COMMERCE_TYPES; iI++)
	{
		iHappiness += ((GC.getBuildingInfo(eBuilding).getCommerceHappiness(iI) * GET_PLAYER(getOwnerINLINE()).getCommercePercent((CommerceTypes)iI)) / 100);
	}

	iHappiness += getBuildingHappyChange((BuildingClassTypes)GC.getBuildingInfo(eBuilding).getBuildingClassType());

	return iHappiness;
}


void CvCity::changeBuildingGoodHappiness(int iChange)
{
	if (iChange != 0)
	{
		m_iBuildingGoodHappiness = (m_iBuildingGoodHappiness + iChange);
		FAssert(getBuildingGoodHappiness() >= 0);

		AI_setAssignWorkDirty(true);
	}
}


void CvCity::changeBuildingBadHappiness(int iChange)
{
	if (iChange != 0)
	{
		m_iBuildingBadHappiness = (m_iBuildingBadHappiness + iChange);
		FAssert(getBuildingBadHappiness() <= 0);

		AI_setAssignWorkDirty(true);
	}
}


int CvCity::getExtraBuildingGoodHappiness() const
{
	return m_iExtraBuildingGoodHappiness;
}


int CvCity::getExtraBuildingBadHappiness() const
{
	return m_iExtraBuildingBadHappiness;
}


void CvCity::updateExtraBuildingHappiness()
{
	int iNewExtraBuildingGoodHappiness;
	int iNewExtraBuildingBadHappiness;
	int iChange;
	int iI;

	iNewExtraBuildingGoodHappiness = 0;
	iNewExtraBuildingBadHappiness = 0;

	// TODO: Optimize this
	for (iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		iChange = getNumActiveBuilding((BuildingTypes)iI) * GET_PLAYER(getOwnerINLINE()).getExtraBuildingHappiness((BuildingTypes)iI);

		if (iChange > 0)
		{
			iNewExtraBuildingGoodHappiness += iChange;
		}
		else
		{
			iNewExtraBuildingBadHappiness += iChange;
		}
	}

	if (getExtraBuildingGoodHappiness() != iNewExtraBuildingGoodHappiness)
	{
		m_iExtraBuildingGoodHappiness = iNewExtraBuildingGoodHappiness;
		FAssert(getExtraBuildingGoodHappiness() >= 0);

		AI_setAssignWorkDirty(true);
	}

	if (getExtraBuildingBadHappiness() != iNewExtraBuildingBadHappiness)
	{
		m_iExtraBuildingBadHappiness = iNewExtraBuildingBadHappiness;
		FAssert(getExtraBuildingBadHappiness() <= 0);

		AI_setAssignWorkDirty(true);
	}
}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      02/24/10                            EmperorFool       */
/*                                                                                              */
/* City AI                                                                                      */
/************************************************************************************************/
// BUG - Building Additional Happiness - start
/*
 * Returns the total additional happiness that adding one of the given buildings will provide
 * and sets the good and bad levels individually.
 *
 * Doesn't reset iGood or iBad to zero.
 * Doesn't check if the building can be constructed in this city.
 */
// MOD - START - Building Replacement
// Note: Changes made throughout
int CvCity::getAdditionalHappinessByBuilding(BuildingTypes eBuilding, int& iGood, int& iBad) const
{
	FAssertMsg(eBuilding >= 0, "eBuilding expected to be >= 0");
	FAssertMsg(eBuilding < GC.getNumBuildingInfos(), "eBuilding expected to be < GC.getNumBuildingInfos()");

	CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());

	CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);
	BuildingClassTypes eBuildingClass = (BuildingClassTypes)kBuilding.getBuildingClassType();

	int iStarting = iGood - iBad;
	int iStartingBad = iBad;

	int iWarWearinessModifier = kBuilding.getWarWearinessModifier();
	int iIsNoUnhappinessChange = kBuilding.isNoUnhappiness() ? 1 : 0;

	// MOD - START - RI - Exclusive power plants
	// Was: a loop over the static replacement chain. getBuildingsDeactivatedBy adds
	// the power plants this building would supersede, so every projection below
	// accounts for the plant it replaces.
	BuildingTypes aeDeactivated[MAX_DEACTIVATED_BUILDINGS];
	int iNumDeactivated = getBuildingsDeactivatedBy(eBuilding, aeDeactivated, MAX_DEACTIVATED_BUILDINGS);
	for (int iRep = 0; iRep < iNumDeactivated; iRep++)
	{
		BuildingTypes eReplacedBuilding = aeDeactivated[iRep];
		// MOD - END - RI - Exclusive power plants

		int iNumBuildings = getNumActiveBuilding(eReplacedBuilding);
		if (iNumBuildings > 0)
		{
			const CvBuildingInfo& kReplacedBuilding = GC.getBuildingInfo(eReplacedBuilding);
			BuildingClassTypes eReplacedBuildingClass = (BuildingClassTypes)kReplacedBuilding.getBuildingClassType();

			// Basic
			subtractGoodOrBad(kReplacedBuilding.getHappiness() * iNumBuildings, iGood, iBad);
	
			// Building Class
			subtractGoodOrBad(getBuildingHappyChange(eReplacedBuildingClass) * iNumBuildings, iGood, iBad);

			// Player Building
			subtractGoodOrBad(kOwner.getExtraBuildingHappiness(eReplacedBuilding) * iNumBuildings, iGood, iBad);

			// Area
			subtractGoodOrBad(kReplacedBuilding.getAreaHappiness() * iNumBuildings, iGood, iBad);

			// Religion
			if (kReplacedBuilding.getReligionType() != NO_RELIGION && kReplacedBuilding.getReligionType() == kOwner.getStateReligion())
			{
				iGood -= kReplacedBuilding.getStateReligionHappiness() * iNumBuildings;
			}

			// MOD - START - Relation Caching
			// MOD - START - Religion Affected Bonuses
			for (int iRelatedBonus = 0; iRelatedBonus < kReplacedBuilding.getNumRelatedBonuses(); iRelatedBonus++)
			{
				BonusTypes eLoopBonus = (BonusTypes)kReplacedBuilding.getRelatedBonuses(iRelatedBonus);

				if ((hasBonus(eLoopBonus) || kReplacedBuilding.getFreeBonus() == eLoopBonus) && kReplacedBuilding.getNoBonus() != eLoopBonus && !kOwner.isReligionNoBonusHappiness(eLoopBonus))
				{
					subtractGoodOrBad(kReplacedBuilding.getBonusHappinessChanges(eLoopBonus) * iNumBuildings, iGood, iBad);
				}
			}
			// MOD - END - Religion Affected Bonuses
			// MOD - END - Relation Caching

			// Commerce
			for (int iI = 0; iI < NUM_COMMERCE_TYPES; iI++)
			{
				subtractGoodOrBad(kReplacedBuilding.getCommerceHappiness(iI) * iNumBuildings * kOwner.getCommercePercent((CommerceTypes)iI) / 100, iGood, iBad);
			}

			iWarWearinessModifier -= kReplacedBuilding.getWarWearinessModifier() * iNumBuildings;
			iIsNoUnhappinessChange -= kReplacedBuilding.isNoUnhappiness() ? iNumBuildings : 0;
		}
	}

	// Basic
	addGoodOrBad(kBuilding.getHappiness(), iGood, iBad);
	
	// Building Class
	addGoodOrBad(getBuildingHappyChange(eBuildingClass), iGood, iBad);

	// Player Building
	addGoodOrBad(kOwner.getExtraBuildingHappiness(eBuilding), iGood, iBad);

	// Area
	addGoodOrBad(kBuilding.getAreaHappiness(), iGood, iBad);

	// Religion
	if (kBuilding.getReligionType() != NO_RELIGION && kBuilding.getReligionType() == GET_PLAYER(getOwnerINLINE()).getStateReligion())
	{
		iGood += kBuilding.getStateReligionHappiness();
	}

	// Bonus
	// MOD - START - Relation Caching
	// MOD - START - Religion Affected Bonuses
	for (int iRelatedBonus = 0; iRelatedBonus < kBuilding.getNumRelatedBonuses(); iRelatedBonus++)
	{
		BonusTypes eLoopBonus = (BonusTypes)kBuilding.getRelatedBonuses(iRelatedBonus);

		if ((hasBonus(eLoopBonus) || kBuilding.getFreeBonus() == eLoopBonus) && kBuilding.getNoBonus() != eLoopBonus && !kOwner.isReligionNoBonusHappiness(eLoopBonus))
		{
			addGoodOrBad(kBuilding.getBonusHappinessChanges(eLoopBonus), iGood, iBad);
		}
	}
	// MOD - START - Religion Affected Bonuses
	// MOD - END - Relation Caching

	// Commerce
	for (int iI = 0; iI < NUM_COMMERCE_TYPES; iI++)
	{
		addGoodOrBad(kBuilding.getCommerceHappiness(iI) * kOwner.getCommercePercent((CommerceTypes)iI) / 100, iGood, iBad);
	}

	// War Weariness Modifier
	if (iWarWearinessModifier != 0)
	{
		int iBaseAngerPercent = 0;

		iBaseAngerPercent += getOvercrowdingPercentAnger();
		iBaseAngerPercent += getNoMilitaryPercentAnger();
		iBaseAngerPercent += getCulturePercentAnger();
		iBaseAngerPercent += getReligionPercentAnger();
		iBaseAngerPercent += getHurryPercentAnger();
		iBaseAngerPercent += getConscriptPercentAnger();
		iBaseAngerPercent += getDefyResolutionPercentAnger();
		iBaseAngerPercent += getPersecutionPercentAnger(); // MOD - RI - Religion Rework
		for (int iI = 0; iI < GC.getNumCivicInfos(); iI++)
		{
			iBaseAngerPercent += GET_PLAYER(getOwnerINLINE()).getCivicPercentAnger((CivicTypes)iI);
		}

		int iCurrentAngerPercent = iBaseAngerPercent + getWarWearinessPercentAnger();
		int iCurrentUnhappiness = iCurrentAngerPercent * getPopulation() / GC.getPERCENT_ANGER_DIVISOR();

		int iNewAngerPercent = iBaseAngerPercent + getWarWearinessPercentAnger(iWarWearinessModifier);
		int iNewUnhappiness = iNewAngerPercent * getPopulation() / GC.getPERCENT_ANGER_DIVISOR();

		if (iWarWearinessModifier > 0)
		{
			iBad += iNewUnhappiness - iCurrentUnhappiness;
		}
		else
		{
			iGood += iCurrentUnhappiness - iNewUnhappiness;
		}
	}

	// MOD - START - RI - Religion Rework
	// Its Zeal modifiers move this city's Zeal-gap unhappiness
	if (kBuilding.isAnyReligionStat())
	{
		std::vector<int> aiZeal(GC.getNumReligionInfos(), 0);
		std::vector<int> aiDevotion(GC.getNumReligionInfos(), 0);
		getBuildingReligionStatExtras(eBuilding, RELIGION_SCOPE_ALL, &aiZeal[0], &aiDevotion[0]);
		int iDelta = getTotalReligionZealUnhappiness(&aiZeal[0]) - getTotalReligionZealUnhappiness();
		if (iDelta > 0)
		{
			iBad += iDelta;
		}
		else
		{
			iGood -= iDelta;
		}
	}
	// MOD - END - RI - Religion Rework

	// No Unhappiness
	bool bIsNoUnhappiness = (getNoUnhappinessCount() + iIsNoUnhappinessChange) > 0;
	if (isNoUnhappiness())
	{
		if (bIsNoUnhappiness)
		{
			// We're maintaining our isNoUnhappiness status, so undo all of the bad from this building
			iBad = iStartingBad;
		}
		else
		{
			// We're losing our isNoUnhappiness status, so add all of the bad back in
			iBad += unhappyLevel(true);
		}
	}
	else
	{
		if (bIsNoUnhappiness)
		{
			// We're gaining isNoUnhappiness status, so undo all of the bad from this building and all existing buildings
			iBad = iStartingBad - unhappyLevel();
		}
	}

	return iGood - iBad - iStarting;
}
// MOD - END - Building Replacement

/*
 * Returns the total additional health that adding one of the given buildings will provide
 * and sets the good and bad levels individually.
 *
 * Doesn't reset iGood or iBad to zero.
 * Doesn't check if the building can be constructed in this city.
 */
// MOD - START - Building Replacement
// Note: Changes made throughout
int CvCity::getAdditionalHealthByBuilding(BuildingTypes eBuilding, int& iGood, int& iBad) const
{
	FASSERT_BOUNDS(0, GC.getNumBuildingInfos(), eBuilding, "CvCity::getAdditionalHealthByBuilding");

	CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());

	CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);
	BuildingClassTypes eBuildingClass = (BuildingClassTypes)kBuilding.getBuildingClassType();

	int iStarting = iGood - iBad;
	int iStartingBad = iBad;

	int iBuildingOnlyHealthyChange = kBuilding.isBuildingOnlyHealthy() ? 1 : 0;
	bool bBuildingSuppliesPower = (kBuilding.isPower() || (kBuilding.getPowerBonus() != NO_BONUS && hasBonus((BonusTypes)kBuilding.getPowerBonus()))) && !kBuilding.isCleanPower();
	int iPowerCountChange = bBuildingSuppliesPower ? 1 : 0;
	int iDirtyPowerCountChange = bBuildingSuppliesPower && kBuilding.isDirtyPower() ? 1 : 0;
	int iAreaCleanPowerChange = kBuilding.isAreaCleanPower() ? 1 : 0;
	int iCleanPowerCountChange = (kBuilding.isCleanPower() && (kBuilding.getPowerBonus() == NO_BONUS || hasBonus((BonusTypes)kBuilding.getPowerBonus()))) ? 1 : 0;
	int iUnhealthyPopulationModifier = kBuilding.getUnhealthyPopulationModifier();

	int iLostBonusGood = 0;
	int iLostBonusBad = 0;

	// MOD - START - RI - Exclusive power plants
	// Was: a loop over the static replacement chain. getBuildingsDeactivatedBy adds
	// the power plants this building would supersede, so every projection below
	// accounts for the plant it replaces.
	BuildingTypes aeDeactivated[MAX_DEACTIVATED_BUILDINGS];
	int iNumDeactivated = getBuildingsDeactivatedBy(eBuilding, aeDeactivated, MAX_DEACTIVATED_BUILDINGS);
	for (int iRep = 0; iRep < iNumDeactivated; iRep++)
	{
		BuildingTypes eReplacedBuilding = aeDeactivated[iRep];
		// MOD - END - RI - Exclusive power plants

		int iNumBuildings = getNumActiveBuilding(eReplacedBuilding);
		if (iNumBuildings > 0)
		{
			const CvBuildingInfo& kReplacedBuilding = GC.getBuildingInfo(eReplacedBuilding);
			BuildingClassTypes eReplacedBuildingClass = (BuildingClassTypes)kReplacedBuilding.getBuildingClassType();

			// Basic
			subtractGoodOrBad(kReplacedBuilding.getHealth() * iNumBuildings, iGood, iBad);

			// Building Class
			subtractGoodOrBad(getBuildingHealthChange(eReplacedBuildingClass) * iNumBuildings, iGood, iBad);

			// Player Building
			subtractGoodOrBad(kOwner.getExtraBuildingHealth(eReplacedBuilding) * iNumBuildings, iGood, iBad);

			// Area
			subtractGoodOrBad(kReplacedBuilding.getAreaHealth() * iNumBuildings, iGood, iBad);

			// No Unhealthiness from Buildings
			iBuildingOnlyHealthyChange -= kReplacedBuilding.isBuildingOnlyHealthy() ? iNumBuildings : 0;

			// Bonus
			// MOD - START - Relation Caching
			// MOD - START - Religion Affected Bonuses
			for (int iRelatedBonus = 0; iRelatedBonus < kReplacedBuilding.getNumRelatedBonuses(); iRelatedBonus++)
			{
				BonusTypes eLoopBonus = (BonusTypes)kReplacedBuilding.getRelatedBonuses(iRelatedBonus);

				if ((hasBonus(eLoopBonus) || kReplacedBuilding.getFreeBonus() == eLoopBonus) && kReplacedBuilding.getNoBonus() != eLoopBonus && !kOwner.isReligionNoBonusHealthiness(eLoopBonus))
				{
					// Note: This is subtracted from separate good and bad variables so that the bonus effects aren't lost when there is no building unhealth
					subtractGoodOrBad(kReplacedBuilding.getBonusHealthChanges(eLoopBonus) * iNumBuildings, iLostBonusGood, iLostBonusBad);
				}
			}
			// MOD - END - Religion Affected Bonuses
			// MOD - END - Relation Caching

			// Power
			bBuildingSuppliesPower = (kReplacedBuilding.isPower() || (kReplacedBuilding.getPowerBonus() != NO_BONUS && hasBonus((BonusTypes)kReplacedBuilding.getPowerBonus()))) && !kReplacedBuilding.isCleanPower();
			iPowerCountChange -= bBuildingSuppliesPower ? iNumBuildings : 0;
			iDirtyPowerCountChange -= bBuildingSuppliesPower && kReplacedBuilding.isDirtyPower() ? iNumBuildings : 0;
			iAreaCleanPowerChange -= kReplacedBuilding.isAreaCleanPower() ? iNumBuildings : 0;
			iCleanPowerCountChange -= (kReplacedBuilding.isCleanPower() && (kReplacedBuilding.getPowerBonus() == NO_BONUS || hasBonus((BonusTypes)kReplacedBuilding.getPowerBonus()))) ? iNumBuildings : 0;

			// Modified unhealthiness from population
			iUnhealthyPopulationModifier -= kReplacedBuilding.getUnhealthyPopulationModifier() * iNumBuildings;
		}
	}

	// Basic
	addGoodOrBad(kBuilding.getHealth(), iGood, iBad);

	// Building Class
	addGoodOrBad(getBuildingHealthChange(eBuildingClass), iGood, iBad);

	// Player Building
	addGoodOrBad(kOwner.getExtraBuildingHealth(eBuilding), iGood, iBad);

	// Area
	addGoodOrBad(kBuilding.getAreaHealth(), iGood, iBad);

	// No Unhealthiness from Buildings
	bool bIsBuildingOnlyHealthy = kOwner.isBuildingOnlyHealthy() || (getBuildingOnlyHealthyCount() + iBuildingOnlyHealthyChange) > 0;
	if (isBuildingOnlyHealthy())
	{
		if (bIsBuildingOnlyHealthy)
		{
			// We're maintaining our isBuildingOnlyHealth status, so undo all of the bad from this building
			iBad = iStartingBad;
		}
		else
		{
			// We're losing our isBuildingOnlyHealth status, so add all of the bad back in from all existing buildings
			iBad += totalBadBuildingHealth(true);
		}
	}
	else
	{
		if (bIsBuildingOnlyHealthy)
		{
			// We're gaining isBuildingOnlyHealth status, so undo all of the bad from this building and all existing buildings
			iBad = iStartingBad - totalBadBuildingHealth();
		}
	}

	// Bonus
	// MOD - START - Relation Caching
	// MOD - START - Religion Affected Bonuses
	for (int iRelatedBonus = 0; iRelatedBonus < kBuilding.getNumRelatedBonuses(); iRelatedBonus++)
	{
		BonusTypes eLoopBonus = (BonusTypes)kBuilding.getRelatedBonuses(iRelatedBonus);

		if ((hasBonus(eLoopBonus) || kBuilding.getFreeBonus() == eLoopBonus) && kBuilding.getNoBonus() != eLoopBonus && !kOwner.isReligionNoBonusHealthiness(eLoopBonus))
		{
			addGoodOrBad(kBuilding.getBonusHealthChanges(eLoopBonus), iGood, iBad);
		}
	}

	iGood += iLostBonusGood;
	iBad += iLostBonusBad;
	// MOD - END - Religion Affected Bonuses
	// MOD - END - Relation Caching

	// Power
	int iPowerCount = getPowerCount() + iPowerCountChange;
	int iDirtyPowerCount = getDirtyPowerCount() + iDirtyPowerCountChange;
	int iCleanPowerCount = getCleanPowerCount() + iCleanPowerCountChange;

	bool bIsAreaCleanPower = (area() != NULL) && (area()->getCleanPowerCount(getTeam()) + iAreaCleanPowerChange > 0);
	bool bIsPower = (iPowerCount > 0) || (iCleanPowerCount > 0) || bIsAreaCleanPower;
	bool bIsDirtyPower = bIsPower && (iPowerCount > 0) && (iDirtyPowerCount == iPowerCount) && !bIsAreaCleanPower;

	// POWER_HEALTH_CHANGE tracks regular (non-clean) power only
	bool bOldHasRegularPower = (getPowerCount() > 0);
	bool bNewHasRegularPower = (iPowerCount > 0);
	if (!bOldHasRegularPower && bNewHasRegularPower)
	{
		// Adding regular power for the first time
		addGoodOrBad(GC.getCachedINT(GD_POWER_HEALTH_CHANGE), iGood, iBad);
	}
	else if (bOldHasRegularPower && !bNewHasRegularPower)
	{
		// Losing all regular power (may still have clean power)
		subtractGoodOrBad(GC.getCachedINT(GD_POWER_HEALTH_CHANGE), iGood, iBad);
	}

	if (isDirtyPower() && !bIsDirtyPower)
	{
		// Replacing dirty power with clean power
		subtractGoodOrBad(GC.getCachedINT(GD_DIRTY_POWER_HEALTH_CHANGE), iGood, iBad);
	}
	else if (bIsDirtyPower && !isDirtyPower())
	{
		// Replacing clean power with dirty power
		addGoodOrBad(GC.getCachedINT(GD_DIRTY_POWER_HEALTH_CHANGE), iGood, iBad);
	}

	/*
	** K-Mod, 27/dec/10, karadoc
	** replaced NoUnhealthyPopulation with UnhealthyPopulationModifier
	*/
	/* original bts code
	// No Unhealthiness from Population
	if (kBuilding.isNoUnhealthyPopulation())
	{
		iBad -= getPopulation();
	} */

	// Modified unhealthiness from population
	
	if (!(plot()->isFreshWater()) && (kBuilding.isFreshWaterSource()))
	{
		// Providing a new fresh water source to a city that had no fresh water earlier
		addGoodOrBad(GC.getCachedINT(GD_FRESH_WATER_HEALTH_CHANGE), iGood, iBad);
	}
	
	int iEffectiveModifier = 0;
	if (getUnhealthyPopulationModifier() + iUnhealthyPopulationModifier < -100)
	{
		iEffectiveModifier = std::min(0, -100 - getUnhealthyPopulationModifier());
	}
	else
	{
		iEffectiveModifier = std::max(-100, iUnhealthyPopulationModifier);
	}
	iBad += ROUND_DIVIDE(getPopulation() * iEffectiveModifier, 100);
	/*
	** K-Mod end
	*/

	return iGood - iBad - iStarting;
}
// MOD - END - Religion Affected Bonuses
// MOD - END - Building Replacement

// MOD - START - Epidemics
int CvCity::getAdditionalEpidemicModifierByBuilding(BuildingTypes eBuilding, int& iGood, int& iBad) const
{
	FASSERT_BOUNDS(0, GC.getNumBuildingInfos(), eBuilding, "CvCity::getAdditionalEpidemicModifierByBuilding");

	CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());

	CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);
	BuildingClassTypes eBuildingClass = (BuildingClassTypes)kBuilding.getBuildingClassType();

	int iStarting = iGood - iBad;

	// MOD - START - Relation Caching
	// MOD - START - RI - Exclusive power plants
	// Was: a loop over the static replacement chain. getBuildingsDeactivatedBy adds
	// the power plants this building would supersede, so every projection below
	// accounts for the plant it replaces.
	BuildingTypes aeDeactivated[MAX_DEACTIVATED_BUILDINGS];
	int iNumDeactivated = getBuildingsDeactivatedBy(eBuilding, aeDeactivated, MAX_DEACTIVATED_BUILDINGS);
	for (int iRep = 0; iRep < iNumDeactivated; iRep++)
	{
		BuildingTypes eReplacedBuilding = aeDeactivated[iRep];
		// MOD - END - RI - Exclusive power plants

		int iNumBuildings = getNumActiveBuilding(eReplacedBuilding);
		if (iNumBuildings > 0)
		{
			const CvBuildingInfo& kReplacedBuilding = GC.getBuildingInfo(eReplacedBuilding);
			// Local
			subtractGoodOrBad(kReplacedBuilding.getEpidemicModifier() * iNumBuildings / 10, iGood, iBad);

			// Global
			subtractGoodOrBad(kReplacedBuilding.getGlobalEpidemicModifier() * iNumBuildings / 10, iGood, iBad);
		}
	}
	// MOD - END - Relation Caching

	// Local
	addGoodOrBad(kBuilding.getEpidemicModifier() / 10, iGood, iBad);

	// Global
	addGoodOrBad(kBuilding.getGlobalEpidemicModifier() / 10, iGood, iBad);

	return iGood - iBad - iStarting;
}
// MOD - END - Epidemics

/*
 * Adds iValue to iGood if it is positive or its negative to iBad if it is negative.
 */
void addGoodOrBad(int iValue, int& iGood, int& iBad)
{
	if (iValue > 0)
	{
		iGood += iValue;
	}
	else if (iValue < 0)
	{
		iBad -= iValue;
	}
}

/*
 * Subtracts iValue from iGood if it is positive or its negative from iBad if it is negative.
 */
void subtractGoodOrBad(int iValue, int& iGood, int& iBad)
{
	if (iValue > 0)
	{
		iGood -= iValue;
	}
	else if (iValue < 0)
	{
		iBad += iValue;
	}
}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/


int CvCity::getExtraBuildingGoodHealth() const
{
	return m_iExtraBuildingGoodHealth;
}


int CvCity::getExtraBuildingBadHealth() const
{
	return m_iExtraBuildingBadHealth;
}


void CvCity::updateExtraBuildingHealth()
{
	int iNewExtraBuildingGoodHealth = 0;
	int iNewExtraBuildingBadHealth = 0;
	int iChange;
	int iI;

	for (iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		iChange = getNumActiveBuilding((BuildingTypes)iI) * GET_PLAYER(getOwnerINLINE()).getExtraBuildingHealth((BuildingTypes)iI);

		if (iChange > 0)
		{
			iNewExtraBuildingGoodHealth += iChange;
		}
		else
		{
			iNewExtraBuildingBadHealth += iChange;
		}
	}

	if (getExtraBuildingGoodHealth() != iNewExtraBuildingGoodHealth)
	{
		m_iExtraBuildingGoodHealth = iNewExtraBuildingGoodHealth;
		FAssert(getExtraBuildingGoodHealth() >= 0);

		AI_setAssignWorkDirty(true);
	}

	if (getExtraBuildingBadHealth() != iNewExtraBuildingBadHealth)
	{
		m_iExtraBuildingBadHealth = iNewExtraBuildingBadHealth;
		FAssert(getExtraBuildingBadHealth() <= 0);

		AI_setAssignWorkDirty(true);
	}
}


int CvCity::getFeatureGoodHappiness() const
{
	return m_iFeatureGoodHappiness;
}


int CvCity::getFeatureBadHappiness() const
{
	return m_iFeatureBadHappiness;
}


void CvCity::updateFeatureHappiness()
{
	int iNewFeatureGoodHappiness = 0;
	int iNewFeatureBadHappiness = 0;

	for (int iI = 0; iI < NUM_CITY_PLOTS; iI++)
	{
		CvPlot* pLoopPlot = getCityIndexPlot(iI);

		if (pLoopPlot != NULL)
		{
			FeatureTypes eFeature = pLoopPlot->getFeatureType();

			if (eFeature != NO_FEATURE)
			{
				int iHappy = GET_PLAYER(getOwnerINLINE()).getFeatureHappiness(eFeature);
				if (iHappy > 0)
				{
					iNewFeatureGoodHappiness += iHappy;
				}
				else
				{
					iNewFeatureBadHappiness += iHappy;
				}
			}

			ImprovementTypes eImprovement = pLoopPlot->getImprovementType();

			if (NO_IMPROVEMENT != eImprovement)
			{
				int iHappy = GC.getImprovementInfo(eImprovement).getHappiness();
				if (iHappy > 0)
				{
					iNewFeatureGoodHappiness += iHappy;
				}
				else
				{
					iNewFeatureBadHappiness += iHappy;
				}
			}
		}
	}

	if (getFeatureGoodHappiness() != iNewFeatureGoodHappiness)
	{
		m_iFeatureGoodHappiness = iNewFeatureGoodHappiness;
		FAssert(getFeatureGoodHappiness() >= 0);

		AI_setAssignWorkDirty(true);
	}

	if (getFeatureBadHappiness() != iNewFeatureBadHappiness)
	{
		m_iFeatureBadHappiness = iNewFeatureBadHappiness;
		FAssert(getFeatureBadHappiness() <= 0);

		AI_setAssignWorkDirty(true);
	}
}


int CvCity::getBonusGoodHappiness() const
{
	return m_iBonusGoodHappiness;
}


int CvCity::getBonusBadHappiness() const
{
	return m_iBonusBadHappiness;
}


void CvCity::changeBonusGoodHappiness(int iChange)
{
	if (iChange != 0)
	{
		m_iBonusGoodHappiness = (m_iBonusGoodHappiness + iChange);
		FAssert(getBonusGoodHappiness() >= 0);

		AI_setAssignWorkDirty(true);
	}
}


void CvCity::changeBonusBadHappiness(int iChange)
{
	if (iChange != 0)
	{
		m_iBonusBadHappiness = (m_iBonusBadHappiness + iChange);
		FAssert(getBonusBadHappiness() <= 0);

		AI_setAssignWorkDirty(true);
	}
}


int CvCity::getReligionGoodHappiness() const
{
	return m_iReligionGoodHappiness;
}


int CvCity::getReligionBadHappiness() const
{
	return m_iReligionBadHappiness;
}


int CvCity::getReligionHappiness(ReligionTypes eReligion) const
{
	int iHappiness;

	iHappiness = 0;

	if (isHasReligion(eReligion))
	{
		if (eReligion == GET_PLAYER(getOwnerINLINE()).getStateReligion())
		{
			iHappiness += GET_PLAYER(getOwnerINLINE()).getStateReligionHappiness();
		}
		else
		{
			iHappiness += GET_PLAYER(getOwnerINLINE()).getNonStateReligionHappiness();
		}
	}

	iHappiness -= getReligionZealUnhappiness(eReligion); // MOD - RI - Religion Rework

	return iHappiness;
}


void CvCity::updateReligionHappiness()
{
	int iNewReligionGoodHappiness;
	int iNewReligionBadHappiness;
	int iChange;
	int iI;

	iNewReligionGoodHappiness = 0;
	iNewReligionBadHappiness = 0;

	for (iI = 0; iI < GC.getNumReligionInfos(); iI++)
	{
		iChange = getReligionHappiness((ReligionTypes)iI);

		if (iChange > 0)
		{
			iNewReligionGoodHappiness += iChange;
		}
		else
		{
			iNewReligionBadHappiness += iChange;
		}
	}

	if (getReligionGoodHappiness() != iNewReligionGoodHappiness)
	{
		m_iReligionGoodHappiness = iNewReligionGoodHappiness;
		FAssert(getReligionGoodHappiness() >= 0);

		AI_setAssignWorkDirty(true);
	}

	if (getReligionBadHappiness() != iNewReligionBadHappiness)
	{
		m_iReligionBadHappiness = iNewReligionBadHappiness;
		FAssert(getReligionBadHappiness() <= 0);

		AI_setAssignWorkDirty(true);
	}
}


int CvCity::getExtraHappiness() const
{
	return m_iExtraHappiness;
}


void CvCity::changeExtraHappiness(int iChange)
{
	if (iChange != 0)
	{
		m_iExtraHappiness += iChange;

		AI_setAssignWorkDirty(true);
	}
}

int CvCity::getExtraHealth() const
{
	return m_iExtraHealth;
}


void CvCity::changeExtraHealth(int iChange)
{
	if (iChange != 0)
	{
		m_iExtraHealth += iChange;

		AI_setAssignWorkDirty(true);
	}
}



int CvCity::getHurryAngerTimer() const
{
	return m_iHurryAngerTimer;
}


void CvCity::changeHurryAngerTimer(int iChange)
{
	if (iChange != 0)
	{
		m_iHurryAngerTimer = (m_iHurryAngerTimer + iChange);
		FAssert(getHurryAngerTimer() >= 0);

		AI_setAssignWorkDirty(true);
	}
}


int CvCity::getConscriptAngerTimer() const
{
	return m_iConscriptAngerTimer;
}


void CvCity::changeConscriptAngerTimer(int iChange)
{
	if (iChange != 0)
	{
		m_iConscriptAngerTimer = (m_iConscriptAngerTimer + iChange);
		FAssert(getConscriptAngerTimer() >= 0);

		AI_setAssignWorkDirty(true);
	}
}

// MOD - START - RI - Religion Rework
// Each inquisition attempt here adds one flat length; every started length is one unhappy citizen.
int CvCity::getPersecutionAngerTimer() const
{
	return m_iPersecutionAngerTimer;
}

void CvCity::changePersecutionAngerTimer(int iChange)
{
	if (iChange != 0)
	{
		m_iPersecutionAngerTimer = std::max(0, m_iPersecutionAngerTimer + iChange);
		AI_setAssignWorkDirty(true);
		setInfoDirty(true);
	}
}

// RELIGION_PERSECUTION_ANGER_TURNS at normal speed, stretched like unit training
int CvCity::flatPersecutionAngerLength() const
{
	return std::max(1, GC.getCachedINT(GD_RELIGION_PERSECUTION_ANGER_TURNS) * GC.getGameSpeedInfo(GC.getGameINLINE().getGameSpeedType()).getTrainPercent() / 100);
}

int CvCity::getPersecutionPercentAnger(int iExtra) const
{
	if (getPersecutionAngerTimer() == 0)
	{
		return 0;
	}
	return ((((getPersecutionAngerTimer() - 1) / flatPersecutionAngerLength()) + 1) * GC.getPERCENT_ANGER_DIVISOR()) / std::max(1, getPopulation() + iExtra) + 1;
}
// MOD - END - RI - Religion Rework

int CvCity::getDefyResolutionAngerTimer() const
{
	return m_iDefyResolutionAngerTimer;
}


void CvCity::changeDefyResolutionAngerTimer(int iChange)
{
	if (iChange != 0)
	{
		m_iDefyResolutionAngerTimer += iChange;
		FAssert(getDefyResolutionAngerTimer() >= 0);

		AI_setAssignWorkDirty(true);
	}
}

int CvCity::flatDefyResolutionAngerLength() const
{
	int iAnger;

	iAnger = GC.getCachedINT(GD_DEFY_RESOLUTION_ANGER_DIVISOR);

	iAnger *= GC.getGameSpeedInfo(GC.getGameINLINE().getGameSpeedType()).getHurryConscriptAngerPercent();
	iAnger /= 100;

	return std::max(1, iAnger);
}


int CvCity::getHappinessTimer() const
{
	return m_iHappinessTimer;
}


void CvCity::changeHappinessTimer(int iChange)
{
	if (iChange != 0)
	{
		m_iHappinessTimer += iChange;
		FAssert(getHappinessTimer() >= 0);

		AI_setAssignWorkDirty(true);
	}
}


int CvCity::getNoUnhappinessCount() const
{
	return m_iNoUnhappinessCount;
}


bool CvCity::isNoUnhappiness() const
{
	return (getNoUnhappinessCount() > 0);
}


void CvCity::changeNoUnhappinessCount(int iChange)
{
	if (iChange != 0)
	{
		m_iNoUnhappinessCount = (m_iNoUnhappinessCount + iChange);
		FAssert(getNoUnhappinessCount() >= 0);

		AI_setAssignWorkDirty(true);
	}
}

/*
** K-Mod, 27/dec/10, karadoc
** replaced NoUnhealthyPopulation with UnhealthyPopulationModifier
*/
/* original bts code
int CvCity::getNoUnhealthyPopulationCount()	const																	
{
	return m_iNoUnhealthyPopulationCount;
}


bool CvCity::isNoUnhealthyPopulation() const																		
{
	if (GET_PLAYER(getOwnerINLINE()).isNoUnhealthyPopulation())
	{
		return true;
	}

	return (getNoUnhealthyPopulationCount() > 0);
}


void CvCity::changeNoUnhealthyPopulationCount(int iChange)
{
	if (iChange != 0)
	{
		m_iNoUnhealthyPopulationCount = (m_iNoUnhealthyPopulationCount + iChange);
		FAssert(getNoUnhealthyPopulationCount() >= 0);

		AI_setAssignWorkDirty(true);
	}
} */

int CvCity::getUnhealthyPopulationModifier() const
{
	return m_iUnhealthyPopulationModifier + GET_PLAYER(getOwnerINLINE()).getUnhealthyPopulationModifier();
}


void CvCity::changeUnhealthyPopulationModifier(int iChange)
{
	m_iUnhealthyPopulationModifier += iChange;
}
/*
** K-Mod end
*/

int CvCity::getEpidemicPopulationModifier() const
{
	return m_iEpidemicPopulationModifier;
}


void CvCity::changeEpidemicPopulationModifier(int iChange)
{
	m_iEpidemicPopulationModifier += iChange;
}

int CvCity::getBuildingOnlyHealthyCount() const																	
{
	return m_iBuildingOnlyHealthyCount;
}


bool CvCity::isBuildingOnlyHealthy() const																		
 {
	if (GET_PLAYER(getOwnerINLINE()).isBuildingOnlyHealthy())
	{
		return true;
	}

	return (getBuildingOnlyHealthyCount() > 0);
}


void CvCity::changeBuildingOnlyHealthyCount(int iChange)
{
	if (iChange != 0)
	{
		m_iBuildingOnlyHealthyCount = (m_iBuildingOnlyHealthyCount + iChange);
		FAssert(getBuildingOnlyHealthyCount() >= 0);

		AI_setAssignWorkDirty(true);
	}
}


int CvCity::getFood() const
{
	return m_iFood;
}


void CvCity::setFood(int iNewValue)
{
	if (getFood() != iNewValue)
	{
		m_iFood = iNewValue;

		if (getTeam() == GC.getGameINLINE().getActiveTeam())
		{
			setInfoDirty(true);
		}
	}
}


void CvCity::changeFood(int iChange)
{
	setFood(getFood() + iChange);
}


int CvCity::getFoodKept() const
{
	return m_iFoodKept;
}


void CvCity::setFoodKept(int iNewValue)
{
	m_iFoodKept = iNewValue;
}


void CvCity::changeFoodKept(int iChange)
{
	setFoodKept(getFoodKept() + iChange);
}


int CvCity::getMaxFoodKeptPercent() const
{
	return m_iMaxFoodKeptPercent;
}


void CvCity::changeMaxFoodKeptPercent(int iChange)
{
	m_iMaxFoodKeptPercent = (m_iMaxFoodKeptPercent + iChange);
	FAssert(getMaxFoodKeptPercent() >= 0);
}


int CvCity::getOverflowProduction() const
{
	return m_iOverflowProduction;
}


void CvCity::setOverflowProduction(int iNewValue)														
{
	m_iOverflowProduction = iNewValue;
	FAssert(getOverflowProduction() >= 0);
}


void CvCity::changeOverflowProduction(int iChange, int iProductionModifier)														
{
	int iOverflow = (100 * iChange) / std::max(1, getBaseYieldRateModifier(YIELD_PRODUCTION, iProductionModifier));

	setOverflowProduction(getOverflowProduction() + iOverflow);
}


int CvCity::getFeatureProduction() const
{
	return m_iFeatureProduction;
}


void CvCity::setFeatureProduction(int iNewValue)														
{
	m_iFeatureProduction = iNewValue;
	FAssert(getFeatureProduction() >= 0);
}


void CvCity::changeFeatureProduction(int iChange)													
{
	setFeatureProduction(getFeatureProduction() + iChange);
}


int CvCity::getMilitaryProductionModifier()	const													
{
	return (m_iMilitaryProductionModifier + GET_PLAYER(getOwnerINLINE()).getGlobalMilitaryProduction());
}


void CvCity::changeMilitaryProductionModifier(int iChange)												
{
	m_iMilitaryProductionModifier = (m_iMilitaryProductionModifier + iChange);
}


int CvCity::getSpaceProductionModifier() const															
{
	return m_iSpaceProductionModifier;
}


void CvCity::changeSpaceProductionModifier(int iChange)												
{
	m_iSpaceProductionModifier = (m_iSpaceProductionModifier + iChange);
}


int CvCity::getExtraTradeRoutes() const
{
	return m_iExtraTradeRoutes;
}


void CvCity::changeExtraTradeRoutes(int iChange)
{
	if (iChange != 0)
	{
		m_iExtraTradeRoutes = (m_iExtraTradeRoutes + iChange);
		FAssert(getExtraTradeRoutes() >= 0);

		updateTradeRoutes();
	}
}


int CvCity::getTradeRouteModifier() const
{
	return m_iTradeRouteModifier;
}

void CvCity::changeTradeRouteModifier(int iChange)
{
	if (iChange != 0)
	{
		m_iTradeRouteModifier = (m_iTradeRouteModifier + iChange);

		updateTradeRoutes();
	}
}

int CvCity::getForeignTradeRouteModifier() const
{
	return m_iForeignTradeRouteModifier;
}

void CvCity::changeForeignTradeRouteModifier(int iChange)
{
	if (iChange != 0)
	{
		m_iForeignTradeRouteModifier = (m_iForeignTradeRouteModifier + iChange);

		updateTradeRoutes();
	}
}

/**
*** K-Mod, 26/sep/10, Karadoc
*** Trade culture calculation
**/
int CvCity::getTradeCultureRateTimes100(int iLevel) const
{
	// int iPercent = std::min((int)getCultureLevel(), iLevel) - 1;
	// I've disabled the cap since trade culture isn't added to city culture now, 11/dec/10
	int iPercent = (int)getCultureLevel();

	if (iPercent > 0)
	{
		// 1% of culture rate for each culture level.
		return (m_aiCommerceRate[COMMERCE_CULTURE] * iPercent)/100;
	}
	return 0;
}
/** end */

int CvCity::getBuildingDefense() const
{
	return m_iBuildingDefense;
}


void CvCity::changeBuildingDefense(int iChange)
{
	if (iChange != 0)
	{
		m_iBuildingDefense = (m_iBuildingDefense + iChange);
		FAssert(getBuildingDefense() >= 0);

		setInfoDirty(true);

		plot()->plotAction(PUF_makeInfoBarDirty);
	}
}

int CvCity::getBuildingNaturalDefense() const
{
	return m_iBuildingNaturalDefense;
}


void CvCity::changeBuildingNaturalDefense(int iChange)
{
	if (iChange != 0)
	{
		m_iBuildingNaturalDefense = (m_iBuildingNaturalDefense + iChange);
		FAssert(getBuildingNaturalDefense() >= 0);

		setInfoDirty(true);

		plot()->plotAction(PUF_makeInfoBarDirty);
	}
}

// BUG - Building Additional Defense - start
// MOD - START - Building Replacement
// MOD - START - Obsolete Defense
// Note: Changes made throughout
int CvCity::getAdditionalDefenseByBuilding(BuildingTypes eBuilding) const
{
	FAssertMsg(eBuilding >= 0, "eBuilding expected to be >= 0");
	FAssertMsg(eBuilding < GC.getNumBuildingInfos(), "eBuilding expected to be < GC.getNumBuildingInfos()");

	CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());

	CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);
	BuildingClassTypes eBuildingClass = (BuildingClassTypes)kBuilding.getBuildingClassType();

	int iDefenseModifier = kBuilding.getDefenseModifier() + kBuilding.getObsoleteSafeDefenseModifier();
	int iAllCityDefenseModifier = kBuilding.getAllCityDefenseModifier();

	// MOD - START - RI - Exclusive power plants
	// Was: a loop over the static replacement chain. getBuildingsDeactivatedBy adds
	// the power plants this building would supersede, so every projection below
	// accounts for the plant it replaces.
	BuildingTypes aeDeactivated[MAX_DEACTIVATED_BUILDINGS];
	int iNumDeactivated = getBuildingsDeactivatedBy(eBuilding, aeDeactivated, MAX_DEACTIVATED_BUILDINGS);
	for (int iRep = 0; iRep < iNumDeactivated; iRep++)
	{
		BuildingTypes eReplacedBuilding = aeDeactivated[iRep];
		// MOD - END - RI - Exclusive power plants

		int iNumBuildings = getNumActiveBuilding(eReplacedBuilding);
		if (iNumBuildings > 0)
		{
			const CvBuildingInfo& kReplacedBuilding = GC.getBuildingInfo(eReplacedBuilding);

			// Note: Obsolete-safe defense is intentionally excluded here
			iDefenseModifier -= kReplacedBuilding.getDefenseModifier() * iNumBuildings;
			iAllCityDefenseModifier -= kBuilding.getAllCityDefenseModifier() * iNumBuildings;
		}
	}

	int iDefense = std::max(getBuildingDefense() + iDefenseModifier, getNaturalDefense()) + kOwner.getCityDefenseModifier() + iAllCityDefenseModifier;

	// doesn't take bombardment into account
	return iDefense - getTotalDefense(false);
}
// MOD - END - Obsolete Defense
// MOD - END - Building Replacement
// BUG - Building Additional Defense - end

int CvCity::getBuildingBombardDefense() const
{
	return m_iBuildingBombardDefense;
}


void CvCity::changeBuildingBombardDefense(int iChange)
{
	if (iChange != 0)
	{
		m_iBuildingBombardDefense += iChange;
		FAssert(getBuildingBombardDefense() >= 0);
	}
}


int CvCity::getFreeExperience() const
{
	return m_iFreeExperience;
}


void CvCity::changeFreeExperience(int iChange)
{
	m_iFreeExperience = (m_iFreeExperience + iChange);
	FAssert(getFreeExperience() >= 0);
}
// MOD - START - RI - Slavery in DLL
int CvCity::getSlaveRebellionChance() const
{
	return m_iSlaveRebellionChance;
}

void CvCity::changeSlaveRebellionChance(int iChange)
{
	m_iSlaveRebellionChance += iChange;
}

int CvCity::getSlaveRebellionModifier() const
{
	return m_iSlaveRebellionModifier;
}

void CvCity::changeSlaveRebellionModifier(int iChange)
{
	m_iSlaveRebellionModifier += iChange;
}

int CvCity::getPeasantRebellionChance() const
{
	return m_iPeasantRebellionChance;
}

void CvCity::changePeasantRebellionChance(int iChange)
{
	m_iPeasantRebellionChance += iChange;
}
// MOD - END - RI - Slavery in DLL


int CvCity::getCurrAirlift() const
{
	return m_iCurrAirlift;
}


void CvCity::setCurrAirlift(int iNewValue)
{
	m_iCurrAirlift = iNewValue;
	FAssert(getCurrAirlift() >= 0);
}


void CvCity::changeCurrAirlift(int iChange)
{
	setCurrAirlift(getCurrAirlift() + iChange);
}


int CvCity::getMaxAirlift() const
{
	return m_iMaxAirlift;
}


void CvCity::changeMaxAirlift(int iChange)
{
	m_iMaxAirlift = (m_iMaxAirlift + iChange);
	FAssert(getMaxAirlift() >= 0);
}

int CvCity::getAirModifier() const
{
	return m_iAirModifier;
}

void CvCity::changeAirModifier(int iChange)
{
	m_iAirModifier += iChange;
}

int CvCity::getAirUnitCapacity(TeamTypes eTeam) const
{
	return (getTeam() == eTeam ? m_iAirUnitCapacity : GC.getCachedINT(GD_CITY_AIR_UNIT_CAPACITY));
}

void CvCity::changeAirUnitCapacity(int iChange)
{
	m_iAirUnitCapacity += iChange;
	FAssert(getAirUnitCapacity(getTeam()) >= 0);
}

int CvCity::getNukeModifier() const
{
	return m_iNukeModifier;
}


void CvCity::changeNukeModifier(int iChange)
{
	m_iNukeModifier = (m_iNukeModifier + iChange);
}


int CvCity::getFreeSpecialist() const
{
	return m_iFreeSpecialist;
}


void CvCity::changeFreeSpecialist(int iChange)
{
	if (iChange != 0)
	{
		m_iFreeSpecialist = (m_iFreeSpecialist + iChange);
		FAssert(getFreeSpecialist() >= 0);

		AI_setAssignWorkDirty(true);
	}
}


int CvCity::getPowerCount() const
{
	return m_iPowerCount;
}


bool CvCity::isPower() const
{
	return ((getPowerCount() > 0) || (getCleanPowerCount() > 0) || isAreaCleanPower());
}


bool CvCity::isAreaCleanPower() const
{
	if (area() == NULL)
	{
		return false;
	}

	return area()->isCleanPower(getTeam());
}


int CvCity::getDirtyPowerCount() const
{
	return m_iDirtyPowerCount;
}


int CvCity::getCleanPowerCount() const
{
	return m_iCleanPowerCount;
}


bool CvCity::isDirtyPower() const
{
	return (isPower() && getPowerCount() > 0 && (getDirtyPowerCount() == getPowerCount()) && !isAreaCleanPower());
}


void CvCity::changePowerCount(int iChange, bool bDirty)
{
	bool bOldPower;
	bool bOldDirtyPower;

	if (iChange != 0)
	{
		bOldPower = isPower();
		bOldDirtyPower = isDirtyPower();

		m_iPowerCount = (m_iPowerCount + iChange);
		FAssert(getPowerCount() >= 0);
		if (bDirty)
		{
			m_iDirtyPowerCount += iChange;
			FAssert(getDirtyPowerCount() >= 0);
		}

		if (bOldPower != isPower())
		{
			GET_PLAYER(getOwnerINLINE()).invalidateYieldRankCache();

			// MOD - START - Advanced Building Prerequisites (Power)
			updatePowerBuildings();
			// MOD - END - Advanced Building Prerequisites (Power)

			updateCommerce();

			if (getTeam() == GC.getGameINLINE().getActiveTeam())
			{
				setInfoDirty(true);
			}
		}

		if (bOldDirtyPower != isDirtyPower() || bOldPower != isPower())
		{
			updatePowerHealth();
		}
	}
}


void CvCity::changeCleanPowerCount(int iChange)
{
	bool bOldPower;

	if (iChange != 0)
	{
		bOldPower = isPower();

		m_iCleanPowerCount = (m_iCleanPowerCount + iChange);
		FAssert(getCleanPowerCount() >= 0);

		if (bOldPower != isPower())
		{
			GET_PLAYER(getOwnerINLINE()).invalidateYieldRankCache();

			// MOD - START - Advanced Building Prerequisites (Power)
			updatePowerBuildings();
			// MOD - END - Advanced Building Prerequisites (Power)

			updateCommerce();

			if (getTeam() == GC.getGameINLINE().getActiveTeam())
			{
				setInfoDirty(true);
			}
		}
	}
}


int CvCity::getDefenseDamage() const																
{
	return m_iDefenseDamage;
}


void CvCity::changeDefenseDamage(int iChange)
{
	if (iChange != 0)
	{
		m_iDefenseDamage = range((m_iDefenseDamage + iChange), 0, GC.getMAX_CITY_DEFENSE_DAMAGE());

		if (iChange > 0)
		{
			setBombarded(true);
		}

		setInfoDirty(true);

		plot()->plotAction(PUF_makeInfoBarDirty);
	}
}

void CvCity::changeDefenseModifier(int iChange)
{
	if (iChange != 0)
	{
		int iTotalDefense = getTotalDefense(false);

		if (iTotalDefense > 0)
		{
			changeDefenseDamage(-(GC.getMAX_CITY_DEFENSE_DAMAGE() * iChange) / iTotalDefense);
		}
	}
}


int CvCity::getLastDefenseDamage() const
{
	return m_iLastDefenseDamage;
}


void CvCity::setLastDefenseDamage(int iNewValue)
{
	m_iLastDefenseDamage = iNewValue;
}


bool CvCity::isBombardable(const CvUnit* pUnit) const
{
	if (NULL != pUnit && !pUnit->isEnemy(getTeam()))
	{
		return false;
	}
	
	if (pUnit->isStrategic())
		return (getPopulation() > 5);

	return (getDefenseModifier(false) > 0);
}


int CvCity::getNaturalDefense() const
{
	int iNaturalDefense = 0;
	if (getCultureLevel() != NO_CULTURELEVEL)
	{
		iNaturalDefense += GC.getCultureLevelInfo(getCultureLevel()).getCityDefenseModifier();
	}
	iNaturalDefense += getBuildingNaturalDefense();

	return iNaturalDefense;
}


int CvCity::getTotalDefense(bool bIgnoreBuilding) const
{
	return (std::max(((bIgnoreBuilding) ? 0 : getBuildingDefense()), getNaturalDefense()) + GET_PLAYER(getOwnerINLINE()).getCityDefenseModifier());
}


int CvCity::getDefenseModifier(bool bIgnoreBuilding) const
{
	if (isOccupation())
	{
		return 0;
	}

	return ((getTotalDefense(bIgnoreBuilding) * (GC.getMAX_CITY_DEFENSE_DAMAGE() - getDefenseDamage())) / GC.getMAX_CITY_DEFENSE_DAMAGE());
}


int CvCity::getOccupationTimer() const
{
	return m_iOccupationTimer;
}


bool CvCity::isOccupation() const
{
	return (getOccupationTimer() > 0);
}


void CvCity::setOccupationTimer(int iNewValue)
{
	bool bOldOccupation;

	if (getOccupationTimer() != iNewValue)
	{
		bOldOccupation = isOccupation();

		m_iOccupationTimer = iNewValue;
		FAssert(getOccupationTimer() >= 0);

		if (bOldOccupation != isOccupation())
		{
			updateCorporation();
			updateMaintenance();
			updateTradeRoutes();
			updateCommerce(); // K-Mod

			updateCultureLevel(true);

			AI_setAssignWorkDirty(true);
			// K-Mod
			if (isHuman() && !isDisorder() && AI_isChooseProductionDirty() && !isProduction() && !isProductionAutomated())
				chooseProduction();
			// K-Mod end
		}

		setInfoDirty(true);
	}
}


void CvCity::changeOccupationTimer(int iChange)												
{
	setOccupationTimer(getOccupationTimer() + iChange);
}


int CvCity::getCultureUpdateTimer() const
{
	return m_iCultureUpdateTimer;
}


void CvCity::setCultureUpdateTimer(int iNewValue)
{
	m_iCultureUpdateTimer = iNewValue;
	FAssert(getOccupationTimer() >= 0);
}


void CvCity::changeCultureUpdateTimer(int iChange)												
{
	setCultureUpdateTimer(getCultureUpdateTimer() + iChange);
}


int CvCity::getCitySizeBoost() const
{
	return m_iCitySizeBoost;
}


void CvCity::setCitySizeBoost(int iBoost)
{
	if (getCitySizeBoost() != iBoost)
	{
		m_iCitySizeBoost = iBoost;

		setLayoutDirty(true);
	}
}


bool CvCity::isNeverLost() const
{
	return m_bNeverLost;
}


void CvCity::setNeverLost(bool bNewValue)
{
	m_bNeverLost = bNewValue;
}


bool CvCity::isBombarded() const
{
	return m_bBombarded;
}


void CvCity::setBombarded(bool bNewValue)
{
	m_bBombarded = bNewValue;
}


bool CvCity::isDrafted() const
{
	return m_bDrafted;
}


void CvCity::setDrafted(bool bNewValue)
{
	m_bDrafted = bNewValue;
}


bool CvCity::isAirliftTargeted() const
{
	return m_bAirliftTargeted;
}


void CvCity::setAirliftTargeted(bool bNewValue)
{
	m_bAirliftTargeted = bNewValue;
}


bool CvCity::isPlundered() const
{
	return m_bPlundered;
}


void CvCity::setPlundered(bool bNewValue)
{
	if (bNewValue != isPlundered())
	{
		m_bPlundered = bNewValue;

		updateTradeRoutes();
	}
}


bool CvCity::isWeLoveTheKingDay() const
{
	return m_bWeLoveTheKingDay;
}


void CvCity::setWeLoveTheKingDay(bool bNewValue)
{
	CvWString szBuffer;
	CivicTypes eCivic;
	int iI;

	if (isWeLoveTheKingDay() != bNewValue)
	{
		m_bWeLoveTheKingDay = bNewValue;

		updateMaintenance();
		// <f1rpo> Bugfix: Don't show the message when celebrations end
		if (!isWeLoveTheKingDay())
			return; // </f1rpo>

		eCivic = NO_CIVIC;

		for (iI = 0; iI < GC.getNumCivicInfos(); iI++)
		{
			if (GET_PLAYER(getOwnerINLINE()).isCivic((CivicTypes)iI))
			{
				if (!CvWString(GC.getCivicInfo((CivicTypes)iI).getWeLoveTheKing()).empty())
				{
					eCivic = ((CivicTypes)iI);
					break;
				}
			}
		}

		if (eCivic != NO_CIVIC)
		{
			szBuffer = gDLL->getText("TXT_KEY_CITY_CELEBRATE", getNameKey(), GC.getCivicInfo(eCivic).getWeLoveTheKing());
			gDLL->getInterfaceIFace()->addHumanMessage(getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_WELOVEKING", MESSAGE_TYPE_MINOR_EVENT, ARTFILEMGR.getInterfaceArtInfo("INTERFACE_HAPPY_PERSON")->getPath(), (ColorTypes)GC.getInfoTypeForString("COLOR_WHITE"), getX_INLINE(), getY_INLINE(), true, true);
		}
	}
}


bool CvCity::isCitizensAutomated() const																
{
	return m_bCitizensAutomated;
}


void CvCity::setCitizensAutomated(bool bNewValue)
{
	int iI;

	if (isCitizensAutomated() != bNewValue)
	{
		m_bCitizensAutomated = bNewValue;

		if (isCitizensAutomated())
		{
			AI_assignWorkingPlots();
		}
		else
		{
			for (iI = 0; iI < GC.getNumSpecialistInfos(); iI++)
			{
				setForceSpecialistCount(((SpecialistTypes)iI), 0);
			}
		}

		if ((getOwnerINLINE() == GC.getGameINLINE().getActivePlayer()) && isCitySelected())
		{
			gDLL->getInterfaceIFace()->setDirty(SelectionButtons_DIRTY_BIT, true);
		}
	}
}


bool CvCity::isProductionAutomated() const
{
	return m_bProductionAutomated;
}


void CvCity::setProductionAutomated(bool bNewValue, bool bClear)
{
	if (isProductionAutomated() != bNewValue)
	{
		m_bProductionAutomated = bNewValue;

		if ((getOwnerINLINE() == GC.getGameINLINE().getActivePlayer()) && isCitySelected())
		{
			gDLL->getInterfaceIFace()->setDirty(SelectionButtons_DIRTY_BIT, true);

			// if automated and not network game and all 3 modifiers down, clear the queue and choose again
			if (bNewValue && bClear && !GC.getGameINLINE().isNetworkMultiPlayer())
			{
				clearOrderQueue();
			}
		}

		if (!isProduction())
		{
			AI_chooseProduction();
		}
	}
}


bool CvCity::isWallOverride() const
{
	return m_bWallOverride;
}


void CvCity::setWallOverride(bool bOverride)
{
	if (isWallOverride() != bOverride)
	{
		m_bWallOverride = bOverride;

		setLayoutDirty(true);
	}
}


bool CvCity::isInfoDirty() const
{
	return m_bInfoDirty;
}


void CvCity::setInfoDirty(bool bNewValue)
{
	m_bInfoDirty = bNewValue;
}


bool CvCity::isLayoutDirty() const
{
	return m_bLayoutDirty;
}


void CvCity::setLayoutDirty(bool bNewValue)
{
	m_bLayoutDirty = bNewValue;
}


PlayerTypes CvCity::getOwner() const
{
	return getOwnerINLINE();
}


PlayerTypes CvCity::getPreviousOwner() const
{
	return m_ePreviousOwner;
}


void CvCity::setPreviousOwner(PlayerTypes eNewValue)
{
	m_ePreviousOwner = eNewValue;
}


PlayerTypes CvCity::getOriginalOwner() const
{
	return m_eOriginalOwner;
}


void CvCity::setOriginalOwner(PlayerTypes eNewValue)
{
	m_eOriginalOwner = eNewValue;
}


// MOD - START - RI - Barbarian City Renaming
// A randomly spawned barbarian city just taken from the barbarians: its new owner either renames it
// from its own city list or keeps the traditional name (TASK_NAME_ACQUIRED_CITY)
bool CvCity::isRenameableBarbarianCity() const
{
	if (GC.getGameINLINE().isOption(GAMEOPTION_NO_CITY_NAMING) || GC.getCachedINT(GD_RENAME_BARBARIAN_CITIES) != 1)
	{
		return false;
	}
	if (isBarbarian() || getOriginalOwner() == NO_PLAYER || getPreviousOwner() == NO_PLAYER)
	{
		return false;
	}
	return GET_PLAYER(getOriginalOwner()).isBarbarian() && GET_PLAYER(getPreviousOwner()).isBarbarian() && getGameTurnFounded() > 0;
}

// Must run synced on every machine: the name choice updates Dynamic City Naming's used-name list
void CvCity::nameAcquiredBarbarianCity(bool bOwnName)
{
	CyCity* pyCity = new CyCity(this);
	CyArgsList argsList;
	argsList.add(gDLL->getPythonIFace()->makePythonObject(pyCity));	// pass in city class
	argsList.add(bOwnName ? 1 : 0);
	gDLL->getPythonIFace()->callFunction(PYGameModule, "nameAcquiredBarbarianCity", argsList.makeFunctionArgs());
	delete pyCity;	// python fxn must not hold on to this pointer
}

// City Name Preservation: former civ owners forget their name for this plot; the barbarians keep theirs
void CvCity::eraseFormerOwnerNames()
{
	for (int iI = 0; iI < MAX_CIV_PLAYERS; iI++)
	{
		if (iI != getOwnerINLINE())
		{
			GET_PLAYER((PlayerTypes)iI).erasePlotCityName(plot());
		}
	}
}
// MOD - END - RI - Barbarian City Renaming


TeamTypes CvCity::getTeam() const
{
	return GET_PLAYER(getOwnerINLINE()).getTeam();
}


CultureLevelTypes CvCity::getCultureLevel() const
{
	return m_eCultureLevel;
}


int CvCity::getCultureThreshold() const
{
	return getCultureThreshold(getCultureLevel());
}

int CvCity::getCultureThreshold(CultureLevelTypes eLevel)
{
	if (eLevel == NO_CULTURELEVEL)
	{
		return 1;
	}

	return std::max(1, GC.getGameINLINE().getCultureThreshold((CultureLevelTypes)(std::min((eLevel + 1), (GC.getNumCultureLevelInfos() - 1)))));
}


void CvCity::setCultureLevel(CultureLevelTypes eNewValue, bool bUpdatePlotGroups, bool bConquest)
{
	CvPlot* pLoopPlot;
	CvWString szBuffer;
	CultureLevelTypes eOldValue;
	int iCultureRange;
	int iDX, iDY;
	int iI;

	eOldValue = getCultureLevel();

	if (eOldValue != eNewValue)
	{
		m_eCultureLevel = eNewValue;

		if (eOldValue != NO_CULTURELEVEL)
		{
			for (iDX = -eOldValue; iDX <= eOldValue; iDX++)
			{
				for (iDY = -eOldValue; iDY <= eOldValue; iDY++)
				{
					iCultureRange = cultureDistance(iDX, iDY);

					if (iCultureRange > getCultureLevel())
					{
						if (iCultureRange <= eOldValue)
						{
							FAssert(iCultureRange <= GC.getNumCultureLevelInfos());

							pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

							if (pLoopPlot != NULL)
							{
								pLoopPlot->changeCultureRangeCities(getOwnerINLINE(), iCultureRange, -1, bUpdatePlotGroups, bConquest);
							}
						}
					}
				}
			}
		}

		if (getCultureLevel() != NO_CULTURELEVEL)
		{
			for (iDX = -getCultureLevel(); iDX <= getCultureLevel(); iDX++)
			{
				for (iDY = -getCultureLevel(); iDY <= getCultureLevel(); iDY++)
				{
					iCultureRange = cultureDistance(iDX, iDY);

					if (iCultureRange > eOldValue)
					{
						if (iCultureRange <= getCultureLevel())
						{
							FAssert(iCultureRange <= GC.getNumCultureLevelInfos());

							pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

							if (pLoopPlot != NULL)
							{
								pLoopPlot->changeCultureRangeCities(getOwnerINLINE(), iCultureRange, 1, bUpdatePlotGroups, bConquest);
							}
						}
					}
				}
			}
		}

		if (GC.getGameINLINE().isFinalInitialized())
		{
			if ((getCultureLevel() > eOldValue) && (getCultureLevel() > 1))
			{
				szBuffer = gDLL->getText("TXT_KEY_MISC_BORDERS_EXPANDED", getNameKey());
				gDLL->getInterfaceIFace()->addHumanMessage(getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_CULTUREEXPANDS", MESSAGE_TYPE_MINOR_EVENT, GC.getCommerceInfo(COMMERCE_CULTURE).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_WHITE"), getX_INLINE(), getY_INLINE(), true, true);

				if (getCultureLevel() == (GC.getNumCultureLevelInfos() - 1))
				{
					for (iI = 0; iI < MAX_PLAYERS; iI++)
					{
						if (GET_PLAYER((PlayerTypes)iI).isAlive())
						{
							if (isRevealed(GET_PLAYER((PlayerTypes)iI).getTeam(), false))
							{
								szBuffer = gDLL->getText("TXT_KEY_MISC_CULTURE_LEVEL", getNameKey(), GC.getCultureLevelInfo(getCultureLevel()).getTextKeyWide());
								gDLL->getInterfaceIFace()->addHumanMessage(((PlayerTypes)iI), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_CULTURELEVEL", MESSAGE_TYPE_MAJOR_EVENT, GC.getCommerceInfo(COMMERCE_CULTURE).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_HIGHLIGHT_TEXT"), getX_INLINE(), getY_INLINE(), true, true);
							}
							else
							{
								szBuffer = gDLL->getText("TXT_KEY_MISC_CULTURE_LEVEL_UNKNOWN", GC.getCultureLevelInfo(getCultureLevel()).getTextKeyWide());
								gDLL->getInterfaceIFace()->addHumanMessage(((PlayerTypes)iI), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_CULTURELEVEL", MESSAGE_TYPE_MAJOR_EVENT, GC.getCommerceInfo(COMMERCE_CULTURE).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_HIGHLIGHT_TEXT"));
							}
						}
					}
				}

				// ONEVENT - Culture growth
				CvEventReporter::getInstance().cultureExpansion(this, getOwnerINLINE());
				
				//Stop Build Culture
				/* original BTS code
				if (isProductionProcess())
				{
					if (GC.getProcessInfo(getProductionProcess()).getProductionToCommerceModifier(COMMERCE_CULTURE) > 0)
					{
						popOrder(0, false, true);						
					}
				} */ // K-Mod does this in a different way, to avoid an overflow bug. (And a different way to the Unofficial Patch, to avoid OOS)
			}
		}
	}
}


void CvCity::updateCultureLevel(bool bUpdatePlotGroups)
{
	if (getCultureUpdateTimer() > 0)
	{
		return;
	}

	CultureLevelTypes eCultureLevel = ((CultureLevelTypes)0);

	if (!isOccupation())
	{
		for (int iI = (GC.getNumCultureLevelInfos() - 1); iI > 0; iI--)
		{
			if (getCultureTimes100(getOwnerINLINE()) >= 100 * GC.getGameINLINE().getCultureThreshold((CultureLevelTypes)iI))
			{
				eCultureLevel = ((CultureLevelTypes)iI);
				break;
			}
		}
	}

	setCultureLevel(eCultureLevel, bUpdatePlotGroups);
}


int CvCity::getSeaPlotYield(YieldTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_YIELD_TYPES");
	return m_aiSeaPlotYield[eIndex];
}


void CvCity::changeSeaPlotYield(YieldTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_YIELD_TYPES");

	if (iChange != 0)
	{
		m_aiSeaPlotYield[eIndex] = (m_aiSeaPlotYield[eIndex] + iChange);
		FAssert(getSeaPlotYield(eIndex) >= 0);

		updateYield();
	}
}


int CvCity::getRiverPlotYield(YieldTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_YIELD_TYPES");
	return m_aiRiverPlotYield[eIndex];
}


void CvCity::changeRiverPlotYield(YieldTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_YIELD_TYPES");

	if (iChange != 0)
	{
		m_aiRiverPlotYield[eIndex] += iChange;
		FAssert(getRiverPlotYield(eIndex) >= 0);

		updateYield();
	}
}

// BUG - Building Additional Yield - start
/*
 * Returns the total additional yield that adding one of the given buildings will provide.
 *
 * Doesn't check if the building can be constructed in this city.
 */
int CvCity::getAdditionalYieldByBuilding(YieldTypes eIndex, BuildingTypes eBuilding) const
{
	int iRate = getBaseYieldRate(eIndex);
	int iModifier = getBaseYieldRateModifier(eIndex);
	int iExtra = ((iRate + getAdditionalBaseYieldRateByBuilding(eIndex, eBuilding)) * (iModifier + getAdditionalYieldRateModifierByBuilding(eIndex, eBuilding)) / 100) - (iRate * iModifier / 100);

	return iExtra;
}

/*
 * Returns the additional yield rate that adding one of the given buildings will provide.
 *
 * Doesn't check if the building can be constructed in this city.
 */
// MOD - START - Building Replacement
// Note: Changes made throughout
int CvCity::getAdditionalBaseYieldRateByBuilding(YieldTypes eIndex, BuildingTypes eBuilding) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_YIELD_TYPES");
	FAssertMsg(eBuilding >= 0, "eBuilding expected to be >= 0");
	FAssertMsg(eBuilding < GC.getNumBuildingInfos(), "eBuilding expected to be < GC.getNumBuildingInfos()");

	if (isObsoleteBuilding(eBuilding))
	{
		return 0;
	}

	CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());

	CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);
	BuildingClassTypes eBuildingClass = (BuildingClassTypes)kBuilding.getBuildingClassType();

	int iExtraRate = 0;

	int iBuildingTradeRouteModifier = kBuilding.getTradeRouteModifier();
	int iBuildingForeignTradeRouteModifier = kBuilding.getForeignTradeRouteModifier();

	// MOD - START - RI - Exclusive power plants
	// Was: a loop over the static replacement chain. getBuildingsDeactivatedBy adds
	// the power plants this building would supersede, so every projection below
	// accounts for the plant it replaces.
	BuildingTypes aeDeactivated[MAX_DEACTIVATED_BUILDINGS];
	int iNumDeactivated = getBuildingsDeactivatedBy(eBuilding, aeDeactivated, MAX_DEACTIVATED_BUILDINGS);
	for (int iRep = 0; iRep < iNumDeactivated; iRep++)
	{
		BuildingTypes eReplacedBuilding = aeDeactivated[iRep];
		// MOD - END - RI - Exclusive power plants

		int iNumBuildings = getNumActiveBuilding(eReplacedBuilding);
		if (iNumBuildings > 0)
		{
			const CvBuildingInfo& kReplacedBuilding = GC.getBuildingInfo(eReplacedBuilding);
			BuildingClassTypes eReplacedBuildingClass = (BuildingClassTypes)kReplacedBuilding.getBuildingClassType();

			// Sea Plots
			if (kReplacedBuilding.getSeaPlotYieldChange(eIndex) != 0)
			{
				int iChange = kReplacedBuilding.getSeaPlotYieldChange(eIndex) * iNumBuildings;
				for (int iI = 0; iI < NUM_CITY_PLOTS; ++iI)
				{
					if (isWorkingPlot(iI) && getCityIndexPlot(iI)->isWater())
					{
						iExtraRate -= iChange;
					}
				}
			}

			// River Plots
			if (kReplacedBuilding.getRiverPlotYieldChange(eIndex) != 0)
			{
				int iChange = kReplacedBuilding.getRiverPlotYieldChange(eIndex) * iNumBuildings;
				for (int iI = 0; iI < NUM_CITY_PLOTS; ++iI)
				{
					if (isWorkingPlot(iI) && getCityIndexPlot(iI)->isRiver())
					{
						iExtraRate -= iChange;
					}
				}
			}

			// MOD - START - Advanced Yield and Commerce Effects
			// Improvements
			for (int iMem = 0; iMem < kReplacedBuilding.getNumGlobalImprovementYieldChanges(); iMem++)
			{
				if (kReplacedBuilding.getGlobalImprovementYieldChangeYield(iMem) == eIndex)
				{
					ImprovementTypes eLoopImprovement = (ImprovementTypes)kReplacedBuilding.getGlobalImprovementYieldChangeImprovement(iMem);
					int iChange = kReplacedBuilding.getGlobalImprovementYieldChangeValue(iMem);
					for (int iI = 0; iI < NUM_CITY_PLOTS; ++iI)
					{
						if (isWorkingPlot(iI) && getCityIndexPlot(iI)->getImprovementType() == eLoopImprovement)
						{
							iExtraRate -= iChange;
						}
					}
				}
			}

			for (int iMem = 0; iMem < kReplacedBuilding.getNumImprovementYieldChanges(); iMem++)
			{
				if (kReplacedBuilding.getImprovementYieldChangeYield(iMem) == eIndex)
				{
					ImprovementTypes eLoopImprovement = (ImprovementTypes)kReplacedBuilding.getImprovementYieldChangeImprovement(iMem);
					int iChange = kReplacedBuilding.getImprovementYieldChangeValue(iMem);
					for (int iI = 0; iI < NUM_CITY_PLOTS; ++iI)
					{
						if (isWorkingPlot(iI) && getCityIndexPlot(iI)->getImprovementType() == eLoopImprovement)
						{
							iExtraRate -= iChange;
						}
					}
				}
			}

			// Specialists
			for (int iMem = 0; iMem < kReplacedBuilding.getNumGlobalSpecialistYieldChanges(); iMem++)
			{
				if (kReplacedBuilding.getGlobalSpecialistYieldChangeYield(iMem) == eIndex)
				{
					SpecialistTypes eLoopSpecialist = (SpecialistTypes)kReplacedBuilding.getGlobalSpecialistYieldChangeSpecialist(iMem);
					int iNumSpecialists = getSpecialistCount(eLoopSpecialist) + getFreeSpecialistCount(eLoopSpecialist);
					iExtraRate -= kReplacedBuilding.getGlobalSpecialistYieldChangeValue(iMem) * iNumSpecialists;
				}
			}

			for (int iMem = 0; iMem < kReplacedBuilding.getNumSpecialistYieldChanges(); iMem++)
			{
				if (kReplacedBuilding.getSpecialistYieldChangeYield(iMem) == eIndex)
				{
					SpecialistTypes eLoopSpecialist = (SpecialistTypes)kReplacedBuilding.getSpecialistYieldChangeSpecialist(iMem);
					int iNumSpecialists = getSpecialistCount(eLoopSpecialist) + getFreeSpecialistCount(eLoopSpecialist);
					iExtraRate -= kReplacedBuilding.getSpecialistYieldChangeValue(iMem) * iNumSpecialists;
				}
			}

			// Buildings
			for (int iMem = 0; iMem < kReplacedBuilding.getNumGlobalBuildingYieldChanges(); iMem++)
			{
				if (kReplacedBuilding.getGlobalBuildingYieldChangeYield(iMem) == eIndex)
				{
					BuildingClassTypes eLoopBuildingClass = (BuildingClassTypes)kReplacedBuilding.getGlobalBuildingYieldChangeBuildingClass(iMem);
					BuildingTypes eLoopBuilding = (BuildingTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(eLoopBuildingClass));
					if (eLoopBuilding != NO_BUILDING)
					{
						iExtraRate -= kReplacedBuilding.getGlobalBuildingYieldChangeValue(iMem) * getNumActiveBuilding(eLoopBuilding);
					}
				}
			}

			for (int iMem = 0; iMem < kReplacedBuilding.getNumBuildingYieldChanges(); iMem++)
			{
				if (kReplacedBuilding.getBuildingYieldChangeYield(iMem) == eIndex)
				{
					BuildingClassTypes eLoopBuildingClass = (BuildingClassTypes)kReplacedBuilding.getBuildingYieldChangeBuildingClass(iMem);
					BuildingTypes eLoopBuilding = (BuildingTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(eLoopBuildingClass));
					if (eLoopBuilding != NO_BUILDING)
					{
						iExtraRate -= kReplacedBuilding.getBuildingYieldChangeValue(iMem) * getNumActiveBuilding(eLoopBuilding);
					}
				}
			}
			// MOD - END - Advanced Yield and Commerce Effects

			// Basic
			iExtraRate -= kReplacedBuilding.getYieldChange(eIndex) * iNumBuildings;

			// Local extra
			iExtraRate -= getBuildingYieldChange(eReplacedBuildingClass, eIndex) * iNumBuildings;

			// MOD - START - Advanced Yield and Commerce Effects
			// Player extra
			iExtraRate -= kOwner.getBuildingYieldChange(eReplacedBuildingClass, eIndex) * iNumBuildings;
			// MOD - END - Advanced Yield and Commerce Effects

			// Trade
			iBuildingTradeRouteModifier -= kReplacedBuilding.getTradeRouteModifier() * iNumBuildings;
			iBuildingForeignTradeRouteModifier -= kReplacedBuilding.getForeignTradeRouteModifier() * iNumBuildings;

			// Specialists
			for (int iI = 0; iI < GC.getNumSpecialistInfos(); ++iI)
			{
				if (kReplacedBuilding.getFreeSpecialistCount((SpecialistTypes)iI) != 0)
				{
					// Note: This will be inaccurate if the specialist yield rate is affected by any of the buildings that are being obsoleted
					// TODO: Improve this
					iExtraRate -= getAdditionalBaseYieldRateBySpecialist(eIndex, (SpecialistTypes)iI, kReplacedBuilding.getFreeSpecialistCount((SpecialistTypes)iI) * iNumBuildings);
				}
			}
		}
	}

	// Sea Plots
	if (kBuilding.getSeaPlotYieldChange(eIndex) != 0)
	{
		int iChange = kBuilding.getSeaPlotYieldChange(eIndex);
		for (int iI = 0; iI < NUM_CITY_PLOTS; ++iI)
		{
			if (isWorkingPlot(iI) && getCityIndexPlot(iI)->isWater())
			{
				iExtraRate += iChange;
			}
		}
	}

	// River Plots
	if (kBuilding.getRiverPlotYieldChange(eIndex) != 0)
	{
		int iChange = kBuilding.getRiverPlotYieldChange(eIndex);
		for (int iI = 0; iI < NUM_CITY_PLOTS; ++iI)
		{
			if (isWorkingPlot(iI) && getCityIndexPlot(iI)->isRiver())
			{
				iExtraRate += iChange;
			}
		}
	}

	// MOD - START - Advanced Yield and Commerce Effects
	// Improvements
	for (int iMem = 0; iMem < kBuilding.getNumGlobalImprovementYieldChanges(); iMem++)
	{
		if (kBuilding.getGlobalImprovementYieldChangeYield(iMem) == eIndex)
		{
			ImprovementTypes eLoopImprovement = (ImprovementTypes)kBuilding.getGlobalImprovementYieldChangeImprovement(iMem);
			int iChange = kBuilding.getGlobalImprovementYieldChangeValue(iMem);
			for (int iI = 0; iI < NUM_CITY_PLOTS; ++iI)
			{
				if (isWorkingPlot(iI) && getCityIndexPlot(iI)->getImprovementType() == eLoopImprovement)
				{
					iExtraRate += iChange;
				}
			}
		}
	}

	for (int iMem = 0; iMem < kBuilding.getNumImprovementYieldChanges(); iMem++)
	{
		if (kBuilding.getImprovementYieldChangeYield(iMem) == eIndex)
		{
			ImprovementTypes eLoopImprovement = (ImprovementTypes)kBuilding.getImprovementYieldChangeImprovement(iMem);
			int iChange = kBuilding.getImprovementYieldChangeValue(iMem);
			for (int iI = 0; iI < NUM_CITY_PLOTS; ++iI)
			{
				if (isWorkingPlot(iI) && getCityIndexPlot(iI)->getImprovementType() == eLoopImprovement)
				{
					iExtraRate += iChange;
				}
			}
		}
	}

	// Specialists
	for (int iMem = 0; iMem < kBuilding.getNumGlobalSpecialistYieldChanges(); iMem++)
	{
		if (kBuilding.getGlobalSpecialistYieldChangeYield(iMem) == eIndex)
		{
			SpecialistTypes eLoopSpecialist = (SpecialistTypes)kBuilding.getGlobalSpecialistYieldChangeSpecialist(iMem);
			int iNumSpecialists = getSpecialistCount(eLoopSpecialist) + getFreeSpecialistCount(eLoopSpecialist);
			iExtraRate += kBuilding.getGlobalSpecialistYieldChangeValue(iMem) * iNumSpecialists;
		}
	}

	for (int iMem = 0; iMem < kBuilding.getNumSpecialistYieldChanges(); iMem++)
	{
		if (kBuilding.getSpecialistYieldChangeYield(iMem) == eIndex)
		{
			SpecialistTypes eLoopSpecialist = (SpecialistTypes)kBuilding.getSpecialistYieldChangeSpecialist(iMem);
			int iNumSpecialists = getSpecialistCount(eLoopSpecialist) + getFreeSpecialistCount(eLoopSpecialist);
			iExtraRate += kBuilding.getSpecialistYieldChangeValue(iMem) * iNumSpecialists;
		}
	}

	// Buildings
	for (int iMem = 0; iMem < kBuilding.getNumGlobalBuildingYieldChanges(); iMem++)
	{
		if (kBuilding.getGlobalBuildingYieldChangeYield(iMem) == eIndex)
		{
			BuildingClassTypes eLoopBuildingClass = (BuildingClassTypes)kBuilding.getGlobalBuildingYieldChangeBuildingClass(iMem);
			BuildingTypes eLoopBuilding = (BuildingTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(eLoopBuildingClass));
			if (eLoopBuilding != NO_BUILDING)
			{
				iExtraRate += kBuilding.getGlobalBuildingYieldChangeValue(iMem) * getNumActiveBuilding(eLoopBuilding);
			}
		}
	}

	for (int iMem = 0; iMem < kBuilding.getNumBuildingYieldChanges(); iMem++)
	{
		if (kBuilding.getBuildingYieldChangeYield(iMem) == eIndex)
		{
			BuildingClassTypes eLoopBuildingClass = (BuildingClassTypes)kBuilding.getBuildingYieldChangeBuildingClass(iMem);
			BuildingTypes eLoopBuilding = (BuildingTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(eLoopBuildingClass));
			if (eLoopBuilding != NO_BUILDING)
			{
				iExtraRate += kBuilding.getBuildingYieldChangeValue(iMem) * getNumActiveBuilding(eLoopBuilding);
			}
		}
	}
	// MOD - END - Advanced Yield and Commerce Effects

	// Basic
	iExtraRate += kBuilding.getYieldChange(eIndex);

	// Local Extra
	iExtraRate += getBuildingYieldChange(eBuildingClass, eIndex);

	// MOD - START - Advanced Yield and Commerce Effects
	// Player Extra
	iExtraRate += kOwner.getBuildingYieldChange(eBuildingClass, eIndex);
	// MOD - END - Advanced Yield and Commerce Effects

	// Trade
	int iPlayerTradeYieldModifier = kOwner.getTradeYieldModifier(eIndex);
	if (iPlayerTradeYieldModifier > 0 && (iBuildingTradeRouteModifier != 0 || iBuildingForeignTradeRouteModifier != 0))
	{
		int iTotalTradeYield = 0;
		int iNewTotalTradeYield = 0;
// BUG - Fractional Trade Routes - start
		int iTradeProfitDivisor = 100;
// BUG - Fractional Trade Routes - end

		for (int iI = 0; iI < getTradeRoutes(); ++iI)
		{
			CvCity* pCity = getTradeCity(iI);
			if (pCity)
			{
				int iTradeProfit = getBaseTradeProfit(pCity);
				int iTradeModifier = totalTradeModifier(pCity);
				int iTradeYield = iTradeProfit * iTradeModifier / iTradeProfitDivisor * iPlayerTradeYieldModifier / 100;
				iTotalTradeYield += iTradeYield;

				iTradeModifier += iBuildingTradeRouteModifier;
				if (pCity->getOwnerINLINE() != getOwnerINLINE())
				{
					iTradeModifier += iBuildingForeignTradeRouteModifier;
				}
				int iNewTradeYield = iTradeProfit * iTradeModifier / iTradeProfitDivisor * iPlayerTradeYieldModifier / 100;
				iNewTotalTradeYield += iNewTradeYield;
			}
		}

// BUG - Fractional Trade Routes - start
		iTotalTradeYield /= 100;
		iNewTotalTradeYield /= 100;
// BUG - Fractional Trade Routes - end
		iExtraRate += iNewTotalTradeYield - iTotalTradeYield;
	}

	// Specialists
	for (int iI = 0; iI < GC.getNumSpecialistInfos(); ++iI)
	{
		if (kBuilding.getFreeSpecialistCount((SpecialistTypes)iI) != 0)
		{
			// Note: This will be inaccurate if the specialist yield rate is affected by the new building or by any of the buildings that are being obsoleted
			// TODO: Improve this
			iExtraRate += getAdditionalBaseYieldRateBySpecialist(eIndex, (SpecialistTypes)iI, kBuilding.getFreeSpecialistCount((SpecialistTypes)iI));
		}
	}

	return iExtraRate;
}
// MOD - END - Building Replacement

/*
 * Returns the additional yield rate modifier that adding one of the given buildings will provide.
 *
 * Doesn't check if the building can be constructed in this city.
 */
// MOD - START - Building Replacement
// Note: Changes made throughout
int CvCity::getAdditionalYieldRateModifierByBuilding(YieldTypes eIndex, BuildingTypes eBuilding) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_YIELD_TYPES");
	FAssertMsg(eBuilding >= 0, "eBuilding expected to be >= 0");
	FAssertMsg(eBuilding < GC.getNumBuildingInfos(), "eBuilding expected to be < GC.getNumBuildingInfos()");

	if (isObsoleteBuilding(eBuilding))
	{
		return 0;
	}

	CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());

	CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);
	BuildingClassTypes eBuildingClass = (BuildingClassTypes)kBuilding.getBuildingClassType();

	int iExtraModifier = 0;

	// Power
	bool bBuildingSuppliesPower = (kBuilding.isPower() || (kBuilding.getPowerBonus() != NO_BONUS && hasBonus((BonusTypes)kBuilding.getPowerBonus()))) && !kBuilding.isCleanPower();
	int iPowerCountChange = bBuildingSuppliesPower ? 1 : 0;
	int iAreaCleanPowerChange = kBuilding.isAreaCleanPower() ? 1 : 0;
	int iCleanPowerCountChange = (kBuilding.isCleanPower() && (kBuilding.getPowerBonus() == NO_BONUS || hasBonus((BonusTypes)kBuilding.getPowerBonus()))) ? 1 : 0;
	int iLostPowerYieldModifier = 0;

	// MOD - START - RI - Exclusive power plants
	// Was: a loop over the static replacement chain. getBuildingsDeactivatedBy adds
	// the power plants this building would supersede, so every projection below
	// accounts for the plant it replaces.
	BuildingTypes aeDeactivated[MAX_DEACTIVATED_BUILDINGS];
	int iNumDeactivated = getBuildingsDeactivatedBy(eBuilding, aeDeactivated, MAX_DEACTIVATED_BUILDINGS);
	for (int iRep = 0; iRep < iNumDeactivated; iRep++)
	{
		BuildingTypes eReplacedBuilding = aeDeactivated[iRep];
		// MOD - END - RI - Exclusive power plants

		int iNumBuildings = getNumActiveBuilding(eReplacedBuilding);
		if (iNumBuildings > 0)
		{
			const CvBuildingInfo& kReplacedBuilding = GC.getBuildingInfo(eReplacedBuilding);

			// Basic
			iExtraModifier -= kReplacedBuilding.getYieldModifier(eIndex) * iNumBuildings;

			// Power
			bBuildingSuppliesPower = (kReplacedBuilding.isPower() || (kReplacedBuilding.getPowerBonus() != NO_BONUS && hasBonus((BonusTypes)kReplacedBuilding.getPowerBonus()))) && !kReplacedBuilding.isCleanPower();
			iPowerCountChange -= bBuildingSuppliesPower ? iNumBuildings : 0;
			iAreaCleanPowerChange -= kReplacedBuilding.isAreaCleanPower() ? iNumBuildings : 0;
			iCleanPowerCountChange -= (kReplacedBuilding.isCleanPower() && (kReplacedBuilding.getPowerBonus() == NO_BONUS || hasBonus((BonusTypes)kReplacedBuilding.getPowerBonus()))) ? iNumBuildings : 0;
			iLostPowerYieldModifier -= kReplacedBuilding.getPowerYieldModifier(eIndex) * iNumBuildings;

			// Production Modifiers
			if (eIndex == YIELD_PRODUCTION)
			{
				iExtraModifier -= kReplacedBuilding.getMilitaryProductionModifier() * iNumBuildings;
				iExtraModifier -= kReplacedBuilding.getSpaceProductionModifier() * iNumBuildings;
				iExtraModifier -= kReplacedBuilding.getGlobalSpaceProductionModifier() * iNumBuildings;

				int iMaxModifier = 0;
				for (int i = 0; i < NUM_DOMAIN_TYPES; i++)
				{
					iMaxModifier = std::max(iMaxModifier, kReplacedBuilding.getDomainProductionModifier((DomainTypes)i));
				}
				iExtraModifier -= iMaxModifier * iNumBuildings;
			}

			// MOD - START - Advanced Yield and Commerce Effects
			for (int iMem = 0; iMem < kReplacedBuilding.getNumBonusYieldModifiers(); iMem++)
			{
				if (kReplacedBuilding.getBonusYieldModifierYield(iMem) == eIndex)
				{
					if (hasBonus((BonusTypes)kReplacedBuilding.getBonusYieldModifierBonus(iMem)))
					{
						iExtraModifier -= kReplacedBuilding.getBonusYieldModifierValue(iMem) * iNumBuildings;
					}
				}
			}
			// MOD - END - Advanced Yield and Commerce Effects
		}
	}

	// Basic
	iExtraModifier += kBuilding.getYieldModifier(eIndex);

	// Power
	int iPowerCount = getPowerCount() + iPowerCountChange;
	int iCleanPowerCount = getCleanPowerCount() + iCleanPowerCountChange;

	bool bIsAreaCleanPower = (area() != NULL) && (area()->getCleanPowerCount(getTeam()) + iAreaCleanPowerChange > 0);
	bool bIsPower = (iPowerCount > 0) || (iCleanPowerCount > 0) || bIsAreaCleanPower;

	if (bIsPower)
	{
		iExtraModifier += kBuilding.getPowerYieldModifier(eIndex);

		if (isPower())
		{
			iExtraModifier += iLostPowerYieldModifier; // Adding negative value
		}
	}

	if (!isPower() && bIsPower)
	{
		// Adding power
		// TODO: Cache powered buildings?
		for (int i = 0; i < GC.getNumBuildingInfos(); i++)
		{
			iExtraModifier += getNumActiveBuilding((BuildingTypes)i) * GC.getBuildingInfo((BuildingTypes)i).getPowerYieldModifier(eIndex);
		}
	}
	else if (isPower() && !bIsPower)
	{
		// Losing power
		// TODO: Cache powered buildings?
		for (int i = 0; i < GC.getNumBuildingInfos(); i++)
		{
			iExtraModifier -= getNumActiveBuilding((BuildingTypes)i) * GC.getBuildingInfo((BuildingTypes)i).getPowerYieldModifier(eIndex);
		}
	}

	// Production Modifiers
	if (eIndex == YIELD_PRODUCTION)
	{
		iExtraModifier += kBuilding.getMilitaryProductionModifier();
		iExtraModifier += kBuilding.getSpaceProductionModifier();
		iExtraModifier += kBuilding.getGlobalSpaceProductionModifier();

		int iMaxModifier = 0;
		for (int i = 0; i < NUM_DOMAIN_TYPES; i++)
		{
			iMaxModifier = std::max(iMaxModifier, kBuilding.getDomainProductionModifier((DomainTypes)i));
		}
		iExtraModifier += iMaxModifier;
	}

	// MOD - START - Advanced Yield and Commerce Effects
	/*
	for (int iI = 0; iI < GC.getNumBonusInfos(); ++iI)
	{
		if (hasBonus((BonusTypes)iI))
		{
			iExtraModifier += kBuilding.getBonusYieldModifier(iI, eIndex);
		}
	}
	*/
	for (int iMem = 0; iMem < kBuilding.getNumBonusYieldModifiers(); iMem++)
	{
		if (kBuilding.getBonusYieldModifierYield(iMem) == eIndex)
		{
			if (hasBonus((BonusTypes)kBuilding.getBonusYieldModifierBonus(iMem)))
			{
				iExtraModifier += kBuilding.getBonusYieldModifierValue(iMem);
			}
		}
	}
	// MOD - END - Advanced Yield and Commerce Effects

	return iExtraModifier;
}
// MOD - END - Building Replacement
// BUG - Building Additional Yield - end

// BUG - Specialist Additional Yield - start
/*
 * Returns the total additional yield that changing the number of given specialists will provide/remove.
 */
int CvCity::getAdditionalYieldBySpecialist(YieldTypes eIndex, SpecialistTypes eSpecialist, int iChange) const
{
	int iRate = getBaseYieldRate(eIndex);
	int iModifier = getBaseYieldRateModifier(eIndex);
	int iExtra = ((iRate + getAdditionalBaseYieldRateBySpecialist(eIndex, eSpecialist, iChange)) * iModifier / 100) - (iRate * iModifier / 100);

	return iExtra;
}

/*
 * Returns the additional yield rate that changing the number of given specialists will provide/remove.
 */
int CvCity::getAdditionalBaseYieldRateBySpecialist(YieldTypes eIndex, SpecialistTypes eSpecialist, int iChange) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_YIELD_TYPES");
	FAssertMsg(eSpecialist >= 0, "eSpecialist expected to be >= 0");
	FAssertMsg(eSpecialist < GC.getNumSpecialistInfos(), "eSpecialist expected to be < GC.getNumSpecialistInfos()");
	
	// MOD - START - Advanced Yield and Commerce Effects
	//CvSpecialistInfo& kSpecialist = GC.getSpecialistInfo(eSpecialist);
	//return iChange * (kSpecialist.getYieldChange(eIndex) + GET_PLAYER(getOwnerINLINE()).getSpecialistExtraYield(eSpecialist, eIndex));
	return iChange * getYieldPerSpecialist(eSpecialist, eIndex);
	// MOD - END - Advanced Yield and Commerce Effects
}
// BUG - Specialist Additional Yield - end

// MOD - START - Negative Yield Acceptance
int CvCity::getActualBaseYieldRate(YieldTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_YIELD_TYPES");
	return m_aiActualBaseYieldRate[eIndex];
}


void CvCity::setActualBaseYieldRate(YieldTypes eIndex, int iNewValue)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_YIELD_TYPES");

	if (getActualBaseYieldRate(eIndex) != iNewValue)
	{
		// We can't validate assertions for the new value because any value is legal
		m_aiActualBaseYieldRate[eIndex] = iNewValue;

		// Set the base yield rate that everything pays attention to,
		// but prevent negative values
		setBaseYieldRate(eIndex, std::max(0, iNewValue));
	}
}


void CvCity::changeActualBaseYieldRate(YieldTypes eIndex, int iChange)
{
	setActualBaseYieldRate(eIndex, (getActualBaseYieldRate(eIndex) + iChange));
}
// MOD - END - Negative Yield Acceptance


int CvCity::getBaseYieldRate(YieldTypes eIndex)	const													
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_YIELD_TYPES");
	return m_aiBaseYieldRate[eIndex];
}


int CvCity::getBaseYieldRateModifier(YieldTypes eIndex, int iExtra) const
{
	int iModifier;

	iModifier = getYieldRateModifier(eIndex);

	iModifier += getBonusYieldRateModifier(eIndex);

	if (isPower())
	{
		iModifier += getPowerYieldRateModifier(eIndex);
	}

	if (area() != NULL)
	{
		iModifier += area()->getYieldRateModifier(getOwnerINLINE(), eIndex);
	}

	iModifier += GET_PLAYER(getOwnerINLINE()).getYieldRateModifier(eIndex);

	if (isCapital())
	{
		iModifier += GET_PLAYER(getOwnerINLINE()).getCapitalYieldRateModifier(eIndex);
	}

	iModifier += iExtra;

	// note: player->invalidateYieldRankCache() must be called for anything that is checked here
	// so if any extra checked things are added here, the cache needs to be invalidated

	return std::max(0, (iModifier + 100));
}


int CvCity::getYieldRate(YieldTypes eIndex) const
{
	return ((getBaseYieldRate(eIndex) * getBaseYieldRateModifier(eIndex)) / 100);
}


void CvCity::setBaseYieldRate(YieldTypes eIndex, int iNewValue)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_YIELD_TYPES");

	if (getBaseYieldRate(eIndex) != iNewValue)
	{
		FAssertMsg(iNewValue >= 0, "iNewValue expected to be >= 0");
		FAssertMsg(((iNewValue * 100) / 100) >= 0, "((iNewValue * 100) / 100) expected to be >= 0");

		m_aiBaseYieldRate[eIndex] = iNewValue;
		FAssert(getYieldRate(eIndex) >= 0);

		updateCommerce();

		if (getTeam() == GC.getGameINLINE().getActiveTeam())
		{
			setInfoDirty(true);

			if (isCitySelected())
			{
				gDLL->getInterfaceIFace()->setDirty(CityScreen_DIRTY_BIT, true);
				gDLL->getInterfaceIFace()->setDirty(InfoPane_DIRTY_BIT, true );
			}
		}
	}
}


// MOD - START - Negative Yield Acceptance
/*
void CvCity::changeBaseYieldRate(YieldTypes eIndex, int iChange)										
{
	setBaseYieldRate(eIndex, (getBaseYieldRate(eIndex) + iChange));
}
*/
// MOD - END - Negative Yield Acceptance


int CvCity::getYieldRateModifier(YieldTypes eIndex)	const														
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_YIELD_TYPES");
	return m_aiYieldRateModifier[eIndex];
}


void CvCity::changeYieldRateModifier(YieldTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_YIELD_TYPES");

	if (iChange != 0)
	{
		m_aiYieldRateModifier[eIndex] = (m_aiYieldRateModifier[eIndex] + iChange);
		FAssert(getYieldRate(eIndex) >= 0);

		GET_PLAYER(getOwnerINLINE()).invalidateYieldRankCache(eIndex);

		if (eIndex == YIELD_COMMERCE)
		{
			updateCommerce();
		}

		AI_setAssignWorkDirty(true);

		if (getTeam() == GC.getGameINLINE().getActiveTeam())
		{
			setInfoDirty(true);
		}
	}
}


int CvCity::getPowerYieldRateModifier(YieldTypes eIndex) const												
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_YIELD_TYPES");
	return m_aiPowerYieldRateModifier[eIndex];
}


void CvCity::changePowerYieldRateModifier(YieldTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_YIELD_TYPES");

	if (iChange != 0)
	{
		m_aiPowerYieldRateModifier[eIndex] = (m_aiPowerYieldRateModifier[eIndex] + iChange);
		FAssert(getYieldRate(eIndex) >= 0);

		GET_PLAYER(getOwnerINLINE()).invalidateYieldRankCache(eIndex);

		if (eIndex == YIELD_COMMERCE)
		{
			updateCommerce();
		}

		AI_setAssignWorkDirty(true);

		if (getTeam() == GC.getGameINLINE().getActiveTeam())
		{
			setInfoDirty(true);
		}
	}
}


int CvCity::getBonusYieldRateModifier(YieldTypes eIndex) const												
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_YIELD_TYPES");
	return m_aiBonusYieldRateModifier[eIndex];
}


void CvCity::changeBonusYieldRateModifier(YieldTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_YIELD_TYPES");

	if (iChange != 0)
	{
		m_aiBonusYieldRateModifier[eIndex] = (m_aiBonusYieldRateModifier[eIndex] + iChange);
		FAssert(getYieldRate(eIndex) >= 0);

		GET_PLAYER(getOwnerINLINE()).invalidateYieldRankCache(eIndex);

		if (eIndex == YIELD_COMMERCE)
		{
			updateCommerce();
		}

		AI_setAssignWorkDirty(true);

		if (getTeam() == GC.getGameINLINE().getActiveTeam())
		{
			setInfoDirty(true);
		}
	}
}


int CvCity::getTradeYield(YieldTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_YIELD_TYPES");
	return m_aiTradeYield[eIndex];
}


int CvCity::totalTradeModifier(CvCity* pOtherCity) const
{
	int iModifier = 100;

	iModifier += getTradeRouteModifier();

	// MOD - START - Trait Trade Modifier
	iModifier += GET_PLAYER(getOwnerINLINE()).getTradeRouteIncomeModifier();
	// MOD - END - Trait Trade Modifier

	iModifier += getPopulationTradeModifier();

	if (isConnectedToCapital())
	{
		iModifier += GC.getCachedINT(GD_CAPITAL_TRADE_MODIFIER);
	}

	if (NULL != pOtherCity)
	{
		if (area() != pOtherCity->area())
		{
			iModifier += GC.getCachedINT(GD_OVERSEAS_TRADE_MODIFIER);
		}

		if (getTeam() != pOtherCity->getTeam())
		{
			iModifier += getForeignTradeRouteModifier();

			// MOD - START - Trait Trade Modifier
			iModifier += GET_PLAYER(getOwnerINLINE()).getForeignTradeRouteIncomeModifier();
			// MOD - END - Trait Trade Modifier

			iModifier += getPeaceTradeModifier(pOtherCity->getTeam());
		}
	}

	return iModifier;
}

int CvCity::getPopulationTradeModifier() const
{
	return std::max(0, (getPopulation() + GC.getCachedINT(GD_OUR_POPULATION_TRADE_MODIFIER_OFFSET)) * GC.getCachedINT(GD_OUR_POPULATION_TRADE_MODIFIER));
}

int CvCity::getPeaceTradeModifier(TeamTypes eTeam) const
{
	FAssert(NO_TEAM != eTeam);
	FAssert(eTeam != getTeam());

	if (atWar(eTeam, getTeam()))
	{
		return 0;
	}

	int iPeaceTurns = std::min(GC.getCachedINT(GD_FOREIGN_TRADE_FULL_CREDIT_PEACE_TURNS), GET_TEAM(getTeam()).AI_getAtPeaceCounter(eTeam));

	if (GC.getGameINLINE().getElapsedGameTurns() <= iPeaceTurns)
	{
		return GC.getCachedINT(GD_FOREIGN_TRADE_MODIFIER);
	}

	return ((GC.getCachedINT(GD_FOREIGN_TRADE_MODIFIER) * iPeaceTurns) / std::max(1, GC.getCachedINT(GD_FOREIGN_TRADE_FULL_CREDIT_PEACE_TURNS)));
}

int CvCity::getBaseTradeProfit(CvCity* pCity) const
{
	int iProfit = std::min(pCity->getPopulation() * GC.getCachedINT(GD_THEIR_POPULATION_TRADE_PERCENT), plotDistance(getX_INLINE(), getY_INLINE(), pCity->getX_INLINE(), pCity->getY_INLINE()) * GC.getWorldInfo(GC.getMapINLINE().getWorldSize()).getTradeProfitPercent());

	iProfit *= GC.getCachedINT(GD_TRADE_PROFIT_PERCENT);
	iProfit /= 100;

	iProfit = std::max(100, iProfit);

	return iProfit;
}

// Note: getBaseTradeProfit() already returns a times-100 value.

/*
 * Returns the fractional (times 100) trade profit for the route to the given city.
 */
int CvCity::calculateTradeProfitTimes100(CvCity* pCity) const
{
	int iProfit = getBaseTradeProfit(pCity);

	iProfit *= totalTradeModifier(pCity);
	iProfit /= 100;

	return iProfit;
}

/*
 * Returns the truncated trade profit for the route to the given city.
 *
 * This function is kept only for old Python code.
 */
int CvCity::calculateTradeProfit(CvCity* pCity) const
{
	return calculateTradeProfitTimes100(pCity) / 100;
}


int CvCity::calculateTradeYield(YieldTypes eIndex, int iTradeProfit) const
{
	if ((iTradeProfit > 0) && (GET_PLAYER(getOwnerINLINE()).getTradeYieldModifier(eIndex) > 0))
	{
		return ((iTradeProfit * GET_PLAYER(getOwnerINLINE()).getTradeYieldModifier(eIndex)) / 100);
	}
	else
	{
		return 0;
	}
}


void CvCity::setTradeYield(YieldTypes eIndex, int iNewValue)
{
	int iOldValue;

	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_YIELD_TYPES");

	iOldValue = getTradeYield(eIndex);

	if (iOldValue != iNewValue)
	{
		m_aiTradeYield[eIndex] = iNewValue;
		FAssert(getTradeYield(eIndex) >= 0);

		// MOD - START - Negative Yield Acceptance
		//changeBaseYieldRate(eIndex, (iNewValue - iOldValue));
		changeActualBaseYieldRate(eIndex, (iNewValue - iOldValue));
		// MOD - END - Negative Yield Acceptance
	}
}


// MOD - START - Advanced Yield and Commerce Effects
/*
int CvCity::getExtraSpecialistYield(YieldTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_YIELD_TYPES");
	return m_aiExtraSpecialistYield[eIndex];
}


int CvCity::getExtraSpecialistYield(YieldTypes eIndex, SpecialistTypes eSpecialist) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_YIELD_TYPES");
	FAssertMsg(eSpecialist >= 0, "eSpecialist expected to be >= 0");
	FAssertMsg(eSpecialist < GC.getNumSpecialistInfos(), "GC.getNumSpecialistInfos expected to be >= 0");
	return ((getSpecialistCount(eSpecialist) + getFreeSpecialistCount(eSpecialist)) * GET_PLAYER(getOwnerINLINE()).getSpecialistExtraYield(eSpecialist, eIndex));
}


void CvCity::updateExtraSpecialistYield(YieldTypes eYield)
{
	int iOldYield;
	int iNewYield;
	int iI;

	FAssertMsg(eYield >= 0, "eYield expected to be >= 0");
	FAssertMsg(eYield < NUM_YIELD_TYPES, "eYield expected to be < NUM_YIELD_TYPES");

	iOldYield = getExtraSpecialistYield(eYield);

	iNewYield = 0;

	for (iI = 0; iI < GC.getNumSpecialistInfos(); iI++)
	{
		iNewYield += getExtraSpecialistYield(eYield, ((SpecialistTypes)iI));
	}

	if (iOldYield != iNewYield)
	{
		m_aiExtraSpecialistYield[eYield] = iNewYield;
		FAssert(getExtraSpecialistYield(eYield) >= 0);

		// MOD - START - Negative Yield Acceptance
		//changeBaseYieldRate(eYield, (iNewYield - iOldYield));
		changeActualBaseYieldRate(eYield, (iNewYield - iOldYield));
		// MOD - END - Negative Yield Acceptance
	}
}


void CvCity::updateExtraSpecialistYield()
{
	int iI;

	for (iI = 0; iI < NUM_YIELD_TYPES; iI++)
	{
		updateExtraSpecialistYield((YieldTypes)iI);
	}
}
*/


int CvCity::getYieldPerSpecialist(SpecialistTypes eSpecialist, YieldTypes eYield) const
{
	FASSERT_BOUNDS(0, GC.getNumSpecialistInfos(), eSpecialist, "CvCity::getSpecialistYield");
	FASSERT_BOUNDS(0, NUM_YIELD_TYPES, eYield, "CvCity::getSpecialistYield");
	CvPlayer& kPlayer = GET_PLAYER(getOwnerINLINE());
	CvSpecialistInfo& kSpecialist = GC.getSpecialistInfo(eSpecialist);
	return kSpecialist.getYieldChange(eYield) + getSpecialistYieldChange(eSpecialist, eYield) + kPlayer.getSpecialistYieldChange(eSpecialist, eYield);
}


int CvCity::getSpecialistYield(YieldTypes eYield) const
{
	FASSERT_BOUNDS(0, NUM_YIELD_TYPES, eYield, "CvCity::getSpecialistYield");
	return m_aiSpecialistYield[eYield];
}


int CvCity::getSpecialistYield(SpecialistTypes eSpecialist, YieldTypes eYield) const
{
	FASSERT_BOUNDS(0, GC.getNumSpecialistInfos(), eSpecialist, "CvCity::getSpecialistYield");
	FASSERT_BOUNDS(0, NUM_YIELD_TYPES, eYield, "CvCity::getSpecialistYield");
	int iTotal = getSpecialistCount(eSpecialist) + getFreeSpecialistCount(eSpecialist);
	return iTotal != 0 ? iTotal * getYieldPerSpecialist(eSpecialist, eYield) : 0;
}


void CvCity::updateSpecialistYield(YieldTypes eYield)
{
	FASSERT_BOUNDS(0, NUM_YIELD_TYPES, eYield, "CvCity::updateSpecialistYield");

	int iOldYield = getSpecialistYield(eYield);
	int iNewYield = 0;

	for (int iI = 0; iI < GC.getNumSpecialistInfos(); iI++)
	{
		iNewYield += getSpecialistYield((SpecialistTypes)iI, eYield);
	}

	if (iOldYield != iNewYield)
	{
		m_aiSpecialistYield[eYield] = iNewYield;
		//FAssert(getSpecialistYield(eYield) >= 0);

		// MOD - START - Negative Yield Acceptance
		//changeBaseYieldRate(eYield, (iNewYield - iOldYield));
		changeActualBaseYieldRate(eYield, (iNewYield - iOldYield));
		// MOD - END - Negative Yield Acceptance
	}
}


void CvCity::updateSpecialistYield()
{
	int iI;

	for (iI = 0; iI < NUM_YIELD_TYPES; iI++)
	{
		updateSpecialistYield((YieldTypes)iI);
	}
}


int CvCity::getSpecialistYieldChange(SpecialistTypes eSpecialist, YieldTypes eYield) const
{
	for (std::vector<SpecialistYieldChange>::const_iterator it = m_aSpecialistYieldChange.begin(); it != m_aSpecialistYieldChange.end(); ++it)
	{
		if ((*it).eSpecialist == eSpecialist && (*it).eYield == eYield)
		{
			return (*it).iChange;
		}
	}

	return 0;
}


void CvCity::changeSpecialistYieldChange(SpecialistTypes eSpecialist, YieldTypes eYield, int iChange)
{
	if (iChange != 0)
	{
		setSpecialistYieldChange(eSpecialist, eYield, getSpecialistYieldChange(eSpecialist, eYield) + iChange);
	}
}


void CvCity::setSpecialistYieldChange(SpecialistTypes eSpecialist, YieldTypes eYield, int iChange)
{
	for (std::vector<SpecialistYieldChange>::iterator it = m_aSpecialistYieldChange.begin(); it != m_aSpecialistYieldChange.end(); ++it)
	{
		if ((*it).eSpecialist == eSpecialist && (*it).eYield == eYield)
		{
			if ((*it).iChange != iChange)
			{
				if (iChange == 0)
				{
					m_aSpecialistYieldChange.erase(it);
				}
				else
				{
					(*it).iChange = iChange;
				}

				updateSpecialistYield(eYield);
			}

			return;
		}
	}

	if (0 != iChange)
	{
		SpecialistYieldChange kChange;
		kChange.eSpecialist = eSpecialist;
		kChange.eYield = eYield;
		kChange.iChange = iChange;
		m_aSpecialistYieldChange.push_back(kChange);

		updateSpecialistYield(eYield);
	}
}


int CvCity::getImprovementYieldChange(ImprovementTypes eImprovement, YieldTypes eYield) const
{
	for (std::vector<ImprovementYieldChange>::const_iterator it = m_aImprovementYieldChange.begin(); it != m_aImprovementYieldChange.end(); ++it)
	{
		if ((*it).eImprovement == eImprovement && (*it).eYield == eYield)
		{
			return (*it).iChange;
		}
	}

	return 0;
}


void CvCity::changeImprovementYieldChange(ImprovementTypes eImprovement, YieldTypes eYield, int iChange)
{
	if (iChange != 0)
	{
		setImprovementYieldChange(eImprovement, eYield, getImprovementYieldChange(eImprovement, eYield) + iChange);
	}
}


void CvCity::setImprovementYieldChange(ImprovementTypes eImprovement, YieldTypes eYield, int iChange)
{
	for (std::vector<ImprovementYieldChange>::iterator it = m_aImprovementYieldChange.begin(); it != m_aImprovementYieldChange.end(); ++it)
	{
		if ((*it).eImprovement == eImprovement && (*it).eYield == eYield)
		{
			if ((*it).iChange != iChange)
			{
				if (iChange == 0)
				{
					m_aImprovementYieldChange.erase(it);
				}
				else
				{
					(*it).iChange = iChange;
				}

				updateYield();
			}

			return;
		}
	}

	if (0 != iChange)
	{
		ImprovementYieldChange kChange;
		kChange.eImprovement = eImprovement;
		kChange.eYield = eYield;
		kChange.iChange = iChange;
		m_aImprovementYieldChange.push_back(kChange);

		updateYield();
	}
}
// MOD - END - Advanced Yield and Commerce Effects


int CvCity::getCommerceRate(CommerceTypes eIndex) const
{
	return getCommerceRateTimes100(eIndex) / 100;
}

int CvCity::getCommerceRateTimes100(CommerceTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_COMMERCE_TYPES, "eIndex expected to be < NUM_COMMERCE_TYPES");

	int iRate = m_aiCommerceRate[eIndex];

	if (GC.getGameINLINE().isOption(GAMEOPTION_NO_ESPIONAGE))
	{
		if (eIndex == COMMERCE_CULTURE)
		{
			iRate += m_aiCommerceRate[COMMERCE_ESPIONAGE];
		}
		else if (eIndex == COMMERCE_ESPIONAGE)
		{
			iRate = 0;
		}
	}

	return iRate;
}


int CvCity::getCommerceFromPercent(CommerceTypes eIndex, int iYieldRate) const
{
	int iCommerce;

	iCommerce = ((iYieldRate * GET_PLAYER(getOwnerINLINE()).getCommercePercent(eIndex)) / 100);

	if (eIndex == COMMERCE_GOLD)
	{
		iCommerce += (iYieldRate - iCommerce - getCommerceFromPercent(COMMERCE_RESEARCH, iYieldRate) - getCommerceFromPercent(COMMERCE_CULTURE, iYieldRate) - getCommerceFromPercent(COMMERCE_ESPIONAGE, iYieldRate));
	}

	return iCommerce;
}


int CvCity::getBaseCommerceRate(CommerceTypes eIndex) const
{
	return (getBaseCommerceRateTimes100(eIndex) / 100);
}

int CvCity::getDecimalTrade() const
{
	return m_aDecimalTradeRouteCommerce;
}

int CvCity::getBaseCommerceRateTimes100(CommerceTypes eIndex) const
{
	long iBaseCommerceRate;
	long iTrueYieldRate;
	
	iTrueYieldRate = (getYieldRate(YIELD_COMMERCE) * 100) + getDecimalTrade();

	iBaseCommerceRate = getCommerceFromPercent(eIndex, iTrueYieldRate);

	// MOD - START - Advanced Yield and Commerce Effects
	//iBaseCommerceRate += 100 * ((getSpecialistPopulation() + getNumGreatPeople()) * GET_PLAYER(getOwnerINLINE()).getSpecialistExtraCommerce(eIndex));
	// MOD - END - Advanced Yield and Commerce Effects
	iBaseCommerceRate += 100 * (getBuildingCommerce(eIndex) + getSpecialistCommerce(eIndex) + getReligionCommerce(eIndex) + getCorporationCommerce(eIndex) + GET_PLAYER(getOwnerINLINE()).getFreeCityCommerce(eIndex));

	// MOD - START - Open Borders Commerce
	iBaseCommerceRate += 100 * GET_PLAYER(getOwnerINLINE()).getTotalOpenBordersFreeCityCommerce(eIndex);
	// MOD - END - Open Borders Commerce

	// MOD - START - Tech Transfer Commerce
	//iBaseCommerceRate += 100 * GET_PLAYER(getOwnerINLINE()).getTotalTechTransferFreeCityCommerce(eIndex);
	// MOD - END - Tech Transfer Commerce

	// MOD - START - Negative Commerce Acceptance
	// Note: Some buildings provide -1 gold and can make the base commerce
	// go negative in some circumstances
	//return iBaseCommerceRate;
	return std::max(long(0), iBaseCommerceRate);
	// MOD - END - Negative Commerce Acceptance
}


int CvCity::getTotalCommerceRateModifier(CommerceTypes eIndex) const
{
	// MOD - START - Open Borders/Tech Transfer Commerce
	//return std::max(0, (getCommerceRateModifier(eIndex) + GET_PLAYER(getOwnerINLINE()).getCommerceRateModifier(eIndex) + ((isCapital()) ? GET_PLAYER(getOwnerINLINE()).getCapitalCommerceRateModifier(eIndex) : 0) + 100));
	int iCommerceRateModifier;

	iCommerceRateModifier = 100;

	iCommerceRateModifier += getCommerceRateModifier(eIndex);
	iCommerceRateModifier += GET_PLAYER(getOwnerINLINE()).getCommerceRateModifier(eIndex);

	if (isCapital())
	{
		iCommerceRateModifier += GET_PLAYER(getOwnerINLINE()).getCapitalCommerceRateModifier(eIndex);
	}

	// MOD - START - Open Borders Commerce
	iCommerceRateModifier += GET_PLAYER(getOwnerINLINE()).getTotalOpenBordersCommerceRateModifier(eIndex);
	// MOD - END - Open Borders Commerce

	// MOD - START - Tech Transfer Commerce
	//iCommerceRateModifier += GET_PLAYER(getOwnerINLINE()).getTotalTechTransferCommerceRateModifier(eIndex);
	// MOD - END - Tech Transfer Commerce

	return std::max(0, iCommerceRateModifier);
	// MOD - END - Open Borders/Tech Transfer Commerce
}


void CvCity::updateCommerce(CommerceTypes eIndex)
{
	int iOldCommerce;
	int iNewCommerce;

	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_COMMERCE_TYPES, "eIndex expected to be < NUM_COMMERCE_TYPES");

	iOldCommerce = m_aiCommerceRate[eIndex];

	if (isDisorder())
	{
		iNewCommerce = 0;
	}
	else
	{
		iNewCommerce = (getBaseCommerceRateTimes100(eIndex) * getTotalCommerceRateModifier(eIndex)) / 100;
		iNewCommerce += getYieldRate(YIELD_PRODUCTION) * getProductionToCommerceModifier(eIndex);
	}

	if (iOldCommerce != iNewCommerce)
	{
		m_aiCommerceRate[eIndex] = iNewCommerce;
		FAssert(m_aiCommerceRate[eIndex] >= 0);

		GET_PLAYER(getOwnerINLINE()).invalidateCommerceRankCache(eIndex);

		GET_PLAYER(getOwnerINLINE()).changeCommerceRate(eIndex, (iNewCommerce - iOldCommerce));

		if (isCitySelected())
		{
			gDLL->getInterfaceIFace()->setDirty(InfoPane_DIRTY_BIT, true );
			gDLL->getInterfaceIFace()->setDirty(CityScreen_DIRTY_BIT, true);
		}
	}
}


void CvCity::updateCommerce()
{
	GET_PLAYER(getOwnerINLINE()).invalidateYieldRankCache();

	for (int iI = 0; iI < NUM_COMMERCE_TYPES; iI++)
	{
		updateCommerce((CommerceTypes)iI);
	}
}


int CvCity::getProductionToCommerceModifier(CommerceTypes eIndex) const										 
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_COMMERCE_TYPES, "eIndex expected to be < NUM_COMMERCE_TYPES");
	return m_aiProductionToCommerceModifier[eIndex];
}


void CvCity::changeProductionToCommerceModifier(CommerceTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_COMMERCE_TYPES, "eIndex expected to be < NUM_COMMERCE_TYPES");

	if (iChange != 0)
	{
		m_aiProductionToCommerceModifier[eIndex] = (m_aiProductionToCommerceModifier[eIndex] + iChange);

		updateCommerce(eIndex);
	}
}


int CvCity::getBuildingCommerce(CommerceTypes eIndex) const												 
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_COMMERCE_TYPES, "eIndex expected to be < NUM_COMMERCE_TYPES");
	return m_aiBuildingCommerce[eIndex];
}


int CvCity::getBuildingCommerceByBuilding(CommerceTypes eIndex, BuildingTypes eBuilding) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_COMMERCE_TYPES, "eIndex expected to be < NUM_COMMERCE_TYPES");
	FAssertMsg(eBuilding >= 0, "eBuilding expected to be >= 0");
	FAssertMsg(eBuilding < GC.getNumBuildingInfos(), "GC.getNumBuildingInfos expected to be >= 0");

	int iCommerce = 0;

	// K-Mod. I've rearranged some stuff so that bonus commerce does not get doubled at the end.
	// (eg. the bonus culture that the Sistine Chapel gives to religious buildings should not be doubled.)

	if (getNumBuilding(eBuilding) > 0)
	{
		const CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);

		int iTimeFactor =
			kBuilding.getCommerceChangeDoubleTime(eIndex) != 0 &&
			getBuildingOriginalTime(eBuilding) != MIN_INT &&
			GC.getGameINLINE().getGameTurnYear() - getBuildingOriginalTime(eBuilding) >= kBuilding.getCommerceChangeDoubleTime(eIndex)
			? 2 : 1;
		// there are just two components which get multiplied by the time factor: the standard commerce, and the "safe" commerce.
		// the rest of the compontents are bonuses which should not be doubled.

		if (!kBuilding.isCommerceChangeOriginalOwner(eIndex) || getBuildingOriginalOwner(eBuilding) == getOwnerINLINE())
		{
			// MOD - START - Building Disablement
			// No commerce for disabled buildings
			//iCommerce += kBuilding.getObsoleteSafeCommerceChange(eIndex) * getNumBuilding(eBuilding);
			//iCommerce += kBuilding.getObsoleteSafeCommerceChange(eIndex) * getNumBuilding(eBuilding) * iTimeFactor; // 1
			if (!isDisabledBuilding(eBuilding))
			{
				iCommerce += kBuilding.getObsoleteSafeCommerceChange(eIndex) * getNumBuilding(eBuilding) * iTimeFactor; // 1
			}
			// MOD - END - Building Disablement

			if (getNumActiveBuilding(eBuilding) > 0)
			{
				iCommerce += GC.getBuildingInfo(eBuilding).getCommerceChange(eIndex) * getNumActiveBuilding(eBuilding) * iTimeFactor; // 2
				iCommerce += getBuildingCommerceChange((BuildingClassTypes)GC.getBuildingInfo(eBuilding).getBuildingClassType(), eIndex) * getNumActiveBuilding(eBuilding);
				// MOD - START - Advanced Yield and Commerce Effects
				iCommerce += GET_PLAYER(getOwnerINLINE()).getBuildingCommerceChange((BuildingClassTypes)GC.getBuildingInfo(eBuilding).getBuildingClassType(), eIndex) * getNumActiveBuilding(eBuilding);
				// MOD - END - Advanced Yield and Commerce Effects

				if (GC.getBuildingInfo(eBuilding).getReligionType() != NO_RELIGION)
				{
					if (GC.getBuildingInfo(eBuilding).getReligionType() == GET_PLAYER(getOwnerINLINE()).getStateReligion())
					{
						iCommerce += GET_PLAYER(getOwnerINLINE()).getStateReligionBuildingCommerce(eIndex) * getNumActiveBuilding(eBuilding);
					}
				}

				// MOD - START - RI - Religion Rework: shrine income follows Zeal; Devotion adds culture to religious buildings
				if (kBuilding.getGlobalReligionCommerce() != NO_RELIGION)
				{
					iCommerce += getShrineCommerce(eBuilding, eIndex) * getNumActiveBuilding(eBuilding);
				}
				if (eIndex == COMMERCE_CULTURE)
				{
					iCommerce += getDevotionCultureBonus(eBuilding) * getNumActiveBuilding(eBuilding);
				}
				// MOD - END - RI - Religion Rework

				if (GC.getBuildingInfo(eBuilding).getGlobalCorporationCommerce() != NO_CORPORATION)
				{
					iCommerce += (GC.getCorporationInfo((CorporationTypes)(GC.getBuildingInfo(eBuilding).getGlobalCorporationCommerce())).getHeadquarterCommerce(eIndex) * GC.getGameINLINE().countCorporationLevels((CorporationTypes)(GC.getBuildingInfo(eBuilding).getGlobalCorporationCommerce()))) * getNumActiveBuilding(eBuilding);
				}
			}

			return iCommerce;
		}
	}

	return 0;
}


void CvCity::updateBuildingCommerce()
{
	int iNewBuildingCommerce;
	int iI, iJ;

	for (iI = 0; iI < NUM_COMMERCE_TYPES; iI++)
	{
		iNewBuildingCommerce = 0;

		for (iJ = 0; iJ < GC.getNumBuildingInfos(); iJ++)
		{
			iNewBuildingCommerce += getBuildingCommerceByBuilding(((CommerceTypes)iI), ((BuildingTypes)iJ));
		}

		if (getBuildingCommerce((CommerceTypes)iI) != iNewBuildingCommerce)
		{
			m_aiBuildingCommerce[iI] = iNewBuildingCommerce;
			//FAssert(getBuildingCommerce((CommerceTypes)iI) >= 0);

			updateCommerce((CommerceTypes)iI);
		}
	}
}

// BUG - Building Additional Commerce - start
/*
 * Returns the rounded total additional commerce that adding one of the given buildings will provide.
 *
 * Doesn't check if the building can be constructed in this city.
 * Takes the NO_ESPIONAGE game option into account for CULTURE and ESPIONAGE.
 */
int CvCity::getAdditionalCommerceByBuilding(CommerceTypes eIndex, BuildingTypes eBuilding) const
{
	return getAdditionalCommerceTimes100ByBuilding(eIndex, eBuilding) / 100;
}

/*
 * Returns the total additional commerce times 100 that adding one of the given buildings will provide.
 *
 * Doesn't check if the building can be constructed in this city.
 * Takes the NO_ESPIONAGE game option into account for CULTURE and ESPIONAGE.
 */
int CvCity::getAdditionalCommerceTimes100ByBuilding(CommerceTypes eIndex, BuildingTypes eBuilding) const
{
	int iExtraRate = getAdditionalBaseCommerceRateByBuilding(eIndex, eBuilding);
	int iExtraModifier = getAdditionalCommerceRateModifierByBuilding(eIndex, eBuilding);
	if (iExtraRate == 0 && iExtraModifier == 0)
	{
		return 0;
	}

	int iRateTimes100 = getBaseCommerceRateTimes100(eIndex);
	int iModifier = getTotalCommerceRateModifier(eIndex);
	int iExtraTimes100 = ((iModifier + iExtraModifier) * (100 * iExtraRate + iRateTimes100) / 100) - (iModifier * iRateTimes100 / 100);

	return iExtraTimes100;
}

/*
 * Returns the additional base commerce rate constructing the given building will provide.
 *
 * Doesn't check if the building can be constructed in this city.
 * Takes the NO_ESPIONAGE game option into account for CULTURE and ESPIONAGE.
 */
int CvCity::getAdditionalBaseCommerceRateByBuilding(CommerceTypes eIndex, BuildingTypes eBuilding) const
{
	bool bNoEspionage = GC.getGameINLINE().isOption(GAMEOPTION_NO_ESPIONAGE);
	if (bNoEspionage && eIndex == COMMERCE_ESPIONAGE)
	{
		return 0;
	}

	int iExtraRate = getAdditionalBaseCommerceRateByBuildingImpl(eIndex, eBuilding);
	if (bNoEspionage && eIndex == COMMERCE_CULTURE)
	{
		iExtraRate += getAdditionalBaseCommerceRateByBuildingImpl(COMMERCE_ESPIONAGE, eBuilding);
	}
	return iExtraRate;
}

/*
 * Returns the additional base commerce rate constructing the given building will provide.
 *
 * Doesn't check if the building can be constructed in this city.
 */
// MOD - START - Building Replacement
// Note: Changes made throughout
int CvCity::getAdditionalBaseCommerceRateByBuildingImpl(CommerceTypes eIndex, BuildingTypes eBuilding) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_COMMERCE_TYPES, "eIndex expected to be < NUM_COMMERCE_TYPES");
	FAssertMsg(eBuilding >= 0, "eBuilding expected to be >= 0");
	FAssertMsg(eBuilding < GC.getNumBuildingInfos(), "eBuilding expected to be < GC.getNumBuildingInfos()");

	CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());

	CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);
	BuildingClassTypes eBuildingClass = (BuildingClassTypes)kBuilding.getBuildingClassType();

	int iExtraRate = kBuilding.getObsoleteSafeCommerceChange(eIndex);

	if (isObsoleteBuilding(eBuilding))
	{
		return iExtraRate;
	}

	// MOD - START - RI - Exclusive power plants
	// Was: a loop over the static replacement chain. getBuildingsDeactivatedBy adds
	// the power plants this building would supersede, so every projection below
	// accounts for the plant it replaces.
	BuildingTypes aeDeactivated[MAX_DEACTIVATED_BUILDINGS];
	int iNumDeactivated = getBuildingsDeactivatedBy(eBuilding, aeDeactivated, MAX_DEACTIVATED_BUILDINGS);
	for (int iRep = 0; iRep < iNumDeactivated; iRep++)
	{
		BuildingTypes eReplacedBuilding = aeDeactivated[iRep];
		// MOD - END - RI - Exclusive power plants

		int iNumBuildings = getNumActiveBuilding(eReplacedBuilding);
		if (iNumBuildings > 0)
		{
			const CvBuildingInfo& kReplacedBuilding = GC.getBuildingInfo(eReplacedBuilding);
			BuildingClassTypes eReplacedBuildingClass = (BuildingClassTypes)kReplacedBuilding.getBuildingClassType();

			// MOD - START - Advanced Yield and Commerce Effects
			// Specialists
			for (int iMem = 0; iMem < kReplacedBuilding.getNumGlobalSpecialistCommerceChanges(); iMem++)
			{
				if (kReplacedBuilding.getGlobalSpecialistCommerceChangeCommerce(iMem) == eIndex)
				{
					SpecialistTypes eLoopSpecialist = (SpecialistTypes)kReplacedBuilding.getGlobalSpecialistCommerceChangeSpecialist(iMem);
					int iNumSpecialists = getSpecialistCount(eLoopSpecialist) + getFreeSpecialistCount(eLoopSpecialist);
					iExtraRate -= kReplacedBuilding.getGlobalSpecialistCommerceChangeValue(iMem) * iNumSpecialists;
				}
			}

			for (int iMem = 0; iMem < kReplacedBuilding.getNumSpecialistCommerceChanges(); iMem++)
			{
				if (kReplacedBuilding.getSpecialistCommerceChangeCommerce(iMem) == eIndex)
				{
					SpecialistTypes eLoopSpecialist = (SpecialistTypes)kReplacedBuilding.getSpecialistCommerceChangeSpecialist(iMem);
					int iNumSpecialists = getSpecialistCount(eLoopSpecialist) + getFreeSpecialistCount(eLoopSpecialist);
					iExtraRate -= kReplacedBuilding.getSpecialistCommerceChangeValue(iMem) * iNumSpecialists;
				}
			}

			// Buildings
			for (int iMem = 0; iMem < kReplacedBuilding.getNumGlobalBuildingCommerceChanges(); iMem++)
			{
				if (kReplacedBuilding.getGlobalBuildingCommerceChangeCommerce(iMem) == eIndex)
				{
					BuildingClassTypes eLoopBuildingClass = (BuildingClassTypes)kReplacedBuilding.getGlobalBuildingCommerceChangeBuildingClass(iMem);
					BuildingTypes eLoopBuilding = (BuildingTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(eLoopBuildingClass));
					if (eLoopBuilding != NO_BUILDING)
					{
						iExtraRate -= kReplacedBuilding.getGlobalBuildingCommerceChangeValue(iMem) * getNumActiveBuilding(eLoopBuilding);
					}
				}
			}

			for (int iMem = 0; iMem < kReplacedBuilding.getNumBuildingCommerceChanges(); iMem++)
			{
				if (kReplacedBuilding.getBuildingCommerceChangeCommerce(iMem) == eIndex)
				{
					BuildingClassTypes eLoopBuildingClass = (BuildingClassTypes)kReplacedBuilding.getBuildingCommerceChangeBuildingClass(iMem);
					BuildingTypes eLoopBuilding = (BuildingTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(eLoopBuildingClass));
					if (eLoopBuilding != NO_BUILDING)
					{
						iExtraRate -= kReplacedBuilding.getBuildingCommerceChangeValue(iMem) * getNumActiveBuilding(eLoopBuilding);
					}
				}
			}
			// MOD - END - Advanced Yield and Commerce Effects

			iExtraRate -= kReplacedBuilding.getCommerceChange(eIndex) * iNumBuildings;
			iExtraRate -= getBuildingCommerceChange(eReplacedBuildingClass, eIndex) * iNumBuildings;
			// MOD - START - Advanced Yield and Commerce Effects
			iExtraRate -= kOwner.getBuildingCommerceChange(eReplacedBuildingClass, eIndex) * iNumBuildings;
			// MOD - END - Advanced Yield and Commerce Effects
			if (kReplacedBuilding.getReligionType() != NO_RELIGION)
			{
				if (kReplacedBuilding.getReligionType() == kOwner.getStateReligion())
				{
					iExtraRate -= kOwner.getStateReligionBuildingCommerce(eIndex) * iNumBuildings;
				}
			}
			if (kReplacedBuilding.getGlobalReligionCommerce() != NO_RELIGION)
			{
				iExtraRate -= getShrineCommerce(eReplacedBuilding, eIndex) * iNumBuildings; // MOD - RI - Religion Rework
			}
			if (kReplacedBuilding.getGlobalCorporationCommerce() != NO_CORPORATION)
			{
				iExtraRate -= GC.getCorporationInfo((CorporationTypes)(kReplacedBuilding.getGlobalCorporationCommerce())).getHeadquarterCommerce(eIndex) * GC.getGameINLINE().countCorporationLevels((CorporationTypes)(kReplacedBuilding.getGlobalCorporationCommerce())) * iNumBuildings;
			}
			// ignore double-time check since this assumes you are building it this turn

			// Specialists
			for (int iI = 0; iI < GC.getNumSpecialistInfos(); ++iI)
			{
				if (kReplacedBuilding.getFreeSpecialistCount((SpecialistTypes)iI) != 0)
				{
					// Note: This will be inaccurate if the specialist commerce rate is affected by any of the buildings that are being obsoleted
					iExtraRate -= getAdditionalBaseCommerceRateBySpecialistImpl(eIndex, (SpecialistTypes)iI, kReplacedBuilding.getFreeSpecialistCount((SpecialistTypes)iI)) * iNumBuildings;
				}
			}
		}
	}

	// MOD - START - Advanced Yield and Commerce Effects
	// Specialists
	for (int iMem = 0; iMem < kBuilding.getNumGlobalSpecialistCommerceChanges(); iMem++)
	{
		if (kBuilding.getGlobalSpecialistCommerceChangeCommerce(iMem) == eIndex)
		{
			SpecialistTypes eLoopSpecialist = (SpecialistTypes)kBuilding.getGlobalSpecialistCommerceChangeSpecialist(iMem);
			int iNumSpecialists = getSpecialistCount(eLoopSpecialist) + getFreeSpecialistCount(eLoopSpecialist);
			iExtraRate += kBuilding.getGlobalSpecialistCommerceChangeValue(iMem) * iNumSpecialists;
		}
	}

	for (int iMem = 0; iMem < kBuilding.getNumSpecialistCommerceChanges(); iMem++)
	{
		if (kBuilding.getSpecialistCommerceChangeCommerce(iMem) == eIndex)
		{
			SpecialistTypes eLoopSpecialist = (SpecialistTypes)kBuilding.getSpecialistCommerceChangeSpecialist(iMem);
			int iNumSpecialists = getSpecialistCount(eLoopSpecialist) + getFreeSpecialistCount(eLoopSpecialist);
			iExtraRate += kBuilding.getSpecialistCommerceChangeValue(iMem) * iNumSpecialists;
		}
	}

	// Buildings
	for (int iMem = 0; iMem < kBuilding.getNumGlobalBuildingCommerceChanges(); iMem++)
	{
		if (kBuilding.getGlobalBuildingCommerceChangeCommerce(iMem) == eIndex)
		{
			BuildingClassTypes eLoopBuildingClass = (BuildingClassTypes)kBuilding.getGlobalBuildingCommerceChangeBuildingClass(iMem);
			BuildingTypes eLoopBuilding = (BuildingTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(eLoopBuildingClass));
			if (eLoopBuilding != NO_BUILDING)
			{
				iExtraRate += kBuilding.getGlobalBuildingCommerceChangeValue(iMem) * getNumActiveBuilding(eLoopBuilding);
			}
		}
	}

	for (int iMem = 0; iMem < kBuilding.getNumBuildingCommerceChanges(); iMem++)
	{
		if (kBuilding.getBuildingCommerceChangeCommerce(iMem) == eIndex)
		{
			BuildingClassTypes eLoopBuildingClass = (BuildingClassTypes)kBuilding.getBuildingCommerceChangeBuildingClass(iMem);
			BuildingTypes eLoopBuilding = (BuildingTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(eLoopBuildingClass));
			if (eLoopBuilding != NO_BUILDING)
			{
				iExtraRate += kBuilding.getBuildingCommerceChangeValue(iMem) * getNumActiveBuilding(eLoopBuilding);
			}
		}
	}
	// MOD - END - Advanced Yield and Commerce Effects

	iExtraRate += kBuilding.getCommerceChange(eIndex);
	iExtraRate += getBuildingCommerceChange(eBuildingClass, eIndex);
	// MOD - START - Advanced Yield and Commerce Effects
	iExtraRate += kOwner.getBuildingCommerceChange(eBuildingClass, eIndex);
	// MOD - END - Advanced Yield and Commerce Effects
	if (kBuilding.getReligionType() != NO_RELIGION)
	{
		if (kBuilding.getReligionType() == kOwner.getStateReligion())
		{
			iExtraRate += kOwner.getStateReligionBuildingCommerce(eIndex);
		}
	}
	if (kBuilding.getGlobalReligionCommerce() != NO_RELIGION)
	{
		iExtraRate += getShrineCommerce(eBuilding, eIndex); // MOD - RI - Religion Rework
	}
	if (kBuilding.getGlobalCorporationCommerce() != NO_CORPORATION)
	{
		iExtraRate += GC.getCorporationInfo((CorporationTypes)(kBuilding.getGlobalCorporationCommerce())).getHeadquarterCommerce(eIndex) * GC.getGameINLINE().countCorporationLevels((CorporationTypes)(kBuilding.getGlobalCorporationCommerce()));
	}
	// ignore double-time check since this assumes you are building it this turn

	// Specialists
	for (int iI = 0; iI < GC.getNumSpecialistInfos(); ++iI)
	{
		if (kBuilding.getFreeSpecialistCount((SpecialistTypes)iI) != 0)
		{
			// Note: This will be inaccurate if the specialist commerce rate is affected by the new building or by any of the buildings that are being obsoleted
			iExtraRate += getAdditionalBaseCommerceRateBySpecialistImpl(eIndex, (SpecialistTypes)iI, kBuilding.getFreeSpecialistCount((SpecialistTypes)iI));
		}
	}

	// MOD - START - RI - Religion Rework
	// Its own Devotion culture, and what its Zeal / Devotion modifiers do to this city's other religious
	// buildings and shrine. (Buildings it replaces lose theirs; ignored, as the replacement chains are not religious.)
	if (eIndex == COMMERCE_CULTURE)
	{
		iExtraRate += getDevotionCultureBonus(eBuilding);
	}
	if (kBuilding.isAnyReligionStat())
	{
		std::vector<int> aiZeal(GC.getNumReligionInfos(), 0);
		std::vector<int> aiDevotion(GC.getNumReligionInfos(), 0);
		getBuildingReligionStatExtras(eBuilding, RELIGION_SCOPE_ALL, &aiZeal[0], &aiDevotion[0]);
		for (int iI = 0; iI < GC.getNumBuildingInfos(); iI++)
		{
			BuildingTypes eLoopBuilding = (BuildingTypes)iI;
			int iNumActive = getNumActiveBuilding(eLoopBuilding);
			if (iNumActive <= 0)
			{
				continue;
			}
			const CvBuildingInfo& kLoopBuilding = GC.getBuildingInfo(eLoopBuilding);
			if (eIndex == COMMERCE_CULTURE && kLoopBuilding.getReligionType() != NO_RELIGION && aiDevotion[kLoopBuilding.getReligionType()] != 0)
			{
				iExtraRate += (getDevotionCultureBonus(eLoopBuilding, aiDevotion[kLoopBuilding.getReligionType()]) - getDevotionCultureBonus(eLoopBuilding)) * iNumActive;
			}
			if (kLoopBuilding.getGlobalReligionCommerce() != NO_RELIGION && aiZeal[kLoopBuilding.getGlobalReligionCommerce()] != 0)
			{
				iExtraRate += (getShrineCommerce(eLoopBuilding, eIndex, aiZeal[kLoopBuilding.getGlobalReligionCommerce()]) - getShrineCommerce(eLoopBuilding, eIndex)) * iNumActive;
			}
		}
	}
	// MOD - END - RI - Religion Rework

	return iExtraRate;
}
// MOD - END - Building Replacement

/*
 * Returns the additional commerce rate modifier constructing the given building will provide.
 *
 * Doesn't check if the building can be constructed in this city.
 * Takes the NO_ESPIONAGE game option into account for CULTURE and ESPIONAGE.
 */
int CvCity::getAdditionalCommerceRateModifierByBuilding(CommerceTypes eIndex, BuildingTypes eBuilding) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_COMMERCE_TYPES, "eIndex expected to be < NUM_COMMERCE_TYPES");
	FAssertMsg(eBuilding >= 0, "eBuilding expected to be >= 0");
	FAssertMsg(eBuilding < GC.getNumBuildingInfos(), "eBuilding expected to be < GC.getNumBuildingInfos()");

	bool bNoEspionage = GC.getGameINLINE().isOption(GAMEOPTION_NO_ESPIONAGE);
	if (bNoEspionage && eIndex == COMMERCE_ESPIONAGE)
	{
		return 0;
	}

	int iExtraModifier = getAdditionalCommerceRateModifierByBuildingImpl(eIndex, eBuilding);
	if (bNoEspionage && eIndex == COMMERCE_CULTURE)
	{
		iExtraModifier += getAdditionalCommerceRateModifierByBuildingImpl(COMMERCE_ESPIONAGE, eBuilding);
	}
	return iExtraModifier;
}

/*
 * Returns the additional commerce rate modifier constructing the given building will provide.
 *
 * Doesn't check if the building can be constructed in this city.
 */
// MOD - START - Building Replacement
// Note: Changes made throughout
int CvCity::getAdditionalCommerceRateModifierByBuildingImpl(CommerceTypes eIndex, BuildingTypes eBuilding) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_COMMERCE_TYPES, "eIndex expected to be < NUM_COMMERCE_TYPES");
	FAssertMsg(eBuilding >= 0, "eBuilding expected to be >= 0");
	FAssertMsg(eBuilding < GC.getNumBuildingInfos(), "eBuilding expected to be < GC.getNumBuildingInfos()");

	if (isObsoleteBuilding(eBuilding))
	{
		return 0;
	}

	CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);
	BuildingClassTypes eBuildingClass = (BuildingClassTypes)kBuilding.getBuildingClassType();

	int iExtraModifier = 0;

	// MOD - START - RI - Exclusive power plants
	// Was: a loop over the static replacement chain. getBuildingsDeactivatedBy adds
	// the power plants this building would supersede, so every projection below
	// accounts for the plant it replaces.
	BuildingTypes aeDeactivated[MAX_DEACTIVATED_BUILDINGS];
	int iNumDeactivated = getBuildingsDeactivatedBy(eBuilding, aeDeactivated, MAX_DEACTIVATED_BUILDINGS);
	for (int iRep = 0; iRep < iNumDeactivated; iRep++)
	{
		BuildingTypes eReplacedBuilding = aeDeactivated[iRep];
		// MOD - END - RI - Exclusive power plants

		int iNumBuildings = getNumActiveBuilding(eReplacedBuilding);
		if (iNumBuildings > 0)
		{
			const CvBuildingInfo& kReplacedBuilding = GC.getBuildingInfo(eReplacedBuilding);

			iExtraModifier -= kReplacedBuilding.getCommerceModifier(eIndex) * iNumBuildings;
			iExtraModifier -= kReplacedBuilding.getGlobalCommerceModifier(eIndex) * iNumBuildings;
		}
	}

	iExtraModifier += kBuilding.getCommerceModifier(eIndex);
	iExtraModifier += kBuilding.getGlobalCommerceModifier(eIndex);

	return iExtraModifier;
}
// MOD - END - Building Replacement
// BUG - Building Additional Commerce - end

// MOD - START - Advanced Yield and Commerce Effects
int CvCity::getCommercePerSpecialist(SpecialistTypes eSpecialist, CommerceTypes eCommerce) const
{
	FASSERT_BOUNDS(0, GC.getNumSpecialistInfos(), eSpecialist, "CvCity::getSpecialistCommerce");
	FASSERT_BOUNDS(0, NUM_COMMERCE_TYPES, eCommerce, "CvCity::getSpecialistCommerce");
	CvPlayer& kPlayer = GET_PLAYER(getOwnerINLINE());
	CvSpecialistInfo& kSpecialist = GC.getSpecialistInfo(eSpecialist);
	return kSpecialist.getCommerceChange(eCommerce) + getSpecialistCommerceChange(eSpecialist, eCommerce) + kPlayer.getSpecialistCommerceChange(eSpecialist, eCommerce) + kPlayer.getAllSpecialistCommerceChange(eCommerce)
		+ getDevotionSpecialistCommerce(eSpecialist, eCommerce); // MOD - RI - Religion Rework
}

int CvCity::getSpecialistCommerce(CommerceTypes eIndex)	const												 
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_COMMERCE_TYPES, "eIndex expected to be < NUM_COMMERCE_TYPES");
	return m_aiSpecialistCommerce[eIndex];
}

int CvCity::getSpecialistCommerce(SpecialistTypes eSpecialist, CommerceTypes eCommerce) const
{
	FASSERT_BOUNDS(0, GC.getNumSpecialistInfos(), eSpecialist, "CvCity::getSpecialistCommerce");
	FASSERT_BOUNDS(0, NUM_COMMERCE_TYPES, eCommerce, "CvCity::getSpecialistCommerce");
	int iTotal = getSpecialistCount(eSpecialist) + getFreeSpecialistCount(eSpecialist);
	return iTotal != 0 ? iTotal * getCommercePerSpecialist(eSpecialist, eCommerce) : 0;
}

/*
void CvCity::changeSpecialistCommerce(CommerceTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_COMMERCE_TYPES, "eIndex expected to be < NUM_COMMERCE_TYPES");

	if (iChange != 0)
	{
		m_aiSpecialistCommerce[eIndex] = (m_aiSpecialistCommerce[eIndex] + iChange);
		FAssert(getSpecialistCommerce(eIndex) >= 0);

		updateCommerce(eIndex);
	}
}
*/

void CvCity::updateSpecialistCommerce(CommerceTypes eCommerce)
{
	FASSERT_BOUNDS(0, NUM_COMMERCE_TYPES, eCommerce, "CvCity::updateSpecialistCommerce");

	int iOldCommerce = getSpecialistCommerce(eCommerce);
	int iNewCommerce = 0;

	for (int iI = 0; iI < GC.getNumSpecialistInfos(); iI++)
	{
		iNewCommerce += getSpecialistCommerce((SpecialistTypes)iI, eCommerce);
	}

	if (iOldCommerce != iNewCommerce)
	{
		m_aiSpecialistCommerce[eCommerce] = iNewCommerce;
		//FAssert(getSpecialistCommerce(eCommerce) >= 0);

		updateCommerce(eCommerce);
	}
}

void CvCity::updateSpecialistCommerce()
{
	for (int iI = 0; iI < NUM_COMMERCE_TYPES; iI++)
	{
		updateSpecialistCommerce((CommerceTypes)iI);
	}
}

int CvCity::getSpecialistCommerceChange(SpecialistTypes eSpecialist, CommerceTypes eCommerce) const
{
	for (std::vector<SpecialistCommerceChange>::const_iterator it = m_aSpecialistCommerceChange.begin(); it != m_aSpecialistCommerceChange.end(); ++it)
	{
		if ((*it).eSpecialist == eSpecialist && (*it).eCommerce == eCommerce)
		{
			return (*it).iChange;
		}
	}

	return 0;
}

void CvCity::changeSpecialistCommerceChange(SpecialistTypes eSpecialist, CommerceTypes eCommerce, int iChange)
{
	if (iChange != 0)
	{
		setSpecialistCommerceChange(eSpecialist, eCommerce, getSpecialistCommerceChange(eSpecialist, eCommerce) + iChange);
	}
}

void CvCity::setSpecialistCommerceChange(SpecialistTypes eSpecialist, CommerceTypes eCommerce, int iChange)
{
	for (std::vector<SpecialistCommerceChange>::iterator it = m_aSpecialistCommerceChange.begin(); it != m_aSpecialistCommerceChange.end(); ++it)
	{
		if ((*it).eSpecialist == eSpecialist && (*it).eCommerce == eCommerce)
		{
			if ((*it).iChange != iChange)
			{
				if (iChange == 0)
				{
					m_aSpecialistCommerceChange.erase(it);
				}
				else
				{
					(*it).iChange = iChange;
				}

				updateSpecialistCommerce(eCommerce);
			}

			return;
		}
	}

	if (0 != iChange)
	{
		SpecialistCommerceChange kChange;
		kChange.eSpecialist = eSpecialist;
		kChange.eCommerce = eCommerce;
		kChange.iChange = iChange;
		m_aSpecialistCommerceChange.push_back(kChange);

		updateSpecialistCommerce(eCommerce);
	}
}
// MOD - END - Advanced Yield and Commerce Effects

// BUG - Specialist Additional Commerce - start
/*
 * Returns the total additional commerce that changing the number of given specialists will provide/remove.
 *
 * Takes the NO_ESPIONAGE game option into account for CULTURE and ESPIONAGE.
 */
int CvCity::getAdditionalCommerceBySpecialist(CommerceTypes eIndex, SpecialistTypes eSpecialist, int iChange) const
{
	return getAdditionalCommerceTimes100BySpecialist(eIndex, eSpecialist, iChange) / 100;
}

/*
 * Returns the total additional commerce times 100 that changing the number of given specialists will provide/remove.
 *
 * Takes the NO_ESPIONAGE game option into account for CULTURE and ESPIONAGE.
 */
int CvCity::getAdditionalCommerceTimes100BySpecialist(CommerceTypes eIndex, SpecialistTypes eSpecialist, int iChange) const
{
	int iExtraRate = getAdditionalBaseCommerceRateBySpecialist(eIndex, eSpecialist, iChange);
	if (iExtraRate == 0)
	{
		return 0;
	}

	int iRateTimes100 = getBaseCommerceRateTimes100(eIndex);
	int iModifier = getTotalCommerceRateModifier(eIndex);
	int iExtraTimes100 = (iModifier * (100 * iExtraRate + iRateTimes100) / 100) - (iModifier * iRateTimes100 / 100);

	return iExtraTimes100;
}

/*
 * Returns the additional base commerce rate that changing the number of given specialists will provide/remove.
 *
 * Takes the NO_ESPIONAGE game option into account for CULTURE and ESPIONAGE.
 */
int CvCity::getAdditionalBaseCommerceRateBySpecialist(CommerceTypes eIndex, SpecialistTypes eSpecialist, int iChange) const
{
	bool bNoEspionage = GC.getGameINLINE().isOption(GAMEOPTION_NO_ESPIONAGE);
	if (bNoEspionage && eIndex == COMMERCE_ESPIONAGE)
	{
		return 0;
	}

	int iExtraRate = getAdditionalBaseCommerceRateBySpecialistImpl(eIndex, eSpecialist, iChange);
	if (bNoEspionage && eIndex == COMMERCE_CULTURE)
	{
		iExtraRate += getAdditionalBaseCommerceRateBySpecialistImpl(COMMERCE_ESPIONAGE, eSpecialist, iChange);
	}
	return iExtraRate;
}

/*
 * Returns the additional base commerce rate that changing the number of given specialists will provide/remove.
 */
int CvCity::getAdditionalBaseCommerceRateBySpecialistImpl(CommerceTypes eIndex, SpecialistTypes eSpecialist, int iChange) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_COMMERCE_TYPES, "eIndex expected to be < NUM_COMMERCE_TYPES");
	FAssertMsg(eSpecialist >= 0, "eSpecialist expected to be >= 0");
	FAssertMsg(eSpecialist < GC.getNumSpecialistInfos(), "eSpecialist expected to be < GC.getNumSpecialistInfos()");

	// MOD - START - Advanced Yield and Commerce Effects
	//CvSpecialistInfo& kSpecialist = GC.getSpecialistInfo(eSpecialist);
	//return iChange * (kSpecialist.getCommerceChange(eIndex) + GET_PLAYER(getOwnerINLINE()).getSpecialistExtraCommerce(eIndex));
	return iChange * getCommercePerSpecialist(eSpecialist, eIndex);
	// MOD - END - Advanced Yield and Commerce Effects
}
// BUG - Specialist Additional Commerce - end

int CvCity::getReligionCommerce(CommerceTypes eIndex) const												 
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_COMMERCE_TYPES, "eIndex expected to be < NUM_COMMERCE_TYPES");
	return m_aiReligionCommerce[eIndex];
}


int CvCity::getReligionCommerceByReligion(CommerceTypes eIndex, ReligionTypes eReligion) const
{
	int iCommerce;

	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_COMMERCE_TYPES, "eIndex expected to be < NUM_COMMERCE_TYPES");
	FAssertMsg(eReligion >= 0, "eReligion expected to be >= 0");
	FAssertMsg(eReligion < GC.getNumReligionInfos(), "GC.getNumReligionInfos expected to be >= 0");

	iCommerce = 0;

	if ((GET_PLAYER(getOwnerINLINE()).getStateReligion() == eReligion) || (GET_PLAYER(getOwnerINLINE()).getStateReligion() == NO_RELIGION))
	{
		if (isHasReligion(eReligion))
		{
			iCommerce += GC.getReligionInfo(eReligion).getStateReligionCommerce(eIndex);

			if (isHolyCity(eReligion))
			{
				iCommerce += GC.getReligionInfo(eReligion).getHolyCityCommerce(eIndex);
			}
		}
	}

	return iCommerce;
}


// XXX can this be simplified???
void CvCity::updateReligionCommerce(CommerceTypes eIndex)
{
	int iNewReligionCommerce;
	int iI;

	iNewReligionCommerce = 0;

	for (iI = 0; iI < GC.getNumReligionInfos(); iI++)
	{
		iNewReligionCommerce += getReligionCommerceByReligion(eIndex, ((ReligionTypes)iI));
	}

	if (getReligionCommerce(eIndex) != iNewReligionCommerce)
	{
		m_aiReligionCommerce[eIndex] = iNewReligionCommerce;
		FAssert(getReligionCommerce(eIndex) >= 0);

		updateCommerce(eIndex);
	}
}


void CvCity::updateReligionCommerce()
{
	int iI;

	for (iI = 0; iI < NUM_COMMERCE_TYPES; iI++)
	{
		updateReligionCommerce((CommerceTypes)iI);
	}
}


int CvCity::getCorporationYield(YieldTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_YIELD_TYPES");
	return m_aiCorporationYield[eIndex];
}

void CvCity::setCorporationYield(YieldTypes eIndex, int iNewValue)
{
	int iOldValue;

	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_YIELD_TYPES");

	iOldValue = getCorporationYield(eIndex);

	if (iOldValue != iNewValue)
	{
		m_aiCorporationYield[eIndex] = iNewValue;
		FAssert(getCorporationYield(eIndex) >= 0);

		// MOD - START - Negative Yield Acceptance
		//changeBaseYieldRate(eIndex, (iNewValue - iOldValue));
		changeActualBaseYieldRate(eIndex, (iNewValue - iOldValue));
		// MOD - END - Negative Yield Acceptance
	}
}

int CvCity::getCorporationCommerce(CommerceTypes eIndex) const												 
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_COMMERCE_TYPES, "eIndex expected to be < NUM_COMMERCE_TYPES");
	return m_aiCorporationCommerce[eIndex];
}


int CvCity::getCorporationYieldByCorporation(YieldTypes eIndex, CorporationTypes eCorporation) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_YIELD_TYPES, "eIndex expected to be < NUM_COMMERCE_TYPES");
	FAssertMsg(eCorporation >= 0, "eCorporation expected to be >= 0");
	FAssertMsg(eCorporation < GC.getNumCorporationInfos(), "GC.getNumCorporationInfos expected to be >= 0");

	int iYield = 0;

	if (isActiveCorporation(eCorporation) && !isDisorder())
	{
		for (int i = 0; i < GC.getNUM_CORPORATION_PREREQ_BONUSES(); ++i)
		{
			BonusTypes eBonus = (BonusTypes)GC.getCorporationInfo(eCorporation).getPrereqBonus(i);
			if (NO_BONUS != eBonus && getNumBonuses(eBonus) > 0)
			{
				iYield += (GC.getCorporationInfo(eCorporation).getYieldProduced(eIndex) * getNumBonuses(eBonus) * GC.getWorldInfo(GC.getMapINLINE().getWorldSize()).getCorporationMaintenancePercent()) / 100;
			}
		}
	}

	return (iYield + 99) / 100;
}

int CvCity::getCorporationCommerceByCorporation(CommerceTypes eIndex, CorporationTypes eCorporation) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_COMMERCE_TYPES, "eIndex expected to be < NUM_COMMERCE_TYPES");
	FAssertMsg(eCorporation >= 0, "eCorporation expected to be >= 0");
	FAssertMsg(eCorporation < GC.getNumCorporationInfos(), "GC.getNumCorporationInfos expected to be >= 0");

	int iCommerce = 0;

	if (isActiveCorporation(eCorporation) && !isDisorder())
	{
		for (int i = 0; i < GC.getNUM_CORPORATION_PREREQ_BONUSES(); ++i)
		{
			BonusTypes eBonus = (BonusTypes)GC.getCorporationInfo(eCorporation).getPrereqBonus(i);
			if (NO_BONUS != eBonus && getNumBonuses(eBonus) > 0)
			{
				iCommerce += (GC.getCorporationInfo(eCorporation).getCommerceProduced(eIndex) * getNumBonuses(eBonus) * GC.getWorldInfo(GC.getMapINLINE().getWorldSize()).getCorporationMaintenancePercent()) / 100;
			}
		}
	}

	return (iCommerce + 99) / 100;
}

void CvCity::updateCorporationCommerce(CommerceTypes eIndex)
{
	int iNewCommerce = 0;

	for (int iI = 0; iI < GC.getNumCorporationInfos(); iI++)
	{
		iNewCommerce += getCorporationCommerceByCorporation(eIndex, ((CorporationTypes)iI));
	}

	if (getCorporationCommerce(eIndex) != iNewCommerce)
	{
		m_aiCorporationCommerce[eIndex] = iNewCommerce;
		FAssert(getCorporationCommerce(eIndex) >= 0);

		updateCommerce(eIndex);
	}
}

void CvCity::updateCorporationYield(YieldTypes eIndex)
{
	int iOldYield = getCorporationYield(eIndex);
	int iNewYield = 0;

	for (int iI = 0; iI < GC.getNumCorporationInfos(); iI++)
	{
		iNewYield += getCorporationYieldByCorporation(eIndex, (CorporationTypes)iI);
	}

	if (iOldYield != iNewYield)
	{
		m_aiCorporationYield[eIndex] = iNewYield;
		FAssert(getCorporationYield(eIndex) >= 0);

		// MOD - START - Negative Yield Acceptance
		//changeBaseYieldRate(eIndex, (iNewYield - iOldYield));
		changeActualBaseYieldRate(eIndex, (iNewYield - iOldYield));
		// MOD - END - Negative Yield Acceptance
	}
}


void CvCity::updateCorporation()
{
	updateCorporationBonus();

	updateBuildingCommerce();

	for (int iI = 0; iI < NUM_YIELD_TYPES; ++iI)
	{
		updateCorporationYield((YieldTypes)iI);
	}

	for (int iI = 0; iI < NUM_COMMERCE_TYPES; ++iI)
	{
		updateCorporationCommerce((CommerceTypes)iI);
	}

	updateMaintenance();
}


void CvCity::updateCorporationBonus()
{
	std::vector<int> aiExtraCorpProducedBonuses;
	std::vector<int> aiLastCorpProducedBonuses;
	std::vector<bool> abHadBonuses;

	for (int iI = 0; iI < GC.getNumBonusInfos(); ++iI)
	{
		abHadBonuses.push_back(hasBonus((BonusTypes)iI));
		m_paiNumCorpProducedBonuses[iI] = 0; 
		aiLastCorpProducedBonuses.push_back(getNumBonuses((BonusTypes)iI));
		aiExtraCorpProducedBonuses.push_back(0);
	}

	for (int iIter = 0; iIter < GC.getNumCorporationInfos(); ++iIter)
	{
		for (int iCorp = 0; iCorp < GC.getNumCorporationInfos(); ++iCorp)
		{
			int iBonusProduced = GC.getCorporationInfo((CorporationTypes)iCorp).getBonusProduced();

			if (NO_BONUS != iBonusProduced)
			{
				if (!GET_TEAM(getTeam()).isBonusObsolete((BonusTypes)iBonusProduced))
				{
					if (GET_TEAM(getTeam()).isHasTech((TechTypes)(GC.getBonusInfo((BonusTypes)iBonusProduced).getTechCityTrade())))
					{
						if (isHasCorporation((CorporationTypes)iCorp) && GET_PLAYER(getOwnerINLINE()).isActiveCorporation((CorporationTypes)iCorp))
						{
							for (int i = 0; i < GC.getNUM_CORPORATION_PREREQ_BONUSES(); ++i)
							{
								int iBonusConsumed = GC.getCorporationInfo((CorporationTypes)iCorp).getPrereqBonus(i);
								if (NO_BONUS != iBonusConsumed)
								{
									aiExtraCorpProducedBonuses[iBonusProduced] += aiLastCorpProducedBonuses[iBonusConsumed];
								}
							}
						}
					}
				}
			}
		}

		bool bChanged = false;

		for (int iI = 0; iI < GC.getNumBonusInfos(); ++iI)
		{
			if (aiExtraCorpProducedBonuses[iI] != 0)
			{
				m_paiNumCorpProducedBonuses[iI] += aiExtraCorpProducedBonuses[iI];

				bChanged = true;
			}

			aiLastCorpProducedBonuses[iI] = aiExtraCorpProducedBonuses[iI];
			aiExtraCorpProducedBonuses[iI] = 0;
		}

		if (!bChanged)
		{
			break;
		}

		FAssertMsg(iIter < GC.getNumCorporationInfos() - 1, "Corporation cyclical resource dependency");
	}

	for (int iI = 0; iI < GC.getNumBonusInfos(); ++iI)
	{
		if (abHadBonuses[iI] != hasBonus((BonusTypes)iI))
		{
			if (hasBonus((BonusTypes)iI))
			{
				processBonus((BonusTypes)iI, 1);
			}
			else
			{
				processBonus((BonusTypes)iI, -1);
			}
		}
	}
}


int CvCity::getCommerceRateModifier(CommerceTypes eIndex) const											 
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_COMMERCE_TYPES, "eIndex expected to be < NUM_COMMERCE_TYPES");
	return m_aiCommerceRateModifier[eIndex];
}


void CvCity::changeCommerceRateModifier(CommerceTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_COMMERCE_TYPES, "eIndex expected to be < NUM_COMMERCE_TYPES");

	if (iChange != 0)
	{
		m_aiCommerceRateModifier[eIndex] = (m_aiCommerceRateModifier[eIndex] + iChange);

		updateCommerce(eIndex);

		AI_setAssignWorkDirty(true);
	}
}


int CvCity::getCommerceHappinessPer(CommerceTypes eIndex) const									 
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_COMMERCE_TYPES, "eIndex expected to be < NUM_COMMERCE_TYPES");
	return m_aiCommerceHappinessPer[eIndex];
}


int CvCity::getCommerceHappinessByType(CommerceTypes eCommerce) const
{
	return ((getCommerceHappinessPer(eCommerce) * GET_PLAYER(getOwnerINLINE()).getCommercePercent(eCommerce)) / 100);
}


int CvCity::getCommerceHappiness() const
{
	int iHappiness;
	int iI;

	iHappiness = 0;

	for (iI = 0; iI < NUM_COMMERCE_TYPES; iI++)
	{
		iHappiness += getCommerceHappinessByType((CommerceTypes)iI);
	}

	return iHappiness;
}


void CvCity::changeCommerceHappinessPer(CommerceTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_COMMERCE_TYPES, "eIndex expected to be < NUM_COMMERCE_TYPES");

	if (iChange != 0)
	{
		m_aiCommerceHappinessPer[eIndex] = (m_aiCommerceHappinessPer[eIndex] + iChange);
		FAssert(getCommerceHappinessPer(eIndex) >= 0);

		AI_setAssignWorkDirty(true);
	}
}


int CvCity::getDomainFreeExperience(DomainTypes eIndex) const													 
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_DOMAIN_TYPES, "eIndex expected to be < NUM_DOMAIN_TYPES");
	return m_aiDomainFreeExperience[eIndex];
}


void CvCity::changeDomainFreeExperience(DomainTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_DOMAIN_TYPES, "eIndex expected to be < NUM_DOMAIN_TYPES");
	m_aiDomainFreeExperience[eIndex] = (m_aiDomainFreeExperience[eIndex] + iChange);
	FAssert(getDomainFreeExperience(eIndex) >= 0);
}


int CvCity::getDomainProductionModifier(DomainTypes eIndex) const										 
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_DOMAIN_TYPES, "eIndex expected to be < NUM_DOMAIN_TYPES");
	return m_aiDomainProductionModifier[eIndex];
}


void CvCity::changeDomainProductionModifier(DomainTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < NUM_DOMAIN_TYPES, "eIndex expected to be < NUM_DOMAIN_TYPES");
	m_aiDomainProductionModifier[eIndex] = (m_aiDomainProductionModifier[eIndex] + iChange);
}


int CvCity::getCulture(PlayerTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < MAX_PLAYERS, "eIndex expected to be < MAX_PLAYERS");
	return m_aiCulture[eIndex] / 100;
}

int CvCity::getCultureTimes100(PlayerTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < MAX_PLAYERS, "eIndex expected to be < MAX_PLAYERS");
	return m_aiCulture[eIndex];
}


int CvCity::countTotalCultureTimes100() const
{
	int iTotalCulture;
	int iI;

	iTotalCulture = 0;

	for (iI = 0; iI < MAX_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).isEverAlive())
		{
			iTotalCulture += getCultureTimes100((PlayerTypes)iI);
		}
	}

	return iTotalCulture;
}


PlayerTypes CvCity::findHighestCulture() const
{
	PlayerTypes eBestPlayer;
	int iValue;
	int iBestValue;
	int iI;

	iBestValue = 0;
	eBestPlayer = NO_PLAYER;

	for (iI = 0; iI < MAX_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).isEverAlive())
		{
			iValue = getCultureTimes100((PlayerTypes)iI);

			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				eBestPlayer = ((PlayerTypes)iI);
			}
		}
	}

	return eBestPlayer;
}

// K-Mod. The following function defines whether or not the city is allowed to flip to the given player
bool CvCity::canCultureFlip(PlayerTypes eToPlayer) const
{
	if (isBarbarian())
		return true;

	return !GC.getGameINLINE().isOption(GAMEOPTION_NO_CITY_FLIPPING) &&
		(GC.getGameINLINE().isOption(GAMEOPTION_FLIPPING_AFTER_CONQUEST) || getPreviousOwner() == NO_PLAYER || GET_PLAYER(getPreviousOwner()).getTeam() != GET_PLAYER(eToPlayer).getTeam()) &&
		getNumRevolts(eToPlayer) >= GC.getCachedINT(GD_NUM_WARNING_REVOLTS);
}
// K-Mod end

int CvCity::calculateCulturePercent(PlayerTypes eIndex) const
{
	int iTotalCulture;

	iTotalCulture = countTotalCultureTimes100();

	if (iTotalCulture > 0)
	{
		return ((getCultureTimes100(eIndex) * 100) / iTotalCulture);
	}

	return 0;
}


int CvCity::calculateTeamCulturePercent(TeamTypes eIndex) const
{
	int iTeamCulturePercent;
	int iI;

	iTeamCulturePercent = 0;

	for (iI = 0; iI < MAX_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).isEverAlive())
		{
			if (GET_PLAYER((PlayerTypes)iI).getTeam() == eIndex)
			{
				iTeamCulturePercent += calculateCulturePercent((PlayerTypes)iI);
			}
		}
	}

	return iTeamCulturePercent;
}


void CvCity::setCulture(PlayerTypes eIndex, int iNewValue, bool bPlots, bool bUpdatePlotGroups)
{
	setCultureTimes100(eIndex, 100 * iNewValue, bPlots, bUpdatePlotGroups);
}

void CvCity::setCultureTimes100(PlayerTypes eIndex, int iNewValue, bool bPlots, bool bUpdatePlotGroups)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < MAX_PLAYERS, "eIndex expected to be < MAX_PLAYERS");

/*
** K-Mod, 26/sep/10, Karadoc
** fixed so that plots actually get the culture difference
*/
	/* original bts code
	if (getCultureTimes100(eIndex) != iNewValue)
	*/
	int iOldValue = getCultureTimes100(eIndex);

	if (iNewValue != iOldValue)
	{
		m_aiCulture[eIndex] = iNewValue;
		FAssert(getCultureTimes100(eIndex) >= 0);

		updateCultureLevel(bUpdatePlotGroups);

		if (bPlots)
		{
			/* original bts code
			doPlotCulture(true, eIndex, 0);
			*/
			//doPlotCulture(true, eIndex, (iNewValue-iOldValue)/100);
			// MOD - START - RI - Model Plot Culture Loss
			// A decrease is not spread like growth (that ignores what each plot holds and can drive plots negative); plots
			// give back what this city's culture is modelled to have put there - see doPlotCultureLossTimes100
			if (iNewValue < iOldValue)
			{
				doPlotCultureLossTimes100(eIndex, iOldValue, iNewValue);
			}
			else
			// MOD - END - RI - Model Plot Culture Loss
			doPlotCultureTimes100(true, eIndex, (iNewValue-iOldValue), false);
			// note: this function no longer applies free city culture.
			// also, note that if a city's culture is decreased to zero, there will probably still be some residual plot culture around the city
			// this is because the culture level on the way up will be higher than it is on the way down.
		}
	}
/*
** K-Mod end
*/
}


void CvCity::changeCulture(PlayerTypes eIndex, int iChange, bool bPlots, bool bUpdatePlotGroups)
{
	setCultureTimes100(eIndex, (getCultureTimes100(eIndex) + 100  * iChange), bPlots, bUpdatePlotGroups);
}

void CvCity::changeCultureTimes100(PlayerTypes eIndex, int iChange, bool bPlots, bool bUpdatePlotGroups)
{
	setCultureTimes100(eIndex, (getCultureTimes100(eIndex) + iChange), bPlots, bUpdatePlotGroups);
}


int CvCity::getNumRevolts(PlayerTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < MAX_PLAYERS, "eIndex expected to be < MAX_PLAYERS");
	return m_aiNumRevolts[eIndex];
}


void CvCity::changeNumRevolts(PlayerTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < MAX_PLAYERS, "eIndex expected to be < MAX_PLAYERS");
	m_aiNumRevolts[eIndex] = (m_aiNumRevolts[eIndex] + iChange);
	FAssert(getNumRevolts(eIndex) >= 0);
}

int CvCity::getRevoltTestProbability() const
{
	int iBestModifier = 0;

	CLLNode<IDInfo>* pUnitNode = plot()->headUnitNode();
	while (pUnitNode)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = plot()->nextUnitNode(pUnitNode);

		if (pLoopUnit->getRevoltProtection() > iBestModifier)
		{
			iBestModifier = pLoopUnit->getRevoltProtection();
		}
	}
	iBestModifier = range(iBestModifier, 0, 100);

	return ((GC.getCachedINT(GD_REVOLT_TEST_PROB) * (100 - iBestModifier)) / 100);
}

bool CvCity::isEverOwned(PlayerTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < MAX_PLAYERS, "eIndex expected to be < MAX_PLAYERS");
	return m_abEverOwned[eIndex];
}


void CvCity::setEverOwned(PlayerTypes eIndex, bool bNewValue)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < MAX_PLAYERS, "eIndex expected to be < MAX_PLAYERS");
	m_abEverOwned[eIndex] = bNewValue;
}


bool CvCity::isTradeRoute(PlayerTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < MAX_PLAYERS, "eIndex expected to be < MAX_PLAYERS");
	return m_abTradeRoute[eIndex];
}


void CvCity::setTradeRoute(PlayerTypes eIndex, bool bNewValue)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < MAX_PLAYERS, "eIndex expected to be < MAX_PLAYERS");
	if (m_abTradeRoute[eIndex] != bNewValue)
	{
		m_abTradeRoute[eIndex] = bNewValue;
	}
}


bool CvCity::isRevealed(TeamTypes eIndex, bool bDebug) const
{
	if (bDebug && GC.getGameINLINE().isDebugMode())
	{
		return true;
	}
	else
	{
		FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
		FAssertMsg(eIndex < MAX_TEAMS, "eIndex expected to be < MAX_TEAMS");

		return m_abRevealed[eIndex];
	}
}


void CvCity::setRevealed(TeamTypes eIndex, bool bNewValue)
{
	CvPlot* pLoopPlot;
	int iI;

	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex expected to be < MAX_TEAMS");

	if (isRevealed(eIndex, false) != bNewValue)
	{
		m_abRevealed[eIndex] = bNewValue;

		// K-Mod
		if (bNewValue)
			GET_TEAM(eIndex).makeHasSeen(getTeam());
		// K-Mod end

		updateVisibility();

		if (eIndex == GC.getGameINLINE().getActiveTeam())
		{
			for (iI = 0; iI < NUM_CITY_PLOTS; iI++)
			{
				pLoopPlot = getCityIndexPlot(iI);

				if (pLoopPlot != NULL)
				{
					pLoopPlot->updateSymbols();
				}
			}
		}
	}
}


bool CvCity::getEspionageVisibility(TeamTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex expected to be < MAX_TEAMS");

	return m_abEspionageVisibility[eIndex];
}


void CvCity::setEspionageVisibility(TeamTypes eIndex, bool bNewValue, bool bUpdatePlotGroups)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex expected to be < MAX_TEAMS");

	if (getEspionageVisibility(eIndex) != bNewValue)
	{
		plot()->updateSight(false, bUpdatePlotGroups);

		m_abEspionageVisibility[eIndex] = bNewValue;

		plot()->updateSight(true, bUpdatePlotGroups);
	}
}

void CvCity::updateEspionageVisibility(bool bUpdatePlotGroups)
{
	std::vector<EspionageMissionTypes> aMission;
	for (int iMission = 0; iMission < GC.getNumEspionageMissionInfos(); ++iMission)
	{
		if (GC.getEspionageMissionInfo((EspionageMissionTypes)iMission).isPassive() && GC.getEspionageMissionInfo((EspionageMissionTypes)iMission).getVisibilityLevel() > 0)
		{
			aMission.push_back((EspionageMissionTypes)iMission);
		}
	}

	for (int iTeam = 0; iTeam < MAX_CIV_TEAMS; ++iTeam)
	{
		bool bVisibility = false;

		if (iTeam != getTeam())
		{
			if (isRevealed((TeamTypes)iTeam, false))
			{
				for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; ++iPlayer)
				{
					CvPlayer& kPlayer = GET_PLAYER((PlayerTypes)iPlayer);
					if (kPlayer.isAlive() && kPlayer.getTeam() == iTeam)
					{
						for (std::vector<EspionageMissionTypes>::iterator it = aMission.begin(); it != aMission.end(); ++it)
						{
							if (kPlayer.canDoEspionageMission(*it, getOwnerINLINE(), plot(), -1, NULL))
							{
								bVisibility = true;
								break;
							}
						}

						if (bVisibility)
						{
							break;
						}
					}
				}
			}
		}

		setEspionageVisibility((TeamTypes)iTeam, bVisibility, bUpdatePlotGroups);
	}
}

const wchar* CvCity::getNameKey() const
{
	return m_szName;
}


const CvWString CvCity::getName(uint uiForm) const
{
	return gDLL->getObjectText(m_szName, uiForm, true);
}


void CvCity::setName(const wchar* szNewValue, bool bFound)
{
	CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());

	CvWString szName(szNewValue);
	gDLL->stripSpecialCharacters(szName);
	// K-Mod. stripSpecialCharacters apparently doesn't count '%' as a special character
	// however, strings with '%' in them will cause the game to crash. So I'm going to strip them out.
	for (CvWString::iterator it = szName.begin(); it != szName.end(); )
	{
		if (*it == '%')
			it = szName.erase(it);
		else
			++it;
	}
	// K-Mod end

	if (!szName.empty())
	{
		if (kOwner.isCityNameValid(szName, false))
		{
			m_szName = szName;

			setInfoDirty(true);

			if (isCitySelected())
			{
				gDLL->getInterfaceIFace()->setDirty(CityScreen_DIRTY_BIT, true);
			}

			// MOD - START - City Name Preservation
			kOwner.setPlotCityName(plot(), szName);
			// MOD - END - City Name Preservation
		}
		if (bFound)
		{
			doFoundMessage();
		}
	}
}


void CvCity::doFoundMessage()
{
	CvWString szBuffer;

	szBuffer = gDLL->getText("TXT_KEY_MISC_CITY_HAS_BEEN_FOUNDED", getNameKey());
	gDLL->getInterfaceIFace()->addHumanMessage(getOwnerINLINE(), false, -1, szBuffer, ARTFILEMGR.getInterfaceArtInfo("WORLDBUILDER_CITY_EDIT")->getPath(), MESSAGE_TYPE_MAJOR_EVENT, NULL, NO_COLOR, getX_INLINE(), getY_INLINE());

	szBuffer = gDLL->getText("TXT_KEY_MISC_CITY_IS_FOUNDED", getNameKey());
	GC.getGameINLINE().addReplayMessage(REPLAY_MESSAGE_CITY_FOUNDED, getOwnerINLINE(), szBuffer, getX_INLINE(), getY_INLINE(), (ColorTypes)GC.getInfoTypeForString("COLOR_ALT_HIGHLIGHT_TEXT"));
}


// MOD - START - City Messages
void CvCity::updateMessages()
{
	CvWString szBuffer;
	CvWString szTempBuffer;

	// MOD - START - Bonus Converters
	CLLNode<BuildingTypes>* pBonusConverterNode = headBonusConverterNode();

	while (pBonusConverterNode != NULL)
	{
		BuildingTypes eBuilding = pBonusConverterNode->m_data;
		int iChange = getNumActiveBuildingChange(eBuilding);

		if (iChange != 0)
		{
			if (!isObsoleteBuilding(eBuilding) && !isDisabledBuilding(eBuilding))
			{
				CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);
				int iNumBuilding = getNumBuilding(eBuilding);

				FAssert(!plot()->isPlotGroupBonusDisabled());
				CvPlotGroup* pPlotGroup = plot()->getOwnerPlotGroup();
				FAssert(pPlotGroup != NULL);

				CvWString szBonusTempBuffer;
				szBonusTempBuffer.clear();

				if (iChange > 0)
				{
					for (int iConsumedBonusIndex = 0; iConsumedBonusIndex < kBuilding.getNumConsumedBonuses(); iConsumedBonusIndex++)
					{
						BonusTypes eConsumedBonus = (BonusTypes)kBuilding.getConsumedBonusType(iConsumedBonusIndex);
						CvBonusInfo& kConsumedBonus = GC.getBonusInfo(eConsumedBonus);

						if (!szBonusTempBuffer.empty())
						{
							szBonusTempBuffer.append(L" and "); // What about localization?
						}

						szTempBuffer.Format(L"%c%s", kConsumedBonus.getChar(), kConsumedBonus.getDescription());
						szBonusTempBuffer.append(szTempBuffer);
					}

					szBuffer = gDLL->getText("TXT_KEY_BONUS_CONVERTER_ACTIVATED", getNameKey(), kBuilding.getTextKeyWide(), szBonusTempBuffer.GetCString());
					gDLL->getInterfaceIFace()->addHumanMessage(getOwnerINLINE(), false, GC.getCachedINT(GD_EVENT_MESSAGE_TIME), szBuffer, NULL, MESSAGE_TYPE_INFO, GC.getBuildingInfo(eBuilding).getArtInfo()->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_POSITIVE_TEXT"), getX_INLINE(), getY_INLINE(), true, true);
				}
				else
				{
					for (int iConsumedBonusIndex = 0; iConsumedBonusIndex < kBuilding.getNumConsumedBonuses(); iConsumedBonusIndex++)
					{
						BonusTypes eConsumedBonus = (BonusTypes)kBuilding.getConsumedBonusType(iConsumedBonusIndex);
						int iConsumedAmount = kBuilding.getConsumedBonusAmount(iConsumedBonusIndex);
						CvBonusInfo& kConsumedBonus = GC.getBonusInfo(eConsumedBonus);

						// Calculate the number of bonuses available by starting with the number in this city
						int iNumAvailableBonus = getNumBonuses(eConsumedBonus);	// This will be zero if the city has a NoBonus

						// Subtract the number of bonsues already consumed by any instances of this
						// building anywhere in the entire plot group
						iNumAvailableBonus -= pPlotGroup->getNumBonusConverterConsumedBonusesByIndex(eBuilding, iConsumedBonusIndex);

						if ((iConsumedAmount * std::abs(iChange)) > iNumAvailableBonus)
						{
							if (!szBonusTempBuffer.empty())
							{
								szBonusTempBuffer.append(L" and ");
							}

							szTempBuffer.Format(L"%c%s", kConsumedBonus.getChar(), kConsumedBonus.getDescription());
							szBonusTempBuffer.append(szTempBuffer);
						}
					}

					szBuffer = gDLL->getText("TXT_KEY_BONUS_CONVERTER_DEACTIVATED", getNameKey(), kBuilding.getTextKeyWide(), szBonusTempBuffer.GetCString());
					gDLL->getInterfaceIFace()->addHumanMessage(getOwnerINLINE(), false, GC.getCachedINT(GD_EVENT_MESSAGE_TIME), szBuffer, NULL, MESSAGE_TYPE_INFO, kBuilding.getArtInfo()->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_WARNING_TEXT"), getX_INLINE(), getY_INLINE(), true, true);
				}
			}

			setNumActiveBuildingChange(eBuilding, 0);
		}

		pBonusConverterNode = nextBonusConverterNode(pBonusConverterNode);
	}
	// MOD - END - Bonus Converters
}
// MOD - END - City Messages


std::string CvCity::getScriptData() const
{
	return m_szScriptData;
}


void CvCity::setScriptData(std::string szNewValue)
{
	m_szScriptData = szNewValue;
}


int CvCity::getNoBonusCount(BonusTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumBonusInfos(), "eIndex expected to be < GC.getNumBonusInfos()");
	return m_paiNoBonus[eIndex];
}

bool CvCity::isNoBonus(BonusTypes eIndex) const
{
	return (getNoBonusCount(eIndex) > 0);
}

void CvCity::changeNoBonusCount(BonusTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumBonusInfos(), "eIndex expected to be < GC.getNumBonusInfos()");

	if (iChange != 0)
	{
		if (getNumBonuses(eIndex) > 0)
		{
			processBonus(eIndex, -1);
		}

		m_paiNoBonus[eIndex] += iChange;
		FAssert(getNoBonusCount(eIndex) >= 0);

		if (getNumBonuses(eIndex) > 0)
		{
			processBonus(eIndex, 1);
		}

		updateCorporation();

		// MOD - START - Bonus Converters
		updateBonusConvertersConsumingBonus(eIndex);
		// MOD - END - Bonus Converters

		AI_setAssignWorkDirty(true);

		setInfoDirty(true);
	}
}


int CvCity::getFreeBonus(BonusTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumBonusInfos(), "eIndex expected to be < GC.getNumBonusInfos()");
	return m_paiFreeBonus[eIndex];
}


void CvCity::changeFreeBonus(BonusTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumBonusInfos(), "eIndex expected to be < GC.getNumBonusInfos()");

	if (iChange != 0)
	{
		// MOD - START - PlotGroup Bonus Efficiency
/*
		plot()->updatePlotGroupBonus(false);
		m_paiFreeBonus[eIndex] += iChange;
		FAssert(getFreeBonus(eIndex) >= 0);
		plot()->updatePlotGroupBonus(true);
*/

		m_paiFreeBonus[eIndex] += iChange;
		FAssert(getFreeBonus(eIndex) >= 0);

		if (!GET_TEAM(getTeam()).isBonusObsolete(eIndex))
		{
			plot()->changeNumPlotGroupBonuses(eIndex, iChange);
		}
		// MOD - END - PlotGroup Bonus Efficiency
	}
}


// MOD - START - PlotGroup Bonus Efficiency
void CvCity::changeFreeBonus(std::vector<CvBonusAmountChange>& aBonusChanges)
{
	std::vector<CvBonusAmountChange> aNonObsoleteBonusChanges;

	if (aBonusChanges.size() > 0)
	{
		for (std::vector<CvBonusAmountChange>::const_iterator it = aBonusChanges.begin(); it != aBonusChanges.end(); ++it)
		{
			FAssertMsg((*it).m_eBonus >= 0, "eBonus is expected to be non-negative (invalid Index)");
			FAssertMsg((*it).m_eBonus < GC.getNumBonusInfos(), "eBonus is expected to be within maximum bounds (invalid Index)");

			if ((*it).m_iChange != 0)
			{
				m_paiFreeBonus[(*it).m_eBonus] += (*it).m_iChange;
				FAssert(getFreeBonus((*it).m_eBonus) >= 0);

				if (!GET_TEAM(getTeam()).isBonusObsolete((*it).m_eBonus))
				{
					aNonObsoleteBonusChanges.push_back((*it));
				}
			}
		}

		if (aNonObsoleteBonusChanges.size() > 0)
		{
			plot()->changeNumPlotGroupBonuses(aNonObsoleteBonusChanges);
		}
	}
}
// MOD - END - PlotGroup Bonus Efficiency


// MOD - START - Obsolete City Free Bonus
void CvCity::updateFreeBonusDistribution(std::vector<BonusTypes>& aBonuses, bool bAdd)
{
	std::vector<CvBonusAmountChange> aBonusChanges;

	for (std::vector<BonusTypes>::const_iterator iter = aBonuses.begin(); iter != aBonuses.end(); ++iter)
	{
		BonusTypes eBonus = *iter;
		int iAmount = getFreeBonus(eBonus);
		if (iAmount != 0)
		{
			aBonusChanges.push_back(CvBonusAmountChange( eBonus, ((bAdd) ? iAmount : -iAmount) ));
		}
	}

	if (aBonusChanges.size() > 0)
	{
		plot()->changeNumPlotGroupBonuses(aBonusChanges);
	}
}
// MOD - END - Obsolete City Free Bonus


int CvCity::getNumBonuses(BonusTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumBonusInfos(), "eIndex expected to be < GC.getNumBonusInfos()");

	if (isNoBonus(eIndex))
	{
		return 0;
	}

	return m_paiNumBonuses[eIndex] + m_paiNumCorpProducedBonuses[eIndex];
}


bool CvCity::hasBonus(BonusTypes eIndex) const
{
	return (getNumBonuses(eIndex) > 0);
}


void CvCity::changeNumBonuses(BonusTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumBonusInfos(), "eIndex expected to be < GC.getNumBonusInfos()");

	if (iChange != 0)
	{
		bool bOldHasBonus = hasBonus(eIndex);

		m_paiNumBonuses[eIndex] += iChange;

		// MOD - START - PlotGroup Bonus Efficiency
		// Note: The count can go negative if the capital city is exporting a bonus and the plot group is in the middle of recalculation
		//FAssert(m_paiNumBonuses[eIndex] >= 0);
		// MOD - END - PlotGroup Bonus Efficiency

		if (bOldHasBonus != hasBonus(eIndex))
		{
			// MOD - START - Epidemics
			invalidateEpidemicStaticModifier();
			// MOD - END - Epidemics

			if (hasBonus(eIndex))
			{
				processBonus(eIndex, 1);
			}
			else
			{
				processBonus(eIndex, -1);
			}
		}

		if (isCorporationBonus(eIndex))
		{
			updateCorporation();
		}

		// MOD - START - Bonus Converters
		updateBonusConvertersConsumingBonus(eIndex);
		// MOD - END - Bonus Converters
	}
}

int CvCity::getNumCorpProducedBonuses(BonusTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumBonusInfos(), "eIndex expected to be < GC.getNumBonusInfos()");
	return m_paiNumCorpProducedBonuses[eIndex];
}


bool CvCity::isCorporationBonus(BonusTypes eBonus) const
{
	FAssert(eBonus >= 0);
	FAssert(eBonus < GC.getNumBonusInfos());

	for (int iCorp = 0; iCorp < GC.getNumCorporationInfos(); ++iCorp)
	{
		if (GET_PLAYER(getOwnerINLINE()).isActiveCorporation((CorporationTypes)iCorp))
		{
			for (int i = 0; i < GC.getNUM_CORPORATION_PREREQ_BONUSES(); ++i)
			{
				if (NO_BONUS != GC.getCorporationInfo((CorporationTypes)iCorp).getPrereqBonus(i))
				{
					if (GC.getCorporationInfo((CorporationTypes)iCorp).getPrereqBonus(i) == eBonus && isHasCorporation((CorporationTypes)iCorp))
					{
						return true;
					}
				}
			}
		}
	}

	return false;
}

bool CvCity::isActiveCorporation(CorporationTypes eCorporation) const
{
	FAssert(eCorporation >= 0 && eCorporation < GC.getNumCorporationInfos());

	if (!isHasCorporation(eCorporation))
	{
		return false;
	}

	if (!GET_PLAYER(getOwnerINLINE()).isActiveCorporation(eCorporation))
	{
		return false;
	}

	for (int i = 0; i < GC.getNUM_CORPORATION_PREREQ_BONUSES(); ++i)
	{
		BonusTypes eBonus = (BonusTypes)GC.getCorporationInfo(eCorporation).getPrereqBonus(i);

		if (NO_BONUS != eBonus)
		{
			if (getNumBonuses(eBonus) > 0)
			{
				return true;
			}
		}
	}

	return false;
}

int CvCity::getBuildingProduction(BuildingTypes eIndex)	const															 
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumBuildingInfos(), "eIndex expected to be < GC.getNumBuildingInfos()");
	return m_paiBuildingProduction[eIndex];
}


void CvCity::setBuildingProduction(BuildingTypes eIndex, int iNewValue)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumBuildingInfos(), "eIndex expected to be < GC.getNumBuildingInfos()");

	if (getBuildingProduction(eIndex) != iNewValue)
	{
		m_paiBuildingProduction[eIndex] = iNewValue;
		FAssert(getBuildingProduction(eIndex) >= 0);

		if (getTeam() == GC.getGameINLINE().getActiveTeam())
		{
			setInfoDirty(true);
		}

		if ((getOwnerINLINE() == GC.getGameINLINE().getActivePlayer()) && isCitySelected())
		{
			gDLL->getInterfaceIFace()->setDirty(CityScreen_DIRTY_BIT, true);
		}
	}
}


void CvCity::changeBuildingProduction(BuildingTypes eIndex, int iChange)							 
{
	setBuildingProduction(eIndex, (getBuildingProduction(eIndex) + iChange));
}


int CvCity::getBuildingProductionTime(BuildingTypes eIndex)	const															 
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumBuildingInfos(), "eIndex expected to be < GC.getNumBuildingInfos()");
	return m_paiBuildingProductionTime[eIndex];
}


void CvCity::setBuildingProductionTime(BuildingTypes eIndex, int iNewValue)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumBuildingInfos(), "eIndex expected to be < GC.getNumBuildingInfos()");
	m_paiBuildingProductionTime[eIndex] = iNewValue;
	FAssert(getBuildingProductionTime(eIndex) >= 0);
}


void CvCity::changeBuildingProductionTime(BuildingTypes eIndex, int iChange)							 
{
	setBuildingProductionTime(eIndex, (getBuildingProductionTime(eIndex) + iChange));
}


int CvCity::getProjectProduction(ProjectTypes eIndex) const																 
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumProjectInfos(), "eIndex expected to be < GC.getNumProjectInfos()");
	return m_paiProjectProduction[eIndex];
}


void CvCity::setProjectProduction(ProjectTypes eIndex, int iNewValue)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumProjectInfos(), "eIndex expected to be < GC.getNumProjectInfos()");

	if (getProjectProduction(eIndex) != iNewValue)
	{
		m_paiProjectProduction[eIndex] = iNewValue;
		FAssert(getProjectProduction(eIndex) >= 0);

		if (getTeam() == GC.getGameINLINE().getActiveTeam())
		{
			setInfoDirty(true);
		}

		if ((getOwnerINLINE() == GC.getGameINLINE().getActivePlayer()) && isCitySelected())
		{
			gDLL->getInterfaceIFace()->setDirty(CityScreen_DIRTY_BIT, true);
		}
	}
}


void CvCity::changeProjectProduction(ProjectTypes eIndex, int iChange)							 
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumProjectInfos(), "eIndex expected to be < GC.getNumProjectInfos()");
	setProjectProduction(eIndex, (getProjectProduction(eIndex) + iChange));
}


int CvCity::getBuildingOriginalOwner(BuildingTypes eIndex) const															 
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumBuildingInfos(), "eIndex expected to be < GC.getNumBuildingInfos()");
	return m_paiBuildingOriginalOwner[eIndex];
}


int CvCity::getBuildingOriginalTime(BuildingTypes eIndex) const															  
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumBuildingInfos(), "eIndex expected to be < GC.getNumBuildingInfos()");
	return m_paiBuildingOriginalTime[eIndex];
}

// MOD - START - Building Replacement
int CvCity::getBuildingReplacementCount(BuildingTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumBuildingInfos(), "eIndex expected to be < GC.getNumBuildingInfos()");
	return m_paiBuildingReplacementCount[eIndex];
}

bool CvCity::isBuildingReplaced(BuildingTypes eIndex) const
{
	return (getBuildingReplacementCount(eIndex) > 0);
}

void CvCity::changeBuildingReplacementCount(BuildingTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumBuildingInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");

	if (iChange != 0)
	{
		m_paiBuildingReplacementCount[eIndex] += iChange;
		FAssert(getBuildingReplacementCount(eIndex) >= 0);
		updateNumActiveBuilding(eIndex);
	}
}
// MOD - END - Building Replacement


// MOD - START - Building Disablement
int CvCity::getBuildingDisablementCount(BuildingTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumBuildingInfos(), "eIndex expected to be < GC.getNumBuildingInfos()");
	return m_paiBuildingDisablementCount[eIndex];
}

void CvCity::changeBuildingDisablementCount(BuildingTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumBuildingInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");

	if (iChange != 0)
	{
		m_paiBuildingDisablementCount[eIndex] += iChange;
		FAssert(getBuildingDisablementCount(eIndex) >= 0);
		updateNumActiveBuilding(eIndex);
	}
}
// MOD - END - Building Disablement


int CvCity::getUnitProduction(UnitTypes eIndex)	const																			 
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumUnitInfos(), "eIndex expected to be < GC.getNumUnitInfos()");
	return m_paiUnitProduction[eIndex];
}


void CvCity::setUnitProduction(UnitTypes eIndex, int iNewValue)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumUnitInfos(), "eIndex expected to be < GC.getNumUnitInfos()");

	if (getUnitProduction(eIndex) != iNewValue)
	{
		m_paiUnitProduction[eIndex] = iNewValue;
		FAssert(getUnitProduction(eIndex) >= 0);

		if (getTeam() == GC.getGameINLINE().getActiveTeam())
		{
			setInfoDirty(true);
		}

		if ((getOwnerINLINE() == GC.getGameINLINE().getActivePlayer()) && isCitySelected())
		{
			gDLL->getInterfaceIFace()->setDirty(CityScreen_DIRTY_BIT, true);
		}
	}
}


void CvCity::changeUnitProduction(UnitTypes eIndex, int iChange)											 
{
	setUnitProduction(eIndex, (getUnitProduction(eIndex) + iChange));
}


int CvCity::getUnitProductionTime(UnitTypes eIndex)	const																			 
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumUnitInfos(), "eIndex expected to be < GC.getNumUnitInfos()");
	return m_paiUnitProductionTime[eIndex];
}


void CvCity::setUnitProductionTime(UnitTypes eIndex, int iNewValue)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumUnitInfos(), "eIndex expected to be < GC.getNumUnitInfos()");
	m_paiUnitProductionTime[eIndex] = iNewValue;
	FAssert(getUnitProductionTime(eIndex) >= 0);
}


void CvCity::changeUnitProductionTime(UnitTypes eIndex, int iChange)											 
{
	setUnitProductionTime(eIndex, (getUnitProductionTime(eIndex) + iChange));
}


int CvCity::getGreatPeopleUnitRate(UnitTypes eIndex) const																 
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumUnitInfos(), "eIndex expected to be < GC.getNumUnitInfos()");
	return m_paiGreatPeopleUnitRate[eIndex];
}


void CvCity::setGreatPeopleUnitRate(UnitTypes eIndex, int iNewValue)										 
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumUnitInfos(), "eIndex expected to be < GC.getNumUnitInfos()");
	if (GC.getGameINLINE().isOption(GAMEOPTION_NO_ESPIONAGE) && GC.getUnitInfo(eIndex).getEspionagePoints() > 0)
	{
		return;
	}

	m_paiGreatPeopleUnitRate[eIndex] = iNewValue;
	FAssert(getGreatPeopleUnitRate(eIndex) >= 0);
}


void CvCity::changeGreatPeopleUnitRate(UnitTypes eIndex, int iChange)									 
{
	setGreatPeopleUnitRate(eIndex, (getGreatPeopleUnitRate(eIndex) + iChange));
}


int CvCity::getGreatPeopleUnitProgress(UnitTypes eIndex) const														 
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumUnitInfos(), "eIndex expected to be < GC.getNumUnitInfos()");
	return m_paiGreatPeopleUnitProgress[eIndex];
}


void CvCity::setGreatPeopleUnitProgress(UnitTypes eIndex, int iNewValue)							 
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumUnitInfos(), "eIndex expected to be < GC.getNumUnitInfos()");
	m_paiGreatPeopleUnitProgress[eIndex] = iNewValue;
	FAssert(getGreatPeopleUnitProgress(eIndex) >= 0);
}


void CvCity::changeGreatPeopleUnitProgress(UnitTypes eIndex, int iChange)							 
{
	setGreatPeopleUnitProgress(eIndex, (getGreatPeopleUnitProgress(eIndex) + iChange));
}


int CvCity::getSpecialistCount(SpecialistTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumSpecialistInfos(), "eIndex expected to be < GC.getNumSpecialistInfos()");
	return m_paiSpecialistCount[eIndex];
}


void CvCity::setSpecialistCount(SpecialistTypes eIndex, int iNewValue)
{
	int iOldValue;

	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumSpecialistInfos(), "eIndex expected to be < GC.getNumSpecialistInfos()");

	iOldValue = getSpecialistCount(eIndex);

	if (iOldValue != iNewValue)
	{
		m_paiSpecialistCount[eIndex] = iNewValue;
		FAssert(getSpecialistCount(eIndex) >= 0);

		changeSpecialistPopulation(iNewValue - iOldValue);
		processSpecialist(eIndex, (iNewValue - iOldValue));

		if (isCitySelected())
		{
			gDLL->getInterfaceIFace()->setDirty(CitizenButtons_DIRTY_BIT, true);
		}
	}
}


void CvCity::changeSpecialistCount(SpecialistTypes eIndex, int iChange)
{
	setSpecialistCount(eIndex, (getSpecialistCount(eIndex) + iChange));
}


void CvCity::alterSpecialistCount(SpecialistTypes eIndex, int iChange)
{
	int iI;

	if (iChange != 0)
	{
		if (isCitizensAutomated())
		{
			if ((getForceSpecialistCount(eIndex) + iChange) < 0)
			{
				setCitizensAutomated(false);
			}
		}

		if (isCitizensAutomated())
		{
			changeForceSpecialistCount(eIndex, iChange);
		}
		//else // (K-Mod. Without the following block, extra care is needed inside AI_assignWorkingPlots.)
		{
			if (iChange > 0)
			{
				for (iI = 0; iI < iChange; iI++)
				{
					if ((extraPopulation() > 0) || AI_removeWorstCitizen(eIndex))
					{
						if (isSpecialistValid(eIndex, 1))
						{
							changeSpecialistCount(eIndex, 1);
						}
					}
				}
			}
			else
			{
				for (iI = 0; iI < -(iChange); iI++)
				{
					if (getSpecialistCount(eIndex) > 0)
					{
						changeSpecialistCount(eIndex, -1);

						if ((eIndex != GC.getCachedINT(GD_DEFAULT_SPECIALIST)) && (GC.getCachedINT(GD_DEFAULT_SPECIALIST) != NO_SPECIALIST))
						{
							changeSpecialistCount(((SpecialistTypes)GC.getCachedINT(GD_DEFAULT_SPECIALIST)), 1);
						}
						else if (extraFreeSpecialists() > 0)
						{
							AI_addBestCitizen(false, true);
						}
						else
						{
							int iNumCanWorkPlots = 0;
							for (int iI = 0; iI < NUM_CITY_PLOTS; iI++)
							{
								if (iI != CITY_HOME_PLOT)
								{
									if (!isWorkingPlot(iI))
									{
										CvPlot* pLoopPlot = getCityIndexPlot(iI);

										if (pLoopPlot != NULL)
										{
											if (canWork(pLoopPlot))
											{
												++iNumCanWorkPlots;
											}
										}
									}
								}
							}

							if (iNumCanWorkPlots > 0)
							{
								AI_addBestCitizen(true, false);
							}
							else
							{
								AI_addBestCitizen(false, true);
							}
						}
					}
				}
			}
		}
	}
}


int CvCity::getMaxSpecialistCount(SpecialistTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumSpecialistInfos(), "eIndex expected to be < GC.getNumSpecialistInfos()");
	return m_paiMaxSpecialistCount[eIndex];
}


bool CvCity::isSpecialistValid(SpecialistTypes eIndex, int iExtra) const
{
	return (((getSpecialistCount(eIndex) + iExtra) <= getMaxSpecialistCount(eIndex)) || GET_PLAYER(getOwnerINLINE()).isSpecialistValid(eIndex) || (eIndex == GC.getCachedINT(GD_DEFAULT_SPECIALIST)));
}


void CvCity::changeMaxSpecialistCount(SpecialistTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumSpecialistInfos(), "eIndex expected to be < GC.getNumSpecialistInfos()");

	if (iChange != 0)
	{
		m_paiMaxSpecialistCount[eIndex] = std::max(0, (m_paiMaxSpecialistCount[eIndex] + iChange));

		AI_setAssignWorkDirty(true);
	}
}


int CvCity::getForceSpecialistCount(SpecialistTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumSpecialistInfos(), "eIndex expected to be < GC.getNumSpecialistInfos()");
	return m_paiForceSpecialistCount[eIndex];
}


bool CvCity::isSpecialistForced() const
{
	int iI;

	for (iI = 0; iI < GC.getNumSpecialistInfos(); iI++)
	{
		if (getForceSpecialistCount((SpecialistTypes)iI) > 0)
		{
			return true;
		}
	}

	return false;
}


void CvCity::setForceSpecialistCount(SpecialistTypes eIndex, int iNewValue)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumSpecialistInfos(), "eIndex expected to be < GC.getNumSpecialistInfos()");

	if (getForceSpecialistCount(eIndex) != iNewValue)
	{
		m_paiForceSpecialistCount[eIndex] = std::max(0, iNewValue);

		if (isCitySelected())
		{
			gDLL->getInterfaceIFace()->setDirty(Help_DIRTY_BIT, true);
		}

		AI_setAssignWorkDirty(true);
	}
}


void CvCity::changeForceSpecialistCount(SpecialistTypes eIndex, int iChange)
{
	setForceSpecialistCount(eIndex, (getForceSpecialistCount(eIndex) + iChange));
}


int CvCity::getFreeSpecialistCount(SpecialistTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumSpecialistInfos(), "eIndex expected to be < GC.getNumSpecialistInfos()");
	return m_paiFreeSpecialistCount[eIndex];
}

int CvCity::getAddedFreeSpecialistCount(SpecialistTypes eIndex) const
{
	int iNumAddedSpecialists = getFreeSpecialistCount(eIndex);

	// TODO: Optimize this by splitting the counters?
	for (int iJ = 0; iJ < GC.getNumBuildingInfos(); ++iJ)
	{
		CvBuildingInfo& kBuilding = GC.getBuildingInfo((BuildingTypes)iJ);
		if (kBuilding.getFreeSpecialistCount(eIndex) > 0)
		{
			iNumAddedSpecialists -= getNumActiveBuilding((BuildingTypes)iJ) * kBuilding.getFreeSpecialistCount(eIndex);
		}
	}

	FAssert(iNumAddedSpecialists >= 0);
	return std::max(0, iNumAddedSpecialists);
}

void CvCity::setFreeSpecialistCount(SpecialistTypes eIndex, int iNewValue)
{
	int iOldValue;

	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumSpecialistInfos(), "eIndex expected to be < GC.getNumSpecialistInfos()");

	iOldValue = getFreeSpecialistCount(eIndex);

	if (iOldValue != iNewValue)
	{
		m_paiFreeSpecialistCount[eIndex] = iNewValue;
		FAssert(getFreeSpecialistCount(eIndex) >= 0);

		changeNumGreatPeople(iNewValue - iOldValue);
		processSpecialist(eIndex, (iNewValue - iOldValue));

		if (isCitySelected())
		{
			gDLL->getInterfaceIFace()->setDirty(CitizenButtons_DIRTY_BIT, true);
		}
	}
}

void CvCity::changeFreeSpecialistCount(SpecialistTypes eIndex, int iChange)
{
	setFreeSpecialistCount(eIndex, (getFreeSpecialistCount(eIndex) + iChange));
}

int CvCity::getImprovementFreeSpecialists(ImprovementTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumImprovementInfos(), "eIndex expected to be < GC.getNumImprovementInfos()");
	return m_paiImprovementFreeSpecialists[eIndex];
}

void CvCity::changeImprovementFreeSpecialists(ImprovementTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumImprovementInfos(), "eIndex expected to be < GC.getNumImprovementInfos()");

	if (iChange != 0)
	{
		m_paiImprovementFreeSpecialists[eIndex] = std::max(0, (m_paiImprovementFreeSpecialists[eIndex] + iChange));
	}
}

int CvCity::getReligionInfluence(ReligionTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumReligionInfos(), "eIndex expected to be < GC.getNumReligionInfos()");
	return m_paiReligionInfluence[eIndex];
}


void CvCity::changeReligionInfluence(ReligionTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumReligionInfos(), "eIndex expected to be < GC.getNumReligionInfos()");
	m_paiReligionInfluence[eIndex] = (m_paiReligionInfluence[eIndex] + iChange);
	FAssert(getReligionInfluence(eIndex) >= 0);
}


int CvCity::getCurrentStateReligionHappiness() const
{
	if (GET_PLAYER(getOwnerINLINE()).getStateReligion() != NO_RELIGION)
	{
		return getStateReligionHappiness(GET_PLAYER(getOwnerINLINE()).getStateReligion());
	}

	return 0;
}


int CvCity::getStateReligionHappiness(ReligionTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumReligionInfos(), "eIndex expected to be < GC.getNumReligionInfos()");
	return m_paiStateReligionHappiness[eIndex];
}


void CvCity::changeStateReligionHappiness(ReligionTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumReligionInfos(), "eIndex expected to be < GC.getNumReligionInfos()");

	if (iChange != 0)
	{
		m_paiStateReligionHappiness[eIndex] = (m_paiStateReligionHappiness[eIndex] + iChange);

		AI_setAssignWorkDirty(true);
	}
}


int CvCity::getUnitCombatFreeExperience(UnitCombatTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumUnitCombatInfos(), "eIndex expected to be < GC.getNumUnitCombatInfos()");
	return m_paiUnitCombatFreeExperience[eIndex];
}


void CvCity::changeUnitCombatFreeExperience(UnitCombatTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumUnitCombatInfos(), "eIndex expected to be < GC.getNumUnitCombatInfos()");
	m_paiUnitCombatFreeExperience[eIndex] = (m_paiUnitCombatFreeExperience[eIndex] + iChange);
	FAssert(getUnitCombatFreeExperience(eIndex) >= 0);
}


int CvCity::getFreePromotionCount(PromotionTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumPromotionInfos(), "eIndex expected to be < GC.getNumPromotionInfos()");
	return m_paiFreePromotionCount[eIndex];
}


bool CvCity::isFreePromotion(PromotionTypes eIndex) const
{
	return (getFreePromotionCount(eIndex) > 0);
}


void CvCity::changeFreePromotionCount(PromotionTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumPromotionInfos(), "eIndex expected to be < GC.getNumPromotionInfos()");
	m_paiFreePromotionCount[eIndex] = (m_paiFreePromotionCount[eIndex] + iChange);
	FAssert(getFreePromotionCount(eIndex) >= 0);
}

// MOD - START - Defense Modifiers
int CvCity::getUnitCombatDefenseModifier(UnitCombatTypes eIndex) const
{
	FASSERT_BOUNDS(0, GC.getNumUnitCombatInfos(), eIndex, "CvCity::getUnitCombatDefenseModifier");
	return m_paiUnitCombatDefenseModifier[eIndex];
}

void CvCity::changeUnitCombatDefenseModifier(UnitCombatTypes eIndex, int iChange)
{
	FASSERT_BOUNDS(0, GC.getNumUnitCombatInfos(), eIndex, "CvCity::changeUnitCombatDefenseModifier");
	m_paiUnitCombatDefenseModifier[eIndex] = (m_paiUnitCombatDefenseModifier[eIndex] + iChange);
}

int CvCity::getUnitClassDefenseModifier(UnitClassTypes eIndex) const
{
	FASSERT_BOUNDS(0, GC.getNumUnitClassInfos(), eIndex, "CvCity::getUnitClassDefenseModifier");
	return m_paiUnitClassDefenseModifier[eIndex];
}

void CvCity::changeUnitClassDefenseModifier(UnitClassTypes eIndex, int iChange)
{
	FASSERT_BOUNDS(0, GC.getNumUnitClassInfos(), eIndex, "CvCity::changeUnitClassDefenseModifier");
	m_paiUnitClassDefenseModifier[eIndex] = (m_paiUnitClassDefenseModifier[eIndex] + iChange);
}
// MOD - END - Defense Modifiers

// MOD - START - Building Heal Rate
int CvCity::getDomainHealRate(DomainTypes eIndex) const
{
	FASSERT_BOUNDS(0, NUM_DOMAIN_TYPES, eIndex, "CvCity::getDomainHealRate");
	return m_piDomainHealRate[eIndex];
}

void CvCity::changeDomainHealRate(DomainTypes eIndex, int iChange)
{
	FASSERT_BOUNDS(0, NUM_DOMAIN_TYPES, eIndex, "CvCity::changeDomainHealRate");
	m_piDomainHealRate[eIndex] = (m_piDomainHealRate[eIndex] + iChange);
	FAssert(m_piDomainHealRate[eIndex] >= 0);
}

int CvCity::getUnitClassHealRate(UnitClassTypes eIndex) const
{
	FASSERT_BOUNDS(0, GC.getNumUnitClassInfos(), eIndex, "CvCity::getUnitClassHealRate");
	return m_piUnitClassHealRate[eIndex];
}

void CvCity::changeUnitClassHealRate(UnitClassTypes eIndex, int iChange)
{
	FASSERT_BOUNDS(0, GC.getNumUnitClassInfos(), eIndex, "CvCity::changeUnitClassHealRate");
	m_piUnitClassHealRate[eIndex] = (m_piUnitClassHealRate[eIndex] + iChange);
	FAssert(m_piUnitClassHealRate[eIndex] >= 0);
}

int CvCity::getUnitCombatHealRate(UnitCombatTypes eIndex) const
{
	FASSERT_BOUNDS(0, GC.getNumUnitCombatInfos(), eIndex, "CvCity::getUnitCombatHealRate");
	return m_piUnitCombatHealRate[eIndex];
}

void CvCity::changeUnitCombatHealRate(UnitCombatTypes eIndex, int iChange)
{
	FASSERT_BOUNDS(0, GC.getNumUnitCombatInfos(), eIndex, "CvCity::changeUnitCombatHealRate");
	m_piUnitCombatHealRate[eIndex] = (m_piUnitCombatHealRate[eIndex] + iChange);
	FAssert(m_piUnitCombatHealRate[eIndex] >= 0);
}
// MOD - END - Building Heal Rate


int CvCity::getSpecialistFreeExperience() const
{
	return m_iSpecialistFreeExperience;
}


void CvCity::changeSpecialistFreeExperience(int iChange)
{
	m_iSpecialistFreeExperience += iChange;
	FAssert(m_iSpecialistFreeExperience >= 0);
}


int CvCity::getEspionageDefenseModifier() const
{
	return m_iEspionageDefenseModifier;
}


void CvCity::changeEspionageDefenseModifier(int iChange)
{
	if (0 != iChange)
	{
		m_iEspionageDefenseModifier += iChange;
	}
}


// MOD - START - Fresh Water Aquifers
int CvCity::getFreshWaterSourceCount() const
{
	return m_iFreshWaterSourceCount;
}


bool CvCity::isFreshWaterSource() const
{
	return (getFreshWaterSourceCount() > 0);
}


void CvCity::changeFreshWaterSourceCount(int iChange)
{
	bool bOldFreshWaterSource;

	if (iChange != 0)
	{
		bOldFreshWaterSource = isFreshWaterSource();

		m_iFreshWaterSourceCount = (m_iFreshWaterSourceCount + iChange);
		FAssert(getFreshWaterSourceCount() >= 0);

		if (bOldFreshWaterSource != isFreshWaterSource())
		{
			// MOD - START - Fresh Water Aquifer Irrigation Fix
			// Update adjacent potential irrigation plots first so that farms next to
			// this fresh water source initiate their own flood fills, propagating the
			// irrigation chain past the first ring (mirrors CvMap::updateIrrigated
			// on tech research and setImprovementType on the rebuild workaround).
			for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
			{
				CvPlot* pAdjacentPlot = plotDirection(getX_INLINE(), getY_INLINE(), ((DirectionTypes)iI));
				if (pAdjacentPlot != NULL && pAdjacentPlot->isPotentialIrrigation())
				{
					pAdjacentPlot->updateIrrigated();
				}
			}
			// MOD - END - Fresh Water Aquifer Irrigation Fix
			plot()->updateIrrigated();
			updateFreshWaterHealth();

			GET_PLAYER(getOwnerINLINE()).invalidateYieldRankCache();

			updateCommerce();

			if (getTeam() == GC.getGameINLINE().getActiveTeam())
			{
				setInfoDirty(true);
			}
		}
	}
}
// MOD - END - Fresh Water Aquifers


// MOD - START - Epidemics
// Epidemic system by Mexico
int CvCity::getEpidemicTurns() const
{
	return m_iEpidemicTurns;
}


bool CvCity::isEpidemic() const
{
	return (getEpidemicTurns() > 0);
}


bool CvCity::isImmune() const
{
	return (getEpidemicTurns() < 0);
}


void CvCity::setEpidemicTurns(int iNewValue)
{
	m_iEpidemicTurns = iNewValue;
}


void CvCity::changeEpidemicTurns(int iChange)
{
	if (0 != iChange)
	{
		setEpidemicTurns(getEpidemicTurns() + iChange);
	}
}


int CvCity::getEpidemicProbabilityPercent(int iExtra, bool bNoFloor) const
{
	return ((getEpidemicProbability(iExtra, bNoFloor) * 100) / GC.getEPIDEMIC_RAND_BASE());
}


int CvCity::getEpidemicProbability(int iExtra, bool bNoFloor) const
{
	CvCity* pLoopCity;
	int iProbability;

	// Check for immunity
	if (isImmune())
	{
		return 0;
	}

	// Check for minimum turns
	if (isEpidemic() && (GC.getEPIDEMIC_MIN_TURNS() != -1) && (getEpidemicTurns() < GC.getEPIDEMIC_MIN_TURNS()))
	{
		return (GC.getEPIDEMIC_RAND_BASE());
	}

	// Check for maximum turns
	if (isEpidemic() && (GC.getEPIDEMIC_MAX_TURNS() != -1) && (getEpidemicTurns() >= GC.getEPIDEMIC_MAX_TURNS()))
	{
		return 0;
	}

	CvHandicapInfo& kHandicap = GC.getHandicapInfo(getHandicapType());

	// Base
	//iProbability = GC.getDefineINT("EPIDEMIC_BASE_RATE");
	iProbability = kHandicap.getEpidemicBaseRate();

	// Population
	//iProbability += GC.getDefineINT("EPIDEMIC_POPULATION_RATE") * getPopulation();
	int iPopulation = kHandicap.getEpidemicPopulationRate() * (getPopulation() + iExtra) * (100 + getEpidemicPopulationModifier()) / 100;
	// Round to the nearest whole displayed point (always >= 0) so the result stays integral
	iPopulation = ((iPopulation + 5) / 10) * 10;
	iProbability += iPopulation;

	// Unhealthiness
	// We must negate this, because healthRate returns negative points
	//iProbability += (-(healthRate(false,0))) * GC.getDefineINT("EPIDEMIC_UNHEALTH_RATE");
	iProbability += (-(healthRate(false,0))) * kHandicap.getEpidemicUnhealthRate();

	// Buildings/wonders, nearby features and improvements, bonuses (cached)
	iProbability += getEpidemicStaticModifier();

	// Player global modifier (trait/projects/tech/civic/wonder)
	iProbability += GET_PLAYER(getOwnerINLINE()).getGlobalEpidemicModifier();

	// Team global modifier (projects)
	iProbability += GET_TEAM(getTeam()).getGlobalEpidemicModifier();

	// Trade routes with infected cities
	int iMaxTradeRoutes = GC.getMAX_TRADE_ROUTES();
	for (int iI = 0; iI < iMaxTradeRoutes; iI++)
	{
		pLoopCity = getTradeCity(iI);
		if (pLoopCity != NULL)
		{
			if(pLoopCity->isEpidemic())
			{
				//iProbability += GC.getDefineINT("EPIDEMIC_TRADE_RATE");
				if (pLoopCity->getOwnerINLINE() == getOwnerINLINE())
				{
					iProbability += kHandicap.getEpidemicTradeRouteRate() / 2;
				}
				else
				{
					iProbability += kHandicap.getEpidemicTradeRouteRate();
				}
			}
		}
	}

	// Number of turns
	if (isEpidemic())
	{
		if ( getEpidemicTurns() <  GC.getEPIDEMIC_TURN_IMMUNE())
		{
			iProbability += GC.getEPIDEMIC_TURN_RATE_SPREAD();
		}
		else
		{
			iProbability -= GC.getEPIDEMIC_TURN_RATE_IMMUNIZE();
		}
	}

	// Limits
	iProbability = std::min(iProbability, GC.getEPIDEMIC_MAX_CHANCE());
	if (!bNoFloor)
	{
		iProbability = std::max(iProbability, GC.getEPIDEMIC_MIN_CHANCE());		
	}

	return iProbability;
}


// The component of the epidemic probability that only changes on discrete events
// (building activation, nearby feature/improvement changes, bonus connections).
// Recomputed lazily after invalidateEpidemicStaticModifier().
int CvCity::getEpidemicStaticModifier() const
{
	if (!m_bEpidemicStaticModifierValid)
	{
		int iModifier = 0;

		// Buildings/wonders
		for (int iI = 0; iI < GC.getNumBuildingClassInfos(); iI++)
		{
			BuildingTypes eLoopBuilding = ((BuildingTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(iI)));
			if (eLoopBuilding != NO_BUILDING)
			{
				iModifier += getNumActiveBuilding(eLoopBuilding) * GC.getBuildingInfo(eLoopBuilding).getEpidemicModifier();
			}
		}

		// MOD - START - RI - Antimalarial Drugs
		bool bNoMalarialEpidemic = GET_TEAM(getTeam()).isNoMalarialEpidemic();
		// MOD - END - RI - Antimalarial Drugs

		// Nearby features and improvements
		for (int iI = 0; iI < NUM_CITY_PLOTS; iI++)
		{
			CvPlot* pLoopPlot = getCityIndexPlot(iI);

			if (pLoopPlot != NULL)
			{
				FeatureTypes eFeature = pLoopPlot->getFeatureType();
				// MOD - START - RI - Antimalarial Drugs
				if (eFeature != NO_FEATURE && !(bNoMalarialEpidemic && GC.getFeatureInfo(eFeature).isMalarial()))
				// MOD - END - RI - Antimalarial Drugs
				{
					iModifier += GC.getFeatureInfo(eFeature).getEpidemicModifier();
				}

				ImprovementTypes eImprovement = pLoopPlot->getImprovementType();
				if (eImprovement != NO_IMPROVEMENT)
				{
					iModifier += GC.getImprovementInfo(eImprovement).getEpidemicModifier();
				}
			}
		}

		// Bonuses
		for (int iI = 0; iI < GC.getNumBonusInfos(); iI++)
		{
			if (hasBonus((BonusTypes)iI))
			{
				iModifier += getBonusEpidemicModifier((BonusTypes)iI);
			}
		}

		m_iEpidemicStaticModifier = iModifier;
		m_bEpidemicStaticModifierValid = true;
	}

	return m_iEpidemicStaticModifier;
}


void CvCity::invalidateEpidemicStaticModifier()
{
	m_bEpidemicStaticModifierValid = false;
}
// MOD - END - Epidemics


// MOD - START - City Growth Limits
bool CvCity::isGrowthAllowed() const
{
	if (AI_isEmphasizeAvoidGrowth())
	{
		return false;
	}

	const CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());

	EraTypes eCurrentEra = kOwner.getCurrentEra();
	EraTypes eResearchEra = GET_TEAM(getTeam()).getCurrentResearchEra();

	if (AI_isEmphasizeAvoidUnhappy())
	{
		int iGrowthHappinessLevel = happyLevel() - unhappyLevel(1);
		if (iGrowthHappinessLevel < 0)
		{
			return false;
		}

		// MOD - START - Era Effects
		if (eResearchEra != NO_ERA && eResearchEra > eCurrentEra)
		{
			iGrowthHappinessLevel += GC.getEraInfo(eResearchEra).getDiscoverHappiness();
			if (iGrowthHappinessLevel < 0)
			{
				return false;
			}
		}
		// MOD - END - Era Effects
	}

	if (AI_isEmphasizeAvoidUnhealth())
	{
		int iGrowthHealthLevel = goodHealth() - badHealth(false, 1);
		if (iGrowthHealthLevel < 0)
		{
			return false;
		}

		// MOD - START - Era Effects
		if (eResearchEra != NO_ERA && eResearchEra > eCurrentEra)
		{
			iGrowthHealthLevel += GC.getEraInfo(eResearchEra).getDiscoverHealth();
			if (iGrowthHealthLevel < 0)
			{
				return false;
			}
		}
		// MOD - END - Era Effects
	}

	if (AI_isEmphasizeAvoidEpidemics())
	{
		int iGrowthEpidemicPercent = getEpidemicProbabilityPercent(1);
		if (iGrowthEpidemicPercent > kOwner.getAcceptableEpidemicPercent())
		{
			return false;
		}
	}

	return true;
}
// MOD - END - City Growth Limits


bool CvCity::isWorkingPlot(int iIndex) const
{
	FAssertMsg(iIndex >= 0, "iIndex expected to be >= 0");
	FAssertMsg(iIndex < NUM_CITY_PLOTS, "iIndex expected to be < NUM_CITY_PLOTS");

	return m_pabWorkingPlot[iIndex];
}


bool CvCity::isWorkingPlot(const CvPlot* pPlot) const
{
	int iIndex;

	iIndex = getCityPlotIndex(pPlot);

	if (iIndex != -1)
	{
		return isWorkingPlot(iIndex);
	}

	return false;
}


void CvCity::setWorkingPlot(int iIndex, bool bNewValue)
{
	CvPlot* pPlot;
	int iI;

	FAssertMsg(iIndex >= 0, "iIndex expected to be >= 0");
	FAssertMsg(iIndex < NUM_CITY_PLOTS, "iIndex expected to be < NUM_CITY_PLOTS");

	if (isWorkingPlot(iIndex) != bNewValue)
	{
		m_pabWorkingPlot[iIndex] = bNewValue;

		pPlot = getCityIndexPlot(iIndex);

		if (pPlot != NULL)
		{
			FAssertMsg(pPlot->getWorkingCity() == this, "WorkingCity is expected to be this");

			if (isWorkingPlot(iIndex))
			{
				if (iIndex != CITY_HOME_PLOT)
				{
					changeWorkingPopulation(1);
				}

				for (iI = 0; iI < NUM_YIELD_TYPES; iI++)
				{
					// MOD - START - Negative Yield Acceptance
					//changeBaseYieldRate(((YieldTypes)iI), pPlot->getYield((YieldTypes)iI));
					changeActualBaseYieldRate(((YieldTypes)iI), pPlot->getYield((YieldTypes)iI));
					// MOD - END - Negative Yield Acceptance
				}

				// update plot builder special case where a plot is being worked but is (a) unimproved  or (b) un-bonus'ed
				pPlot->updatePlotBuilder();
			}
			else
			{
				if (iIndex != CITY_HOME_PLOT)
				{
					changeWorkingPopulation(-1);
				}

				for (iI = 0; iI < NUM_YIELD_TYPES; iI++)
				{
					// MOD - START - Negative Yield Acceptance
					//changeBaseYieldRate(((YieldTypes)iI), -(pPlot->getYield((YieldTypes)iI)));
					changeActualBaseYieldRate(((YieldTypes)iI), -(pPlot->getYield((YieldTypes)iI)));
					// MOD - END - Negative Yield Acceptance
				}
			}

			if ((getTeam() == GC.getGameINLINE().getActiveTeam()) || GC.getGameINLINE().isDebugMode())
			{
				pPlot->updateSymbolDisplay();
			}
		}

		if (isCitySelected())
		{
			gDLL->getInterfaceIFace()->setDirty(InfoPane_DIRTY_BIT, true );
			gDLL->getInterfaceIFace()->setDirty(CityScreen_DIRTY_BIT, true);
			gDLL->getInterfaceIFace()->setDirty(ColoredPlots_DIRTY_BIT, true);
		}
	}
}


void CvCity::setWorkingPlot(CvPlot* pPlot, bool bNewValue)
{
	setWorkingPlot(getCityPlotIndex(pPlot), bNewValue);
}


void CvCity::alterWorkingPlot(int iIndex)
{
	CvPlot* pPlot;

	FAssertMsg(iIndex >= 0, "iIndex expected to be >= 0");
	FAssertMsg(iIndex < NUM_CITY_PLOTS, "iIndex expected to be < NUM_CITY_PLOTS");

	if (iIndex == CITY_HOME_PLOT)
	{
		setCitizensAutomated(true);
	}
	else
	{
		pPlot = getCityIndexPlot(iIndex);

		if (pPlot != NULL)
		{
			if (canWork(pPlot))
			{
				setCitizensAutomated(false);

				if (isWorkingPlot(iIndex))
				{
					setWorkingPlot(iIndex, false);

					if (GC.getCachedINT(GD_DEFAULT_SPECIALIST) != NO_SPECIALIST)
					{
						changeSpecialistCount(((SpecialistTypes)GC.getCachedINT(GD_DEFAULT_SPECIALIST)), 1);
					}
					else
					{
						AI_addBestCitizen(false, true);
					}
				}
				else
				{
					if ((extraPopulation() > 0) || AI_removeWorstCitizen())
					{
						setWorkingPlot(iIndex, true);
					}
				}
			}
			else if (pPlot->getOwnerINLINE() == getOwnerINLINE())
			{
				pPlot->setWorkingCityOverride(this);
			}
		}
	}
}


int CvCity::getNumRealBuilding(BuildingTypes eIndex) const									 
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumBuildingInfos(), "eIndex expected to be < GC.getNumBuildingInfos()");
	return m_paiNumRealBuilding[eIndex];
}


void CvCity::setNumRealBuilding(BuildingTypes eIndex, int iNewValue)
{
	setNumRealBuildingTimed(eIndex, iNewValue, true, getOwnerINLINE(), GC.getGameINLINE().getGameTurnYear());
}


void CvCity::setNumRealBuildingTimed(BuildingTypes eIndex, int iNewValue, bool bFirst, PlayerTypes eOriginalOwner, int iOriginalTime)
{
	CvCity* pLoopCity;
	CvWString szBuffer;
	int iOldNumBuilding;
	int iChangeNumRealBuilding;
	int iLoop;
	int iI;

	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumBuildingInfos(), "eIndex expected to be < GC.getNumBuildingInfos()");

	iChangeNumRealBuilding = iNewValue - getNumRealBuilding(eIndex);

	if (iChangeNumRealBuilding != 0)
	{
		iOldNumBuilding = getNumBuilding(eIndex);

		m_paiNumRealBuilding[eIndex] = iNewValue;

		if (getNumRealBuilding(eIndex) > 0)
		{
			m_paiBuildingOriginalOwner[eIndex] = eOriginalOwner;
			m_paiBuildingOriginalTime[eIndex] = iOriginalTime;
			m_paiBuildingOriginalTurn[eIndex] = GC.getGameINLINE().getGameTurn();
		}
		else
		{
			m_paiBuildingOriginalOwner[eIndex] = NO_PLAYER;
			m_paiBuildingOriginalTime[eIndex] = MIN_INT;
			m_paiBuildingOriginalTurn[eIndex] = 0;
		}

		if (iOldNumBuilding != getNumBuilding(eIndex))
		{
			if (getNumRealBuilding(eIndex) > 0)
			{
				if (GC.getBuildingInfo(eIndex).isStateReligion())
				{
					for (iI = 0; iI < GC.getNumVoteSourceInfos(); ++iI)
					{
						if (GC.getBuildingInfo(eIndex).getVoteSourceType() == (VoteSourceTypes)iI)
						{
							if (GC.getGameINLINE().getVoteSourceReligion((VoteSourceTypes)iI) == NO_RELIGION)
							{
								FAssert(GET_PLAYER(getOwnerINLINE()).getStateReligion() != NO_RELIGION);
								GC.getGameINLINE().setVoteSourceReligion((VoteSourceTypes)iI, GET_PLAYER(getOwnerINLINE()).getStateReligion(), true);
							}
						}
					}
				}
			}

			// MOD - START - Building Activation
			//processBuilding(eIndex, getNumBuilding(eIndex) - iOldNumBuilding);
			processBuildingExistence(eIndex, getNumBuilding(eIndex) - iOldNumBuilding);
			updateNumActiveBuilding(eIndex);
			// MOD - END - Building Activation

			// MOD - START - RI - Exclusive power plants
			// Gaining or losing a plant re-decides which plant is the active one
			if (GC.getBuildingInfo(eIndex).isPowerPlant())
			{
				updatePowerPlantBuildings();
			}
			// MOD - END - RI - Exclusive power plants
		}

		if (!(GC.getBuildingClassInfo((BuildingClassTypes)(GC.getBuildingInfo(eIndex).getBuildingClassType())).isNoLimit()))
		{
			if (isWorldWonderClass((BuildingClassTypes)(GC.getBuildingInfo(eIndex).getBuildingClassType())))
			{
				changeNumWorldWonders(iChangeNumRealBuilding);
			}
			else if (isTeamWonderClass((BuildingClassTypes)(GC.getBuildingInfo(eIndex).getBuildingClassType())))
			{
				changeNumTeamWonders(iChangeNumRealBuilding);
			}
			else if (isNationalWonderClass((BuildingClassTypes)(GC.getBuildingInfo(eIndex).getBuildingClassType())))
			{
				changeNumNationalWonders(iChangeNumRealBuilding);
			}
			else
			{
				changeNumBuildings(iChangeNumRealBuilding);
			}
		}

		if (iChangeNumRealBuilding > 0)
		{
			if (bFirst)
			{
				if (GC.getBuildingInfo(eIndex).isCapital())
				{
					GET_PLAYER(getOwnerINLINE()).setCapitalCity(this);
				}

				if (GC.getGameINLINE().isFinalInitialized() && !(gDLL->GetWorldBuilderMode()))
				{
					if (GC.getBuildingInfo(eIndex).isGoldenAge())
					{
						GET_PLAYER(getOwnerINLINE()).changeGoldenAgeTurns(iChangeNumRealBuilding * (GET_PLAYER(getOwnerINLINE()).getGoldenAgeLength() + 1));
					}

					if (GC.getBuildingInfo(eIndex).getGlobalPopulationChange() != 0)
					{
						for (iI = 0; iI < MAX_PLAYERS; iI++)
						{
							if (GET_PLAYER((PlayerTypes)iI).isAlive())
							{
								if (GET_PLAYER((PlayerTypes)iI).getTeam() == getTeam())
								{
									if (GC.getBuildingInfo(eIndex).isTeamShare() || (iI == getOwnerINLINE()))
									{
										for (pLoopCity = GET_PLAYER((PlayerTypes)iI).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER((PlayerTypes)iI).nextCity(&iLoop))
										{
											pLoopCity->setPopulation(std::max(1, (pLoopCity->getPopulation() + iChangeNumRealBuilding * GC.getBuildingInfo(eIndex).getGlobalPopulationChange())));
											pLoopCity->AI_updateAssignWork();  // so subsequent cities don't starve with the extra citizen working nothing
										}
									}
								}
							}
						}
					}

					for (iI = 0; iI < GC.getNumReligionInfos(); iI++)
					{
						if (GC.getBuildingInfo(eIndex).getReligionChange(iI) > 0)
						{
							setHasReligion(((ReligionTypes)iI), true, true, true);
						}
					}

					if (GC.getBuildingInfo(eIndex).getFreeTechs() > 0)
					{
						if (!isHuman())
						{
							for (iI = 0; iI < GC.getBuildingInfo(eIndex).getFreeTechs(); iI++)
							{
								for (int iLoop = 0; iLoop < iChangeNumRealBuilding; iLoop++)
								{
									GET_PLAYER(getOwnerINLINE()).AI_chooseFreeTech();
								}
							}
						}
						else
						{
							szBuffer = gDLL->getText("TXT_KEY_MISC_COMPLETED_WONDER_CHOOSE_TECH", GC.getBuildingInfo(eIndex).getTextKeyWide());
							GET_PLAYER(getOwnerINLINE()).chooseTech(GC.getBuildingInfo(eIndex).getFreeTechs() * iChangeNumRealBuilding, szBuffer.GetCString());
						}
					}

					if (isWorldWonderClass((BuildingClassTypes)(GC.getBuildingInfo(eIndex).getBuildingClassType())))
					{
						szBuffer = gDLL->getText("TXT_KEY_MISC_COMPLETES_WONDER", GET_PLAYER(getOwnerINLINE()).getNameKey(), GC.getBuildingInfo(eIndex).getTextKeyWide());
						GC.getGameINLINE().addReplayMessage(REPLAY_MESSAGE_MAJOR_EVENT, getOwnerINLINE(), szBuffer, getX_INLINE(), getY_INLINE(), (ColorTypes)GC.getInfoTypeForString("COLOR_BUILDING_TEXT"));

						for (iI = 0; iI < MAX_PLAYERS; iI++)
						{
							if (GET_PLAYER((PlayerTypes)iI).isAlive())
							{
								if (isRevealed(GET_PLAYER((PlayerTypes)iI).getTeam(), false))
								{
									szBuffer = gDLL->getText("TXT_KEY_MISC_WONDER_COMPLETED", GET_PLAYER(getOwnerINLINE()).getNameKey(), GC.getBuildingInfo(eIndex).getTextKeyWide());
									gDLL->getInterfaceIFace()->addHumanMessage(((PlayerTypes)iI), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_WONDER_BUILDING_BUILD", MESSAGE_TYPE_MAJOR_EVENT, GC.getBuildingInfo(eIndex).getArtInfo()->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_BUILDING_TEXT"), getX_INLINE(), getY_INLINE(), true, true);
								}
								else
								{
									szBuffer = gDLL->getText("TXT_KEY_MISC_WONDER_COMPLETED_UNKNOWN", GC.getBuildingInfo(eIndex).getTextKeyWide());
									gDLL->getInterfaceIFace()->addHumanMessage(((PlayerTypes)iI), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_WONDER_BUILDING_BUILD", MESSAGE_TYPE_MAJOR_EVENT, GC.getBuildingInfo(eIndex).getArtInfo()->getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_BUILDING_TEXT"));
								}
							}
						}
					}
				}

				if (GC.getBuildingInfo(eIndex).isAllowsNukes())
				{
					GC.getGameINLINE().makeNukesValid(true);
				}

				GC.getGameINLINE().incrementBuildingClassCreatedCount((BuildingClassTypes)(GC.getBuildingInfo(eIndex).getBuildingClassType()));
			}
		}

		//great wall
		if (bFirst)
		{
			if (GC.getBuildingInfo(eIndex).isAreaBorderObstacle())
			{
				int iCountExisting = 0;
				for (iI = 0; iI < GC.getNumBuildingInfos(); iI++)
				{
					if (eIndex != iI && GC.getBuildingInfo((BuildingTypes)iI).isAreaBorderObstacle())
					{
						iCountExisting += getNumRealBuilding((BuildingTypes)iI);
					}
				}

				if (iCountExisting == 1 && iNewValue == 0)
				{
					gDLL->getEngineIFace()->RemoveGreatWall(this);
				}
				else if (iCountExisting == 0 && iNewValue > 0)
				{
					gDLL->getEngineIFace()->AddGreatWall(this);
				}
			}
		}
	}
}


int CvCity::getNumFreeBuilding(BuildingTypes eIndex) const													 
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumBuildingInfos(), "eIndex expected to be < GC.getNumBuildingInfos()");
	return m_paiNumFreeBuilding[eIndex];
}


void CvCity::setNumFreeBuilding(BuildingTypes eIndex, int iNewValue)
{
	int iOldNumBuilding;

	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumBuildingInfos(), "eIndex expected to be < GC.getNumBuildingInfos()");

	if (getNumFreeBuilding(eIndex) != iNewValue)
	{
		iOldNumBuilding = getNumBuilding(eIndex);

		m_paiNumFreeBuilding[eIndex] = iNewValue;

		if (iOldNumBuilding != getNumBuilding(eIndex))
		{
			// MOD - START - Building Activation
			//processBuilding(eIndex, iNewValue - iOldNumBuilding);
			processBuildingExistence(eIndex, iNewValue - iOldNumBuilding);
			updateNumActiveBuilding(eIndex);
			// MOD - END - Building Activation
		}
	}
}


// MOD - START - Bonus Converters
void CvCity::updateBonusConverters()
{
	CLLNode<BuildingTypes>* pBonusConverterNode = headBonusConverterNode();

	// MOD - START - RI - Exclusive power plants
	// Plants are only ever switched together, by updatePowerPlantBuildings: switching one here
	// on its own could cut the city's power before its replacement is on
	bool bPowerPlantsUpdated = false;
	// MOD - END - RI - Exclusive power plants

	while (pBonusConverterNode != NULL)
	{
		// MOD - START - RI - Exclusive power plants
		//updateNumActiveBuilding(pBonusConverterNode->m_data);
		BuildingTypes eBuilding = pBonusConverterNode->m_data;

		if (!GC.getBuildingInfo(eBuilding).isPowerPlant())
		{
			updateNumActiveBuilding(eBuilding);
		}
		else if (!bPowerPlantsUpdated)
		{
			updatePowerPlantBuildings();
			bPowerPlantsUpdated = true;
		}
		// MOD - END - RI - Exclusive power plants

		pBonusConverterNode = nextBonusConverterNode(pBonusConverterNode);
	}
}

void CvCity::updateBonusConvertersConsumingBonus(BonusTypes eBonus)
{
	CLLNode<BuildingTypes>* pBonusConverterNode = headBonusConverterNode();

	// MOD - START - RI - Exclusive power plants
	bool bPowerPlantsUpdated = false;	// See updateBonusConverters
	// MOD - END - RI - Exclusive power plants

	while (pBonusConverterNode != NULL)
	{
		BuildingTypes eBuilding = pBonusConverterNode->m_data;

		if (GC.getBuildingInfo(eBuilding).isConsumerOfBonus(eBonus))
		{
			// MOD - START - RI - Exclusive power plants
			//updateNumActiveBuilding(eBuilding);
			if (!GC.getBuildingInfo(eBuilding).isPowerPlant())
			{
				updateNumActiveBuilding(eBuilding);
			}
			else if (!bPowerPlantsUpdated)
			{
				updatePowerPlantBuildings();
				bPowerPlantsUpdated = true;
			}
			// MOD - END - RI - Exclusive power plants
		}

		pBonusConverterNode = nextBonusConverterNode(pBonusConverterNode);
	}
}


/*
bool CvCity::bonusConverterCanOperate(BuildingTypes eBuilding) const
{
	CvPlotGroup* pPlotGroup = plot()->getPlotGroup(getOwnerINLINE());
	if (pPlotGroup == NULL)
	{
		// Assert?
		return false;
	}
	else
	{
		CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);

		for (int iI = 0; iI < kBuilding.getNumConsumedBonuses(); iI++)
		{
			// TODO: Check for obsolete bonuses?  But what should we do if a consumed bonus was obsolete?

			// TODO: Stop someone from building more than one at a time?

			CvBonusAmount kBonusAmount = kBuilding.getConsumedBonusAmount(iI);
			int iNumAvailable = getNumBonuses(kBonusAmount.m_eBonus) - pPlotGroup->getNumBonusConverterConsumedBonuses(eBuilding, iI);	// May be negative if city has a NoBonus

			if (kBonusAmount.m_iAmount > iNumAvailable)
			{
				return false;
			}
		}

		return true;
	}
}
*/


// MOD - START - RI - Bonus In Radius
bool CvCity::hasPrereqBonusInRadius(BuildingTypes eBuilding, bool bOwnedOnly) const
{
	const CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);

	for (int iI = 0; iI < NUM_CITY_PLOTS; iI++)
	{
		CvPlot* pLoopPlot = getCityIndexPlot(iI);
		if (pLoopPlot == NULL || (bOwnedOnly && pLoopPlot->getOwnerINLINE() != getOwnerINLINE()))
		{
			continue;
		}

		BonusTypes eBonus = pLoopPlot->getBonusType(getTeam());
		if (eBonus == NO_BONUS)
		{
			continue;
		}

		for (int iPre = 0; iPre < kBuilding.getNumPrereqOrBonuses(); iPre++)
		{
			if (kBuilding.getPrereqOrBonuses(iPre) == eBonus)
			{
				return true;
			}
		}
	}

	return false;
}
// MOD - END - RI - Bonus In Radius


bool CvCity::canConstructBonusConverter(BuildingTypes eBuilding) const
{
	CvPlotGroup* pPlotGroup = plot()->getPlotGroup(getOwnerINLINE());
	if (pPlotGroup == NULL)
	{
		// Assert?
		return false;
	}

	CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);

	// First pass checks to see if there are enough resources available to construct a new converter in this plotgroup
	// This check should be extremely fast
	for (int iConsumedBonusIndex = 0; iConsumedBonusIndex < kBuilding.getNumConsumedBonuses(); iConsumedBonusIndex++)
	{
		BonusTypes eConsumedBonus = (BonusTypes)kBuilding.getConsumedBonusType(iConsumedBonusIndex);
		int iConsumedAmount = kBuilding.getConsumedBonusAmount(iConsumedBonusIndex);
		int iNumAvailable = getNumBonuses(eConsumedBonus) - pPlotGroup->getNumBonusConverterConsumedBonusesByIndex(eBuilding, iConsumedBonusIndex); // May be negative if city has a NoBonus

		if (iConsumedAmount > iNumAvailable)
		{
			return false;
		}
	}

	// Second pass considers other converters currently in construction within this plotgroup
	// This check is a bit slower because it loops over each city's construction queue, but it shouldn't be too awful thanks to our city plot cache
	CLLNode<XYCoords>* pPlotNode = pPlotGroup->headCityPlotsNode();
	int iConstructionCount = 0;

	// Count the number of converters of this type which are queued in other cities in this plot group
	// Note that converters of other types do not compete for resources so we ignore everything except for the building in question
	while (pPlotNode != NULL)
	{
		CvCity* pCity = GC.getMapINLINE().plotSorenINLINE(pPlotNode->m_data.iX, pPlotNode->m_data.iY)->getPlotCity();

		FAssertMsg(pCity != NULL, "A plot is without a city in a plot group's city plots list");
		FAssertMsg(pCity->getOwnerINLINE() == getOwnerINLINE(), "A city in a plot group's city list is not owned by the plot group owner");

		if (pCity->getID() != getID())
		{
			CLLNode<OrderData>* pOrderNode = pCity->headOrderQueueNode();

			while (pOrderNode != NULL)
			{
				if (pOrderNode->m_data.eOrderType == ORDER_CONSTRUCT)
				{
					if (((BuildingTypes)pOrderNode->m_data.iData1) == eBuilding)
					{
						iConstructionCount++;
						break;
					}
				}

				pOrderNode = pCity->nextOrderQueueNode(pOrderNode);
			}
		}

		pPlotNode = pPlotGroup->nextCityPlotsNode(pPlotNode);
	}

	if (iConstructionCount > 0)
	{
		for (int iConsumedBonusIndex = 0; iConsumedBonusIndex < kBuilding.getNumConsumedBonuses(); iConsumedBonusIndex++)
		{
			BonusTypes eConsumedBonus = (BonusTypes)kBuilding.getConsumedBonusType(iConsumedBonusIndex);
			int iConsumedAmount = kBuilding.getConsumedBonusAmount(iConsumedBonusIndex);
			int iNumAvailable = getNumBonuses(eConsumedBonus) - pPlotGroup->getNumBonusConverterConsumedBonusesByIndex(eBuilding, iConsumedBonusIndex);	// May be negative if city has a NoBonus
			iNumAvailable -= iConstructionCount * iConsumedAmount; // Subtract the number of bonuses already spoken for by other converters in city queues

			if (iConsumedAmount > iNumAvailable)
			{
				return false;
			}
		}
	}

	return true;
}



/*
bool CvCity::bonusConverterCanOperate(BuildingTypes eBuilding, int iPlotGroupBuildingNumber) const
{
	CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);

	for (int i=0; i < kBuilding.getNumConsumedBonuses(); i++)
	{
		CvBonusAmount kBonusAmount = kBuilding.getConsumedBonusAmount(i);
		// TODO: Check for obsolete bonuses?  But what should we do if a consumed bonus was obsolete?
		if (getNumBonuses(kBonusAmount.m_eBonus) < (kBonusAmount.m_iAmount * iPlotGroupBuildingNumber))
		{
			return false;
		}
	}

	return true;
}


void CvCity::changeNumBonusConverters(BuildingTypes eBuilding, int iChange)
{
	FAssertMsg(eBuilding >= 0, "eBuilding is expected to be >= 0");
	FAssertMsg(eBuilding < GC.getNumBuildingInfos(), "eBuilding expected to be >= 0");

	if (iChange != 0)
	{
		CLLNode<CvBuildingCount>* pBuildingCountNode = headBonusConverterCountNode();
		bool bFound = false;

		while (pBuildingCountNode != NULL)
		{
			if (pBuildingCountNode->m_data.m_eBuilding == eBuilding)
			{
				pBuildingCountNode->m_data.m_iCount += iChange;

				FAssert(pBuildingCountNode->m_data.m_iCount >= 0);

				if (pBuildingCountNode->m_data.m_iCount == 0)
				{
					deleteBonusConverterCountsNode(pBuildingCountNode);
				}

				bFound = true;
				break;
			}

			pBuildingCountNode = nextBonusConverterCountNode(pBuildingCountNode);
		}

		if (!bFound)
		{
			FAssert(iChange > 0);
			insertAtEndBonusConverterCounts(eBuilding, iChange);
		}

		CvPlotGroup* pPlotGroup = plotGroup(getOwnerINLINE());
		if (pPlotGroup != NULL)
		{
			pPlotGroup->changeNumBonusConverters(eBuilding, iChange);
		}
	}
}
*/


void CvCity::setBonusConverterIsPresent(BuildingTypes eBuilding, bool bNewValue)
{
	CLLNode<BuildingTypes>* pBonusConverterNode = headBonusConverterNode();
	bool bOldValue = false;

	while (pBonusConverterNode != NULL)
	{
		if (pBonusConverterNode->m_data == eBuilding)
		{
			bOldValue = true;
			break;
		}

		pBonusConverterNode = nextBonusConverterNode(pBonusConverterNode);
	}

	if (bOldValue != bNewValue)
	{
		if (bNewValue)
		{
			insertAtEndBonusConverters(eBuilding);
		}
		else
		{
			FAssert(pBonusConverterNode != NULL);
			deleteBonusConverterNode(pBonusConverterNode);
		}
	}
}


void CvCity::insertAtEndBonusConverters(BuildingTypes eBuilding)
{
	m_bonusConverters.insertAtEnd(eBuilding);
}


void CvCity::deleteBonusConverterNode(CLLNode<BuildingTypes>* pNode)
{
	m_bonusConverters.deleteNode(pNode);
}


CLLNode<BuildingTypes>* CvCity::nextBonusConverterNode(CLLNode<BuildingTypes>* pNode) const
{
	return m_bonusConverters.next(pNode);
}


CLLNode<BuildingTypes>* CvCity::headBonusConverterNode() const
{
	return m_bonusConverters.head();
}
// MOD - END - Bonus Converters


bool CvCity::isHasReligion(ReligionTypes eIndex) const													 
{
// K-Mod
	/* original bts code
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumReligionInfos(), "eIndex expected to be < GC.getNumReligionInfos()");
	*/
	FASSERT_BOUNDS(0, GC.getNumReligionInfos(), eIndex, "CvCity::isHasReligion");
// K-Mod end
	return m_pabHasReligion[eIndex];
}


void CvCity::setHasReligion(ReligionTypes eIndex, bool bNewValue, bool bAnnounce, bool bArrows)
{
// K-Mod
	/* original bts code
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumReligionInfos(), "eIndex expected to be < GC.getNumReligionInfos()");
	*/
	FASSERT_BOUNDS(0, GC.getNumReligionInfos(), eIndex, "CvCity::setHasReligion");
// K-Mod end

	if (isHasReligion(eIndex) != bNewValue)
	{
		CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());

		for (int iVoteSource = 0; iVoteSource < GC.getNumVoteSourceInfos(); ++iVoteSource)
		{
			processVoteSourceBonus((VoteSourceTypes)iVoteSource, false);
		}

		m_pabHasReligion[eIndex] = bNewValue;

		// MOD - START - RI - Religion Rework
		if (bNewValue)
		{
			// Religions placed before the game starts (scenarios, WorldBuilder) count as fully established.
			int iArrivalTurn = GC.getGameINLINE().getGameTurn();
			if (!GC.getGameINLINE().isFinalInitialized())
			{
				iArrivalTurn -= GC.getCachedINT(GD_RELIGION_DEVOTION_AGE_TURNS) * GC.getGameSpeedInfo(GC.getGameINLINE().getGameSpeedType()).getVictoryDelayPercent() / 100;
			}
			m_paiReligionArrivalTurn[eIndex] = iArrivalTurn;
		}
		else
		{
			m_paiReligionArrivalTurn[eIndex] = -1;
			m_paiReligionZealChange[eIndex] = 0;
			m_paiReligionDevotionChange[eIndex] = 0;
		}
		// MOD - END - RI - Religion Rework

		for (int iVoteSource = 0; iVoteSource < GC.getNumVoteSourceInfos(); ++iVoteSource)
		{
			processVoteSourceBonus((VoteSourceTypes)iVoteSource, true);
		}

		kOwner.changeHasReligionCount(eIndex, ((isHasReligion(eIndex)) ? 1 : -1));

		// MOD - START - Advanced Building Prerequisites (Religion)
		if (kOwner.getStateReligion() == eIndex)
		{
			for (int iMem = 0; iMem < GC.getNumBuildingClassesInactiveWithoutPrereqStateReligion(); iMem++)
			{
				BuildingClassTypes eLoopBuildingClass = GC.getBuildingClassesInactiveWithoutStateRelgion(iMem);
				BuildingTypes eLoopBuilding = (BuildingTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(eLoopBuildingClass));

				if (eLoopBuilding != NO_BUILDING)
				{
					updateNumActiveBuilding(eLoopBuilding);
				}
			}
		}
		// MOD - END - Advanced Building Prerequisites (Religion)

		updateMaintenance();
		updateReligionHappiness();
		updateReligionCommerce();

		AI_setAssignWorkDirty(true);

		setInfoDirty(true);

		if (isHasReligion(eIndex))
		{
			GC.getGameINLINE().makeReligionFounded(eIndex, getOwnerINLINE());

			if (bAnnounce)
			{
				if (GC.getGameINLINE().getHolyCity(eIndex) != this)
				{
					for (int iI = 0; iI < MAX_PLAYERS; iI++)
					{
						if (GET_PLAYER((PlayerTypes)iI).isAlive())
						{
							if (isRevealed(GET_PLAYER((PlayerTypes)iI).getTeam(), false))
							{
								if ((getOwnerINLINE() == iI) || (GET_PLAYER((PlayerTypes)iI).getStateReligion() == eIndex) || GET_PLAYER((PlayerTypes)iI).hasHolyCity(eIndex))
								{
									CvWString szBuffer = gDLL->getText("TXT_KEY_MISC_RELIGION_SPREAD", GC.getReligionInfo(eIndex).getTextKeyWide(), getNameKey());
									gDLL->getInterfaceIFace()->addHumanMessage(((PlayerTypes)iI), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, GC.getReligionInfo(eIndex).getSound(), MESSAGE_TYPE_MAJOR_EVENT, GC.getReligionInfo(eIndex).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_WHITE"), getX_INLINE(), getY_INLINE(), bArrows, bArrows);
									// (K-Mod note: event time was originally "long".)
								}
							}
						}
					}
				}

				if (isHuman())
				{
					if (GET_PLAYER(getOwnerINLINE()).getHasReligionCount(eIndex) == 1)
					{
						if (GET_PLAYER(getOwnerINLINE()).canConvert(eIndex) && (GET_PLAYER(getOwnerINLINE()).getStateReligion() == NO_RELIGION))
						{
							CvPopupInfo* pInfo = new CvPopupInfo(BUTTONPOPUP_CHANGERELIGION);
							if (NULL != pInfo)
							{
								pInfo->setData1(eIndex);
								gDLL->getInterfaceIFace()->addPopup(pInfo, getOwnerINLINE());
							}
						}
					}
				}
			}
		}
		// K-Mod
		else // religion removed
		{
			if (bAnnounce)
			{
				CvWString szBuffer = gDLL->getText("TXT_KEY_MISC_RELIGION_REMOVE", GC.getReligionInfo(eIndex).getTextKeyWide(), getNameKey());
				gDLL->getInterfaceIFace()->addHumanMessage(getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_BLIGHT", MESSAGE_TYPE_MAJOR_EVENT, GC.getReligionInfo(eIndex).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), getX_INLINE(), getY_INLINE(), bArrows, bArrows);
			}
		}
		// K-Mod end

		if (bNewValue)
		{
			// Python Event
			CvEventReporter::getInstance().religionSpread(eIndex, getOwnerINLINE(), this);
		}
		else
		{
			// Python Event
			CvEventReporter::getInstance().religionRemove(eIndex, getOwnerINLINE(), this);
		}
		
	}
}

// MOD - START - RI - Religion Rework
int CvCity::getReligionLocalZealModifier(ReligionTypes eReligion) const
{
	FASSERT_BOUNDS(0, GC.getNumReligionInfos(), eReligion, "CvCity::getReligionLocalZealModifier");
	return m_paiReligionLocalZealModifier[eReligion];
}

void CvCity::changeReligionLocalZealModifier(ReligionTypes eReligion, int iChange)
{
	FASSERT_BOUNDS(0, GC.getNumReligionInfos(), eReligion, "CvCity::changeReligionLocalZealModifier");
	m_paiReligionLocalZealModifier[eReligion] += iChange;
}

int CvCity::getReligionLocalDevotionModifier(ReligionTypes eReligion) const
{
	FASSERT_BOUNDS(0, GC.getNumReligionInfos(), eReligion, "CvCity::getReligionLocalDevotionModifier");
	return m_paiReligionLocalDevotionModifier[eReligion];
}

void CvCity::changeReligionLocalDevotionModifier(ReligionTypes eReligion, int iChange)
{
	FASSERT_BOUNDS(0, GC.getNumReligionInfos(), eReligion, "CvCity::changeReligionLocalDevotionModifier");
	m_paiReligionLocalDevotionModifier[eReligion] += iChange;
}

int CvCity::getReligionZealChange(ReligionTypes eReligion) const
{
	FASSERT_BOUNDS(0, GC.getNumReligionInfos(), eReligion, "CvCity::getReligionZealChange");
	return m_paiReligionZealChange[eReligion];
}

void CvCity::changeReligionZealChange(ReligionTypes eReligion, int iChange)
{
	FASSERT_BOUNDS(0, GC.getNumReligionInfos(), eReligion, "CvCity::changeReligionZealChange");
	m_paiReligionZealChange[eReligion] += iChange;
}

int CvCity::getReligionDevotionChange(ReligionTypes eReligion) const
{
	FASSERT_BOUNDS(0, GC.getNumReligionInfos(), eReligion, "CvCity::getReligionDevotionChange");
	return m_paiReligionDevotionChange[eReligion];
}

void CvCity::changeReligionDevotionChange(ReligionTypes eReligion, int iChange)
{
	FASSERT_BOUNDS(0, GC.getNumReligionInfos(), eReligion, "CvCity::changeReligionDevotionChange");
	m_paiReligionDevotionChange[eReligion] += iChange;
}

int CvCity::getReligionArrivalTurn(ReligionTypes eReligion) const
{
	FASSERT_BOUNDS(0, GC.getNumReligionInfos(), eReligion, "CvCity::getReligionArrivalTurn");
	return m_paiReligionArrivalTurn[eReligion];
}

void CvCity::setReligionArrivalTurn(ReligionTypes eReligion, int iTurn)
{
	FASSERT_BOUNDS(0, GC.getNumReligionInfos(), eReligion, "CvCity::setReligionArrivalTurn");
	m_paiReligionArrivalTurn[eReligion] = iTurn;
}

int CvCity::getReligionLocalTargetZealModifier(ReligionStatTargetTypes eTarget) const
{
	FASSERT_BOUNDS(0, NUM_RELIGION_STAT_TARGETS, eTarget, "CvCity::getReligionLocalTargetZealModifier");
	return m_aiReligionLocalTargetZeal[eTarget];
}

void CvCity::changeReligionLocalTargetZealModifier(ReligionStatTargetTypes eTarget, int iChange)
{
	FASSERT_BOUNDS(0, NUM_RELIGION_STAT_TARGETS, eTarget, "CvCity::changeReligionLocalTargetZealModifier");
	m_aiReligionLocalTargetZeal[eTarget] += iChange;
}

int CvCity::getReligionLocalTargetDevotionModifier(ReligionStatTargetTypes eTarget) const
{
	FASSERT_BOUNDS(0, NUM_RELIGION_STAT_TARGETS, eTarget, "CvCity::getReligionLocalTargetDevotionModifier");
	return m_aiReligionLocalTargetDevotion[eTarget];
}

void CvCity::changeReligionLocalTargetDevotionModifier(ReligionStatTargetTypes eTarget, int iChange)
{
	FASSERT_BOUNDS(0, NUM_RELIGION_STAT_TARGETS, eTarget, "CvCity::changeReligionLocalTargetDevotionModifier");
	m_aiReligionLocalTargetDevotion[eTarget] += iChange;
}

int CvCity::getReligionTotalLocalZealModifier(ReligionTypes eReligion) const
{
	int iModifier = getReligionLocalZealModifier(eReligion) + m_aiReligionLocalTargetZeal[RELIGION_STAT_TARGET_ALL];
	iModifier += (eReligion == GET_PLAYER(getOwnerINLINE()).getStateReligion()) ? m_aiReligionLocalTargetZeal[RELIGION_STAT_TARGET_STATE] : m_aiReligionLocalTargetZeal[RELIGION_STAT_TARGET_NONSTATE];
	return iModifier;
}

int CvCity::getReligionTotalLocalDevotionModifier(ReligionTypes eReligion) const
{
	int iModifier = getReligionLocalDevotionModifier(eReligion) + m_aiReligionLocalTargetDevotion[RELIGION_STAT_TARGET_ALL];
	iModifier += (eReligion == GET_PLAYER(getOwnerINLINE()).getStateReligion()) ? m_aiReligionLocalTargetDevotion[RELIGION_STAT_TARGET_STATE] : m_aiReligionLocalTargetDevotion[RELIGION_STAT_TARGET_NONSTATE];
	return iModifier;
}

// Devotion % from how long the religion has been present, rising linearly to its cap.
int CvCity::getReligionEstablishmentModifier(ReligionTypes eReligion) const
{
	if (!isHasReligion(eReligion))
	{
		return 0;
	}

	int iMaxModifier = GC.getCachedINT(GD_RELIGION_DEVOTION_AGE_PERCENT);
	int iAgeTurns = GC.getCachedINT(GD_RELIGION_DEVOTION_AGE_TURNS) * GC.getGameSpeedInfo(GC.getGameINLINE().getGameSpeedType()).getVictoryDelayPercent() / 100;
	int iArrivalTurn = getReligionArrivalTurn(eReligion);
	if (iAgeTurns <= 0 || iArrivalTurn < 0)
	{
		return iMaxModifier;
	}

	int iAge = std::max(0, std::min(iAgeTurns, GC.getGameINLINE().getGameTurn() - iArrivalTurn));
	return iMaxModifier * iAge / iAgeTurns;
}

// Total of a Zeal or Devotion breakdown, with iExtraPercent added to its percentage modifiers
// (Zeal leaves the Devotion-only terms at 0; Devotion leaves Secularization at 100).
static int religionStatTotal(const ReligionStatBreakdown& kTerms, int iExtraPercent)
{
	int iModifier = 100 + kTerms.iReligionWideModifier + kTerms.iPlayerModifier + kTerms.iBuildingModifier + kTerms.iHolyCityModifier
		+ kTerms.iStateReligionModifier + kTerms.iPopulationModifier + kTerms.iEstablishmentModifier + kTerms.iTemporaryModifier + iExtraPercent;
	return std::max(0, kTerms.iGlobal * std::max(0, iModifier) / 100 * kTerms.iSecularizationPercent / 100);
}

// What this city projects outward for a religion it holds.
int CvCity::getReligionZeal(ReligionTypes eReligion, ReligionStatBreakdown* pBreakdown) const
{
	ReligionStatBreakdown kTerms;

	if (isHasReligion(eReligion))
	{
		kTerms.iGlobal = GET_PLAYER(getOwnerINLINE()).getReligionPlayerZeal(eReligion);
		kTerms.iCanon = GC.getGameINLINE().getReligionCanonZeal(eReligion);
		kTerms.iTechBase = (eReligion == GET_PLAYER(getOwnerINLINE()).getStateReligion()) ? GET_PLAYER(getOwnerINLINE()).getReligionBaseZealChange() : 0;
		kTerms.iReligionWideModifier = GC.getGameINLINE().getReligionZealMultiplierPercent(eReligion) - 100;
		kTerms.iSecularizationPercent = GET_PLAYER(getOwnerINLINE()).getSecularizationZealPercent(eReligion); // the owner's (Theocracy shields its State religion)
		kTerms.iCivicModifier = GET_PLAYER(getOwnerINLINE()).getReligionCivicZealModifier(eReligion);
		kTerms.iTraitModifier = GET_PLAYER(getOwnerINLINE()).getReligionTraitZealModifier(eReligion);
		kTerms.iPlayerModifier = GET_PLAYER(getOwnerINLINE()).getReligionTotalZealModifier(eReligion);
		kTerms.iBuildingModifier = getReligionTotalLocalZealModifier(eReligion);
		kTerms.iHolyCityModifier = isHolyCity(eReligion) ? GC.getCachedINT(GD_RELIGION_ZEAL_HOLY_CITY) : 0;
		kTerms.iTemporaryModifier = getReligionZealChange(eReligion);

		kTerms.iTotal = religionStatTotal(kTerms, 0);
	}

	if (pBreakdown != NULL)
	{
		*pBreakdown = kTerms;
	}
	return kTerms.iTotal;
}

// How firmly a religion already present holds this city.
int CvCity::getReligionDevotion(ReligionTypes eReligion, ReligionStatBreakdown* pBreakdown) const
{
	ReligionStatBreakdown kTerms;

	if (isHasReligion(eReligion))
	{
		const CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());

		kTerms.iGlobal = kOwner.getReligionPlayerDevotion(eReligion);
		kTerms.iCanon = GC.getGameINLINE().getReligionCanonDevotion(eReligion);
		kTerms.iTechBase = (eReligion == kOwner.getStateReligion()) ? kOwner.getReligionBaseDevotionChange() : 0;
		kTerms.iReligionWideModifier = GC.getGameINLINE().getReligionDevotionMultiplierPercent(eReligion) - 100;
		kTerms.iCivicModifier = kOwner.getReligionCivicDevotionModifier(eReligion);
		kTerms.iTraitModifier = kOwner.getReligionTraitDevotionModifier(eReligion);
		kTerms.iPlayerModifier = kOwner.getReligionTotalDevotionModifier(eReligion);
		kTerms.iBuildingModifier = getReligionTotalLocalDevotionModifier(eReligion);
		kTerms.iHolyCityModifier = isHolyCity(eReligion) ? GC.getCachedINT(GD_RELIGION_DEVOTION_HOLY_CITY) : 0;
		kTerms.iStateReligionModifier = (kOwner.getStateReligion() == eReligion) ? GC.getCachedINT(GD_RELIGION_DEVOTION_STATE_RELIGION) : 0;
		kTerms.iPopulationModifier = getPopulation() * GC.getCachedINT(GD_RELIGION_DEVOTION_POPULATION_PERCENT);
		kTerms.iEstablishmentModifier = getReligionEstablishmentModifier(eReligion);
		kTerms.iTemporaryModifier = getReligionDevotionChange(eReligion);

		kTerms.iTotal = religionStatTotal(kTerms, 0);
	}

	if (pBreakdown != NULL)
	{
		*pBreakdown = kTerms;
	}
	return kTerms.iTotal;
}

// Devotion of every religion present: what a missionary has to overcome.
int CvCity::getReligionTotalDevotion() const
{
	int iDevotion = 0;

	for (int iI = 0; iI < GC.getNumReligionInfos(); iI++)
	{
		if (isHasReligion((ReligionTypes)iI))
		{
			iDevotion += getReligionDevotion((ReligionTypes)iI);
		}
	}

	return iDevotion;
}

int CvCity::getReligionZealWith(ReligionTypes eReligion, int iExtraPercent) const
{
	ReligionStatBreakdown kTerms;
	getReligionZeal(eReligion, &kTerms);
	return (iExtraPercent == 0 || !isHasReligion(eReligion)) ? kTerms.iTotal : religionStatTotal(kTerms, iExtraPercent);
}

int CvCity::getReligionDevotionWith(ReligionTypes eReligion, int iExtraPercent) const
{
	ReligionStatBreakdown kTerms;
	getReligionDevotion(eReligion, &kTerms);
	return (iExtraPercent == 0 || !isHasReligion(eReligion)) ? kTerms.iTotal : religionStatTotal(kTerms, iExtraPercent);
}

// The state religion's local Zeal (0 if it is absent here), or a fixed baseline without a state religion.
int CvCity::getReligionZealReference(const int* aiExtraZeal) const
{
	ReligionTypes eState = GET_PLAYER(getOwnerINLINE()).getStateReligion();
	if (eState == NO_RELIGION)
	{
		return GC.getCachedINT(GD_RELIGION_ZEAL_BASELINE);
	}
	return isHasReligion(eState) ? getReligionZealWith(eState, (aiExtraZeal != NULL) ? aiExtraZeal[eState] : 0) : 0;
}

// A non-state religion more zealous than the reference stirs up trouble.
int CvCity::getReligionZealUnhappiness(ReligionTypes eReligion, const int* aiExtraZeal) const
{
	if (!isHasReligion(eReligion) || eReligion == GET_PLAYER(getOwnerINLINE()).getStateReligion())
	{
		return 0;
	}
	int iGap = getReligionZealWith(eReligion, (aiExtraZeal != NULL) ? aiExtraZeal[eReligion] : 0) - getReligionZealReference(aiExtraZeal);
	return std::max(0, iGap) / std::max(1, GC.getCachedINT(GD_RELIGION_ZEAL_UNHAPPINESS_DIVISOR));
}

int CvCity::getTotalReligionZealUnhappiness(const int* aiExtraZeal) const
{
	int iUnhappiness = 0;
	for (int iI = 0; iI < GC.getNumReligionInfos(); iI++)
	{
		iUnhappiness += getReligionZealUnhappiness((ReligionTypes)iI, aiExtraZeal);
	}
	return iUnhappiness;
}

// +1 culture per Devotion step from the threshold up, never more than the building's own culture.
int CvCity::getDevotionCultureBonus(BuildingTypes eBuilding, int iExtraDevotion) const
{
	const CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);
	ReligionTypes eReligion = (ReligionTypes)kBuilding.getReligionType();
	if (eReligion == NO_RELIGION || !isHasReligion(eReligion))
	{
		return 0;
	}
	int iOwnCulture = kBuilding.getCommerceChange(COMMERCE_CULTURE) + kBuilding.getObsoleteSafeCommerceChange(COMMERCE_CULTURE);
	if (iOwnCulture <= 0)
	{
		return 0;
	}
	int iDevotion = getReligionDevotionWith(eReligion, iExtraDevotion);
	int iThreshold = GC.getCachedINT(GD_RELIGION_DEVOTION_CULTURE_THRESHOLD);
	if (iDevotion < iThreshold)
	{
		return 0;
	}
	return std::min(iOwnCulture, (iDevotion - iThreshold) / std::max(1, GC.getCachedINT(GD_RELIGION_DEVOTION_CULTURE_STEP)) + 1);
}

// Shrine income: followers worldwide, Theocracy's bonus, then the owner's full Zeal for the religion
// (missionary faiths draw more pilgrims).
// MOD - START - RI - Religion Rework
// What our State religion's Devotion here pays each of this specialist: <DevotionCommerces> per full step
// above the threshold (our priests serve our faith). iExtraDevotion: extra Devotion % (AI projections).
int CvCity::getDevotionSpecialistCommerce(SpecialistTypes eSpecialist, CommerceTypes eCommerce, int iExtraDevotion) const
{
	int iPerStep = GC.getSpecialistInfo(eSpecialist).getDevotionCommerce(eCommerce);
	if (iPerStep == 0)
	{
		return 0;
	}
	ReligionTypes eState = GET_PLAYER(getOwnerINLINE()).getStateReligion();
	if (eState == NO_RELIGION || !isHasReligion(eState))
	{
		return 0;
	}
	int iSteps = (getReligionDevotionWith(eState, iExtraDevotion) - GC.getCachedINT(GD_RELIGION_DEVOTION_SPECIALIST_THRESHOLD)) / std::max(1, GC.getCachedINT(GD_RELIGION_DEVOTION_SPECIALIST_STEP));
	return std::max(0, iSteps) * iPerStep;
}
// MOD - END - RI - Religion Rework

int CvCity::getShrineCommerce(BuildingTypes eBuilding, CommerceTypes eIndex, int iExtraZeal) const
{
	ReligionTypes eReligion = (ReligionTypes)GC.getBuildingInfo(eBuilding).getGlobalReligionCommerce();
	if (eReligion == NO_RELIGION)
	{
		return 0;
	}
	const CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());
	int iCommerce = GC.getReligionInfo(eReligion).getGlobalReligionCommerce(eIndex) * GC.getWorldInfo(GC.getMapINLINE().getWorldSize()).getTargetNumCities() * 6
		* GC.getGameINLINE().calculateReligionPercent(eReligion) / 100;
	if (eIndex == COMMERCE_GOLD && eReligion == kOwner.getStateReligion())
	{
		iCommerce = iCommerce * (100 + kOwner.getStateReligionHolyCityCommerceModifier()) / 100;
	}
	return iCommerce * GC.getGameINLINE().getShrineZealPercent(kOwner.getReligionProjectedZeal(eReligion, iExtraZeal)) / 100;
}

// The Zeal / Devotion % a building gives each religion in this city, for the scopes asked
// (as processBuildingActivation applies them; targets resolved against our state religion).
void CvCity::getBuildingReligionStatExtras(BuildingTypes eBuilding, int iScopes, int* aiZeal, int* aiDevotion) const
{
	const CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);
	if (!kBuilding.isAnyReligionStat())
	{
		return;
	}
	ReligionStatTargetTypes eTarget = kBuilding.getReligionStatTarget();
	ReligionTypes eStatReligion = kBuilding.getReligionForStats();
	ReligionTypes eState = GET_PLAYER(getOwnerINLINE()).getStateReligion();

	int iZeal = 0;
	int iDevotion = 0;
	if (iScopes & RELIGION_SCOPE_LOCAL)
	{
		iZeal += kBuilding.getLocalReligionZeal();
		iDevotion += kBuilding.getLocalReligionDevotion();
	}
	if (iScopes & RELIGION_SCOPE_PLAYER)
	{
		iZeal += kBuilding.getPlayerReligionZeal();
		iDevotion += kBuilding.getPlayerReligionDevotion();
	}
	if ((iScopes & RELIGION_SCOPE_GLOBAL) && eTarget == RELIGION_STAT_TARGET_OWN)
	{
		iZeal += kBuilding.getGlobalReligionZeal();
		iDevotion += kBuilding.getGlobalReligionDevotion();
	}

	for (int iI = 0; iI < GC.getNumReligionInfos(); iI++)
	{
		bool bApplies = false;
		switch (eTarget)
		{
		case RELIGION_STAT_TARGET_OWN: bApplies = (iI == eStatReligion); break;
		case RELIGION_STAT_TARGET_STATE: bApplies = (iI == eState); break;
		case RELIGION_STAT_TARGET_NONSTATE: bApplies = (iI != eState); break;
		case RELIGION_STAT_TARGET_ALL: bApplies = true; break;
		}
		if (bApplies)
		{
			aiZeal[iI] += iZeal;
			aiDevotion[iI] += iDevotion;
		}
	}
}

// A mission takes iPoints of eReligion's Devotion here. Devotion = base x (100 + all %)/100, so the
// temporary % that removes exactly those points is iPoints x 100 / base: a devout faith (high %) loses
// the same points, a smaller share of its Devotion.
void CvCity::dentReligionDevotion(ReligionTypes eReligion, int iPoints)
{
	if (iPoints <= 0 || !isHasReligion(eReligion))
	{
		return;
	}
	ReligionStatBreakdown kTerms;
	getReligionDevotion(eReligion, &kTerms);
	changeReligionDevotionChange(eReligion, -(iPoints * 100 + std::max(1, kTerms.iGlobal) - 1) / std::max(1, kTerms.iGlobal));
}

// A religion shock shakes every faith it rolls against here, purged or not: iPoints of Zeal and Devotion, stored as the
// matching temporary changes (at most -100%) and fading like any other. A purged faith keeps them - setHasReligion
// cleared its changes, this sets them again - so it returns against them (getReligionReturnPercent) and arrives weak.
void CvCity::shockReligionStats(ReligionTypes eReligion, int iPoints)
{
	if (iPoints <= 0)
	{
		return;
	}
	int iZealBase = std::max(1, GET_PLAYER(getOwnerINLINE()).getReligionPlayerZeal(eReligion));
	int iDevotionBase = std::max(1, GET_PLAYER(getOwnerINLINE()).getReligionPlayerDevotion(eReligion));
	int iZealTarget = std::max(-100, getReligionZealChange(eReligion) - (iPoints * 100 + iZealBase - 1) / iZealBase);
	int iDevotionTarget = std::max(-100, getReligionDevotionChange(eReligion) - (iPoints * 100 + iDevotionBase - 1) / iDevotionBase);
	changeReligionZealChange(eReligion, std::min(0, iZealTarget - getReligionZealChange(eReligion)));
	changeReligionDevotionChange(eReligion, std::min(0, iDevotionTarget - getReligionDevotionChange(eReligion)));
}

int CvCity::getReligionReturnPercent(ReligionTypes eReligion) const
{
	if (isHasReligion(eReligion))
	{
		return 100;
	}
	return std::max(0, 100 + std::min(0, getReligionZealChange(eReligion)));
}

int CvCity::getReligionDevotionDent(ReligionTypes eReligion) const
{
	ReligionStatBreakdown kTerms;
	getReligionDevotion(eReligion, &kTerms);
	if (!isHasReligion(eReligion) || kTerms.iTemporaryModifier >= 0)
	{
		return 0;
	}
	return std::max(0, religionStatTotal(kTerms, -kTerms.iTemporaryModifier) - kTerms.iTotal);
}

// Only a dented faith can lapse: RELIGION_APOSTASY_PERCENT x dented / undented Devotion, per turn.
// Never the holy city or the owner's State religion.
int CvCity::getReligionApostasyChance(ReligionTypes eReligion) const
{
	if (!isHasReligion(eReligion) || isHolyCity(eReligion) || eReligion == GET_PLAYER(getOwnerINLINE()).getStateReligion())
	{
		return 0;
	}
	int iDent = getReligionDevotionDent(eReligion);
	if (iDent <= 0)
	{
		return 0;
	}
	int iUndented = getReligionDevotion(eReligion) + iDent;
	return GC.getCachedINT(GD_RELIGION_APOSTASY_PERCENT) * 100 * iDent / std::max(1, iUndented);
}

// How hard this city is to reach by natural spread for a religion it lacks.
// An empty city's extra resistance (Polytheism) holds off foreign faiths, not its owner's state religion.
int CvCity::getReligionResistance(ReligionTypes eIncoming) const
{
	int iBase = GC.getCachedINT(GD_RELIGION_RESISTANCE_BASE);
	if (getReligionCount() == 0 && (eIncoming == NO_RELIGION || eIncoming != GET_PLAYER(getOwnerINLINE()).getStateReligion()))
	{
		iBase = iBase * std::max(0, 100 + GET_PLAYER(getOwnerINLINE()).getEmptyCityResistanceModifier()) / 100;
	}
	return std::max(0, iBase + getReligionTotalDevotion());
}

// The strongest Zeal arriving here for eReligion from any trade-connected city holding it.
int CvCity::getReligionPressure(ReligionTypes eReligion, CvCity** ppSource) const
{
	PROFILE_FUNC();

	CvCity* pThis = const_cast<CvCity*>(this); // isConnectedTo takes a non-const city
	CvCity* pBestSource = NULL;
	int iBestPressure = 0;

	int iMaxDistance = std::max(1, GC.getMapINLINE().maxPlotDistance());
	int iDistanceFactor = GC.getCachedINT(GD_RELIGION_PRESSURE_DISTANCE_FACTOR);
	const bool bTargetEmpty = (getReligionCount() == 0);

	for (int iPlayer = 0; iPlayer < MAX_PLAYERS; iPlayer++)
	{
		CvPlayer& kLoopPlayer = GET_PLAYER((PlayerTypes)iPlayer);
		if (!kLoopPlayer.isAlive())
		{
			continue;
		}

		int iLoop;
		for (CvCity* pLoopCity = kLoopPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kLoopPlayer.nextCity(&iLoop))
		{
			if (pLoopCity == this || !pLoopCity->isHasReligion(eReligion))
			{
				continue;
			}

			if (!pLoopCity->isConnectedTo(pThis))
			{
				continue;
			}

			int iZeal = pLoopCity->getReligionZeal(eReligion);
			if (iZeal <= 0)
			{
				continue;
			}

			int iDistancePercent = 100 * plotDistance(getX_INLINE(), getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()) / iMaxDistance;
			int iPressure = iZeal * 100 / (100 + iDistanceFactor * iDistancePercent);

			iPressure = iPressure * getReligionDiploPercent(*pLoopCity, eReligion) / 100;

			if (bTargetEmpty)
			{
				iPressure = iPressure * std::max(0, 100 + GET_PLAYER(pLoopCity->getOwnerINLINE()).getEmptyCityPressureModifier()) / 100;
			}

			if (iPressure > iBestPressure)
			{
				iBestPressure = iPressure;
				pBestSource = pLoopCity;
			}
		}
	}

	// MOD - RI - Religion Rework: a faith a religion shock recently purged here comes back against its lingering malus
	iBestPressure = iBestPressure * getReligionReturnPercent(eReligion) / 100;
	// and a faith already followed widely presses less
	iBestPressure = iBestPressure * GC.getGameINLINE().getReligionFollowingPressurePercent(eReligion) / 100;

	if (ppSource != NULL)
	{
		*ppSource = pBestSource;
	}
	return iBestPressure;
}

// Same team: all of it. Foreign: a base share, raised by open borders, a shared state religion
// (the incoming one, on both sides) and a master/vassal link.
int CvCity::getReligionDiploPercent(const CvCity& kSource, ReligionTypes eReligion) const
{
	// MOD - START - RI - Religion Rework: within our own borders our State religion spreads far more readily
	if (kSource.getOwnerINLINE() == getOwnerINLINE() && eReligion == GET_PLAYER(getOwnerINLINE()).getStateReligion())
	{
		return GC.getCachedINT(GD_RELIGION_PRESSURE_OWN_PERCENT);
	}
	// MOD - END - RI - Religion Rework
	if (kSource.getTeam() == getTeam())
	{
		return 100;
	}

	const CvTeam& kSourceTeam = GET_TEAM(kSource.getTeam());
	int iPercent = GC.getCachedINT(GD_RELIGION_PRESSURE_FOREIGN_PERCENT);

	if (kSourceTeam.isOpenBorders(getTeam()))
	{
		iPercent += GC.getCachedINT(GD_RELIGION_PRESSURE_OPEN_BORDERS_PERCENT);
	}
	if (GET_PLAYER(kSource.getOwnerINLINE()).getStateReligion() == eReligion && GET_PLAYER(getOwnerINLINE()).getStateReligion() == eReligion)
	{
		iPercent += GC.getCachedINT(GD_RELIGION_PRESSURE_SHARED_RELIGION_PERCENT);
	}
	if (kSourceTeam.isVassal(getTeam()) || GET_TEAM(getTeam()).isVassal(kSource.getTeam()))
	{
		iPercent += GC.getCachedINT(GD_RELIGION_PRESSURE_VASSAL_PERCENT);
	}

	return std::max(0, std::min(100, iPercent));
}

// A missionary of eMissionaryOwner carrying eReligion (iSpreads = its unit's iReligionSpread):
// its owner's Zeal against this city's resistance. Certain once pressure reaches resistance,
// otherwise in proportion.
int CvCity::getMissionarySpreadChance(PlayerTypes eMissionaryOwner, ReligionTypes eReligion, int iSpreads, int* piPressure, int* piResistance) const
{
	int iZeal = GET_PLAYER(eMissionaryOwner).getReligionProjectedZeal(eReligion);

	int iPressure = iZeal * iSpreads * GC.getCachedINT(GD_RELIGION_MISSIONARY_ZEAL_PERCENT) / 10000;
	iPressure = iPressure * getReligionReturnPercent(eReligion) / 100; // MOD - RI - Religion Rework: recently purged here by a shock
	iPressure = iPressure * GC.getGameINLINE().getReligionFollowingPressurePercent(eReligion) / 100; // MOD - RI - Religion Rework: widely followed
	int iResistance = getReligionResistance(eReligion);
	if (piPressure != NULL)
	{
		*piPressure = iPressure;
	}
	if (piResistance != NULL)
	{
		*piResistance = iResistance;
	}

	if (iPressure <= 0)
	{
		return 0;
	}
	if (iPressure >= iResistance)
	{
		return 100;
	}
	return 100 * iPressure / iResistance;
}

bool CvCity::canReligionSpreadNaturally(ReligionTypes eReligion) const
{
	if (!GC.getGameINLINE().isReligionFounded(eReligion) || isHasReligion(eReligion))
	{
		return false;
	}

	const CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());
	if (kOwner.isNoNonStateReligionSpread() && kOwner.getStateReligion() != eReligion)
	{
		return false;
	}

	return true;
}

// Chance in basis points (1/100 of a percent) that eReligion spreads here this turn.
// A religion only spreads where its pressure exceeds the city's resistance; the chance then rises by
// RELIGION_SPREAD_CHANCE_SLOPE for every 100% the pressure exceeds the resistance, up to
// RELIGION_SPREAD_MAX_CHANCE - slow in contested cities, fast where a faith overwhelms one.
int CvCity::getReligionSpreadChance(ReligionTypes eReligion, CvCity** ppSource, int* piPressure, int* piResistance) const
{
	CvCity* pSource = NULL;
	int iPressure = 0;
	int iResistance = 0;
	int iChance = 0;

	if (canReligionSpreadNaturally(eReligion))
	{
		iPressure = getReligionPressure(eReligion, &pSource);
		iResistance = getReligionResistance(eReligion);

		if (iPressure > iResistance)
		{
			iChance = std::min(GC.getCachedINT(GD_RELIGION_SPREAD_MAX_CHANCE),
				GC.getCachedINT(GD_RELIGION_SPREAD_CHANCE_SLOPE) * (iPressure - iResistance) / std::max(1, iResistance)); // MOD - RI - Religion Rework
			iChance = iChance * 100 / std::max(1, GC.getGameSpeedInfo(GC.getGameINLINE().getGameSpeedType()).getVictoryDelayPercent());
		}
	}

	if (ppSource != NULL)
	{
		*ppSource = pSource;
	}
	if (piPressure != NULL)
	{
		*piPressure = iPressure;
	}
	if (piResistance != NULL)
	{
		*piResistance = iResistance;
	}
	return iChance;
}
// MOD - END - RI - Religion Rework

void CvCity::processVoteSourceBonus(VoteSourceTypes eVoteSource, bool bActive)
{
	if (!GET_PLAYER(getOwnerINLINE()).isLoyalMember(eVoteSource))
	{
		return;
	}

	if (GC.getGameINLINE().isDiploVote(eVoteSource))
	{
		ReligionTypes eReligion = GC.getGameINLINE().getVoteSourceReligion(eVoteSource);

		SpecialistTypes eSpecialist = (SpecialistTypes)GC.getVoteSourceInfo(eVoteSource).getFreeSpecialist();
		if (NO_SPECIALIST != eSpecialist)
		{
			if (NO_RELIGION == eReligion || isHasReligion(eReligion))
			{
				changeFreeSpecialistCount(eSpecialist, bActive ? 1 : -1);
			}
		}

		if (NO_RELIGION != eReligion && isHasReligion(eReligion))
		{
			for (int iYield = 0; iYield < NUM_YIELD_TYPES; ++iYield)
			{
				int iChange = GC.getVoteSourceInfo(eVoteSource).getReligionYield(iYield);
				if (!bActive)
				{
					iChange = -iChange;
				}

				if (0 != iChange)
				{
					for (int iBuilding = 0; iBuilding < GC.getNumBuildingInfos(); ++iBuilding)
					{
						if (GC.getBuildingInfo((BuildingTypes)iBuilding).getReligionType() == eReligion)
						{
							changeBuildingYieldChange((BuildingClassTypes)GC.getBuildingInfo((BuildingTypes)iBuilding).getBuildingClassType(), (YieldTypes)iYield, iChange);
						}
					}
				}
			}

			for (int iCommerce = 0; iCommerce < NUM_COMMERCE_TYPES; ++iCommerce)
			{
				int iChange = GC.getVoteSourceInfo(eVoteSource).getReligionCommerce(iCommerce);
				if (!bActive)
				{
					iChange = -iChange;
				}

				if (0 != iChange)
				{
					for (int iBuilding = 0; iBuilding < GC.getNumBuildingInfos(); ++iBuilding)
					{
						if (GC.getBuildingInfo((BuildingTypes)iBuilding).getReligionType() == eReligion)
						{
							changeBuildingCommerceChange((BuildingClassTypes)GC.getBuildingInfo((BuildingTypes)iBuilding).getBuildingClassType(), (CommerceTypes)iCommerce, iChange);
						}
					}
				}
			}
		}
	}
}


bool CvCity::isHasCorporation(CorporationTypes eIndex) const													 
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumCorporationInfos(), "eIndex expected to be < GC.getNumCorporationInfos()");
	return m_pabHasCorporation[eIndex];
}


void CvCity::setHasCorporation(CorporationTypes eIndex, bool bNewValue, bool bAnnounce, bool bArrows)
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumCorporationInfos(), "eIndex expected to be < GC.getNumCorporationInfos()");

	if (isHasCorporation(eIndex) != bNewValue)
	{
		if (bNewValue)
		{
			bool bReplacedHeadquarters = false;
			for (int iCorp = 0; iCorp < GC.getNumCorporationInfos(); ++iCorp)
			{
				if (iCorp != eIndex && isHasCorporation((CorporationTypes)iCorp))
				{
					if (GC.getGameINLINE().isCompetingCorporation((CorporationTypes)iCorp, eIndex))
					{
						if (GC.getGameINLINE().getHeadquarters((CorporationTypes)iCorp) == this)
						{
							GC.getGameINLINE().replaceCorporation((CorporationTypes)iCorp, eIndex);
							bReplacedHeadquarters = true;
						}
						else
						{
							setHasCorporation((CorporationTypes)iCorp, false, false);
						}
					}
				}
			}

			if (bReplacedHeadquarters)
			{
				return; // already set the corporation in this city
			}
		}

		m_pabHasCorporation[eIndex] = bNewValue;

		GET_PLAYER(getOwnerINLINE()).changeHasCorporationCount(eIndex, ((isHasCorporation(eIndex)) ? 1 : -1));

		CvCity* pHeadquarters = GC.getGameINLINE().getHeadquarters(eIndex);

		if (NULL != pHeadquarters)
		{
			pHeadquarters->updateCorporation();
		}

		updateCorporation();

		AI_setAssignWorkDirty(true);

		setInfoDirty(true);

		if (isHasCorporation(eIndex))
		{
			GC.getGameINLINE().makeCorporationFounded(eIndex, getOwnerINLINE());
		}

		if (bAnnounce)
		{
			for (int iI = 0; iI < MAX_PLAYERS; iI++)
			{
				if (GET_PLAYER((PlayerTypes)iI).isAlive())
				{
					if (getOwnerINLINE() == iI || GET_PLAYER((PlayerTypes)iI).hasHeadquarters(eIndex))
					{
						/* original bts code
						CvWString szBuffer = gDLL->getText("TXT_KEY_MISC_CORPORATION_SPREAD", GC.getCorporationInfo(eIndex).getTextKeyWide(), getNameKey());
						gDLL->getInterfaceIFace()->addHumanMessage(((PlayerTypes)iI), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, GC.getCorporationInfo(eIndex).getSound(), MESSAGE_TYPE_MAJOR_EVENT, GC.getCorporationInfo(eIndex).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_WHITE"), getX_INLINE(), getY_INLINE(), bArrows, bArrows); */

						if (getOwnerINLINE() == iI)
						{
							CvWStringBuffer szBonusString;
							GAMETEXT.setCorporationHelpCity(szBonusString, eIndex, this);

							CvWString szBonusList;
							bool bFirst = true;
							for (int iJ = 0; iJ < GC.getCachedINT(GD_NUM_CORPORATION_PREREQ_BONUSES); ++iJ)
							{
								int iBonus = GC.getCorporationInfo(eIndex).getPrereqBonus(iJ);
								if (iBonus != NO_BONUS)
								{
									CvWString szTemp;
									szTemp.Format(L"%s", GC.getBonusInfo((BonusTypes)iBonus).getDescription());
									setListHelp(szBonusList, L"", szTemp, L", ", bFirst);
									bFirst = false;
								}
							}

							CvWString szBuffer;
							szBuffer = gDLL->getText("TXT_KEY_MISC_CORPORATION_SPREAD_BONUS", GC.getCorporationInfo(eIndex).getTextKeyWide(), szBonusString.getCString(), getNameKey(), szBonusList.GetCString());
							gDLL->getInterfaceIFace()->addHumanMessage(((PlayerTypes)iI), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, GC.getCorporationInfo(eIndex).getSound(), MESSAGE_TYPE_MINOR_EVENT, GC.getCorporationInfo(eIndex).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_WHITE"), getX_INLINE(), getY_INLINE(), bArrows, bArrows);
						}
						// K-Mod. We don't need two announcements every time a corp spreads. So I've put the general announcement inside this 'else' block.
						else
						{
							CvWString szBuffer = gDLL->getText("TXT_KEY_MISC_CORPORATION_SPREAD", GC.getCorporationInfo(eIndex).getTextKeyWide(), getNameKey());
							gDLL->getInterfaceIFace()->addHumanMessage(((PlayerTypes)iI), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, GC.getCorporationInfo(eIndex).getSound(), MESSAGE_TYPE_MAJOR_EVENT, GC.getCorporationInfo(eIndex).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_WHITE"), getX_INLINE(), getY_INLINE(), bArrows, bArrows);
						}
						// K-Mod end
					}
				}
			}
		}

		if (bNewValue)
		{
			// Python Event
			CvEventReporter::getInstance().corporationSpread(eIndex, getOwnerINLINE(), this);
		}
		else
		{
			// Python Event
			CvEventReporter::getInstance().corporationRemove(eIndex, getOwnerINLINE(), this);
		}
	}
}


CvCity* CvCity::getTradeCity(int iIndex) const
{
	FAssert(iIndex >= 0);
	FAssert(iIndex < GC.getCachedINT(GD_MAX_TRADE_ROUTES));
	return getCity(m_paTradeCities[iIndex]);
}


int CvCity::getTradeRoutes() const
{
	int iTradeRoutes;

	iTradeRoutes = GC.getGameINLINE().getTradeRoutes();
	iTradeRoutes += GET_PLAYER(getOwnerINLINE()).getTradeRoutes();
	if (isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
	{
		iTradeRoutes += GET_PLAYER(getOwnerINLINE()).getCoastalTradeRoutes();
	}
	iTradeRoutes += getExtraTradeRoutes();

	return std::min(iTradeRoutes, GC.getMAX_TRADE_ROUTES());
}


void CvCity::clearTradeRoutes()
{
	CvCity* pLoopCity;
	int iI;

	for (iI = 0; iI < GC.getMAX_TRADE_ROUTES(); iI++)
	{
		pLoopCity = getTradeCity(iI);

		if (pLoopCity != NULL)
		{
			pLoopCity->setTradeRoute(getOwnerINLINE(), false);
		}

		m_paTradeCities[iI].reset();
	}
}


// XXX eventually, this needs to be done when roads are built/destroyed...
void CvCity::updateTradeRoutes()
{
	int* paiBestValue;
	CvCity* pLoopCity;
	int iTradeRoutes;
	int iTradeProfit;
	int iTradeProfitTrunk;
	int iValue;
	int iLoop;
	int iI, iJ, iK;

	paiBestValue = new int[GC.getMAX_TRADE_ROUTES()];

	for (iI = 0; iI < GC.getMAX_TRADE_ROUTES(); iI++)
	{
		paiBestValue[iI] = 0;
	}

	clearTradeRoutes();

	if (!isDisorder() && !isPlundered())
	{
		iTradeRoutes = getTradeRoutes();

		FAssert(iTradeRoutes <= GC.getCachedINT(GD_MAX_TRADE_ROUTES));

		for (iI = 0; iI < MAX_PLAYERS; iI++)
		{
			if (GET_PLAYER(getOwnerINLINE()).canHaveTradeRoutesWith((PlayerTypes)iI))
			{
				for (pLoopCity = GET_PLAYER((PlayerTypes)iI).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER((PlayerTypes)iI).nextCity(&iLoop))
				{
					if (pLoopCity != this)
					{
						if (!(pLoopCity->isTradeRoute(getOwnerINLINE())) || (getTeam() == GET_PLAYER((PlayerTypes)iI).getTeam()))
						{
							if (pLoopCity->plotGroup(getOwnerINLINE()) == plotGroup(getOwnerINLINE()) || GC.getCachedINT(GD_IGNORE_PLOT_GROUP_FOR_TRADE_ROUTES))
							{
								iValue = calculateTradeProfitTimes100(pLoopCity);

								for (iJ = 0; iJ < iTradeRoutes; iJ++)
								{
									if (iValue > paiBestValue[iJ])
									{
										for (iK = (iTradeRoutes - 1); iK > iJ; iK--)
										{
											paiBestValue[iK] = paiBestValue[(iK - 1)];
											m_paTradeCities[iK] = m_paTradeCities[(iK - 1)];
										}

										paiBestValue[iJ] = iValue;
										m_paTradeCities[iJ] = pLoopCity->getIDInfo();

										break;
									}
								}
							}
						}
					}
				}
			}
		}
	}

	iTradeProfit = 0;
	iTradeProfitTrunk = 0;

	for (iI = 0; iI < GC.getMAX_TRADE_ROUTES(); iI++)
	{
		pLoopCity = getTradeCity(iI);

		if (pLoopCity != NULL)
		{
			pLoopCity->setTradeRoute(getOwnerINLINE(), true);

			iTradeProfit += calculateTradeProfitTimes100(pLoopCity);
			iTradeProfitTrunk += calculateTradeProfit(pLoopCity) * 100;
		}
	}
	
	m_aDecimalTradeRouteCommerce = iTradeProfit - iTradeProfitTrunk;

	for (iI = 0; iI < NUM_YIELD_TYPES; iI++)
	{
		setTradeYield(((YieldTypes)iI), calculateTradeYield(((YieldTypes)iI), iTradeProfit) / 100); // XXX could take this out if handled when CvPlotGroup changes...
	}

	SAFE_DELETE_ARRAY(paiBestValue);
}


void CvCity::clearOrderQueue()
{
	while (headOrderQueueNode() != NULL)
	{
		popOrder(0);
	}

	if ((getTeam() == GC.getGameINLINE().getActiveTeam()) || GC.getGameINLINE().isDebugMode())
	{
		setInfoDirty(true);
	}
}


// MOD - START - K-Mod
//void CvCity::pushOrder(OrderTypes eOrder, int iData1, int iData2, bool bSave, bool bPop, bool bAppend, bool bForce)
void CvCity::pushOrder(OrderTypes eOrder, int iData1, int iData2, bool bSave, bool bPop, int iPosition, bool bForce)
// MOD - END - K-Mod
{
	OrderData order;
	bool bValid;
	bool bBuildingUnit = false;
	bool bBuildingBuilding = false;


	if (bPop)
	{
		popOrder(0);
	}

	bValid = false;

	switch (eOrder)
	{
	case ORDER_TRAIN:
		if (canTrain((UnitTypes)iData1) || bForce)
		{
			if (iData2 == -1)
			{
				iData2 = GC.getUnitInfo((UnitTypes)iData1).getDefaultUnitAIType();
			}

			// MOD - START - Unit Roles
			UnitClassTypes eUnitClass = (UnitClassTypes)GC.getUnitInfo((UnitTypes)iData1).getUnitClassType();
			CvUnitClassInfo& kUnitClass = GC.getUnitClassInfo(eUnitClass);
			for (int iMem = 0; iMem < kUnitClass.getNumRoles(); iMem++)
			{
				UnitRoleTypes eUnitRole = (UnitRoleTypes)kUnitClass.getRoles(iMem);
				GET_PLAYER(getOwnerINLINE()).changeUnitRoleMaking(eUnitRole, 1);
			}
			// MOD - END - Unit Roles
			GET_PLAYER(getOwnerINLINE()).changeUnitClassMaking(((UnitClassTypes)(GC.getUnitInfo((UnitTypes) iData1).getUnitClassType())), 1);

			area()->changeNumTrainAIUnits(getOwnerINLINE(), ((UnitAITypes)iData2), 1);
			GET_PLAYER(getOwnerINLINE()).AI_changeNumTrainAIUnits(((UnitAITypes)iData2), 1);

			bValid = true;
			bBuildingUnit = true;
			CvEventReporter::getInstance().cityBuildingUnit(this, (UnitTypes)iData1);
			if( gCityLogLevel >= 1 )
			{
				CvWString szString;
				getUnitAIString(szString, (UnitAITypes)iData2);
				logBBAI("    City %S pushes production of unit %S with UNITAI %S", getName().GetCString(), GC.getUnitInfo((UnitTypes) iData1).getDescription(), szString.GetCString() );
			}
		}
		break;

	case ORDER_CONSTRUCT:
		if (canConstruct((BuildingTypes)iData1) || bForce)
		{
			const CvBuildingInfo& kBuilding = GC.getBuildingInfo((BuildingTypes)iData1);
			GET_PLAYER(getOwnerINLINE()).changeBuildingClassMaking((BuildingClassTypes)kBuilding.getBuildingClassType(), 1);


			if (kBuilding.getSpecialBuildingType() != NO_SPECIALBUILDING)
			{
				const CvSpecialBuildingInfo& kSpecialBuilding = GC.getSpecialBuildingInfo((SpecialBuildingTypes)kBuilding.getSpecialBuildingType());
				if (kSpecialBuilding.isFeudal()) 
				{
					GET_PLAYER(getOwnerINLINE()).changeFeudalBuildingsUnderConstruction(1);
				}
			}
			
			bValid = true;
			bBuildingBuilding = true;
			CvEventReporter::getInstance().cityBuildingBuilding(this, (BuildingTypes)iData1);
			if( gCityLogLevel >= 1 )
				logBBAI("    City %S pushes production of building %S", getName().GetCString(), kBuilding.getDescription() );
		}
		break;

	case ORDER_CREATE:
		if (canCreate((ProjectTypes)iData1) || bForce)
		{
			GET_TEAM(getTeam()).changeProjectMaking(((ProjectTypes)iData1), 1);

			bValid = true;
			if( gCityLogLevel >= 1 )
				logBBAI("    City %S pushes production of project %S", getName().GetCString(), GC.getProjectInfo((ProjectTypes)iData1).getDescription() );
		}
		break;

	case ORDER_MAINTAIN:
		if (canMaintain((ProcessTypes)iData1) || bForce)
		{
			bValid = true;
			// K-Mod. For culture processes, use iData2 to flag the current culture level so that we know when to stop.
			// We could do a similar thing with research processes and tech... but lets not.
			if (isHuman() && GC.getProcessInfo((ProcessTypes)iData1).getProductionToCommerceModifier(COMMERCE_CULTURE) > 0)
			{
				FAssert(iData2 == -1);
				iData2 = getCultureLevel();
			}
			// K-Mod end
			if( gCityLogLevel >= 1 )
				logBBAI("    City %S pushes production of process %S", getName().GetCString(), GC.getProcessInfo((ProcessTypes)iData1).getDescription() );
		}
		break;

	default:
		FAssertMsg(false, "iOrder did not match a valid option");
		break;
	}

	if (!bValid)
	{
		return;
	}

	order.eOrderType = eOrder;
	order.iData1 = iData1;
	order.iData2 = iData2;
	order.bSave = bSave;

	/* original bts code
	if (bAppend)
	{
		m_orderQueue.insertAtEnd(order);
	}
	else
	{
		stopHeadOrder();
		m_orderQueue.insertAtBeginning(order);
	}

	if (!bAppend || (getOrderQueueLength() == 1))
	{
		startHeadOrder();
	} */
	// K-Mod
	if (iPosition == 0 || getOrderQueueLength() == 0)
	{
		stopHeadOrder();
		m_orderQueue.insertAtBeginning(order);
		startHeadOrder();
	}
	else if (iPosition < 0 || iPosition >= getOrderQueueLength())
		m_orderQueue.insertAtEnd(order);
	else
		m_orderQueue.insertBefore(order, m_orderQueue.nodeNum(iPosition));
	// K-Mod end

	// Why does this cause a crash???

/*	if (bBuildingUnit)
	{
		CvEventReporter::getInstance().cityBuildingUnit(this, (UnitTypes)iData1);
	}
	else if (bBuildingBuilding)
	{
		CvEventReporter::getInstance().cityBuildingBuilding(this, (BuildingTypes)iData1);
	}*/

	if ((getTeam() == GC.getGameINLINE().getActiveTeam()) || GC.getGameINLINE().isDebugMode())
	{
		setInfoDirty(true);

		if (isCitySelected())
		{
			gDLL->getInterfaceIFace()->setDirty(InfoPane_DIRTY_BIT, true );
			gDLL->getInterfaceIFace()->setDirty(SelectionButtons_DIRTY_BIT, true);
			gDLL->getInterfaceIFace()->setDirty(CityScreen_DIRTY_BIT, true);
			gDLL->getInterfaceIFace()->setDirty(PlotListButtons_DIRTY_BIT, true);
		}
	}
}


void CvCity::popOrder(int iNum, bool bFinish, bool bChoose)
{
	CLLNode<OrderData>* pOrderNode;
	CvUnit* pUnit;
	CvPlot* pRallyPlot;
	wchar szBuffer[1024];
	wchar szTempBuffer[1024];
	TCHAR szSound[1024];
	ProjectTypes eCreateProject;
	BuildingTypes eConstructBuilding;
	UnitTypes eTrainUnit;
	UnitAITypes eTrainAIUnit;
	bool bWasFoodProduction;
	bool bStart;
	bool bMessage;
	int iCount;
	int iProductionNeeded;
	int iOverflow;

	bWasFoodProduction = isFoodProduction();

	if (iNum == -1)
	{
		iNum = (getOrderQueueLength() - 1);
	}

	iCount = 0;

	pOrderNode = headOrderQueueNode();

	while (pOrderNode != NULL)
	{
		if (iCount == iNum)
		{
			break;
		}

		iCount++;

		pOrderNode = nextOrderQueueNode(pOrderNode);
	}

	if (pOrderNode == NULL)
	{
		return;
	}

	if (bFinish && pOrderNode->m_data.bSave)
	{
		//pushOrder(pOrderNode->m_data.eOrderType, pOrderNode->m_data.iData1, pOrderNode->m_data.iData2, true, false, true);
		pushOrder(pOrderNode->m_data.eOrderType, pOrderNode->m_data.iData1, pOrderNode->m_data.iData2, true, false, -1);
	}

	eTrainUnit = NO_UNIT;
	eConstructBuilding = NO_BUILDING;
	eCreateProject = NO_PROJECT;

	switch (pOrderNode->m_data.eOrderType)
	{
	case ORDER_TRAIN:
		eTrainUnit = ((UnitTypes)(pOrderNode->m_data.iData1));
		eTrainAIUnit = ((UnitAITypes)(pOrderNode->m_data.iData2));
		FAssertMsg(eTrainUnit != NO_UNIT, "eTrainUnit is expected to be assigned a valid unit type");
		FAssertMsg(eTrainAIUnit != NO_UNITAI, "eTrainAIUnit is expected to be assigned a valid unit AI type");

		// MOD - START - Unit Roles
		{
			UnitClassTypes eUnitClass = (UnitClassTypes)GC.getUnitInfo(eTrainUnit).getUnitClassType();
			CvUnitClassInfo& kUnitClass = GC.getUnitClassInfo(eUnitClass);
			for (int iMem = 0; iMem < kUnitClass.getNumRoles(); iMem++)
			{
				UnitRoleTypes eUnitRole = (UnitRoleTypes)kUnitClass.getRoles(iMem);
				GET_PLAYER(getOwnerINLINE()).changeUnitRoleMaking(eUnitRole, -1);
			}
		}
		// MOD - END - Unit Roles
		GET_PLAYER(getOwnerINLINE()).changeUnitClassMaking(((UnitClassTypes)(GC.getUnitInfo(eTrainUnit).getUnitClassType())), -1);

		area()->changeNumTrainAIUnits(getOwnerINLINE(), eTrainAIUnit, -1);
		GET_PLAYER(getOwnerINLINE()).AI_changeNumTrainAIUnits(eTrainAIUnit, -1);

		if (bFinish)
		{
			iProductionNeeded = getProductionNeeded(eTrainUnit);

			// max overflow is the value of the item produced (to eliminate prebuild exploits)
			iOverflow = getUnitProduction(eTrainUnit) - iProductionNeeded;
			int iMaxOverflow = std::max(iProductionNeeded, getCurrentProductionDifference(false, false));
			// UNOFFICIAL_PATCH Start
			int iLostProduction = std::max(0, iOverflow - iMaxOverflow);
			iOverflow = std::min(iMaxOverflow, iOverflow);
			if (iOverflow > 0)
			{
				changeOverflowProduction(iOverflow, getProductionModifier(eTrainUnit));
			}

			/* original code (this stuff has been moved)
			setUnitProduction(eTrainUnit, 0);
			setUnitProductionTime(eTrainUnit, 0); // unofficial patch

			// * Limited which production modifiers affect gold from production overflow. 1/3
			iLostProduction *= getBaseYieldRateModifier(YIELD_PRODUCTION);
			iLostProduction /= std::max(1, getBaseYieldRateModifier(YIELD_PRODUCTION, getProductionModifier(eTrainUnit)));

			int iProductionGold = ((iLostProduction * GC.getCachedINT(GD_MAXED_UNIT_GOLD_PERCENT)) / 100);
			// UNOFFICIAL_PATCH End
			if (iProductionGold > 0)
			{
				GET_PLAYER(getOwnerINLINE()).changeGold(iProductionGold);
			} */

			// K-Mod. use excess production to build more of the same unit
			int iToBuild = 1 + iLostProduction / iProductionNeeded;
			int iBuilt = 0;
			for (iBuilt = 0; iBuilt < iToBuild; iBuilt++)
			{
				// original build code
				pUnit = GET_PLAYER(getOwnerINLINE()).initUnit(eTrainUnit, getX_INLINE(), getY_INLINE(), eTrainAIUnit);
				FAssertMsg(pUnit != NULL, "pUnit is expected to be assigned a valid unit object");

				pUnit->finishMoves();

				addProductionExperience(pUnit);

				pRallyPlot = getRallyPlot();

				if (pRallyPlot != NULL)
				{
					pUnit->getGroup()->pushMission(MISSION_MOVE_TO, pRallyPlot->getX_INLINE(), pRallyPlot->getY_INLINE());
				}

				if (isHuman())
				{
					if (GET_PLAYER(getOwnerINLINE()).isOption(PLAYEROPTION_START_AUTOMATED))
					{
						pUnit->automate(AUTOMATE_BUILD);
					}

					if (GET_PLAYER(getOwnerINLINE()).isOption(PLAYEROPTION_MISSIONARIES_AUTOMATED))
					{
						pUnit->automate(AUTOMATE_RELIGION);
					}
				}

				CvEventReporter::getInstance().unitBuilt(this, pUnit);

				if( gCityLogLevel >= 1 )
				{
					CvWString szString;
					getUnitAIString(szString, pUnit->AI_getUnitAIType());
					logBBAI("    City %S finishes production of unit %S with UNITAI %S", getName().GetCString(), pUnit->getName(0).GetCString(), szString.GetCString() );
				}

				if (GC.getUnitInfo(eTrainUnit).getDomainType() == DOMAIN_AIR)
				{
					if (plot()->countNumAirUnits(getTeam()) > getAirUnitCapacity(getTeam()))
					{
						pUnit->jumpToNearestValidPlot();  // can destroy unit
					}
				}
				// end original build code
				if (!canTrain(eTrainUnit))
					break; //  can't build any more.
			}
			iLostProduction -= iProductionNeeded * (iBuilt-1);
			FAssert(iLostProduction >= 0);

			if (iLostProduction > 0 && canTrain(eTrainUnit))
			{
				FAssert(iLostProduction < iProductionNeeded);
				setUnitProduction(eTrainUnit, iLostProduction);
				iLostProduction = 0;
			}
			else
				setUnitProduction(eTrainUnit, 0);
			setUnitProductionTime(eTrainUnit, 0);

			if (iLostProduction > 0)
			{
				iLostProduction *= getBaseYieldRateModifier(YIELD_PRODUCTION);
				iLostProduction /= std::max(1, getBaseYieldRateModifier(YIELD_PRODUCTION, getProductionModifier(eTrainUnit)));

				int iProductionGold = iLostProduction * GC.getCachedINT(GD_MAXED_UNIT_GOLD_PERCENT) / 100;
				if (iProductionGold > 0)
				{
					// MOD - START - Excess Gold Bugfix
					// Note from Joshua Sjoding (2013-02-02): I don't know under what circumstances this was ever
					//   intended to work, but it creates a real problem for our limited unit classes. There is
					//   way too much gold getting generated from this. I wish I understand the original purpose
					//   of this.
					//GET_PLAYER(getOwnerINLINE()).changeGold(iProductionGold);
					// MOD - END - Excess Gold Bugfix
				}
			}

			// If we finished more than one of this unit in one shot,
			// then we should pop more than one entry of this unit in the queue.
			{
				int iCount = 0;
				CLLNode<OrderData>* pLoopNode = headOrderQueueNode();
				while (pLoopNode && iBuilt > 1)
				{
					const OrderData& kLoopData = pLoopNode->m_data;
					if (pLoopNode != pOrderNode &&
						kLoopData.eOrderType == ORDER_TRAIN &&
						kLoopData.iData1 == pOrderNode->m_data.iData1 &&
						kLoopData.iData2 == pOrderNode->m_data.iData2)
					{
						// Since we aren't 'finishing' these orders, repeated orders will need to be re-created manually.
						if (kLoopData.bSave)
						{
							pushOrder(kLoopData.eOrderType, kLoopData.iData1, kLoopData.iData2, true, false, -1);
						}
						// Move on to the next node before we pop the order - but don't increment iCount.
						pLoopNode = nextOrderQueueNode(pLoopNode);
						popOrder(iCount);
						iBuilt--;
						/* pLoopNode = headOrderQueueNode();
						iCount = 0; */
					}
					else
					{
						pLoopNode = nextOrderQueueNode(pLoopNode);
						iCount++;
					}
				}
			}
			// K-Mod end
		}
		break;

	case ORDER_CONSTRUCT:
		{
			eConstructBuilding = ((BuildingTypes)(pOrderNode->m_data.iData1));

			const CvBuildingInfo& kBuilding = GC.getBuildingInfo(eConstructBuilding);
			GET_PLAYER(getOwnerINLINE()).changeBuildingClassMaking(((BuildingClassTypes)(kBuilding.getBuildingClassType())), -1);
			
			if (kBuilding.getSpecialBuildingType() != NO_SPECIALBUILDING)
			{
				const CvSpecialBuildingInfo& kSpecialBuilding = GC.getSpecialBuildingInfo((SpecialBuildingTypes) kBuilding.getSpecialBuildingType());
				if (kSpecialBuilding.isFeudal()) 
				{
					GET_PLAYER(getOwnerINLINE()).changeFeudalBuildingsUnderConstruction(-1);
				}
			}

			if (bFinish)
			{
	/*************************************************************************************************/
	/* UNOFFICIAL_PATCH                       10/08/09                  davidlallen & jdog5000       */
	/*                                                                                               */
	/* Bugfix                                                                                        */
	/*************************************************************************************************/
	/* original bts code
				if (GET_PLAYER(getOwnerINLINE()).isBuildingClassMaxedOut(((BuildingClassTypes)(GC.getBuildingInfo(eConstructBuilding).getBuildingClassType())), 1))
	*/
				if (GET_PLAYER(getOwnerINLINE()).isBuildingClassMaxedOut(((BuildingClassTypes)(kBuilding.getBuildingClassType())), GC.getBuildingClassInfo((BuildingClassTypes)(GC.getBuildingInfo(eConstructBuilding).getBuildingClassType())).getExtraPlayerInstances()))
	/*************************************************************************************************/
	/* UNOFFICIAL_PATCH                         END                                                  */
	/*************************************************************************************************/
				{
					GET_PLAYER(getOwnerINLINE()).removeBuildingClass((BuildingClassTypes)(kBuilding.getBuildingClassType()));
				}

				setNumRealBuilding(eConstructBuilding, getNumRealBuilding(eConstructBuilding) + 1);

				iProductionNeeded = getProductionNeeded(eConstructBuilding);
				// max overflow is the value of the item produced (to eliminate prebuild exploits)
				int iOverflow = getBuildingProduction(eConstructBuilding) - iProductionNeeded;
				int iMaxOverflow = std::max(iProductionNeeded, getCurrentProductionDifference(false, false));
				// UNOFFICIAL_PATCH Start
				int iLostProduction = std::max(0, iOverflow - iMaxOverflow);
				iOverflow = std::min(iMaxOverflow, iOverflow);
				if (iOverflow > 0)
				{
					changeOverflowProduction(iOverflow, getProductionModifier(eConstructBuilding));
				}
				setBuildingProduction(eConstructBuilding, 0);
	/*************************************************************************************************/
	/* UNOFFICIAL_PATCH                       06/10/10                           EmperorFool         */
	/*                                                                                               */
	/* Bugfix                                                                                        */
	/*************************************************************************************************/
				setBuildingProductionTime(eConstructBuilding, 0);
	/*************************************************************************************************/
	/* UNOFFICIAL_PATCH                         END                                                  */
	/*************************************************************************************************/

				// * Limited which production modifiers affect gold from production overflow. 2/3
				iLostProduction *= getBaseYieldRateModifier(YIELD_PRODUCTION);
				iLostProduction /= std::max(1, getBaseYieldRateModifier(YIELD_PRODUCTION, getProductionModifier(eConstructBuilding)));

				int iProductionGold = ((iLostProduction * GC.getCachedINT(GD_MAXED_BUILDING_GOLD_PERCENT)) / 100);
				// UNOFFICIAL_PATCH End
				if (iProductionGold > 0)
				{
					GET_PLAYER(getOwnerINLINE()).changeGold(iProductionGold);
				}

				// MOD - START - RI - Slavery in DLL
				GET_PLAYER(getOwnerINLINE()).doSlaveBuildingBuilt(this, eConstructBuilding);
				// MOD - END - RI - Slavery in DLL
				CvEventReporter::getInstance().buildingBuilt(this, eConstructBuilding);

	/************************************************************************************************/
	/* BETTER_BTS_AI_MOD                      10/02/09                                jdog5000      */
	/*                                                                                              */
	/* AI logging                                                                                   */
	/************************************************************************************************/
				if( gCityLogLevel >= 1 )
				{
					logBBAI("    City %S finishes production of building %S", getName().GetCString(), GC.getBuildingInfo(eConstructBuilding).getDescription() );
				}
	/************************************************************************************************/
	/* BETTER_BTS_AI_MOD                       END                                                  */
	/************************************************************************************************/
			}
			break;
		}
	case ORDER_CREATE:
		eCreateProject = ((ProjectTypes)(pOrderNode->m_data.iData1));

		GET_TEAM(getTeam()).changeProjectMaking(eCreateProject, -1);

		if (bFinish)
		{
			// Event reported to Python before the project is built, so that we can show the movie before awarding free techs, for example
			CvEventReporter::getInstance().projectBuilt(this, eCreateProject);

			GET_TEAM(getTeam()).changeProjectCount(eCreateProject, 1);

			if (GC.getProjectInfo(eCreateProject).isSpaceship())
			{
				bool needsArtType = true;
				VictoryTypes eVictory = (VictoryTypes)GC.getProjectInfo(eCreateProject).getVictoryPrereq();

				if (NO_VICTORY != eVictory && GET_TEAM(getTeam()).canLaunch(eVictory))
				{
					if (isHuman())
					{
						CvPopupInfo* pInfo = NULL;

						if (GC.getGameINLINE().isNetworkMultiPlayer())
						{
							pInfo = new CvPopupInfo(BUTTONPOPUP_LAUNCH, GC.getProjectInfo(eCreateProject).getVictoryPrereq());
						}
						else
						{
							pInfo = new CvPopupInfo(BUTTONPOPUP_PYTHON_SCREEN, eCreateProject);
							pInfo->setText(L"showSpaceShip");
							needsArtType = false;
						}

						gDLL->getInterfaceIFace()->addPopup(pInfo, getOwnerINLINE());
					}
					else
					{
						GET_PLAYER(getOwnerINLINE()).AI_launch(eVictory);
					}
				}
				else
				{
					//show the spaceship progress
					if(isHuman())
					{
						if(!GC.getGameINLINE().isNetworkMultiPlayer())
						{
							CvPopupInfo* pInfo = new CvPopupInfo(BUTTONPOPUP_PYTHON_SCREEN, eCreateProject);
							pInfo->setText(L"showSpaceShip");
							gDLL->getInterfaceIFace()->addPopup(pInfo, getOwnerINLINE());
							needsArtType = false;
						}
					}
				}

				if(needsArtType)
				{
                    int defaultArtType = GET_TEAM(getTeam()).getProjectDefaultArtType(eCreateProject);
					int projectCount = GET_TEAM(getTeam()).getProjectCount(eCreateProject);
					GET_TEAM(getTeam()).setProjectArtType(eCreateProject, projectCount - 1, defaultArtType);
				}
			}

			iProductionNeeded = getProductionNeeded(eCreateProject);
			// max overflow is the value of the item produced (to eliminate pre-build exploits)
			iOverflow = getProjectProduction(eCreateProject) - iProductionNeeded;
			int iMaxOverflow = std::max(iProductionNeeded, getCurrentProductionDifference(false, false));
			// UNOFFICIAL_PATCH Start
			int iLostProduction = std::max(0, iOverflow - iMaxOverflow);
			iOverflow = std::min(iMaxOverflow, iOverflow);
			if (iOverflow > 0)
			{
				changeOverflowProduction(iOverflow, getProductionModifier(eCreateProject));
			}
			setProjectProduction(eCreateProject, 0);


			// * Limited which production modifiers affect gold from production overflow. 3/3
			iLostProduction *= getBaseYieldRateModifier(YIELD_PRODUCTION);
			iLostProduction /= std::max(1, getBaseYieldRateModifier(YIELD_PRODUCTION, getProductionModifier(eCreateProject)));

			int iProductionGold = ((iLostProduction * GC.getCachedINT(GD_MAXED_PROJECT_GOLD_PERCENT)) / 100);
			// UNOFFICIAL_PATCH End
			if (iProductionGold > 0)
			{
				GET_PLAYER(getOwnerINLINE()).changeGold(iProductionGold);
			}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      10/02/09                                jdog5000      */
/*                                                                                              */
/* AI logging                                                                                   */
/************************************************************************************************/
			if( gCityLogLevel >= 1 )
			{
				logBBAI("    City %S finishes production of project %S", getName().GetCString(), GC.getProjectInfo(eCreateProject).getDescription() );
			}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
		}
		break;

	case ORDER_MAINTAIN:
		break;

	default:
		FAssertMsg(false, "pOrderNode->m_data.eOrderType is not a valid option");
		break;
	}

	if (pOrderNode == headOrderQueueNode())
	{
		bStart = true;
		stopHeadOrder();
	}
	else
	{
		bStart = false;
	}

	m_orderQueue.deleteNode(pOrderNode);
	pOrderNode = NULL;

	if (bStart)
	{
		startHeadOrder();
	}

	if ((getTeam() == GC.getGameINLINE().getActiveTeam()) || GC.getGameINLINE().isDebugMode())
	{
		setInfoDirty(true);

		if (isCitySelected())
		{
			gDLL->getInterfaceIFace()->setDirty(InfoPane_DIRTY_BIT, true );
			gDLL->getInterfaceIFace()->setDirty(SelectionButtons_DIRTY_BIT, true);
			gDLL->getInterfaceIFace()->setDirty(CityScreen_DIRTY_BIT, true);
		}
	}

	bMessage = false;

	if (bChoose)
	{
		if (getOrderQueueLength() == 0)
		{
			if (!isHuman() || isProductionAutomated())
			{
				AI_chooseProduction();
			}
			else
			{
				if (bWasFoodProduction)
				{
					AI_assignWorkingPlots();
				}

				chooseProduction(eTrainUnit, eConstructBuilding, eCreateProject, bFinish);

				bMessage = true;
			}
		}
	}

	LPCSTR szIcon = NULL;

	if (bFinish && !bMessage)
	{
		if (eTrainUnit != NO_UNIT)
		{
			swprintf(szBuffer, gDLL->getText(((isLimitedUnitClass((UnitClassTypes)(GC.getUnitInfo(eTrainUnit).getUnitClassType()))) ? "TXT_KEY_MISC_TRAINED_UNIT_IN_LIMITED" : "TXT_KEY_MISC_TRAINED_UNIT_IN"), GC.getUnitInfo(eTrainUnit).getTextKeyWide(), getNameKey()).GetCString());
			strcpy( szSound, GC.getUnitInfo(eTrainUnit).getArtInfo(0,GET_PLAYER(getOwnerINLINE()).getCurrentEra(), NO_UNIT_ARTSTYLE)->getTrainSound() );
			szIcon = GET_PLAYER(getOwnerINLINE()).getUnitButton(eTrainUnit);
		}
		else if (eConstructBuilding != NO_BUILDING)
		{
			swprintf(szBuffer, gDLL->getText(((isLimitedWonderClass((BuildingClassTypes)(GC.getBuildingInfo(eConstructBuilding).getBuildingClassType()))) ? "TXT_KEY_MISC_CONSTRUCTED_BUILD_IN_LIMITED" : "TXT_KEY_MISC_CONSTRUCTED_BUILD_IN"), GC.getBuildingInfo(eConstructBuilding).getTextKeyWide(), getNameKey()).GetCString());
			strcpy(szSound, GC.getBuildingInfo(eConstructBuilding).getConstructSound());
			szIcon = GC.getBuildingInfo(eConstructBuilding).getButton();
		}
		else if (eCreateProject != NO_PROJECT)
		{
			swprintf(szBuffer, gDLL->getText(((isLimitedProject(eCreateProject)) ? "TXT_KEY_MISC_CREATED_PROJECT_IN_LIMITED" : "TXT_KEY_MISC_CREATED_PROJECT_IN"), GC.getProjectInfo(eCreateProject).getTextKeyWide(), getNameKey()).GetCString());
			strcpy(szSound, GC.getProjectInfo(eCreateProject).getCreateSound());
			szIcon = GC.getProjectInfo(eCreateProject).getButton();
		}
		if (isProduction())
		{
			swprintf(szTempBuffer, gDLL->getText(((isProductionLimited()) ? "TXT_KEY_MISC_WORK_HAS_BEGUN_LIMITED" : "TXT_KEY_MISC_WORK_HAS_BEGUN"), getProductionNameKey()).GetCString());
			wcscat(szBuffer, szTempBuffer);
		}
		gDLL->getInterfaceIFace()->addHumanMessage(getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, szSound, MESSAGE_TYPE_MINOR_EVENT, szIcon, (ColorTypes)GC.getInfoTypeForString("COLOR_WHITE"), getX_INLINE(), getY_INLINE(), true, true);
	}

	if ((getTeam() == GC.getGameINLINE().getActiveTeam()) || GC.getGameINLINE().isDebugMode())
	{
		setInfoDirty(true);

		if (isCitySelected())
		{
			gDLL->getInterfaceIFace()->setDirty(InfoPane_DIRTY_BIT, true );
			gDLL->getInterfaceIFace()->setDirty(SelectionButtons_DIRTY_BIT, true);
			gDLL->getInterfaceIFace()->setDirty(CityScreen_DIRTY_BIT, true);
			gDLL->getInterfaceIFace()->setDirty(PlotListButtons_DIRTY_BIT, true);
		}
	}
}


void CvCity::startHeadOrder()
{
	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	if (pOrderNode != NULL)
	{
		if (pOrderNode->m_data.eOrderType == ORDER_MAINTAIN)
		{
			processProcess(((ProcessTypes)(pOrderNode->m_data.iData1)), 1);
		}

		AI_setAssignWorkDirty(true);
	}
}


void CvCity::stopHeadOrder()
{
	CLLNode<OrderData>* pOrderNode = headOrderQueueNode();

	if (pOrderNode != NULL)
	{
		if (pOrderNode->m_data.eOrderType == ORDER_MAINTAIN)
		{
			processProcess(((ProcessTypes)(pOrderNode->m_data.iData1)), -1);
		}
	}
}


int CvCity::getOrderQueueLength()
{
	return m_orderQueue.getLength();
}


OrderData* CvCity::getOrderFromQueue(int iIndex)
{
	CLLNode<OrderData>* pOrderNode;

	pOrderNode = m_orderQueue.nodeNum(iIndex);

	if (pOrderNode != NULL)
	{
		return &(pOrderNode->m_data);
	}
	else
	{
		return NULL;
	}
}


CLLNode<OrderData>* CvCity::nextOrderQueueNode(CLLNode<OrderData>* pNode) const
{
	return m_orderQueue.next(pNode);
}


CLLNode<OrderData>* CvCity::headOrderQueueNode() const
{
	return m_orderQueue.head();
}

int CvCity::getNumOrdersQueued() const
{
	return m_orderQueue.getLength();
}

OrderData CvCity::getOrderData(int iIndex) const
{
	int iCount = 0;
	CLLNode<OrderData>* pNode = headOrderQueueNode();
	while (pNode != NULL)
	{
		if (iIndex == iCount)
		{
			return pNode->m_data;
		}
		iCount++;
		pNode = nextOrderQueueNode(pNode);
	}
	OrderData kData;
	kData.eOrderType = NO_ORDER;
	kData.iData1 = -1;
	kData.iData2 = -1;
	kData.bSave = false;
	return kData;
}

void CvCity::setWallOverridePoints(const std::vector< std::pair<float, float> >& kPoints)
{
	m_kWallOverridePoints = kPoints;
	setLayoutDirty(true);
}


const std::vector< std::pair<float, float> >& CvCity::getWallOverridePoints() const
{
	return m_kWallOverridePoints;
}

// Protected Functions...

void CvCity::doGrowth()
{
	int iDiff;

	if (GC.getUSE_DO_GROWTH_CALLBACK()) // K-Mod. block unused python callbacks
	{
		CyCity* pyCity = new CyCity(this);
		CyArgsList argsList;
		argsList.add(gDLL->getPythonIFace()->makePythonObject(pyCity));	// pass in city class
		long lResult=0;
		gDLL->getPythonIFace()->callFunction(PYGameModule, "doGrowth", argsList.makeFunctionArgs(), &lResult);
		delete pyCity;	// python fxn must not hold on to this pointer 
		if (lResult == 1)
		{
			return;
		}
	}

	iDiff = foodDifference();

	changeFood(iDiff);
	changeFoodKept(iDiff);

	setFoodKept(range(getFoodKept(), 0, ((growthThreshold() * getMaxFoodKeptPercent()) / 100)));

	if (getFood() >= growthThreshold())
	{
		// MOD - START - City Growth Limits
		// if (AI_isEmphasizeAvoidGrowth())
		if (!isGrowthAllowed())
		// MOD - END - City Growth Limits
		{
			setFood(growthThreshold());
		}
		else
		{
			changeFood(-(std::max(0, (growthThreshold() - getFoodKept()))));
			changePopulation(1);

			// ONEVENT - City growth
			CvEventReporter::getInstance().cityGrowth(this, getOwnerINLINE());
		}
	}
	else if (getFood() < 0)
	{
		changeFood(-(getFood()));

		if (getPopulation() > 1)
		{
			changePopulation(-1);
			// MOD - START - Core Game Events
			applyGameEvent(GAMEEVENT_STARVATION);
			// MOD - END - Core Game Events
		}
	}
}


void CvCity::doCulture()
{
	if (GC.getUSE_DO_CULTURE_CALLBACK()) // K-Mod. block unused python callbacks
	{
		CyCity* pyCity = new CyCity(this);
		CyArgsList argsList;
		argsList.add(gDLL->getPythonIFace()->makePythonObject(pyCity));	// pass in city class
		long lResult=0;
		gDLL->getPythonIFace()->callFunction(PYGameModule, "doCulture", argsList.makeFunctionArgs(), &lResult);
		delete pyCity;	// python fxn must not hold on to this pointer 
		if (lResult == 1)
		{
			return;
		}
	}

/**
*** K-Mod, 26/sep/10, 31/oct/10, Karadoc
*** Trade culture
**/
	CvCity* pLoopCity;
	int iI, iLevel;

	iLevel = getCultureLevel();
	if (iLevel > 0)
	{
		// add up the culture contribution for each player before applying it
		// so that we avoid excessive calls to change culture and reduce rounding errors
		int iTradeCultureTimes100[MAX_PLAYERS] = {};

		for (iI = 0; iI < GC.getMAX_TRADE_ROUTES(); iI++)
		{
			pLoopCity = getTradeCity(iI);

			if(pLoopCity != NULL)
			{
				// foreign and domestic
				//if (pLoopCity->getOwnerINLINE() != getOwnerINLINE())
				{
					iTradeCultureTimes100[pLoopCity->getOwnerINLINE()]+= pLoopCity->getTradeCultureRateTimes100(iLevel);
				}
			}
		}
		for (iI = 0; iI < MAX_PLAYERS; iI++)
		{
			if (iTradeCultureTimes100[iI] > 0)
			{
				// plot culture only.
				//changeCultureTimes100((PlayerTypes)iI, iTradeCultureTimes100[iI], false, false);
				doPlotCultureTimes100(false, (PlayerTypes)iI, iTradeCultureTimes100[iI], false);
			}
		}
	}
/*
** K-Mod END
*/
	changeCultureTimes100(getOwnerINLINE(), getCommerceRateTimes100(COMMERCE_CULTURE), false, true);
}


// MOD - START - RI - Culture Gap Bridging
// Plots a city may put culture on within iRange, indexed (iDX + iRange) * (2 * iRange + 1) + (iDY + iRange).
// Eligible = a potential work plot for the city's area (the K-Mod rule), or both plots of a cardinal-cardinal or
// cardinal-diagonal opposite pair around it are - so a one-tile gap between two eligible bands (mid-strait) is bridged.
// Bridging reads only the base eligibility, so it never chains across wider water. Each plot's base check runs once.
static void riPlotCultureEligibility(const CvCity& kCity, int iRange, std::vector<bool>& abEligible)
{
	// (dx1, dy1, dx2, dy2): cardinal-cardinal, or a cardinal against either diagonal flanking its opposite.
	// Diagonal-diagonal pairs are excluded so a bay corner is not bridged by its two diagonals alone.
	static const int aaiPairs[10][4] =
	{
		{-1,  0,  1,  0}, { 0, -1,  0,  1},	// W-E, S-N
		{-1,  0,  1,  1}, {-1,  0,  1, -1},	// W-NE, W-SE
		{ 1,  0, -1,  1}, { 1,  0, -1, -1},	// E-NW, E-SW
		{ 0,  1,  1, -1}, { 0,  1, -1, -1},	// N-SE, N-SW
		{ 0, -1,  1,  1}, { 0, -1, -1,  1}	// S-NE, S-NW
	};
	const int iWidth = 2 * iRange + 1;
	std::vector<bool> abBase(iWidth * iWidth, false);
	abEligible.assign(iWidth * iWidth, false);

	for (int iDX = -iRange; iDX <= iRange; iDX++)
	{
		for (int iDY = -iRange; iDY <= iRange; iDY++)
		{
			if (kCity.cultureDistance(iDX, iDY) <= iRange)
			{
				CvPlot* pLoopPlot = plotXY(kCity.getX_INLINE(), kCity.getY_INLINE(), iDX, iDY);
				if (pLoopPlot != NULL && pLoopPlot->isPotentialCityWorkForArea(kCity.area()))
				{
					abBase[(iDX + iRange) * iWidth + (iDY + iRange)] = true;
				}
			}
		}
	}

	for (int iDX = -iRange; iDX <= iRange; iDX++)
	{
		for (int iDY = -iRange; iDY <= iRange; iDY++)
		{
			int iIndex = (iDX + iRange) * iWidth + (iDY + iRange);
			if (abBase[iIndex])
			{
				abEligible[iIndex] = true;
				continue;
			}
			if (kCity.cultureDistance(iDX, iDY) > iRange)
			{
				continue;
			}
			for (int iPair = 0; iPair < 10; iPair++)
			{
				int iX1 = iDX + aaiPairs[iPair][0], iY1 = iDY + aaiPairs[iPair][1];
				int iX2 = iDX + aaiPairs[iPair][2], iY2 = iDY + aaiPairs[iPair][3];
				if (abs(iX1) <= iRange && abs(iY1) <= iRange && abs(iX2) <= iRange && abs(iY2) <= iRange
					&& abBase[(iX1 + iRange) * iWidth + (iY1 + iRange)]
					&& abBase[(iX2 + iRange) * iWidth + (iY2 + iRange)])
				{
					abEligible[iIndex] = true;
					break;
				}
			}
		}
	}
}
// MOD - END - RI - Culture Gap Bridging

// This function has essentially been rewriten for K-Mod. (and it use to not be 'times 100')
// A note about scale: the city plot itself gets roughly 10x culture. The outer edges of the cultural influence get 1x culture (ie. the influence that extends beyond the borders).
//void CvCity::doPlotCulture(bool bUpdate, PlayerTypes ePlayer, int iCultureRate)
void CvCity::doPlotCultureTimes100(bool bUpdate, PlayerTypes ePlayer, int iCultureRateTimes100, bool bCityCulture)
{
	CultureLevelTypes eCultureLevel = (CultureLevelTypes)0;

	if (GC.getUSE_DO_PLOT_CULTURE_CALLBACK()) // K-Mod. block unused python callbacks
	{
		CyCity* pyCity = new CyCity(this);
		CyArgsList argsList;
		argsList.add(gDLL->getPythonIFace()->makePythonObject(pyCity));	// pass in city class
		argsList.add(bUpdate);
		argsList.add(ePlayer);
		//argsList.add(iCultureRate);
		argsList.add(iCultureRateTimes100/100); // K-Mod
		long lResult=0;
		gDLL->getPythonIFace()->callFunction(PYGameModule, "doPlotCulture", argsList.makeFunctionArgs(), &lResult);
		delete pyCity;	// python fxn must not hold on to this pointer 
		if (lResult == 1)
		{
			return;
		}
	}

	FAssert(NO_PLAYER != ePlayer);

	if (getOwnerINLINE() == ePlayer)
	{
		eCultureLevel = getCultureLevel();
	}
	else
	{
		for (int iI = (GC.getNumCultureLevelInfos() - 1); iI > 0; iI--)
		{
			if (getCultureTimes100(ePlayer) >= 100 * GC.getGameINLINE().getCultureThreshold((CultureLevelTypes)iI))
			{
				eCultureLevel = (CultureLevelTypes)iI;
				break;
			}
		}
	}

/**
*** K-Mod, 30/oct/10, Karadoc
*** increased culture range, added a percentage based distance bonus (decreasing the importance flat rate bonus).
**/
	// (original bts code deleted)

	// Experimental culture profile...
	// Ae^(-bx). A = 10 (no effect), b = log(full_range_ratio)/range, x = distance from centre
	//
	// (iScale-1)(iDistance - iRange)^2/(iRange^2) + 1   // This approximates the exponential pretty well
	// In our case, 10^(-x/R), where x is distance, and R is max range. So it's 10 times culture at the centre compared to the edge.
	const int iScale = 10;
	const int iCultureRange = eCultureLevel + 3;

	//const int iOuterRatio = 10; // Ratio of culture added at centre vs culture added at max range.
	//const double iB = log((double)iOuterRatio)/iCultureRange;

	// free culture bonus for cities
	iCultureRateTimes100+= bCityCulture ? 400 : 0;

	// note, original code had "if (getCultureTimes100(ePlayer) > 0)". I took that part out.
	if (eCultureLevel != NO_CULTURELEVEL &&	(std::abs(iCultureRateTimes100*iScale) >= 100 || bCityCulture))
	{
		// MOD - START - RI - Culture Gap Bridging
		std::vector<bool> abEligible;
		riPlotCultureEligibility(*this, iCultureRange, abEligible);
		// MOD - END - RI - Culture Gap Bridging
		for (int iDX = -iCultureRange; iDX <= iCultureRange; iDX++)
		{
			for (int iDY = -iCultureRange; iDY <= iCultureRange; iDY++)
			{
				int iDistance = cultureDistance(iDX, iDY);

				if (iDistance <= iCultureRange)
				{
					CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

					if (pLoopPlot != NULL)
					{
						if (abEligible[(iDX + iCultureRange) * (2 * iCultureRange + 1) + (iDY + iCultureRange)]) // MOD - RI - Culture Gap Bridging
						{
							//int iCultureToAdd = (int)(iScale*iCultureRateTimes100*exp(-iB*iDistance)/100);
							// approxately = culture * ( (iScale-1)(iDistance - iRange)^2/(iRange^2) + 1 )

							// Cast to double to avoid overflow. (The world-builder can add a lot of culture in one hit.)
                            int delta = iDistance-iCultureRange;
							int iCultureToAdd = static_cast<int>(iCultureRateTimes100 * static_cast<double>((iScale-1)*delta*delta + iCultureRange*iCultureRange) / (100.0*iCultureRange*iCultureRange));

							pLoopPlot->changeCulture(ePlayer, iCultureToAdd, (bUpdate || !(pLoopPlot->isOwned())));
						}
					}
				}
			}
		}
	}
/*
** K-Mod end
*/
}

// MOD - START - RI - Model Plot Culture Loss
// Plot culture a city's own culture accumulation (0 up to fCulture, in whole culture) is modelled to have put on a plot at
// culture distance iDistance, by the same profile doPlotCultureTimes100 grows it with: each unit of city culture gained
// adds g(d, R) = (9*(d-R)^2 + R^2) / R^2 to plots within range R, and R = culture level + 3 depends only on the city
// culture reached, so the sum splits exactly over the culture level bands.
static double riModelPlotCulture(int iDistance, double fCulture)
{
	CvGame& kGame = GC.getGameINLINE();
	int iNumLevels = GC.getNumCultureLevelInfos();
	double fTotal = 0.0;

	for (int iLevel = 0; iLevel < iNumLevels; iLevel++)
	{
		double fBandStart = (iLevel == 0) ? 0.0 : (double)kGame.getCultureThreshold((CultureLevelTypes)iLevel);
		if (fCulture <= fBandStart)
		{
			break;
		}
		double fBandEnd = (iLevel + 1 < iNumLevels) ? (double)kGame.getCultureThreshold((CultureLevelTypes)(iLevel + 1)) : fCulture;
		double fShare = std::min(fCulture, fBandEnd) - fBandStart;
		int iRange = iLevel + 3;
		if (fShare > 0.0 && iDistance <= iRange)
		{
			int iDelta = iDistance - iRange;
			fTotal += fShare * (9.0 * iDelta * iDelta + (double)iRange * iRange) / ((double)iRange * iRange);
		}
	}
	return fTotal;
}

// A city's culture for ePlayer dropped from iOldCultureTimes100 to iNewCultureTimes100 (a transfer or penalty, e.g.
// BarbCiv / Revolutions / a negative event). Each plot in the old culture footprint gives back what this city is modelled
// to have contributed for that culture - never more than the plot holds, which also absorbs non-city sources (IDW, trade
// culture) and other cities of the same player, whose shares are left alone.
// Free city culture (+4/turn, owner only, not part of city culture) is modelled from the turns the current owner has held
// the city, spread over the level bands in proportion to the culture in each, and the same fraction of it is removed.
void CvCity::doPlotCultureLossTimes100(PlayerTypes ePlayer, int iOldCultureTimes100, int iNewCultureTimes100)
{
	if (iOldCultureTimes100 <= 0 || iNewCultureTimes100 >= iOldCultureTimes100)
	{
		return;
	}

	CvGame& kGame = GC.getGameINLINE();
	double fOld = iOldCultureTimes100 / 100.0;
	double fNew = std::max(0, iNewCultureTimes100) / 100.0;
	double fLostFraction = (fOld - fNew) / fOld;

	// footprint at the culture level the old value reached (the widest range this culture was spread with)
	int iOldLevel = 0;
	for (int iLevel = GC.getNumCultureLevelInfos() - 1; iLevel > 0; iLevel--)
	{
		if (iOldCultureTimes100 >= 100 * kGame.getCultureThreshold((CultureLevelTypes)iLevel))
		{
			iOldLevel = iLevel;
			break;
		}
	}
	const int iCultureRange = iOldLevel + 3;

	// free city culture goes to the owner only; count just the current owner's tenure
	int iFreeTurns = (ePlayer == getOwnerINLINE()) ? std::max(0, kGame.getGameTurn() - getGameTurnAcquired()) : 0;

	// MOD - START - RI - Culture Gap Bridging
	std::vector<bool> abEligible;
	riPlotCultureEligibility(*this, iCultureRange, abEligible);
	// MOD - END - RI - Culture Gap Bridging

	for (int iDX = -iCultureRange; iDX <= iCultureRange; iDX++)
	{
		for (int iDY = -iCultureRange; iDY <= iCultureRange; iDY++)
		{
			int iDistance = cultureDistance(iDX, iDY);
			if (iDistance > iCultureRange)
			{
				continue;
			}
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			if (pLoopPlot == NULL || !abEligible[(iDX + iCultureRange) * (2 * iCultureRange + 1) + (iDY + iCultureRange)]) // MOD - RI - Culture Gap Bridging
			{
				continue;
			}
			int iPlotCulture = pLoopPlot->getCulture(ePlayer);
			if (iPlotCulture <= 0)
			{
				continue;
			}

			double fModelOld = riModelPlotCulture(iDistance, fOld);
			double fLoss = fModelOld - riModelPlotCulture(iDistance, fNew);
			if (iFreeTurns > 0)
			{
				// 4 culture per turn held, weighted over the bands like the culture itself: 4 * N * Model(d, old) / old
				fLoss += 4.0 * iFreeTurns * (fModelOld / fOld) * fLostFraction;
			}

			int iLoss = std::min(iPlotCulture, (int)std::min(fLoss, (double)MAX_INT));
			if (iLoss > 0)
			{
				pLoopPlot->changeCulture(ePlayer, -iLoss, true);
			}
		}
	}
}
// MOD - END - RI - Model Plot Culture Loss

bool CvCity::doCheckProduction()
{
	CLLNode<OrderData>* pOrderNode;
	OrderData* pOrder;
	UnitTypes eUpgradeUnit;
	int iUpgradeProduction;
	int iProductionGold;
	CvWString szBuffer;
	int iI;
	bool bOK = true;

	for (iI = 0; iI < GC.getNumUnitInfos(); iI++)
	{
		if (getUnitProduction((UnitTypes)iI) > 0)
		{
			if (GET_PLAYER(getOwnerINLINE()).isProductionMaxedUnitClass((UnitClassTypes)(GC.getUnitInfo((UnitTypes)iI).getUnitClassType())))
			{
				iProductionGold = ((getUnitProduction((UnitTypes)iI) * GC.getCachedINT(GD_MAXED_UNIT_GOLD_PERCENT)) / 100);

				if (iProductionGold > 0)
				{
					GET_PLAYER(getOwnerINLINE()).changeGold(iProductionGold);

					szBuffer = gDLL->getText("TXT_KEY_MISC_LOST_WONDER_PROD_CONVERTED", getNameKey(), GC.getUnitInfo((UnitTypes)iI).getTextKeyWide(), iProductionGold);
					gDLL->getInterfaceIFace()->addHumanMessage(getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_WONDERGOLD", MESSAGE_TYPE_MINOR_EVENT, GC.getCommerceInfo(COMMERCE_GOLD).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), getX_INLINE(), getY_INLINE(), true, true);
				}

				setUnitProduction(((UnitTypes)iI), 0);
			}
		}
	}

	for (iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		if (getBuildingProduction((BuildingTypes)iI) > 0)
		{
			if (GET_PLAYER(getOwnerINLINE()).isProductionMaxedBuildingClass((BuildingClassTypes)(GC.getBuildingInfo((BuildingTypes)iI).getBuildingClassType())))
			{
				iProductionGold = ((getBuildingProduction((BuildingTypes)iI) * GC.getCachedINT(GD_MAXED_BUILDING_GOLD_PERCENT)) / 100);

				if (iProductionGold > 0)
				{
					GET_PLAYER(getOwnerINLINE()).changeGold(iProductionGold);

					szBuffer = gDLL->getText("TXT_KEY_MISC_LOST_WONDER_PROD_CONVERTED", getNameKey(), GC.getBuildingInfo((BuildingTypes)iI).getTextKeyWide(), iProductionGold);
					gDLL->getInterfaceIFace()->addHumanMessage(getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_WONDERGOLD", MESSAGE_TYPE_MINOR_EVENT, GC.getCommerceInfo(COMMERCE_GOLD).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), getX_INLINE(), getY_INLINE(), true, true);
				}

				setBuildingProduction(((BuildingTypes)iI), 0);
			}
		}
	}

	for (iI = 0; iI < GC.getNumProjectInfos(); iI++)
	{
		if (getProjectProduction((ProjectTypes)iI) > 0)
		{
			if (GET_PLAYER(getOwnerINLINE()).isProductionMaxedProject((ProjectTypes)iI))
			{
				iProductionGold = ((getProjectProduction((ProjectTypes)iI) * GC.getCachedINT(GD_MAXED_PROJECT_GOLD_PERCENT)) / 100);

				if (iProductionGold > 0)
				{
					GET_PLAYER(getOwnerINLINE()).changeGold(iProductionGold);

					szBuffer = gDLL->getText("TXT_KEY_MISC_LOST_WONDER_PROD_CONVERTED", getNameKey(), GC.getProjectInfo((ProjectTypes)iI).getTextKeyWide(), iProductionGold);
					gDLL->getInterfaceIFace()->addHumanMessage(getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_WONDERGOLD", MESSAGE_TYPE_MINOR_EVENT, GC.getCommerceInfo(COMMERCE_GOLD).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), getX_INLINE(), getY_INLINE(), true, true);
				}

				setProjectProduction(((ProjectTypes)iI), 0);
			}
		}
	}

	if (!isProduction() && !isDisorder() && isHuman() && !isProductionAutomated())
	{
		chooseProduction();
		return bOK;
	}

	for (iI = 0; iI < GC.getNumUnitInfos(); iI++)
	{
		if (getFirstUnitOrder((UnitTypes)iI) != -1)
		{
			eUpgradeUnit = allUpgradesAvailable((UnitTypes)iI);

			if ((eUpgradeUnit != NO_UNIT) && (!GC.getUnitInfo((UnitTypes)iI).isIgnoreUpgrades()))
			{
				FAssertMsg(eUpgradeUnit != iI, "eUpgradeUnit is expected to be different from iI");
				iUpgradeProduction = getUnitProduction((UnitTypes)iI);
				setUnitProduction(((UnitTypes)iI), 0);
				setUnitProduction(eUpgradeUnit, iUpgradeProduction);

				pOrderNode = headOrderQueueNode();

				while (pOrderNode != NULL)
				{
					if (pOrderNode->m_data.eOrderType == ORDER_TRAIN)
					{
						if (pOrderNode->m_data.iData1 == iI)
						{
							// MOD - START - Unit Roles
							UnitClassTypes eUnitClass = (UnitClassTypes)GC.getUnitInfo((UnitTypes)(pOrderNode->m_data.iData1)).getUnitClassType();
							CvUnitClassInfo& kUnitClass = GC.getUnitClassInfo(eUnitClass);
							for (int iMem = 0; iMem < kUnitClass.getNumRoles(); iMem++)
							{
								UnitRoleTypes eUnitRole = (UnitRoleTypes)kUnitClass.getRoles(iMem);
								GET_PLAYER(getOwnerINLINE()).changeUnitRoleMaking(eUnitRole, -1);
							}
							// MOD - END - Unit Roles
							GET_PLAYER(getOwnerINLINE()).changeUnitClassMaking(((UnitClassTypes)(GC.getUnitInfo((UnitTypes)(pOrderNode->m_data.iData1)).getUnitClassType())), -1);
							// FAssert(false, "B");
							pOrderNode->m_data.iData1 = eUpgradeUnit;
							if (GET_PLAYER(getOwnerINLINE()).AI_unitValue(eUpgradeUnit, ((UnitAITypes)(pOrderNode->m_data.iData2)), area()) == 0)
							{
								area()->changeNumTrainAIUnits(getOwnerINLINE(), ((UnitAITypes)(pOrderNode->m_data.iData2)), -1);
								GET_PLAYER(getOwnerINLINE()).AI_changeNumTrainAIUnits(((UnitAITypes)(pOrderNode->m_data.iData2)), -1);
								pOrderNode->m_data.iData2 = GC.getUnitInfo(eUpgradeUnit).getDefaultUnitAIType();
								area()->changeNumTrainAIUnits(getOwnerINLINE(), ((UnitAITypes)(pOrderNode->m_data.iData2)), 1);
								GET_PLAYER(getOwnerINLINE()).AI_changeNumTrainAIUnits(((UnitAITypes)(pOrderNode->m_data.iData2)), 1);
							}
							// MOD - START - Unit Roles
							UnitClassTypes eUnitClassNew = (UnitClassTypes)GC.getUnitInfo((UnitTypes)(pOrderNode->m_data.iData1)).getUnitClassType();
							CvUnitClassInfo& kUnitClassNew = GC.getUnitClassInfo(eUnitClassNew);
							for (int iMem2 = 0; iMem2 < kUnitClassNew.getNumRoles(); iMem2++)
							{
								UnitRoleTypes eUnitRole2 = (UnitRoleTypes)kUnitClassNew.getRoles(iMem2);
								GET_PLAYER(getOwnerINLINE()).changeUnitRoleMaking(eUnitRole2, 1);
							}
							// MOD - END - Unit Roles
							GET_PLAYER(getOwnerINLINE()).changeUnitClassMaking(((UnitClassTypes)(GC.getUnitInfo((UnitTypes)(pOrderNode->m_data.iData1)).getUnitClassType())), 1);
							// FAssert(false, "A");
						}
					}

					pOrderNode = nextOrderQueueNode(pOrderNode);
				}
			}
		}
	}

	for (iI = (getOrderQueueLength() - 1); iI >= 0; iI--)
	{
		pOrder = getOrderFromQueue(iI);

		if (pOrder != NULL)
		{
			if (!canContinueProduction(*pOrder))
			{
				popOrder(iI, false, true);
				bOK = false;
			}
		}
	}

	return bOK;
}


void CvCity::doProduction(bool bAllowNoProduction)
{
	if (GC.getUSE_DO_PRODUCTION_CALLBACK()) // K-Mod. block unused python callbacks
	{
		CyCity* pyCity = new CyCity(this);
		CyArgsList argsList;
		argsList.add(gDLL->getPythonIFace()->makePythonObject(pyCity));	// pass in city class
		long lResult=0;
		gDLL->getPythonIFace()->callFunction(PYGameModule, "doProduction", argsList.makeFunctionArgs(), &lResult);
		delete pyCity;	// python fxn must not hold on to this pointer 
		if (lResult == 1)
		{
			return;
		}
	}

	if (!isHuman() || isProductionAutomated())
	{
		if (!GC.getGameINLINE().isOption(GAMEOPTION_NO_REVOLUTIONS))
		{
			int iMargin = 0;
			int iCitySeparatism = getCitySeparatism();
			int iCitySeparatismTemp = getCitySeparatismTemp();

			if (iCitySeparatism - iCitySeparatismTemp > iMargin)
			{
				AI_setChooseProductionDirty(true);
			}
		}

		if (!isProduction() || isProductionProcess() || AI_isChooseProductionDirty())
		{
			AI_chooseProduction();
		}
	}

	if (!bAllowNoProduction && !isProduction())
	{
		return;
	}

	if (isProductionProcess())
	{
		// K-Mod. End the culture process if our borders have expanded.
		// (This function is called after "doResearch" etc.)
		const OrderData& order = headOrderQueueNode()->m_data;
		if (order.iData2 > 0 && GC.getProcessInfo((ProcessTypes)order.iData1).getProductionToCommerceModifier(COMMERCE_CULTURE) > 0 && getCultureLevel() > order.iData2)
		{
			popOrder(0, false, true);
		}
		// K-Mod end
		return;
	}

	if (isDisorder())
	{
		return;
	}

	if (isProduction())
	{
		changeProduction(getCurrentProductionDifference(false, true));
		setOverflowProduction(0);
		setFeatureProduction(0);

		if (getProduction() >= getProductionNeeded())
		{
			popOrder(0, true, true);
		}
	}
	else
	{
		changeOverflowProduction(getCurrentProductionDifference(false, false), getProductionModifier());
	}
}


void CvCity::doDecay()
{
	int iI;

	for (iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		BuildingTypes eBuilding = (BuildingTypes) iI;
		if (getProductionBuilding() != eBuilding)
		{
			if (getBuildingProduction(eBuilding) > 0)
			{
				changeBuildingProductionTime(eBuilding, 1);

				if (isHuman())
				{
					int iGameSpeedPercent = GC.getGameSpeedInfo(GC.getGameINLINE().getGameSpeedType()).getConstructPercent();
					if (100 * getBuildingProductionTime(eBuilding) > GC.getCachedINT(GD_BUILDING_PRODUCTION_DECAY_TIME) * iGameSpeedPercent)
					{
						int iProduction = getBuildingProduction(eBuilding);
						setBuildingProduction(eBuilding, iProduction - (iProduction * (100 - GC.getCachedINT(GD_BUILDING_PRODUCTION_DECAY_PERCENT)) + iGameSpeedPercent - 1) / iGameSpeedPercent);
					}
				}
			}
			else
			{
				setBuildingProductionTime(eBuilding, 0);
			}
		}
	}

	for (iI = 0; iI < GC.getNumUnitInfos(); iI++)
	{
		UnitTypes eUnit = (UnitTypes) iI;
		if (getProductionUnit() != eUnit)
		{
			if (getUnitProduction(eUnit) > 0)
			{
				changeUnitProductionTime(eUnit, 1);

				if (isHuman())
				{
					int iGameSpeedPercent = GC.getGameSpeedInfo(GC.getGameINLINE().getGameSpeedType()).getTrainPercent();
					if (100 * getUnitProductionTime(eUnit) > GC.getCachedINT(GD_UNIT_PRODUCTION_DECAY_TIME) * iGameSpeedPercent)
					{
						int iProduction = getUnitProduction(eUnit);
						setUnitProduction(eUnit, iProduction - (iProduction * (100 - GC.getCachedINT(GD_UNIT_PRODUCTION_DECAY_PERCENT)) + iGameSpeedPercent - 1) / iGameSpeedPercent);
					}
				}
			}
			else
			{
				setUnitProductionTime(eUnit, 0);
			}
		}
	}
}


// MOD - START - RI - Religion Rework
// Moves a temporary religion change one decay step towards 0.
// iDecayPercent of the current value per turn at normal speed, slower as unit training is (iTrainPercent)
static int decayReligionChange(int iValue, int iDecayPercent, int iTrainPercent)
{
	if (iValue == 0)
	{
		return 0;
	}

	int iStep = std::max(1, abs(iValue) * iDecayPercent / std::max(1, iTrainPercent));
	return (iValue > 0) ? std::max(0, iValue - iStep) : std::min(0, iValue + iStep);
}
// MOD - END - RI - Religion Rework

void CvCity::doReligion()
{
	if (GC.getUSE_DO_RELIGION_CALLBACK()) // K-Mod. block unused python callbacks
	{
		CyCity* pyCity = new CyCity(this);
		CyArgsList argsList;
		argsList.add(gDLL->getPythonIFace()->makePythonObject(pyCity));	// pass in city class
		long lResult=0;
		gDLL->getPythonIFace()->callFunction(PYGameModule, "doReligion", argsList.makeFunctionArgs(), &lResult);
		delete pyCity;	// python fxn must not hold on to this pointer
		if (lResult == 1)
		{
			return;
		}
	}

	// MOD - START - RI - Religion Rework
	int iDecayPercent = GC.getCachedINT(GD_RELIGION_TEMP_DECAY_PERCENT);
	int iTrainPercent = GC.getGameSpeedInfo(GC.getGameINLINE().getGameSpeedType()).getTrainPercent();
	for (int iI = 0; iI < GC.getNumReligionInfos(); iI++)
	{
		m_paiReligionZealChange[iI] = decayReligionChange(m_paiReligionZealChange[iI], iDecayPercent, iTrainPercent);
		m_paiReligionDevotionChange[iI] = decayReligionChange(m_paiReligionDevotionChange[iI], iDecayPercent, iTrainPercent);
	}

	// Apostasy: a dented faith may lapse
	for (int iI = 0; iI < GC.getNumReligionInfos(); iI++)
	{
		ReligionTypes eReligion = (ReligionTypes)iI;
		int iApostasy = getReligionApostasyChance(eReligion);
		if (iApostasy > 0 && GC.getGameINLINE().getSorenRandNum(10000, "Religion Apostasy") < iApostasy)
		{
			setHasReligion(eReligion, false, true, true);
			if (GET_PLAYER(getOwnerINLINE()).isHuman())
			{
				CvWString szBuffer = gDLL->getText("TXT_KEY_RELIGION_APOSTASY_LAPSED", GC.getReligionInfo(eReligion).getTextKeyWide(), getNameKey());
				gDLL->getInterfaceIFace()->addHumanMessage(getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_NOSPREAD", MESSAGE_TYPE_MINOR_EVENT, GC.getReligionInfo(eReligion).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_WARNING_TEXT"), getX_INLINE(), getY_INLINE(), true, true);
			}
		}
	}

	// Work out every chance before rolling, so a religion arriving this turn
	// doesn't raise resistance for the religions rolled after it.
	std::vector<int> aiChance(GC.getNumReligionInfos(), 0);
	for (int iI = 0; iI < GC.getNumReligionInfos(); iI++)
	{
		aiChance[iI] = getReligionSpreadChance((ReligionTypes)iI);
	}

	for (int iI = 0; iI < GC.getNumReligionInfos(); iI++)
	{
		if (aiChance[iI] > 0 && GC.getGameINLINE().getSorenRandNum(10000, "Religion Spread") < aiChance[iI])
		{
			setHasReligion((ReligionTypes)iI, true, true, true);
		}
	}

	// Zeal moves every turn (founding bonus, temporary changes, other civs' wonders, Secularization)
	updateReligionHappiness();
	// and so does Devotion, which pays our priests
	updateSpecialistCommerce();
	// MOD - END - RI - Religion Rework
}


void CvCity::doGreatPeople()
{
	if (GC.getUSE_DO_GREAT_PEOPLE_CALLBACK()) // K-Mod. block unused python callbacks
	{
		CyCity* pyCity = new CyCity(this);
		CyArgsList argsList;
		argsList.add(gDLL->getPythonIFace()->makePythonObject(pyCity));	// pass in city class
		long lResult=0;
		gDLL->getPythonIFace()->callFunction(PYGameModule, "doGreatPeople", argsList.makeFunctionArgs(), &lResult);
		delete pyCity;	// python fxn must not hold on to this pointer 
		if (lResult == 1)
		{
			return;
		}
	}

	if (isDisorder())
	{
		return;
	}

	changeGreatPeopleProgress(getGreatPeopleRate());

	// MOD - START - RI - GP per-type truncation fix
	// advc.001c: Apply rate modifier to per-unit progress, matching how total progress is accumulated.
	// Store per-unit progress at the same 100x scale as the total (getGreatPeopleRate = base * modifier,
	// no /100) so a small per-type rate isn't truncated to 0 (e.g. rate 1 * 75% modifier / 100 == 0),
	// which left a total accumulating past the threshold with no type ever selected.
	int iTotalGreatPeopleRateModifier = getTotalGreatPeopleRateModifier();
	for (int iI = 0; iI < GC.getNumUnitInfos(); iI++)
	{
		changeGreatPeopleUnitProgress(((UnitTypes)iI), getGreatPeopleUnitRate((UnitTypes)iI) * iTotalGreatPeopleRateModifier);
	}
	// MOD - END - RI - GP per-type truncation fix

	if (getGreatPeopleProgress() >= GET_PLAYER(getOwnerINLINE()).greatPeopleThreshold(false))
	{
		// MOD - START - RI - GP roll must fit getSorenRandNum's 16-bit range
		// Per-type points are stored at 100x scale and their sum can exceed MAX_UNSIGNED_SHORT (65535),
		// which getSorenRandNum() silently truncates - wrecking the type distribution. Scale every bucket
		// down by the smallest divisor that makes the sum fit, and roll against the sum of the *scaled*
		// buckets (never rawTotal/divisor: independent floors lose remainder, so a roll past the last
		// bucket could select nothing). Divisor stays 1 - exact, stock behaviour - until the sum tops
		// 65535. A uniform divisor preserves the type proportions.
		int iRawTotalUnitProgress = 0;
		for (int iI = 0; iI < GC.getNumUnitInfos(); iI++)
		{
			iRawTotalUnitProgress += getGreatPeopleUnitProgress((UnitTypes)iI);
		}
		int iRandDivisor = (iRawTotalUnitProgress / MAX_UNSIGNED_SHORT) + 1;

		int iTotalGreatPeopleUnitProgress = 0;
		for (int iI = 0; iI < GC.getNumUnitInfos(); iI++)
		{
			iTotalGreatPeopleUnitProgress += getGreatPeopleUnitProgress((UnitTypes)iI) / iRandDivisor;
		}
		// MOD - END - RI - GP roll must fit getSorenRandNum's 16-bit range

		int iGreatPeopleUnitRand = GC.getGameINLINE().getSorenRandNum(iTotalGreatPeopleUnitProgress, "Great Person");

		UnitTypes eGreatPeopleUnit = NO_UNIT;
		for (int iI = 0; iI < GC.getNumUnitInfos(); iI++)
		{
			int iUnitProgress = getGreatPeopleUnitProgress((UnitTypes)iI) / iRandDivisor; // MOD - RI - scaled to match the roll basis
			if (iGreatPeopleUnitRand < iUnitProgress)
			{
				eGreatPeopleUnit = ((UnitTypes)iI);
				break;
			}
			else
			{
				iGreatPeopleUnitRand -= iUnitProgress;
			}
		}

		if (eGreatPeopleUnit != NO_UNIT)
		{
			changeGreatPeopleProgress(-(GET_PLAYER(getOwnerINLINE()).greatPeopleThreshold(false)) * 100);

			for (int iI = 0; iI < GC.getNumUnitInfos(); iI++)
			{
				setGreatPeopleUnitProgress(((UnitTypes)iI), 0);
			}

			// MOD - START - Unique Great People (Mexico)
			UnitClassTypes eUnitClass = (UnitClassTypes)GC.getUnitInfo(eGreatPeopleUnit).getUnitClassType();
			UnitTypes iUniqueUnit = (UnitTypes)GC.getCivilizationInfo((CivilizationTypes)GET_PLAYER(getOwnerINLINE()).getCivilizationType()).getCivilizationUnits((int)eUnitClass);
			eGreatPeopleUnit = (UnitTypes)((iUniqueUnit != NO_UNIT) ? iUniqueUnit : eGreatPeopleUnit);
			// MOD - END - Unique Great People (Mexico)

			createGreatPeople(eGreatPeopleUnit, true, false);
		}
	}
}


void CvCity::doMeltdown()
{
	CvWString szBuffer;
	int iI;

	if (GC.getUSE_DO_MELTDOWN_CALLBACK()) // K-Mod. block unused python callbacks
	{
		CyCity* pyCity = new CyCity(this);
		CyArgsList argsList;
		argsList.add(gDLL->getPythonIFace()->makePythonObject(pyCity));	// pass in city class
		long lResult=0;
		gDLL->getPythonIFace()->callFunction(PYGameModule, "doMeltdown", argsList.makeFunctionArgs(), &lResult);
		delete pyCity;	// python fxn must not hold on to this pointer 
		if (lResult == 1)
		{
			return;
		}
	}

	for (iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		if (getNumBuilding((BuildingTypes)iI) > 0)
		{
			if (GC.getBuildingInfo((BuildingTypes)iI).getNukeExplosionRand() != 0)
			{
				if (GC.getGameINLINE().getSorenRandNum(GC.getBuildingInfo((BuildingTypes)iI).getNukeExplosionRand(), "Meltdown!!!") == 0)
				{
					if (getNumRealBuilding((BuildingTypes)iI) > 0)
					{
						setNumRealBuilding(((BuildingTypes)iI), 0);
					}
					//plot()->nukeExplosion(1);
					plot()->nukeExplosion(1, 0, false); // K-Mod

					szBuffer = gDLL->getText("TXT_KEY_MISC_MELTDOWN_CITY", getNameKey());
					gDLL->getInterfaceIFace()->addHumanMessage(getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_MELTDOWN", MESSAGE_TYPE_MINOR_EVENT, ARTFILEMGR.getInterfaceArtInfo("INTERFACE_UNHEALTHY_PERSON")->getPath(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), getX_INLINE(), getY_INLINE(), true, true);

					break;
				}
			}
		}
	}
}

// MOD - START - RI - Rebellions without barbarians
// The chance doSlaveRebellion rolls against each turn, out of 10000; 0 when rebellions can't happen here.
int CvCity::getRebellionChance() const
{
	const CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());

	// Rebels are barbarian units, and barbarians don't rebel against barbarians. The No Barbarians option doesn't
	// stop rebellions: they have their own toggle (No Rebellions), and the barbarian player exists either way.
	if (GC.getGameINLINE().isOption(GAMEOPTION_NO_REBELLIONS) || kOwner.isBarbarian())
	{
		return 0;
	}

	if (kOwner.isSlavery())
	{
		return (kOwner.getSlaveRebellionChance() + getSlaveRebellionChance()) * std::max(0, 100 + getSlaveRebellionModifier()) / 100;
	}
	else if (kOwner.isPeasantRebellion())
	{
		return getPeasantRebellionChance();
	}

	return 0;
}
// MOD - END - RI - Rebellions without barbarians

// MOD - START - RI - Slavery in DLL
// Formerly SlaveryRebellion.py (onCityDoTurn). Under a slavery civic the city's slaves may rise up, and under a
// civic allowing peasant rebellions its peasants may, as barbarian units two to three tiles away. The chances
// come from the civic (CvCivicInfo::getSlaveRebellionChance) and the city's buildings. Slave rebels are drawn
// in the style of a random captured slave's culture; peasant rebels in the rebelling civilization's style.
void CvCity::doSlaveRebellion()
{
	CvGame& kGame = GC.getGameINLINE();
	CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());

	// MOD - START - RI - Rebellions without barbarians
	int iChance = getRebellionChance();	// out of 10000
	// MOD - END - RI - Rebellions without barbarians

	if (iChance <= 0 || kGame.getSorenRandNum(10000, "Rebellion possibility") >= iChance)
	{
		return;
	}

	bool bSlavery = kOwner.isSlavery();

	// Spawn ring: distance 2-3 by the original component's metric, int(sqrt(dx^2 + dy^2) + sqrt(0.5)),
	// with the 3x3 core counting as 1.
	static const int aiRingDistance[4][4] = {{1, 1, 2, 3}, {1, 1, 2, 3}, {2, 2, 3, 4}, {3, 3, 4, 4}};
	std::vector<CvPlot*> apSpawnPlots;

	for (int iDX = -3; iDX <= 3; iDX++)
	{
		for (int iDY = -3; iDY <= 3; iDY++)
		{
			int iDistance = aiRingDistance[abs(iDX)][abs(iDY)];
			if (iDistance < 2 || iDistance > 3)
			{
				continue;
			}

			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			if (pLoopPlot == NULL || pLoopPlot->getOwnerINLINE() != getOwnerINLINE() || pLoopPlot->getArea() != getArea() || pLoopPlot->isCity())
			{
				continue;
			}

			if (!pLoopPlot->isFlatlands() && !pLoopPlot->isHills())
			{
				continue;
			}

			// Not on tiles with non-barbarian units, and not next to another player's territory
			bool bFree = (pLoopPlot->area()->getNumCities() > 0);

			for (int iI = 0; bFree && iI < pLoopPlot->getNumUnits(); iI++)
			{
				if (pLoopPlot->getUnitByIndex(iI)->getOwnerINLINE() != BARBARIAN_PLAYER)
				{
					bFree = false;
				}
			}

			for (int iI = 0; bFree && iI < MAX_PLAYERS; iI++)
			{
				if (iI != getOwnerINLINE() && GET_PLAYER((PlayerTypes) iI).isAlive() && pLoopPlot->isAdjacentPlayer((PlayerTypes) iI, true))
				{
					bFree = false;
				}
			}

			if (bFree)
			{
				apSpawnPlots.push_back(pLoopPlot);
			}
		}
	}

	if (apSpawnPlots.empty())
	{
		return;
	}

	int iMaxRebels = (getPopulation() < 3) ? 1 : getPopulation();
	int iNumRebels = (iMaxRebels > 1) ? 1 + kGame.getSorenRandNum(iMaxRebels, "Number of extra units spawned by rebellion") : 1;
	CvPlot* pSpawnPlot = apSpawnPlots[kGame.getSorenRandNum((int) apSpawnPlots.size(), "Rebellion spawning plot")];

	CvPlayer& kBarbarian = GET_PLAYER(BARBARIAN_PLAYER);
	CvUnit* pLastRebel = NULL;
	int iSpawned = 0;

	// The unit type depends only on the owner's techs, so every rebel gets the same one; only the look varies
	UnitTypes eRebel = bSlavery ? kOwner.getSlaveRebelUnit() : kOwner.getPeasantRebelUnit();
	if (eRebel == NO_UNIT)
	{
		return;
	}

	for (int iI = 0; iI < iNumRebels; iI++)
	{
		int iStyle = bSlavery ? kOwner.pickSlaveArtStyle() : GC.getCivilizationInfo(kOwner.getCivilizationType()).getUnitArtStyleType();

		CvUnit* pRebel = kBarbarian.initUnit(eRebel, pSpawnPlot->getX_INLINE(), pSpawnPlot->getY_INLINE(), UNITAI_ATTACK_CITY_LEMMING, NO_DIRECTION, iStyle);
		if (pRebel == NULL)
		{
			continue;
		}

		// Immobile for a turn; free to pass the Great Wall
		pRebel->setImmobileTimer(2);
		pRebel->setIgnoreObstacle(true);
		pLastRebel = pRebel;
		iSpawned++;
	}

	if (pLastRebel == NULL)
	{
		return;
	}

	CvWString szBuffer = gDLL->getText(bSlavery ? "TXT_KEY_SLAVERY_REBELLION_MESSAGE" : "TXT_KEY_PEASANT_REBELLION_MESSAGE", getNameKey());
	gDLL->getInterfaceIFace()->addHumanMessage(getOwnerINLINE(), true, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_REVOLTSTART", MESSAGE_TYPE_INFO, pLastRebel->getButton(), (ColorTypes) GC.getInfoTypeForString("COLOR_RED"), pSpawnPlot->getX_INLINE(), pSpawnPlot->getY_INLINE(), true, true);
}
// MOD - END - RI - Slavery in DLL

// MOD - START - Epidemics
// Epidemic system by Mexico
void CvCity::doEpidemic()
{
	CvWString szMessage;

	if (isImmune())
	{
		if (isEpidemic())
		{
			doEndEpidemic();
		}
		else
		{
			changeEpidemicTurns(1);
		}
		return;
	}

	int finalSpreadChance = getEpidemicProbability();

	if (finalSpreadChance <= 0)
	{
		if (isEpidemic())
		{
			doEndEpidemic();
		}
		return;
	}

	int randRate = 0;
	int rounds = std::max(1,GC.getEPIDEMIC_RANDOM_ROUND());

	for (int i=0; i<rounds; i++)
	{
		randRate += GC.getGameINLINE().getSorenRandNum(GC.getEPIDEMIC_RAND_BASE(),"Epidemic spread chance generator");
	}
	randRate /= rounds;

	if (randRate <= finalSpreadChance)
	{
		// Epidemic code

		// Display message if epidemic is started
		bool bTrade = false;
		CvCity* pLoopCity;		
		if (getEpidemicTurns() == 0)
		{
			for (int iI = 0; iI < GC.getMAX_TRADE_ROUTES(); iI++)
			{

				pLoopCity = getTradeCity(iI);
				if (pLoopCity != NULL)
				{
					if(pLoopCity->isEpidemic())
					{
						bTrade = true;
					}
				}
			}
			if (bTrade == true)
			{
				szMessage = gDLL->getText("TXT_KEY_EPIDEMIC_STRIKE_TRADE", getName().GetCString());
			}	
			else
			{
				szMessage = gDLL->getText("TXT_KEY_EPIDEMIC_STRIKE", getName().GetCString());
			}
			gDLL->getInterfaceIFace()->addHumanMessage(getOwnerINLINE(), false, GC.getCachedINT(GD_EVENT_MESSAGE_TIME), szMessage, "AS2D_DESTROY", MESSAGE_TYPE_MAJOR_EVENT, ARTFILEMGR.getInterfaceArtInfo("EPIDEMIC_START")->getPath(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), getX_INLINE(), getY_INLINE(), true, true);
		}

		// do somethig wrong : kill a citizens! - but don't go under min size
		int kpt = GC.getCachedINT(GD_EPIDEMIC_KILL_PER_TURN);
		int oldPop = getPopulation();
		int minPop = GC.getCachedINT(GD_EPIDEMIC_MIN_CITY_SIZE);
		if (oldPop > minPop)
		{
			setPopulation(std::max(minPop,oldPop-kpt));
			szMessage = gDLL->getText("TXT_KEY_EPIDEMIC_KILL", getName().GetCString(), getPopulation());
			gDLL->getInterfaceIFace()->addHumanMessage(getOwnerINLINE(), false, GC.getCachedINT(GD_EVENT_MESSAGE_TIME), szMessage, NULL, MESSAGE_TYPE_MAJOR_EVENT, ARTFILEMGR.getInterfaceArtInfo("EPIDEMIC_KILL")->getPath(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), getX_INLINE(), getY_INLINE(), true, true);
		}

		changeEpidemicTurns(1);

		// MOD - START - RI - Epidemic Unit Damage
		// Non-mechanized combat units in the city are weakened, but never below the damage cap
		int iUnitDamage = GC.getCachedINT(GD_EPIDEMIC_CITY_DAMAGE_PER_TURN);
		int iMaxUnitDamage = GC.getCachedINT(GD_EPIDEMIC_MAX_UNIT_DAMAGE);
		if (iUnitDamage > 0)
		{
			bool bUnitDamaged = false;
			CLLNode<IDInfo>* pUnitNode = plot()->headUnitNode();
			while (pUnitNode != NULL)
			{
				CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
				pUnitNode = plot()->nextUnitNode(pUnitNode);

				if (pLoopUnit->canFight() && !pLoopUnit->isMechUnit() && pLoopUnit->getDamage() < iMaxUnitDamage)
				{
					pLoopUnit->setDamage(std::min(iMaxUnitDamage, pLoopUnit->getDamage() + iUnitDamage));
					bUnitDamaged = true;
				}
			}

			if (bUnitDamaged)
			{
				szMessage = gDLL->getText("TXT_KEY_EPIDEMIC_CITY_UNIT_DAMAGED", getNameKey());
				gDLL->getInterfaceIFace()->addHumanMessage(getOwnerINLINE(), false, GC.getCachedINT(GD_EVENT_MESSAGE_TIME), szMessage, NULL, MESSAGE_TYPE_MINOR_EVENT, ARTFILEMGR.getInterfaceArtInfo("EPIDEMIC_KILL")->getPath(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), getX_INLINE(), getY_INLINE(), true, true);
			}
		}
		// MOD - END - RI - Epidemic Unit Damage

		// "build" building as visual representation
		BuildingTypes eReaper = (BuildingTypes)GC.getInfoTypeForString("BUILDING_REAPER");
		if (eReaper != NO_BUILDING)
		{
			setNumRealBuilding(eReaper, getNumRealBuilding(eReaper) + 1);
		}

		// MOD - START - Core Game Events
		applyGameEvent(GAMEEVENT_EPIDEMIC);
		// MOD - END - Core Game Events
	}
	else
	{
		if (isEpidemic())
		{
			doEndEpidemic();
		}
	}

	return;
}


void CvCity::doEndEpidemic()
{
	CvWString szMessage;
	BuildingTypes eReaper = (BuildingTypes)GC.getInfoTypeForString("BUILDING_REAPER");

	// Display message if epidemic is ended
	szMessage = gDLL->getText("TXT_KEY_EPIDEMIC_STRIKE_END", getName().GetCString());
	gDLL->getInterfaceIFace()->addHumanMessage(getOwnerINLINE(), false, GC.getCachedINT(GD_EVENT_MESSAGE_TIME), szMessage, NULL, MESSAGE_TYPE_MINOR_EVENT, ARTFILEMGR.getInterfaceArtInfo("EPIDEMIC_END")->getPath(), (ColorTypes)GC.getInfoTypeForString("COLOR_GREEN"), getX_INLINE(), getY_INLINE(), true, true);
	// set counters to immune turn
	setEpidemicTurns( -GC.getCachedINT(GD_EPIDEMIC_TURNS_CITY_IMMUNE_AFTER_OUTBREAK));

	// remove visual building representation
	if (eReaper != NO_BUILDING)
	{
		setNumRealBuilding(eReaper, 0);
	}
}
// MOD - END - Epidemics

// Private Functions...

void CvCity::read(FDataStreamBase* pStream)
{
	int iI;
	int iNumElts;

	// Init data before load
	reset();

	uint uiFlag=0;
	pStream->Read(&uiFlag);	// flags for expansion

	pStream->Read(&m_iID);
	pStream->Read(&m_iX);
	pStream->Read(&m_iY);
	pStream->Read(&m_iRallyX);
	pStream->Read(&m_iRallyY);
	pStream->Read(&m_iGameTurnFounded);
	pStream->Read(&m_iGameTurnAcquired);
	pStream->Read(&m_iPopulation);
	pStream->Read(&m_iHighestPopulation);
	pStream->Read(&m_iWorkingPopulation);
	pStream->Read(&m_iSpecialistPopulation);
	pStream->Read(&m_iNumGreatPeople);
	pStream->Read(&m_iBaseGreatPeopleRate);
	pStream->Read(&m_iGreatPeopleRateModifier);
	pStream->Read(&m_iGreatPeopleProgress);
	pStream->Read(&m_iNumWorldWonders);
	pStream->Read(&m_iNumTeamWonders);
	pStream->Read(&m_iNumNationalWonders);
	pStream->Read(&m_iNumBuildings);
	pStream->Read(&m_iGovernmentCenterCount);
	pStream->Read(&m_iMaintenance);
	pStream->Read(&m_iMaintenanceModifier);
	pStream->Read(&m_iWarWearinessModifier);
	pStream->Read(&m_iConscriptAngerModifier); // MOD - RI - Religion Rework
	// MOD - START - Wartime Conscription
	pStream->Read(&m_iWarConscript);
	// MOD - END - Wartime Conscription
	pStream->Read(&m_iHurryAngerModifier);
	pStream->Read(&m_iHealRate);
	pStream->Read(&m_iEspionageHealthCounter);
	pStream->Read(&m_iEspionageHappinessCounter);
	pStream->Read(&m_iFreshWaterGoodHealth);
	pStream->Read(&m_iFreshWaterBadHealth);
	pStream->Read(&m_iFeatureGoodHealth);
	pStream->Read(&m_iFeatureBadHealth);
	pStream->Read(&m_iBuildingGoodHealth);
	pStream->Read(&m_iBuildingBadHealth);
	pStream->Read(&m_iPowerGoodHealth);
	pStream->Read(&m_iPowerBadHealth);
	pStream->Read(&m_iBonusGoodHealth);
	pStream->Read(&m_iBonusBadHealth);
	pStream->Read(&m_iHurryAngerTimer);
	pStream->Read(&m_iConscriptAngerTimer);
	pStream->Read(&m_iDefyResolutionAngerTimer);
	pStream->Read(&m_iHappinessTimer);
	pStream->Read(&m_iMilitaryHappinessUnits);
	pStream->Read(&m_iBuildingGoodHappiness);
	pStream->Read(&m_iBuildingBadHappiness);
	pStream->Read(&m_iExtraBuildingGoodHappiness);
	pStream->Read(&m_iExtraBuildingBadHappiness);
	pStream->Read(&m_iExtraBuildingGoodHealth);
	pStream->Read(&m_iExtraBuildingBadHealth);
	pStream->Read(&m_iFeatureGoodHappiness);
	pStream->Read(&m_iFeatureBadHappiness);
	pStream->Read(&m_iBonusGoodHappiness);
	pStream->Read(&m_iBonusBadHappiness);
	pStream->Read(&m_iReligionGoodHappiness);
	pStream->Read(&m_iReligionBadHappiness);
	pStream->Read(&m_iExtraHappiness);
	pStream->Read(&m_iExtraHealth);
	pStream->Read(&m_iNoUnhappinessCount);
	//pStream->Read(&m_iNoUnhealthyPopulationCount);
	pStream->Read(&m_iUnhealthyPopulationModifier); // K-Mod
	pStream->Read(&m_iEpidemicPopulationModifier);	
	pStream->Read(&m_iBuildingOnlyHealthyCount);
	pStream->Read(&m_iFood);
	pStream->Read(&m_iFoodKept);
	pStream->Read(&m_iMaxFoodKeptPercent);
	pStream->Read(&m_iOverflowProduction);
	pStream->Read(&m_iFeatureProduction);
	pStream->Read(&m_iMilitaryProductionModifier);
	pStream->Read(&m_iSpaceProductionModifier);
	pStream->Read(&m_iExtraTradeRoutes);
	pStream->Read(&m_iTradeRouteModifier);
	pStream->Read(&m_iForeignTradeRouteModifier);
	pStream->Read(&m_iBuildingDefense);
	pStream->Read(&m_iBuildingNaturalDefense);	
	pStream->Read(&m_iBuildingBombardDefense);
	pStream->Read(&m_iFreeExperience);
	// MOD - START - RI - Slavery in DLL
	pStream->Read(&m_iSlaveRebellionChance);
	pStream->Read(&m_iSlaveRebellionModifier);
	pStream->Read(&m_iPeasantRebellionChance);
	// MOD - END - RI - Slavery in DLL
	pStream->Read(&m_iCurrAirlift);
	pStream->Read(&m_iMaxAirlift);
	pStream->Read(&m_iAirModifier);
	pStream->Read(&m_iAirUnitCapacity);
	pStream->Read(&m_iNukeModifier);
	pStream->Read(&m_iFreeSpecialist);
	pStream->Read(&m_iPowerCount);
	pStream->Read(&m_iDirtyPowerCount);
	pStream->Read(&m_iCleanPowerCount);
	pStream->Read(&m_iDefenseDamage);
	pStream->Read(&m_iLastDefenseDamage);
	pStream->Read(&m_iOccupationTimer);
	pStream->Read(&m_iCultureUpdateTimer);
	pStream->Read(&m_iCitySizeBoost);
	pStream->Read(&m_iSpecialistFreeExperience);
	pStream->Read(&m_iEspionageDefenseModifier);
	// MOD - START - Fresh Water Aquifers
	pStream->Read(&m_iFreshWaterSourceCount);
	// MOD - END - Fresh Water Aquifers
	// MOD - START - Epidemics
	// Epidemic system by Mexico
	pStream->Read(&m_iEpidemicTurns);
	// MOD - END - Epidemics
	pStream->Read(&m_aDecimalTradeRouteCommerce);	

	pStream->Read(&m_bNeverLost);
	pStream->Read(&m_bBombarded);
	pStream->Read(&m_bDrafted);
	pStream->Read(&m_bAirliftTargeted);
	pStream->Read(&m_bWeLoveTheKingDay);
	pStream->Read(&m_bCitizensAutomated);
	pStream->Read(&m_bProductionAutomated);
	pStream->Read(&m_bWallOverride);
	// m_bInfoDirty not saved...
	// m_bLayoutDirty not saved...
	pStream->Read(&m_bPlundered);

	pStream->Read((int*)&m_eOwner);
	pStream->Read((int*)&m_ePreviousOwner);
	pStream->Read((int*)&m_eOriginalOwner);
	pStream->Read((int*)&m_eCultureLevel);
	// MOD - START - Captured City Highest Culture Art (DPII 2008-07-28)
	pStream->Read((int*)&m_eArtStyleType);
	// MOD - END - Captured City Highest Culture Art (DPII 2008-07-28)

	pStream->Read(NUM_YIELD_TYPES, m_aiSeaPlotYield);
	pStream->Read(NUM_YIELD_TYPES, m_aiRiverPlotYield);
	// MOD - START - Negative Yield Acceptance
	pStream->Read(NUM_YIELD_TYPES, m_aiActualBaseYieldRate);
	// MOD - END - Negative Yield Acceptance
	pStream->Read(NUM_YIELD_TYPES, m_aiBaseYieldRate);
	pStream->Read(NUM_YIELD_TYPES, m_aiYieldRateModifier);
	pStream->Read(NUM_YIELD_TYPES, m_aiPowerYieldRateModifier);
	pStream->Read(NUM_YIELD_TYPES, m_aiBonusYieldRateModifier);
	pStream->Read(NUM_YIELD_TYPES, m_aiTradeYield);
	pStream->Read(NUM_YIELD_TYPES, m_aiCorporationYield);
	// MOD - START - Advanced Yield and Commerce Effects
	//pStream->Read(NUM_YIELD_TYPES, m_aiExtraSpecialistYield);
	pStream->Read(NUM_YIELD_TYPES, m_aiSpecialistYield);
	// MOD - END - Advanced Yield and Commerce Effects
	pStream->Read(NUM_COMMERCE_TYPES, m_aiCommerceRate);
	pStream->Read(NUM_COMMERCE_TYPES, m_aiProductionToCommerceModifier);
	pStream->Read(NUM_COMMERCE_TYPES, m_aiBuildingCommerce);
	pStream->Read(NUM_COMMERCE_TYPES, m_aiSpecialistCommerce);
	pStream->Read(NUM_COMMERCE_TYPES, m_aiReligionCommerce);
	pStream->Read(NUM_COMMERCE_TYPES, m_aiCorporationCommerce);
	pStream->Read(NUM_COMMERCE_TYPES, m_aiCommerceRateModifier);
	pStream->Read(NUM_COMMERCE_TYPES, m_aiCommerceHappinessPer);
	pStream->Read(NUM_DOMAIN_TYPES, m_aiDomainFreeExperience);
	pStream->Read(NUM_DOMAIN_TYPES, m_aiDomainProductionModifier);
	pStream->Read(MAX_PLAYERS, m_aiCulture);
	pStream->Read(MAX_PLAYERS, m_aiNumRevolts);

	pStream->Read(MAX_PLAYERS, m_abEverOwned);
	pStream->Read(MAX_PLAYERS, m_abTradeRoute);
	pStream->Read(MAX_TEAMS, m_abRevealed);
	pStream->Read(MAX_TEAMS, m_abEspionageVisibility);

	pStream->ReadString(m_szName);
	pStream->ReadString(m_szScriptData);

	pStream->Read(GC.getNumBonusInfos(), m_paiNoBonus);
	pStream->Read(GC.getNumBonusInfos(), m_paiFreeBonus);
	pStream->Read(GC.getNumBonusInfos(), m_paiNumBonuses);
	pStream->Read(GC.getNumBonusInfos(), m_paiNumCorpProducedBonuses);
	pStream->Read(GC.getNumProjectInfos(), m_paiProjectProduction);
	pStream->Read(GC.getNumBuildingInfos(), m_paiBuildingProduction);
	pStream->Read(GC.getNumBuildingInfos(), m_paiBuildingProductionTime);
	pStream->Read(GC.getNumBuildingInfos(), m_paiBuildingOriginalOwner);
	pStream->Read(GC.getNumBuildingInfos(), m_paiBuildingOriginalTime);
	pStream->Read(GC.getNumBuildingInfos(), m_paiBuildingOriginalTurn);
	// MOD - START - Building Replacement
	pStream->Read(GC.getNumBuildingInfos(), m_paiBuildingReplacementCount);
	// MOD - END - Building Replacement
	// MOD - START - Building Disablement
	pStream->Read(GC.getNumBuildingInfos(), m_paiBuildingDisablementCount);
	// MOD - END - Building Disablement
	pStream->Read(GC.getNumUnitInfos(), m_paiUnitProduction);
	pStream->Read(GC.getNumUnitInfos(), m_paiUnitProductionTime);
	pStream->Read(GC.getNumUnitInfos(), m_paiGreatPeopleUnitRate);
	pStream->Read(GC.getNumUnitInfos(), m_paiGreatPeopleUnitProgress);
	pStream->Read(GC.getNumSpecialistInfos(), m_paiSpecialistCount);
	pStream->Read(GC.getNumSpecialistInfos(), m_paiMaxSpecialistCount);
	pStream->Read(GC.getNumSpecialistInfos(), m_paiForceSpecialistCount);
	pStream->Read(GC.getNumSpecialistInfos(), m_paiFreeSpecialistCount);
	pStream->Read(GC.getNumImprovementInfos(), m_paiImprovementFreeSpecialists);
	pStream->Read(GC.getNumReligionInfos(), m_paiReligionInfluence);
	pStream->Read(GC.getNumReligionInfos(), m_paiStateReligionHappiness);
	pStream->Read(GC.getNumUnitCombatInfos(), m_paiUnitCombatFreeExperience);
	pStream->Read(GC.getNumPromotionInfos(), m_paiFreePromotionCount);
	pStream->Read(GC.getNumBuildingInfos(), m_paiNumRealBuilding);
	pStream->Read(GC.getNumBuildingInfos(), m_paiNumFreeBuilding);
	// MOD - START - Building Activation
	pStream->Read(GC.getNumBuildingInfos(), m_paiNumActiveBuilding);
	// MOD - END - Building Activation
	// MOD - START - City Messages
	pStream->Read(GC.getNumBuildingInfos(), m_paiNumActiveBuildingChange);
	// MOD - END - City Messages

	// MOD - START - Bonus Converters
	m_bonusConverters.Read(pStream);
	// MOD - END - Bonus Converters

	pStream->Read(NUM_CITY_PLOTS, m_pabWorkingPlot);
	pStream->Read(GC.getNumReligionInfos(), m_pabHasReligion);
	pStream->Read(GC.getNumCorporationInfos(), m_pabHasCorporation);

	// MOD - START - Defense Modifiers
	pStream->Read(GC.getNumUnitCombatInfos(), m_paiUnitCombatDefenseModifier);
	pStream->Read(GC.getNumUnitClassInfos(), m_paiUnitClassDefenseModifier);
	// MOD - END - Defense Modifiers

	// MOD - START - Building Heal Rate
	pStream->Read(NUM_DOMAIN_TYPES, m_piDomainHealRate);
	pStream->Read(GC.getNumUnitClassInfos(), m_piUnitClassHealRate);
	pStream->Read(GC.getNumUnitCombatInfos(), m_piUnitCombatHealRate);
	// MOD - END - Building Heal Rate

	for (iI=0;iI<GC.getCachedINT(GD_MAX_TRADE_ROUTES);iI++)
	{
		pStream->Read((int*)&m_paTradeCities[iI].eOwner);
		pStream->Read(&m_paTradeCities[iI].iID);
	}

	m_orderQueue.Read(pStream);

	pStream->Read(&m_iPopulationRank);
	pStream->Read(&m_bPopulationRankValid);
	pStream->Read(NUM_YIELD_TYPES, m_aiBaseYieldRank);
	pStream->Read(NUM_YIELD_TYPES, m_abBaseYieldRankValid);
	pStream->Read(NUM_YIELD_TYPES, m_aiYieldRank);
	pStream->Read(NUM_YIELD_TYPES, m_abYieldRankValid);
	pStream->Read(NUM_COMMERCE_TYPES, m_aiCommerceRank);
	pStream->Read(NUM_COMMERCE_TYPES, m_abCommerceRankValid);

	pStream->Read(&iNumElts);
	FAssertMsg(iNumElts >= 0 && iNumElts <= GC.getNumEventInfos(), "CvCity::read: invalid event count");
	if (iNumElts < 0 || iNumElts > GC.getNumEventInfos()) iNumElts = 0;
	m_aEventsOccured.clear();
	for (int i = 0; i < iNumElts; ++i)
	{
		EventTypes eEvent;
		pStream->Read((int*)&eEvent);
		m_aEventsOccured.push_back(eEvent);
	}

	// MOD - START - Advanced Yield and Commerce Effects
	pStream->Read(&iNumElts);
	FAssertMsg(iNumElts >= 0 && iNumElts <= GC.getNumSpecialistInfos() * NUM_YIELD_TYPES, "CvCity::read: invalid specialist yield change count");
	if (iNumElts < 0 || iNumElts > GC.getNumSpecialistInfos() * NUM_YIELD_TYPES) iNumElts = 0;
	m_aSpecialistYieldChange.clear();
	m_aSpecialistYieldChange.reserve(iNumElts);
	for (int i = 0; i < iNumElts; ++i)
	{
		SpecialistYieldChange kChange;
		kChange.read(pStream);
		m_aSpecialistYieldChange.push_back(kChange);
	}

	pStream->Read(&iNumElts);
	FAssertMsg(iNumElts >= 0 && iNumElts <= GC.getNumSpecialistInfos() * NUM_COMMERCE_TYPES, "CvCity::read: invalid specialist commerce change count");
	if (iNumElts < 0 || iNumElts > GC.getNumSpecialistInfos() * NUM_COMMERCE_TYPES) iNumElts = 0;
	m_aSpecialistCommerceChange.clear();
	m_aSpecialistCommerceChange.reserve(iNumElts);
	for (int i = 0; i < iNumElts; ++i)
	{
		SpecialistCommerceChange kChange;
		kChange.read(pStream);
		m_aSpecialistCommerceChange.push_back(kChange);
	}

	pStream->Read(&iNumElts);
	FAssertMsg(iNumElts >= 0 && iNumElts <= GC.getNumImprovementInfos() * NUM_YIELD_TYPES, "CvCity::read: invalid improvement yield change count");
	if (iNumElts < 0 || iNumElts > GC.getNumImprovementInfos() * NUM_YIELD_TYPES) iNumElts = 0;
	m_aImprovementYieldChange.clear();
	m_aImprovementYieldChange.reserve(iNumElts);
	for (int i = 0; i < iNumElts; ++i)
	{
		ImprovementYieldChange kChange;
		kChange.read(pStream);
		m_aImprovementYieldChange.push_back(kChange);
	}
	// MOD - END - Advanced Yield and Commerce Effects

	pStream->Read(&iNumElts);
	FAssertMsg(iNumElts >= 0 && iNumElts <= GC.getNumBuildingClassInfos() * NUM_YIELD_TYPES, "CvCity::read: invalid building yield change count");
	if (iNumElts < 0 || iNumElts > GC.getNumBuildingClassInfos() * NUM_YIELD_TYPES) iNumElts = 0;
	m_aBuildingYieldChange.clear();
	for (int i = 0; i < iNumElts; ++i)
	{
		BuildingYieldChange kChange;
		kChange.read(pStream);
		m_aBuildingYieldChange.push_back(kChange);
	}

	pStream->Read(&iNumElts);
	FAssertMsg(iNumElts >= 0 && iNumElts <= GC.getNumBuildingClassInfos() * NUM_COMMERCE_TYPES, "CvCity::read: invalid building commerce change count");
	if (iNumElts < 0 || iNumElts > GC.getNumBuildingClassInfos() * NUM_COMMERCE_TYPES) iNumElts = 0;
	m_aBuildingCommerceChange.clear();
	for (int i = 0; i < iNumElts; ++i)
	{
		BuildingCommerceChange kChange;
		kChange.read(pStream);
		m_aBuildingCommerceChange.push_back(kChange);
	}

	pStream->Read(&iNumElts);
	FAssertMsg(iNumElts >= 0 && iNumElts <= GC.getNumBuildingClassInfos(), "CvCity::read: invalid building happy change count");
	if (iNumElts < 0 || iNumElts > GC.getNumBuildingClassInfos()) iNumElts = 0;
	m_aBuildingHappyChange.clear();
	for (int i = 0; i < iNumElts; ++i)
	{
		int iBuildingClass;
		pStream->Read(&iBuildingClass);
		int iChange;
		pStream->Read(&iChange);
		m_aBuildingHappyChange.push_back(std::make_pair((BuildingClassTypes)iBuildingClass, iChange));
	}

	pStream->Read(&iNumElts);
	FAssertMsg(iNumElts >= 0 && iNumElts <= GC.getNumBuildingClassInfos(), "CvCity::read: invalid building health change count");
	if (iNumElts < 0 || iNumElts > GC.getNumBuildingClassInfos()) iNumElts = 0;
	m_aBuildingHealthChange.clear();
	for (int i = 0; i < iNumElts; ++i)
	{
		int iBuildingClass;
		pStream->Read(&iBuildingClass);
		int iChange;
		pStream->Read(&iChange);
		m_aBuildingHealthChange.push_back(std::make_pair((BuildingClassTypes)iBuildingClass, iChange));
	}
	
	pStream->Read(&m_iCitySeparatism);

	// MOD - START - RI - Religion Rework
	pStream->Read(GC.getNumReligionInfos(), m_paiReligionLocalZealModifier);
	pStream->Read(GC.getNumReligionInfos(), m_paiReligionLocalDevotionModifier);
	pStream->Read(GC.getNumReligionInfos(), m_paiReligionZealChange);
	pStream->Read(GC.getNumReligionInfos(), m_paiReligionDevotionChange);
	pStream->Read(GC.getNumReligionInfos(), m_paiReligionArrivalTurn);
	pStream->Read(NUM_RELIGION_STAT_TARGETS, m_aiReligionLocalTargetZeal);
	pStream->Read(NUM_RELIGION_STAT_TARGETS, m_aiReligionLocalTargetDevotion);
	pStream->Read(&m_iPersecutionAngerTimer); // MOD - RI - Religion Rework
	// MOD - END - RI - Religion Rework
}

void CvCity::write(FDataStreamBase* pStream)
{
	uint uiFlag=0;
	pStream->Write(uiFlag);		// flag for expansion

	pStream->Write(m_iID);
	pStream->Write(m_iX);
	pStream->Write(m_iY);
	pStream->Write(m_iRallyX);
	pStream->Write(m_iRallyY);
	pStream->Write(m_iGameTurnFounded);
	pStream->Write(m_iGameTurnAcquired);
	pStream->Write(m_iPopulation);
	pStream->Write(m_iHighestPopulation);
	pStream->Write(m_iWorkingPopulation);
	pStream->Write(m_iSpecialistPopulation);
	pStream->Write(m_iNumGreatPeople);
	pStream->Write(m_iBaseGreatPeopleRate);
	pStream->Write(m_iGreatPeopleRateModifier);
	pStream->Write(m_iGreatPeopleProgress);
	pStream->Write(m_iNumWorldWonders);
	pStream->Write(m_iNumTeamWonders);
	pStream->Write(m_iNumNationalWonders);
	pStream->Write(m_iNumBuildings);
	pStream->Write(m_iGovernmentCenterCount);
	pStream->Write(m_iMaintenance);
	pStream->Write(m_iMaintenanceModifier);
	pStream->Write(m_iWarWearinessModifier);
	pStream->Write(m_iConscriptAngerModifier); // MOD - RI - Religion Rework
	// MOD - START - Wartime Conscription
	pStream->Write(m_iWarConscript);
	// MOD - END - Wartime Conscription
	pStream->Write(m_iHurryAngerModifier);
	pStream->Write(m_iHealRate);
	pStream->Write(m_iEspionageHealthCounter);
	pStream->Write(m_iEspionageHappinessCounter);
	pStream->Write(m_iFreshWaterGoodHealth);
	pStream->Write(m_iFreshWaterBadHealth);
	pStream->Write(m_iFeatureGoodHealth);
	pStream->Write(m_iFeatureBadHealth);
	pStream->Write(m_iBuildingGoodHealth);
	pStream->Write(m_iBuildingBadHealth);
	pStream->Write(m_iPowerGoodHealth);
	pStream->Write(m_iPowerBadHealth);
	pStream->Write(m_iBonusGoodHealth);
	pStream->Write(m_iBonusBadHealth);
	pStream->Write(m_iHurryAngerTimer);
	pStream->Write(m_iConscriptAngerTimer);
	pStream->Write(m_iDefyResolutionAngerTimer);
	pStream->Write(m_iHappinessTimer);
	pStream->Write(m_iMilitaryHappinessUnits);
	pStream->Write(m_iBuildingGoodHappiness);
	pStream->Write(m_iBuildingBadHappiness);
	pStream->Write(m_iExtraBuildingGoodHappiness);
	pStream->Write(m_iExtraBuildingBadHappiness);
	pStream->Write(m_iExtraBuildingGoodHealth);
	pStream->Write(m_iExtraBuildingBadHealth);
	pStream->Write(m_iFeatureGoodHappiness);
	pStream->Write(m_iFeatureBadHappiness);
	pStream->Write(m_iBonusGoodHappiness);
	pStream->Write(m_iBonusBadHappiness);
	pStream->Write(m_iReligionGoodHappiness);
	pStream->Write(m_iReligionBadHappiness);
	pStream->Write(m_iExtraHappiness);
	pStream->Write(m_iExtraHealth);
	pStream->Write(m_iNoUnhappinessCount);
	//pStream->Write(m_iNoUnhealthyPopulationCount);
	pStream->Write(m_iUnhealthyPopulationModifier); // K-Mod	
	pStream->Write(m_iEpidemicPopulationModifier);	
	pStream->Write(m_iBuildingOnlyHealthyCount);
	pStream->Write(m_iFood);
	pStream->Write(m_iFoodKept);
	pStream->Write(m_iMaxFoodKeptPercent);
	pStream->Write(m_iOverflowProduction);
	pStream->Write(m_iFeatureProduction);
	pStream->Write(m_iMilitaryProductionModifier);
	pStream->Write(m_iSpaceProductionModifier);
	pStream->Write(m_iExtraTradeRoutes);
	pStream->Write(m_iTradeRouteModifier);
	pStream->Write(m_iForeignTradeRouteModifier);
	pStream->Write(m_iBuildingDefense);
	pStream->Write(m_iBuildingNaturalDefense);	
	pStream->Write(m_iBuildingBombardDefense);
	pStream->Write(m_iFreeExperience);
	// MOD - START - RI - Slavery in DLL
	pStream->Write(m_iSlaveRebellionChance);
	pStream->Write(m_iSlaveRebellionModifier);
	pStream->Write(m_iPeasantRebellionChance);
	// MOD - END - RI - Slavery in DLL
	pStream->Write(m_iCurrAirlift);
	pStream->Write(m_iMaxAirlift);
	pStream->Write(m_iAirModifier);
	pStream->Write(m_iAirUnitCapacity);
	pStream->Write(m_iNukeModifier);
	pStream->Write(m_iFreeSpecialist);
	pStream->Write(m_iPowerCount);
	pStream->Write(m_iDirtyPowerCount);
	pStream->Write(m_iCleanPowerCount);
	pStream->Write(m_iDefenseDamage);
	pStream->Write(m_iLastDefenseDamage);
	pStream->Write(m_iOccupationTimer);
	pStream->Write(m_iCultureUpdateTimer);
	pStream->Write(m_iCitySizeBoost);
	pStream->Write(m_iSpecialistFreeExperience);
	pStream->Write(m_iEspionageDefenseModifier);
	// MOD - START - Fresh Water Aquifers
	pStream->Write(m_iFreshWaterSourceCount);
	// MOD - END - Fresh Water Aquifers
	// MOD - START - Epidemics
	// Epidemic system by Mexico
	pStream->Write(m_iEpidemicTurns);
	// MOD - END - Epidemics
	pStream->Write(m_aDecimalTradeRouteCommerce);	

	pStream->Write(m_bNeverLost);
	pStream->Write(m_bBombarded);
	pStream->Write(m_bDrafted);
	pStream->Write(m_bAirliftTargeted);
	pStream->Write(m_bWeLoveTheKingDay);
	pStream->Write(m_bCitizensAutomated);
	pStream->Write(m_bProductionAutomated);
	pStream->Write(m_bWallOverride);
	// m_bInfoDirty not saved...
	// m_bLayoutDirty not saved...
	pStream->Write(m_bPlundered);

	pStream->Write(m_eOwner);
	pStream->Write(m_ePreviousOwner);
	pStream->Write(m_eOriginalOwner);
	pStream->Write(m_eCultureLevel);
	// MOD - START - Captured City Highest Culture Art (DPII 2008-07-28)
	pStream->Write(m_eArtStyleType);
	// MOD - END - Captured City Highest Culture Art (DPII 2008-07-28)

	pStream->Write(NUM_YIELD_TYPES, m_aiSeaPlotYield);
	pStream->Write(NUM_YIELD_TYPES, m_aiRiverPlotYield);
	// MOD - START - Negative Yield Acceptance
	pStream->Write(NUM_YIELD_TYPES, m_aiActualBaseYieldRate);
	// MOD - END - Negative Yield Acceptance
	pStream->Write(NUM_YIELD_TYPES, m_aiBaseYieldRate);
	pStream->Write(NUM_YIELD_TYPES, m_aiYieldRateModifier);
	pStream->Write(NUM_YIELD_TYPES, m_aiPowerYieldRateModifier);
	pStream->Write(NUM_YIELD_TYPES, m_aiBonusYieldRateModifier);
	pStream->Write(NUM_YIELD_TYPES, m_aiTradeYield);
	pStream->Write(NUM_YIELD_TYPES, m_aiCorporationYield);
	// MOD - START - Advanced Yield and Commerce Effects
	pStream->Write(NUM_YIELD_TYPES, m_aiSpecialistYield);
	// MOD - END - Advanced Yield and Commerce Effects
	pStream->Write(NUM_COMMERCE_TYPES, m_aiCommerceRate);
	pStream->Write(NUM_COMMERCE_TYPES, m_aiProductionToCommerceModifier);
	pStream->Write(NUM_COMMERCE_TYPES, m_aiBuildingCommerce);
	pStream->Write(NUM_COMMERCE_TYPES, m_aiSpecialistCommerce);
	pStream->Write(NUM_COMMERCE_TYPES, m_aiReligionCommerce);
	pStream->Write(NUM_COMMERCE_TYPES, m_aiCorporationCommerce);
	pStream->Write(NUM_COMMERCE_TYPES, m_aiCommerceRateModifier);
	pStream->Write(NUM_COMMERCE_TYPES, m_aiCommerceHappinessPer);
	pStream->Write(NUM_DOMAIN_TYPES, m_aiDomainFreeExperience);
	pStream->Write(NUM_DOMAIN_TYPES, m_aiDomainProductionModifier);
	pStream->Write(MAX_PLAYERS, m_aiCulture);
	pStream->Write(MAX_PLAYERS, m_aiNumRevolts);

	pStream->Write(MAX_PLAYERS, m_abEverOwned);
	pStream->Write(MAX_PLAYERS, m_abTradeRoute);
	pStream->Write(MAX_TEAMS, m_abRevealed);
	pStream->Write(MAX_TEAMS, m_abEspionageVisibility);

	pStream->WriteString(m_szName);
	pStream->WriteString(m_szScriptData);

	pStream->Write(GC.getNumBonusInfos(), m_paiNoBonus);
	pStream->Write(GC.getNumBonusInfos(), m_paiFreeBonus);
	pStream->Write(GC.getNumBonusInfos(), m_paiNumBonuses);
	pStream->Write(GC.getNumBonusInfos(), m_paiNumCorpProducedBonuses);
	pStream->Write(GC.getNumProjectInfos(), m_paiProjectProduction);
	pStream->Write(GC.getNumBuildingInfos(), m_paiBuildingProduction);
	pStream->Write(GC.getNumBuildingInfos(), m_paiBuildingProductionTime);
	pStream->Write(GC.getNumBuildingInfos(), m_paiBuildingOriginalOwner);
	pStream->Write(GC.getNumBuildingInfos(), m_paiBuildingOriginalTime);
	pStream->Write(GC.getNumBuildingInfos(), m_paiBuildingOriginalTurn);
	// MOD - START - Building Replacement
	pStream->Write(GC.getNumBuildingInfos(), m_paiBuildingReplacementCount);
	// MOD - END - Building Replacement
	// MOD - START - Building Disablement
	pStream->Write(GC.getNumBuildingInfos(), m_paiBuildingDisablementCount);
	// MOD - END - Building Disablement
	pStream->Write(GC.getNumUnitInfos(), m_paiUnitProduction);
	pStream->Write(GC.getNumUnitInfos(), m_paiUnitProductionTime);
	pStream->Write(GC.getNumUnitInfos(), m_paiGreatPeopleUnitRate);
	pStream->Write(GC.getNumUnitInfos(), m_paiGreatPeopleUnitProgress);
	pStream->Write(GC.getNumSpecialistInfos(), m_paiSpecialistCount);
	pStream->Write(GC.getNumSpecialistInfos(), m_paiMaxSpecialistCount);
	pStream->Write(GC.getNumSpecialistInfos(), m_paiForceSpecialistCount);
	pStream->Write(GC.getNumSpecialistInfos(), m_paiFreeSpecialistCount);
	pStream->Write(GC.getNumImprovementInfos(), m_paiImprovementFreeSpecialists);
	pStream->Write(GC.getNumReligionInfos(), m_paiReligionInfluence);
	pStream->Write(GC.getNumReligionInfos(), m_paiStateReligionHappiness);
	pStream->Write(GC.getNumUnitCombatInfos(), m_paiUnitCombatFreeExperience);
	pStream->Write(GC.getNumPromotionInfos(), m_paiFreePromotionCount);
	pStream->Write(GC.getNumBuildingInfos(), m_paiNumRealBuilding);
	pStream->Write(GC.getNumBuildingInfos(), m_paiNumFreeBuilding);
	// MOD - START - Building Activation
	pStream->Write(GC.getNumBuildingInfos(), m_paiNumActiveBuilding);
	// MOD - END - Building Activation
	// MOD - START - City Messages
	pStream->Write(GC.getNumBuildingInfos(), m_paiNumActiveBuildingChange);
	// MOD - END - City Messages

	// MOD - START - Bonus Converters
	m_bonusConverters.Write(pStream);
	// MOD - END - Bonus Converters

	pStream->Write(NUM_CITY_PLOTS, m_pabWorkingPlot);
	pStream->Write(GC.getNumReligionInfos(), m_pabHasReligion);
	pStream->Write(GC.getNumCorporationInfos(), m_pabHasCorporation);

	// MOD - START - Defense Modifiers
	pStream->Write(GC.getNumUnitCombatInfos(), m_paiUnitCombatDefenseModifier);
	pStream->Write(GC.getNumUnitClassInfos(), m_paiUnitClassDefenseModifier);
	// MOD - END - Defense Modifiers

	// MOD - START - Building Heal Rate
	pStream->Write(NUM_DOMAIN_TYPES, m_piDomainHealRate);
	pStream->Write(GC.getNumUnitClassInfos(), m_piUnitClassHealRate);
	pStream->Write(GC.getNumUnitCombatInfos(), m_piUnitCombatHealRate);
	// MOD - END - Building Heal Rate

	for (int iI=0;iI<GC.getCachedINT(GD_MAX_TRADE_ROUTES);iI++)
	{
		pStream->Write(m_paTradeCities[iI].eOwner);
		pStream->Write(m_paTradeCities[iI].iID);
	}

	m_orderQueue.Write(pStream);

	pStream->Write(m_iPopulationRank);
	pStream->Write(m_bPopulationRankValid);
	pStream->Write(NUM_YIELD_TYPES, m_aiBaseYieldRank);
	pStream->Write(NUM_YIELD_TYPES, m_abBaseYieldRankValid);
	pStream->Write(NUM_YIELD_TYPES, m_aiYieldRank);
	pStream->Write(NUM_YIELD_TYPES, m_abYieldRankValid);
	pStream->Write(NUM_COMMERCE_TYPES, m_aiCommerceRank);
	pStream->Write(NUM_COMMERCE_TYPES, m_abCommerceRankValid);

	pStream->Write(m_aEventsOccured.size());
	for (std::vector<EventTypes>::iterator it = m_aEventsOccured.begin(); it != m_aEventsOccured.end(); ++it)
	{
		pStream->Write(*it);
	}

	// MOD - START - Advanced Yield and Commerce Effects
	pStream->Write(m_aSpecialistYieldChange.size());
	for (std::vector<SpecialistYieldChange>::iterator it = m_aSpecialistYieldChange.begin(); it != m_aSpecialistYieldChange.end(); ++it)
	{
		(*it).write(pStream);
	}

	pStream->Write(m_aSpecialistCommerceChange.size());
	for (std::vector<SpecialistCommerceChange>::iterator it = m_aSpecialistCommerceChange.begin(); it != m_aSpecialistCommerceChange.end(); ++it)
	{
		(*it).write(pStream);
	}

	pStream->Write(m_aImprovementYieldChange.size());
	for (std::vector<ImprovementYieldChange>::iterator it = m_aImprovementYieldChange.begin(); it != m_aImprovementYieldChange.end(); ++it)
	{
		(*it).write(pStream);
	}
	// MOD - END - Advanced Yield and Commerce Effects

	pStream->Write(m_aBuildingYieldChange.size());
	for (std::vector<BuildingYieldChange>::iterator it = m_aBuildingYieldChange.begin(); it != m_aBuildingYieldChange.end(); ++it)
	{
		(*it).write(pStream);
	}

	pStream->Write(m_aBuildingCommerceChange.size());
	for (std::vector<BuildingCommerceChange>::iterator it = m_aBuildingCommerceChange.begin(); it != m_aBuildingCommerceChange.end(); ++it)
	{
		(*it).write(pStream);
	}

	pStream->Write(m_aBuildingHappyChange.size());
	for (BuildingChangeArray::iterator it = m_aBuildingHappyChange.begin(); it != m_aBuildingHappyChange.end(); ++it)
	{
		pStream->Write((*it).first);
		pStream->Write((*it).second);
	}

	pStream->Write(m_aBuildingHealthChange.size());
	for (BuildingChangeArray::iterator it = m_aBuildingHealthChange.begin(); it != m_aBuildingHealthChange.end(); ++it)
	{
		pStream->Write((*it).first);
		pStream->Write((*it).second);
	}
	
	pStream->Write(m_iCitySeparatism);

	// MOD - START - RI - Religion Rework
	pStream->Write(GC.getNumReligionInfos(), m_paiReligionLocalZealModifier);
	pStream->Write(GC.getNumReligionInfos(), m_paiReligionLocalDevotionModifier);
	pStream->Write(GC.getNumReligionInfos(), m_paiReligionZealChange);
	pStream->Write(GC.getNumReligionInfos(), m_paiReligionDevotionChange);
	pStream->Write(GC.getNumReligionInfos(), m_paiReligionArrivalTurn);
	pStream->Write(NUM_RELIGION_STAT_TARGETS, m_aiReligionLocalTargetZeal);
	pStream->Write(NUM_RELIGION_STAT_TARGETS, m_aiReligionLocalTargetDevotion);
	pStream->Write(m_iPersecutionAngerTimer); // MOD - RI - Religion Rework
	// MOD - END - RI - Religion Rework
}


//------------------------------------------------------------------------------------------------
class VisibleBuildingComparator
{
public:
	bool operator() (BuildingTypes e1, BuildingTypes e2)
	{
		if(GC.getBuildingInfo(e1).getVisibilityPriority() > GC.getBuildingInfo(e2).getVisibilityPriority())
			return true;
		else if(GC.getBuildingInfo(e1).getVisibilityPriority() == GC.getBuildingInfo(e2).getVisibilityPriority())
		{
			//break ties by building type higher building type
			if(e1 > e2)
				return true;
		}

		return false;
	}
};

void CvCity::getVisibleBuildings(std::list<BuildingTypes>& kChosenVisible, int& iChosenNumGenerics)
{
	int iNumBuildings;
	BuildingTypes eCurType;
	std::vector<BuildingTypes> kVisible;
	// MOD - START - Graphical Paging (45deg)
	if ( !plot()->shouldHaveFullGraphics() )
	{
		iChosenNumGenerics = 0;
		return;
	}
	// MOD - END - Graphical Paging (45deg)	
	iNumBuildings = GC.getNumBuildingInfos();
	for(int i = 0; i < iNumBuildings; i++)
	{
		eCurType = (BuildingTypes) i;
		if(getNumBuilding(eCurType) > 0)
		{
			const CvBuildingInfo& kBuilding = GC.getBuildingInfo(eCurType);
			// MOD - START - Non-visible Obsolete Buildings
			// Note: Obsolete wonders are still visible
			// kVisible.push_back(eCurType);
			if (isLimitedWonderClass((BuildingClassTypes) kBuilding.getBuildingClassType()) || !isObsoleteBuilding(eCurType))
			{
				// MOD - START - River Building Visibility
				if (kBuilding.isRiver() && !plot()->isRiver())
				{
					// Don't show river buildings in cities that aren't on rivers
					continue;
				}
				// MOD - END - River Building Visibility
				kVisible.push_back(eCurType);
			}
			// MOD - END - Non-visible Obsolete Buildings
		}
	}

	// sort the visible ones by decreasing priority
	VisibleBuildingComparator kComp;
	std::sort(kVisible.begin(), kVisible.end(), kComp);

	// how big is this city, in terms of buildings?
	// general rule: no more than fPercentUnique percent of a city can be uniques
	int iTotalVisibleBuildings;
	if(_stricmp(GC.getDefineSTRING("GAME_CITY_SIZE_METHOD"), "METHOD_EXPONENTIAL") == 0) 
	{
		int iCityScaleMod =  ((int)(pow((float)getPopulation(), GC.getCachedFLOAT(GD_GAME_CITY_SIZE_EXP_MODIFIER)))) * 2;
		iTotalVisibleBuildings = (10 + iCityScaleMod);
	} 
	else 
	{
		float fLo = GC.getCachedFLOAT(GD_GAME_CITY_SIZE_LINMAP_AT_0);
		float fHi = GC.getCachedFLOAT(GD_GAME_CITY_SIZE_LINMAP_AT_50);
		float fCurSize = (float)getPopulation();
		iTotalVisibleBuildings = int(((fHi - fLo) / 50.0f) * fCurSize + fLo);
	}
	float fMaxUniquePercent = GC.getCachedFLOAT(GD_GAME_CITY_SIZE_MAX_PERCENT_UNIQUE);
	int iMaxNumUniques = (int)(fMaxUniquePercent * iTotalVisibleBuildings);

	// compute how many buildings are generics vs. unique Civ buildings?
	int iNumGenerics;
	int iNumUniques;
	if((int)kVisible.size() > iMaxNumUniques)
	{
		iNumUniques = iMaxNumUniques;
	}
	else 
	{
		iNumUniques = kVisible.size();
	}
	iNumGenerics = iTotalVisibleBuildings - iNumUniques + getCitySizeBoost();
	
	// return
	iChosenNumGenerics = iNumGenerics;
	for(int i = 0; i < iNumUniques; i++)
	{
		kChosenVisible.push_back(kVisible[i]);
	}
}

static int natGetDeterministicRandom(int iMin, int iMax, int iSeedX, int iSeedY)
{
	srand(7297 * iSeedX + 2909  * iSeedY);
	return (rand() % (iMax - iMin)) + iMin;
}

void CvCity::getVisibleEffects(ZoomLevelTypes eCurZoom, std::vector<const TCHAR*>& kEffectNames) 
{
	if (isOccupation() && isVisible(getTeam(), false) == true)
	{
		if (eCurZoom  == ZOOM_DETAIL)
		{
			kEffectNames.push_back("EFFECT_CITY_BIG_BURNING_SMOKE");
			kEffectNames.push_back("EFFECT_CITY_FIRE");
		}
		else
		{
			kEffectNames.push_back("EFFECT_CITY_BIG_BURNING_SMOKE");
		}
		return;
	} 

	if ((getTeam() == GC.getGameINLINE().getActiveTeam()) || GC.getGameINLINE().isDebugMode()) 
	{
		
		if (angryPopulation() > 0)
		{
			kEffectNames.push_back("EFFECT_CITY_BURNING_SMOKE");
		}
		
		if (healthRate() < 0)
		{
			kEffectNames.push_back("EFFECT_CITY_DISEASED");
		}


		if (isWeLoveTheKingDay())
		{
			int iSeed = natGetDeterministicRandom(0, 32767, getX_INLINE(), getY_INLINE());
			CvRandom kRand;
			kRand.init(iSeed);

			// fireworks
			const TCHAR* szFireworkEffects[] =
			{"FIREWORKS_RED_LARGE_SLOW",
				"FIREWORKS_RED_SMALL_FAST",
				"FIREWORKS_GREEN_LARGE_SLOW",
				"FIREWORKS_GREEN_SMALL_FAST",
				"FIREWORKS_PURPLE_LARGE_SLOW",
				"FIREWORKS_PURPLE_SMALL_FAST",
				"FIREWORKS_YELLOW_LARGE_SLOW",
				"FIREWORKS_YELLOW_SMALL_FAST",
				"FIREWORKS_BLUE_LARGE_SLOW",
				"FIREWORKS_BLUE_SMALL_FAST"};

			int iNumEffects = sizeof(szFireworkEffects) / sizeof(TCHAR*);
			for(int i = 0; i < (iNumEffects < 3 ? iNumEffects : 3); i++)
			{
				kEffectNames.push_back(szFireworkEffects[kRand.get(iNumEffects)]);
			}
		}
	}
}

void CvCity::getCityBillboardSizeIconColors(NiColorA& kDotColor, NiColorA& kTextColor) const
{
	NiColorA kPlayerColor = GC.getColorInfo((ColorTypes) GC.getPlayerColorInfo(GET_PLAYER(getOwnerINLINE()).getPlayerColor()).getColorTypePrimary()).getColor();
	NiColorA kGrowing;
	kGrowing = NiColorA(0.73f,1,0.73f,1);
	NiColorA kShrinking(1,0.73f,0.73f,1);
	NiColorA kStagnant(0.83f,0.83f,0.83f,1);
	NiColorA kUnknown(.5f,.5f,.5f,1);
	NiColorA kWhite(1,1,1,1);
	NiColorA kBlack(0,0,0,1);

	if ((getTeam() == GC.getGameINLINE().getActiveTeam()))
	{
		if (foodDifference() < 0)
		{
			if ((foodDifference() == -1) && (getFood() >= ((75 * growthThreshold()) / 100)))
			{
				kDotColor = kStagnant;
				kTextColor = kBlack;	
			}
			else
			{
				kDotColor = kShrinking;
				kTextColor = kBlack;
			}
		}
		else if (foodDifference() > 0)
		{
			kDotColor = kGrowing;
			kTextColor = kBlack;
		}
		else if (foodDifference() == 0)
		{
			kDotColor = kStagnant;
			kTextColor = kBlack;
		}
	}
	else
	{
		kDotColor = kPlayerColor;
		NiColorA kPlayerSecondaryColor = GC.getColorInfo((ColorTypes) GC.getPlayerColorInfo(GET_PLAYER(getOwnerINLINE()).getPlayerColor()).getColorTypeSecondary()).getColor();
		kTextColor = kPlayerSecondaryColor;
	}
}

const TCHAR* CvCity::getCityBillboardProductionIcon() const
{
	if (canBeSelected() && isProduction())
	{
		CLLNode<OrderData>* pOrderNode;
		pOrderNode = headOrderQueueNode();
		FAssert(pOrderNode != NULL);

		const TCHAR* szIcon = NULL;
		switch(pOrderNode->m_data.eOrderType)
		{
		case ORDER_TRAIN:
			{
				UnitTypes eType = getProductionUnit();
				FAssert(eType != NO_UNIT);
				szIcon = GET_PLAYER(getOwnerINLINE()).getUnitButton(eType);
				break;
			}
		case ORDER_CONSTRUCT:
			{
				BuildingTypes eType = getProductionBuilding();
				FAssert(eType != NO_BUILDING);
				szIcon = GC.getBuildingInfo(eType).getButton();
				break;
			}
		case ORDER_CREATE:
			{
				ProjectTypes eType = getProductionProject();
				FAssert(eType != NO_PROJECT);
				szIcon = GC.getProjectInfo(eType).getButton();
				break;
			}
		case ORDER_MAINTAIN:
			{
				ProcessTypes eType = getProductionProcess();
				FAssert(eType != NO_PROCESS);
				szIcon = GC.getProcessInfo(eType).getButton();
				break;
			}
		default:
			{
				FAssert(false);
			}
		}
		return szIcon;
	}
	else
	{
		return ARTFILEMGR.getInterfaceArtInfo("INTERFACE_BUTTONS_NOPRODUCTION")->getPath();
	}
}

bool CvCity::getFoodBarPercentages(std::vector<float>& afPercentages) const
{
	if (!canBeSelected())
	{
		return false;
	}

	afPercentages.resize(NUM_INFOBAR_TYPES, 0.0f);
	if (foodDifference() < 0)
	{
		afPercentages[INFOBAR_STORED] = std::max(0, (getFood() + foodDifference())) / (float) growthThreshold();
		afPercentages[INFOBAR_RATE_EXTRA] = std::min(-foodDifference(), getFood()) / (float) growthThreshold();
	}
	else
	{
		afPercentages[INFOBAR_STORED] = getFood() / (float) growthThreshold();
		afPercentages[INFOBAR_RATE] = foodDifference() / (float) growthThreshold();
	}

	return true;
}

bool CvCity::getProductionBarPercentages(std::vector<float>& afPercentages) const
{
	if (!canBeSelected())
	{
		return false;
	}

	if (!isProductionProcess())
	{
		afPercentages.resize(NUM_INFOBAR_TYPES, 0.0f);
		int iProductionDiffNoFood = getCurrentProductionDifference(true, true);
		int iProductionDiffJustFood = getCurrentProductionDifference(false, true) - iProductionDiffNoFood;
		afPercentages[INFOBAR_STORED] = getProduction() / (float) getProductionNeeded();
		afPercentages[INFOBAR_RATE] = iProductionDiffNoFood / (float) getProductionNeeded();
		afPercentages[INFOBAR_RATE_EXTRA] = iProductionDiffJustFood / (float) getProductionNeeded();
	}

	return true;
}

NiColorA CvCity::getBarBackgroundColor() const
{
	if (atWar(getTeam(), GC.getGameINLINE().getActiveTeam()))
	{
		return NiColorA(0.5f, 0, 0, 0.5f); // red
	}
	return NiColorA(0, 0, 0, 0.5f);
}

bool CvCity::isStarCity() const
{
	return isCapital();
}

bool CvCity::isValidBuildingLocation(BuildingTypes eBuilding) const
{
	// if both the river and water flags are set, we require one of the two conditions, not both
	if (GC.getBuildingInfo(eBuilding).isWater())
	{
		if (!GC.getBuildingInfo(eBuilding).isRiver() || !plot()->isRiver())
		{
			if (!isCoastal(GC.getBuildingInfo(eBuilding).getMinAreaSize()))
			{
				return false;
			}
		}
	}
	else
	{
		if (area()->getNumTiles() < GC.getBuildingInfo(eBuilding).getMinAreaSize())
		{
			return false;
		}

		if (GC.getBuildingInfo(eBuilding).isRiver())
		{
			if (!(plot()->isRiver()))
			{
				return false;
			}
		}
	}

	return true;
}

// MOD - START - Core Game Events
void CvCity::applyGameEvent(GameEventTypes eGameEvent, int iGameEventContext)
{
}
// MOD - END - Core Game Events


int CvCity::getTriggerValue(EventTriggerTypes eTrigger) const
{
	FAssert(eTrigger >= 0);
	FAssert(eTrigger < GC.getNumEventTriggerInfos());

	CvEventTriggerInfo& kTrigger = GC.getEventTriggerInfo(eTrigger);


	if (!CvString(kTrigger.getPythonCanDoCity()).empty())
	{
		long lResult;

		CyArgsList argsList;
		argsList.add(eTrigger);
		argsList.add(getOwnerINLINE());
		argsList.add(getID());

		gDLL->getPythonIFace()->callFunction(PYRandomEventModule, kTrigger.getPythonCanDoCity(), argsList.makeFunctionArgs(), &lResult);

		if (0 == lResult)
		{
			return MIN_INT;
		}
	}

	if (kTrigger.getNumBuildings() > 0 && kTrigger.getNumBuildingsRequired() > 0)
	{
		bool bFoundValid = false;

		for (int i = 0; i < kTrigger.getNumBuildingsRequired(); ++i)
		{
			if (kTrigger.getBuildingRequired(i) != NO_BUILDINGCLASS)
			{
				BuildingTypes eBuilding = (BuildingTypes)GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(kTrigger.getBuildingRequired(i));
				if (NO_BUILDING != eBuilding)
				{
					if (getNumRealBuilding(eBuilding) > 0)
					{
						bFoundValid = true;
					}
				}
			}
		}

		if (!bFoundValid)
		{
			return MIN_INT;
		}
	}


	if (getReligionCount() < kTrigger.getNumReligions())
	{
		return MIN_INT;
	}

	if (kTrigger.getNumReligions() > 0 && kTrigger.getNumReligionsRequired() > 0)
	{
		bool bFoundValid = false;

		for (int i = 0; i < kTrigger.getNumReligionsRequired(); ++i)
		{
			if (!kTrigger.isStateReligion() || kTrigger.getReligionRequired(i) == GET_PLAYER(getOwnerINLINE()).getStateReligion())
			{
				if (isHasReligion((ReligionTypes)kTrigger.getReligionRequired(i)))
				{
					if (!kTrigger.isHolyCity() || isHolyCity((ReligionTypes)kTrigger.getReligionRequired(i)))
					{
						bFoundValid = true;
					}
				}
			}
		}

		if (!bFoundValid)
		{
			return MIN_INT;
		}
	}

	if (getCorporationCount() < kTrigger.getNumCorporations())
	{
		return MIN_INT;
	}

	if (kTrigger.getNumCorporations() > 0 && kTrigger.getNumCorporationsRequired() > 0)
	{
		bool bFoundValid = false;

		for (int i = 0; i < kTrigger.getNumCorporationsRequired(); ++i)
		{
			if (isHasCorporation((CorporationTypes)kTrigger.getCorporationRequired(i)))
			{
				if (!kTrigger.isHeadquarters() || isHeadquarters((CorporationTypes)kTrigger.getCorporationRequired(i)))
				{
					bFoundValid = true;
				}
			}
		}

		if (!bFoundValid)
		{
			return MIN_INT;
		}
	}

	if (kTrigger.getMinPopulation() > 0)
	{
		if (getPopulation() < kTrigger.getMinPopulation())
		{
			return MIN_INT;
		}
	}


	if (kTrigger.getMaxPopulation() > 0)
	{
		if (getPopulation() > kTrigger.getMaxPopulation())
		{
			return MIN_INT;
		}
	}

	if (kTrigger.getAngry() > 0)
	{
		if (unhappyLevel(0) - happyLevel() < kTrigger.getAngry())
		{
			return MIN_INT;
		}
	}
	else if (kTrigger.getAngry() < 0)
	{
		if (happyLevel() - unhappyLevel(0) < -kTrigger.getAngry())
		{
			return MIN_INT;
		}
	}

	if (kTrigger.getUnhealthy() > 0)
	{
		if (badHealth(false, 0) - goodHealth() < kTrigger.getUnhealthy())
		{
			return MIN_INT;
		}
	}
	else if (kTrigger.getUnhealthy() < 0)
	{
		if (goodHealth() - badHealth(false, 0) < -kTrigger.getUnhealthy())
		{
			return MIN_INT;
		}
	}

	if (kTrigger.isPrereqEventCity() && kTrigger.getNumPrereqEvents() > 0)
	{
		bool bFoundValid = true;

		for (int iI = 0; iI < kTrigger.getNumPrereqEvents(); ++iI)
		{
			if (!isEventOccured((EventTypes)kTrigger.getPrereqEvent(iI)))
			{
				bFoundValid = false;
				break;
			}
		}

		if (!bFoundValid)
		{
			return MIN_INT;
		}
	}


	int iValue = 0;

	if (0 == getFood() && kTrigger.getCityFoodWeight() > 0)
	{
		return MIN_INT;
	}

	iValue += getFood() * kTrigger.getCityFoodWeight();

	return iValue;
}

bool CvCity::canApplyEvent(EventTypes eEvent, const EventTriggeredData& kTriggeredData) const
{
	CvEventInfo& kEvent = GC.getEventInfo(eEvent);

	if (!kEvent.isCityEffect() && !kEvent.isOtherPlayerCityEffect())
	{
		return true;
	}

	if (-1 == kTriggeredData.m_iCityId && kEvent.isCityEffect())
	{
		return false;
	}

	if (-1 == kTriggeredData.m_iOtherPlayerCityId && kEvent.isOtherPlayerCityEffect())
	{
		return false;
	}

	// MOD - START - Game Speed Event Scaling
	const CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());
	int iFood = kOwner.getEventFood(eEvent);
	int iFoodPercent = kOwner.getEventFoodPercent(eEvent);

	if (iFood + ((100 + iFoodPercent) * getFood()) / 100 < 0)
	{
		return false;
	}
	// MOD - END - Game Speed Event Scaling

	if (kEvent.getPopulationChange() + getPopulation() <= 0)
	{
		return false;
	}

	if (100 * kEvent.getCulture() + getCultureTimes100(getOwnerINLINE()) < 0)
	{
		return false;
	}

	if (kEvent.getBuildingClass() != NO_BUILDINGCLASS)
	{
		BuildingTypes eBuilding = (BuildingTypes)GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(kEvent.getBuildingClass());
		if (eBuilding == NO_BUILDING)
		{
			return false;
		}

		if (kEvent.getBuildingChange() > 0)
		{
			if (getNumBuilding(eBuilding) >= GC.getCITY_MAX_NUM_BUILDINGS())
			{
				return false;
			}
			// MOD - START - RI - Event Building Limits
			// an event may not push a limited class past its national / team / world limit (e.g. a second Academy)
			BuildingClassTypes eBuildingClass = (BuildingClassTypes)kEvent.getBuildingClass();
			if (GET_PLAYER(getOwnerINLINE()).isBuildingClassMaxedOut(eBuildingClass)
				|| GET_TEAM(getTeam()).isBuildingClassMaxedOut(eBuildingClass)
				|| GC.getGameINLINE().isBuildingClassMaxedOut(eBuildingClass))
			{
				return false;
			}
			// MOD - END - RI - Event Building Limits
		}
		else if (kEvent.getBuildingChange() < 0)
		{
			if (getNumRealBuilding(eBuilding) + kEvent.getBuildingChange() < 0)
			{
				return false;
			}
		}
	}

	if (-1 != kEvent.getMaxNumReligions() && getReligionCount() > kEvent.getMaxNumReligions())
	{
		return false;
	}

	if (kEvent.getMinPillage() > 0)
	{
		int iNumImprovements = 0;
		for (int i = 0; i < NUM_CITY_PLOTS; ++i)
		{
			if (CITY_HOME_PLOT != i)
			{
				CvPlot* pPlot = getCityIndexPlot(i);
				if (NULL != pPlot && pPlot->getOwnerINLINE() == getOwnerINLINE())
				{
					if (NO_IMPROVEMENT != pPlot->getImprovementType() && !GC.getImprovementInfo(pPlot->getImprovementType()).isPermanent())
					{
						++iNumImprovements;
					}
				}
			}
		}

		if (iNumImprovements < kEvent.getMinPillage())
		{
			return false;
		}
	}

	return true;
}

void CvCity::applyEvent(EventTypes eEvent, const EventTriggeredData& kTriggeredData, bool bClear)
{
	if (!canApplyEvent(eEvent, kTriggeredData))
	{
		return;
	}

	setEventOccured(eEvent, true);

	CvEventInfo& kEvent = GC.getEventInfo(eEvent);

	if (kEvent.isCityEffect() || kEvent.isOtherPlayerCityEffect())
	{
		if (kEvent.getHappy() != 0)
		{
			changeExtraHappiness(kEvent.getHappy());
		}

		if (kEvent.getHealth() != 0)
		{
			changeExtraHealth(kEvent.getHealth());
		}

		if (kEvent.getHurryAnger() != 0)
		{
			changeHurryAngerTimer(kEvent.getHurryAnger() * flatHurryAngerLength());
		}

		if (kEvent.getHappyTurns() != 0)
		{
			changeHappinessTimer(kEvent.getHappyTurns());
		}

		if (kEvent.getFood() != 0 || kEvent.getFoodPercent() != 0)
		{
			// MOD - START - Game Speed Event Scaling
			const CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());
			int iFood = kOwner.getEventFood(eEvent);
			int iFoodPercent = kOwner.getEventFoodPercent(eEvent);

			changeFood(iFood + (iFoodPercent * getFood()) / 100);
			// MOD - END - Game Speed Event Scaling
		}

		if (kEvent.getPopulationChange() != 0)
		{
			changePopulation(kEvent.getPopulationChange());
		}

		if (kEvent.getRevoltTurns() > 0)
		{
			changeCultureUpdateTimer(kEvent.getRevoltTurns());
			changeOccupationTimer(kEvent.getRevoltTurns());
		}

		if (0 != kEvent.getSpaceProductionModifier())
		{
			changeSpaceProductionModifier(kEvent.getSpaceProductionModifier());
		}

		if (kEvent.getMaxPillage() > 0)
		{
			FAssert(kEvent.getMaxPillage() >= kEvent.getMinPillage());
			int iNumPillage = kEvent.getMinPillage() + GC.getGameINLINE().getSorenRandNum(kEvent.getMaxPillage() - kEvent.getMinPillage(), "Pick number of event pillaged plots");

			int iNumPillaged = 0;
			for (int i = 0; i < iNumPillage; ++i)
			{
				int iRandOffset = GC.getGameINLINE().getSorenRandNum(NUM_CITY_PLOTS, "Pick event pillage plot");
				for (int j = 0; j < NUM_CITY_PLOTS; ++j)
				{
					int iPlot = (j + iRandOffset) % NUM_CITY_PLOTS;
					if (CITY_HOME_PLOT != iPlot)
					{
						CvPlot* pPlot = getCityIndexPlot(iPlot);
						if (NULL != pPlot && pPlot->getOwnerINLINE() == getOwnerINLINE())
						{
							if (NO_IMPROVEMENT != pPlot->getImprovementType() && !GC.getImprovementInfo(pPlot->getImprovementType()).isPermanent())
							{
								CvWString szBuffer = gDLL->getText("TXT_KEY_EVENT_CITY_IMPROVEMENT_DESTROYED", GC.getImprovementInfo(pPlot->getImprovementType()).getTextKeyWide());
								gDLL->getInterfaceIFace()->addHumanMessage(getOwnerINLINE(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_PILLAGED", MESSAGE_TYPE_INFO, GC.getImprovementInfo(pPlot->getImprovementType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), pPlot->getX_INLINE(), pPlot->getY_INLINE(), true, true);
								pPlot->setImprovementType(NO_IMPROVEMENT);
								++iNumPillaged;
								break;
							}
						}
					}
				}
			}

			PlayerTypes eOtherPlayer = kTriggeredData.m_eOtherPlayer;
			if (!kEvent.isCityEffect() && kEvent.isOtherPlayerCityEffect())
			{
				eOtherPlayer = kTriggeredData.m_ePlayer;
			}

			if (NO_PLAYER != eOtherPlayer)
			{
				CvWString szBuffer = gDLL->getText("TXT_KEY_EVENT_NUM_CITY_IMPROVEMENTS_DESTROYED", iNumPillaged, GET_PLAYER(getOwnerINLINE()).getCivilizationAdjectiveKey());
				gDLL->getInterfaceIFace()->addHumanMessage(eOtherPlayer, false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_PILLAGED", MESSAGE_TYPE_INFO);
			}
		}

		for (int i = 0; i < GC.getNumSpecialistInfos(); ++i)
		{
			if (kEvent.getFreeSpecialistCount(i) > 0)
			{
				changeFreeSpecialistCount((SpecialistTypes)i, kEvent.getFreeSpecialistCount(i));
			}
		}

		if (kEvent.getCulture() != 0)
		{
			changeCulture(getOwnerINLINE(), kEvent.getCulture(), true, true);
		}
	}


	if (kEvent.getUnitClass() != NO_UNITCLASS)
	{
		UnitTypes eUnit = (UnitTypes)GC.getCivilizationInfo(getCivilizationType()).getCivilizationUnits(kEvent.getUnitClass());
		if (eUnit != NO_UNIT)
		{
			for (int i = 0; i < kEvent.getNumUnits(); ++i)
			{
				GET_PLAYER(getOwnerINLINE()).initUnit(eUnit, getX_INLINE(), getY_INLINE());
			}
		}
	}

	if (kEvent.getBuildingClass() != NO_BUILDINGCLASS)
	{
		BuildingTypes eBuilding = (BuildingTypes)GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(kEvent.getBuildingClass());
		if (eBuilding != NO_BUILDING)
		{
			if (0 != kEvent.getBuildingChange())
			{
				setNumRealBuilding(eBuilding, getNumRealBuilding(eBuilding) + kEvent.getBuildingChange());
			}
		}
	}

	if (kEvent.getNumBuildingYieldChanges() > 0)
	{
		for (int iBuildingClass = 0; iBuildingClass < GC.getNumBuildingClassInfos(); ++iBuildingClass)
		{
			for (int iYield = 0; iYield < NUM_YIELD_TYPES; ++iYield)
			{
				setBuildingYieldChange((BuildingClassTypes)iBuildingClass, (YieldTypes)iYield, getBuildingYieldChange((BuildingClassTypes)iBuildingClass, (YieldTypes)iYield) + kEvent.getBuildingYieldChange(iBuildingClass, iYield));
			}
		}
	}

	if (kEvent.getNumBuildingCommerceChanges() > 0)
	{
		for (int iBuildingClass = 0; iBuildingClass < GC.getNumBuildingClassInfos(); ++iBuildingClass)
		{
			for (int iCommerce = 0; iCommerce < NUM_COMMERCE_TYPES; ++iCommerce)
			{
				setBuildingCommerceChange((BuildingClassTypes)iBuildingClass, (CommerceTypes)iCommerce, getBuildingCommerceChange((BuildingClassTypes)iBuildingClass, (CommerceTypes)iCommerce) + kEvent.getBuildingCommerceChange(iBuildingClass, iCommerce));
			}
		}
	}

	if (kEvent.getNumBuildingHappyChanges() > 0)
	{
		for (int iBuildingClass = 0; iBuildingClass < GC.getNumBuildingClassInfos(); ++iBuildingClass)
		{
			setBuildingHappyChange((BuildingClassTypes)iBuildingClass, kEvent.getBuildingHappyChange(iBuildingClass));
		}
	}

	if (kEvent.getNumBuildingHealthChanges() > 0)
	{
		for (int iBuildingClass = 0; iBuildingClass < GC.getNumBuildingClassInfos(); ++iBuildingClass)
		{
			setBuildingHealthChange((BuildingClassTypes)iBuildingClass, kEvent.getBuildingHealthChange(iBuildingClass));
		}
	}

	if (bClear)
	{
		for (int i = 0; i < GC.getNumEventInfos(); ++i)
		{
			setEventOccured((EventTypes)i, false);
		}
	}
}

bool CvCity::isEventOccured(EventTypes eEvent) const
{
	for (std::vector<EventTypes>::const_iterator it = m_aEventsOccured.begin(); it != m_aEventsOccured.end(); ++it)
	{
		if (*it == eEvent)
		{
			return true;
		}
	}

	return false;
}

void CvCity::setEventOccured(EventTypes eEvent, bool bOccured)
{
	for (std::vector<EventTypes>::iterator it = m_aEventsOccured.begin(); it != m_aEventsOccured.end(); ++it)
	{
		if (*it == eEvent)
		{
			if (!bOccured)
			{
				m_aEventsOccured.erase(it);
			}
			return;
		}
	}

	if (bOccured)
	{
		m_aEventsOccured.push_back(eEvent);
	}
}

// CACHE: cache frequently used values
///////////////////////////////////////
bool CvCity::hasShrine(ReligionTypes eReligion) const
{
	bool bHasShrine = false;
	
	// note, for normal XML, this count will be one, there is only one shrine of each religion
	int	shrineBuildingCount = GC.getGameINLINE().getShrineBuildingCount(eReligion);
	for (int iI = 0; iI < shrineBuildingCount; iI++)
	{
		BuildingTypes eBuilding = GC.getGameINLINE().getShrineBuilding(iI, eReligion);

		if (getNumBuilding(eBuilding) > 0)
		{
			bHasShrine = true;
			break;
		}
	}

	return bHasShrine;
}

void CvCity::invalidatePopulationRankCache()
{
	m_bPopulationRankValid = false;
}

void CvCity::invalidateYieldRankCache(YieldTypes eYield)
{
	FAssertMsg(eYield >= NO_YIELD && eYield < NUM_YIELD_TYPES, "invalidateYieldRankCache passed bogus yield index");

	if (eYield == NO_YIELD)
	{
		for (int iI = 0; iI < NUM_YIELD_TYPES; iI++)
		{
			m_abBaseYieldRankValid[iI] = false;
			m_abYieldRankValid[iI] = false;
		}
	}
	else
	{
		m_abBaseYieldRankValid[eYield] = false;
		m_abYieldRankValid[eYield] = false;
	}
}

void CvCity::invalidateCommerceRankCache(CommerceTypes eCommerce)
{
	FAssertMsg(eCommerce >= NO_COMMERCE && eCommerce < NUM_COMMERCE_TYPES, "invalidateCommerceRankCache passed bogus commerce index");

	if (eCommerce == NO_COMMERCE)
	{
		for (int iI = 0; iI < NUM_COMMERCE_TYPES; iI++)
		{
			m_abCommerceRankValid[iI] = false;
		}
	}
	else
	{
		m_abCommerceRankValid[eCommerce] = false;
	}
}

// MOD - START - Advanced Yield and Commerce Effects
int CvCity::getYieldPerBuilding(BuildingTypes eBuilding, YieldTypes eYield) const
{
	FASSERT_BOUNDS(0, GC.getNumBuildingInfos(), eBuilding, "CvCity::getYieldPerBuilding");
	FASSERT_BOUNDS(0, NUM_YIELD_TYPES, eYield, "CvCity::getYieldPerBuilding");
	const CvPlayer& kPlayer = GET_PLAYER(getOwnerINLINE());
	const CvBuildingInfo& kBuilding = GC.getBuildingInfo(eBuilding);
	BuildingClassTypes eBuildingClass = (BuildingClassTypes)kBuilding.getBuildingClassType();
	return kBuilding.getYieldChange(eYield) + getBuildingYieldChange(eBuildingClass, eYield) + kPlayer.getBuildingYieldChange(eBuildingClass, eYield);
}

void CvCity::applyBuildingYieldChange(BuildingClassTypes eBuildingClass, YieldTypes eYield, int iChange)
{
	BuildingTypes eBuilding = (BuildingTypes)GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(eBuildingClass);
	if (NO_BUILDING != eBuilding)
	{
		if (getNumActiveBuilding(eBuilding) > 0)
		{
			changeActualBaseYieldRate(eYield, iChange * getNumActiveBuilding(eBuilding));
		}
	}
}
// MOD - END - Advanced Yield and Commerce Effects

int CvCity::getBuildingYieldChange(BuildingClassTypes eBuildingClass, YieldTypes eYield) const
{
	for (std::vector<BuildingYieldChange>::const_iterator it = m_aBuildingYieldChange.begin(); it != m_aBuildingYieldChange.end(); ++it)
	{
		if ((*it).eBuildingClass == eBuildingClass && (*it).eYield == eYield)
		{
			return (*it).iChange;
		}
	}

	return 0;
}

void CvCity::setBuildingYieldChange(BuildingClassTypes eBuildingClass, YieldTypes eYield, int iChange)
{
	for (std::vector<BuildingYieldChange>::iterator it = m_aBuildingYieldChange.begin(); it != m_aBuildingYieldChange.end(); ++it)
	{
		if ((*it).eBuildingClass == eBuildingClass && (*it).eYield == eYield)
		{
			int iOldChange = (*it).iChange;
			if (iOldChange != iChange)
			{

				if (iChange == 0)
				{
					m_aBuildingYieldChange.erase(it);
				}
				else
				{
					(*it).iChange = iChange;
				}

				BuildingTypes eBuilding = (BuildingTypes)GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(eBuildingClass);
				if (NO_BUILDING != eBuilding)
				{
					if (getNumActiveBuilding(eBuilding) > 0)
					{
						// MOD - START - Negative Yield Acceptance
						//changeBaseYieldRate(eYield, (iChange - iOldChange) * getNumActiveBuilding(eBuilding));
						changeActualBaseYieldRate(eYield, (iChange - iOldChange) * getNumActiveBuilding(eBuilding));
						// MOD - END - Negative Yield Acceptance
					}
				}
			}

			return;
		}
	}

	if (0 != iChange)
	{
		BuildingYieldChange kChange;
		kChange.eBuildingClass = eBuildingClass;
		kChange.eYield = eYield;
		kChange.iChange = iChange;
		m_aBuildingYieldChange.push_back(kChange);

		BuildingTypes eBuilding = (BuildingTypes)GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(eBuildingClass);
		if (NO_BUILDING != eBuilding)
		{
			if (getNumActiveBuilding(eBuilding) > 0)
			{
				// MOD - START - Negative Yield Acceptance
				//changeBaseYieldRate(eYield, iChange * getNumActiveBuilding(eBuilding));
				changeActualBaseYieldRate(eYield, iChange * getNumActiveBuilding(eBuilding));
				// MOD - END - Negative Yield Acceptance
			}
		}
	}
}

void CvCity::changeBuildingYieldChange(BuildingClassTypes eBuildingClass, YieldTypes eYield, int iChange)
{
	setBuildingYieldChange(eBuildingClass, eYield, getBuildingYieldChange(eBuildingClass, eYield) + iChange);
}

int CvCity::getBuildingCommerceChange(BuildingClassTypes eBuildingClass, CommerceTypes eCommerce) const
{
	for (std::vector<BuildingCommerceChange>::const_iterator it = m_aBuildingCommerceChange.begin(); it != m_aBuildingCommerceChange.end(); ++it)
	{
		if ((*it).eBuildingClass == eBuildingClass && (*it).eCommerce == eCommerce)
		{
			return (*it).iChange;
		}
	}

	return 0;
}

void CvCity::setBuildingCommerceChange(BuildingClassTypes eBuildingClass, CommerceTypes eCommerce, int iChange)
{
	for (std::vector<BuildingCommerceChange>::iterator it = m_aBuildingCommerceChange.begin(); it != m_aBuildingCommerceChange.end(); ++it)
	{
		if ((*it).eBuildingClass == eBuildingClass && (*it).eCommerce == eCommerce)
		{
			if ((*it).iChange != iChange)
			{
				if (iChange == 0)
				{
					m_aBuildingCommerceChange.erase(it);
				}
				else
				{
					(*it).iChange = iChange;
				}

				updateBuildingCommerce();
			}

			return;
		}
	}

	if (0 != iChange)
	{
		BuildingCommerceChange kChange;
		kChange.eBuildingClass = eBuildingClass;
		kChange.eCommerce = eCommerce;
		kChange.iChange = iChange;
		m_aBuildingCommerceChange.push_back(kChange);

		updateBuildingCommerce();
	}
}

void CvCity::changeBuildingCommerceChange(BuildingClassTypes eBuildingClass, CommerceTypes eCommerce, int iChange)
{
	setBuildingCommerceChange(eBuildingClass, eCommerce, getBuildingCommerceChange(eBuildingClass, eCommerce) + iChange);
}

/************************************************************************************************/
/* UNOFFICIAL_PATCH                       10/22/09                                jdog5000      */
/*                                                                                              */
/* Bugfix                                                                                       */
/************************************************************************************************/
/* orginal bts code
void CvCity::setBuildingHappyChange(BuildingClassTypes eBuildingClass, int iChange)
{
	for (BuildingChangeArray::iterator it = m_aBuildingHappyChange.begin(); it != m_aBuildingHappyChange.end(); ++it)
	{
		if ((*it).first == eBuildingClass)
		{
			if ((*it).second != iChange)
			{
				if ((*it).second > 0)
				{
					changeBuildingGoodHappiness(-(*it).second);
				}
				else if ((*it).second < 0)
				{
					changeBuildingBadHappiness((*it).second);
				}

				if (iChange == 0)
				{
					m_aBuildingHappyChange.erase(it);
				}
				else
				{
					(*it).second = iChange;
				}

				if (iChange > 0)
				{
					changeBuildingGoodHappiness(iChange);
				}
				else if (iChange < 0)
				{
					changeBuildingGoodHappiness(-iChange);
				}
			}

			return;
		}
	}

	if (0 != iChange)
	{
		m_aBuildingHappyChange.push_back(std::make_pair(eBuildingClass, iChange));

		if (iChange > 0)
		{
			changeBuildingGoodHappiness(iChange);
		}
		else if (iChange < 0)
		{
			changeBuildingGoodHappiness(-iChange);
		}
	}
}
*/
void CvCity::setBuildingHappyChange(BuildingClassTypes eBuildingClass, int iChange)
{
	for (BuildingChangeArray::iterator it = m_aBuildingHappyChange.begin(); it != m_aBuildingHappyChange.end(); ++it)
	{
		if ((*it).first == eBuildingClass)
		{
			if ((*it).second != iChange)
			{
				int iOldChange = (*it).second;

				m_aBuildingHappyChange.erase(it);

				BuildingTypes eBuilding = (BuildingTypes)GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(eBuildingClass);
				if (NO_BUILDING != eBuilding)
				{
					if (getNumActiveBuilding(eBuilding) > 0)
					{

						if (iOldChange > 0)
						{
							changeBuildingGoodHappiness(-iOldChange);
						}
						else if (iOldChange < 0)
						{
							changeBuildingBadHappiness(-iOldChange);
						}

						if( iChange != 0 )
						{
							m_aBuildingHappyChange.push_back(std::make_pair(eBuildingClass, iChange));
							if (iChange > 0)
							{
								changeBuildingGoodHappiness(iChange);
							}
							else if (iChange < 0)
							{
								changeBuildingBadHappiness(iChange);
							}
						}
					}
				}
			}

			return;
		}
	}

	if (0 != iChange)
	{
		BuildingTypes eBuilding = (BuildingTypes)GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(eBuildingClass);
		if (NO_BUILDING != eBuilding)
		{
			if (getNumActiveBuilding(eBuilding) > 0)
			{
				m_aBuildingHappyChange.push_back(std::make_pair(eBuildingClass, iChange));

				if (iChange > 0)
				{
					changeBuildingGoodHappiness(iChange);
				}
				else if (iChange < 0)
				{
					changeBuildingBadHappiness(iChange);
				}
			}
		}
	}
}
/************************************************************************************************/
/* UNOFFICIAL_PATCH                        END                                                  */
/************************************************************************************************/

int CvCity::getBuildingHappyChange(BuildingClassTypes eBuildingClass) const
{
	for (BuildingChangeArray::const_iterator it = m_aBuildingHappyChange.begin(); it != m_aBuildingHappyChange.end(); ++it)
	{
		if ((*it).first == eBuildingClass)
		{
			return (*it).second;
		}
	}

	return 0;
}

/************************************************************************************************/
/* UNOFFICIAL_PATCH                       10/22/09                                jdog5000      */
/*                                                                                              */
/* Bugfix                                                                                       */
/************************************************************************************************/
/* orginal bts code
void CvCity::setBuildingHealthChange(BuildingClassTypes eBuildingClass, int iChange)
{
	for (BuildingChangeArray::iterator it = m_aBuildingHealthChange.begin(); it != m_aBuildingHealthChange.end(); ++it)
	{
		if ((*it).first == eBuildingClass)
		{
			if ((*it).second != iChange)
			{
				if ((*it).second > 0)
				{
					changeBuildingGoodHealth(-(*it).second);
				}
				else if ((*it).second < 0)
				{
					changeBuildingBadHealth((*it).second);
				}

				if (iChange == 0)
				{
					m_aBuildingHealthChange.erase(it);
				}
				else
				{
					(*it).second = iChange;
				}

				if (iChange > 0)
				{
					changeBuildingGoodHealth(iChange);
				}
				else if (iChange < 0)
				{
					changeBuildingBadHealth(-iChange);
				}
			}

			return;
		}
	}

	if (0 != iChange)
	{
		m_aBuildingHealthChange.push_back(std::make_pair(eBuildingClass, iChange));

		if (iChange > 0)
		{
			changeBuildingGoodHappiness(iChange);
		}
		else if (iChange < 0)
		{
			changeBuildingGoodHappiness(-iChange);
		}
	}
}
*/
void CvCity::setBuildingHealthChange(BuildingClassTypes eBuildingClass, int iChange)
{
	for (BuildingChangeArray::iterator it = m_aBuildingHealthChange.begin(); it != m_aBuildingHealthChange.end(); ++it)
	{
		if ((*it).first == eBuildingClass)
		{
			if ((*it).second != iChange)
			{
				int iOldChange = (*it).second;

				m_aBuildingHealthChange.erase(it);

				BuildingTypes eBuilding = (BuildingTypes)GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(eBuildingClass);
				if (NO_BUILDING != eBuilding)
				{
					if (getNumActiveBuilding(eBuilding) > 0)
					{
						if (iOldChange > 0)
						{
							changeBuildingGoodHealth(-iOldChange);
						}
						else if (iOldChange < 0)
						{
							changeBuildingBadHealth(-iOldChange);
						}

						if( iChange != 0 )
						{
							m_aBuildingHealthChange.push_back(std::make_pair(eBuildingClass, iChange));
							if (iChange > 0)
							{
								changeBuildingGoodHealth(iChange);
							}
							else if (iChange < 0)
							{
								changeBuildingBadHealth(iChange);
							}
						}
					}
				}
			}

			return;
		}
	}

	if (0 != iChange)
	{
		BuildingTypes eBuilding = (BuildingTypes)GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(eBuildingClass);
		if (NO_BUILDING != eBuilding)
		{
			if (getNumActiveBuilding(eBuilding) > 0)
			{	
				m_aBuildingHealthChange.push_back(std::make_pair(eBuildingClass, iChange));

				if (iChange > 0)
				{
					changeBuildingGoodHealth(iChange);
				}
				else if (iChange < 0)
				{
					changeBuildingBadHealth(iChange);
				}
			}
		}
	}
}
/************************************************************************************************/
/* UNOFFICIAL_PATCH                        END                                                  */
/************************************************************************************************/

int CvCity::getBuildingHealthChange(BuildingClassTypes eBuildingClass) const
{
	for (BuildingChangeArray::const_iterator it = m_aBuildingHealthChange.begin(); it != m_aBuildingHealthChange.end(); ++it)
	{
		if ((*it).first == eBuildingClass)
		{
			return (*it).second;
		}
	}

	return 0;
}

void CvCity::liberate(bool bConquest, bool bVassalGift)
{
	CvPlot* pPlot = plot();
	PlayerTypes ePlayer = getLiberationPlayer(bConquest, bVassalGift);
	PlayerTypes eOwner = getOwnerINLINE();

	if (NO_PLAYER != ePlayer)
	{
		int iOldOwnerCulture = getCultureTimes100(eOwner);
		int iOldMasterLand = 0;
		int iOldVassalLand = 0;
		bool bPreviouslyOwned = isEverOwned(ePlayer); // K-Mod, for use below
		if (GET_TEAM(GET_PLAYER(ePlayer).getTeam()).isVassal(GET_PLAYER(eOwner).getTeam()))
		{
			iOldMasterLand = GET_TEAM(GET_PLAYER(eOwner).getTeam()).getTotalLand();
			iOldVassalLand = GET_TEAM(GET_PLAYER(ePlayer).getTeam()).getTotalLand(false);
		}

		CvWString szBuffer = gDLL->getText("TXT_KEY_MISC_CITY_LIBERATED", getNameKey(), GET_PLAYER(eOwner).getNameKey(), GET_PLAYER(ePlayer).getCivilizationAdjectiveKey());
		for (int iI = 0; iI < MAX_PLAYERS; ++iI)
		{
			if (GET_PLAYER((PlayerTypes)iI).isAlive())
			{
				if (isRevealed(GET_PLAYER((PlayerTypes)iI).getTeam(), false))
				{
					gDLL->getInterfaceIFace()->addHumanMessage(((PlayerTypes)iI), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_REVOLTEND", MESSAGE_TYPE_MAJOR_EVENT, ARTFILEMGR.getInterfaceArtInfo("WORLDBUILDER_CITY_EDIT")->getPath(), (ColorTypes)GC.getInfoTypeForString("COLOR_HIGHLIGHT_TEXT"), getX_INLINE(), getY_INLINE(), true, true);
				}
			}
		}
		GC.getGameINLINE().addReplayMessage(REPLAY_MESSAGE_MAJOR_EVENT, eOwner, szBuffer, getX_INLINE(), getY_INLINE(), (ColorTypes)GC.getInfoTypeForString("COLOR_HIGHLIGHT_TEXT"));

		GET_PLAYER(ePlayer).acquireCity(this, false, true, true);
		GET_PLAYER(ePlayer).AI_changeMemoryCount(eOwner, MEMORY_LIBERATED_CITIES, 1);

		if (GET_TEAM(GET_PLAYER(ePlayer).getTeam()).isVassal(GET_PLAYER(eOwner).getTeam()))
		{
			int iNewMasterLand = GET_TEAM(GET_PLAYER(eOwner).getTeam()).getTotalLand();
			int iNewVassalLand = GET_TEAM(GET_PLAYER(ePlayer).getTeam()).getTotalLand(false);

			GET_TEAM(GET_PLAYER(ePlayer).getTeam()).setMasterPower(GET_TEAM(GET_PLAYER(ePlayer).getTeam()).getMasterPower() + iNewMasterLand - iOldMasterLand);
			GET_TEAM(GET_PLAYER(ePlayer).getTeam()).setVassalPower(GET_TEAM(GET_PLAYER(ePlayer).getTeam()).getVassalPower() + iNewVassalLand - iOldVassalLand);
		}

		if (NULL != pPlot)
		{
			CvCity* pCity = pPlot->getPlotCity();
			if (NULL != pCity)
			{
/*
** K-Mod, 7/jan/11, karadoc
** This mechanic was exploitable. Players could increase their culture indefinitely in a single turn by gifting cities backwards and forwards.
** I've attempted to close the exploit.
*/
				if (!bPreviouslyOwned) // K-Mod
					pCity->setCultureTimes100(ePlayer, pCity->getCultureTimes100(ePlayer) + iOldOwnerCulture / 2, true, true);
/*
** K-Mod end
*/
			}

			if (GET_TEAM(GET_PLAYER(ePlayer).getTeam()).isAVassal())
			{
				for (int i = 0; i < GC.getCachedINT(GD_COLONY_NUM_FREE_DEFENDERS); ++i)
				{
					pCity->initConscriptedUnit();
				}
			}
		}
	}
}

PlayerTypes CvCity::getLiberationPlayer(bool bConquest, bool bVassalGift) const
{
	if (isCapital())
	{
		return NO_PLAYER;
	}

	for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; ++iPlayer)
	{
		CvPlayer& kLoopPlayer = GET_PLAYER((PlayerTypes)iPlayer);
		if (kLoopPlayer.isAlive() && kLoopPlayer.getParent() == getOwnerINLINE())
		{
			CvCity* pLoopCapital = kLoopPlayer.getCapitalCity();
			if (NULL != pLoopCapital)
			{
				if (pLoopCapital->area() == area())
				{
					return (PlayerTypes)iPlayer;
				}
			}
		}
	}

	CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());
	if (kOwner.canSplitEmpire() && kOwner.canSplitArea(area()->getID()))
	{
		PlayerTypes ePlayer = GET_PLAYER(getOwnerINLINE()).getSplitEmpirePlayer(area()->getID());

		if (NO_PLAYER != ePlayer)
		{
			if (GET_PLAYER(ePlayer).isAlive())
			{
				return ePlayer;
			}
		}
	}

	PlayerTypes eBestPlayer = NO_PLAYER;
	int iBestValue = 0;

	int iTotalCultureTimes100 = countTotalCultureTimes100();
	// K-Mod - Base culture which is added to dilute the true culture values
	const int iBaseCulture = GC.getNumCultureLevelInfos() > 1
		? 50 * GC.getCultureLevelInfo((CultureLevelTypes)1).getSpeedThreshold(GC.getGameINLINE().getGameSpeedType())
		: 100;
	// K-Mod end

	// K-Mod. I've flattened the if blocks into if! continue conditions.
	// and I've changed the type of the iterator of the loop, from int to PlayerTypes

	//for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; ++iPlayer)
	for (PlayerTypes ePlayer = (PlayerTypes)0; ePlayer < MAX_CIV_PLAYERS; ePlayer = (PlayerTypes)(ePlayer+1))
	{
		CvPlayerAI& kLoopPlayer = GET_PLAYER(ePlayer);

		if (!kLoopPlayer.isAlive())
			continue;

		if (!kLoopPlayer.canReceiveTradeCity())
			continue;

		CvCity* pCapital = kLoopPlayer.getCapitalCity();
		if (pCapital == NULL)
			continue;

		// Realism Invictus: the liberating player's own vassals get strong priority.
		bool bOwnerVassal = (kLoopPlayer.getTeam() != getTeam())
			&& GET_TEAM(kLoopPlayer.getTeam()).isVassal(getTeam());

		if (!isEverOwned(kLoopPlayer.getID()))
		{
			// Non-owners are normally excluded, but an own vassal may receive a
			// city it never held if its capital sits on this same landmass.
			// Restricted to active manual assignment (bVassalGift): we don't
			// want never-owned cities leaking into the passive "return city"
			// popup or diplomacy, which would bypass the circumstances under
			// which you couldn't return the city manually. Also exclude cities
			// the liberating player founded, so we don't route our own cities.
			if (!bVassalGift || !bOwnerVassal || pCapital->area() != area()
				|| getOriginalOwner() == getOwnerINLINE())
				continue;
		}

		int iCapitalDistance = ::plotDistance(getX_INLINE(), getY_INLINE(), pCapital->getX_INLINE(), pCapital->getY_INLINE());
		if (area() != pCapital->area())
		{
			iCapitalDistance *= 2;
		}

		//int iCultureTimes100 = getCultureTimes100(ePlayer);
		int iCultureTimes100 = iBaseCulture + getCultureTimes100(ePlayer);// K-Mod

		if (bConquest)
		{
			if (ePlayer == getOriginalOwner())
			{
				iCultureTimes100 *= 3;
				iCultureTimes100 /= 2;
			}
		}

		if (kLoopPlayer.getTeam() == getTeam()
			|| GET_TEAM(kLoopPlayer.getTeam()).isVassal(getTeam())
			|| GET_TEAM(getTeam()).isVassal(kLoopPlayer.getTeam()))
		{
			// K-Mod: I don't see why the total culture should be used in this way. (I haven't changed anything)
			iCultureTimes100 *= 2;
			iCultureTimes100 = (iCultureTimes100 + iTotalCultureTimes100) / 2;
		}

		// K-Mod - adjust culture score based on plot ownership.
		iCultureTimes100 *= 100 + plot()->calculateTeamCulturePercent(kLoopPlayer.getTeam());
		iCultureTimes100 /= 100;
		// K-Mod end

		//int iValue = std::max(100, iCultureTimes100) / std::max(1, iCapitalDistance);
		int iValue = iCultureTimes100 / std::max(1, iCapitalDistance); // K-Mod (minimum culture moved higher up)

		// Realism Invictus: strong (but non-absolute) bias toward the owner's own
		// vassals, in active manual assignment only (not passive/diplomacy paths).
		if (bVassalGift && bOwnerVassal)
		{
			iValue *= 8;
		}

		if (iValue > iBestValue)
		{
			iBestValue = iValue;
			eBestPlayer = ePlayer;
		}
	}

	if (NO_PLAYER != eBestPlayer)
	{
		if (getOwnerINLINE() == eBestPlayer)
		{
			return NO_PLAYER;
		}

		for (int iPlot = 0; iPlot < NUM_CITY_PLOTS; ++iPlot)
		{
			CvPlot* pLoopPlot = ::plotCity(getX_INLINE(), getY_INLINE(), iPlot);

			if (NULL != pLoopPlot)
			{
				if (pLoopPlot->isVisibleEnemyUnit(eBestPlayer))
				{
					return NO_PLAYER;
				}
			}
		}
	}

	return eBestPlayer;
}

int CvCity::getBestYieldAvailable(YieldTypes eYield) const
{
	int iBestYieldAvailable = 0;

	for (int iJ = 0; iJ < NUM_CITY_PLOTS; ++iJ)
	{
		if (iJ != CITY_HOME_PLOT)
		{
			if (!isWorkingPlot(iJ))
			{
				CvPlot* pPlot = getCityIndexPlot(iJ);

				if (NULL != pPlot && canWork(pPlot))
				{
					if (pPlot->getYield(eYield) > iBestYieldAvailable)
					{
						iBestYieldAvailable = pPlot->getYield(eYield);
					}
				}
			}
		}
	}

	for (int iJ = 0; iJ < GC.getNumSpecialistInfos(); ++iJ)
	{
		if (isSpecialistValid((SpecialistTypes)iJ, 1))
		{
			int iYield = GC.getSpecialistInfo((SpecialistTypes)iJ).getYieldChange(eYield);
			if (iYield > iBestYieldAvailable)
			{
				iBestYieldAvailable = iYield;
			}
		}
	}

	return iBestYieldAvailable;
}

bool CvCity::isAutoRaze() const
{
	if (!GC.getGameINLINE().isOption(GAMEOPTION_NO_CITY_RAZING))
	{
		if (getHighestPopulation() == 1)
		{
			return true;
		}

		if (GC.getGameINLINE().getMaxCityElimination() > 0)
		{
			return true;
		}
	}

	if (GC.getGameINLINE().isOption(GAMEOPTION_ONE_CITY_CHALLENGE) && isHuman())
	{
		return true;
	}

	return false;
}

int CvCity::getMusicScriptId() const
{
	bool bIsHappy = true;
	if (GC.getGameINLINE().getActiveTeam() == getTeam())
	{
		if (angryPopulation() > 0)
		{
			bIsHappy = false;
		}
	}
	else
	{			
		if (GET_TEAM(GC.getGameINLINE().getActiveTeam()).isAtWar(getTeam()))
		{
			bIsHappy = false;
		}
	}

	CvLeaderHeadInfo& kLeaderInfo = GC.getLeaderHeadInfo(GET_PLAYER(getOwnerINLINE()).getLeaderType());
	EraTypes eCurEra = GET_PLAYER(getOwnerINLINE()).getCurrentEra();
	if (bIsHappy)
	{	
		return (kLeaderInfo.getDiploPeaceMusicScriptIds(eCurEra));
	}
	else
	{
		return (kLeaderInfo.getDiploWarMusicScriptIds(eCurEra));
	}
}

int CvCity::getSoundscapeScriptId() const
{
	return GC.getEraInfo(GET_PLAYER(getOwnerINLINE()).getCurrentEra()).getCitySoundscapeSciptId(getCitySizeType());
}

void CvCity::cheat(bool bCtrl, bool bAlt, bool bShift)
{
	if (gDLL->getChtLvl() > 0)
	{
		if (bCtrl)
		{
			changeCulture(getOwnerINLINE(), 10, true, true);
		}
		else if (bShift)
		{
			changePopulation(1);
		}
		else
		{
			popOrder(0, true);
		}
	}
}

void CvCity::getBuildQueue(std::vector<std::string>& astrQueue) const
{
	CLLNode<OrderData>* pNode = headOrderQueueNode();
	while (pNode != NULL)
	{
		switch (pNode->m_data.eOrderType)
		{
		case ORDER_TRAIN:
			astrQueue.push_back(GC.getUnitInfo((UnitTypes)(pNode->m_data.iData1)).getType());
			break;

		case ORDER_CONSTRUCT:
			astrQueue.push_back(GC.getBuildingInfo((BuildingTypes)(pNode->m_data.iData1)).getType());
			break;

		case ORDER_CREATE:
			astrQueue.push_back(GC.getProjectInfo((ProjectTypes)(pNode->m_data.iData1)).getType());
			break;

		case ORDER_MAINTAIN:
			astrQueue.push_back(GC.getProcessInfo((ProcessTypes)(pNode->m_data.iData1)).getType());
			break;

		default:
			FAssert(false);
			break;
		}

		pNode = nextOrderQueueNode(pNode);
	}
}

// MOD - START - Building Timer
int CvCity::getBuildingOriginalTurn(BuildingTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex expected to be >= 0");
	FAssertMsg(eIndex < GC.getNumBuildingInfos(), "eIndex expected to be < GC.getNumBuildingInfos()");
	return m_paiBuildingOriginalTurn[eIndex];
}

void CvCity::doBuildingTimed()
{
	int iI;
	BuildingTypes eLoopBuilding;
	CvWString szBuffer;

	for (iI = 0; iI < GC.getNumBuildingClassInfos(); iI++)
	{
		eLoopBuilding = ((BuildingTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(iI)));
		if (eLoopBuilding != NO_BUILDING)
		{
			if (getNumRealBuilding(eLoopBuilding) > 0)
			{
				int iTimer = GC.getBuildingInfo(eLoopBuilding).getTimer();
				if ( iTimer > 0)
				{
					if((GC.getGameINLINE().getGameTurn() - getBuildingOriginalTurn(eLoopBuilding)) >= iTimer)
					{
						setNumRealBuilding(eLoopBuilding, 0);
						szBuffer = gDLL->getText("TXT_KEY_CITY_BUILDING_REMOVED", GC.getBuildingInfo(eLoopBuilding).getTextKeyWide(), getNameKey());
						gDLL->getInterfaceIFace()->addHumanMessage(getOwnerINLINE(), false, GC.getCachedINT(GD_EVENT_MESSAGE_TIME), szBuffer, GC.getBuildingInfo(eLoopBuilding).getConstructSound(), MESSAGE_TYPE_MINOR_EVENT, GC.getBuildingInfo(eLoopBuilding).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_WHITE"), getX_INLINE(), getY_INLINE(), true, true);
					}
				}
			}
		}
	}
	return;
}
// MOD - END - Building Timer

int CvCity::getCitySeparatism() const
{
	return m_iCitySeparatism;
}

void CvCity::changeCitySeparatism(int iChange)
{
	m_iCitySeparatism = iChange;
}

int CvCity::getCitySeparatismTemp() const
{
	int iBuilding = 0;
	long iEspionage = 0;
	int iI = 0;
	long iTrueYieldRate;
	
	iTrueYieldRate = ((getYieldRate(YIELD_COMMERCE) * 100) + getDecimalTrade()) / 100;
	
	for (iI = 0; iI < GC.getNumBuildingClassInfos(); iI++)
	{
		BuildingTypes eLoopBuilding = ((BuildingTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(iI)));
		if (eLoopBuilding != NO_BUILDING)
		{
			if (((GC.getBuildingInfo(eLoopBuilding).getSeparatism() > 0) || (GC.getBuildingInfo(eLoopBuilding).getSeparatism() < -1)) && (GC.getBuildingInfo(eLoopBuilding).getTimer() > 0))
			{
				iBuilding += getNumActiveBuilding(eLoopBuilding) * GC.getBuildingInfo(eLoopBuilding).getSeparatism();
			}
		}
	}	
	
	iEspionage += getCommerceFromPercent(COMMERCE_ESPIONAGE, iTrueYieldRate) + getSpecialistCommerce(COMMERCE_ESPIONAGE);
	iEspionage *= getTotalCommerceRateModifier(COMMERCE_ESPIONAGE) / 100;
	iEspionage *= GC.getCachedINT(GD_SEPARATISM_ESPIONAGE);
	
	return (iBuilding + (int)iEspionage);
}

int CvCity::getCitySeparatismHappy() const
{
	int iEraModifier = 100; 
	int iHappyNeg = 0;
	int iEra = GC.getGameINLINE().getSeparatismEra();

	iHappyNeg = (unhappyLevel() - happyLevel()) * GC.getCachedINT(GD_SEPARATISM_HAPPINESS);
	
	if (iEra > 4)
	{
		iHappyNeg /= 2;
	}
	
	return std::max(0,iHappyNeg);
}

int CvCity::getCitySeparatismHealth() const
{
	return std::max(0,((badHealth() - goodHealth()) * GC.getCachedINT(GD_SEPARATISM_HEALTH)));
}

int CvCity::getCitySeparatismReligion() const
{
	int iEraModifier = 100;
	int iReligionNeg = 0;
	int iI = 0;	
	
	if ((GC.getGameINLINE().getSeparatismEra() < 2) || (GC.getGameINLINE().getSeparatismEra() > 3))
	{
		iEraModifier = 50;
	}
	
	ReligionTypes eStateReligion = GET_PLAYER(getOwnerINLINE()).getStateReligion();
	if (NO_RELIGION != eStateReligion)
	{
		for (iI = 0; iI < GC.getNumReligionInfos(); iI++)
		{
			if (isHasReligion((ReligionTypes)iI))
			{
				if (iI != eStateReligion)
				{
					iReligionNeg += GC.getCachedINT(GD_SEPARATISM_RELIGION);
				}
			}
			if (!isHasReligion((ReligionTypes)iI))
			{
				if (iI == eStateReligion)
				{
					iReligionNeg += GC.getCachedINT(GD_SEPARATISM_RELIGION);
				}
			}
		}
	}	
	
	if (iReligionNeg > 0)
	{
		iReligionNeg *= iEraModifier;
		iReligionNeg /= 100;
	}
	
	return iReligionNeg;
}

int CvCity::getCitySeparatismNationality() const
{
	int iEraModifier = 100; 
	int iNationalityNeg = 0;
	int iEra = GC.getGameINLINE().getSeparatismEra();
	
	if ((iEra == 0) || (iEra > 5))
	{
		iEraModifier = 50;
	}
	
	if (iEra == 4)
	{
		iEraModifier = 150;
	}
	
	iNationalityNeg = (100 - plot()->calculateCulturePercent(getOwnerINLINE())) * GC.getCachedINT(GD_SEPARATISM_NATIONALITY_TIMES_100) / 100;
	
	if (iNationalityNeg > 0)
	{
		iNationalityNeg *= iEraModifier;
		iNationalityNeg /= 100;
	}
	
	return iNationalityNeg;
}

int CvCity::getCitySeparatismOccupation() const
{
	return (getOccupationTimer() * GC.getCachedINT(GD_SEPARATISM_OCCUPATION));
}

int CvCity::getCitySeparatismBuildingsNegative() const
{
	int iBuildingNeg = 0;
	int iI = 0;
	
	for (iI = 0; iI < GC.getNumBuildingClassInfos(); iI++)
	{
		BuildingTypes eLoopBuilding = ((BuildingTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(iI)));
		if (eLoopBuilding != NO_BUILDING)
		{
			if (GC.getBuildingInfo(eLoopBuilding).getSeparatism() > 0)
			{
				iBuildingNeg += getNumActiveBuilding(eLoopBuilding) * GC.getBuildingInfo(eLoopBuilding).getSeparatism();
			}
		}
	}
	
	if (GET_PLAYER(getOwnerINLINE()).getGlobalBuildingSeparatism() > 0)
	{
		iBuildingNeg += GET_PLAYER(getOwnerINLINE()).getGlobalBuildingSeparatism();
	}	
	
	return iBuildingNeg;
}

int CvCity::getCitySeparatismPopulation() const
{
	int iEraModifier = 100; 
	int iPopulationNeg = 0;
	int iEra = GC.getGameINLINE().getSeparatismEra();
	
	if (iEra > 3)
	{
		CvCity* pCapital = GET_PLAYER(getOwnerINLINE()).getCapitalCity();
		if ((pCapital) && (pCapital->area() != area()))
		{
			iEraModifier = 200;
		}
	}
	
	iPopulationNeg = getPopulation() * GC.getCachedINT(GD_SEPARATISM_POPULATION_TIMES_100) / 100;
	iPopulationNeg *= iEraModifier;
	iPopulationNeg /= 100;
	
	return iPopulationNeg;
}

int CvCity::getCitySeparatismNegatives() const
{
	int iRevolutionNeg = 0;
	CvPlayer& kPlayer = GET_PLAYER(getOwnerINLINE());
	iRevolutionNeg += getCitySeparatismHappy();
	iRevolutionNeg += getCitySeparatismHealth();
	iRevolutionNeg += getCitySeparatismReligion();
	iRevolutionNeg += getCitySeparatismNationality();
	iRevolutionNeg += getCitySeparatismOccupation();
	iRevolutionNeg += getCitySeparatismBuildingsNegative();
	iRevolutionNeg += getCitySeparatismPopulation();
	iRevolutionNeg *= (100 + kPlayer.getRevModifier()) ;
	iRevolutionNeg /= 100;
	return iRevolutionNeg;
}

int CvCity::getCitySeparatismDefenders() const
{
	int iEraModifier = 100; 
	int iDefenders = getMilitaryHappinessUnits();
	int iEra = GC.getGameINLINE().getSeparatismEra();

	if (iEra < 3)
	{
		iEraModifier = 200;
	}
	
	if (iDefenders > 0)
	{
		iDefenders *= GC.getCachedINT(GD_SEPARATISM_UNIT);
		iDefenders *= iEraModifier;
		iDefenders /= 100;
	}
	
	return iDefenders;
}

int CvCity::getCitySeparatismCivics() const
{
	int iCivic = 0;
	int iI = 0;
	
	for (iI = 0; iI < GC.getNumCivicInfos(); iI++)
	{
		if (GET_PLAYER(getOwnerINLINE()).isCivic((CivicTypes)iI))
		{
			iCivic += GC.getCivicInfo((CivicTypes)iI).getGlobalSeparatism();
		}
	}
	
	return iCivic;
}

int CvCity::getCitySeparatismBuildingsPositive() const
{
	int iBuildingPos = 0;
	int iI = 0;
	
	for (iI = 0; iI < GC.getNumBuildingClassInfos(); iI++)
	{
		BuildingTypes eLoopBuilding = ((BuildingTypes)(GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(iI)));
		if (eLoopBuilding != NO_BUILDING)
		{
			if (GC.getBuildingInfo(eLoopBuilding).getSeparatism() < 0)
			{
				iBuildingPos += getNumActiveBuilding(eLoopBuilding) * GC.getBuildingInfo(eLoopBuilding).getSeparatism();
			}
		}
	}
	
	if (GET_PLAYER(getOwnerINLINE()).getGlobalBuildingSeparatism() < 0)
	{
		iBuildingPos += GET_PLAYER(getOwnerINLINE()).getGlobalBuildingSeparatism();
	}
	
	return iBuildingPos;
}

int CvCity::getCitySeparatismEspionage() const
{
	return (getCommerceRate(COMMERCE_ESPIONAGE) * GC.getCachedINT(GD_SEPARATISM_ESPIONAGE));
}

int CvCity::getCitySeparatismPositives() const
{
	int iRevolutionPos = 0;
	iRevolutionPos += getCitySeparatismDefenders();
	iRevolutionPos += getCitySeparatismCivics();
	iRevolutionPos += getCitySeparatismBuildingsPositive();
	iRevolutionPos += getCitySeparatismEspionage();
	return iRevolutionPos;
}

int CvCity::getCitySeparatismTotal() const
{
	int iRevolutionTotal = 0;
	iRevolutionTotal += getCitySeparatismPositives();
	iRevolutionTotal += getCitySeparatismNegatives();
	iRevolutionTotal += GC.getCachedINT(GD_SEPARATISM_BASE);
	return iRevolutionTotal;
}