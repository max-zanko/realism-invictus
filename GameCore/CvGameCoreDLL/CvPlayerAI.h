#pragma once

// playerAI.h

#ifndef CIV4_PLAYER_AI_H
#define CIV4_PLAYER_AI_H

#include "CvPlayer.h"
#include "AI_defines.h"

class CvEventTriggerInfo;

class CvPlayerAI : public CvPlayer
{

public:

	CvPlayerAI();
	virtual ~CvPlayerAI();

  // inlined for performance reasons
#ifdef _USRDLL
	static CvPlayerAI& getPlayer(PlayerTypes ePlayer)
	{
		FAssertMsg(ePlayer != NO_PLAYER, "Player is not assigned a valid value");
		FAssertMsg(ePlayer < MAX_PLAYERS, "Player is not assigned a valid value");
		return m_aPlayers[ePlayer];
	}
#endif
	DllExport static CvPlayerAI& getPlayerNonInl(PlayerTypes ePlayer);

	static void initStatics();
	static void freeStatics();
	DllExport static bool areStaticsInitialized();

	void AI_init();
	void AI_uninit();
	void AI_reset(bool bConstructor);

	int AI_getFlavorValue(FlavorTypes eFlavor) const;

	void updateCacheData(); // K-Mod

	void AI_doTurnPre();
	void AI_doTurnPost();

	// MOD - RI: cached, one-way per-civ flag -- true once ordinary units can be medics (the
	// Medicine line, or any trainable land unit with a free heal promotion). Recomputed once per turn
	// only while still false; never re-checked once true. Not serialized (cheap to recompute on load).
	bool AI_areUnitMedicsAvailable() const { return m_bUnitMedicsAvailable; }
	void AI_updateUnitMedicsAvailable();
	// MOD - RI: deduced defence of an enemy city we can't see, so target/readiness logic doesn't read it as undefended
	int AI_estimateCityDefence(const CvCity* pCity) const;
	// MOD - START - RI - Scaled War Muster
	int AI_estimateCityDefenders10(const CvCity* pCity) const;
	int AI_warMusterTarget(const CvArea* pArea, TeamTypes eTarget, int* piDefenders10 = NULL, int* piCities = NULL, int* piUnrevealed = NULL) const;
	int AI_warMusterAttackers(CvArea* pArea, bool bTraining) const;
	// MOD - START - RI - War Launch Ownership
	int AI_expectedCityDefenders10(const CvCity* pCity) const;
	bool AI_isWarMusterMet(CvArea* pArea, TeamTypes eTarget) const;
	// MOD - END - RI - War Launch Ownership
	// MOD - END - RI - Scaled War Muster
	int AI_getBestCityDefenderCombat() const { return m_iBestCityDefenderCombat; }
	void AI_updateBestCityDefenderCombat();
	// MOD - RI: whether a unit type is a "real" city attacker in this area -- value-based (at least
	// AI_CITY_ATTACK_CAPABLE_PERCENT of the best trainable UNITAI_ATTACK_CITY value), so a retagged
	// escort doesn't count and siege does. Memoized per turn.
	bool AI_isCapableCityAttacker(UnitTypes eUnit, CvArea* pArea) const;
	void AI_doTurnUnitsPre();
	// MOD - START - RI - Barbarian Stack Dispersal
	void AI_updateBarbAreaMinLoads();
	int AI_getBarbAreaMinLoad(int iArea) const;
	// MOD - END - RI - Barbarian Stack Dispersal
	void AI_doTurnUnitsPost();

	void AI_doPeace();

	void AI_updateFoundValues(bool bStartingLoc = false);
	void AI_updateAreaTargets();

	int AI_movementPriority(CvSelectionGroup* pGroup) const;
	void AI_unitUpdate();
	void AI_busyWatchdog(); // MOD - RI - AI busy watchdog

	void AI_makeAssignWorkDirty();
	void AI_assignWorkingPlots();
	void AI_updateAssignWork();

	void AI_makeProductionDirty();

	void AI_doCentralizedProduction(); // K-Mod. (not used)

	void AI_conquerCity(CvCity* pCity);

	bool AI_acceptUnit(CvUnit* pUnit) const;
	bool AI_captureUnit(UnitTypes eUnit, CvPlot* pPlot) const;

	DomainTypes AI_unitAIDomainType(UnitAITypes eUnitAI) const;

	//int AI_yieldWeight(YieldTypes eYield) const;
	int AI_yieldWeight(YieldTypes eYield, const CvCity* pCity = 0) const; // K-Mod added city argument
	int AI_commerceWeight(CommerceTypes eCommerce, const CvCity* pCity = NULL) const;
	void AI_updateCommerceWeights(); // K-Mod

	//int AI_foundValue(int iX, int iY, int iMinRivalRange = -1, bool bStartingLoc = false) const;
	short AI_foundValue(int iX, int iY, int iMinRivalRange = -1, bool bStartingLoc = false) const;
	// K-Mod. (note, I also changed AI_foundValue to return short instead of int)
	struct CvFoundSettings
	{
		CvFoundSettings(const CvPlayerAI& kPlayer, bool bStartingLoc);
		int iMinRivalRange;
		bool bStartingLoc;
		// MOD - START - RI - Civ Start Bias
		bool bAsOwnStart; // evaluate the plot as if it were already our start
		// MOD - END - RI - Civ Start Bias
		int iClaimThreshold; // culture required to pop the 2nd borders. (from original bts)

		// some trait information that will influence where we settle
		int iGreed; // a number from the original bts code.
		bool bEasyCulture; // easy for us to pop the culture to the 2nd border
		bool bAmbitious; // expectation of taking foreign land, either by culture or by force
		bool bFinancial; // more value for rivers
		bool bDefensive; // more value for settlings on hills
		bool bSeafaring; // special affection for coast cities due to unique building or unit.
		bool bSeafaringImpr; // special affection for coast cities due to unique improvement.
		bool bExpansive; // willing to place cities further apart. (not based on the expansive trait)
		bool bAllSeeing; // doesn't need vision of a plot to know what's there.
		// MOD - START - RI - Settling Distance Penalty
		int iKnownTechs; // techs our team knows (drives the fade-out of the penalty)
		int iGovDistanceRadius; // no penalty within this distance of a government center
		int iGovDistancePenaltyPerTileTimes100; // per tile beyond the radius, after the fade and civic modifiers; 0 = off
		int iGovDistanceMaxPenalty; // percent
		std::vector<CvPlot*> apGovCenters;
		// MOD - END - RI - Settling Distance Penalty
	};
	short AI_foundValue_bulk(int iX, int iY, const CvFoundSettings& kSet) const;
	// MOD - START - RI - Civ Start Bias
	short AI_foundValueAsStart(int iX, int iY) const;
	// MOD - END - RI - Civ Start Bias
	// K-Mod end

	bool AI_isAreaAlone(CvArea* pArea) const;
	bool AI_isCapitalAreaAlone() const;
	bool AI_isPrimaryArea(CvArea* pArea) const;

	int AI_militaryWeight(CvArea* pArea) const;

	int AI_targetCityValue(CvCity* pCity, bool bRandomize, bool bIgnoreAttackers = false) const;
	CvCity* AI_findTargetCity(CvArea* pArea) const;

	bool AI_isCommercePlot(CvPlot* pPlot) const;
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      08/20/09                                jdog5000      */
/*                                                                                              */
/*                                                                                              */
/************************************************************************************************/
	bool isSafeRangeCacheValid() const; // K-Mod
	//bool AI_getAnyPlotDanger(CvPlot* pPlot, int iRange = -1, bool bTestMoves = true) const;
	bool AI_getAnyPlotDanger(CvPlot* pPlot, int iRange = -1, bool bTestMoves = true, bool bCheckBorder = true) const; // K-Mod added bCheckBorder
	int AI_getPlotDanger(CvPlot* pPlot, int iRange = -1, bool bTestMoves = true) const;
	//int AI_getUnitDanger(CvUnit* pUnit, int iRange = -1, bool bTestMoves = true, bool bAnyDanger = true) const;
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
	int AI_getWaterDanger(CvPlot* pPlot, int iRange, bool bTestMoves = true) const;

	bool AI_avoidScience() const;
	bool AI_isFinancialTrouble() const;
	//int AI_goldTarget() const;
	int AI_goldTarget(bool bUpgradeBudgetOnly = false, bool bStockVanilla = false) const; // K-Mod; MOD - RI - AI Gold Reserve (bStockVanilla)

	TechTypes AI_bestTech(int iMaxPathLength = 1, bool bFreeTech = false, bool bAsync = false, TechTypes eIgnoreTech = NO_TECH, AdvisorTypes eIgnoreAdvisor = NO_ADVISOR) const;
	bool AI_isUnwantedReligionTech(TechTypes eTech) const; // MOD - RI - Religion Rework
	int AI_religionTechReleasePercent(TechTypes eTech) const; // MOD - RI - Religion Hold-Back Release
	ReligionTypes AI_getFoundingFavourite() const; // MOD - RI - Religion Rework: our favourite, whose holy city we hold, while its founding Zeal lasts
	bool AI_isAwaitingFavouriteReligion() const; // MOD - RI - Religion Rework: we hold a holy city, but still hope to found our favourite
	bool AI_isFavouriteReligionWithinReach() const; // MOD - RI - Religion Rework: ...and its founding tech is one we can research now
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      03/18/10                                jdog5000      */
/*                                                                                              */
/* Tech AI                                                                                      */
/************************************************************************************************/
	int AI_techValue(TechTypes eTech, int iPathLength, bool bFreeTech, bool bAsync, const std::vector<int>& viBonusClassRevealed, const std::vector<int>& viBonusClassUnrevealed, const std::vector<int>& viBonusClassHave) const;
	int AI_techProjectValue(TechTypes eTech, int iPathLength, bool &bEnablesProjectWonder) const; // K-Mod
	int AI_obsoleteBuildingPenalty(TechTypes eTech, bool bConstCache) const; // K-Mod
	int AI_techBuildingValue(TechTypes eTech, bool bConstCache, bool& bEnablesWonder) const; // Rewritten for K-Mod
	int AI_techUnitValue( TechTypes eTech, int iPathLength, bool &bEnablesUnitWonder ) const;
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
	int AI_cultureVictoryTechValue(TechTypes eTech) const;

	void AI_chooseFreeTech();
	void AI_chooseResearch();

	// AllTheLand AI
	int AI_getOpenBorderTechNumber() const;
	bool AI_teamBoostsTech(int teamID, int techID) const;
	bool AI_teamCouldBoostTech(int teamID, int techID) const;
	// AllTheLand AI END

	DllExport DiploCommentTypes AI_getGreeting(PlayerTypes ePlayer) const;
	bool AI_isWillingToTalk(PlayerTypes ePlayer) const; // Exposed to Python
	bool AI_demandRebukedSneak(PlayerTypes ePlayer) const;
	bool AI_demandRebukedWar(PlayerTypes ePlayer) const;
	// MOD - START - RI - Demand Rebuked War
	void AI_rollDemandRebukedWar(PlayerTypes ePlayer);
	// MOD - END - RI - Demand Rebuked War
	bool AI_hasTradedWithTeam(TeamTypes eTeam) const;

	void AI_updateAttitudeCache(); // K-Mod (for all players)
	void AI_updateAttitudeCache(PlayerTypes ePlayer); // K-Mod
	void AI_changeCachedAttitude(PlayerTypes ePlayer, int iChange); // K-Mod
	AttitudeTypes AI_getAttitude(PlayerTypes ePlayer, bool bForced = true) const;
	int AI_getAttitudeVal(PlayerTypes ePlayer, bool bForced = true) const;
	static AttitudeTypes AI_getAttitudeFromValue(int iAttitudeVal);

	// MOD - START - Border Statistics Cache
	//int AI_calculateStolenCityRadiusPlots(PlayerTypes ePlayer) const;
	// MOD - END - Border Statistics Cache
	void AI_updateCloseBorderAttitudeCache(); // K-Mod
	void AI_updateCloseBorderAttitudeCache(PlayerTypes ePlayer); // K-Mod
	int AI_getCloseBordersAttitude(PlayerTypes ePlayer) const;
	int warSuccessAttitudeDivisor() const; // advc.130y, advc.sha
	int AI_getWarAttitude(PlayerTypes ePlayer,
			int iPartialSum = MIN_INT) const; // advc.sha
	int AI_getPeaceAttitude(PlayerTypes ePlayer) const;
	int AI_getSameReligionAttitude(PlayerTypes ePlayer) const;
	int AI_getDifferentReligionAttitude(PlayerTypes ePlayer) const;
	int AI_getReligiousZealAttitude(PlayerTypes ePlayer) const; // MOD - RI - Religion Rework
	int AI_getBonusTradeAttitude(PlayerTypes ePlayer) const;
	int AI_getOpenBordersAttitude(PlayerTypes ePlayer) const;
	int AI_getDefensivePactAttitude(PlayerTypes ePlayer) const;
	int AI_getRivalDefensivePactAttitude(PlayerTypes ePlayer) const;
	// MOD - START - RI - Alliance-bloc attitude penalty
	int AI_getAllianceBlocAttitude(PlayerTypes ePlayer) const;
	// MOD - END - RI - Alliance-bloc attitude penalty
	int AI_getRivalVassalAttitude(PlayerTypes ePlayer) const;
	int AI_getShareWarAttitude(PlayerTypes ePlayer) const;
	int AI_getFavoriteCivicAttitude(PlayerTypes ePlayer) const;
	bool isIdeologicalEnemy(PlayerTypes ePlayer) const;	
	int AI_getCommunistAttitude(PlayerTypes ePlayer) const;	
	// MOD - END - Favorite Religion
	int AI_getFavoriteReligionAttitude(PlayerTypes ePlayer) const;
	// MOD - END - Favorite Religion
	int AI_getTradeAttitude(PlayerTypes ePlayer) const;
	int AI_getRivalTradeAttitude(PlayerTypes ePlayer) const;
	int AI_getMemoryAttitude(PlayerTypes ePlayer, MemoryTypes eMemory) const;
	int AI_getColonyAttitude(PlayerTypes ePlayer) const;
	// BEGIN: Show Hidden Attitude Mod 01/22/2010
	int AI_getFirstImpressionAttitude(PlayerTypes ePlayer) const;
	int AI_getTeamSizeAttitude(PlayerTypes ePlayer) const;
	// advc.sha: One function for both BetterRank and WorseRank
	int AI_getRankDifferenceAttitude(PlayerTypes ePlayer) const;
	// MOD - START - RI - Bottom-Half Attitude
	int AI_getBottomHalfAttitude(PlayerTypes ePlayer) const;
	// MOD - END - RI - Bottom-Half Attitude
	// MOD - START - RI - Tooltip Reasons
	int AI_getMemoryAttitudeFadeTurns(PlayerTypes ePlayer, MemoryTypes eMemory) const;
	int AI_getBonusTradeAttitudeFadeTurns(PlayerTypes ePlayer) const;
	int AI_getDefensivePactAttitudeFadeTurns(PlayerTypes ePlayer) const;
	int AI_getTradeAttitudeFadeTurns(PlayerTypes ePlayer) const;
	int AI_getRivalTradeAttitudeFadeTurns(PlayerTypes ePlayer) const;
	// MOD - END - RI - Tooltip Reasons
	//int AI_getLowRankAttitude(PlayerTypes ePlayer) const; // advc.sha
	int AI_getLostWarAttitude(PlayerTypes ePlayer) const;
	//int AI_getKnownPlayerRank(PlayerTypes ePlayer) const; // advc.sha
	// END: Show Hidden Attitude Mod

	PlayerVoteTypes AI_diploVote(const VoteSelectionSubData& kVoteData, VoteSourceTypes eVoteSource, bool bPropose);

	int AI_dealVal(PlayerTypes ePlayer, const CLinkList<TradeData>* pList, bool bIgnoreAnnual = false, int iExtra = 1) const;
	bool AI_goldDeal(const CLinkList<TradeData>* pList) const;
	bool AI_considerOffer(PlayerTypes ePlayer, const CLinkList<TradeData>* pTheirList, const CLinkList<TradeData>* pOurList, int iChange = 1) const;
	bool AI_counterPropose(PlayerTypes ePlayer, const CLinkList<TradeData>* pTheirList, const CLinkList<TradeData>* pOurList, CLinkList<TradeData>* pTheirInventory, CLinkList<TradeData>* pOurInventory, CLinkList<TradeData>* pTheirCounter, CLinkList<TradeData>* pOurCounter) const;
	int AI_tradeAcceptabilityThreshold(PlayerTypes eTrader) const; // K-Mod

	int AI_maxGoldTrade(PlayerTypes ePlayer) const;
	int AI_maxGoldPerTurnTrade(PlayerTypes ePlayer) const;
	// MOD - START - RI - Healthy GPT Cap
	int AI_healthyGoldRate() const;
	// MOD - END - RI - Healthy GPT Cap
	int AI_goldPerTurnTradeVal(int iGoldPerTurn) const;

	//int AI_bonusVal(BonusTypes eBonus, int iChange = 1) const;
	// MOD - RI - Present Use Bonus Trade: bPresentUseOnly gives the trade value - only what we can use now, with the military
	// share at war weight regardless of our current war plans (so a declaration does not re-price existing deals)
	int AI_bonusVal(BonusTypes eBonus, int iChange, bool bAssumeEnabled = false, bool bPresentUseOnly = false) const; // K-Mod added bAssumeEnabled
	int AI_baseBonusVal(BonusTypes eBonus) const;
	int AI_bonusConsumerVal(BonusTypes eBonus, int iChange) const; // MOD - RI - Consumer Resource Trade
	// MOD - START - RI - Military Bonus Value
	int AI_baseBonusMilitaryVal(BonusTypes eBonus) const;
	int AI_baseBonusPresentVal(BonusTypes eBonus) const; // MOD - RI - Present Use Bonus Trade
	int AI_bonusMilitaryUrgencyPercent() const;
	int AI_bestUnitAIValueWithoutBonus(UnitAITypes eUnitAI, BonusTypes eBonus) const;
	// MOD - END - RI - Military Bonus Value
	int AI_bonusTradeVal(BonusTypes eBonus, PlayerTypes ePlayer, int iChange) const;
	DenialTypes AI_bonusTrade(BonusTypes eBonus, PlayerTypes ePlayer) const;
	int AI_corporationBonusVal(BonusTypes eBonus) const;
	// MOD - START - RI - AdvCiv Resource Trade (advc.036)
	int AI_goldForBonus(BonusTypes eBonus, PlayerTypes eBonusOwner) const;
	bool AI_isBonusExportRegretted(BonusTypes eBonus, PlayerTypes ePlayer) const;
	bool AI_checkResourceLimits(const CLinkList<TradeData>* pOurList, const CLinkList<TradeData>* pTheirList, PlayerTypes ePlayer) const;
	bool AI_proposeBonusForPayment(PlayerTypes ePlayer, BonusTypes eBonus, bool bWeGive);
	void AI_foldDeals();
	// MOD - END - RI - AdvCiv Resource Trade (advc.036)

	// MOD - START - Improvement Classes
	int AI_improvementVal(ImprovementTypes eImprovement, const CvCity* pCity = NULL, TechTypes eTech = NO_TECH, CivicTypes eCivic = NO_CIVIC) const;
	int AI_improvementWeight(ImprovementTypes eImprovement, const CvCity* pCity = NULL, TechTypes eTech = NO_TECH, CivicTypes eCivic = NO_CIVIC) const;
	// MOD - EMD - Improvement Classes

	int AI_cityTradeVal(CvCity* pCity) const;
	DenialTypes AI_cityTrade(CvCity* pCity, PlayerTypes ePlayer) const;

	int AI_stopTradingTradeVal(TeamTypes eTradeTeam, PlayerTypes ePlayer) const;
	DenialTypes AI_stopTradingTrade(TeamTypes eTradeTeam, PlayerTypes ePlayer) const;

	// MOD - START - RI - Hired War Offers
	bool AI_isHireOffer(PlayerTypes eSeller, TradeableItems eItem, TeamTypes eTarget) const;
	void AI_setHireOffer(PlayerTypes eSeller, TradeableItems eItem, TeamTypes eTarget);
	void AI_clearHireOffers();
	bool AI_buildHirePayment(PlayerTypes eSeller, TradeableItems eItem, TeamTypes eTarget, CLinkList<TradeData>& ourList, CLinkList<TradeData>& theirList) const;
	// MOD - END - RI - Hired War Offers
	// MOD - START - RI - Gift Truce
	bool AI_addGiftTruce(PlayerTypes eRecipient, CLinkList<TradeData>& ourList, CLinkList<TradeData>& theirList) const;
	// MOD - END - RI - Gift Truce

	int AI_civicTradeVal(CivicTypes eCivic, PlayerTypes ePlayer) const;
	DenialTypes AI_civicTrade(CivicTypes eCivic, PlayerTypes ePlayer) const;

	int AI_religionTradeVal(ReligionTypes eReligion, PlayerTypes ePlayer) const;
	DenialTypes AI_religionTrade(ReligionTypes eReligion, PlayerTypes ePlayer) const;

	int AI_unitImpassableCount(UnitTypes eUnit) const;
	int AI_unitValue(UnitTypes eUnit, UnitAITypes eUnitAI, CvArea* pArea) const;
	int AI_totalUnitAIs(UnitAITypes eUnitAI) const;
	int AI_totalAreaUnitAIs(CvArea* pArea, UnitAITypes eUnitAI) const;
	// MOD - START - Multiple City Water Areas
	//int AI_totalWaterAreaUnitAIs(CvArea* pArea, UnitAITypes eUnitAI) const;
	int AI_totalWaterAreaUnitAIs(CvArea* pArea, UnitAITypes eUnitAI, CvCity* pIgnoreCity = NULL) const;
	// MOD - END - Multiple City Water Areas
	int AI_countCargoSpace(UnitAITypes eUnitAI) const;

	int AI_neededExplorers(CvArea* pArea) const;
	int AI_neededWorkers(CvArea* pArea) const;
	// MOD - START - Sea Improvements
	int AI_neededSeaWorkers(CvArea* pArea, CvPlot* pFromPlot = NULL, CvCity* pIgnoreCity = NULL) const;
	// MOD - END - Sea Improvements
	int AI_neededMissionaries(CvArea* pArea, ReligionTypes eReligion) const;
	// MOD - START - Inquisition
	int AI_neededInquisitors(CvArea* pArea, ReligionTypes eReligion) const;
	// MOD - START - RI - Religion Rework
	int AI_inquisitionValue(const CvCity* pCity, ReligionTypes eTarget, int iChance) const;
	int AI_canonActionValue(bool bTheology) const;
	UnitTypes AI_inquisitorUnit(bool bIgnoreCivic) const;
	int AI_inquisitionTargets(CvArea* pArea, int* piTotalValue = NULL) const;
	int AI_inquisitionCityValue(const CvUnit* pUnit, const CvCity* pCity, ReligionTypes* peTarget = NULL) const;
	UnitTypes AI_agitatorUnit() const;
	int AI_neededAgitators(CvArea* pArea) const;
	int AI_agitationProductionValue(const CvCity* pCity, BuildingTypes eBuilding, int* piRatio = NULL, int* piFactor = NULL, bool* pbUrgent = NULL) const;
	int AI_agitationDefenceValue(const CvCity* pCity, BuildingTypes eBuilding, int* piSavedTimes100 = NULL) const;
	// MOD - END - RI - Religion Rework
	// MOD - END - Inquisition
	int AI_neededExecutives(CvArea* pArea, CorporationTypes eCorporation) const;
	int AI_unitCostPerMil() const; // K-Mod
	int AI_maxUnitCostPerMil(CvArea* pArea = 0, int iBuildProb = -1) const; // K-Mod
	int AI_nukeWeight() const; // K-Mod
	bool AI_isLandWar(CvArea* pArea) const; // K-Mod

	int AI_missionaryValue(CvArea* pArea, ReligionTypes eReligion, PlayerTypes* peBestPlayer = NULL) const;
	int AI_missionaryTargetChance(const CvArea* pArea, ReligionTypes eReligion, PlayerTypes eTarget) const; // MOD - RI - Religion Rework
	int AI_religionStatChangeValue(const int* aiZeal, const int* aiDevotion) const; // MOD - RI - Religion Rework
	int AI_emptyCityModifierValue(int iResistance, int iPressure) const; // MOD - RI - Religion Rework
	int AI_executiveValue(CvArea* pArea, CorporationTypes eCorporation, PlayerTypes* peBestPlayer = NULL, bool bSpreadOnly = false) const;

	int AI_corporationValue(CorporationTypes eCorporation, const CvCity* pCity = NULL) const;

	int AI_adjacentPotentialAttackers(CvPlot* pPlot, bool bTestCanMove = false) const;
	int AI_totalMissionAIs(MissionAITypes eMissionAI, CvSelectionGroup* pSkipSelectionGroup = NULL) const;
	int AI_areaMissionAIs(CvArea* pArea, MissionAITypes eMissionAI, CvSelectionGroup* pSkipSelectionGroup = NULL) const;
	int AI_plotTargetMissionAIs(CvPlot* pPlot, MissionAITypes eMissionAI, CvSelectionGroup* pSkipSelectionGroup = NULL, int iRange = 0) const;
	int AI_plotTargetMissionAIs(CvPlot* pPlot, MissionAITypes eMissionAI, int& iClosestTargetRange, CvSelectionGroup* pSkipSelectionGroup = NULL, int iRange = 0) const;
	int AI_plotTargetMissionAIs(CvPlot* pPlot, MissionAITypes* aeMissionAI, int iMissionAICount, int& iClosestTargetRange, CvSelectionGroup* pSkipSelectionGroup = NULL, int iRange = 0) const;
	int AI_unitTargetMissionAIs(CvUnit* pUnit, MissionAITypes eMissionAI, CvSelectionGroup* pSkipSelectionGroup = NULL) const;
	int AI_unitTargetMissionAIs(CvUnit* pUnit, MissionAITypes* aeMissionAI, int iMissionAICount, CvSelectionGroup* pSkipSelectionGroup = NULL) const;
	int AI_enemyTargetMissionAIs(MissionAITypes eMissionAI, CvSelectionGroup* pSkipSelectionGroup = NULL) const;
	int AI_enemyTargetMissionAIs(MissionAITypes* aeMissionAI, int iMissionAICount, CvSelectionGroup* pSkipSelectionGroup = NULL) const;
	int AI_wakePlotTargetMissionAIs(CvPlot* pPlot, MissionAITypes eMissionAI, CvSelectionGroup* pSkipSelectionGroup = NULL) const;
// K-Mod
	int AI_localDefenceStrength(const CvPlot* pDefencePlot, TeamTypes eDefenceTeam, DomainTypes eDomainType = DOMAIN_LAND, int iRange = 0, bool bAtTarget = true, bool bCheckMoves = false, bool bNoCache = false) const;
	int AI_localAttackStrength(const CvPlot* pTargetPlot, TeamTypes eAttackTeam, DomainTypes eDomainType = DOMAIN_LAND, int iRange = 2, bool bUseTarget = true, bool bCheckMoves = false, bool bCheckCanAttack = false, int iBarbCityUnitPercent = 100) const; // RI - Settler Barbarian Danger: added iBarbCityUnitPercent
	int AI_cityTargetStrengthByPath(CvCity* pCity, CvSelectionGroup* pSkipSelectionGroup, int iMaxPathTurns) const;
// K-Mod end
// BBAI
	int AI_enemyTargetMissions(TeamTypes eTargetTeam, CvSelectionGroup* pSkipSelectionGroup = NULL) const;
	int AI_unitTargetMissionAIs(CvUnit* pUnit, MissionAITypes* aeMissionAI, int iMissionAICount, CvSelectionGroup* pSkipSelectionGroup, int iMaxPathTurns) const;
// BBAI end

	CivicTypes AI_bestCivic(CivicOptionTypes eCivicOption, int* iBestValue = 0) const;
	// MOD - START - Advanced Building Prerequisites (Civic)
	int AI_civicBuildingValue(CivicTypes eCivic, int iChange, bool bConstCache) const;
	// MOD - END - Advanced Building Prerequisites (Civic)
	// MOD - START - RI - Civic Evaluation Fixes
	int AI_stateReligionBuildingValue(ReligionTypes eReligion, bool bConstCache) const;
	// MOD - END - RI - Civic Evaluation Fixes
	// MOD - START - RI - Async Civic Value
	// bAsync: UI/advisory call (e.g. tech-popup recommendations) - value without updating any cache
	int AI_civicValue(CivicTypes eCivic, bool bAsync = false) const;
	// MOD - END - RI - Async Civic Value

	ReligionTypes AI_bestReligion() const;
	int AI_religionValue(ReligionTypes eReligion) const;

	//EspionageMissionTypes AI_bestPlotEspionage(CvPlot* pSpyPlot, PlayerTypes& eTargetPlayer, CvPlot*& pPlot, int& iData) const;
	// K-Mod has moved AI_bestPlotEspionage to CvUnitAI::
	int AI_espionageVal(PlayerTypes eTargetPlayer, EspionageMissionTypes eMission, CvPlot* pPlot, int iData) const;
	bool AI_isMaliciousEspionageTarget(PlayerTypes eTarget) const; // K-Mod

	int AI_getPeaceWeight() const;
	void AI_setPeaceWeight(int iNewValue);

	int AI_getEspionageWeight() const;
	void AI_setEspionageWeight(int iNewValue);

	int AI_getAttackOddsChange() const;
	void AI_setAttackOddsChange(int iNewValue);

	int AI_getCivicTimer() const;
	void AI_setCivicTimer(int iNewValue);
	void AI_changeCivicTimer(int iChange);

	int AI_getReligionTimer() const;
	void AI_setReligionTimer(int iNewValue);
	void AI_changeReligionTimer(int iChange);

	int AI_getExtraGoldTarget() const;
	void AI_setExtraGoldTarget(int iNewValue);

	int AI_getNumTrainAIUnits(UnitAITypes eIndex) const;
	void AI_changeNumTrainAIUnits(UnitAITypes eIndex, int iChange);

	int AI_getNumAIUnits(UnitAITypes eIndex) const;
	void AI_changeNumAIUnits(UnitAITypes eIndex, int iChange);

	int AI_getSameReligionCounter(PlayerTypes eIndex) const;
	void AI_changeSameReligionCounter(PlayerTypes eIndex, int iChange);

	int AI_getDifferentReligionCounter(PlayerTypes eIndex) const;
	void AI_changeDifferentReligionCounter(PlayerTypes eIndex, int iChange);
	
	int AI_getDifferentIdeologyCounter(PlayerTypes eIndex) const;
	void AI_changeDifferentIdeologyCounter(PlayerTypes eIndex, int iChange);	

	int AI_getFavoriteCivicCounter(PlayerTypes eIndex) const;
	void AI_changeFavoriteCivicCounter(PlayerTypes eIndex, int iChange);

	// MOD - START - Favorite Religion
	int AI_getFavoriteReligionCounter(PlayerTypes eIndex) const;
	void AI_changeFavoriteReligionCounter(PlayerTypes eIndex, int iChange);
	// MOD - END - Favorite Religion

	int AI_getBonusTradeCounter(PlayerTypes eIndex) const;
	void AI_changeBonusTradeCounter(PlayerTypes eIndex, int iChange);

	int AI_getPeacetimeTradeValue(PlayerTypes eIndex) const;
	void AI_changePeacetimeTradeValue(PlayerTypes eIndex, int iChange);

	int AI_getPeacetimeGrantValue(PlayerTypes eIndex) const;
	void AI_changePeacetimeGrantValue(PlayerTypes eIndex, int iChange);

	int AI_getGoldTradedTo(PlayerTypes eIndex) const;
	void AI_changeGoldTradedTo(PlayerTypes eIndex, int iChange);

	int AI_getAttitudeExtra(PlayerTypes eIndex) const;
	void AI_setAttitudeExtra(PlayerTypes eIndex, int iNewValue);
	void AI_changeAttitudeExtra(PlayerTypes eIndex, int iChange);

	// MOD - START - Border Statistics Cache
	int AI_getStolenCityRadiusPlots(PlayerTypes eIndex) const;
	void AI_setStolenCityRadiusPlots(PlayerTypes eIndex, int iNewValue);
	void AI_changeStolenCityRadiusPlots(PlayerTypes eIndex, int iChange);
	// MOD - END - Border Statistics Cache

	bool AI_isFirstContact(PlayerTypes eIndex) const;
	void AI_setFirstContact(PlayerTypes eIndex, bool bNewValue);

	int AI_getContactTimer(PlayerTypes eIndex1, ContactTypes eIndex2) const;
	void AI_changeContactTimer(PlayerTypes eIndex1, ContactTypes eIndex2, int iChange);

	int AI_getMemoryCount(PlayerTypes eIndex1, MemoryTypes eIndex2) const;
	void AI_changeMemoryCount(PlayerTypes eIndex1, MemoryTypes eIndex2, int iChange);

	// K-Mod
	int AI_getCityTargetTimer() const;
	void AI_setCityTargetTimer(int iTurns);
	// K-Mod end

	int AI_calculateGoldenAgeValue(bool bConsiderRevolution = true) const;

	void AI_doCommerce();
	// MOD - START - RI - Automate espionage weights
	void AI_calculateEspionageWeights(int iTargetTurns, bool bNoResearch, std::vector<int>& aiWeight, int& iEspionageTargetRate, bool& bCheapTechSteal, bool bReverseAttitude = false);
	void AI_getEspionageWeights(std::vector<int>& aiWeight);
	// MOD - END - RI - Automate espionage weights

	EventTypes AI_chooseEvent(int iTriggeredId) const;
	virtual void AI_launch(VictoryTypes eVictory);

	int AI_calculateCultureVictoryStage() const;
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      03/17/10                                jdog5000      */
/*                                                                                              */
/* Victory Strategy AI       (functions renamed and edited for K-Mod)                           */
/************************************************************************************************/
	int AI_calculateSpaceVictoryStage() const;
	int AI_calculateConquestVictoryStage() const;
	int AI_calculateDominationVictoryStage() const;
	int AI_calculateDiplomacyVictoryStage() const;
	bool AI_isDoVictoryStrategy(int iVictoryStrategy) const;
	bool AI_isDoVictoryStrategyLevel4() const;
	bool AI_isDoVictoryStrategyLevel3() const;
	inline int AI_getVictoryStrategyHash() const { return m_iVictoryStrategyHash; }
	void AI_updateVictoryStrategyHash(); // K-Mod
	void AI_initStrategyRand(); // K-Mod
	int AI_getStrategyRand(int iShift) const;
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/		

	bool AI_isDoStrategy(int iStrategy) const;

	void AI_updateGreatPersonWeights(); // K-Mod
	int AI_getGreatPersonWeight(UnitClassTypes eGreatPerson) const; // K-Mod

	void AI_nowHasTech(TechTypes eTech);

	int AI_countDeadlockedBonuses(CvPlot* pPlot) const;

	//int AI_goldToUpgradeAllUnits(int iExpThreshold = 0) const;
	// K-Mod
	inline int AI_getGoldToUpgradeAllUnits() const { return m_iUpgradeUnitsCachedGold; }
	void AI_updateGoldToUpgradeAllUnits();
	inline int AI_getAvailableIncome() const { return m_iAvailableIncome; }
	void AI_updateAvailableIncome();
	int AI_estimateBreakEvenGoldPercent(bool bClamp = true) const; // MOD - RI - War economy: bClamp=false returns the unbounded value
	// K-Mod end

	int AI_goldTradeValuePercent() const;

	int AI_averageYieldMultiplier(YieldTypes eYield) const;
	int AI_averageCommerceMultiplier(CommerceTypes eCommerce) const;
	int AI_averageGreatPeopleMultiplier() const;
	int AI_averageCulturePressure() const; // K-Mod
	int AI_averageCommerceExchange(CommerceTypes eCommerce) const;

	int AI_playerCloseness(PlayerTypes eIndex, int iMaxDistance) const;

	int AI_getTotalCityThreat() const;
	int AI_getTotalFloatingDefenseNeeded() const;


	int AI_getTotalAreaCityThreat(CvArea* pArea) const;
	int AI_countNumAreaHostileUnits(CvArea* pArea, bool bPlayer, bool bTeam, bool bNeutral, bool bHostile) const;
	int AI_getTotalFloatingDefendersNeeded(CvArea* pArea) const;
	int AI_getTotalFloatingDefenders(CvArea* pArea) const;
	int AI_getTotalAirDefendersNeeded() const; // K-Mod

	RouteTypes AI_bestAdvancedStartRoute(CvPlot* pPlot, int* piYieldValue = NULL) const;
	UnitTypes AI_bestAdvancedStartUnitAI(CvPlot* pPlot, UnitAITypes eUnitAI) const;
	CvPlot* AI_advancedStartFindCapitalPlot();

	bool AI_advancedStartPlaceExploreUnits(bool bLand);
	void AI_advancedStartRevealRadius(CvPlot* pPlot, int iRadius);
	bool AI_advancedStartPlaceCity(CvPlot* pPlot);
	bool AI_advancedStartDoRoute(CvPlot* pFromPlot, CvPlot* pToPlot);
	void AI_advancedStartRouteTerritory();
	void AI_doAdvancedStart(bool bNoExit = false);

	int AI_getMinFoundValue() const;

	void AI_recalculateFoundValues(int iX, int iY, int iInnerRadius, int iOuterRadius) const;

	void AI_updateCitySites(int iMinFoundValueThreshold, int iMaxSites);
	void AI_invalidateCitySites(int iMinFoundValueThreshold);

	int AI_getNumCitySites() const;
	bool AI_isPlotCitySite(CvPlot* pPlot) const;
	int AI_getNumAreaCitySites(int iAreaID, int& iBestValue) const;
	int AI_getNumAdjacentAreaCitySites(int iWaterAreaID, int iExcludeArea, int& iBestValue) const;
	int AI_getNumPrimaryAreaCitySites(int iMinimumValue = 0) const; // K-Mod
	CvPlot* AI_getCitySite(int iIndex) const;
	// MOD - START - RI
	bool AI_isFootholdConquestOnly(CvArea* pArea) const;
	bool AI_isBarbLandmassInvasionTarget(CvArea* pArea) const;
	int AI_neededFootholdDefenders(CvArea* pArea) const;
	bool AI_isFootholdReady(CvPlot* pSite, int iDefendersOnHand) const;
	int AI_countUnclaimedOverseasSites(bool bLenient = false, bool bSettleableOnly = false) const;
	int AI_countBarbConquestFrontiers() const;
	void AI_cacheBarbSiegePlots();
	const std::vector<int>& AI_getBarbSiegePlots() const;
	int AI_countOceanCapableAIUnits(UnitAITypes eUnitAI) const;
	bool AI_canTrainOceanCapableAI(UnitAITypes eUnitAI) const;
	bool AI_hasBarbSiegeInProgress() const;
	int AI_countBombardUnits(UnitAITypes eUnitAI = NO_UNITAI) const;
	UnitTypes AI_bestBombardUnit(UnitAITypes eUnitAI, CvCity* pCity) const;
	int AI_siegeWanted(int iAttackers, UnitTypes eSiege) const; // MOD - RI - Siege Requisition
	int AI_countBombardUnitsMaking() const; // MOD - RI - Siege Requisition
	int AI_colonialUrgency() const;
	int AI_colonialAppetite() const;
	bool AI_hasPreyCampaignRunning() const;
	int AI_colonialStallTurns() const; // MOD - RI - Colonial Stall
	int AI_lastOverseasAcquiredTurn() const; // MOD - RI - Colonial Stall
	bool AI_isColonialFrontierArea(const CvArea* pArea) const;
	bool AI_isHunterGatherer() const;
	bool AI_isColonialPrey(PlayerTypes ePlayer) const;
	bool AI_isHostileColonialPrey(PlayerTypes ePlayer) const;
	int AI_countPreyCitiesInArea(const CvArea* pArea, bool bHostileOnly = false) const;
	int AI_countPreyUnitsInArea(const CvArea* pArea, bool bHostileOnly = false) const;
	bool AI_hasCoastalPreyCity(const CvArea* pArea, bool bHostileOnly = false) const;
	// MOD - END - RI

	// MOD - START - RI - Fort Assault Restraint
	bool AI_canAssaultForts() const;
	void AI_updateCanAssaultForts();
	bool AI_isFortDefendedPlot(const CvPlot* pPlot) const;
	bool AI_groupHasGunpowderAttacker(const CvSelectionGroup* pGroup) const;
	bool AI_mayAssaultFortPlot(const CvPlot* pPlot, bool bGunpowderAttackers) const;
	bool AI_hasAssaultablePreyCity(const CvArea* pArea, bool bCoastalOnly) const;
	bool AI_hasAssaultableCityOf(PlayerTypes eOwner, const CvArea* pArea, bool bGunpowderAttackers) const;
	// MOD - END - RI - Fort Assault Restraint

	// MOD - START - RI - Settler Escort
	int AI_settlerEscortShortfall(CvSelectionGroup* pSettlerGroup, CvCity* pCity, bool& bNeedDefenderType, bool* pbHasDefenderType = NULL) const;
	// MOD - END - RI - Settler Escort

	bool AI_deduceCitySite(const CvCity* pCity) const; // K-Mod
	int AI_countPotentialForeignTradeCities(bool bCheckConnected = true, bool bCheckForeignTradePolicy = true, CvArea* pIgnoreArea = 0) const; // K-Mod

	int AI_bestAreaUnitAIValue(UnitAITypes eUnitAI, CvArea* pArea, UnitTypes* peBestUnitType = NULL, bool bAttackerOnly = false) const; // MOD - RI: bAttackerOnly excludes onlyDefensive units
	int AI_bestCityUnitAIValue(UnitAITypes eUnitAI, CvCity* pCity, UnitTypes* peBestUnitType = NULL, bool bAttackerOnly = false) const;

	int AI_calculateTotalBombard(DomainTypes eDomain) const;

	void AI_updateBonusValue(BonusTypes eBonus);
	void AI_updateBonusValue();

	// MOD - START - Bonus Converters - AI
	int AI_getMaxBonusConverters(BuildingTypes eBuilding) const;
	// MOD - END - Bonus Converters - AI
	// MOD - START - RI - Converted Bonus Availability
	bool AI_isBonusDefinitelyMissing(BonusTypes eBonus, int iDepth = 0) const;
	// MOD - END - RI - Converted Bonus Availability

	int AI_getUnitClassWeight(UnitClassTypes eUnitClass) const;
	int AI_getUnitCombatWeight(UnitCombatTypes eUnitCombat) const;
	int AI_calculateUnitAIViability(UnitAITypes eUnitAI, DomainTypes eDomain) const;

	int AI_disbandValue(const CvUnit* pUnit, bool bMilitaryOnly = true) const; // K-Mod

	int AI_getAttitudeWeight(PlayerTypes ePlayer) const;

	ReligionTypes AI_chooseReligion();

	int AI_getPlotAirbaseValue(CvPlot* pPlot) const;
	int AI_getPlotCanalValue(CvPlot* pPlot) const;
	// MOD - START - RI - Fort Spacing
	bool AI_isFortSpacingBlocked(const CvPlot* pPlot, ImprovementTypes eImprovement) const;
	// MOD - END - RI - Fort Spacing

	int AI_getHappinessWeight(int iHappy, int iExtraPop, bool bPercent=false) const;
	int AI_getHealthWeight(int iHealth, int iExtraPop, bool bPercent=false) const;

	bool AI_isPlotThreatened(CvPlot* pPlot, int iRange = -1, bool bTestMoves = true) const;

	bool AI_isFirstTech(TechTypes eTech) const;

	void AI_ClearConstructionValueCache(); // K-Mod

	// for serialization
	virtual void read(FDataStreamBase* pStream);
	virtual void write(FDataStreamBase* pStream);

protected:

	static CvPlayerAI* m_aPlayers;

	int m_iPeaceWeight;
	int m_iEspionageWeight;
	int m_iAttackOddsChange;
	int m_iCivicTimer;
	int m_iReligionTimer;
	int m_iExtraGoldTarget;
	int m_iCityTargetTimer; // K-Mod
	// MOD - START - RI - AI turn loop guard
	// Not serialized: reset by AI_reset, which also runs when a save is loaded, so a reload starts from zero.
	int m_iLoopGuardTurn;			// turn the counters below belong to
	int m_iLoopGuardCount;			// non-busy AI_unitUpdate passes this turn
	int m_iLoopGuardLastGroup;		// group whose AI_update ended the latest pass, or FFreeList::INVALID_INDEX
	int m_iLoopGuardLastGroupRuns;	// consecutive passes ended by that same group
	// MOD - END - RI - AI turn loop guard
	// MOD - START - RI - Barbarian Stack Dispersal
	// Not serialized: rebuilt at the start of every barbarian turn (AI_updateBarbAreaMinLoads), cleared by AI_reset.
	std::map<int, int> m_mapBarbAreaMinLoad;	// barbarian-only area ID -> lowest city load there at turn start
	// MOD - END - RI - Barbarian Stack Dispersal
	// MOD - START - RI - AI busy watchdog
	// Not serialized: reset by AI_reset.
	int m_iBusyStreak;				// consecutive updateMoves slices with a busy unit during our turn
	bool m_bBusyLogged;				// this streak has already been logged
	// MOD - END - RI - AI busy watchdog
	bool m_bUnitMedicsAvailable; // MOD - Realism (not serialized; recomputed once/turn while false)
	bool m_bColonialOceanHullAvailable;
	bool m_bColonialOceanAssaultAvailable;
	// MOD - START - RI - Fort Assault Restraint
	bool m_bCanAssaultForts;	// can build an attack-capable gunpowder unit; set each turn by AI_updateCanAssaultForts (serialized)
	// MOD - END - RI - Fort Assault Restraint
	std::vector<int> m_aiBarbSiegePlots;
	int m_iBestCityDefenderCombat; // MOD - Realism (serialized; refreshed on tech via setHasTech)
	// MOD - START - RI - Hired War Offers
	// Per human player: the target of our open offer to hire them for a war / an embargo, or NO_TEAM.
	// Set when the offer is sent, cleared at the start of our next AI_doDiplo (serialized).
	TeamTypes m_aeHireWarOffer[MAX_PLAYERS];
	TeamTypes m_aeHireEmbargoOffer[MAX_PLAYERS];
	// MOD - END - RI - Hired War Offers
	// MOD - START - RI - Demand Rebuked War
	// Per player: whether we declare war if they reject our current tribute demand.
	// Rolled (synced) when the demand is made, so the diplo comment and the war agree (serialized).
	bool m_abDemandRebukedWar[MAX_PLAYERS];
	// MOD - END - RI - Demand Rebuked War
	// MOD - RI: per-turn memo for AI_isCapableCityAttacker (not serialized; rebuilt lazily)
	mutable int m_iCityAttackCapableCacheTurn;
	mutable std::map<int, int> m_aiBestCityAttackValueCache;              // area ID -> best trainable UNITAI_ATTACK_CITY value
	mutable std::map<std::pair<int, int>, bool> m_cityAttackCapableCache; // (area ID, unit type) -> verdict

	/* original bts code
	mutable int m_iStrategyHash;
	mutable int m_iStrategyHashCacheTurn;

	mutable int m_iAveragesCacheTurn;

	mutable int m_iAverageGreatPeopleMultiplier;

	mutable int *m_aiAverageYieldMultiplier;
	mutable int *m_aiAverageCommerceMultiplier;
	mutable int *m_aiAverageCommerceExchange;

	mutable int m_iUpgradeUnitsCacheTurn;
	mutable int m_iUpgradeUnitsCachedExpThreshold;
	mutable int m_iUpgradeUnitsCachedGold; */

	// K-Mod. The original caching method was just begging for OOS bugs.
	int m_iStrategyHash;
	// BBAI variables (adjusted for K-Mod)
	unsigned m_iStrategyRand;
	int m_iVictoryStrategyHash;
	// end BBAI

	int m_iAverageGreatPeopleMultiplier;

	int m_iAverageCulturePressure; // K-Mod culture pressure

	int *m_aiAverageYieldMultiplier;
	int *m_aiAverageCommerceMultiplier;
	int *m_aiAverageCommerceExchange;

	int m_iUpgradeUnitsCachedGold;
	int m_iAvailableIncome;
	// K-Mod end

	int *m_aiNumTrainAIUnits;
	int *m_aiNumAIUnits;
	int* m_aiSameReligionCounter;
	int* m_aiDifferentReligionCounter;
	int* m_aiDifferentIdeologyCounter;	
	int* m_aiFavoriteCivicCounter;
	// MOD - START - Favorite Religion
	int* m_aiFavoriteReligionCounter;
	// MOD - END - Favorite Religion
	int* m_aiBonusTradeCounter;
	int* m_aiPeacetimeTradeValue;
	int* m_aiPeacetimeGrantValue;
	int* m_aiGoldTradedTo;
	int* m_aiAttitudeExtra;
	int* m_aiBonusValue;
	// MOD - START - RI - Military Bonus Value
	int* m_aiBonusMilitaryValue; // combat-unit share of m_aiBonusValue, same cache lifetime
	// MOD - END - RI - Military Bonus Value
	// MOD - START - RI - Present Use Bonus Trade
	int* m_aiBonusPresentValue; // trade value: present uses only, same cache lifetime
	// MOD - END - RI - Present Use Bonus Trade
	int* m_aiUnitClassWeights;
	int* m_aiUnitCombatWeights;
	// <advc.130c>
	bool m_abTheyFarAhead[MAX_CIV_PLAYERS];
	bool m_abTheyBarelyAhead[MAX_CIV_PLAYERS]; // </advc.130c>
	std::map<UnitClassTypes, int> m_GreatPersonWeights; // K-Mod

	// MOD - START - Border Statistics Cache
	int* m_aiStolenCityRadiusPlotsCache;
	// MOD - END - Border Statistics Cache

	//mutable int* m_aiCloseBordersAttitudeCache;
	std::vector<int> m_aiCloseBordersAttitudeCache; // K-Mod. (the original system was prone to mistakes.)

	std::vector<int> m_aiAttitudeCache; // K-Mod

	bool* m_abFirstContact;

	int** m_aaiContactTimer;
	int** m_aaiMemoryCount;

	std::vector<int> m_aiAICitySites;

	bool m_bWasFinancialTrouble;
	int m_iTurnLastProductionDirty;

	void AI_doCounter();
	void AI_doMilitary();
	void AI_doResearch();
	void AI_doCivics();
	void AI_doReligion();
	void AI_doDiplo();
	void AI_doSplit();
	void AI_doCheckFinancialTrouble();
	int AI_knownRankDifference(PlayerTypes eOther) const; // advc.130c
	// K-Mod. I've moved the bulk of AI_getStrategyHash into a new function: AI_updateStrategyHash.
	inline int AI_getStrategyHash() const { return m_iStrategyHash; }
	void AI_updateStrategyHash();
	void AI_calculateAverages();

	void AI_convertUnitAITypesForCrush();
	int AI_eventValue(EventTypes eEvent, const EventTriggeredData& kTriggeredData) const;

	void AI_doEnemyUnitData();
	//void AI_invalidateCloseBordersAttitudeCache(); // disabled by K-Mod

	friend class CvGameTextMgr;
};

// helper for accessing static functions
#ifdef _USRDLL
#define GET_PLAYER CvPlayerAI::getPlayer
#else
#define GET_PLAYER CvPlayerAI::getPlayerNonInl
#endif

#endif
