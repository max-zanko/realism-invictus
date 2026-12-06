#pragma once

// unitAI.h

#ifndef CIV4_UNIT_AI_H
#define CIV4_UNIT_AI_H

#include "CvUnit.h"

class CvCity;

class CvUnitAI : public CvUnit
{

public:

	CvUnitAI();
	virtual ~CvUnitAI();

	void AI_init(UnitAITypes eUnitAI);
	void AI_uninit();
	void AI_reset(UnitAITypes eUnitAI = NO_UNITAI);

	bool AI_update();
	//bool AI_follow();
	bool AI_follow(bool bFirst = true); // K-Mod
	// K-Mod
protected:
	CvUnit* AI_findTransport(UnitAITypes eUnitAI, int iFlags = 0, int iMaxPath = MAX_INT, UnitAITypes eTransportedUnitAI = NO_UNITAI, int iMinCargo = -1, int iMinCargoSpace = -1, int iMaxCargoSpace = -1, int iMaxCargoOurUnitAI = -1);
public:
	// K-Mod end
	bool AI_load(UnitAITypes eUnitAI, MissionAITypes eMissionAI, UnitAITypes eTransportedUnitAI = NO_UNITAI, int iMinCargo = -1, int iMinCargoSpace = -1, int iMaxCargoSpace = -1, int iMaxCargoOurUnitAI = -1, int iFlags = 0, int iMaxPath = MAX_INT, int iMaxTransportPath = MAX_INT); // bbai / bts

	void AI_upgrade();

	void AI_promote();

	int AI_groupFirstVal();
	int AI_groupSecondVal();

	int AI_attackOdds(const CvPlot* pPlot, bool bPotentialEnemy) const;

	bool AI_bestCityBuild(CvCity* pCity, CvPlot** ppBestPlot = NULL, BuildTypes* peBestBuild = NULL, CvPlot* pIgnorePlot = NULL, CvUnit* pUnit = NULL);

	bool AI_isCityAIType() const;

	int AI_getBirthmark() const;
	void AI_setBirthmark(int iNewValue);

	UnitAITypes AI_getUnitAIType() const;
	void AI_setUnitAIType(UnitAITypes eNewValue);

	int AI_sacrificeValue(const CvPlot* pPlot) const;

	void read(FDataStreamBase* pStream);
	void write(FDataStreamBase* pStream);

protected:

	int m_iBirthmark;

	UnitAITypes m_eUnitAIType;

	int m_iAutomatedAbortTurn;

	// MOD - START - RI - Trapped Ship
	int m_iTrappedSinceTurn;
	int m_iTrappedLastTurn;
	bool AI_trappedShip();
	// MOD - END - RI - Trapped Ship

	bool AI_considerDOW(CvPlot* pPlot); // K-Mod
	bool AI_considerPathDOW(CvPlot* pPlot, int iFlags); // K-Mod

	void AI_animalMove();
	void AI_settleMove();
	void AI_workerMove();
	void AI_barbAttackMove();
	void AI_attackMove();
	void AI_attackCityMove();
	void AI_attackCityLemmingMove();
	void AI_collateralMove();
	void AI_pillageMove();
	void AI_reserveMove();
	void AI_counterMove();
	void AI_paratrooperMove();
	void AI_cityDefenseMove();
	void AI_cityDefenseExtraMove();
	// MOD - START - Fortification Units
	void AI_fortificationMove();
	// MOD - END - Fortification Units
	void AI_exploreMove();
	void AI_missionaryMove();
	// MOD - START - Inquisition
	void AI_inquisitorMove();
	// MOD - END - Inquisition
	void AI_prophetMove();
	void AI_artistMove();
	void AI_scientistMove();
	void AI_generalMove();
	void AI_merchantMove();
	void AI_engineerMove();
	void AI_greatSpyMove(); // K-Mod
	bool AI_greatPersonMove(); // K-Mod
	bool AI_greatPersonEscape(); // MOD - RI - Great Person Evacuation
	void AI_spyMove();
	void AI_ICBMMove();
	void AI_workerSeaMove();
	void AI_barbAttackSeaMove();
	void AI_pirateSeaMove();
	void AI_attackSeaMove();
	void AI_reserveSeaMove();
	void AI_escortSeaMove();
	void AI_exploreSeaMove();
	void AI_assaultSeaMove();
	void AI_settlerSeaMove();
	void AI_missionarySeaMove();
	// MOD - START - Inquisition
	void AI_inquisitorSeaMove();
	// MOD - END - Inquisition
	void AI_spySeaMove();
	void AI_carrierSeaMove();
	void AI_missileCarrierSeaMove();
	void AI_attackAirMove();
	void AI_defenseAirMove();
	void AI_carrierAirMove();
	void AI_missileAirMove();

	void AI_networkAutomated();
	void AI_cityAutomated();

	int AI_promotionValue(PromotionTypes ePromotion);

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      04/01/10                                jdog5000      */
/*                                                                                              */
/* Unit AI                                                                                      */
/************************************************************************************************/
/* original bts code
	bool AI_shadow(UnitAITypes eUnitAI, int iMax = -1, int iMaxRatio = -1, bool bWithCargoOnly = true);
*/
	bool AI_shadow(UnitAITypes eUnitAI, int iMax = -1, int iMaxRatio = -1, bool bWithCargoOnly = true, bool bOutsideCityOnly = false, int iMaxPath = MAX_INT, MissionAITypes eMissionAI = NO_MISSIONAI, int iFlags = 0);
	// K-Mod. I've created AI_omniGroup with the intention of using it to phase out AI_group and AI_groupMergeRange.
	bool AI_omniGroup(UnitAITypes eUnitAI, int iMaxGroup = -1, int iMaxOwnUnitAI = -1, bool bStackOfDoom = false, int iFlags = 0, int iMaxPath = -1, bool bMergeGroups = true, bool bSafeOnly = true, bool bIgnoreFaster = false, bool bIgnoreOwnUnitType = false, bool bBiggerOnly = true, int iMinUnitAI = -1, bool bWithCargoOnly = false, bool bIgnoreBusyTransports = false);
	// MOD - RI - City Attack Stack Composition: composition gate for joining/merging into city attack stacks
	bool AI_allowCityAttackStackJoin(const CvSelectionGroup* pTargetGroup, bool bMergeGroups) const;
	// MOD - RI - City Attack Stack Composition: shed non-capable units off the group down to the composition floor
	void AI_trimNonCapableCityAttackers();
	// MOD - RI - City Assault Multi-Plot: spread an over-cap stack across the usable tiles around a city so the
	// whole force attacks at once with no congestion penalty; attack is gated on the COMBINED adjacent strength.
	bool AI_cityAssaultSpread(CvCity* pTargetCity, int iCap);
	bool AI_cityAssaultCoAttack();
	int AI_cityAssaultCombinedCompare(const CvCity* pCity, int iRange = 1) const; // MOD - RI - Collective Assault Appraisal: iRange
	bool AI_group(UnitAITypes eUnitAI, int iMaxGroup = -1, int iMaxOwnUnitAI = -1, int iMinUnitAI = -1, bool bIgnoreFaster = false, bool bIgnoreOwnUnitType = false, bool bStackOfDoom = false, int iMaxPath = MAX_INT, bool bAllowRegrouping = false, bool bWithCargoOnly = false, bool bInCityOnly = false, MissionAITypes eIgnoreMissionAIType = NO_MISSIONAI);
	//bool AI_load(UnitAITypes eUnitAI, MissionAITypes eMissionAI, UnitAITypes eTransportedUnitAI = NO_UNITAI, int iMinCargo = -1, int iMinCargoSpace = -1, int iMaxCargoSpace = -1, int iMaxCargoOurUnitAI = -1, int iFlags = 0, int iMaxPath = MAX_INT, int iMaxTransportPath = MAX_INT);
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
	bool AI_guardCityBestDefender();
	bool AI_guardCityOnlyDefender(); // K-Mod
	bool AI_guardCityMinDefender(bool bSearch = true);
	bool AI_joinWaitingSettler(); // MOD - RI - Settler Escort
	bool AI_settlerWouldFlee(CvPlot* pPlot); // MOD - RI - Settler Barbarian Danger
	bool AI_guardCity(bool bLeave = false, bool bSearch = false, int iMaxPath = MAX_INT, int iFlags = 0);
	bool AI_guardCityAirlift();
	bool AI_guardCoast(bool bPrimaryOnly = false, int iFlags = 0, int iMaxPath = -1); // K-Mod
	bool AI_guardBonus(int iMinValue = 0);
	int AI_getPlotDefendersNeeded(CvPlot* pPlot, int iExtra);
	bool AI_guardFort(bool bSearch = true);
	bool AI_guardCitySite();
	bool AI_guardSpy(int iRandomPercent);
	bool AI_destroySpy();
	bool AI_sabotageSpy();
	bool AI_pickupTargetSpy();
	bool AI_chokeDefend();
	bool AI_heal(int iDamagePercent = 0, int iMaxPath = MAX_INT);
	bool AI_afterAttack();
	bool AI_goldenAge();
	bool AI_spreadReligion(int iMinValue = 0); // MOD - RI - Religion Rework: only targets worth more than iMinValue
	// MOD - START - RI - Religion Rework
	int AI_religionSpreadPlayerPercent(ReligionTypes eReligion, PlayerTypes ePlayer) const;
	int AI_rallyGainPercent(const CvCity* pCity, ReligionTypes eReligion) const;
	bool AI_rallyFaithful(bool bDryRun, int* piBestValue = NULL);
	// MOD - END - RI - Religion Rework
	bool AI_spreadCorporation();
	bool AI_spreadReligionAirlift();
	bool AI_spreadCorporationAirlift();
	// MOD - START - Inquisition
	bool AI_removeReligion();
	bool AI_agitatorMove(); // MOD - RI - Religion Rework
	// MOD - END - Inquisition
	bool AI_discover(bool bThisTurnOnly = false, bool bFirstResearchOnly = false);
	bool AI_lead(std::vector<UnitAITypes>& aeAIUnitTypes);
	bool AI_join(int iMaxCount = MAX_INT);
	bool AI_construct(int iMaxCount = MAX_INT, int iMaxSingleBuildingCount = MAX_INT, int iThreshold = 15);
	bool AI_switchHurry();
	bool AI_hurry();
	//bool AI_greatWork(); // disabled by K-Mod
	bool AI_offensiveAirlift();
	bool AI_paradrop(int iRange);
	bool AI_protect(int iOddsThreshold, int iFlags = 0, int iMaxPathTurns = MAX_INT);
	bool AI_patrol();
	bool AI_defend();
	bool AI_safety();
	bool AI_hide();
	bool AI_goody(int iRange);
	bool AI_explore();
	bool AI_exploreRange(int iRange);
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      03/29/10                                jdog5000      */
/*                                                                                              */
/* War tactics AI                                                                               */
/************************************************************************************************/
	CvCity* AI_pickTargetCity(int iFlags = 0, int iMaxPathTurns = MAX_INT, bool bHuntBarbs = false);
	bool AI_goToTargetCity(int iFlags = 0, int iMaxPathTurns = MAX_INT, CvCity* pTargetCity = NULL);
	//bool AI_goToTargetBarbCity(int iMaxPathTurns = 10); // disabled by K-Mod. (duplicate code ftl)
	bool AI_pillageAroundCity(CvCity* pTargetCity, int iBonusValueThreshold = 0, int iFlags = 0, int iMaxPathTurns = MAX_INT);
	bool AI_bombardCity();
	bool AI_cityAttack(int iRange, int iOddsThreshold, int iFlags = 0, bool bFollow = false);
	bool AI_anyAttack(int iRange, int iOddsThreshold, int iFlags = 0, int iMinStack = 0, bool bAllowCities = true, bool bFollow = false);
	// MOD - START - RI - Fort Assault Restraint
	bool AI_mayAssaultFortWithGroup(const CvPlot* pPlot) const;
	// MOD - END - RI - Fort Assault Restraint
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
// Dale - FE: Fighters START
	bool AI_fighterEngage();
// Dale - FE: Fighters END
	// MOD - START - Ranged Strike AI
	CvPlot* AI_rangeStrikeTargetPlot(int iSearchRange) const;
	bool AI_rangeAttack(int iFlags = 0, bool bAppend = false, bool bManual = false, MissionAITypes eMissionAI = NO_MISSIONAI, CvPlot* pMissionAIPlot = NULL, CvUnit* pMissionAIUnit = NULL);
	bool AI_rangeAttackCity();
	bool AI_rangeAttackOrSkip(int iFlags = 0, bool bAppend = false, bool bManual = false, MissionAITypes eMissionAI = NO_MISSIONAI, CvPlot* pMissionAIPlot = NULL, CvUnit* pMissionAIUnit = NULL);
	bool AI_rangeAttackOrFortify(int iFlags = 0, bool bAppend = false, bool bManual = false, MissionAITypes eMissionAI = NO_MISSIONAI, CvPlot* pMissionAIPlot = NULL, CvUnit* pMissionAIUnit = NULL);
	// MOD - END - Ranged Strike AI
	bool AI_leaveAttack(int iRange, int iThreshold, int iStrengthThreshold);
	bool AI_defensiveCollateral(int iThreshold, int iSearchRange); // K-Mod
	bool AI_defendTeritory(int iThreshold, int iFlags, int iMaxPathTurns, bool bLocal = false); // K-Mod
	bool AI_stackVsStack(int iSearchRange, int iAttackThreshold, int iRiskThreshold, int iFlags); // K-Mod
	bool AI_blockade();
	bool AI_pirateBlockade();
	bool AI_seaBombardRange(int iMaxRange);
	bool AI_pillage(int iBonusValueThreshold = 0, int iFlags = 0);
	bool AI_pillageRange(int iRange, int iBonusValueThreshold = 0, int iFlags = 0);
	//bool AI_found();
	bool AI_found(int iFlags = MOVE_NO_ENEMY_TERRITORY); // K-Mod added iFlags
	//bool AI_foundRange(int iRange, bool bFollow = false); // disabled by K-Mod
	bool AI_foundFollow(); // K-Mod
	//bool AI_assaultSeaTransport(bool bBarbarian = false);
	bool AI_assaultSeaTransport(bool bAttackBarbs = false, bool bLocal = false); // K-mod added bLocal
	bool AI_assaultSeaReinforce(bool bAttackBarbs = false); // BBAI
	bool AI_transportGoTo(CvPlot* pEndTurnPlot, CvPlot* pTargetPlot, int iFlags, MissionAITypes eMissionAI); // K-Mod

	bool AI_settlerSeaTransport();
	bool AI_settlerSeaFerry();
	bool AI_specialSeaTransportMissionary();
	// MOD - START - Inquisition
	bool AI_specialSeaTransportInquisitor();
	// MOD - END - Inquisition
	bool AI_specialSeaTransportSpy();
	bool AI_carrierSeaTransport();
	bool AI_connectPlot(CvPlot* pPlot, int iRange = 0);
	bool AI_improveCity(CvCity* pCity);
	bool AI_improveCityFringe(CvCity* pCity); // MOD - RI - Improvement Adjacency Yields
	bool AI_improveLocalPlot(int iRange, CvCity* pIgnoreCity);
	bool AI_nextCityToImprove(CvCity* pCity);
	bool AI_nextCityToImproveAirlift();
	bool AI_irrigateTerritory();
	void AI_automateUpgradeFarms();
	bool AI_upgradeFarmsAutomated();
	// MOD - START - RI - Mechanise Farms Automation
	void AI_automateMechaniseFarms();
	bool AI_mechaniseFarmsAutomated();
	// MOD - END - RI - Mechanise Farms Automation
	bool AI_fortTerritory(bool bCanal, bool bAirbase);
	//bool AI_improveBonus(int iMinValue = 0, CvPlot** ppBestPlot = NULL, BuildTypes* peBestBuild = NULL, int* piBestValue = NULL);
	bool AI_improveBonus(); // K-Mod
	bool AI_improvePlot(CvPlot* pPlot, BuildTypes eBuild);
	BuildTypes AI_betterPlotBuild(CvPlot* pPlot, BuildTypes eBuild);
	bool AI_connectBonus(bool bTestTrade = true);
	bool AI_connectCity();
	bool AI_routeCity();
	bool AI_routeTerritory(bool bImprovementOnly = false);
	bool AI_travelToUpgradeCity();
	bool AI_retreatToCity(bool bPrimary = false, bool bPrioritiseAirlift = false, int iMaxPath = MAX_INT);
	bool AI_handleStranded(int iFlags = 0); // K-mod
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      01/15/09                                jdog5000      */
/*                                                                                              */
/* Naval AI                                                                                     */
/************************************************************************************************/
	bool AI_pickup(UnitAITypes eUnitAI, bool bCountProduction = false, int iMaxPath = MAX_INT);
	bool AI_pickupStranded(UnitAITypes eUnitAI = NO_UNITAI, int iMaxPath = MAX_INT);
	// MOD - START - RI - Island Foothold AI
	int AI_cargoDefenderCount() const;
	// MOD - END - RI - Island Foothold AI
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
	bool AI_airOffensiveCity();
	bool AI_airDefensiveCity();
	bool AI_airCarrier();
	bool AI_missileLoad(UnitAITypes eTargetUnitAI, int iMaxOwnUnitAI = -1, bool bStealthOnly = false);
	//bool AI_airStrike();
	bool AI_airStrike(int iThreshold = 0); // K-Mod note. this function now handles bombing defences, and defensive strikes.
/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						9/26/08				jdog5000	    */
/* 																			    */
/* 	Air AI																	    */
/********************************************************************************/
	int AI_airOffenseBaseValue( CvPlot* pPlot );
	//bool AI_defensiveAirStrike(); // disabled by K-Mod
	bool AI_defendBaseAirStrike();
/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						END								    */
/********************************************************************************/
	bool AI_airBombPlots();
	//bool AI_airBombDefenses(); // disabled by K-Mod
	bool AI_exploreAir();
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      01/12/09                                jdog5000      */
/*                                                                                              */
/* Player Interface                                                                             */
/************************************************************************************************/
	int AI_exploreAirPlotValue( CvPlot* pPlot );
	bool AI_exploreAir2();
	void AI_exploreAirMove();
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
	bool AI_nuke();
	bool AI_nukeRange(int iRange);
	//bool AI_trade(int iValueThreshold); // deleted by K-Mod
	int AI_tradeMissionValue(CvPlot*& pBestPlot, int iThreshold = 0); // K-Mod
	bool AI_doTradeMission(CvPlot* pTradePlot); // K-Mod
	int AI_greatWorkValue(CvPlot*& pBestPlot, int iThreshold = 0); // K-Mod
	bool AI_doGreatWork(CvPlot* pCulturePlot); // K-Mod
	bool AI_infiltrate();
	bool AI_reconSpy(int iRange);
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      10/20/09                                jdog5000      */
/*                                                                                              */
/* Espionage AI                                                                                 */
/************************************************************************************************/
	bool AI_revoltCitySpy();
	// MOD - START - RI - Epidemic Siege Espionage
	bool AI_epidemicCitySpy();
	// MOD - END - RI - Epidemic Siege Espionage
	bool AI_bonusOffenseSpy(int iMaxPath);
	bool AI_cityOffenseSpy(int iRange, CvCity* pSkipCity = NULL);
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
	bool AI_espionageSpy();
	EspionageMissionTypes AI_bestPlotEspionage(PlayerTypes& eTargetPlayer, CvPlot*& pPlot, int& iData) const; // K-Mod
	bool AI_moveToStagingCity();
	bool AI_seaRetreatFromCityDanger();
	bool AI_airRetreatFromCityDanger();
	bool AI_airAttackDamagedSkip();

	bool AI_followBombard();

	bool AI_potentialEnemy(TeamTypes eTeam, const CvPlot* pPlot = NULL);

	bool AI_defendPlot(CvPlot* pPlot);
	int AI_pillageValue(CvPlot* pPlot, int iBonusValueThreshold = 0);
	// MOD - START - RI - Prudent Fort Pillage
	bool AI_isFortWorthHolding(const CvPlot* pPlot) const;
	void AI_scrubAdjacentForts(int iFlags);
	bool AI_groupHasSpareMove() const;
	// MOD - END - RI - Prudent Fort Pillage
	// MOD - START - RI - Spare Unique Improvements
	bool AI_isImprovementWorthSparing(const CvPlot* pPlot, ImprovementTypes eImprovement) const;
	bool AI_hasCityCaptureProspect(CvCity* pCity) const;
	// MOD - END - RI - Spare Unique Improvements
	//int AI_nukeValue(CvCity* pCity);
	int AI_nukeValue(CvPlot* pCenterPlot, int iSearchRange, CvPlot*& pBestTarget, int iCivilianTargetWeight = 50) const; // K-Mod
	bool AI_canPillage(CvPlot& kPlot) const;

	int AI_searchRange(int iRange);
	bool AI_plotValid(CvPlot* pPlot);

	//int AI_finalOddsThreshold(CvPlot* pPlot, int iOddsThreshold);
	int AI_getWeightedOdds(CvPlot* pPlot, bool bPotentialEnemy = false); // K-Mod
	unsigned AI_unitBirthmarkHash(int iExtra = 0) const; // K-Mod
	unsigned AI_unitPlotHash(const CvPlot* pPlot, int iExtra = 0) const; // K-Mod

	int AI_stackOfDoomExtra() const;

	// MOD - START - Congestion (Realism): congestion-aware stack merging
	bool AI_isStackRoleOffensive() const;
	int  AI_congestionUnitCap(const CvPlot* pPlot, bool bOffensive) const;
	bool AI_allowCongestionMerge(const CvPlot* pTargetPlot, const CvSelectionGroup* pTargetGroup = NULL) const; // MOD - RI - Same-Plot Congestion Merge: pTargetGroup
	// MOD - END - Congestion

	// MOD - START - RI - Barbarian Stack Dispersal
	bool AI_isBarbarianOnlyArea() const;
	bool AI_barbDisperseStack();
	// MOD - END - RI - Barbarian Stack Dispersal

	// MOD - Realism: group-centric medic drafting (closest available general per offensive stack)
	bool AI_medicDraftAndShadow(int iMaxPath);

	//bool AI_stackAttackCity(int iRange, int iPowerThreshold, bool bFollow = true);
	bool AI_stackAttackCity(int iPowerThreshold = -1); // K-Mod. used for adjacent cities only. Negative threshold means 'automatic'.
	bool AI_moveIntoCity(int iRange);

	bool AI_groupMergeRange(UnitAITypes eUnitAI, int iRange, bool bBiggerOnly = true, bool bAllowRegrouping = false, bool bIgnoreFaster = false);
	
	//bool AI_artistCultureVictoryMove(); // disabled by K-Mod

	bool AI_poach();
	bool AI_choke(int iRange = 1, bool bDefensive = false, int iFlags = 0);

	bool AI_solveBlockageProblem(CvPlot* pDestPlot, bool bDeclareWar);
	
	int AI_calculatePlotWorkersNeeded(CvPlot* pPlot, BuildTypes eBuild);

	//int AI_getEspionageTargetValue(CvPlot* pPlot, int iMaxPath);
	int AI_getEspionageTargetValue(CvPlot* pPlot); // K-Mod

	bool AI_canGroupWithAIType(UnitAITypes eUnitAI) const;
	bool AI_allowGroup(const CvUnit* pUnit, UnitAITypes eUnitAI) const;

	// added so under cheat mode we can call protected functions for testing
	friend class CvGameTextMgr;

	// MOD - START - Advanced Automations (Afforess)
	//bool AI_caravan(bool bAnyCity = false);
	bool AI_AutomatedPillage(int iBonusValueThreshold);
	void AI_searchAndDestroyMove();
	bool AI_huntRange(int iRange, int iOddsThreshold, bool bStayInBorders = false,  int iMinValue = 0);
	void AI_cityDefense();
	void AI_borderPatrol();
	bool AI_returnToBorders();
	bool AI_patrolBorders();
	void AI_automatedPillageMove();
	void AI_autoAirStrike();
	bool AI_airBombCities();
	bool AI_moveToTarget(CvUnit* pTarget, bool bForce);
	void AI_shadowMove();
	bool AI_protectTarget(CvUnit* pTarget);
	// MOD - END - Advanced Automations (Afforess)

// Lead From Behind by UncutDragon. (edited for K-Mod)
public:
	void LFBgetBetterAttacker(CvUnit** ppAttacker, const CvPlot* pPlot, bool bPotentialEnemy, int& iAIAttackOdds, int& iAttackerValue);
};

#endif
