// unitAI.cpp

#include "CvGameCoreDLL.h"
#include "CvUnitAI.h"
#include "CvMap.h"
#include "CvArea.h"
#include "CvPlot.h"
#include "CvGlobals.h"
#include "CvGameAI.h"
#include "CvTeamAI.h"
#include "CvPlayerAI.h"
#include "CvGameCoreUtils.h"
#include "CvRandom.h"
#include "CyUnit.h"
#include "CyArgsList.h"
#include "CvDLLPythonIFaceBase.h"
#include "CvInfos.h"
#include "FProfiler.h"
#include "FAStarNode.h"

// interface uses
#include "CvDLLInterfaceIFaceBase.h"
#include "CvDLLFAStarIFaceBase.h"

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      10/02/09                                jdog5000      */
/*                                                                                              */
/* AI logging                                                                                   */
/************************************************************************************************/
#include "BetterBTSAI.h"
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

#define FOUND_RANGE				(7)

// MOD - START - RI - City Attack Stack Composition
// (defined near AI_goToTargetCity; used by AI_attackCityMove readiness and the AI_omniGroup join gate)
static int countCapableCityAttackers(const CvSelectionGroup* pGroup);
// Units that can actually TAKE a city: can attack, can capture, and aren't combat-limited.
static int countCaptureCapable(const CvSelectionGroup* pGroup);

// MOD - RI - Siege Allowance (defined next to countCapableCityAttackers)
static void ca_addGroupUnits(const CvSelectionGroup* pGroup, std::vector<CvUnit*>& aUnits);
static int ca_siegeNeutralComposition(const std::vector<CvUnit*>& aUnits, const CvPlayerAI& kOwner, int& iCapable, int& iTotal);

// Roles that ride an assault transport to fight. Only their cargo is held to the invasion composition floor,
// both when boarding (AI_findTransport) and at launch (AI_assaultSeaTransport); defenders, medics and generals
// sailing with an invasion are neither counted nor refused nor ejected.
static bool ca_isOffensiveCargoRole(UnitAITypes eUnitAI)
{
	switch (eUnitAI)
	{
	case UNITAI_ATTACK:
	case UNITAI_ATTACK_CITY:
	case UNITAI_COLLATERAL:
	case UNITAI_COUNTER:
	case UNITAI_PILLAGE:
		return true;
	default:
		return false;
	}
}

// Siege always counts and is never junk; otherwise the unit must be a capable city attacker.
static bool ca_isCapableOrSiege(const CvUnit* pUnit, const CvPlayerAI& kOwner)
{
	return pUnit->bombardRate() > 0 || kOwner.AI_isCapableCityAttacker(pUnit->getUnitType(), pUnit->area());
}
// MOD - END - RI - City Attack Stack Composition

// MOD - START - RI - Truthful AI_load
// Did a boarding order actually do anything? A load that silently fails (setTransportUnit finding no space) or a
// move-to-transport dropped on the spot spends no moves and leaves no mission; if AI_load still reported success,
// the caller would re-issue it every iteration until BBAI's "unit stuck in a loop" breaker fires.
static bool ai_loadTookEffect(const CvUnit* pUnit, const CvPlot* pOldPlot, int iOldMovesLeft)
{
	return pUnit->isCargo() || pUnit->plot() != pOldPlot || pUnit->movesLeft() < iOldMovesLeft
		|| pUnit->getGroup()->getLengthMissionQueue() > 0;
}
// MOD - END - RI - Truthful AI_load


// Public Functions...

CvUnitAI::CvUnitAI()
{
	AI_reset();
}


CvUnitAI::~CvUnitAI()
{
	AI_uninit();
}


void CvUnitAI::AI_init(UnitAITypes eUnitAI)
{
	AI_reset(eUnitAI);

	//--------------------------------
	// Init other game data
	AI_setBirthmark(GC.getGameINLINE().getSorenRandNum(10000, "AI Unit Birthmark"));

	FAssertMsg(AI_getUnitAIType() != NO_UNITAI, "AI_getUnitAIType() is not expected to be equal with NO_UNITAI");
	area()->changeNumAIUnits(getOwnerINLINE(), AI_getUnitAIType(), 1);
	GET_PLAYER(getOwnerINLINE()).AI_changeNumAIUnits(AI_getUnitAIType(), 1);
}


void CvUnitAI::AI_uninit()
{
}


void CvUnitAI::AI_reset(UnitAITypes eUnitAI)
{
	AI_uninit();

	m_iBirthmark = 0;

	m_eUnitAIType = eUnitAI;

	m_iAutomatedAbortTurn = -1;

	// MOD - START - RI - Trapped Ship
	m_iTrappedSinceTurn = -1;
	m_iTrappedLastTurn = -1;
	// MOD - END - RI - Trapped Ship
}

// AI_update returns true when we should abort the loop and wait until next slice
bool CvUnitAI::AI_update()
{
	PROFILE_FUNC();

	CvUnit* pTransportUnit;

	FAssertMsg(canMove(), "canMove is expected to be true");
	FAssertMsg(isGroupHead(), "isGroupHead is expected to be true"); // XXX is this a good idea???

	// allow python to handle it
	if (GC.getUSE_AI_UNIT_UPDATE_CALLBACK()) // K-Mod. block unused python callbacks
	{
		CyUnit* pyUnit = new CyUnit(this);
		CyArgsList argsList;
		argsList.add(gDLL->getPythonIFace()->makePythonObject(pyUnit));	// pass in unit class
		long lResult=0;
		gDLL->getPythonIFace()->callFunction(PYGameModule, "AI_unitUpdate", argsList.makeFunctionArgs(), &lResult);
		delete pyUnit;	// python fxn must not hold on to this pointer
		if (lResult == 1)
		{
			return false;
		}
	}

	if (getDomainType() == DOMAIN_LAND)
	{
		if (plot()->isWater() && !canMoveAllTerrain())
		{
			getGroup()->pushMission(MISSION_SKIP);
			return false;
		}
		else
		{
			pTransportUnit = getTransportUnit();

			if (pTransportUnit != NULL)
			{
				//if (pTransportUnit->getGroup()->hasMoved() || (pTransportUnit->getGroup()->headMissionQueueNode() != NULL))
				// K-Mod. Note: transport units with cargo always have their turn before the cargo does - so... well... I've changed the skip condition.
				if (pTransportUnit->getGroup()->headMissionQueueNode() != NULL ||
					(pTransportUnit->getGroup()->AI_getMissionAIPlot() && !atPlot(pTransportUnit->getGroup()->AI_getMissionAIPlot())))
				// K-Mod end
				{
					getGroup()->pushMission(MISSION_SKIP);
					return false;
				}
			}
		}
	}

	if (AI_afterAttack())
	{
		return false;
	}

	if (getGroup()->isAutomated() && isHuman()) // K-Mod. When the AI fills in for a human player, they should ignore automation
	{
		switch (getGroup()->getAutomateType())
		{
		case AUTOMATE_BUILD:
			if (AI_getUnitAIType() == UNITAI_WORKER)
			{
				AI_workerMove();
			}
			else if (AI_getUnitAIType() == UNITAI_WORKER_SEA)
			{
				AI_workerSeaMove();
			}
			else
			{
				FAssert(false);
			}
			break;

		case AUTOMATE_NETWORK:
			AI_networkAutomated();
			// XXX else wake up???
			break;

		case AUTOMATE_CITY:
			AI_cityAutomated();
			// XXX else wake up???
			break;

		case AUTOMATE_EXPLORE:
			switch (getDomainType())
			{
			case DOMAIN_SEA:
				AI_exploreSeaMove();
				break;

			case DOMAIN_AIR:
				// if we are cargo (on a carrier), hold if the carrier is not done moving yet
				pTransportUnit = getTransportUnit();
				if (pTransportUnit != NULL)
				{
					if (pTransportUnit->isAutomated() && pTransportUnit->canMove() && pTransportUnit->getGroup()->getActivityType() != ACTIVITY_HOLD)
					{
						getGroup()->pushMission(MISSION_SKIP);
						break;
					}
				}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      01/12/09                                jdog5000      */
/*                                                                                              */
/* Player Interface                                                                             */
/************************************************************************************************/
				// Have air units explore like AI units do
				AI_exploreAirMove();
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/	
				break;

			case DOMAIN_LAND:
				AI_exploreMove();
				break;

			default:
				FAssert(false);
				break;
			}
			
			// if we have air cargo (we are a carrier), and we done moving, explore with the aircraft as well
			if (hasCargo() && domainCargo() == DOMAIN_AIR && (!canMove() || getGroup()->getActivityType() == ACTIVITY_HOLD))
			{
				std::vector<CvUnit*> aCargoUnits;
				getCargoUnits(aCargoUnits);
				for (uint i = 0; i < aCargoUnits.size() && isAutomated(); ++i)
				{
					CvUnit* pCargoUnit = aCargoUnits[i];
					if (pCargoUnit->getDomainType() == DOMAIN_AIR)
					{
						if (pCargoUnit->canMove())
						{
							pCargoUnit->getGroup()->setAutomateType(AUTOMATE_EXPLORE);
							pCargoUnit->getGroup()->setActivityType(ACTIVITY_AWAKE);
						}
					}
				}
			}
			break;

		case AUTOMATE_RELIGION:
			if (AI_getUnitAIType() == UNITAI_MISSIONARY)
			{
				AI_missionaryMove();
			}
			break;
		// MOD - START - Advanced Automations
/************************************************************************************************/
/* Afforess	                  Start		 09/16/10                                               */
/*                                                                                              */
/* Advanced Automations                                                                         */
/************************************************************************************************/
		case AUTOMATE_PILLAGE:
			AI_automatedPillageMove();
			break;
		case AUTOMATE_HUNT:
			AI_searchAndDestroyMove();
			break;
		case AUTOMATE_CITY_DEFENSE:
			AI_cityDefense();
			break;
		case AUTOMATE_BORDER_PATROL:
			AI_borderPatrol();
			break;
		case AUTOMATE_PIRATE:
			AI_pirateSeaMove();
			break;
		case AUTOMATE_HURRY:
			AI_merchantMove();
			break;
		//Yes, these automations do the same thing, but they act differently for different units. 
		case AUTOMATE_AIRSTRIKE:
		case AUTOMATE_AIRBOMB:
			AI_autoAirStrike();
			break;
		case AUTOMATE_AIR_RECON:
			AI_exploreAirMove();
			break;
		case AUTOMATE_UPGRADING:
		case AUTOMATE_CANCEL_UPGRADING:
		case AUTOMATE_PROMOTIONS:
		case AUTOMATE_CANCEL_PROMOTIONS:
			FAssertMsg(false, "SelectionGroup Should Not be Using These Automations!")
			break;
		case AUTOMATE_SHADOW:
			AI_shadowMove();
			break;
/************************************************************************************************/
/* Afforess	                     END                                                            */
/************************************************************************************************/
		// MOD - END - Advanced Automations
					
		case AUTOMATE_UPGRADE_FARMS:
			AI_automateUpgradeFarms();
			break;

		// MOD - START - RI - Mechanise Farms Automation
		case AUTOMATE_MECHANISE_FARMS:
			AI_automateMechaniseFarms();
			break;
		// MOD - END - RI - Mechanise Farms Automation

		default:
			FAssert(false);
			break;
		}
	
		// if no longer automated, then we want to bail
		return !getGroup()->isAutomated();
	}
	else
	{
		switch (AI_getUnitAIType())
		{
		case UNITAI_UNKNOWN:
			getGroup()->pushMission(MISSION_SKIP);
			break;

		case UNITAI_ANIMAL:
			AI_animalMove();
			break;

		case UNITAI_SETTLE:
			AI_settleMove();
			break;

		case UNITAI_WORKER:
			AI_workerMove();
			break;

		case UNITAI_ATTACK:
			if (isBarbarian())
			{
				AI_barbAttackMove();
			}
			else
			{
				AI_attackMove();
			}
			break;

		case UNITAI_ATTACK_CITY:
			AI_attackCityMove();
			break;

		case UNITAI_COLLATERAL:
			AI_collateralMove();
			break;

		case UNITAI_PILLAGE:
			AI_pillageMove();
			break;

		case UNITAI_RESERVE:
			AI_reserveMove();
			break;

		case UNITAI_COUNTER:
			AI_counterMove();
			break;

		case UNITAI_PARADROP:
			AI_paratrooperMove();
			break;

		case UNITAI_CITY_DEFENSE:
			AI_cityDefenseMove();
			break;

		case UNITAI_CITY_COUNTER:
		case UNITAI_CITY_SPECIAL:
			AI_cityDefenseExtraMove();
			break;

		// MOD - START - Fortification Units
		case UNITAI_FORTIFICATION:
			AI_fortificationMove();
			break;
		// MOD - END - Fortification Units

		case UNITAI_EXPLORE:
			AI_exploreMove();
			break;

		case UNITAI_MISSIONARY:
			AI_missionaryMove();
			break;

		// MOD - START - Inquisition
		case UNITAI_INQUISITOR:
			AI_inquisitorMove();
			break;
		// MOD - END - Inquisition

		case UNITAI_PROPHET:
			AI_prophetMove();
			break;

		case UNITAI_ARTIST:
			AI_artistMove();
			break;

		case UNITAI_SCIENTIST:
			AI_scientistMove();
			break;

		case UNITAI_GENERAL:
			AI_generalMove();
			break;

		case UNITAI_MERCHANT:
			AI_merchantMove();
			break;

		case UNITAI_ENGINEER:
			AI_engineerMove();
			break;

		// K-Mod
		case UNITAI_GREAT_SPY:
			AI_greatSpyMove();
			break;
		// K-Mod end

		case UNITAI_SPY:
			AI_spyMove();
			break;

		case UNITAI_ICBM:
			AI_ICBMMove();
			break;

		case UNITAI_WORKER_SEA:
			AI_workerSeaMove();
			break;

		case UNITAI_ATTACK_SEA:
			if (isBarbarian())
			{
				AI_barbAttackSeaMove();
			}
			else
			{
				AI_attackSeaMove();
			}
			break;

		case UNITAI_RESERVE_SEA:
			AI_reserveSeaMove();
			break;

		case UNITAI_ESCORT_SEA:
			AI_escortSeaMove();
			break;

		case UNITAI_EXPLORE_SEA:
			AI_exploreSeaMove();
			break;

		case UNITAI_ASSAULT_SEA:
			AI_assaultSeaMove();
			break;

		case UNITAI_SETTLER_SEA:
			AI_settlerSeaMove();
			break;

		case UNITAI_MISSIONARY_SEA:
			AI_missionarySeaMove();
			break;

		// MOD - START - Inquisition
		case UNITAI_INQUISITOR_SEA:
			AI_inquisitorSeaMove();
			break;
		// MOD - END - Inquisition

		case UNITAI_SPY_SEA:
			AI_spySeaMove();
			break;

		case UNITAI_CARRIER_SEA:
			AI_carrierSeaMove();
			break;

		case UNITAI_MISSILE_CARRIER_SEA:
			AI_missileCarrierSeaMove();
			break;

		case UNITAI_PIRATE_SEA:
			AI_pirateSeaMove();
			break;

		case UNITAI_ATTACK_AIR:
			AI_attackAirMove();
			break;

		case UNITAI_DEFENSE_AIR:
			AI_defenseAirMove();
			break;

		case UNITAI_CARRIER_AIR:
			AI_carrierAirMove();
			break;

		case UNITAI_MISSILE_AIR:
			AI_missileAirMove();
			break;

		case UNITAI_ATTACK_CITY_LEMMING:
			AI_attackCityLemmingMove();
			break;

		default:
			FAssert(false);
			break;
		}
	}

	return false;
}


// Returns true if took an action or should wait to move later...
// K-Mod. I've basically rewriten this function.
// bFirst should be "true" if this is the first unit in the group to use this follow function.
// the point is that there are some calculations and checks in here which only depend on the group, not the unit
// so for efficiency, we should only check them once.
bool CvUnitAI::AI_follow(bool bFirst)
{
	FAssert(getDomainType() != DOMAIN_AIR);

	if (AI_followBombard())
		return true;

	if (bFirst && getGroup()->getHeadUnitAI() == UNITAI_ATTACK_CITY)
	{
		// note: AI_stackAttackCity will check which of our units can attack when comparing stacks;
		// and it will issue the attack order using MOVE_DIRECT ATTACK, which will execute without waiting for the entire group to have movement points.
		if (AI_stackAttackCity()) // automatic threshold
			return true;
	}

	// I've changed attack-follow code so that it will only attack with a single unit, not the whole group.
	//if (bFirst && AI_cityAttack(1, 70, 0, true)) -- K-Mod 1.36->1.37
	if (bFirst && AI_cityAttack(1, 65, 0, true))
		return true;
	if (bFirst)
	{
		bool bMoveGroup = false; // to large groups to leave some units behind.
		if (getGroup()->getNumUnits() >= 16)
		{
			int iCanMove = 0;
			CLLNode<IDInfo>* pEntityNode = getGroup()->headUnitNode();
			while (pEntityNode)
			{
				CvUnit* pLoopUnit = ::getUnit(pEntityNode->m_data);
				pEntityNode = getGroup()->nextUnitNode(pEntityNode);
				iCanMove += (pLoopUnit->canMove() ? 1 : 0);
			}
			bMoveGroup = 5 * iCanMove >= 4 * getGroup()->getNumUnits() || iCanMove >= 20; // if 4/5 of our group can still move.
		}
		if (AI_anyAttack(1, isEnemy(plot()->getTeam()) ? 65 : 70, 0, bMoveGroup ? 0 : 2, true, true))
			return true;
	}
	//

	if (isEnemy(plot()->getTeam()))
	{
		//if (canPillage(plot()))
		// MOD - START - RI - Prudent Fort Pillage
		if (canPillage(plot()) && !AI_isFortWorthHolding(plot()) && !AI_isImprovementWorthSparing(plot(), plot()->getImprovementType())) // MOD - RI - Spare Unique Improvements
		// MOD - END - RI - Prudent Fort Pillage
		{
			getGroup()->pushMission(MISSION_PILLAGE);
			return true;
		}
	}

	// K-Mod. AI_foundRange is bad AI. It doesn't always found when we want to, and it has the potential to found when we don't!
	// So I've replaced it.
	if (AI_foundFollow())
		return true;

	return false;
}

// K-Mod. This function has been completely rewritten to improve efficiency and intelligence.
void CvUnitAI::AI_upgrade()
{
	PROFILE_FUNC();

	// MOD - START - Advanced Automations
	//FAssertMsg(!isHuman(), "isHuman did not return false as expected");
	// MOD - END - Advanced Automations
	FAssertMsg(AI_getUnitAIType() != NO_UNITAI, "AI_getUnitAIType() is not expected to be equal with NO_UNITAI");

	if (!isReadyForUpgrade())
		return;

	const CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());
	const CvCivilizationInfo& kCivInfo = GC.getCivilizationInfo(kPlayer.getCivilizationType());
	UnitAITypes eUnitAI = AI_getUnitAIType();
	CvArea* pArea = area();

	bool bIrregular = getUnitInfo().isFoodProduction();
	
	int iBestValue = kPlayer.AI_unitValue(getUnitType(), eUnitAI, pArea) * 100;
	UnitTypes eBestUnit = NO_UNIT;

	// Note: the original code did two passes, presumably for speed reasons.
	// In the first pass, they checked only units which were flagged with the right unitAI.
	// Then, only if no such units were found, they checked all other units.
	//
	// I'm just jumping straight to the second (slower) pass, because most of the time no upgrades are available at all and so both passes would be used anyway.
	//
	// I've reversed the order of iteration because the stronger units are typically later in the list
	// MOD - START - Unit Upgrade Cache
	/*
	for (UnitClassTypes i = (UnitClassTypes)(GC.getNumUnitClassInfos()-1); i >= 0; i=(UnitClassTypes)(i-1))
	{
		UnitTypes eLoopUnit = (UnitTypes)kCivInfo.getCivilizationUnits(i);

		if (eLoopUnit != NO_UNIT)
		{
			int iValue = kPlayer.AI_unitValue(eLoopUnit, eUnitAI, pArea);
			// use a random factor. less than 100, so that the upgrade must be better than the current unit.
			iValue *= 80 + GC.getGameINLINE().getSorenRandNum(21, "AI Upgrade");

			// (believe it or not, AI_unitValue is faster than canUpgrade.)
			if (iValue > iBestValue && canUpgrade(eLoopUnit))
			{
				iBestValue = iValue;
				eBestUnit = eLoopUnit;
			}
		}
	}
	*/
	std::vector<UnitTypes> aUpgradeUnits;
	kCivInfo.getUpgradesForUnit(getUnitType(), aUpgradeUnits);
	for (std::vector<UnitTypes>::const_iterator it = aUpgradeUnits.begin(); it != aUpgradeUnits.end(); ++it)
	{
		CvUnitInfo& kUpgradeUnit = GC.getUnitInfo(*it);
		bool bIrregularUpgrade = kUpgradeUnit.isFoodProduction();
		// we only upgrade irregulars to irregulars and regulars to regulars,
		// unless the irregular unit is led by a warlord
		if (bIrregular == bIrregularUpgrade || (bIrregular && !bIrregularUpgrade && getLeaderUnitType() != NO_UNIT))
		{
			int iValue = kPlayer.AI_unitValue(*it, eUnitAI, pArea);
			// use a random factor. less than 100, so that the upgrade must be better than the current unit.
			iValue *= 80 + GC.getGameINLINE().getSorenRandNum(21, "AI Upgrade");

			// (believe it or not, AI_unitValue is faster than canUpgrade.)
			if (iValue > iBestValue && canUpgrade(*it))
			{
				iBestValue = iValue;
				eBestUnit = *it;
			}
		}
	}
	// MOD - END - Unit Upgrade Cache

	if (eBestUnit != NO_UNIT)
	{
		/* original bts code
		upgrade(eBestUnit);
		doDelayedDeath(); */

		// K-Mod. Ungroup the unit, so that we don't cause the whole group to miss their turn.
		CvUnit* pUpgradeUnit = upgrade(eBestUnit);
		doDelayedDeath();

		if (pUpgradeUnit != this)
		{
			CvSelectionGroup* pGroup = pUpgradeUnit->getGroup();
			if (pGroup->getHeadUnit() != pUpgradeUnit)
			{
				pUpgradeUnit->joinGroup(NULL);
				// indicate that the unit intends to rejoin the old group (although it might not actually do so...)
				pUpgradeUnit->getGroup()->AI_setMissionAI(MISSIONAI_GROUP, 0, pGroup->getHeadUnit());
			}
		}
	}
}


void CvUnitAI::AI_promote()
{
	PROFILE_FUNC();

	// K-Mod. A quick check to see if we can rule out all promotions in one hit, before we go through them one by one.
	if (!isPromotionReady())
		return; // can't get any normal promotions. (see CvUnit::canPromote)
	// K-Mod end

	int iBestValue = 0;
	PromotionTypes eBestPromotion = NO_PROMOTION;

	for (int iI = 0; iI < GC.getNumPromotionInfos(); iI++)
	{
		if (canPromote((PromotionTypes)iI, -1))
		{
			int iValue = AI_promotionValue((PromotionTypes)iI);

			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				eBestPromotion = ((PromotionTypes)iI);
			}
		}
	}

	if (eBestPromotion != NO_PROMOTION)
	{
		promote(eBestPromotion, -1);
		AI_promote();
	}
}


int CvUnitAI::AI_groupFirstVal()
{
	switch (AI_getUnitAIType())
	{
	case UNITAI_UNKNOWN:
	case UNITAI_ANIMAL:
		FAssert(false);
		break;

	case UNITAI_SETTLE:
		return 24;
		break;

	case UNITAI_WORKER:
		return 23;
		break;

	case UNITAI_ATTACK:
		// MOD - START - Ranged Strike AI
		if (isRangeStrikeCapable())
		{
			return 16;
		}
		// MOD - END - Ranged Strike AI
		else if (collateralDamage() > 0)
		{
			return 15; // was 17
		}
		else if (withdrawalProbability() > 0)
		{
			return 14; // was 15
		}
		else
		{
			return 13;
		}
		break;

	case UNITAI_ATTACK_CITY:
		// MOD - START - Ranged Strike AI
		/*
		if (bombardRate() > 0)
		{
			return 19;
		}
		*/
		if (bombardRate() > 0)
		{
			if (isRangeStrikeCapable())
			{
				return 22;
			}
			else
			{
				return 21;
			}
		}
		else if (isRangeStrikeCapable())
		{
			return 20;
		}
		// MOD - END - Ranged Strike AI
		else if (collateralDamage() > 0)
		{
			return 19;
		}
		else if (withdrawalProbability() > 0)
		{
			return 18; // was 16
		}
		else
		{
			return 17; // was 14
		}
		break;

	case UNITAI_COLLATERAL:
		return 7;
		break;

	case UNITAI_PILLAGE:
		return 12;
		break;

	case UNITAI_RESERVE:
		return 6;
		break;

	case UNITAI_COUNTER:
		return 5;
		break;

	case UNITAI_CITY_DEFENSE:
		return 3;
		break;

	case UNITAI_CITY_COUNTER:
		return 2;
		break;

	case UNITAI_CITY_SPECIAL:
		return 1;
		break;

	// MOD - START - Fortification Units
	case UNITAI_FORTIFICATION:
		break;
	// MOD - END - Fortification Units

	case UNITAI_PARADROP:
		return 4;
		break;

	case UNITAI_EXPLORE:
		return 8;
		break;

	case UNITAI_MISSIONARY:
	// MOD - START - Inquisition
	case UNITAI_INQUISITOR:
	// MOD - END - Inquisition
		return 10;
		break;

	case UNITAI_PROPHET:
	case UNITAI_ARTIST:
	case UNITAI_SCIENTIST:
	case UNITAI_GENERAL:
	case UNITAI_MERCHANT:
	case UNITAI_ENGINEER:
	case UNITAI_GREAT_SPY: // K-Mod
		return 11;
		break;

	case UNITAI_SPY:
		return 9;
		break;

	case UNITAI_ICBM:
		break;

	case UNITAI_WORKER_SEA:
		return 8;
		break;

	case UNITAI_ATTACK_SEA:
		return 3;
		break;

	case UNITAI_RESERVE_SEA:
		return 2;
		break;

	case UNITAI_ESCORT_SEA:
		return 1;
		break;

	case UNITAI_EXPLORE_SEA:
		return 5;
		break;

	case UNITAI_ASSAULT_SEA:
		return 11;
		break;

	case UNITAI_SETTLER_SEA:
		return 9;
		break;

	case UNITAI_MISSIONARY_SEA:
	// MOD - START - Inquisition
	case UNITAI_INQUISITOR_SEA:
	// MOD - END - Inquisition
		return 9;
		break;

	case UNITAI_SPY_SEA:
		return 10;
		break;

	case UNITAI_CARRIER_SEA:
		return 7;
		break;

	case UNITAI_MISSILE_CARRIER_SEA:
		return 6;
		break;

	case UNITAI_PIRATE_SEA:
		return 4;
		break;

	case UNITAI_ATTACK_AIR:
	case UNITAI_DEFENSE_AIR:
	case UNITAI_CARRIER_AIR:
	case UNITAI_MISSILE_AIR:
		break;

	case UNITAI_ATTACK_CITY_LEMMING:
		return 1;
		break;

	default:
		FAssert(false);
		break;
	}

	return 0;
}


int CvUnitAI::AI_groupSecondVal()
{
	// MOD - START - Ranged Strike AI
	//return ((getDomainType() == DOMAIN_AIR) ? airBaseCombatStr() : baseCombatStr());
	if (getDomainType() == DOMAIN_AIR)
	{
		return airBaseCombatStr();
	}
	else if (isRangeStrikeCapable() && isOnlyDefensive())
	{
		return airRange() * 100 + baseCombatStr();
	}
	else
	{
		return baseCombatStr();
	}
	// MOD - END - Ranged Strike AI
}


// Returns attack odds out of 100 (the higher, the better...)
// Withdrawal odds included in returned value
int CvUnitAI::AI_attackOdds(const CvPlot* pPlot, bool bPotentialEnemy) const
{
	PROFILE_FUNC();

	CvUnit* pDefender;
	int iOurStrength;
	int iTheirStrength;
	int iOurFirepower;
	int iTheirFirepower;
	int iBaseOdds;
	int iStrengthFactor;
	int iDamageToUs;
	int iDamageToThem;
	int iNeededRoundsUs;
	int iNeededRoundsThem;
	int iHitLimitThem;

	pDefender = pPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), this, !bPotentialEnemy, bPotentialEnemy);

	if (pDefender == NULL)
	{
		return 100;
	}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      02/21/10                                jdog5000      */
/*                                                                                              */
/* Efficiency, Lead From Behind                                                                 */
/************************************************************************************************/
	// From Lead From Behind by UncutDragon
	// MOD - START - Protect Valuable Units / Lead From Behind
	//if (GC.getLFBEnable() && GC.getLFBUseCombatOdds())
	if (GC.getGameINLINE().isOption(GAMEOPTION_PROTECT_VALUABLE_UNITS) && GC.getLFBUseCombatOdds())
	// MOD - END - Protect Valuable Units / Lead From Behind
	{
		// Combat odds are out of 1000 - we need odds out of 100
		int iOdds = (getCombatOdds(this, pDefender) + 5) / 10;
		iOdds += GET_PLAYER(getOwnerINLINE()).AI_getAttackOddsChange();

		return std::max(1, std::min(iOdds, 99));
	}

	iOurStrength = ((getDomainType() == DOMAIN_AIR) ? airCurrCombatStr(NULL) : currCombatStr(NULL, NULL));
	iOurFirepower = ((getDomainType() == DOMAIN_AIR) ? iOurStrength : currFirepower(NULL, NULL));

	if (iOurStrength == 0)
	{
		return 1;
	}

	iTheirStrength = pDefender->currCombatStr(pPlot, this);
	iTheirFirepower = pDefender->currFirepower(pPlot, this);


	FAssert((iOurStrength + iTheirStrength) > 0);
	FAssert((iOurFirepower + iTheirFirepower) > 0);

	iBaseOdds = (100 * iOurStrength) / (iOurStrength + iTheirStrength);
	if (iBaseOdds == 0)
	{
		return 1;
	}

	iStrengthFactor = ((iOurFirepower + iTheirFirepower + 1) / 2);

	// UncutDragon
	// original
	//iDamageToUs = std::max(1,((GC.getDefineINT("COMBAT_DAMAGE") * (iTheirFirepower + iStrengthFactor)) / (iOurFirepower + iStrengthFactor)));
	//iDamageToThem = std::max(1,((GC.getDefineINT("COMBAT_DAMAGE") * (iOurFirepower + iStrengthFactor)) / (iTheirFirepower + iStrengthFactor)));
	// modified
	iDamageToUs = std::max(1,((GC.getCOMBAT_DAMAGE() * (iTheirFirepower + iStrengthFactor)) / (iOurFirepower + iStrengthFactor)));
	iDamageToThem = std::max(1,((GC.getCOMBAT_DAMAGE() * (iOurFirepower + iStrengthFactor)) / (iTheirFirepower + iStrengthFactor)));
	// /UncutDragon
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

	iHitLimitThem = pDefender->maxHitPoints() - combatLimit();

	iNeededRoundsUs = (std::max(0, pDefender->currHitPoints() - iHitLimitThem) + iDamageToThem - 1 ) / iDamageToThem;
	iNeededRoundsThem = (std::max(0, currHitPoints()) + iDamageToUs - 1 ) / iDamageToUs;

	if (getDomainType() != DOMAIN_AIR)
	{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      10/30/09                      Mongoose & jdog5000     */
/*                                                                                              */
/* Unit AI                                                                                      */
/************************************************************************************************/
		// From Mongoose SDK
		if (!pDefender->immuneToFirstStrikes()) {
			iNeededRoundsUs   -= ((iBaseOdds * firstStrikes()) + ((iBaseOdds * chanceFirstStrikes()) / 2)) / 100;
		}
		if (!immuneToFirstStrikes()) {
			iNeededRoundsThem -= (((100 - iBaseOdds) * pDefender->firstStrikes()) + (((100 - iBaseOdds) * pDefender->chanceFirstStrikes()) / 2)) / 100;
		}
		iNeededRoundsUs   = std::max(1, iNeededRoundsUs);
		iNeededRoundsThem = std::max(1, iNeededRoundsThem);
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
	}

	int iRoundsDiff = iNeededRoundsUs - iNeededRoundsThem;
	if (iRoundsDiff > 0)
	{
		iTheirStrength *= (1 + iRoundsDiff);
	}
	else
	{
		iOurStrength *= (1 - iRoundsDiff);
	}

	int iOdds = (((iOurStrength * 100) / (iOurStrength + iTheirStrength)));
	iOdds += ((100 - iOdds) * withdrawalProbability()) / 100;
	iOdds += GET_PLAYER(getOwnerINLINE()).AI_getAttackOddsChange();

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      10/30/09                      Mongoose & jdog5000     */
/*                                                                                              */
/* Unit AI                                                                                      */
/************************************************************************************************/
	// From Mongoose SDK
	return range(iOdds, 1, 99);
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
}


// Returns true if the unit found a build for this city...
bool CvUnitAI::AI_bestCityBuild(CvCity* pCity, CvPlot** ppBestPlot, BuildTypes* peBestBuild, CvPlot* pIgnorePlot, CvUnit* pUnit)
{
	PROFILE_FUNC();

	int iBestValue = 0;
	BuildTypes eBestBuild = NO_BUILD;
	CvPlot* pBestPlot = NULL;
	bool bLeaveFortsAlone = false;

	// K-Mod. hack: For the AI, I want to use the standard pathfinder, CvUnit::generatePath.
	// but this function is also used to give action recommendations for the player
	// - and for that I do not want to disrupt the standard pathfinder. (because I'm paranoid about OOS bugs.)
	KmodPathFinder alt_finder;
	KmodPathFinder& pathFinder = getGroup()->AI_isControlled() ? CvSelectionGroup::path_finder : alt_finder;
	if (getGroup()->AI_isControlled())
	{
		// standard settings. cf. CvUnit::generatePath
		pathFinder.SetSettings(getGroup(), 0);
	}
	else
	{
		// like I said - this is only for action recommendations. It can be rough.
		pathFinder.SetSettings(getGroup(), 0, 5, GC.getMOVE_DENOMINATOR());
	}
	// K-Mod end
	
	if (isAutomated())
	{
		bLeaveFortsAlone = true;
	}

	for (int iPass = 0; iPass < 2; iPass++)
	{
		for (int iI = 0; iI < NUM_CITY_PLOTS; iI++)
		{
			CvPlot* pLoopPlot = plotCity(pCity->getX_INLINE(), pCity->getY_INLINE(), iI);

			if (bLeaveFortsAlone && pLoopPlot)
			{
				if (pLoopPlot->getImprovementType() != NO_IMPROVEMENT)
				{
					if (GC.getImprovementInfo(pLoopPlot->getImprovementType()).isOutsideBorders())
					// Using this as a proxy for forts; other "act as fort" improvements such as Celtic fortified monastery have actual yields and as such may be considered from economic reasons, whereas a fort is a fort 
					{
						continue;
					}
				}
			}
			//if (pLoopPlot != NULL)
			if (pLoopPlot && pLoopPlot != pIgnorePlot && pLoopPlot->getWorkingCity() == pCity && AI_plotValid(pLoopPlot)) // K-Mod
			{
				if (pLoopPlot->getImprovementType() == NO_IMPROVEMENT ||
					!GET_PLAYER(getOwnerINLINE()).isHumanOption(PLAYEROPTION_SAFE_AUTOMATION) || // MOD - RI - Autoplay Ignores Player Options
					pLoopPlot->getImprovementType() == GC.getCachedINT(GD_RUINS_IMPROVEMENT))
				{
					int iValue = pCity->AI_getBestBuildValue(iI);

					if (iValue > iBestValue)
					{
						BuildTypes eBuild = pCity->AI_getBestBuild(iI);
						FAssertMsg(eBuild < GC.getNumBuildInfos(), "Invalid Build");

						//if (eBuild != NO_BUILD)
						if (eBuild != NO_BUILD && canBuild(pLoopPlot, eBuild)) // K-Mod
						{
							if (0 == iPass)
							{
								iBestValue = iValue;
								pBestPlot = pLoopPlot;
								eBestBuild = eBuild;
							}
							else //if (canBuild(pLoopPlot, eBuild))
							{
								if (!(pLoopPlot->isVisibleEnemyUnit(this)))
								{
									/* original bts code
									int iPathTurns;
									if (generatePath(pLoopPlot, 0, true, &iPathTurns))
									{
										// XXX take advantage of range (warning... this could lead to some units doing nothing...)
										int iMaxWorkers = 1;
										if (getPathLastNode()->m_iData1 == 0)
										{
											iPathTurns++;
										}
										else if (iPathTurns <= 1)
										{
											iMaxWorkers = AI_calculatePlotWorkersNeeded(pLoopPlot, eBuild);
										}
										if (pUnit != NULL)
										{
											if (pUnit->plot()->isCity() && iPathTurns == 1 && getPathLastNode()->m_iData1 > 0)
											{
												iMaxWorkers += 10;
											}
										} */
									// K-Mod. basically the same thing, but using pathFinder.
									if (pathFinder.GeneratePath(pLoopPlot))
									{
										int iPathTurns = pathFinder.GetPathTurns() + (pathFinder.GetFinalMoves() == 0 ? 1 : 0);
										int iMaxWorkers = iPathTurns > 1 ? 1 : AI_calculatePlotWorkersNeeded(pLoopPlot, eBuild);
										if (pUnit && pUnit->plot()->isCity() && iPathTurns == 1)
											iMaxWorkers += 10;
									// K-Mod end
										if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_BUILD, getGroup()) < iMaxWorkers)
										{
											//XXX this could be improved greatly by
											//looking at the real build time and other factors
											//when deciding whether to stack.
											iValue /= iPathTurns;

											iBestValue = iValue;
											pBestPlot = pLoopPlot;
											eBestBuild = eBuild;
										}
									}
								}
							}
						}
					}
				}
			}
		}
		
		if (0 == iPass)
		{
			if (eBestBuild != NO_BUILD)
			{
				FAssert(pBestPlot != NULL);
				/* original bts code
				int iPathTurns;
				if ((generatePath(pBestPlot, 0, true, &iPathTurns)) && canBuild(pBestPlot, eBestBuild)
					&& !(pBestPlot->isVisibleEnemyUnit(this)))
				{
					int iMaxWorkers = 1;
					if (pUnit != NULL)
					{
						if (pUnit->plot()->isCity())
						{
							iMaxWorkers += 10;
						}
					}	
					if (getPathLastNode()->m_iData1 == 0)
					{
						iPathTurns++;
					}
					else if (iPathTurns <= 1)
					{
						iMaxWorkers = AI_calculatePlotWorkersNeeded(pBestPlot, eBestBuild);										
					} */
				// K-Mod. basically the same thing, but using pathFinder.
				if (pathFinder.GeneratePath(pBestPlot))
				{
					int iPathTurns = pathFinder.GetPathTurns() + (pathFinder.GetFinalMoves() == 0 ? 1 : 0);
					int iMaxWorkers = iPathTurns > 1 ? 1 : AI_calculatePlotWorkersNeeded(pBestPlot, eBestBuild);
					if (pUnit && pUnit->plot()->isCity() && iPathTurns == 1)
						iMaxWorkers += 10;
				// K-Mod end
					int iWorkerCount = GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pBestPlot, MISSIONAI_BUILD, getGroup());
					if (iWorkerCount < iMaxWorkers)
					{
						//Good to go.
						break;
					}
				}
				eBestBuild = NO_BUILD;
				iBestValue = 0;
			}			
		}
	}
	
	if (NO_BUILD != eBestBuild)
	{
		FAssert(NULL != pBestPlot);
		if (ppBestPlot != NULL)
		{
			*ppBestPlot = pBestPlot;
		}
		if (peBestBuild != NULL)
		{
			*peBestBuild = eBestBuild;
		}
	}


	return (NO_BUILD != eBestBuild);
}


bool CvUnitAI::AI_isCityAIType() const
{
	return ((AI_getUnitAIType() == UNITAI_CITY_DEFENSE) ||
		      (AI_getUnitAIType() == UNITAI_CITY_COUNTER) ||
					(AI_getUnitAIType() == UNITAI_CITY_SPECIAL) ||
						// MOD - START - Fortification Units
						(AI_getUnitAIType() == UNITAI_FORTIFICATION) ||
						// MOD - END - Fortification Units
							(AI_getUnitAIType() == UNITAI_RESERVE));
}


int CvUnitAI::AI_getBirthmark() const
{
	return m_iBirthmark;
}


void CvUnitAI::AI_setBirthmark(int iNewValue)
{
	m_iBirthmark = iNewValue;
	if (AI_getUnitAIType() == UNITAI_EXPLORE_SEA)
	{
		if (GC.getGame().circumnavigationAvailable())
		{
			m_iBirthmark -= m_iBirthmark % 4;
			int iExplorerCount = GET_PLAYER(getOwnerINLINE()).AI_getNumAIUnits(UNITAI_EXPLORE_SEA);
			iExplorerCount += getOwnerINLINE() % 4;
			if (GC.getMap().isWrapX())
			{
				if ((iExplorerCount % 2) == 1)
				{
					m_iBirthmark += 1;
				}
			}
			if (GC.getMap().isWrapY())
			{
				if (!GC.getMap().isWrapX())
				{
					iExplorerCount *= 2;
				}
					
				if (((iExplorerCount >> 1) % 2) == 1)
				{
					m_iBirthmark += 2;
				}
			}
		}
	}
}


UnitAITypes CvUnitAI::AI_getUnitAIType() const
{
	return m_eUnitAIType;
}


// XXX make sure this gets called...
void CvUnitAI::AI_setUnitAIType(UnitAITypes eNewValue)
{
	FAssertMsg(eNewValue != NO_UNITAI, "NewValue is not assigned a valid value");

	if (AI_getUnitAIType() != eNewValue)
	{
		area()->changeNumAIUnits(getOwnerINLINE(), AI_getUnitAIType(), -1);
		GET_PLAYER(getOwnerINLINE()).AI_changeNumAIUnits(AI_getUnitAIType(), -1);

		m_eUnitAIType = eNewValue;

		area()->changeNumAIUnits(getOwnerINLINE(), AI_getUnitAIType(), 1);
		GET_PLAYER(getOwnerINLINE()).AI_changeNumAIUnits(AI_getUnitAIType(), 1);

		joinGroup(NULL);
	}
}

int CvUnitAI::AI_sacrificeValue(const CvPlot* pPlot) const
{
    //int iValue;
	long iValue; // K-Mod. (the int will overflow)
    int iCollateralDamageValue = 0;
    if (pPlot != NULL)
    {
        int iPossibleTargets = std::min((pPlot->getNumVisibleEnemyDefenders(this) - 1), collateralDamageMaxUnits());

        if (iPossibleTargets > 0)
        {
            iCollateralDamageValue = collateralDamage();
            iCollateralDamageValue += std::max(0, iCollateralDamageValue - 100);
            iCollateralDamageValue *= iPossibleTargets;
            iCollateralDamageValue /= 5;
        }
    }

	if (getDomainType() == DOMAIN_AIR) 
	{
		iValue = 128 * (100 + currInterceptionProbability());
		if (m_pUnitInfo->getNukeRange() != -1)
		{
			iValue += 25000;
		}
		//iValue /= std::max(1, (1 + m_pUnitInfo->getProductionCost()));
		iValue /= m_pUnitInfo->getProductionCost() > 0 ? m_pUnitInfo->getProductionCost() : 180; // K-Mod
		iValue *= (maxHitPoints() - getDamage());
		iValue /= 100;
	} 
	else 
	{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      05/14/10                                jdog5000      */
/*                                                                                              */
/* General AI                                                                                   */
/************************************************************************************************/
/* 
// original bts code
		iValue  = 128 * (currEffectiveStr(pPlot, ((pPlot == NULL) ? NULL : this)));
		iValue *= (100 + iCollateralDamageValue);
		iValue /= (100 + cityDefenseModifier());
		iValue *= (100 + withdrawalProbability());	
		iValue /= std::max(1, (1 + m_pUnitInfo->getProductionCost()));
		iValue /= (10 + getExperience());
*/
		iValue  = 128 * (currEffectiveStr(pPlot, ((pPlot == NULL) ? NULL : this)));
		iValue *= (100 + iCollateralDamageValue);
		iValue /= (100 + cityDefenseModifier());
		iValue *= (100 + withdrawalProbability());
		iValue /= 100; // K-Mod

		// Experience and medics now better handled in LFB
		// MOD - START - Protect Valuable Units / Lead From Behind
		//if( !GC.getLFBEnable() )
		if( !GC.getGameINLINE().isOption(GAMEOPTION_PROTECT_VALUABLE_UNITS) )
		// MOD - END - Protect Valuable Units / Lead From Behind
		{
			iValue *= 10; // K-Mod
			iValue /= (10 + getExperience()); // K-Mod - moved from out of the if.
			iValue *= 10;
			// MOD - START - Negative Heal Rates
			//iValue /= (10 + getSameTileHeal() + getAdjacentTileHeal());
			iValue /= (10 + std::max(getSameTileHeal(), 0) + std::max(getAdjacentTileHeal(), 0));
			// MOD - END - Negative Heal Rates
		}

		// Value units which can't kill units later, also combat limits mean higher survival odds
		/* original bbai code
		if (combatLimit() < 100)
		{
			iValue *= 150;
			iValue /= 100;

			iValue *= 100;
			iValue /= std::max(1, combatLimit());
		} */
		// K-Mod. The above code is way too extreme.
		// I'm going to replace it with something more meaningful, and less severe.
		iValue *= 100 + 5 * (2 * firstStrikes() + chanceFirstStrikes()) / 2 + (immuneToFirstStrikes() ? 20 : 0) + (combatLimit() < 100 ? 20 : 0);
		iValue /= 100;
		// K-Mod end

		//iValue /= std::max(1, (1 + m_pUnitInfo->getProductionCost()));
		iValue /= m_pUnitInfo->getProductionCost() > 0 ? m_pUnitInfo->getProductionCost() : 180; // K-Mod
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
	}

	// From Lead From Behind by UncutDragon
	// MOD - START - Protect Valuable Units / Lead From Behind
	//if (GC.getLFBEnable())
	if (GC.getGameINLINE().isOption(GAMEOPTION_PROTECT_VALUABLE_UNITS))
	// MOD - END - Protect Valuable Units / Lead From Behind
	{
		// Reduce the value of sacrificing 'valuable' units - based on great general, limited, healer, experience
		/* bbai code
		iValue *= 100;
		int iRating = LFBgetRelativeValueRating();
		if (iRating > 0)
		{
			iValue /= (1 + 3*iRating);
		} */
		// K-Mod. cf. LFBgetValueAdjustedOdds
		iValue *= 1000;
		iValue /= std::max(1, 1000 + 1000 * LFBgetRelativeValueRating() * GC.getLFBAdjustNumerator() / GC.getLFBAdjustDenominator());
		// roughly speaking, the second part of the denominator is the odds adjustment from LFBgetValueAdjustedOdds.
		// It might be more natural to subtract it from the numerator, but then we can't guarantee a positive value.
		// K-Mod end
	}

	//return iValue;
	return std::min((long)MAX_INT, iValue); // K-Mod
}

// Protected Functions...

// K-Mod - test if we should declare war before moving to the target plot.
// (originally, DOW were made inside the unit movement mechanics. To me, that seems like a really dumb idea.)
bool CvUnitAI::AI_considerDOW(CvPlot* pPlot)
{
	CvTeamAI& kOurTeam = GET_TEAM(getTeam());
	TeamTypes ePlotTeam = pPlot->getTeam();

		// If we went to the trouble of preparing an actual naval invasion, we might as well go ahead and risk it unless the odds got too drastic in the meantime
		int iPowerRatioThreshold = (AI_getUnitAIType() == UNITAI_ASSAULT_SEA) ? 80 : 100;

	// Note: We might be a transport ship which ignores borders, but with escorts and cargo who don't ignore borders.
	// So, we should check that the whole group can enter the borders. (There are be faster ways to check, but this is good enough.)
	// If it's an amphibious landing, lets just assume that our cargo will need a DoW!
	if (!getGroup()->canEnterArea(ePlotTeam, pPlot->area(), true) || getGroup()->isAmphibPlot(pPlot))
	{
		if (ePlotTeam != NO_TEAM && kOurTeam.AI_isSneakAttackReady(ePlotTeam))
		{
			if (kOurTeam.getPower(false) >= GET_TEAM(ePlotTeam).getPower(false) * iPowerRatioThreshold / 100)
			// Let's not try sneak attacking someone who is stronger than us; this is likely suicidal - even if we're planning a war with them, let's actually carry out the plan!
			{
				// MOD - START - RI - Scaled War Muster
				// Don't let the first ready stack start a total war while the rest of the army is still being raised: hold
				// the declaration until our attack-city units on this landmass meet the muster target, for at most
				// WAR_MUSTER_MAX_HOLD_TURNS after the plan matured. Naval landings are not held. Movement never declares war,
				// so a held group still walks up to the border and the army gathers there.
				if (AI_getUnitAIType() != UNITAI_ASSAULT_SEA && !getGroup()->isAmphibPlot(pPlot) && pPlot->area() == area()
					&& kOurTeam.AI_getWarPlan(ePlotTeam) == WARPLAN_TOTAL
					&& kOurTeam.AI_getWarPlanStateCounter(ePlotTeam) < GC.getCachedINT(GD_WAR_MUSTER_MAX_HOLD_TURNS))
				{
					const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
					const int iMusterAttackers = kOwner.AI_warMusterAttackers(area(), false);
					const int iMusterTarget = kOwner.AI_warMusterTarget(area(), ePlotTeam);
					if (iMusterAttackers < iMusterTarget)
					{
						return false;
					}
				}
				// MOD - END - RI - Scaled War Muster
				if (kOurTeam.canDeclareWar(ePlotTeam))
				{
					if (gUnitLogLevel > 0) logBBAI("    %S declares war on %S with AI_considerDOW (%S - %S).", kOurTeam.getName().GetCString(), GET_TEAM(ePlotTeam).getName().GetCString(), getName(0).GetCString(), GC.getUnitAIInfo(AI_getUnitAIType()).getDescription());
					kOurTeam.declareWar(ePlotTeam, true, NO_WARPLAN);
					getPathFinder().Reset();
					return true;
				}
			}
			else
			{
				// The party is over, let's all pack up and go home
				getGroup()->AI_setMissionAI(NO_MISSIONAI, 0, 0);
			}
		}
	}
	return false;
}

// AI_considerPathDOW checks each plot on the path until the end of the turn.
// Sometimes the end plot is in friendly territory, but we need to declare war to actually get there.
// This situation is very rare, but unfortunately we have to check for it every time
// - because otherwise, when it happens, the AI will just get stuck.
bool CvUnitAI::AI_considerPathDOW(CvPlot* pPlot, int iFlags)
{
	PROFILE_FUNC();

	if (!(iFlags & MOVE_DECLARE_WAR))
		return false;

	if (!generatePath(pPlot, iFlags, true))
	{
		FAssertMsg(false, "AI_considerPathDOW didn't find a path.");
		return false;
	}

	bool bDOW = false;
	FAStarNode* pNode = getPathFinder().GetEndNode(); // TODO: rewrite so that GetEndNode isn't used.
	while (!bDOW && pNode)
	{
		// we need to check DOW even for moves several turns away - otherwise the actual move mission may fail to find a path.
		// however, I would consider it irresponsible to call this function for multi-move missions.
		// (note: amphibious landings may say 2 turns, even though it is really only 1...)
		FAssert(pNode->m_iData2 <= 1 || (pNode->m_iData2 == 2 && getGroup()->isAmphibPlot(GC.getMapINLINE().plotSorenINLINE(pNode->m_iX, pNode->m_iY))));
		bDOW = AI_considerDOW(GC.getMapINLINE().plotSorenINLINE(pNode->m_iX, pNode->m_iY));
		pNode = pNode->m_pParent;
	}

	return bDOW;
}
// K-Mod end

void CvUnitAI::AI_animalMove()
{
	PROFILE_FUNC();

	if (GC.getGameINLINE().getSorenRandNum(100, "Animal Attack") < GC.getHandicapInfo(GC.getGameINLINE().getHandicapType()).getAnimalAttackProb())
	{
		if (AI_anyAttack(1, 0))
		{
			return;
		}
	}

	if (AI_heal())
	{
		return;
	}

	if (AI_patrol())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}



// MOD - START - RI - Settler Barbarian Danger
// The danger test AI_settleMove flees on, for our settler group standing on pPlot. AI_found asks it about the plot a
// route would end this turn on, so a settler is never sent onto a plot it would flee from next turn: AI_settleMove
// used to send settlers one step out of a city towards a site, see them flee back the next turn, and repeat for good.
// Barbarian units in a barbarian city count only SETTLER_DANGER_BARB_CITY_UNIT_PERCENT when the city is adjacent and
// not at all when it is further away; a barbarian garrison guards its city and sorties only against adjacent targets.
bool CvUnitAI::AI_settlerWouldFlee(CvPlot* pPlot)
{
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	if (!kOwner.AI_getAnyPlotDanger(pPlot))
	{
		return false;
	}
	if (!getGroup()->canDefend())
	{
		return true;
	}
	int iAttack = kOwner.AI_localAttackStrength(pPlot, NO_TEAM, DOMAIN_LAND, 2, true, false, false,
		GC.getCachedINT(GD_SETTLER_DANGER_BARB_CITY_UNIT_PERCENT));
	return (100 * iAttack > 80 * getGroup()->AI_sumStrength(0));
}
// MOD - END - RI - Settler Barbarian Danger

void CvUnitAI::AI_settleMove()
{
	PROFILE_FUNC();

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE()); // K-Mod
	int iMoveFlags = MOVE_NO_ENEMY_TERRITORY; // K-Mod


	if (kOwner.getNumCities() == 0)
	{
		// RevDCM TODO: What makes sense for rebels here?
		if (canFound(plot()))
		{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      10/02/09                                jdog5000      */
/*                                                                                              */
/* AI logging                                                                                   */
/************************************************************************************************/
			if( gUnitLogLevel >= 2 )
			{
				logBBAI("    Settler founding in place due to no cities");
			}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

			getGroup()->pushMission(MISSION_FOUND);
			return;
		}
	}

	/* original bts code
	int iDanger = GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 3);
	
	if (iDanger > 0)
	{
		if ((plot()->getOwnerINLINE() == getOwnerINLINE()) || (iDanger > 2)) */
	// K-Mod
	if (kOwner.AI_getAnyPlotDanger(plot()))
	{
		//int iOurDefence = getGroup()->AI_sumStrength(0); // not counting defensive bonuses
		//int iEnemyAttack = kOwner.AI_localAttackStrength(plot(), NO_TEAM, getDomainType(), 2, true);

		// MOD - START - RI - Settler Barbarian Danger
		//if (!getGroup()->canDefend()
		//	|| 100 * kOwner.AI_localAttackStrength(plot(), NO_TEAM) > 80 * getGroup()->AI_sumStrength(0))
		if (AI_settlerWouldFlee(plot()))
		// MOD - END - RI - Settler Barbarian Danger
	// K-Mod end
		{
			// flee
			joinGroup(NULL);
			if (AI_retreatToCity())
			{
				return;
			}
			/* original bts code
			if (AI_safety())
			{
				return;
			}
			getGroup()->pushMission(MISSION_SKIP); */
			// fallthrough. There might be something useful we can do. eg. AI_handleStranded!
		}
	}

	int iAreaBestFoundValue = 0;
	int iOtherBestFoundValue = 0;

	for (int iI = 0; iI < kOwner.AI_getNumCitySites(); iI++)
	{
		CvPlot* pCitySitePlot = kOwner.AI_getCitySite(iI);
		/* original bts code
		if (pCitySitePlot->getArea() == getArea()) */
		// UNOFFICIAL_PATCH: Only count city sites we can get to
		if ((pCitySitePlot->getArea() == getArea() || canMoveAllTerrain()) && generatePath(pCitySitePlot, iMoveFlags, true))
		// U_P end
		{
			// MOD - START - RI - Island Foothold AI
			// The same rules as for overseas sites (below) apply to sites we can walk to. Holding one
			// colony on a barbarian-infested landmass does not make its other sites safe, and without
			// this a settler produced in (or shipped to) that first colony would stroll out to found
			// among the barbarians with whatever escort happened to be grouped with it.
			
			if (AI_ISLAND_FOOTHOLD_ENABLE > 0
				&& (kOwner.AI_isFootholdConquestOnly(pCitySitePlot->area())
					|| (kOwner.AI_neededFootholdDefenders(pCitySitePlot->area()) > AI_FOOTHOLD_STAGE_THRESHOLD
						&& !kOwner.AI_isFootholdReady(pCitySitePlot, getGroup()->getNumUnits() - 1))))
			{
				continue;
			}
			// MOD - END - RI - Island Foothold AI

			if (plot() == pCitySitePlot)
			{
				if (canFound(plot()))
				{
					if( gUnitLogLevel >= 2 )
					{
						logBBAI("    Settler founding in place since it's at a city site %d, %d", getX_INLINE(), getY_INLINE());
					}

					getGroup()->pushMission(MISSION_FOUND);
					return;					
				}
			}
			// K-Mod. If we are already heading to this site, then keep going. (disabled. This is no longer required - I hope.)
			/*else
			{
				CvPlot* pMissionPlot = getGroup()->AI_getMissionAIPlot();
				if (pMissionPlot == pCitySitePlot && getGroup()->AI_getMissionAIType() == MISSIONAI_FOUND)
				{
					// safety check. (cf. conditions in AI_found)
					if (getGroup()->canDefend() || kOwner.AI_plotTargetMissionAIs(pMissionPlot, MISSIONAI_GUARD_CITY) > 0)
					{
						if( gUnitLogLevel >= 2 )
						{
							logBBAI("    Settler continuing mission to %d, %d", pCitySitePlot->getX_INLINE(), pCitySitePlot->getY_INLINE());
						}
						CvPlot* pEndTurnPlot = getPathEndTurnPlot();
						getGroup()->pushMission(MISSION_MOVE_TO, pEndTurnPlot->getX(), pEndTurnPlot->getY(), MOVE_SAFE_TERRITORY, false, false, MISSIONAI_FOUND, pCitySitePlot);
						return;
					}
				}
			}*/
			// K-Mod end
			iAreaBestFoundValue = std::max(iAreaBestFoundValue, pCitySitePlot->getFoundValue(getOwnerINLINE()));

		}
		else
		{
			// MOD - START - RI - Island Foothold AI
			// Skip sites we cannot act on yet, rather than holding the settler for them: either the
			// landmass is one we should be taking a barbarian city on instead of founding beside them,
			// or it needs more escorts than one convoy can carry and they have not been staged yet.
			// Such sites tend to score highest overseas (AI_foundValue_bulk favours a landmass held
			// only by barbarians), so waiting on one would idle every settler and leave ordinary sites
			// unclaimed. Once the landmass is broken open or the escorts are staged, it re-enters the
			// running normally.
			
			if (AI_ISLAND_FOOTHOLD_ENABLE > 0
				&& (kOwner.AI_isFootholdConquestOnly(pCitySitePlot->area())
					|| (kOwner.AI_neededFootholdDefenders(pCitySitePlot->area()) > AI_FOOTHOLD_STAGE_THRESHOLD
						&& !kOwner.AI_isFootholdReady(pCitySitePlot, getGroup()->getNumUnits() - 1))))
			{
				continue;
			}
			// MOD - END - RI - Island Foothold AI
			iOtherBestFoundValue = std::max(iOtherBestFoundValue, pCitySitePlot->getFoundValue(getOwnerINLINE()));
		}
	}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      01/16/09                                jdog5000      */
/*                                                                                              */
/* Gold AI                                                                                      */
/************************************************************************************************/
	// No new settling of colonies when AI is in financial trouble
	if( plot()->isCity() && (plot()->getOwnerINLINE() == getOwnerINLINE()) )
	{
		if( kOwner.AI_isFinancialTrouble() )
		{
			iOtherBestFoundValue = 0;
		}
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

	if ((iAreaBestFoundValue == 0) && (iOtherBestFoundValue == 0))
	{
		if ((GC.getGame().getGameTurn() - getGameTurnCreated()) > 20)
		{
			if (NULL != getTransportUnit())
			{
				getTransportUnit()->unloadAll();
			}

			if (NULL == getTransportUnit())
			{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      11/30/08                                jdog5000      */
/*                                                                                              */
/* Unit AI                                                                                      */
/************************************************************************************************/
/* original bts code
				//may seem wasteful, but settlers confuse the AI.
				scrap();
				return;
*/
				if( kOwner.AI_unitTargetMissionAIs(getGroup()->getHeadUnit(), MISSIONAI_PICKUP) == 0 )
				{
					//may seem wasteful, but settlers confuse the AI.
					scrap();
					return;
				}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
			}
		}
	}

	if ((iOtherBestFoundValue * 100) > (iAreaBestFoundValue * 110))
	{
		if (plot()->getOwnerINLINE() == getOwnerINLINE())
		{
			if (AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, NO_UNITAI, -1, -1, -1, 0, iMoveFlags))
			{
				return;
			}

		}
	}

	/* original bts code
	if ((iAreaBestFoundValue > 0) && plot()->isBestAdjacentFound(getOwnerINLINE()))
	{
		if (canFound(plot()))
		{
			if( gUnitLogLevel >= 2 )
			{
				logBBAI("    Settler founding in place due to best adjacent found");
			}
			getGroup()->pushMission(MISSION_FOUND);
			return;
		}
	} */ // disabled by K-Mod. We go to a lot of trouble to pick good city sites. Don't let this mess it up for us!

	/* original bts code
	if (!GC.getGameINLINE().isOption(GAMEOPTION_ALWAYS_PEACE) && !GC.getGameINLINE().isOption(GAMEOPTION_AGGRESSIVE_AI) && !getGroup()->canDefend())
	{
		if (AI_retreatToCity())
		{
			return;
		}
	} */ // disabled by K-Mod. Let them risk moving an undefended settler.. there are other checks in place to help them.

	if (plot()->isCity() && (plot()->getOwnerINLINE() == getOwnerINLINE()))
	{
		if (kOwner.AI_getAnyPlotDanger(plot())
			&& (GC.getGameINLINE().getMaxCityElimination() > 0))
		{
			if (getGroup()->getNumUnits() < 3)
			{
				getGroup()->pushMission(MISSION_SKIP);
				return;
			}
		}
	}

	if (iAreaBestFoundValue > 0)
	{
		if (AI_found(iMoveFlags))
		{
			return;
		}
	}


	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		if (AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, NO_UNITAI, -1, -1, -1, 0, iMoveFlags))
		{
			return;
		}

		// BBAI TODO: Go to a good city (like one with a transport) ...
	}

	// K-Mod: sometimes an unescorted settlers will join up with an escort mid-mission..
	{
		int iLoop;
		for (CvSelectionGroup* pLoopSelectionGroup = kOwner.firstSelectionGroup(&iLoop); pLoopSelectionGroup; pLoopSelectionGroup = kOwner.nextSelectionGroup(&iLoop))
		{
			if (pLoopSelectionGroup != getGroup())
			{
				if (pLoopSelectionGroup->AI_getMissionAIUnit() == this && pLoopSelectionGroup->AI_getMissionAIType() == MISSIONAI_GROUP)
				{
					int iPathTurns = MAX_INT;

					generatePath(pLoopSelectionGroup->plot(), iMoveFlags, true, &iPathTurns, 2);
					if (iPathTurns <= 2)
					{
						CvPlot* pEndTurnPlot = getPathEndTurnPlot();
						if (atPlot(pEndTurnPlot))
						{
							//getGroup()->pushMission(MISSION_SKIP, 0, 0, 0, false, false, MISSIONAI_GROUP, pEndTurnPlot);
							pLoopSelectionGroup->mergeIntoGroup(getGroup());
							FAssert(getGroup()->getNumUnits() > 1);
							FAssert(getGroup()->getHeadUnitAI() == UNITAI_SETTLE);
						}
						else
						{
							// if we were on our way to a site, keep the current mission plot.
							if (getGroup()->AI_getMissionAIType() == MISSIONAI_FOUND && getGroup()->AI_getMissionAIPlot() != NULL)
							{
								getGroup()->pushMission(MISSION_MOVE_TO, pEndTurnPlot->getX_INLINE(), pEndTurnPlot->getY_INLINE(), iMoveFlags, false, false, MISSIONAI_FOUND, getGroup()->AI_getMissionAIPlot());
							}
							else
							{
								getGroup()->pushMission(MISSION_MOVE_TO, pEndTurnPlot->getX_INLINE(), pEndTurnPlot->getY_INLINE(), iMoveFlags, false, false, MISSIONAI_GROUP, 0, pLoopSelectionGroup->getHeadUnit());
							}
						}
						return;
					}
				}
			}
		}
	}
	// K-Mod end

	if (AI_retreatToCity())
	{
		return;
	}

	// K-Mod
	if (AI_handleStranded())
		return;
	// K-Mod end

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_workerMove()
{
	PROFILE_FUNC();
	
	CvCity* pCity;
	bool bCanRoute;
	bool bNextCity;

	bCanRoute = canBuildRoute();
	bNextCity = false;

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());

	// XXX could be trouble...
	if (plot()->getOwnerINLINE() != getOwnerINLINE())
	{
		if (AI_retreatToCity())
		{
			return;
		}
	}

	if (!isHuman())
	{
		if (plot()->getOwnerINLINE() == getOwnerINLINE())
		{
			if (AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, UNITAI_SETTLE, 2, -1, -1, 0, MOVE_SAFE_TERRITORY))
			{
				return;
			}
		}
	}

    if (!(getGroup()->canDefend()))
	{
		if (kOwner.AI_isPlotThreatened(plot(), 2))
		{
			if (m_pUnitInfo->getBaseHurry() > 0) // XXX if it's too dangerous outside to have slaves work improvements, use them to rush buildings
			{
				if (AI_greatPersonMove())
				{
					return;
				}
			}
			
			if (AI_retreatToCity()) // XXX maybe not do this??? could be working productively somewhere else...
			{
				return;
			}
		}
	}

	if (bCanRoute)
	{
		if (plot()->getOwnerINLINE() == getOwnerINLINE()) // XXX team???
		{
			BonusTypes eNonObsoleteBonus = plot()->getNonObsoleteBonusType(getTeam());
			if (NO_BONUS != eNonObsoleteBonus)
			{
				if (!(plot()->isConnectedToCapital()))
				{
					ImprovementTypes eImprovement = plot()->getImprovementType();
					//if (NO_IMPROVEMENT != eImprovement && GC.getImprovementInfo(eImprovement).isImprovementBonusTrade(eNonObsoleteBonus))
					if (kOwner.doesImprovementConnectBonus(eImprovement, eNonObsoleteBonus))
					{
						if (AI_connectPlot(plot()))
						{
							return;
						}
					}
				}
			}
		}
	}
	
	/*CvPlot* pBestBonusPlot = NULL;
	BuildTypes eBestBonusBuild = NO_BUILD;
	int iBestBonusValue = 0; 

    if (AI_improveBonus(25, &pBestBonusPlot, &eBestBonusBuild, &iBestBonusValue)) */
	if (AI_improveBonus()) // K-Mod
	{
		return;
	}

	if (bCanRoute && !isBarbarian())
	{
		if (AI_connectCity())
		{
			return;
		}
	}

	pCity = NULL;

	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		pCity = plot()->getPlotCity();
		if (pCity == NULL)
		{
			pCity = plot()->getWorkingCity();
		}
	}
	
	
//	if (pCity != NULL)
//	{
//		bool bMoreBuilds = false;
//		for (iI = 0; iI < NUM_CITY_PLOTS; iI++)
//		{
//			CvPlot* pLoopPlot = plotCity(getX_INLINE(), getY_INLINE(), iI);
//			if ((iI != CITY_HOME_PLOT) && (pLoopPlot != NULL))
//			{
//				if (pLoopPlot->getWorkingCity() == pCity)
//				{
//					if (pLoopPlot->isBeingWorked())
//					{
//						if (pLoopPlot->getImprovementType() == NO_IMPROVEMENT)
//						{
//							if (pCity->AI_getBestBuildValue(iI) > 0)
//							{
//								ImprovementTypes eImprovement;
//								eImprovement = (ImprovementTypes)GC.getBuildInfo((BuildTypes)pCity->AI_getBestBuild(iI)).getImprovement();
//								if (eImprovement != NO_IMPROVEMENT)
//								{
//									bMoreBuilds = true;
//									break;
//								}
//							}
//						}
//					}
//				}
//			}
//		}
//		
//		if (bMoreBuilds)
//		{
//			if (AI_improveCity(pCity))
//			{
//				return;
//			}
//		}
//	}
	if (pCity != NULL)
	{
		/* original bts code (is it just me, or did they get this backwards?)
		if ((pCity->AI_getWorkersNeeded() > 0) && (plot()->isCity() || (pCity->AI_getWorkersNeeded() < ((1 + pCity->AI_getWorkersHave() * 2) / 3)))) */
		// K-Mod. Note: this worker is currently at pCity, and so we're probably counted in AI_getWorkersHave.
		if (pCity->AI_getWorkersNeeded() > 0 && (plot()->isCity() || pCity->AI_getWorkersHave()-1 <= (1 + pCity->AI_getWorkersNeeded() * 2) / 3))
		// K-Mod end
		{
			if (AI_improveCity(pCity))
			{
				return;
			}
		}
	}

	/* original bts code
	if (AI_improveLocalPlot(2, pCity))
	{
		return;		
	} */ // Moved by K-Mod

	bool bBuildFort = false;

	if (GC.getGame().getSorenRandNum(5, "AI Worker build Fort with Priority"))
	{
		// MOD - START - Multiple City Water Areas
		//bool bCanal = ((100 * area()->getNumCities()) / std::max(1, GC.getGame().getNumCities()) < 85);
		//bool bCanal = false; // K-Mod. The current AI for canals doesn't work anyway; so lets skip it to save time.
		bool bCanal = ((100 * area()->getNumCities()) / std::max(1, GC.getGame().getNumCities()) < 85);
		// MOD - END - Multiple City Water Areas
		bool bAirbase = false;
		bAirbase = (kOwner.AI_totalUnitAIs(UNITAI_PARADROP) || kOwner.AI_totalUnitAIs(UNITAI_ATTACK_AIR) || kOwner.AI_totalUnitAIs(UNITAI_MISSILE_AIR));
		
		if (bCanal || bAirbase)
		{
			if (AI_fortTerritory(bCanal, bAirbase))
			{
				return;
			}
		}
		bBuildFort = true;
	}


	if (bCanRoute && isBarbarian())
	{
		if (AI_connectCity())
		{
			return;
		}
	}

	if ((pCity == NULL) || (pCity->AI_getWorkersNeeded() == 0) || ((pCity->AI_getWorkersHave() > (pCity->AI_getWorkersNeeded() + 1))))
	{
		/* if ((pBestBonusPlot != NULL) && (iBestBonusValue >= 15))
		{
			if (AI_improvePlot(pBestBonusPlot, eBestBonusBuild))
			{
				return;
			}
		} */ // disabled by K-Mod. (this did nothing - ever - because of a bug.)

//		if (pCity == NULL)
//		{
//			pCity = GC.getMapINLINE().findCity(getX_INLINE(), getY_INLINE(), getOwnerINLINE()); // XXX do team???
//		}

		if (AI_nextCityToImprove(pCity))
		{
			return;
		}

		bNextCity = true;
	}

	/* if (pBestBonusPlot != NULL)
	{
		if (AI_improvePlot(pBestBonusPlot, eBestBonusBuild))
		{
			return;
		}
	} */ // K-Mod

	if (pCity != NULL)
	{
		if (AI_improveCity(pCity))
		{
			return;
		}
	}
	// K-Mod. (moved from higher up)
	if (AI_improveLocalPlot(2, pCity))
		return;
	//

	if (!bNextCity)
	{
		if (AI_nextCityToImprove(pCity))
		{
			return;
		}
	}

	// MOD - START - RI - Improvement Adjacency Yields
	if (pCity != NULL && AI_improveCityFringe(pCity))
	{
		return;
	}
	// MOD - END - RI - Improvement Adjacency Yields

	if (bCanRoute)
	{
		if (AI_routeTerritory(true))
		{
			return;
		}

		if (AI_connectBonus(false))
		{
			return;
		}

		if (AI_routeCity())
		{
			return;
		}
	}

	if (AI_irrigateTerritory())
	{
		return;
	}

	if (!bBuildFort)
	{
		// MOD - START - Multiple City Water Areas
		//bool bCanal = ((100 * area()->getNumCities()) / std::max(1, GC.getGame().getNumCities()) < 85);
		//bool bCanal = false; // K-Mod. The current AI for canals doesn't work anyway; so lets skip it to save time.
		bool bCanal = ((100 * area()->getNumCities()) / std::max(1, GC.getGame().getNumCities()) < 85);
		// MOD - END - Multiple City Water Areas
		bool bAirbase = false;
		bAirbase = (kOwner.AI_totalUnitAIs(UNITAI_PARADROP) || kOwner.AI_totalUnitAIs(UNITAI_ATTACK_AIR) || kOwner.AI_totalUnitAIs(UNITAI_MISSILE_AIR));
		
		if (bCanal || bAirbase)
		{
			if (AI_fortTerritory(bCanal, bAirbase))
			{
				return;
			}
		}
	}

	if (m_pUnitInfo->getBaseHurry() > 0) // XXX before building routes everywhere with slaves check if there are buildings we can rush
	{
		if (AI_greatPersonMove())
		{
			return;
		}
	}

	// MOD - START - RI - Worker Road Restraint
	// Filler roads moved to the very end (after airlift, boat loading and surplus-worker scrapping)
	/*if (bCanRoute)
	{
		if (AI_routeTerritory())
		{
			return;
		}
	}*/
	// MOD - END - RI - Worker Road Restraint

	if (!isHuman() || (isAutomated() && GET_TEAM(getTeam()).getAtWarCount(true) == 0))
	{
		if (!isHuman() || (getGameTurnCreated() < GC.getGame().getGameTurn()))
		{
			if (AI_nextCityToImproveAirlift())
			{
				return;
			}
		}
		if (!isHuman())
		{
			// MOD - START - RI - Settler Berth
			// A settler waiting here has first claim on the boats. Workers act before it in the unit order, so
			// without this they fill the empty galley each turn, the galley throws them off again to make room
			// (AI_settlerSeaMove's "dump them if a settler is available"), and by then the settler has already
			// moved: on a cargo-2 hull that loop never ends. Same test the transport itself uses.
			bool bSettlerWaiting = (plot()->plotCount(PUF_isAvailableUnitAITypeGroupie, UNITAI_SETTLE, -1, getOwnerINLINE(), NO_TEAM, PUF_isFiniteRange) > 0);
			// MOD - END - RI - Settler Berth
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      01/14/09                                jdog5000      */
/*                                                                                              */
/* Worker AI                                                                                    */
/************************************************************************************************/
/*
			if (AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, NO_UNITAI, -1, -1, -1, -1, MOVE_SAFE_TERRITORY))
			{
				return;
			}
*/
			// Fill up boats which already have workers
			if (!bSettlerWaiting && AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, UNITAI_WORKER, -1, -1, -1, -1, MOVE_SAFE_TERRITORY)) // RI - Settler Berth
			{
				return;
			}

			// Avoid filling a galley which has just a settler in it, reduce chances for other ships
			if (!bSettlerWaiting && AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, NO_UNITAI, -1, 2, -1, -1, MOVE_SAFE_TERRITORY)) // RI - Settler Berth
			{
				return;
			}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
		}
	}

	if (AI_improveLocalPlot(3, NULL))
	{
		return;
	}

	if (!(isHuman()) && (AI_getUnitAIType() == UNITAI_WORKER))
	{			
		/*if (GC.getGameINLINE().getElapsedGameTurns() > 10)
		{
			if (GET_PLAYER(getOwnerINLINE()).AI_totalUnitAIs(UNITAI_WORKER) > GET_PLAYER(getOwnerINLINE()).getNumCities()) */

		// K-Mod
		if (GC.getGameINLINE().getElapsedGameTurns() > GC.getGameSpeedInfo(GC.getGameINLINE().getGameSpeedType()).getResearchPercent()/6)
		{
			if (kOwner.AI_totalUnitAIs(UNITAI_WORKER) > std::max(GC.getWorldInfo(GC.getMapINLINE().getWorldSize()).getTargetNumCities(), kOwner.getNumCities()*3/2) &&
				area()->getNumAIUnits(getOwnerINLINE(), UNITAI_WORKER) > kOwner.AI_neededWorkers(area())*3/2)
		// K-Mod end
			{
				if (kOwner.calculateUnitCost() > 0)
				{
					scrap();
					return;
				}
			}
		}
	}

	// MOD - START - RI - Worker Road Restraint
	if (bCanRoute)
	{
		if (AI_routeTerritory())
		{
			return;
		}
	}
	// MOD - END - RI - Worker Road Restraint

	if (AI_retreatToCity(false, true))
	{
		return;
	}

	/*if (AI_retreatToCity())
	{
		return;
	}*/ // disabled by K-Mod (redundant)

	// K-Mod
	if (AI_handleStranded())
		return;
	// K-Mod end

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_barbAttackMove()
{
	PROFILE_FUNC();

	// MOD - START - RI - Barbarian Stack Dispersal
	if (AI_barbDisperseStack())
	{
		return;
	}
	// MOD - END - RI - Barbarian Stack Dispersal

	if (AI_guardCity(false, true, 1))
	{
		return;
	}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      05/15/10                                jdog5000      */
/*                                                                                              */
/* Barbarian AI                                                                                 */
/************************************************************************************************/
	if (plot()->isGoody())
	{
		if (AI_anyAttack(1, 90))
		{
			return;
		}

		if (plot()->plotCount(PUF_isUnitAIType, UNITAI_ATTACK, -1, getOwnerINLINE()) == 1 && getGroup()->getNumUnits() == 1)
		{
			getGroup()->pushMission(MISSION_SKIP);
			return;
		}
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/	

	if (GC.getGameINLINE().getSorenRandNum(2, "AI Barb") == 0)
	{
		if (AI_pillageRange(1))
		{
			return;
		}
	}

	if (AI_anyAttack(1, 20))
	{
		return;
	}	

	if (GC.getGameINLINE().isOption(GAMEOPTION_RAGING_BARBARIANS))
	{
		if (AI_pillageRange(4))
		{
			return;
		}

		if (AI_cityAttack(3, 10))
		{
			return;
		}

		if (area()->getAreaAIType(getTeam()) == AREAAI_OFFENSIVE)
		{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      05/15/10                                jdog5000      */
/*                                                                                              */
/* Barbarian AI                                                                                 */
/************************************************************************************************/
			if (AI_groupMergeRange(UNITAI_ATTACK, 1, true, true, true))
			{
				return;
			}

			if (AI_groupMergeRange(UNITAI_ATTACK_CITY, 3, true, true, true))
			{
				return;
			}

			if (AI_goToTargetCity(MOVE_ATTACK_STACK, 12))
			{
				return;
			}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/	
		}
	}
	else if (GC.getGameINLINE().getNumCivCities() > (GC.getGameINLINE().countCivPlayersAlive() * 3))
	{
		if (AI_cityAttack(1, 15))
		{
			return;
		}

		if (AI_pillageRange(3))
		{
			return;
		}

		if (AI_cityAttack(2, 10))
		{
			return;
		}

		if (area()->getAreaAIType(getTeam()) == AREAAI_OFFENSIVE)
		{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      05/15/10                                jdog5000      */
/*                                                                                              */
/* Barbarian AI                                                                                 */
/************************************************************************************************/
			if (AI_groupMergeRange(UNITAI_ATTACK, 1, true, true, true))
			{
				return;
			}

			if (AI_groupMergeRange(UNITAI_ATTACK_CITY, 3, true, true, true))
			{
				return;
			}

			if (AI_goToTargetCity(MOVE_ATTACK_STACK, 12))
			{
				return;
			}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/	
		}
	}
	else if (GC.getGameINLINE().getNumCivCities() > (GC.getGameINLINE().countCivPlayersAlive() * 2))
	{
		if (AI_pillageRange(2))
		{
			return;
		}

		if (AI_cityAttack(1, 10))
		{
			return;
		}
	}
	
	if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, NO_UNITAI, -1, -1, -1, -1, MOVE_SAFE_TERRITORY, 1))
	{
		return;
	}

	if (AI_heal())
	{
		return;
	}

	if (AI_guardCity(false, true, 2))
	{
		return;
	}

	if (AI_patrol())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}

// This function has been heavily edited by K-Mod
void CvUnitAI::AI_attackMove()
{
	PROFILE_FUNC();
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE()); // K-Mod

	bool bDanger = (kOwner.AI_getAnyPlotDanger(plot(), 3));
	bool bLandWar = kOwner.AI_isLandWar(area()); // K-Mod

	// K-Mod note. We'll split the group up later if we need to. (bbai group splitting code deleted.)
	FAssert(getGroup()->countNumUnitAIType(UNITAI_ATTACK_CITY) == 0); // K-Mod. (I'm pretty sure this can't happen.)

	// Attack choking units
	// K-Mod (bbai code deleted)
	if (plot()->getTeam() == getTeam() && (bDanger || area()->getAreaAIType(getTeam()) != AREAAI_NEUTRAL))
	{
		if (bDanger && plot()->isCity())
		{
			if (AI_rangeAttack())
				return;		
			
			if (AI_leaveAttack(2, 55, 105))
				return;
		}
		else
		{
			if (AI_defendTeritory(70, 0, 2, true))
				return;
		}
	}
	// K-Mod end

	{
		PROFILE("CvUnitAI::AI_attackMove() 1");

		// Guard a city we're in if it needs it
		if (AI_guardCity(true))
		{
			return;
		}

		/* if( !(plot()->isOwned()) )
		{
			// Group with settler after naval drop
			if( AI_groupMergeRange(UNITAI_SETTLE, 2, true, false, false) )
			{
				return;
			}
		} */ // disabled by K-Mod. This is redundant.

		if( !(plot()->isOwned()) || (plot()->getOwnerINLINE() == getOwnerINLINE()) )
		{
			if( area()->getCitiesPerPlayer(getOwnerINLINE()) > kOwner.AI_totalAreaUnitAIs(area(), UNITAI_CITY_DEFENSE) )
			{
				// Defend colonies in new world
				//if (AI_guardCity(true, true, 3))
				if (getGroup()->getNumUnits() == 1 ? AI_guardCityMinDefender(true) : AI_guardCity(true, true, 3)) // K-Mod
				{
					return;
				}
			}
		}

		if (AI_heal(30, 1))
		{
			return;
		}
		
		/* original bts code (with omniGroup subbed in.)
		if (!bDanger)
		{
			//if (AI_group(UNITAI_SETTLE, 1, -1, -1, false, false, false, 3, true))
			if (AI_omniGroup(UNITAI_SETTLE, 1, -1, false, 0, 3, true, false))
			{
				return;
			}

			//if (AI_group(UNITAI_SETTLE, 2, -1, -1, false, false, false, 3, true))
			if (AI_omniGroup(UNITAI_SETTLE, 2, -1, false, 0, 3, false, false))
			{
				return;
			}
		} */
		// K-Mod
		if (AI_omniGroup(UNITAI_SETTLE, 2, -1, false, 0, 3, false, false, false, false, false))
			return;
		// K-Mod end

		if (AI_guardCityAirlift())
		{
			return;
		}

		if (AI_guardCity(false, true, 1))
		{
			return;
		}

		//join any city attacks in progress
		/* original bts code
		if (plot()->isOwned() && plot()->getOwnerINLINE() != getOwnerINLINE())
		{
			if (AI_groupMergeRange(UNITAI_ATTACK_CITY, 1, true, true))
			{
				return;
			}
		} */
		// K-Mod
		if (isEnemy(plot()->getTeam()))
		{
			if (AI_omniGroup(UNITAI_ATTACK_CITY, -1, -1, true, 0, 2, true, false))
			{
				return;
			}
		}
		// K-Mod end
		
		AreaAITypes eAreaAIType = area()->getAreaAIType(getTeam());
        if (plot()->isCity())
        {
            if (plot()->getOwnerINLINE() == getOwnerINLINE())
            {
                if ((eAreaAIType == AREAAI_ASSAULT) || (eAreaAIType == AREAAI_ASSAULT_ASSIST))
                {
                    if (AI_offensiveAirlift())
                    {
                        return;
                    }
                }
            }
        }
		
		if (bDanger)
		{
			// K-Mod
			if (getGroup()->getNumUnits() > 1 && AI_stackVsStack(3, 110, 65, 0))
				return;
			// K-Mod end

			/* original bts code
			if (AI_cityAttack(1, 55))
			{
				return;
			}

			if (AI_anyAttack(1, 65))
			{
				return;
			} */

			if (collateralDamage() > 0)
			{
				if (AI_anyAttack(1, 45, 0, 3))
				{
					return;
				}
			}
		}
		// K-Mod (moved from below, and replacing the disabled stuff above)
		if (AI_anyAttack(1, 70))
		{
			return;
		}
		// K-Mod end

		if (!noDefensiveBonus())
		{
			if (AI_guardCity(false, false))
			{
				return;
			}
		}

		if (!bDanger)
		{
			if (plot()->getOwnerINLINE() == getOwnerINLINE())
			{
				bool bAssault = ((eAreaAIType == AREAAI_ASSAULT) || (eAreaAIType == AREAAI_ASSAULT_MASSING) || (eAreaAIType == AREAAI_ASSAULT_ASSIST));
				if ( bAssault )
				{
					if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, UNITAI_ATTACK_CITY, -1, -1, -1, -1, MOVE_SAFE_TERRITORY, 4))
					{
						return;
					}		
				}

				if (AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, UNITAI_SETTLE, -1, -1, -1, 1, MOVE_SAFE_TERRITORY, 3))
				{
					return;
				}

				//bool bLandWar = ((eAreaAIType == AREAAI_OFFENSIVE) || (eAreaAIType == AREAAI_DEFENSIVE) || (eAreaAIType == AREAAI_MASSING));
				if (!bLandWar)
				{
					// Fill transports before starting new one, but not just full of our unit ai
					if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, NO_UNITAI, 1, -1, -1, 1, MOVE_SAFE_TERRITORY, 4))
					{
						return;
					}

					// Pick new transport which has space for other unit ai types to join
					if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, NO_UNITAI, -1, 2, -1, -1, MOVE_SAFE_TERRITORY, 4))
					{
						return;
					}
				}

				if (kOwner.AI_unitTargetMissionAIs(this, MISSIONAI_GROUP) > 0)
				{
					getGroup()->pushMission(MISSION_SKIP);
					return;
				}
			}
		}

		// Allow larger groups if outside territory
		if( getGroup()->getNumUnits() < 3 )
		{
			if( plot()->isOwned() && GET_TEAM(getTeam()).isAtWar(plot()->getTeam()) )
			{
				//if (AI_groupMergeRange(UNITAI_ATTACK, 1, true, true, true))
				if (AI_omniGroup(UNITAI_ATTACK, 3, -1, false, 0, 1, true, false, true, false, false))
				{
					return;
				}
			}
		}

		if (AI_goody(3))
		{
			return;
		}

		/* moved up
		if (AI_anyAttack(1, 70))
		{
			return;
		} */
	}

	{
		PROFILE("CvUnitAI::AI_attackMove() 2");

		if (bDanger)
		{
			// K-Mod. This block has been rewriten. (original code deleted)

			// slightly more reckless than last time
			if (getGroup()->getNumUnits() > 1 && AI_stackVsStack(3, 90, 40, 0))
				return;

			bool bAggressive = area()->getAreaAIType(getTeam()) != AREAAI_DEFENSIVE || getGroup()->getNumUnits() > 1 || plot()->getTeam() != getTeam();

			if (bAggressive && AI_pillageRange(1, 10))
				return;

			if (plot()->getTeam() == getTeam())
			{
				if (AI_defendTeritory(55, 0, 2, true))
				{
					return;
				}
			}
			else if (AI_anyAttack(1, 45))
			{
				return;
			}

			if (bAggressive && AI_pillageRange(3, 10))
			{
				return;
			}

			if (getGroup()->getNumUnits() < 4 && isEnemy(plot()->getTeam()))
			{
				if (AI_choke(1))
				{
					return;
				}
			}

			if (bAggressive && AI_anyAttack(3, 40))
				return;
		}

		if (!isEnemy(plot()->getTeam()))
		{
			if (AI_heal())
			{
				return;
			}
		}

		//if ((kOwner.AI_getNumAIUnits(UNITAI_CITY_DEFENSE) > 0) || (GET_TEAM(getTeam()).getAtWarCount(true) > 0))
		if (!plot()->isCity() || plot()->plotCount(PUF_isUnitAIType, UNITAI_CITY_DEFENSE, -1, getOwnerINLINE()) > 0) // K-Mod
		{
			// BBAI TODO: If we're fast, maybe shadow an attack city stack and pillage off of it

			bool bIgnoreFaster = false;
			if (kOwner.AI_isDoStrategy(AI_STRATEGY_LAND_BLITZ))
			{
				if (area()->getAreaAIType(getTeam()) != AREAAI_ASSAULT)
				{
					bIgnoreFaster = true;
				}
			}

			//if (AI_group(UNITAI_ATTACK_CITY, 1, 1, -1, bIgnoreFaster, true, true, 5))
			// K-Mod
			bool bAttackCity = bLandWar && (area()->getAreaAIType(getTeam()) == AREAAI_OFFENSIVE || (AI_getBirthmark() + GC.getGameINLINE().getGameTurn()/8)%5 <= 1);
			if (bAttackCity)
			{
				// strong merge strategy
				if (AI_omniGroup(UNITAI_ATTACK_CITY, -1, -1, true, 0, 5, true, getGroup()->getNumUnits() < 2, bIgnoreFaster, false, false))
					return;
			}
			else
			{
				// weak merge strategy
				if (AI_omniGroup(UNITAI_ATTACK_CITY, -1, 2, true, 0, 5, true, false, bIgnoreFaster, false, false))
					return;
			}
			// K-Mod end

			//if (AI_group(UNITAI_ATTACK, 1, 1, -1, true, true, false, 4))
			if (AI_omniGroup(UNITAI_ATTACK, 2, -1, false, 0, 4, true, true, true, true, false))
			{
				return;
			}
			
			// BBAI TODO: Need group to be fast, need to ignore slower groups
			//if (GET_PLAYER(getOwnerINLINE()).AI_isDoStrategy(AI_STRATEGY_FASTMOVERS))
			//{
			//	if (AI_group(UNITAI_ATTACK, /*iMaxGroup*/ 4, /*iMaxOwnUnitAI*/ 1, -1, true, false, false, /*iMaxPath*/ 3))
			//	{
			//		return;
			//	}
			//}

			//if (AI_group(UNITAI_ATTACK, 1, 1, -1, true, false, false, 1))
			if (AI_omniGroup(UNITAI_ATTACK, 1, 1, false, 0, 1, true, true, false, false, false))
			{
				return;
			}

			// K-Mod. If we're feeling aggressive, then try to get closer to the enemy.
			if (bAttackCity && getGroup()->getNumUnits() > 1)
			{
				// MOD - START - RI - City Attack Stack Composition: junk-pair probes accomplish nothing --
				// But only if we actually have something useful for the war effort
				// Incapable groups fall through to the defensive fallbacks below instead.
				if (countCapableCityAttackers(getGroup()) > 0)
				{
					AI_trimNonCapableCityAttackers();
					if (AI_goToTargetCity(0, 12))
						return;
				}
				// MOD - END - City Attack Stack Composition
			}
			// K-Mod end
		}

		/* original bts code
		if (area()->getAreaAIType(getTeam()) == AREAAI_OFFENSIVE)
		{
			if (getGroup()->getNumUnits() > 1)
			{
				//if (AI_targetCity())
				if (AI_goToTargetCity(0, 12))
				{
					return;
				}
			}
		} */ // disabled by K-Mod. (moved / changed)
		/* BBAI code
		else if( area()->getAreaAIType(getTeam()) != AREAAI_DEFENSIVE )
		{
			if (area()->getCitiesPerPlayer(BARBARIAN_PLAYER) > 0)
			{
				if (getGroup()->getNumUnits() >= GC.getHandicapInfo(GC.getGameINLINE().getHandicapType()).getBarbarianInitialDefenders())
				{
					if (AI_goToTargetBarbCity(10))
					{
						return;
					}
				}
			}
		} */ // disabled by K-Mod. attack groups are currently limited to 2 units anyway. This test will never pass.

		if (AI_guardCity(false, true, 3))
		{
			return;
		}

		if ((kOwner.getNumCities() > 1) && (getGroup()->getNumUnits() == 1))
		{
			if (area()->getAreaAIType(getTeam()) != AREAAI_DEFENSIVE)
			{
				if (area()->getNumUnrevealedTiles(getTeam()) > 0)
				{
					if (kOwner.AI_areaMissionAIs(area(), MISSIONAI_EXPLORE, getGroup()) < (kOwner.AI_neededExplorers(area()) + 1))
					{
						if (AI_exploreRange(3))
						{
							return;
						}

						if (AI_explore())
						{
							return;
						}
					}
				}
			}
		}

		//if (AI_protect(35, 5))
		if (AI_defendTeritory(45, 0, 7)) // K-Mod
		{
			return;
		}

		if (AI_offensiveAirlift())
		{
			return;
		}

		if (!bDanger && (area()->getAreaAIType(getTeam()) != AREAAI_DEFENSIVE))
		{
			if (plot()->getOwnerINLINE() == getOwnerINLINE())
			{
				if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, NO_UNITAI, 1, -1, -1, 1, MOVE_SAFE_TERRITORY, 4))
				{
					return;
				}

				if( (GET_TEAM(getTeam()).getAtWarCount(true) > 0) && !(getGroup()->isHasPathToAreaEnemyCity()) )
				{
					if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, NO_UNITAI, -1, -1, -1, -1, MOVE_SAFE_TERRITORY, 4))
					{
						return;
					}
				}
			}
		}

		// K-Mod
		if (getGroup()->getNumUnits() >= 4 && plot()->getTeam() == getTeam())
		{
			CvSelectionGroup *pSplitGroup, *pRemainderGroup = NULL;
			pSplitGroup = getGroup()->splitGroup(2, 0, &pRemainderGroup);
			if (pSplitGroup)
				pSplitGroup->pushMission(MISSION_SKIP);
			if (pRemainderGroup)
			{
				if (pRemainderGroup->AI_isForceSeparate())
					pRemainderGroup->AI_separate();
				else
					pRemainderGroup->pushMission(MISSION_SKIP);
			}
			return;
		}
		// K-Mod end

		if (AI_defend())
		{
			return;
		}

		if (AI_travelToUpgradeCity())
		{
			return;
		}

		// K-Mod
		if (AI_handleStranded())
			return;
		// K-Mod end

		/* if( !bDanger && !isHuman() && plot()->isCoastalLand() && kOwner.AI_unitTargetMissionAIs(this, MISSIONAI_PICKUP) > 0 )
		{
			// If no other desireable actions, wait for pickup
			getGroup()->pushMission(MISSION_SKIP);
			return;
		} */ // disabled by K-Mod. We don't need this.

		if (AI_patrol())
		{
			return;
		}

		if (AI_retreatToCity())
		{
			return;
		}

		if (AI_safety())
		{
			return;
		}
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_paratrooperMove()
{
	PROFILE_FUNC();

	bool bHostile = (plot()->isOwned() && isPotentialEnemy(plot()->getTeam()));
	if (!bHostile)
	{
		if (AI_guardCity(true))
		{
			return;
		}
		
		if (plot()->getTeam() == getTeam())
		{
			if (plot()->isCity())
			{
				if (AI_heal(30, 1))
				{
					return;
				}
			}
			
			//AreaAITypes eAreaAIType = area()->getAreaAIType(getTeam());
			//bool bLandWar = ((eAreaAIType == AREAAI_OFFENSIVE) || (eAreaAIType == AREAAI_DEFENSIVE) || (eAreaAIType == AREAAI_MASSING));		
			bool bLandWar = GET_PLAYER(getOwnerINLINE()).AI_isLandWar(area()); // K-Mod
			if (!bLandWar)
			{
				if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, NO_UNITAI, -1, -1, -1, 0, MOVE_SAFE_TERRITORY, 4))
				{
					return;
				}
			}
		}

		if (AI_guardCity(false, true, 1))
		{
			return;
		}
	}

	if (AI_cityAttack(1, 45))
	{
		return;
	}
	
	if (AI_anyAttack(1, 55))
	{
		return;
	}
	
	if (!bHostile)
	{
		if (AI_paradrop(getDropRange()))
		{
			return;
		}
	
		if (AI_offensiveAirlift())
		{
			return;
		}
	
		if (AI_moveToStagingCity())
		{
			return;
		}
		
		if (AI_guardFort(true))
		{
			return;
		}

		if (AI_guardCityAirlift())
		{
			return;
		}
	}

	/* if (collateralDamage() > 0)
	{
		if (AI_anyAttack(1, 45, 0, 3))
		{
			return;
		}
	} */ // disabled by K-Mod. (redundant)

	if (AI_pillageRange(1, 15))
	{
		return;
	}
	
	if (bHostile)
	{
		if (AI_choke(1))
		{
			return;
		}
	}
	
	if (AI_heal())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_defendTeritory(55, 0, 5)) // K-Mod
	{
		return;
	}

	// K-Mod
	if (AI_handleStranded())
		return;
	// K-Mod end

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}

// MOD - RI - City Assault: does the AI actually WANT to upgrade this unit? Mirrors AI_upgrade's eligibility
// (a value-improving upgrade that passes the irregular rule: irr->irr / reg->reg, or warlord-led irr->reg).
// The upgrade-wait must use THIS, not getUpgradeCity(), which ignores the irregular rule and so counts
// irregulars that will never actually upgrade -- freezing a ready stack in a perpetual upgrade wait.
static bool ca_aiWouldUpgrade(CvUnit* pUnit, const CvPlayerAI& kOwner)
{
	bool bIrregular = pUnit->getUnitInfo().isFoodProduction();
	UnitAITypes eUnitAI = pUnit->AI_getUnitAIType();
	CvArea* pArea = pUnit->area();
	int iCur = kOwner.AI_unitValue(pUnit->getUnitType(), eUnitAI, pArea);
	std::vector<UnitTypes> aUp;
	GC.getCivilizationInfo(kOwner.getCivilizationType()).getUpgradesForUnit(pUnit->getUnitType(), aUp);
	for (std::vector<UnitTypes>::const_iterator it = aUp.begin(); it != aUp.end(); ++it)
	{
		bool bIrrUp = GC.getUnitInfo(*it).isFoodProduction();
		if (!(bIrregular == bIrrUp || (bIrregular && !bIrrUp && pUnit->getLeaderUnitType() != NO_UNIT)))
			continue;
		if (kOwner.AI_unitValue(*it, eUnitAI, pArea) > iCur && pUnit->canUpgrade(*it))
			return true;
	}
	return false;
}

// MOD - RI - Bombard Before Range Strike: can ANY unit of the group ranged-strike the target plot from where it
// stands? A group's MISSION_RANGE_ATTACK fires every unit that can, but the old checks asked only the head unit,
// which is usually melee - so siege stood idle beside a city whose walls were already down.
static bool ca_groupCanRangeStrikeAt(const CvSelectionGroup* pGroup, const CvPlot* pTarget)
{
	for (CLLNode<IDInfo>* pNode = pGroup->headUnitNode(); pNode != NULL; pNode = pGroup->nextUnitNode(pNode))
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		if (pLoopUnit != NULL && pLoopUnit->canRangeStrikeAt(pLoopUnit->plot(), pTarget->getX_INLINE(), pTarget->getY_INLINE()))
			return true;
	}
	return false;
}

// This function has been heavily edited by K-Mod and by BBAI

void CvUnitAI::AI_attackCityMove()
{
	PROFILE_FUNC();
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE()); // K-Mod

	// MOD - RI - City Assault Multi-Plot: a spread sub-stack positions and joins the simultaneous strike.
	if (!isBarbarian() && AI_cityAssaultCoAttack())
		return;

	// MOD - START - RI - Barbarian Stack Dispersal
	if (isBarbarian() && AI_barbDisperseStack())
		return;
	// MOD - END - RI - Barbarian Stack Dispersal

	AreaAITypes eAreaAIType = area()->getAreaAIType(getTeam());
    //bool bLandWar = !isBarbarian() && ((eAreaAIType == AREAAI_OFFENSIVE) || (eAreaAIType == AREAAI_DEFENSIVE) || (eAreaAIType == AREAAI_MASSING));
	bool bLandWar = !isBarbarian() && kOwner.AI_isLandWar(area()); // K-Mod
	bool bAssault = !isBarbarian() && ((eAreaAIType == AREAAI_ASSAULT) || (eAreaAIType == AREAAI_ASSAULT_ASSIST) || (eAreaAIType == AREAAI_ASSAULT_MASSING));

	bool bTurtle = kOwner.AI_isDoStrategy(AI_STRATEGY_TURTLE);
	bool bAlert1 = kOwner.AI_isDoStrategy(AI_STRATEGY_ALERT1);
	bool bIgnoreFaster = false;
	if (kOwner.AI_isDoStrategy(AI_STRATEGY_LAND_BLITZ))
	{
		if (!bAssault && area()->getCitiesPerPlayer(getOwnerINLINE()) > 0)
		{
			bIgnoreFaster = true;
		}
	}

	bool bInCity = plot()->isCity();

	if( bInCity && plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		// force heal if we in our own city and damaged
		// can we remove this or call AI_heal here?
		if ((getGroup()->getNumUnits() == 1) && (getDamage() > 0) && (canHeal(plot())))
		// The code used to assume that we always CAN heal if in a friendly city, which is actually not a given due to logistics
		{
			getGroup()->pushMission(MISSION_HEAL);
			return;
		}

		if( bIgnoreFaster )
		{
			// BBAI TODO: split out slow units ... will need to test to make sure this doesn't cause loops
		}

		if ((GC.getGame().getGameTurn() - plot()->getPlotCity()->getGameTurnAcquired()) <= 1)
		{
			CvSelectionGroup* pOldGroup = getGroup();

			pOldGroup->AI_separateNonAI(UNITAI_ATTACK_CITY);

			if (pOldGroup != getGroup())
			{
				return;
			}
		}

		if (AI_guardCity(false)) // note. this will eject a unit to defend the city rather then using the whole group
		{
			return;
		}

		//if ((eAreaAIType == AREAAI_ASSAULT) || (eAreaAIType == AREAAI_ASSAULT_ASSIST))
		if (bAssault) // K-Mod
		{
		    if (AI_offensiveAirlift())
		    {
		        return;
		    }
		}
	}

	bool bAtWar = isEnemy(plot()->getTeam());

	bool bHuntBarbs = false;
	if (area()->getCitiesPerPlayer(BARBARIAN_PLAYER) > 0 && !isBarbarian())
	{
		if ((eAreaAIType != AREAAI_OFFENSIVE) && (eAreaAIType != AREAAI_DEFENSIVE) && !bAlert1 && !bTurtle)
		{
			bHuntBarbs = true;
		}
	}

	// MOD - START - RI - City Attack Stack Composition: while in our own territory, shed junk down to the
	// composition floor (post-merge blobs, attrition/obsolescence leftovers). Shed units get fresh
	// orders on their next update (typically city defense). In enemy territory keep the stack whole --
	// cohesion is what keeps it alive out there.
	if (!isBarbarian() && getGroup()->getNumUnits() > 1 && plot()->getOwnerINLINE() == getOwnerINLINE()
		&& !kOwner.AI_isDoStrategy(AI_STRATEGY_CRUSH))
	{
		AI_trimNonCapableCityAttackers();
	}
	// Let's make sure we're actually ready. The composition flag shared by the launch floor and the
	// near-target march paths below -- true when at least AI_CITY_ATTACK_STACK_MIN_CAPABLE_PERCENT of
	// the stack is capable city attackers, judged by today's standard (which also holds back stacks
	// degraded by attrition or obsolescence). Barbarians exempt. Under CRUSH we still throw (nearly)
	// everything, but the wave must carry a real spearhead: half the normal floor instead of the old
	// full exemption -- validated 1500-turn runs showed all-junk crush waves at ~14%% capable carrying
	// 65%% of all marched volume. Computed after the trim above so a freshly-trimmed stack passes.
	bool bCompositionOK = true;
	if (!isBarbarian())
	{
		int iMinPercent = AI_CITY_ATTACK_STACK_MIN_CAPABLE_PERCENT;
		if (kOwner.AI_isDoStrategy(AI_STRATEGY_CRUSH))
		{
			iMinPercent /= 2;
		}
		// MOD - START - RI - Siege Allowance: siege within the per-stack allowance is neither capable nor junk
		std::vector<CvUnit*> aCompUnits;
		ca_addGroupUnits(getGroup(), aCompUnits);
		int iCapable, iCompTotal;
		ca_siegeNeutralComposition(aCompUnits, kOwner, iCapable, iCompTotal);
		bCompositionOK = 100 * iCapable >= iMinPercent * iCompTotal;
		// MOD - END - RI - Siege Allowance
	}
	// A stack must carry at least a couple of units that can actually capture the city (not bombard-only,
	// not no-capture, not combat-limited), or it can grind the garrison forever and never plant a flag.
	// Hard floor of 2 so it survives losing one on the walls. Applies even under CRUSH (an all-artillery
	// wave still can't take the city). Barbarians exempt (reckless, limited pools).
	bool bHasCaptureCore = isBarbarian() || countCaptureCapable(getGroup()) >= 2;
	// MOD - END - RI - City Attack Stack Composition

	bool bReadyToAttack = false;
	if( !bTurtle )
	{
		bReadyToAttack = getGroup()->getNumUnits() >= (bHuntBarbs ? 3 : AI_stackOfDoomExtra());
		// MOD - START - RI - City Attack Stack Composition: hard composition floor at launch
		if (!bCompositionOK)
		{
			bReadyToAttack = false;
		}
		// MOD - END - RI - City Attack Stack Composition
	}

	if( isBarbarian() )
	{
		bLandWar = (area()->getNumCities() - area()->getCitiesPerPlayer(BARBARIAN_PLAYER) > 0);
		bReadyToAttack = (getGroup()->getNumUnits() >= 3);
	}

	if( bReadyToAttack )
	{
		// Check that stack has units which can capture cities
		// (K-Mod, I've edited this section to distiguish between 'no capture' and 'combat limit < 100')
		bReadyToAttack = false;
		int iNoCombatLimit = 0;
		int iCityCapture = 0;
		CvSelectionGroup* pGroup = getGroup();

		CLLNode<IDInfo>* pUnitNode = pGroup->headUnitNode();
		while (pUnitNode != NULL && !bReadyToAttack)
		{
			CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
			pUnitNode = pGroup->nextUnitNode(pUnitNode);

			//if( !pLoopUnit->isOnlyDefensive() )
			if (pLoopUnit->canAttack()) // K-Mod
			{
				iCityCapture += pLoopUnit->isNoCapture() ? 0 : 1;
				iNoCombatLimit += pLoopUnit->combatLimit() < 100 ? 0 : 1;

				//if( iCityCaptureCount > 5 || 3*iCityCaptureCount > getGroup()->getNumUnits() )

				if ((iCityCapture >= 3 || 2*iCityCapture > pGroup->getNumUnits()) &&
					(iNoCombatLimit >= 6 || 3*iNoCombatLimit > pGroup->getNumUnits()))
				{
					bReadyToAttack = true;
				}
			}
		}
	}


	// MOD - START - Realism: a count-sized stack isn't truly "ready" if it can't realistically take a city.
	// Judge readiness against the most TAKEABLE enemy city in our area, NOT the area's designated target city
	// (AI_findTargetCity picks the highest AI_targetCityValue = population/wonders = almost always the enemy
	// CAPITAL, which is also the best-defended). Requiring a stack to out-muscle the capital before it would
	// even be handed a target left whole armies massing at home forever against any bloc. Instead: ready if
	// there is SOME enemy city here the stack can crack at ~2/3 of the attack ratio (same post-bombard/FoW
	// estimate as before). Still honours "don't march out underpowered" -- if it can't take anything it stays
	// massing. Barb-hunting and target-less operations keep the plain count-based readiness.
	if (bReadyToAttack && !bHuntBarbs)
	{
		CvTeamAI& kOurTeamReady = GET_TEAM(getTeam());
		bool bAnyEnemyCity = false;
		bool bCanTakeSome = false;
		for (int iRP = 0; iRP < MAX_CIV_PLAYERS && !bCanTakeSome; iRP++)
		{
			const CvPlayerAI& kReadyEnemy = GET_PLAYER((PlayerTypes)iRP);
			if (!kReadyEnemy.isAlive() || kReadyEnemy.getTeam() == getTeam())
				continue;
			if (!kOurTeamReady.isAtWar(kReadyEnemy.getTeam()) && kOurTeamReady.AI_getWarPlan(kReadyEnemy.getTeam()) == NO_WARPLAN)
				continue; // only cities of enemies we are fighting or planning to fight
			int iRLoop;
			for (CvCity* pReadyCity = kReadyEnemy.firstCity(&iRLoop); pReadyCity != NULL && !bCanTakeSome; pReadyCity = kReadyEnemy.nextCity(&iRLoop))
			{
				if (pReadyCity->area() != area())
					continue;
				bAnyEnemyCity = true;
				int iReadyCompare = getGroup()->AI_compareStacks(pReadyCity->plot(), true);
				int iReadyBombardTurns = getGroup()->getBombardTurns(pReadyCity);
				int iReadyDefMod = pReadyCity->getDefenseModifier(false);
				int iReadyReducedMod = iReadyDefMod * std::min(20, iReadyBombardTurns) / 20;
				int iReadyBase = 210 + (pReadyCity->plot()->isHills() ? GC.getHILLS_EXTRA_DEFENSE() : 0);
				iReadyCompare = iReadyCompare * iReadyBase / std::max(1, iReadyBase + iReadyReducedMod - iReadyDefMod);
				if (!pReadyCity->isVisible(getTeam(), false))
				{
					int iEstDef = kOwner.AI_estimateCityDefence(pReadyCity);
					// MOD - START - RI - Estimate Bombard Rescale
					// AI_estimateCityDefence assumes full walls, like the memory compare; give it the same bombard credit.
					//if (iEstDef > 0)
					//	iReadyCompare = std::min(iReadyCompare, 100 * getGroup()->AI_sumStrength(pReadyCity->plot()) / iEstDef);
					if (iEstDef > 0)
					{
						int iEstCompare = 100 * getGroup()->AI_sumStrength(pReadyCity->plot()) / iEstDef;
						iEstCompare = iEstCompare * iReadyBase / std::max(1, iReadyBase + iReadyReducedMod - iReadyDefMod);
						iReadyCompare = std::min(iReadyCompare, iEstCompare);
					}
					// MOD - END - RI - Estimate Bombard Rescale
				}
				// MOD - RI - Collective Assault Appraisal: at the scene, readiness counts the whole force there too
				if (stepDistance(getX_INLINE(), getY_INLINE(), pReadyCity->getX_INLINE(), pReadyCity->getY_INLINE()) <= 2)
					iReadyCompare = std::max(iReadyCompare, AI_cityAssaultCombinedCompare(pReadyCity, 2));
				if (3 * iReadyCompare >= 2 * GC.getBBAI_ATTACK_CITY_STACK_RATIO()) // can crack this one
					bCanTakeSome = true;
			}
		}
		// Enemy cities in reach but none crackable -> hold in massing posture. No known enemy cities in this
		// area at all -> leave readiness unchanged (nothing here to be "ready" against).
		if (bAnyEnemyCity && !bCanTakeSome)
			bReadyToAttack = false;
	}
	// MOD - END - Realism

	// K-Mod. Try to be consistent in our usage of move flags, so that we don't cause unnecessary pathfinder resets.
	int iMoveFlags = MOVE_AVOID_ENEMY_WEIGHT_2 | (bReadyToAttack ? MOVE_ATTACK_STACK | MOVE_DECLARE_WAR : 0);

	// Barbarian stacks should be reckless and unpredictable.
	if (isBarbarian())
	{
		int iThreshold = GC.getGameINLINE().getSorenRandNum(150, "barb attackCity stackVsStack threshold") + 20;
		if (AI_stackVsStack(1, iThreshold, 0, iMoveFlags))
			return;

		// MOD - START - RI - Barbarian Stack Dispersal
		// On a barbarian-only landmass there is nothing to march on, so a stack in its own city stays there: AI_barbDisperseStack
		// (above) is what moves units between cities, and letting the generic merge/staging logic move them too undoes its balancing.
		if (AI_isBarbarianOnlyArea() && plot()->isCity() && plot()->getOwnerINLINE() == getOwnerINLINE())
		{
			bool bHurt = false;
			for (CLLNode<IDInfo>* pHurtNode = getGroup()->headUnitNode(); pHurtNode != NULL && !bHurt; pHurtNode = getGroup()->nextUnitNode(pHurtNode))
			{
				CvUnit* pHurtUnit = ::getUnit(pHurtNode->m_data);
				bHurt = (pHurtUnit->getDamage() > 0 && pHurtUnit->canHeal(plot()));
			}
			getGroup()->pushMission(bHurt ? MISSION_HEAL : MISSION_SKIP);
			return;
		}
		// MOD - END - RI - Barbarian Stack Dispersal
	}
	// K-Mod end

	//if (AI_groupMergeRange(UNITAI_ATTACK_CITY, 0, true, true, bIgnoreFaster))
	if (AI_omniGroup(UNITAI_ATTACK_CITY, -1, -1, true, iMoveFlags, 0, true, false, bIgnoreFaster))
	{
		return;
	}
	
	CvCity* pTargetCity = NULL;
	if( isBarbarian() )
	{
		pTargetCity = AI_pickTargetCity(iMoveFlags, 10); // was 12 (K-Mod)
	}
	else
	{
		//pTargetCity = AI_pickTargetCity(iMoveFlags, MAX_INT, bHuntBarbs);
		// K-Mod. Try to avoid picking a target city in cases where we clearly aren't ready. (just for efficiency.)
		if (bReadyToAttack || bAtWar || (!plot()->isCity() && getGroup()->getNumUnits() > 1))
			pTargetCity = AI_pickTargetCity(iMoveFlags, MAX_INT, bHuntBarbs);
	}
	
	if (pTargetCity != NULL && !isEnemy(pTargetCity->getTeam()))
	{
		CvTeamAI& kOurTeam = GET_TEAM(getTeam());
		TeamTypes eTargetTeam = pTargetCity->getTeam();
		
		if (kOurTeam.AI_isSneakAttackReady(eTargetTeam) && kOurTeam.canDeclareWar(eTargetTeam) && kOurTeam.getPower(false) < GET_TEAM(eTargetTeam).getPower(false))
		{
			// We made an honest effort at a sneak attack here, but realized our enemy is too strong; don't stand there salivating at the border, pack up and go home
			if (getGroup()->AI_getMissionAIType() == MISSIONAI_ASSAULT)
			{
				getGroup()->AI_setMissionAI(NO_MISSIONAI, 0, 0);
			}
			pTargetCity = NULL; 
		}
	}

	
	if (getGroup()->AI_getMissionAIType() == MISSIONAI_PILLAGE)
	{
		CvPlot* pMissionPlot = getGroup()->AI_getMissionAIPlot();

		// MOD - START - RI - Pillage Mission Unowned Plot
		// an unowned plot has no team to sneak-attack (NO_TEAM would index the war arrays at -1)
		if (pMissionPlot != NULL && pMissionPlot->getTeam() != NO_TEAM && !isEnemy(pMissionPlot->getTeam()))
		// MOD - END - RI - Pillage Mission Unowned Plot
		{
			
			CvTeamAI& kOurTeam = GET_TEAM(getTeam());
			TeamTypes eTargetTeam = pMissionPlot->getTeam();
			
			if (kOurTeam.AI_isSneakAttackReady(eTargetTeam) && 
				kOurTeam.canDeclareWar(eTargetTeam) &&
				kOurTeam.getPower(false) < GET_TEAM(eTargetTeam).getPower(false))
			{
				// While we could stand at the ready waiting to pillage once (if) we reach the required power ratio, the unit could probably be better used elsewhere 
				getGroup()->AI_setMissionAI(NO_MISSIONAI, 0, 0);
			}
		}
	}

	// RI: Decide whether sitting in enemy territory is justified, or whether we should pull back. Camping is only worthwhile while we actually wait for nearby actual reinforcements (not abstract "when we build some"), and only with a healthy stack.
	int iInboundReinforcements;
	{
		MissionAITypes eReinforceMissionAI = MISSIONAI_GROUP;
		iInboundReinforcements = kOwner.AI_unitTargetMissionAIs(this, &eReinforceMissionAI, 1, getGroup(), 4); // within 4 turns
	}
	int iHurtCount = 0;
	for (CLLNode<IDInfo>* pHurtNode = getGroup()->headUnitNode(); pHurtNode != NULL; pHurtNode = getGroup()->nextUnitNode(pHurtNode))
	{
		if (::getUnit(pHurtNode->m_data)->getDamage() > 0)
			iHurtCount++;
	}
	bool bReinforcementsInbound = (iInboundReinforcements >= 2 || 3 * iInboundReinforcements >= getGroup()->getNumUnits());
	bool bStackHurt = (3 * iHurtCount >= getGroup()->getNumUnits()); // a third or more of the stack wounded
	// Pull back unless help is close AND we're in shape to hold. Damaged stacks always go home to heal.
	bool bShouldRetreat = (!bReinforcementsInbound || bStackHurt);
	bool bAbandonSiege = bReadyToAttack && bShouldRetreat;

	bool bTargetTooStrong = false; // K-Mod. This is used to prevent the AI from oscillating between moving to attack moving to pillage.
	int iStepDistToTarget = MAX_INT;
	// Note. I've rearranged some parts of the code below, sometimes without comment.
	if (pTargetCity != NULL)
	{
		int iAttackRatio = GC.getBBAI_ATTACK_CITY_STACK_RATIO();
		int iAttackRatioSkipBombard = GC.getBBAI_SKIP_BOMBARD_MIN_STACK_RATIO();
		iStepDistToTarget = stepDistance(pTargetCity->getX_INLINE(), pTargetCity->getY_INLINE(), getX_INLINE(), getY_INLINE());

		// K-Mod - I'm going to scale the attack ratio based on our war strategy
		if (isBarbarian())
		{
			iAttackRatio = 80;
		}
		else
		{
			int iAdjustment = 5;
			iAdjustment += GET_TEAM(getTeam()).AI_getWarPlan(pTargetCity->getTeam()) == WARPLAN_LIMITED ? 10 : 0;			
			iAdjustment += kOwner.AI_isDoStrategy(AI_STRATEGY_CRUSH) ? -10 : 0;
			iAdjustment += iAdjustment >= 0 && pTargetCity == area()->getTargetCity(getOwnerINLINE()) ? -10 : 0;
			iAdjustment += range((GET_TEAM(getTeam()).AI_getEnemyPowerPercent(true)-100)/12, -10, 0);
			iAdjustment += iStepDistToTarget <= 1 && pTargetCity->isOccupation() ? range(-10, 110-(iAttackRatio+iAdjustment), 0) : 0;
			iAttackRatio += iAdjustment;
			iAttackRatioSkipBombard += iAdjustment;
			FAssert(iAttackRatioSkipBombard >= iAttackRatio);
			FAssert(iAttackRatio >= 100);
		}
		// K-Mod end

		int iComparePostBombard = getGroup()->AI_compareStacks(pTargetCity->plot(), true);
		int iBombardTurns = getGroup()->getBombardTurns(pTargetCity);
		// K-Mod note: AI_compareStacks will try to use the AI memory if it can't see.
		{
			// K-Mod
			// The defense modifier is counted in AI_compareStacks. So if we add it again, we'd be double counting.
			// I'm going to subtract defence, but unfortunately this will reduce based on the total rather than the base.
			int iDefenseModifier = pTargetCity->getDefenseModifier(false);
			int iReducedModifier = iDefenseModifier;
			iReducedModifier *= std::min(20, iBombardTurns);
			iReducedModifier /= 20;
			int iBase = 210 + (pTargetCity->plot()->isHills() ? GC.getHILLS_EXTRA_DEFENSE() : 0);
			iComparePostBombard *= iBase;
			iComparePostBombard /= std::max(1, iBase + iReducedModifier - iDefenseModifier); // def. mod. < 200. I promise.
			// iBase > 100 is to offset the over-reduction from compounding.
			// With iBase == 200, bombarding a defence bonus of 100% will reduce effective defence by 50%
		}

		// MOD - START - RI - Collective Assault Appraisal
		// Whether to hold or pull back is a question about the whole force on the scene, not this group: after a
		// multi-plot split each part alone reads too weak, retreats, and the combined strike never happens. So the
		// hold/retreat/approach decisions use every ATTACK_CITY group of ours within 2 tiles of the city.
		// The attack triggers below keep this group's own iComparePostBombard (plus the adjacent-only combined
		// gate): only units next to the city can actually strike this turn.
		int iCompareHold = iComparePostBombard;
		if (!isBarbarian() && iStepDistToTarget <= 2)
		{
			iCompareHold = std::max(iCompareHold, AI_cityAssaultCombinedCompare(pTargetCity, 2));
		}
		bTargetTooStrong = iCompareHold < iAttackRatio;
		// MOD - END - RI - Collective Assault Appraisal


		if (pTargetCity->isBarbarian() && !isBarbarian())
		{
			int iBarbCompare = iComparePostBombard;
			if (!pTargetCity->isVisible(getTeam(), false))
			{
				int iEstDef = kOwner.AI_estimateCityDefence(pTargetCity);
				// MOD - START - RI - Estimate Bombard Rescale
				// Same bombard credit iComparePostBombard gets (AI_estimateCityDefence assumes full walls).
				//if (iEstDef > 0)
				//	iBarbCompare = std::min(iBarbCompare, 100 * getGroup()->AI_sumStrength(pTargetCity->plot()) / iEstDef);
				if (iEstDef > 0)
				{
					const int iEstDefMod = pTargetCity->getDefenseModifier(false);
					const int iEstReducedMod = iEstDefMod * std::min(20, iBombardTurns) / 20;
					const int iEstBase = 210 + (pTargetCity->plot()->isHills() ? GC.getHILLS_EXTRA_DEFENSE() : 0);
					int iEstCompare = 100 * getGroup()->AI_sumStrength(pTargetCity->plot()) / iEstDef;
					iEstCompare = iEstCompare * iEstBase / std::max(1, iEstBase + iEstReducedMod - iEstDefMod);
					iBarbCompare = std::min(iBarbCompare, iEstCompare);
				}
				// MOD - END - RI - Estimate Bombard Rescale
			}
			// MOD - START - RI - Island Foothold AI
			// ...unless a siege train is standing right there and the walls are still up. This test
			// measures the stack with AI_compareStacks, which sums COMBAT strength - and bombards have
			// almost none, so a stack of four bombards and four swordsmen reads as "four swordsmen", fails
			// the ratio, and gets its target nulled. Nulling also sets iStepDistToTarget to MAX_INT, which
			// skips every block below containing a bombard or ranged-strike order. So the stack concludes
			// it cannot win and therefore never does the one thing that would let it win: it sits at the
			// gate of a three-defender city, siege train idle, for the rest of the game. Bombarding is not
			// the attack, it is what makes the attack possible - let it proceed, and this same test will
			// judge it again next turn on better numbers once the walls are down.
			
			bool bSiegeCanStillHelp = (getGroup()->canBombard(plot())
				&& pTargetCity->getDefenseModifier(false) > 0
				&& pTargetCity->getDefenseDamage() < GC.getMAX_CITY_DEFENSE_DAMAGE());

			// And once we are actually AT the gates, hold the target regardless. This gate exists to stop
			// a strength-blind MARCH on a barbarian city we cannot take - that is about the journey, not
			// the destination. Applying it to a stack already standing there throws away the one thing
			// hardest to obtain: a landed force in position. Dropping the target also sends the stack off
			// to board a boat (the load below fires when pTargetCity is NULL), which is the flip-flopping
			// seen all along.
			//
			// Barbarians are the reason this is safe, and it is a real distinction from civ warfare: they
			// mount no coordinated relief, so a besieging stack is not about to be crushed by an organised
			// counterattack the way it would be outside a civ's city. Sitting on a barbarian city costs
			// little, keeps it contained, and lets reinforcements accumulate - so persist and call for
			// more, rather than sail away and start again.
			
			bool bAtTheGates = (iStepDistToTarget <= 2 && pTargetCity->area() == area());

			if (iBarbCompare < iAttackRatio && !bSiegeCanStillHelp && !bAtTheGates)
			// MOD - END - RI - Island Foothold AI
			{

				// MOD - RI - Island Foothold AI: before abandoning the target, try to CONSOLIDATE with
				// another of our attack stacks. Two stacks that each fail the ratio on their own will very
				// often pass it together, and nothing else here brings them together: the ratio is judged
				// per GROUP, so co-located groups simply take turns concluding they are too weak
				
				if (AI_omniGroup(UNITAI_ATTACK_CITY, -1, -1, false, iMoveFlags, 2, true, false, bIgnoreFaster))
				{
					return;
				}

				pTargetCity = NULL;
				bTargetTooStrong = false;
				iStepDistToTarget = MAX_INT;
			}
		}


		if (iStepDistToTarget <= 2)
		{
			// K-Mod. I've rearranged and rewriten most of this section - removing the bbai code.
			if (bTargetTooStrong)
			{
				if (AI_stackVsStack(2, iAttackRatio, 80, iMoveFlags))
				{
					return;
				}	

				// RI: if we're nowhere near the fighting shape, don't sit around waiting to be slaughtered, but just pull back to our territory
				// MOD - RI - Island Foothold AI: not from barbarians. "Waiting to be slaughtered" describes a
				// civ war - an enemy that masses a relief army and destroys a stack loitering outside its
				// city. Barbarians do not do that. Pulling back from them instead surrenders a position that
				// took a fleet and an ocean crossing to reach, for a threat that is not coming, and the
				// stack then has to do the whole journey again. Hold the ground and let reinforcements find
				// us here (AI_assaultSeaReinforce looks for exactly this: our fighters standing on enemy
				// land), rather than sailing home to rebuild the same siege from scratch.
				
				if (!bReadyToAttack && !bReinforcementsInbound && 2 * iCompareHold < iAttackRatio // MOD - RI - Collective Assault Appraisal
					&& !pTargetCity->isBarbarian())
				{
					if (AI_moveToStagingCity())
						return;
					if (AI_retreatToCity())
						return;
				}

				FAssert(getDomainType() == DOMAIN_LAND);
				int iOurOffense = kOwner.AI_localAttackStrength(plot(), getTeam(), DOMAIN_LAND, 1, false);
				int iEnemyOffense = kOwner.AI_localAttackStrength(plot(), NO_TEAM, DOMAIN_LAND, 2, false);

				// If in danger, seek defensive ground
				if (4*iOurOffense < 3*iEnemyOffense)
				{
					if (AI_omniGroup(UNITAI_ATTACK_CITY, -1, -1, true, iMoveFlags, 3, true, false, bIgnoreFaster, false, false)) // including smaller groups
					{
						return;
					}

					if (iAttackRatio/2 > iCompareHold && 4*iEnemyOffense/5 > kOwner.AI_localDefenceStrength(plot(), getTeam())) // MOD - RI - Collective Assault Appraisal
					{
						// we don't have anywhere near enough attack power, and we are in serious danger. Which means we definitely shouldn't stick around
						if ((!bReadyToAttack || bShouldRetreat) && AI_retreatToCity())
						{
							return;
						}
					}
					if (getGroup()->AI_getMissionAIType() == MISSIONAI_PILLAGE && plot()->defenseModifier(getTeam(), false) > 0)
					{
						//if (isEnemy(plot()->getTeam()) && canPillage(plot()))
						// MOD - START - RI - Prudent Fort Pillage
						if (isEnemy(plot()->getTeam()) && canPillage(plot()) && !AI_isFortWorthHolding(plot()) && !AI_isImprovementWorthSparing(plot(), plot()->getImprovementType())) // MOD - RI - Spare Unique Improvements
						// MOD - END - RI - Prudent Fort Pillage
						{
							getGroup()->pushMission(MISSION_PILLAGE, -1, -1, 0, false, false, MISSIONAI_PILLAGE, plot());
							return;
						}
					}

					// RI: only dig in on defensive ground if reinforcements are actually on the way.
					if (!bAbandonSiege && AI_choke(2, true, iMoveFlags))
					{
						return;
					}
				}
				else
				{
					// MOD - START - RI - City Assault Multi-Plot: spread + combined strike before the bombard-loop.
					// An over-cap stack piled on one tile is congestion-throttled, and against a fortress bombardment is
					// futile (bombTurns can be 80-220) so it would bombard-loop forever while the garrison reinforces.
					// So when this single tile reads too strong but we are NOT locally outmatched: (1) spread the over-cap
					// stack across the usable adjacent tiles so the whole force can bombard AND strike uncongested, and
					// (2) once the distributed force is positioned, commit if its COMBINED strength clears the ratio -
					// even though this one tile does not. The combined-compare gate means a genuinely outmatched force
					// still won't attack (it just repositions and keeps bombarding), so this cannot march a losing stack in.
					if (!isBarbarian())
					{
						int iGateCap = AI_congestionUnitCap(plot(), true);
						if (getGroup()->getNumUnits() > iGateCap && AI_cityAssaultSpread(pTargetCity, iGateCap))
							return;
						if (AI_cityAssaultCombinedCompare(pTargetCity) >= iAttackRatio && AI_stackAttackCity(1))
						{
							return;
						}
					}
					// MOD - END - RI - City Assault Multi-Plot: spread + combined strike before the bombard-loop
					if (AI_omniGroup(UNITAI_ATTACK_CITY, -1, -1, true, iMoveFlags, 3, true, false, bIgnoreFaster)) // bigger groups only
					{
						return;
					}

					if (getGroup()->canBombard(plot())) // f1rpo: check group
					{
						getGroup()->pushMission(MISSION_BOMBARD, -1, -1, 0, false, false, MISSIONAI_ASSAULT, pTargetCity->plot());
						return;
					}

					// MOD - START - Ranged Strike AI
					if (ca_groupCanRangeStrikeAt(getGroup(), pTargetCity->plot())) // MOD - RI - Bombard Before Range Strike: any unit, not just the head
					{
						getGroup()->pushMission(MISSION_RANGE_ATTACK, pTargetCity->plot()->getX_INLINE(), pTargetCity->plot()->getY_INLINE(), 0, false, false, MISSIONAI_ASSAULT, pTargetCity->plot());
						return;
					}
					// MOD - END - Ranged Strike AI

					if (AI_omniGroup(UNITAI_ATTACK_CITY, -1, -1, true, iMoveFlags, 3, true, false, bIgnoreFaster, false, false)) // any size
					{
						return;
					}	
				}
			}

			if (iStepDistToTarget == 1)
			{
				// Consider getting into a better position for attack.
				if (iComparePostBombard < GC.getBBAI_SKIP_BOMBARD_BASE_STACK_RATIO() && // only if we don't already have overwhelming force
					(iComparePostBombard < iAttackRatioSkipBombard ||
					pTargetCity->getDefenseDamage() < GC.getMAX_CITY_DEFENSE_DAMAGE()/ 2 ||
					plot()->isRiverCrossing(directionXY(plot(), pTargetCity->plot()))))
				{
					// Only move into attack position if we have a chance.
					// Without this check, the AI can get stuck alternating between this, and pillage.
					// I've tried to roughly take into account how much our ratio would improve by removing a river penalty.
					if ((getGroup()->canBombard(plot()) && iBombardTurns > 2) ||
						(plot()->isRiverCrossing(directionXY(plot(), pTargetCity->plot())) && 150 * iComparePostBombard >= (150 + GC.getRIVER_ATTACK_MODIFIER()) * iAttackRatio))
					{
						// MOD - RI - City Attack Stack Composition: near-target repositioning respects the composition floor and capture core
						if (bCompositionOK && bHasCaptureCore && AI_goToTargetCity(iMoveFlags, 2, pTargetCity))
						{
							return;
						}
					}
					// Note: bombard may skip if stack is powerful enough
					if (AI_bombardCity())
						return;
				}
				// MOD - START - Ranged Strike AI
				/*
				else if (iComparePostBombard >= iAttackRatio && AI_bombardCity()) // we're satisfied with our position already. But we still want to consider bombarding.
					return;
				*/
				else if (iComparePostBombard >= iAttackRatio) // we're satisfied with our position already. But we still want to consider bombarding.
				{
					if (AI_bombardCity())
					{
						return;
					}

					if (AI_rangeAttackCity())
					{
						return;
					}
				}
				// MOD - END - Ranged Strike AI

				// MOD - START - RI - City Assault Multi-Plot: bring the whole force to bear from several tiles.
				// An over-cap stack at the gate spreads across the usable tiles around the city (positions this turn);
				// once positioned the strike fires on the COMBINED adjacent strength, so a force too weak piled on one
				// tile (congestion) still commits, without ever capping the assault below winning size.
				if (!isBarbarian())
				{
					int iGateCap = AI_congestionUnitCap(plot(), true);
					if (getGroup()->getNumUnits() > iGateCap && AI_cityAssaultSpread(pTargetCity, iGateCap))
						return;
					if (iComparePostBombard < iAttackRatio && AI_cityAssaultCombinedCompare(pTargetCity) >= iAttackRatio
						&& AI_stackAttackCity(1))
					{
						return;
					}
				}
				// MOD - END - RI - City Assault Multi-Plot

				if (iComparePostBombard >= iAttackRatio)
				{
					// in position; and no desire to bombard.  So attack!

					// MOD - START - Ranged Strike AI
					if (AI_rangeAttackCity())
					{
						return;
					}
					// MOD - END - Ranged Strike AI

					if (AI_stackAttackCity(iAttackRatio))
					{
						return;
					}
				}
			}

			// MOD - City Attack Stack Composition: this near-target march only checks raw strength vs the
			// city, which lets all-junk border stacks out of the gate (the round-2 leak) -- so it also
			// respects the composition floor now. Blocked stacks fall through to pillage/choke/retreat.
			if (iCompareHold >= iAttackRatio && bCompositionOK && bHasCaptureCore) // MOD - RI - Collective Assault Appraisal: approaching is not striking
			{
				if (AI_goToTargetCity(iMoveFlags, 4, pTargetCity))
				{
					return;
				}
			}
			// K-Mod end
		}
	}

	// K-Mod. Lets have some slightly smarter stack vs. stack AI.
	// it would be nice to have some personality effection here...
	// eg. protective leaders have a lower risk threshold.   -- Maybe later.
	// Note. This stackVsStack stuff use to be a bit lower, after the group and the heal stuff.
	if (getGroup()->getNumUnits() > 1)
	{
		if (bAtWar) // recall that "bAtWar" just means we are in enemy territory.
		{
			// note. if we are 2 steps from the target city, this check here is redundant. (see code above)
			if (AI_stackVsStack(1, 160, 95, iMoveFlags))
			{
				return;
			}
		}
		else
		{
			if (eAreaAIType == AREAAI_DEFENSIVE && plot()->getOwnerINLINE() == getOwnerINLINE())
			{
				if (AI_stackVsStack(4, 110, 55, iMoveFlags))
				{
					return;
				}
				if (AI_stackVsStack(4, 180, 30, iMoveFlags))
				{
					return;
				}
			}
			else if (AI_stackVsStack(4, 130, 60, iMoveFlags))
			{
				return;
			}
		}
	}
	//
	// K-Mod. The loading of units for assault needs to be before the following omnigroup - otherwise the units may leave the boat to join their friends.
	if (bAssault && (!pTargetCity || pTargetCity->area() != area()))
	{
		if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, NO_UNITAI, -1, -1, -1, -1, iMoveFlags, 6)) // was 4 max-turns
		{
			return;
		}
	}
	// K-Mod end

	//if (AI_groupMergeRange(UNITAI_ATTACK_CITY, 2, true, true, bIgnoreFaster))
	if (AI_omniGroup(UNITAI_ATTACK_CITY, -1, -1, true, iMoveFlags, 2, true, false, bIgnoreFaster))
	{
		return;
	}

	if (AI_heal(30, 1))
	{
		return;
	}

	/* original bts code
	if (collateralDamage() > 0 && plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		if (AI_anyAttack(1, 45, iMoveFlags, 3, false, false))
		{
			return;
		}

		if( !bReadyToAttack )
		{
			if (AI_anyAttack(1, 25, iMoveFlags, 5, false))
			{
				return;
			}
		}
	} */

	//if (AI_anyAttack(1, 60, iMoveFlags, 0, false))
	if (AI_anyAttack(1, 60, iMoveFlags | MOVE_SINGLE_ATTACK)) // K-Mod (changed to allow cities, and to only use a single unit, but it is still a questionable move)
	{
		return;
	}

	// K-Mod - replacing some stuff I moved / removed from the BBAI code
	if (pTargetCity && bTargetTooStrong && iStepDistToTarget <= (bReadyToAttack ? 3 : 2))
	{
		// Pillage around enemy city
		if (generatePath(pTargetCity->plot(), iMoveFlags, true, 0, 5))
		{
			// the above path check is just for efficiency.
			// Otherwise we'd be checking every surrounding tile.
			if (AI_pillageAroundCity(pTargetCity, 11, iMoveFlags, 2)) // was 3 turns
			{
				return;
			}

			if (AI_pillageAroundCity(pTargetCity, 0, iMoveFlags, 4)) // was 5 turns
			{
				return;
			}
		}

		// choke the city -- only worthwhile if we mean to stay (reinforcements inbound, stack healthy).
		if (!bAbandonSiege)
		{
			if (iStepDistToTarget <= 2 && AI_choke(1, false, iMoveFlags))
			{
				return;
			}

			// if we're already standing right next to the city, then goToTargetCity can fail - and we might end up doing something stupid instead. So try again to choke.
			if (iStepDistToTarget <= 1 && AI_choke(3, false, iMoveFlags))
			{
				return;
			}
		}
	}

	// one more thing. Sometimes a single step can cause the AI to change its target city;
	// and when it changes the target - and so sometimes they can get stuck in a loop where
	// they step towards their target, change their mind, step back to pillage something, ... repeat.
	// Here I've made a kludge to break that cycle:
	if (getGroup()->AI_getMissionAIType() == MISSIONAI_PILLAGE)
	{
		CvPlot* pMissionPlot = getGroup()->AI_getMissionAIPlot();
		if (pMissionPlot && canPillage(pMissionPlot) && isEnemy(pMissionPlot->getTeam(), pMissionPlot) && !AI_isImprovementWorthSparing(pMissionPlot, pMissionPlot->getImprovementType())) // MOD - RI - Spare Unique Improvements
		{
			if (atPlot(pMissionPlot))
			{
				getGroup()->pushMission(MISSION_PILLAGE, -1, -1, 0, false, false, MISSIONAI_PILLAGE, pMissionPlot);
				return;
			}
			if (generatePath(pMissionPlot, iMoveFlags, true, 0, 6))
			{
				// the max path turns is arbitrary, but it should be at least as big as the pillage sections higher up.
				CvPlot* pEndTurnPlot = getPathEndTurnPlot();
				FAssert(!atPlot(pEndTurnPlot));
				// warning: this command may attack something. We haven't checked!
				getGroup()->pushMission(MISSION_MOVE_TO, pEndTurnPlot->getX_INLINE(), pEndTurnPlot->getY_INLINE(), iMoveFlags, false, false, MISSIONAI_PILLAGE, pMissionPlot);
				return;
			}
		}
	}
	// K-Mod end

	if (bAtWar && (bTargetTooStrong || getGroup()->getNumUnits() <= 2))
	{
		if (AI_pillageRange(3, 11, iMoveFlags))
		{
			return;
		}

		if (AI_pillageRange(1, 0, iMoveFlags))
		{
			return;
		}
	}

	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		/* original bts code
		if (!bLandWar)
		{
			if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, NO_UNITAI, -1, -1, -1, -1, iMoveFlags, 4))
			{
				return;
			}
		} */ // I've moved this to be above the omniGroup stuff, otherwise it just causes AI confusion.

		if( bReadyToAttack )
		{
			// Wait for units about to join our group
			/* original BBAI code
			MissionAITypes eMissionAIType = MISSIONAI_GROUP;
			int iJoiners = kOwner.AI_unitTargetMissionAIs(this, &eMissionAIType, 1, getGroup(), 2);

			if( (iJoiners*5) > getGroup()->getNumUnits() )
			{
				getGroup()->pushMission(MISSION_SKIP);
				return;
			}*/

			// K-Mod. If the target city is close, be less likely to wait for backup.
			int iPathTurns = 10;
			int iMaxWaitTurns = 3;
			if (pTargetCity && generatePath(pTargetCity->plot(), iMoveFlags, true, &iPathTurns, iPathTurns))
				iMaxWaitTurns = (iPathTurns+1) / 3;

			MissionAITypes eMissionAIType = MISSIONAI_GROUP;
			int iJoiners = iMaxWaitTurns > 0 ? kOwner.AI_unitTargetMissionAIs(this, &eMissionAIType, 1, getGroup(), iMaxWaitTurns) : 0;

			if (iJoiners*range(iPathTurns-1, 2, 5) > getGroup()->getNumUnits())
			{
				getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GROUP); // (the mission is just for debug feedback)
				return;
			}
			// K-Mod end

			// MOD - RI: also wait briefly for a drafted medic to catch up, especially since we're likely still in the mustering city anyway
			if (iMaxWaitTurns > 0)
			{
				MissionAITypes eMedicMission = MISSIONAI_SHADOW;
				if (kOwner.AI_unitTargetMissionAIs(this, &eMedicMission, 1, getGroup(), iMaxWaitTurns) > 0
					&& healRate(plot(), false, true) <= 0)
				{
					getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GROUP);
					return;
				}
			}
		}
		else
		{
			if (bTurtle)
			{
				// K-Mod
				if (AI_leaveAttack(1, 51, 100))
					return;
				
				if (AI_rangeAttack())
					return;		

				if (AI_defendTeritory(70, iMoveFlags, 3))
					return;
				// K-Mod end
				if (AI_guardCity(false, true, 7, iMoveFlags))
				{
					return;
				}
			}
			else if (!isBarbarian() && eAreaAIType == AREAAI_DEFENSIVE)
			{
				// Use smaller attack city stacks on defense
				// K-Mod
				if (AI_defendTeritory(65, iMoveFlags, 3))
					return;
				// K-Mod end

				if (AI_guardCity(false, true, 3, iMoveFlags))
				{
					return;
				}
			}

			int iTargetCount = kOwner.AI_unitTargetMissionAIs(this, MISSIONAI_GROUP);
			if ((iTargetCount * 5) > getGroup()->getNumUnits())
			{
				MissionAITypes eMissionAIType = MISSIONAI_GROUP;
				int iJoiners = kOwner.AI_unitTargetMissionAIs(this, &eMissionAIType, 1, getGroup(), 2);
				
				if( (iJoiners*5) > getGroup()->getNumUnits() )
				{
					//getGroup()->pushMission(MISSION_SKIP);
					getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GROUP); // K-Mod (for debug feedback)
					return;
				}

				if (AI_moveToStagingCity())
				{
					return;
				}
			}
		}
	}

	if (AI_heal(50, 3))
	{
		return;
	}

	if (!bAtWar)
	{
		if (AI_heal())
		{
			return;
		}

		if ((getGroup()->getNumUnits() == 1) && (getTeam() != plot()->getTeam()))
		{
			if (AI_retreatToCity())
			{
				return;
			}
		}
	}

	if (!bReadyToAttack && !noDefensiveBonus())
	{
		if (AI_guardCity(false, false, MAX_INT, iMoveFlags))
		{
			return;
		}
	}

	bool bAnyWarPlan = (GET_TEAM(getTeam()).getAnyWarPlanCount(true) > 0);

	if (bReadyToAttack)
	{
		/* BBAI code
		if( isBarbarian() )
		{
			if (AI_goToTargetCity(iMoveFlags, 12))
			{
				return;
			}

			if (AI_pillageRange(3, 11, iMoveFlags))
			{
				return;
			}

			if (AI_pillageRange(1, 0, iMoveFlags))
			{
				return;
			}
		}
		else if (bHuntBarbs && AI_goToTargetBarbCity((bAnyWarPlan ? 7 : 12)))
		{
			return;
		}
		else if (bLandWar && pTargetCity != NULL) */
		// K-Mod
		if (isBarbarian())
		{
			if (pTargetCity && AI_goToTargetCity(iMoveFlags, 12, pTargetCity)) // target city has already been calculated.
				return;
			if (AI_pillageRange(3, 0, iMoveFlags))
				return;
		}
		else if (pTargetCity)
		// K-Mod end
		{
			// Before heading out, check whether to wait to allow unit upgrades
			if( bInCity && plot()->getOwnerINLINE() == getOwnerINLINE() )
			{
				//if( !(GET_PLAYER(getOwnerINLINE()).AI_isFinancialTrouble()) )
				if (bTargetTooStrong && !kOwner.AI_isFinancialTrouble() && !pTargetCity->isBarbarian())
				{
					// Check if stack has units which can upgrade
					int iNeedUpgradeCount = 0;

					CLLNode<IDInfo>* pUnitNode = getGroup()->headUnitNode();
					while (pUnitNode != NULL)
					{
						CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
						pUnitNode = getGroup()->nextUnitNode(pUnitNode);

						if( ca_aiWouldUpgrade(pLoopUnit, kOwner) )
						{
							iNeedUpgradeCount++;

							if( 5*iNeedUpgradeCount > getGroup()->getNumUnits() ) // was 8*
							{
								getGroup()->pushMission(MISSION_SKIP);
								return;
							}
						}
					}
				}
			}

			// K-Mod. (original bloated code deleted)
			// Estimate the number of turns required.
			int iPathTurns;
			if (!generatePath(pTargetCity->plot(), iMoveFlags, true, &iPathTurns))
			{
				//FAssertMsg(false, "failed to find path to target city."); // AI_pickTargetCity now allows boat-only paths, so this assertion no longer holds.
				iPathTurns = 100;
			}


			if (!pTargetCity->isBarbarian() || iPathTurns < (bAnyWarPlan ? 7 : 12)) // don't bother with long-distance barb attacks
			{
				// See if we can get there faster by boat..
				if (iPathTurns > 5)// && !pTargetCity->isBarbarian())
				{
					// note: if the only land path to our target happens to go through a tough line of defence...
					// we probably want to take the boat even if our iPathTurns is low.
					// Here's one way to account for that:
					// iPathTurns = std::max(iPathTurns, getPathLastNode()->m_iTotalCost / (2000*GC.getMOVE_DENOMINATOR()));
					// Unfortunately, that "2000"... well I think you know what the problem is. So maybe next time.
					int iLoadTurns = std::min(4, iPathTurns/2 - 1);
					int iMaxTransportTurns = iPathTurns - iLoadTurns - 2;

					if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, NO_UNITAI, -1, -1, -1, -1, iMoveFlags, iLoadTurns, iMaxTransportTurns))
						return;
				}
				// We have to walk.
				if (AI_goToTargetCity(iMoveFlags, MAX_INT, pTargetCity))
				{
					return;
				}

				if (bAnyWarPlan)
				{
					// We're at war, but we failed to walk to the target. Before we start wigging out, lets just check one more thing...
					if (bTargetTooStrong && iStepDistToTarget == 1)
					{
						// we're standing outside the city already, but we can't capture it and we can't pillage or choke it.
						// RI: don't do the annoying thing where you just sit there glaring menacingly
						if (bAbandonSiege && AI_retreatToCity())
							return;
						// Reinforcements are close: hold, but loot something rather than sit idle.
						if (AI_pillageRange(2, 0, iMoveFlags))
						{
							return;
						}
						if (AI_safety())
						{
							return;
						}
						getGroup()->pushMission(MISSION_SKIP);
						return;
					}

					CvCity* pTargetCity = area()->getTargetCity(getOwnerINLINE());

					if (pTargetCity != NULL)
					{
						// this is a last resort. I don't expect that we'll ever actually need it.
						// (it's a pretty ugly function, so I /hope/ we don't need it.)
						FAssertMsg(false, "AI_attackCityMove is resorting to AI_solveBlockageProblem");
						if (AI_solveBlockageProblem(pTargetCity->plot(), (GET_TEAM(getTeam()).getAtWarCount(true) == 0)))
						{
							return;
						}
					}
				}
			}
			// K-Mod end
		}
	}
	else
	{
		/* original code
		int iTargetCount = kOwner.AI_unitTargetMissionAIs(this, MISSIONAI_GROUP);
		if( ((iTargetCount * 4) > getGroup()->getNumUnits()) || ((getGroup()->getNumUnits() + iTargetCount) >= (bHuntBarbs ? 3 : AI_stackOfDoomExtra())) )
		{
			MissionAITypes eMissionAIType = MISSIONAI_GROUP;
			int iJoiners = kOwner.AI_unitTargetMissionAIs(this, &eMissionAIType, 1, getGroup(), 2);
			
			if (6*iJoiners > getGroup()->getNumUnits())
			{
				getGroup()->pushMission(MISSION_SKIP);
				return;
			}

			if (AI_safety())
			{
				return;
			}
		}*/
		// K-Mod
		int iTargetCount = kOwner.AI_unitTargetMissionAIs(this, MISSIONAI_GROUP);
		if (6*iTargetCount > getGroup()->getNumUnits())
		{
			MissionAITypes eMissionAIType = MISSIONAI_GROUP;
			int iNearbyJoiners = kOwner.AI_unitTargetMissionAIs(this, &eMissionAIType, 1, getGroup(), 2);

			if (4*iNearbyJoiners > getGroup()->getNumUnits())
			{
				getGroup()->pushMission(MISSION_SKIP);
				return;
			}

			if (AI_safety())
			{
				return;
			}
		}
		// K-Mod end

		if ((bombardRate() > 0) && noDefensiveBonus())
		{
			// BBAI Notes: Add this stack lead by bombard unit to stack probably not lead by a bombard unit
			// BBAI TODO: Some sense of minimum stack size?  Can have big stack moving 10 turns to merge with tiny stacks
			//if (AI_group(UNITAI_ATTACK_CITY, -1, -1, -1, bIgnoreFaster, true, true, /*iMaxPath*/ 10, /*bAllowRegrouping*/ true))
			if (AI_omniGroup(UNITAI_ATTACK_CITY, -1, -1, true, iMoveFlags, 10, true, getGroup()->getNumUnits() < 2, bIgnoreFaster, true, true))
			{
				return;
			}
		}
		else
		{
			//if (AI_group(UNITAI_ATTACK_CITY, AI_stackOfDoomExtra() * 2, -1, -1, bIgnoreFaster, true, true, /*iMaxPath*/ 10, /*bAllowRegrouping*/ false))
			if (AI_omniGroup(UNITAI_ATTACK_CITY, AI_stackOfDoomExtra() * 2, -1, true, iMoveFlags, 10, true, getGroup()->getNumUnits() < 2, bIgnoreFaster, false, true))
			{
				return;
			}
		}
	}

	if (plot()->getOwnerINLINE() == getOwnerINLINE() && bLandWar)
	{
		if( (GET_TEAM(getTeam()).getAtWarCount(true) > 0) )
		{
			// if no land path to enemy cities, try getting there another way
			if (AI_offensiveAirlift())
			{
				return;
			}

			if( pTargetCity == NULL )
			{
				if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, NO_UNITAI, -1, -1, -1, -1, iMoveFlags, 4))
				{
					return;
				}
			}
		}
	}

	// K-Mod
	if (AI_defendTeritory(70, iMoveFlags, 1, true))
		return;
	// K-Mod end

	if (AI_moveToStagingCity())
	{
		return;
	}

	if (AI_offensiveAirlift())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	// K-Mod
	if (AI_handleStranded())
	{
		return;
	}
	// K-Mod end

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}

void CvUnitAI::AI_attackCityLemmingMove()
{
	if (AI_cityAttack(1, 80)) 
	{ 
		return;
	} 

	if (AI_bombardCity())
	{ 
		return;
	} 

	if (AI_cityAttack(1, 0)) 
	{ 
		return;
	} 

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      03/29/10                                jdog5000      */
/*                                                                                              */
/* Unit AI                                                                                      */
/************************************************************************************************/
	if (AI_goToTargetCity(MOVE_THROUGH_ENEMY))
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
	{ 
		return;
	} 

	if (AI_anyAttack(1, 70)) 
	{ 
		return;
	} 

	if (AI_anyAttack(1, 0)) 
	{ 
		return;
	} 

	getGroup()->pushMission(MISSION_SKIP);
}


void CvUnitAI::AI_collateralMove()
{
	PROFILE_FUNC();

	// MOD - START - Non-Collateral Siege AI
	// Some siege equipment may have the ability to reduce city walls
	// but not to inflict collateral damage on troops in conventional
	// combat. This differs from Vanilla Civ4.
	// MOD - END - Non-Collateral Siege AI

	// K-Mod!
	// MOD - START - Non-Collateral Siege AI
	//if (AI_defensiveCollateral(51, 3))
	//	return;
	if (collateralDamage() > 0)
	{
		if (AI_defensiveCollateral(51, 3))
		{
			return;
		}
	}
	// MOD - END - Non-Collateral Siege AI
	// K-Mod end

	if (AI_rangeAttack())
	{
		return;
	}	
	
	if (AI_leaveAttack(1, 30, 100)) // was 20
	{
		return;
	}

	if (AI_guardCity(false, true, 1))
	{
		return;
	}

	if (AI_heal(30, 1))
	{
		return;
	}

	if (AI_cityAttack(1, 35))
	{
		return;
	}

	/*if (AI_anyAttack(1, 45, 0, 3))
	{
		return;
	}*/

	if (AI_anyAttack(1, 55, 0, 2))
	{
		return;
	}

	if (AI_anyAttack(1, 35, 0, 3))
	{
		return;
	}

	/* original bts code
	if (AI_anyAttack(1, 30, 0, 4))
	{
		return;
	}

	if (AI_anyAttack(1, 20, 5))
	{
		return;
	} */

	// K-Mod
	// MOD - START - Non-Collateral Siege AI
	if (collateralDamage() > 0)
	// MOD - END - Non-Collateral Siege AI
	{
		// count our collateral damage units on this plot
		int iTally = 0;
		CLLNode<IDInfo>* pUnitNode = plot()->headUnitNode();
		while (pUnitNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);

			if (DOMAIN_LAND == pLoopUnit->getDomainType() && pLoopUnit->getOwner() == getOwner()
				&& pLoopUnit->canMove() && pLoopUnit->collateralDamage() > 0)
			{
				iTally++;
			}

			pUnitNode = plot()->nextUnitNode(pUnitNode);
		}
		FAssert(iTally > 0);
		FAssert(collateralDamageMaxUnits() > 0);

		int iDangerModifier = 100;
		do
		{
			int iMinOdds = 80 / (3 + iTally);
			iMinOdds *= 100;
			iMinOdds /= iDangerModifier;
			if (AI_anyAttack(1, iMinOdds, 0, std::min(2*collateralDamageMaxUnits(), collateralDamageMaxUnits() + iTally - 1)))
			{
				return;
			}
			// Try again with just half the units, just in case our only problem is that we can't find a big enough target stack.
			iTally = (iTally-1)/2;
		} while (iTally > 1);
	}
	// K-Mod end

	if (AI_heal())
	{
		return;
	}

	/*if (!noDefensiveBonus())
	{
		if (AI_guardCity(false, false))
		{
			return;
		}
	}*/ // redundant

	if (AI_anyAttack(2, 55, 0, 3))
	{
		return;
	}

	if (AI_cityAttack(2, 50))
	{
		return;
	}

	/* original bts code. (check again with a stricter threshold -> a waste of time)
	if (AI_anyAttack(2, 60))
	{
		return;
	}*/
	// K-Mod
	if (area()->getAreaAIType(getTeam()) == AREAAI_OFFENSIVE)
	{
		const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
		// if more than a third of our floating defenders are collateral units, convert this one to city attack
		if (3 * kOwner.AI_totalAreaUnitAIs(area(), UNITAI_COLLATERAL) > kOwner.AI_getTotalFloatingDefenders(area()))
		{
			if (kOwner.AI_unitValue(getUnitType(), UNITAI_ATTACK_CITY, area()) > 0)
			{
				AI_setUnitAIType(UNITAI_ATTACK_CITY);
				return; // no mission pushed.
			}
		}
	}
	// K-Mod end

	//if (AI_protect(50))
	if (AI_defendTeritory(55, 0, 6)) // K-Mod
	{
		return;
	}

	if (AI_guardCity(false, true, 8)) // was 3
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	// K-Mod
	if (AI_handleStranded())
		return;
	// K-Mod end

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}

void CvUnitAI::AI_pillageMove()
{
	PROFILE_FUNC();

	if (AI_guardCity(false, true, 2)) // was 1
	{
		return;
	}

	if (AI_heal(30, 1))
	{
		return;
	}

	// BBAI TODO: Shadow ATTACK_CITY stacks and pillage

	//join any city attacks in progress
	if (plot()->isOwned() && plot()->getOwnerINLINE() != getOwnerINLINE())
	{
		if (AI_groupMergeRange(UNITAI_ATTACK_CITY, 1, true, true))
		{
			return;
		}
	}
	
	/*if (AI_cityAttack(1, 55))
	{
		return;
	}*/

	// K-Mod. Pillage units should focus on pillaging, when possible.
	// note: having 2 moves doesn't necessarily mean we can move & pillage in the same turn, but it's a good enough approximation.
	if (AI_pillageRange(getGroup()->baseMoves() > 1 ? 1 : 0, 11))
	{
		return;
	}
	// K-Mod end

	if (AI_anyAttack(1, 65))
	{
		return;
	}

	if (!noDefensiveBonus())
	{
		if (AI_guardCity(false, false))
		{
			return;
		}
	}

	if (AI_pillageRange(3, 11))
	{
		return;
	}
	
	if (AI_choke(1))
	{
		return;
	}

	if (AI_pillageRange(1))
	{
		return;
	}

	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, UNITAI_ATTACK, -1, -1, -1, -1, MOVE_SAFE_TERRITORY, 4))
		{
			return;
		}
	}

	if (AI_heal(50, 3))
	{
		return;
	}

	if (!isEnemy(plot()->getTeam()))
	{
		if (AI_heal())
		{
			return;
		}
	}

	//if (AI_group(UNITAI_PILLAGE, /*iMaxGroup*/ 1, /*iMaxOwnUnitAI*/ 1, -1, /*bIgnoreFaster*/ true, false, false, /*iMaxPath*/ 3))
	if (AI_group(UNITAI_PILLAGE, /*iMaxGroup*/ 2, /*iMaxOwnUnitAI*/ 1, -1, /*bIgnoreFaster*/ true, false, false, /*iMaxPath*/ 3)) // K-Mod. (later, I might tell counter units to join up.)
	{
		return;
	}

	if ((area()->getAreaAIType(getTeam()) == AREAAI_OFFENSIVE) || isEnemy(plot()->getTeam()))
	{
		if (AI_pillage(20))
		{
			return;
		}
	}

	if (AI_heal())
	{
		return;
	}

	if (AI_guardCity(false, true, 3))
	{
		return;
	}

	if (AI_offensiveAirlift())
	{
		return;
	}

	if (AI_travelToUpgradeCity())
	{
		return;
	}

	if (!isHuman() && plot()->isCoastalLand() && GET_PLAYER(getOwnerINLINE()).AI_unitTargetMissionAIs(this, MISSIONAI_PICKUP) > 0
		 /*  f1rpo (advc.046): SKIP w/o setting eMissionAI would make the group
			 forget that it's stranded, and then AI_pickupStranded won't find it. */
		&& !getGroup()->isStranded())
	{
		getGroup()->pushMission(MISSION_SKIP);
		return;
	}

	// K-Mod
	if (plot()->getTeam() == getTeam() && AI_defendTeritory(55, 0, 3, true))
		return;

	if (AI_handleStranded())
		return;
	// K-Mod end

	if (AI_patrol())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_reserveMove()
{
	PROFILE_FUNC();

	// K-Mod
	if (AI_guardCityOnlyDefender())
		return;
	// K-Mod end
	
	if (AI_rangeAttack())
	{
		return;
	}	

	bool bDanger = (GET_PLAYER(getOwnerINLINE()).AI_getAnyPlotDanger(plot(), 3));

	/* original bts code
	if (bDanger && AI_leaveAttack(2, 55, 130))
	{
		return;
	} */
	// K-Mod
	if (plot()->getTeam() == getTeam() && (bDanger || area()->getAreaAIType(getTeam()) != AREAAI_NEUTRAL))
	{
		if (bDanger && plot()->isCity())
		{
			if (AI_leaveAttack(1, 55, 110))
				return;
		}
		else
		{
			if (AI_defendTeritory(65, 0, 2, true))
				return;
		}
	}
	else
	{
		if (AI_anyAttack(1, 65))
			return;
	}
	// K-Mod end

	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		if (AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, UNITAI_SETTLE, -1, -1, 1, -1, MOVE_SAFE_TERRITORY))
		{
			return;
		}
		if (AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, UNITAI_WORKER, -1, -1, 1, -1, MOVE_SAFE_TERRITORY))
		{
			return;
		}
	}

	//if (!bDanger)
	if (!bDanger || !plot()->isOwned()) // K-Mod
	{
		if (AI_group(UNITAI_SETTLE, 2, -1, -1, false, false, false, 3, true))
		{
			return;
		}
	}

	if (AI_guardCity(true))
	{
		return;
	}

	if (!noDefensiveBonus())
	{
		if (AI_guardFort(false))
		{
			return;
		}
	}

	if (AI_guardCityAirlift())
	{
		return;
	}

	if (AI_guardCity(false, true, 2)) // was 1
	{
		return;
	}

	if (AI_guardCitySite())
	{
		return;
	}

	if (!noDefensiveBonus())
	{
		if (AI_guardFort(true))
		{
			return;
		}

		if (AI_guardBonus(15))
		{
			return;
		}
	}

	if (AI_heal(30, 1))
	{
		return;
	}

	/*if (bDanger)
	{
		if (AI_cityAttack(1, 55))
		{
			return;
		}

		if (AI_anyAttack(1, 60))
		{
			return;
		}
	}

	if (!noDefensiveBonus())
	{
		if (AI_guardCity(false, false))
		{
			return;
		}
	}*/ // disabled by K-Mod. (redundant)
	
	if (bDanger)
	{
		/*if (AI_cityAttack(3, 45))
		{
			return;
		}*/

		if (AI_anyAttack(3, 50))
		{
			return;
		}
	}

	//if (AI_protect(45))
	if (AI_defendTeritory(45, 0, 8)) // K-Mod
	{
		return;
	}

	//if (AI_guardCity(false, true, 3))
	if (AI_guardCity(false, true)) // K-Mod
	{
		return;
	}

	if (AI_defend())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	// K-Mod
	if (AI_handleStranded())
		return;
	// K-Mod end

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_counterMove()
{
	PROFILE_FUNC();

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      03/03/10                                jdog5000      */
/*                                                                                              */
/* Unit AI, Settler AI                                                                          */
/************************************************************************************************/
	// Should never have group lead by counter unit
	if( getGroup()->getNumUnits() > 1 )
	{
		UnitAITypes eGroupAI = getGroup()->getHeadUnitAI();
		if( eGroupAI == AI_getUnitAIType() )
		{
			if( plot()->isCity() && plot()->getOwnerINLINE() == getOwnerINLINE() )
			{
				//FAssert(false); // just interested in when this happens, not a problem
				getGroup()->AI_separate(); // will change group
				return;
			}
		}
	}

	if( !(plot()->isOwned()) )
	{
		if( AI_groupMergeRange(UNITAI_SETTLE, 2, true, false, false) )
		{
			return;
		}
	}

	if (AI_rangeAttack())
	{
		return;
	}

	// K-Mod
	bool bDanger = GET_PLAYER(getOwnerINLINE()).AI_getAnyPlotDanger(plot(), 3);
	if (bDanger && plot()->getTeam() == getTeam())
	{
		if (plot()->isCity())
		{
			if (AI_leaveAttack(1, 65, 115))
				return;
		}
		else
		{
			if (AI_defendTeritory(70, 0, 2, true))
				return;
		}
	}
	// K-Mod end

	//if (AI_guardCity(false, true, 1))
	if (AI_guardCity(false, true, 2)) // K-Mod
	{
		return;
	}
	
	if (getSameTileHeal() > 0)
	{
		if (!canAttack())
		{
			// Don't restrict to groups carrying cargo ... does this apply to any units in standard bts anyway?
			if (AI_shadow(UNITAI_ATTACK_CITY, -1, 21, false, false, 4))
			{
				return;
			}
		}
	}

	AreaAITypes eAreaAIType = area()->getAreaAIType(getTeam());

	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		if( !bDanger )
		{
			if (plot()->isCity())
			{
				if ((eAreaAIType == AREAAI_ASSAULT) || (eAreaAIType == AREAAI_ASSAULT_ASSIST))
				{
					if (AI_offensiveAirlift())
					{
						return;
					}
				}
			}
		
			if( (eAreaAIType == AREAAI_ASSAULT) || (eAreaAIType == AREAAI_ASSAULT_ASSIST) || (eAreaAIType == AREAAI_ASSAULT_MASSING) )
			{
				if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, UNITAI_ATTACK_CITY, -1, -1, -1, -1, MOVE_SAFE_TERRITORY, 4))
				{
					return;
				}

				if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, UNITAI_ATTACK, -1, -1, -1, -1, MOVE_SAFE_TERRITORY, 4))
				{
					return;
				}
			}
		}

		/*if (!noDefensiveBonus())
		{
			if (AI_guardCity(false, false))
			{
				return;
			}
		} */ // disabled by K-Mod. This is redundant.
	}

	//join any city attacks in progress
	if (plot()->getOwnerINLINE() != getOwnerINLINE())
	{
		if (AI_groupMergeRange(UNITAI_ATTACK_CITY, 1, true, true))
		{
			return;
		}
	}

	if (bDanger)
	{
		/*if (AI_cityAttack(1, 35))
		{
			return;
		}*/ // disabled by K-Mod

		if (AI_anyAttack(1, 40))
		{
			return;
		}
	}
	
	bool bIgnoreFasterStacks = false;
	if (GET_PLAYER(getOwnerINLINE()).AI_isDoStrategy(AI_STRATEGY_LAND_BLITZ))
	{
		if (area()->getAreaAIType(getTeam()) != AREAAI_ASSAULT)
		{
			bIgnoreFasterStacks = true;
		}
	}

	if (AI_group(UNITAI_ATTACK_CITY, /*iMaxGroup*/ -1, 2, -1, bIgnoreFasterStacks, /*bIgnoreOwnUnitType*/ true, /*bStackOfDoom*/ true, /*iMaxPath*/ 6))
	{
		return;
	}
	
	bool bFastMovers = (GET_PLAYER(getOwnerINLINE()).AI_isDoStrategy(AI_STRATEGY_FASTMOVERS));
	if (AI_group(UNITAI_ATTACK, /*iMaxGroup*/ 2, -1, -1, bFastMovers, /*bIgnoreOwnUnitType*/ true, /*bStackOfDoom*/ true, /*iMaxPath*/ 5))
	{
		return;
	}

	// BBAI TODO: merge with nearby pillage
	
	//if (AI_guardCity(false, true, 3))
	if (AI_guardCity(true, true, 5)) // K-Mod
	{
		return;
	}

	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		if( !bDanger )
		{
			if( (eAreaAIType != AREAAI_DEFENSIVE) )
			{
				if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, UNITAI_ATTACK_CITY, -1, -1, -1, -1, MOVE_SAFE_TERRITORY, 4))
				{
					return;
				}

				if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, UNITAI_ATTACK, -1, -1, -1, -1, MOVE_SAFE_TERRITORY, 4))
				{
					return;
				}
			}
		}
	}

	if (AI_heal())
	{
		return;
	}

	if (AI_offensiveAirlift())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	// K-Mod
	if (AI_handleStranded())
		return;
	// K-Mod end

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
}


void CvUnitAI::AI_cityDefenseMove()
{
	PROFILE_FUNC();

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      08/20/09                                jdog5000      */
/*                                                                                              */
/* Unit AI, Efficiency                                                                          */
/************************************************************************************************/
	//bool bDanger = (GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 3) > 0);
	bool bDanger = (GET_PLAYER(getOwnerINLINE()).AI_getAnyPlotDanger(plot(), 3));
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      09/18/09                                jdog5000      */
/*                                                                                              */
/* Settler AI                                                                                   */
/************************************************************************************************/
	if( !(plot()->isOwned()) )
	{
		if (AI_group(UNITAI_SETTLE, 1, -1, -1, false, false, false, 2, true))
		{
			return;
		}
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

	if (bDanger)
	{
		if (AI_leaveAttack(1, 70, 140)) // was ,,175
		{
			return;
		}

		if (AI_chokeDefend())
		{
			return;
		}
	}

	// MOD - START - RI - Island Foothold AI
	// A colonial settler convoy may TAKE a garrison unit from the city that built it. The city it leaves is
	// on a developed, defended continent; the colony it escorts is landing on a barbarian shore with
	// nothing at all - so the unit is worth more in the hold than on the walls. The stock load further down
	// cannot supply one, for two separate reasons:
	//   - it runs AFTER AI_guardCityBestDefender, so a city's best (or only) defender never goes. For a
	//     small civ that is every defender it has, which is why colonies were founded literally unguarded.
	//   - it passes iMaxCargoSpace = 1, which AI_findTransport reads as "the transport must be nearly
	//     FULL". A four-berth hull carrying a single settler has three free berths and is never even
	//     considered - measured, 234 convoys sailed at cargo 3/4 with no defender aboard.
	// Hence this runs BEFORE the guard calls and places no cap on free space. It keeps a floor of one
	// defender in the city so nowhere is stripped bare, and only fires while the strategy is running.
	if (!bDanger && plot()->isCity() && plot()->getOwnerINLINE() == getOwnerINLINE()
		&& AI_ISLAND_FOOTHOLD_ENABLE > 0
		&& GET_PLAYER(getOwnerINLINE()).AI_isDoStrategy(AI_STRATEGY_COLONIAL)
		&& plot()->plotCount(PUF_isUnitAIType, UNITAI_CITY_DEFENSE, -1, getOwnerINLINE()) > 1)
	{
		if (AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, UNITAI_SETTLE, -1, -1, -1, -1, MOVE_SAFE_TERRITORY, 1))
		{
			return;
		}
	}
	// MOD - END - RI - Island Foothold AI

	// MOD - START - RI - Settler Escort
	// Runs before the guard calls below, which would otherwise keep every defender at home while the city
	// is at its minimum garrison - for a young city, always.
	if (!bDanger && AI_joinWaitingSettler())
	{
		return;
	}
	// MOD - END - RI - Settler Escort

	if (AI_guardCityBestDefender())
	{
		return;
	}

	if (!bDanger)
	{
		if (plot()->getOwnerINLINE() == getOwnerINLINE())
		{
			if (AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, UNITAI_SETTLE, -1, -1, 1, -1, MOVE_SAFE_TERRITORY, 1))
			{
				return;
			}
		}
	}
	
	if (AI_guardCityMinDefender(true))
	{
		return;
	}

	if (AI_guardCity(true))
	{
		return;
	}
	
	if (!bDanger)
	{
		if (AI_group(UNITAI_SETTLE, /*iMaxGroup*/ 1, -1, -1, false, false, false, /*iMaxPath*/ 2, /*bAllowRegrouping*/ true))
		{
			return;
		}

		if (AI_group(UNITAI_SETTLE, /*iMaxGroup*/ 2, -1, -1, false, false, false, /*iMaxPath*/ 2, /*bAllowRegrouping*/ true))
		{
			return;
		}

		if (plot()->getOwnerINLINE() == getOwnerINLINE())
		{
			if (AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, UNITAI_SETTLE, -1, -1, 1, -1, MOVE_SAFE_TERRITORY))
			{
				return;
			}
		}
	}

	AreaAITypes eAreaAI = area()->getAreaAIType(getTeam());
	if ((eAreaAI == AREAAI_ASSAULT) || (eAreaAI == AREAAI_ASSAULT_MASSING) || (eAreaAI == AREAAI_ASSAULT_ASSIST))
	{
		if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, UNITAI_ATTACK_CITY, -1, -1, -1, 0, MOVE_SAFE_TERRITORY))
		{
			return;
		}
	}

	if ((AI_getBirthmark() % 4) == 0)
	{
		if (AI_guardFort())
		{
			return;
		}
	}

	if (AI_guardCityAirlift())
	{
		return;
	}

	if (AI_guardCity(false, true, 1))
	{
		return;
	}

	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		if (AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, UNITAI_SETTLE, 3, -1, -1, -1, MOVE_SAFE_TERRITORY))
		{
			// will enter here if in danger
			return;
		}
	}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      04/02/10                                jdog5000      */
/*                                                                                              */
/* City AI                                                                                      */
/************************************************************************************************/
	//join any city attacks in progress
	/*if (plot()->getOwnerINLINE() != getOwnerINLINE())
	{
		if (AI_groupMergeRange(UNITAI_ATTACK_CITY, 1, true, true))
		{
			return;
		}
	}*/ // disabled by K-Mod (how often do you think this is going to help us?)
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

	if (AI_guardCity(false, true))
	{
		return;
	}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      03/04/10                                jdog5000      */
/*                                                                                              */
/* Unit AI                                                                                      */
/************************************************************************************************/
	if (!isBarbarian() && ((area()->getAreaAIType(getTeam()) == AREAAI_OFFENSIVE) || (area()->getAreaAIType(getTeam()) == AREAAI_MASSING)))
	{
		bool bIgnoreFaster = false;
		if (GET_PLAYER(getOwnerINLINE()).AI_isDoStrategy(AI_STRATEGY_LAND_BLITZ))
		{
			if (area()->getAreaAIType(getTeam()) != AREAAI_ASSAULT)
			{
				bIgnoreFaster = true;
			}
		}

		if (AI_group(UNITAI_ATTACK_CITY, -1, 2, 4, bIgnoreFaster))
		{
			return;
		}
	}

	if (area()->getAreaAIType(getTeam()) == AREAAI_ASSAULT)
	{
		if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, UNITAI_ATTACK_CITY, 2, -1, -1, 1, MOVE_SAFE_TERRITORY))
		{
			return;
		}
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

	if (AI_retreatToCity())
	{
		return;
	}

	// K-Mod
	if (AI_handleStranded())
		return;
	// K-Mod end

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_cityDefenseExtraMove()
{
	PROFILE_FUNC();

	CvCity* pCity;

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      09/18/09                                jdog5000      */
/*                                                                                              */
/* Settler AI                                                                                   */
/************************************************************************************************/
	if( !(plot()->isOwned()) )
	{
		if (AI_group(UNITAI_SETTLE, 1, -1, -1, false, false, false, 1, true))
		{
			return;
		}
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

	if (AI_leaveAttack(2, 55, 150))
	{
		return;
	}
	
	if (AI_chokeDefend())
	{
		return;
	}

	if (AI_guardCityBestDefender())
	{
		return;
	}

	if (AI_guardCity(true))
	{
		return;
	}

	if (AI_group(UNITAI_SETTLE, /*iMaxGroup*/ 1, -1, -1, false, false, false, /*iMaxPath*/ 2, /*bAllowRegrouping*/ true))
	{
		return;
	}

	if (AI_group(UNITAI_SETTLE, /*iMaxGroup*/ 2, -1, -1, false, false, false, /*iMaxPath*/ 2, /*bAllowRegrouping*/ true))
	{
		return;
	}

	pCity = plot()->getPlotCity();

	if ((pCity != NULL) && (pCity->getOwnerINLINE() == getOwnerINLINE())) // XXX check for other team?
	{
		if (plot()->plotCount(PUF_canDefendGroupHead, -1, -1, getOwnerINLINE(), NO_TEAM, PUF_isUnitAIType, AI_getUnitAIType()) == 1)
		{
			getGroup()->pushMission(MISSION_SKIP);
			return;
		}
	}

	if (AI_guardCityAirlift())
	{
		return;
	}

	if (AI_guardCity(false, true, 1))
	{
		return;
	}

	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		if (AI_load(UNITAI_SETTLER_SEA, MISSIONAI_LOAD_SETTLER, UNITAI_SETTLE, 3, -1, -1, -1, MOVE_SAFE_TERRITORY, 3))
		{
			return;
		}
	}

	if (AI_guardCity(false, true))
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


// MOD - START - Fortification Units
void CvUnitAI::AI_fortificationMove()
{
	AI_rangeAttackOrSkip();

	// Note: Enablie this and check it over if we ever have transportable fortifications
	/*
	if (AI_guardCityAirlift())
	{
		return;
	}
	*/

	return;
}
// MOD - END - Fortification Units


void CvUnitAI::AI_exploreMove()
{
	PROFILE_FUNC();

	if (!isHuman() && canAttack())
	{
		/*if (AI_cityAttack(1, 60))
		{
			return;
		}*/ // disabled by K-Mod

		if (AI_anyAttack(1, 70))
		{
			return;
		}
	}
	// MOD - START - Advanced Automations
/************************************************************************************************/
/* Afforess	                  Start		 06/20/10                                               */
/*                                                                                              */
/*                                                                                              */
/************************************************************************************************/
/*
	if (getDamage() > 0)
	{
		if ((plot()->getFeatureType() == NO_FEATURE) || (GC.getFeatureInfo(plot()->getFeatureType()).getTurnDamage() == 0))
		{
			getGroup()->pushMission(MISSION_HEAL);
			return;
		}
	}
*/
	{
		if (getDamage() > 0)
		{
			// MOD - START - Feature Damage Immunity
			if ((plot()->getFeatureType() == NO_FEATURE) || (GC.getFeatureInfo(plot()->getFeatureType()).getTurnDamage() == 0) || getGroup()->isImmuneToDamageFromFeature(plot()->getFeatureType()))
			// MOD - END - Feature Damage Immunity
			{
				getGroup()->pushMission(MISSION_HEAL);
				return;
			}
		}
	}
/************************************************************************************************/
/* Afforess	                     END                                                            */
/************************************************************************************************/
	// MOD - END - Advanced Automations


	if (!isHuman())
	{
		//if (AI_pillageRange(1))
		if (AI_pillageRange(3, 10)) // K-Mod
		{
			return;
		}

		if (AI_cityAttack(3, 80))
		{
			return;
		}
	}

	if (AI_goody(4))
	{
		return;
	}

	if (AI_exploreRange(3))
	{
		return;
	}

	if (!isHuman())
	{
		if (AI_pillageRange(3))
		{
			return;
		}
	}

	if (AI_explore())
	{
		return;
	}

	if (!isHuman())
	{
		if (AI_pillage())
		{
			return;
		}
	}

	if (!isHuman())
	{
		if (AI_travelToUpgradeCity())
		{
			return;
		}
	}

	if (!isHuman() && (AI_getUnitAIType() == UNITAI_EXPLORE))
	{
		if (GET_PLAYER(getOwnerINLINE()).AI_totalAreaUnitAIs(area(), UNITAI_EXPLORE) > GET_PLAYER(getOwnerINLINE()).AI_neededExplorers(area()))
		{
			if (GET_PLAYER(getOwnerINLINE()).calculateUnitCost() > 0)
			{
				// K-Mod. Maybe we can still use this unit.
				if (GET_PLAYER(getOwnerINLINE()).AI_unitValue(getUnitType(), UNITAI_ATTACK, area()) > 0)
				{
					AI_setUnitAIType(UNITAI_ATTACK);
				}
				else
				// K-Mod end
				{
					scrap();
				}
				return;
			}
		}
	}
	// K-Mod
	if (AI_handleStranded())
		return;
	// K-Mod end

	if (AI_patrol())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_missionaryMove()
{
	PROFILE_FUNC();

	// K-Mod. Split up groups of automated missionaries - automate them individually.
	if (getGroup()->getNumUnits() > 1)
	{
		AutomateTypes eAutomate = getGroup()->getAutomateType();
		FAssert(isHuman() && eAutomate != NO_AUTOMATE);

		CLLNode<IDInfo>* pEntityNode = getGroup()->headUnitNode();
		while (pEntityNode)
		{
			CvUnit* pLoopUnit = ::getUnit(pEntityNode->m_data);
			pEntityNode = getGroup()->nextUnitNode(pEntityNode);

			if (pLoopUnit->canAutomate(eAutomate))
			{
				pLoopUnit->joinGroup(0, true);
				pLoopUnit->automate(eAutomate);
			}
		}
		return;
	}
	// K-Mod end

	// MOD - START - RI - Religion Rework: rally the faithful when that beats the best conversion
	int iRallyValue = 0;
	AI_rallyFaithful(true, &iRallyValue);
	if (AI_spreadReligion(iRallyValue))
	{
		return;
	}
	if (iRallyValue > 0 && AI_rallyFaithful(false))
	{
		return;
	}
	// MOD - END - RI - Religion Rework

	if (AI_spreadCorporation())
	{
		return;
	}

	if (!isHuman() || (isAutomated() && GET_TEAM(getTeam()).getAtWarCount(true) == 0))
	{
		if (!isHuman() || (getGameTurnCreated() < GC.getGame().getGameTurn()))
		{
			if (AI_spreadReligionAirlift())
			{
				return;
			}
			if (AI_spreadCorporationAirlift())
			{
				return;
			}
		}
		
		if (!isHuman())
		{
			/*if (AI_load(UNITAI_MISSIONARY_SEA, MISSIONAI_LOAD_SPECIAL, NO_UNITAI, -1, -1, -1, 0, MOVE_SAFE_TERRITORY))
			{
				return;
			}*/

			if (AI_load(UNITAI_MISSIONARY_SEA, MISSIONAI_LOAD_SPECIAL, NO_UNITAI, -1, -1, -1, 0, MOVE_NO_ENEMY_TERRITORY))
			{
				return;
			}
		}
	}

	//if (AI_retreatToCity())
	if (AI_retreatToCity(false, true)) // K-Mod
	{
		return;
	}

	// K-Mod
	if (AI_handleStranded())
		return;
	// K-Mod end

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}

// MOD - START - Inquisition
void CvUnitAI::AI_inquisitorMove()
{
	PROFILE_FUNC();

	// MOD - RI - Religion Rework: a secular agitator chooses among its three orders
	if (isSecularAgitator() ? AI_agitatorMove() : AI_removeReligion())
	{
		return;
	}

	if (!isHuman() || (isAutomated() && GET_TEAM(getTeam()).getAtWarCount(true) == 0))
	{
		if (!isHuman())
		{
			if (AI_load(UNITAI_INQUISITOR_SEA, MISSIONAI_LOAD_SPECIAL, NO_UNITAI, -1, -1, -1, 0, MOVE_SAFE_TERRITORY))
			{
				return;
			}

			if (AI_load(UNITAI_INQUISITOR_SEA, MISSIONAI_LOAD_SPECIAL, NO_UNITAI, -1, -1, -1, 0, MOVE_NO_ENEMY_TERRITORY))
			{
				return;
			}
		}
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if( getGroup()->isStranded() )
	{
		if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, NO_UNITAI, -1, -1, -1, -1, MOVE_NO_ENEMY_TERRITORY, 1))
		{
			return;
		}
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}
// MOD - END - Inquisition


void CvUnitAI::AI_prophetMove()
{
	PROFILE_FUNC();

	/* original bts code
	// MOD - START - Improved Construction AI
	//if (AI_construct(1))
	if (AI_construct())
	{
		return;
	}
	// MOD - END - Improved Construction AI


	if (AI_discover(true, true))
	{
		return;
	}

	// MOD - START - Improved Construction AI
	//if (AI_construct(3))
	//{
	//	return;
	//}
	// MOD - END - Improved Construction AI

	
	int iGoldenAgeValue = (GET_PLAYER(getOwnerINLINE()).AI_calculateGoldenAgeValue() / (GET_PLAYER(getOwnerINLINE()).unitsRequiredForGoldenAge()));
	int iDiscoverValue = std::max(1, getDiscoverResearch(NO_TECH));

	if (((iGoldenAgeValue * 100) / iDiscoverValue) > 60)
	{
        if (AI_goldenAge())
        {
            return;
        }

        if (iDiscoverValue > iGoldenAgeValue)
        {
            if (AI_discover())
            {
                return;
            }
            if (GET_PLAYER(getOwnerINLINE()).getUnitClassCount(getUnitClassType()) > 1)
            {
                if (AI_join())
                {
                    return;
                }
            }
        }
	}
	else
	{
		if (AI_discover())
		{
			return;
		}

		if (AI_join())
		{
			return;
		}
	} */
	// K-Mod
	if (AI_greatPersonMove())
		return;

	/* original bts code
	if ((GET_PLAYER(getOwnerINLINE()).AI_getAnyPlotDanger(plot(), 2)) ||
		(getGameTurnCreated() < (GC.getGameINLINE().getGameTurn() - 25))) */
	if (GET_PLAYER(getOwnerINLINE()).AI_getAnyPlotDanger(plot(), 2)) // K-Mod (there are good reasons for saving a great person)
	{
		if (AI_discover())
		{
			return;
		}
	}

	if (AI_retreatToCity())
	{
		return;
	}

	// K-Mod
	if (AI_handleStranded())
		return;
	// K-Mod end

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_artistMove()
{
	PROFILE_FUNC();

	/* original bts code
	if (AI_artistCultureVictoryMove())
	{
	    return;
	}

	if (AI_construct())
	{
		return;
	}

	if (AI_discover(true, true))
	{
		return;
	}

	if (AI_greatWork())
	{
		return;
	}

	int iGoldenAgeValue = (GET_PLAYER(getOwnerINLINE()).AI_calculateGoldenAgeValue() / (GET_PLAYER(getOwnerINLINE()).unitsRequiredForGoldenAge()));
	int iDiscoverValue = std::max(1, getDiscoverResearch(NO_TECH));

	if (((iGoldenAgeValue * 100) / iDiscoverValue) > 60)
	{
        if (AI_goldenAge())
        {
            return;
        }

        if (iDiscoverValue > iGoldenAgeValue)
        {
            if (AI_discover())
            {
                return;
            }
            if (GET_PLAYER(getOwnerINLINE()).getUnitClassCount(getUnitClassType()) > 1)
            {
                if (AI_join())
                {
                    return;
                }
            }
        }
	}
	else
	{
		if (AI_discover())
		{
			return;
		}

		if (AI_join())
		{
			return;
		}
	} */

	/* original bts code
	if ((GET_PLAYER(getOwnerINLINE()).AI_getAnyPlotDanger(plot(), 2)) ||
		(getGameTurnCreated() < (GC.getGameINLINE().getGameTurn() - 25))) */

	// K-Mod
	if (AI_greatPersonMove())
		return;

	if (GET_PLAYER(getOwnerINLINE()).AI_getAnyPlotDanger(plot(), 2))
	{
		if (AI_discover())
		{
			return;
		}
	}
	// K-Mod end

	if (AI_retreatToCity())
	{
		return;
	}

	// K-Mod
	if (AI_handleStranded())
		return;
	// K-Mod end

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_scientistMove()
{
	PROFILE_FUNC();

	/* original bts code
	if (AI_discover(true, true))
	{
		return;
	}

	if (AI_construct(MAX_INT, 1))
	{
		return;
	}
	if (GET_PLAYER(getOwnerINLINE()).getCurrentEra() < 3)
	{
		if (AI_join(2))
		{
			return;
		}		
	}
	
	// MOD - START - Improved Construction AI
	if ((GET_PLAYER(getOwnerINLINE()).getCurrentEra() <= (GC.getNumEraInfos() / 2)) || (GC.getGameINLINE().getSorenRandNum(5, "AI Scientist Construct") == 0))
	// MOD - END - Improved Construction AI
	{
		if (AI_construct())
		{
			return;
		}
	}

	int iGoldenAgeValue = (GET_PLAYER(getOwnerINLINE()).AI_calculateGoldenAgeValue() / (GET_PLAYER(getOwnerINLINE()).unitsRequiredForGoldenAge()));
	int iDiscoverValue = std::max(1, getDiscoverResearch(NO_TECH));

	if (((iGoldenAgeValue * 100) / iDiscoverValue) > 60)
	{
        if (AI_goldenAge())
        {
            return;
        }

        if (iDiscoverValue > iGoldenAgeValue)
        {
            if (AI_discover())
            {
                return;
            }
            if (GET_PLAYER(getOwnerINLINE()).getUnitClassCount(getUnitClassType()) > 1)
            {
                if (AI_join())
                {
                    return;
                }
            }
        }
	}
	else
	{
		if (AI_discover())
		{
			return;
		}

		if (AI_join())
		{
			return;
		}
	}

	if ((GET_PLAYER(getOwnerINLINE()).AI_getAnyPlotDanger(plot(), 2)) ||
		(getGameTurnCreated() < (GC.getGameINLINE().getGameTurn() - 25)))
	{
		if (AI_discover())
		{
			return;
		}
	} */
	// K-Mod
	if (AI_greatPersonMove())
		return;

	if (GET_PLAYER(getOwnerINLINE()).AI_getAnyPlotDanger(plot(), 2))
	{
		if (AI_discover())
		{
			return;
		}
	}
	// K-Mod end

	if (AI_retreatToCity())
	{
		return;
	}

	// K-Mod
	if (AI_handleStranded())
		return;
	// K-Mod end

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


// MOD - RI: group-centric medic drafting. Rather than each general grabbing its nearest stack (assignment then depends on unit-processing order), each qualifying offensive stack "drafts" the
// closest AVAILABLE medic-general. This general acts only if it's that closest one for some stack; otherwise it defers, so the nearest general wins regardless of processing order. Distance is cheap
// step-distance; the actual move still paths with MOVE_IGNORE_DANGER.
// Count at which RI's Congestion system first penalises a (eTeam, land) stack -- i.e. the onset of any logistic penalty --
// under the in- or out-of-city rules the CALLER selects to match the stack's ROLE (not its current tile): a city-attack
// stack fights in the open field, so it is bound by the out-of-city onset even while still mustering inside a city; a
// defender is bound by the in-city onset. MAX_INT when congestion doesn't apply.
static int RI_congestionOnset(TeamTypes eTeam, bool bIsCity)
{
	const CvDomainInfo& kDomain = GC.getDomainInfo(DOMAIN_LAND);
	int iNumTypes = kDomain.getNumCongestionTypes(bIsCity);
	if (iNumTypes == 0)
		return MAX_INT;
	int iThreshold = bIsCity ? GET_TEAM(eTeam).getInsideCityCongestionThreshold()
	                         : GET_TEAM(eTeam).getOutsideCityCongestionThreshold();
	int iLowestMin = MAX_INT;
	for (int iI = 0; iI < iNumTypes; iI++)
	{
		const CvCongestionInfo& kCongestion = GC.getCongestionInfo((CongestionTypes)kDomain.getCongestionTypes(bIsCity, iI));
		iLowestMin = std::min(iLowestMin, kCongestion.getMinUnits() + iThreshold);
	}
	return iLowestMin;
}

bool CvUnitAI::AI_medicDraftAndShadow(int iMaxPath)
{
	CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());
	int iLoop;

	// Available medic-generals: reserved half, heal-capable, NOT already escorting a forward stack.
	// A general on home city-defense counts as available (assault outranks garrison duty); one already shadowing a deployed stack does not (assault stacks don't steal each other's medics).
	std::vector<CvUnit*> aMedics;
	for (CvUnit* pU = kOwner.firstUnit(&iLoop); pU != NULL; pU = kOwner.nextUnit(&iLoop))
	{
		if (pU->AI_getUnitAIType() != UNITAI_GENERAL)
			continue;
		if (pU->getSameTileHeal() <= 0 && pU->getAdjacentTileHeal() <= 0)
			continue;
		if (((CvUnitAI*)pU)->AI_getBirthmark() % 2 != 0)
			continue;
		if (pU->getGroup()->AI_getMissionAIType() == MISSIONAI_SHADOW && pU->plot()->getTeam() != pU->getTeam())
			continue; // already escorting a forward stack
		aMedics.push_back(pU);
	}

	CvUnit* pBestTarget = NULL;
	int iBestDist = MAX_INT;
	for (CvSelectionGroup* pGroup = kOwner.firstSelectionGroup(&iLoop); pGroup != NULL; pGroup = kOwner.nextSelectionGroup(&iLoop))
	{
		CvUnit* pHead = pGroup->getHeadUnit();
		if (pHead == NULL)
			continue;
		MissionAITypes eMissionAI = pGroup->AI_getMissionAIType();
		bool bQualifies = (eMissionAI == MISSIONAI_ASSAULT || eMissionAI == MISSIONAI_COUNTER_ATTACK || eMissionAI == MISSIONAI_CHOKE);
		// In territory that isn't ours, a stack still consolidating (MISSIONAI_GROUP) is likely an
		// attack stack being reinforced, and one healing (MISSIONAI_HEAL) is a hurt forward stack --
		// both want a medic. (At home these are just mustering/resting, so they don't qualify.)
		if (!bQualifies && (eMissionAI == MISSIONAI_GROUP || eMissionAI == MISSIONAI_HEAL) && pHead->plot()->getTeam() != getTeam())
			bQualifies = true;
		if (!bQualifies)
			continue;
		// Guard: never newly target a stack already in enemy territory -- a lone GG can't safely reach it. (One already
		// shadowing the stack before it crossed over stays glued via the AI_generalMove retention path.)
		if (isEnemy(pHead->plot()->getTeam(), pHead->plot()))
			continue;
		// Guard: only bother with stacks big enough to actually suffer Congestion penalties. A sub-onset stack is undersized
		// -- more likely to be wiped (taking the lone GG with it) and doesn't really need the healing. A city-attack stack is
		// bound by the OUT-of-city onset (it fights in the open field), even while still mustering inside a city.
		{
			int iOnset = RI_congestionOnset(getTeam(), false);
			if (iOnset != MAX_INT && pHead->plot()->getCombatUnitDomainCount(getTeam(), DOMAIN_LAND) < iOnset)
				continue;
		}
		if (pGroup->baseMoves() > getGroup()->baseMoves())                          // can't keep up
			continue;
		if (pHead->plot()->isVisibleEnemyUnit(this))                                // enemy on its tile
			continue;
		if (kOwner.AI_unitTargetMissionAIs(pHead, MISSIONAI_SHADOW, getGroup()) > 0) // already has a medic
			continue;

		// Closest available medic to this stack (tie-break: lower unit id).
		CvUnit* pClosest = NULL;
		int iClosest = MAX_INT;
		for (int i = 0; i < (int)aMedics.size(); i++)
		{
			CvUnit* pU = aMedics[i];
			if (pU->area() != pHead->area())   // land general can't reach another landmass
				continue;
			int d = stepDistance(pU->getX_INLINE(), pU->getY_INLINE(), pHead->getX_INLINE(), pHead->getY_INLINE());
			if (pClosest == NULL || d < iClosest || (d == iClosest && pU->getID() < pClosest->getID()))
			{
				iClosest = d;
				pClosest = pU;
			}
		}
		if (pClosest != this)   // we are not the drafted general for this stack
			continue;

		int d = stepDistance(getX_INLINE(), getY_INLINE(), pHead->getX_INLINE(), pHead->getY_INLINE());
		if (d < iBestDist)      // among stacks we're drafted for, take the nearest
		{
			iBestDist = d;
			pBestTarget = pHead;
		}
	}

	if (pBestTarget == NULL)
		return false;

	if (atPlot(pBestTarget->plot()))
	{
		getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_SHADOW, NULL, pBestTarget);
		return true;
	}
	// MOD - START - RI - GG No Enemy Territory
	// The target stack is never in enemy territory (guard above), but a long path to it could cut through enemy land.
	/*
	if (generatePath(pBestTarget->plot(), MOVE_IGNORE_DANGER, true, NULL, iMaxPath))
	{
		getGroup()->pushMission(MISSION_MOVE_TO_UNIT, pBestTarget->getOwnerINLINE(), pBestTarget->getID(), MOVE_IGNORE_DANGER, false, false, MISSIONAI_SHADOW, NULL, pBestTarget);
		return true;
	}
	*/
	if (generatePath(pBestTarget->plot(), MOVE_IGNORE_DANGER | MOVE_NO_ENEMY_TERRITORY, true, NULL, iMaxPath))
	{
		getGroup()->pushMission(MISSION_MOVE_TO_UNIT, pBestTarget->getOwnerINLINE(), pBestTarget->getID(), MOVE_IGNORE_DANGER | MOVE_NO_ENEMY_TERRITORY, false, false, MISSIONAI_SHADOW, NULL, pBestTarget);
		return true;
	}
	// MOD - END - RI - GG No Enemy Territory
	return false;
}


void CvUnitAI::AI_generalMove()
{
	PROFILE_FUNC();

	std::vector<UnitAITypes> aeUnitAITypes;
	int iDanger = GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 2);

	bool bOffenseWar = (area()->getAreaAIType(getTeam()) == AREAAI_OFFENSIVE);

	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	int birthmark = AI_getBirthmark();

	// MOD - START - RI - Griot AI
	// A trained leader (e.g. the Malian Griot) exists only to join a unit: lead a fighting unit, else a defender.
	// Born Great Generals (no production cost) keep the logic below.
	if (m_pUnitInfo->getProductionCost() > 0 && m_pUnitInfo->getLeaderPromotion() != NO_PROMOTION)
	{
		aeUnitAITypes.clear();
		aeUnitAITypes.push_back(UNITAI_ATTACK_CITY);
		aeUnitAITypes.push_back(UNITAI_ATTACK);
		aeUnitAITypes.push_back(UNITAI_COUNTER);
		if (AI_lead(aeUnitAITypes))
		{
			return;
		}
		aeUnitAITypes.clear();
		aeUnitAITypes.push_back(UNITAI_CITY_DEFENSE);
		aeUnitAITypes.push_back(UNITAI_CITY_COUNTER);
		aeUnitAITypes.push_back(UNITAI_RESERVE);
		if (AI_lead(aeUnitAITypes))
		{
			return;
		}
		if (AI_retreatToCity())
		{
			return;
		}
		if (AI_handleStranded())
		{
			return;
		}
		if (AI_safety())
		{
			return;
		}
		getGroup()->pushMission(MISSION_SKIP);
		return;
	}
	// MOD - END - RI - Griot AI

	// Until ordinary units can earn a medic-type promotion, reserve half of our Great Generals to follow attack stacks as same-tile medics instead of being consumed as leaders. 
	bool bUnitMedicsAvailable = kOwner.AI_areUnitMedicsAvailable();

	// Only units that actually provide stack healing should act as roaming medics. UNITAI_GENERAL is shared with construct-only units (e.g. gladiators) that have no Medic promotion and would be useless shadowing a stack
	bool bCanMedic = (getSameTileHeal() > 0 || getAdjacentTileHeal() > 0);

	if (!bUnitMedicsAvailable && bCanMedic && !kOwner.isBarbarian() && (birthmark % 2 == 0))
	{
		const int iMedicRange = 25; // wide enough for a rear GG to march to a committed assault

		// Retention: if we're already shadowing a stack and we're forward (not on our own/ territory), stay glued to that same unit even if its orders are no longer an explicit city assault -- UNLESS it is retreating home, in which case a faster, undefended GG is safer breaking off on its own.
		if (getGroup()->AI_getMissionAIType() == MISSIONAI_SHADOW && plot()->getTeam() != getTeam())
		{
			CvUnit* pShadowed = getGroup()->AI_getMissionAIUnit();
			if (pShadowed != NULL)
			{
				if (pShadowed->getGroup()->AI_getMissionAIType() == MISSIONAI_RETREAT)
				{
					if (AI_safety())
					{
						return;
					}
					if (AI_retreatToCity())
					{
						return;
					}
					getGroup()->pushMission(MISSION_SKIP);
					return;
				}
				// Guard 3: stuck forward with this stack, not retreating, and it's battered (>=half its units heavily wounded)
				// yet still a real force (>=5 units) AND under immediate threat -- adjacent enemies of at least its own strength.
				// The GG is likely lost here regardless, so commit it as a warlord on a front-line unit (survival boost for both)
				// rather than just shadow. Excludes battered-but-safe (e.g. just took a city -> no adjacent threat -> heal on).
				if (atPlot(pShadowed->plot()))
				{
					CvSelectionGroup* pStackGroup = pShadowed->getGroup();
					if (pStackGroup->getNumUnits() >= 5)
					{
						int iWounded = 0;
						for (CLLNode<IDInfo>* pWN = pStackGroup->headUnitNode(); pWN != NULL; pWN = pStackGroup->nextUnitNode(pWN))
							if (::getUnit(pWN->m_data)->getDamage() >= 40)
								iWounded++;
						if (2 * iWounded >= pStackGroup->getNumUnits() &&
							kOwner.AI_localAttackStrength(pShadowed->plot(), NO_TEAM, DOMAIN_LAND, 1, false) >= pStackGroup->AI_sumStrength(pShadowed->plot()))
						{
							CvUnit* pLeadTarget = NULL;
							int iBestStr = 0;
							for (CLLNode<IDInfo>* pLN = pShadowed->plot()->headUnitNode(); pLN != NULL; pLN = pShadowed->plot()->nextUnitNode(pLN))
							{
								CvUnit* pU = ::getUnit(pLN->m_data);
								if (pU->getOwnerINLINE() != getOwnerINLINE() || pU->combatLimit() != 100)
									continue;
								if (canLead(pU->plot(), pU->getID()) <= 0)
									continue;
								int iStr = pU->currCombatStr(NULL, NULL);
								if (iStr > iBestStr)
								{
									iBestStr = iStr;
									pLeadTarget = pU;
								}
							}
							if (pLeadTarget != NULL)
							{
								getGroup()->pushMission(MISSION_LEAD, pLeadTarget->getID());
								return;
							}
						}
					}
				}
				// keep shadowing the same unit, preserving the MISSIONAI_SHADOW tag so other medics still see this stack as already covered (iMax = 1 below)
				if (atPlot(pShadowed->plot()))
				{
					getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_SHADOW, NULL, pShadowed);
					return;
				}
				// MOD - START - RI - GG No Enemy Territory
				// We're already forward: only catch up if we reach the stack this turn, so we never end a turn alone in hostile land.
				// Otherwise fall through to the draft/retreat logic below.
				/*
				if (generatePath(pShadowed->plot(), 0, true, NULL, iMedicRange))
				*/
				if (generatePath(pShadowed->plot(), 0, true, NULL, 1))
				// MOD - END - RI - GG No Enemy Territory
				{
					getGroup()->pushMission(MISSION_MOVE_TO_UNIT, pShadowed->getOwnerINLINE(), pShadowed->getID(), 0, false, false, MISSIONAI_SHADOW, NULL, pShadowed);
					return;
				}
			}
		}

		// Acquire a stack that is fighting or about to fight (assault / counter-attack / choke), by group-centric drafting: each qualifying stack picks the closest AVAILABLE medic-general,
		// and this general acts only if it is that one -- so the nearest general wins regardless of unit-processing order. (PILLAGE is excluded: often a lone suicide raider.) MOVE_IGNORE_DANGER
		// inside lets a lone GG (canFight()==false) path through hostile ground to reach a deployed stack, which pathValid_source would otherwise forbid.
		if (AI_medicDraftAndShadow(iMedicRange))
		{
			return;
		}

		// Naval invasions need medics too: embark with the assault fleet (we provide healing once the force disembarks; the land logic above re-acquires the beachhead stack).
		if (AI_load(UNITAI_ASSAULT_SEA, MISSIONAI_LOAD_ASSAULT, UNITAI_ATTACK_CITY, -1, -1, -1, -1, MOVE_SAFE_TERRITORY, iMedicRange))
		{
			return;
		}

		// No assault to join: provide defensive medical support instead. iMax = 1 means a second idle medic skips a garrison that already has one and moves to a different city's stack,
		// so medics spread across cities rather than piling into one. MISSIONAI_SHADOW is not counted as a defender, so this does not corrupt garrison/defender bookkeeping.
		// MOD - START - RI - GG No Enemy Territory
		/*
		if (AI_shadow(UNITAI_CITY_DEFENSE, 1, -1, false, false, iMedicRange))
		*/
		if (AI_shadow(UNITAI_CITY_DEFENSE, 1, -1, false, false, iMedicRange, NO_MISSIONAI, MOVE_NO_ENEMY_TERRITORY))
		// MOD - END - RI - GG No Enemy Territory
		{
			return;
		}

		// Still nothing to do: build if useful, else stay safe. Never lead, and do NOT use AI_moveToStagingCity here -- it parks the GG in a rear city and holds it, which prevents
		// it from marching out to a deployed stack and causes medics to pile up in one city.
		if (AI_construct(MAX_INT, 1, 1))
		{
			return;
		}
		if (AI_construct(3))
		{
			return;
		}
		if (AI_retreatToCity())
		{
			return;
		}
		if (AI_handleStranded())
		{
			return;
		}
		if (AI_safety())
		{
			return;
		}
		getGroup()->pushMission(MISSION_SKIP);
		return;
	}
	// MOD - END - RI

	if (iDanger > 0)
	{
		aeUnitAITypes.clear();
		aeUnitAITypes.push_back(UNITAI_ATTACK);
		aeUnitAITypes.push_back(UNITAI_COUNTER);
		if (AI_lead(aeUnitAITypes))
		{
			return;
		}
	}

	// MOD - START - Realism Great General Logic
	/*
	if (AI_construct(1))
	{
		return;
	}


	if (AI_join(1))
	{
		return;
	}
	*/
	
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      05/14/10                                jdog5000      */
/*                                                                                              */
/* Unit AI                                                                                      */
/************************************************************************************************/
	/*
	if (bOffenseWar && (AI_getBirthmark() % 2 == 0))
	{
		aeUnitAITypes.clear();
		aeUnitAITypes.push_back(UNITAI_ATTACK_CITY);
		if (AI_lead(aeUnitAITypes))
		{
			return;
		}

		aeUnitAITypes.clear();
		aeUnitAITypes.push_back(UNITAI_ATTACK);
		if (AI_lead(aeUnitAITypes))
		{
			return;
		}
	}
	
	if (AI_join(2))
	{
		return;
	}
	
	if (AI_construct(2))
	{
		return;
	}
	if (AI_join(4))
	{
		return;
	}
	
	if (GC.getGameINLINE().getSorenRandNum(3, "AI General Construct") == 0)
	{
		if (AI_construct())
		{
			return;
		}
	}

	if (AI_join())
	{
		return;
	}
	*/
	// MOD - END - Realism Great General Logic

	// MOD - START - Realism Great General Logic

	// First of all, build doctrines and traditions if available
	if (AI_construct(MAX_INT, 1, 1))
	{
		return;
	}

	// MOD - START - Barbarian Great General Logic
	// Barbarians have no strategy flags and no buildings to construct, so force AI_lead() unconditionally
	if (kOwner.isBarbarian())
	{
		aeUnitAITypes.clear();
		aeUnitAITypes.push_back(UNITAI_ATTACK);
		aeUnitAITypes.push_back(UNITAI_ATTACK_CITY);
		aeUnitAITypes.push_back(UNITAI_ATTACK_CITY_LEMMING);
		aeUnitAITypes.push_back(UNITAI_COUNTER);
		aeUnitAITypes.push_back(UNITAI_RESERVE);
		if (AI_lead(aeUnitAITypes))
		{
			return;
		}
	}
	// MOD - END - Barbarian Great General Logic

	bool bDagger = kOwner.AI_isDoStrategy(AI_STRATEGY_DAGGER);
	bool bCrush = kOwner.AI_isDoStrategy(AI_STRATEGY_CRUSH);

	// When in an offensive war or planning one, one third can go to city attack (plus one tenth all the time)
	if ((birthmark % 10 == 0) || ((bOffenseWar || bDagger || bCrush) && (birthmark % 3 == 0)))
	{
		aeUnitAITypes.clear();
		aeUnitAITypes.push_back(UNITAI_ATTACK_CITY);
		if (AI_lead(aeUnitAITypes))
		{
			return;
		}
	}

	// Determine whether our area needs a leader
	bool bNeedLeader = false;
	for (int iI = 0; iI < MAX_CIV_TEAMS; iI++)
	{
		CvTeamAI& kLoopTeam = GET_TEAM((TeamTypes)iI);
		if (isEnemy((TeamTypes)iI))
		{
			if (kLoopTeam.countNumUnitsByArea(area()) > 0)
			{
				bNeedLeader = true;
				break;
			}
		}
	}

	// When in an offensive war or planning one, one third can go to general offense (plus one tenth all the time)
	if ((birthmark % 10 == 1) || ((bNeedLeader || bOffenseWar || bDagger || bCrush) && (birthmark % 3 == 1)))
	{
		aeUnitAITypes.clear();
		aeUnitAITypes.push_back(UNITAI_ATTACK);
		if (AI_lead(aeUnitAITypes))
		{
			return;
		}
	}

	// Try building more acedemies
	if (AI_construct(3))
	{
		return;
	}

	bool bTurtle = kOwner.AI_isDoStrategy(AI_STRATEGY_TURTLE);
	bool bLastStand = kOwner.AI_isDoStrategy(AI_STRATEGY_LAST_STAND);
	bool bAlert2 = kOwner.AI_isDoStrategy(AI_STRATEGY_ALERT2);

	// When turtling or when under threat two thirds can go to city defense and counter
	if ((bTurtle || bLastStand || bAlert2) && (birthmark % 3 != 0))
	{
		aeUnitAITypes.clear();
		aeUnitAITypes.push_back(UNITAI_CITY_DEFENSE);
		aeUnitAITypes.push_back(UNITAI_COUNTER);
		if (AI_lead(aeUnitAITypes))
		{
			return;
		}
	}

	// When planning attack one fifth can go to pillaging
	if (bNeedLeader && (bDagger || bCrush) && (birthmark % 5 == 0))
	{
		aeUnitAITypes.clear();
		aeUnitAITypes.push_back(UNITAI_PILLAGE);
		if (AI_lead(aeUnitAITypes))
		{
			return;
		}
	}

	// Randomly build more military academies
	if (GC.getGameINLINE().getSorenRandNum(3, "AI General Construct") == 0)
	{
		if (AI_construct())
		{
			return;
		}
	}

	bool bAlert1 = kOwner.AI_isDoStrategy(AI_STRATEGY_ALERT1);

	if ((bNeedLeader || bAlert1) && (birthmark % 2 == 1))
	{
		aeUnitAITypes.clear();
		aeUnitAITypes.push_back(UNITAI_ATTACK);
		aeUnitAITypes.push_back(UNITAI_COUNTER);
		aeUnitAITypes.push_back(UNITAI_RESERVE);
		if (AI_lead(aeUnitAITypes))
		{
			return;
		}
	}
	// MOD - END - Realism Great General Logic

	if (AI_retreatToCity())
	{
		return;
	}

	// K-Mod
	if (AI_handleStranded())
		return;
	// K-Mod end
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_merchantMove()
{
	PROFILE_FUNC();

	/* original bts code
	if (AI_construct())
	{
		return;
	}

	if (AI_discover(true, true))
	{
		return;
	}

	// MOD - START - Advanced Automations
	if (AI_caravan(false))
	{
		return;
	}
	if (AI_caravan(true))
	{
		return;
	}
	// MOD - END - Advanced Automations

	int iGoldenAgeValue = (GET_PLAYER(getOwnerINLINE()).AI_calculateGoldenAgeValue() / (GET_PLAYER(getOwnerINLINE()).unitsRequiredForGoldenAge()));
	int iDiscoverValue = std::max(1, getDiscoverResearch(NO_TECH));

	if (AI_trade(iGoldenAgeValue * 2))
	{
	    return;
	}

	if (((iGoldenAgeValue * 100) / iDiscoverValue) > 60)
	{
        if (AI_goldenAge())
        {
            return;
        }

        if (AI_trade(iGoldenAgeValue))
        {
            return;
        }

        if (iDiscoverValue > iGoldenAgeValue)
        {
            if (AI_discover())
            {
                return;
            }
            if (GET_PLAYER(getOwnerINLINE()).getUnitClassCount(getUnitClassType()) > 1)
            {
                if (AI_join())
                {
                    return;
                }
            }
        }
	}
	else
	{
		if (AI_discover())
		{
			return;
		}

		if (AI_join())
		{
			return;
		}
	} */
	// K-Mod
	if (AI_greatPersonMove())
		return;

	/* original bts code
	if ((GET_PLAYER(getOwnerINLINE()).AI_getAnyPlotDanger(plot(), 2)) ||
		(getGameTurnCreated() < (GC.getGameINLINE().getGameTurn() - 25))) */
	if (GET_PLAYER(getOwnerINLINE()).AI_getAnyPlotDanger(plot(), 2)) // K-Mod (there are good reasons for saving a great person)
	{
		if (AI_discover())
		{
			return;
		}
	}

	if (AI_retreatToCity())
	{
		return;
	}

	// K-Mod
	if (AI_handleStranded())
		return;
	// K-Mod end

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_engineerMove()
{
	PROFILE_FUNC();

	/* original bts code
	if (AI_construct())
	{
		return;
	}

	if (AI_switchHurry())
	{
		return;
	}

	if (AI_hurry())
	{
		return;
	}

	if (AI_discover(true, true))
	{
		return;
	}

	int iGoldenAgeValue = (GET_PLAYER(getOwnerINLINE()).AI_calculateGoldenAgeValue() / (GET_PLAYER(getOwnerINLINE()).unitsRequiredForGoldenAge()));
	int iDiscoverValue = std::max(1, getDiscoverResearch(NO_TECH));

	if (((iGoldenAgeValue * 100) / iDiscoverValue) > 60)
	{
        if (AI_goldenAge())
        {
            return;
        }

        if (iDiscoverValue > iGoldenAgeValue)
        {
            if (AI_discover())
            {
                return;
            }
            if (GET_PLAYER(getOwnerINLINE()).getUnitClassCount(getUnitClassType()) > 1)
            {
                if (AI_join())
                {
                    return;
                }
            }
        }
	}
	else
	{
		if (AI_discover())
		{
			return;
		}

		if (AI_join())
		{
			return;
		}
	} */
	// K-Mod
	if (AI_greatPersonMove())
		return;

	/* original bts code
	if ((GET_PLAYER(getOwnerINLINE()).AI_getAnyPlotDanger(plot(), 2)) ||
		(getGameTurnCreated() < (GC.getGameINLINE().getGameTurn() - 25))) */
	if (GET_PLAYER(getOwnerINLINE()).AI_getAnyPlotDanger(plot(), 2)) // K-Mod (there are good reasons for saving a great person)
	{
		if (AI_discover())
		{
			return;
		}
	}
	
	if (m_pUnitInfo->getWorkRate() > 0)
	{
		// MOD - START - RI - Slave (hurry-capable worker) hoarding fix
		// AI_workerMove() already makes a complete, terminal decision - field work, redistribution
		// to needier cities via AI_nextCityToImprove, and an idle fallback. Without this return,
		// control fell through to the AI_retreatToCity() below, which pulled hurry-capable workers
		// (RI's slaves: workRate>0) back into cities and undid the worker logic's spread, causing
		// idle slaves to pile up in cities during long unit-building stretches. Real great people
		// (workRate==0) skip this block and still pool in cities as intended.
		AI_workerMove();
		return;
		// MOD - END - RI - Slave (hurry-capable worker) hoarding fix
	}

	if (AI_retreatToCity())
	{
		return;
	}

	// K-Mod
	if (AI_handleStranded())
		return;
	// K-Mod end

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}

// K-Mod, the previously missing great spy ai function...
void CvUnitAI::AI_greatSpyMove()
{
	if (AI_greatPersonMove())
		return;

	// Note: spies can't be seen, and can't be attacked. So we don't need to worry about retreating to safety.
	FAssert(alwaysInvisible());

	if (area()->getNumCities() > area()->getCitiesPerPlayer(getOwner()))
	{
		if (AI_reconSpy(5))
		{
			return;
		}
	}

	if (AI_handleStranded())
		return;

	getGroup()->pushMission(MISSION_SKIP);
	return;
}

// K-Mod. For most great people, the AI needs to do similar checks and calculations.
// I've made this general function to do those calculations for all types of great people.
// TODO: Check for compliance with great people in Realism: Invictus
bool CvUnitAI::AI_greatPersonMove()
{
	const CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());

	// MOD - START - RI - Religion Rework
	// While we still hope to found our favourite religion, bank a few Great Prophets for it (its shrine, its canon):
	// up to RELIGION_AI_BANKED_PROPHETS wait in a city of ours; any beyond that are used as usual.
	if (m_pUnitInfo->isProphetActions() && kPlayer.AI_isAwaitingFavouriteReligion())
	{
		int iProphets = 0;
		int iLoop;
		for (CvUnit* pLoopUnit = kPlayer.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kPlayer.nextUnit(&iLoop))
		{
			if (pLoopUnit->getUnitInfo().isProphetActions())
			{
				iProphets++;
			}
		}
		if (iProphets <= GC.getCachedINT(GD_RELIGION_AI_BANKED_PROPHETS))
		{
			if (plot()->isCity() && plot()->getOwnerINLINE() == getOwnerINLINE())
			{
				// MOD - START - RI - Great Person Evacuation
				if (AI_greatPersonEscape())
				{
					return true;
				}
				// MOD - END - RI - Great Person Evacuation
				getGroup()->pushMission(MISSION_SKIP);
				return true;
			}
			if (AI_retreatToCity())
			{
				return true;
			}
		}
	}
	// MOD - END - RI - Religion Rework

	enum
	{
		GP_SLOW,
		GP_DISCOVER,
		GP_GOLDENAGE,
		GP_TRADE,
		GP_CULTURE
	};
	std::vector<std::pair<int, int> > missions; // (value, mission)
	// 1) Add possible missions to the mission vector.
	// 2) Sort them.
	// 3) Attempt to carry out missions, starting with the highest value.

	CvPlot* pBestPlot = NULL;
	SpecialistTypes eBestSpecialist = NO_SPECIALIST;
	BuildingTypes eBestBuilding = NO_BUILDING;
	int iBestValue = 1;
	int iBestPathTurns = MAX_INT; // just used as a tie-breaker.
	int iMoveFlags = alwaysInvisible() ? 0 : MOVE_NO_ENEMY_TERRITORY;
	bool bCanHurry = m_pUnitInfo->getBaseHurry() > 0 || m_pUnitInfo->getHurryMultiplier() > 0;
	bool bCanWork = m_pUnitInfo->getWorkRate() > 0;
	// MOD - START - RI - Religion Rework
	CvCity* pShrineCity = NULL; // a shrine within reach is chosen outright (the closest)
	const bool bAwaitingFavourite = kPlayer.AI_isAwaitingFavouriteReligion(); // then no prophet is spent on the faith we hold
	CvPlot* pShrinePlot = NULL;
	BuildingTypes eShrine = NO_BUILDING;
	int iShrinePathTurns = MAX_INT;
	// MOD - END - RI - Religion Rework

	int iLoop;
	for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
	{
		if (pLoopCity->area() == area())
		{
			int iPathTurns;
			if (generatePath(pLoopCity->plot(), iMoveFlags, true, &iPathTurns))
			{
				// Join
				for (int iI = 0; iI < GC.getNumSpecialistInfos(); iI++)
				{
					SpecialistTypes eSpecialist = (SpecialistTypes)iI;
					if (canJoin(pLoopCity->plot(), eSpecialist))
					{
						// Note, specialistValue is roughly 400x the commerce it provides. So /= 4 to make it 100x.
						int iValue = pLoopCity->AI_permanentSpecialistValue(eSpecialist)/4;
						if (iValue > iBestValue || (iValue == iBestValue && iPathTurns < iBestPathTurns))
						{
							iBestValue = iValue;
							pBestPlot = getPathEndTurnPlot();
							eBestSpecialist = eSpecialist;
							eBestBuilding = NO_BUILDING;
						}
					}
				}
				// Construct
				for (int iI = 0; iI < GC.getNumBuildingClassInfos(); iI++)
				{
					BuildingTypes eBuilding = (BuildingTypes)GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(iI);

					if (eBuilding != NO_BUILDING)
					{
						if ((m_pUnitInfo->getForceBuildings(eBuilding) || m_pUnitInfo->getBuildings(eBuilding)) &&
							canConstruct(pLoopCity->plot(), eBuilding)
							&& !(bAwaitingFavourite && GC.getBuildingInfo(eBuilding).getGlobalReligionCommerce() != NO_RELIGION)) // MOD - RI - Religion Rework
						{
							// Note, building value is roughly 4x the value of the commerce it provides.
							// so we * 25 to match the scale of specialist value.
							int iValue = pLoopCity->AI_buildingValue(eBuilding) * 25;

							// MOD - START - RI - Religion Rework
							if (GC.getBuildingInfo(eBuilding).getGlobalReligionCommerce() != NO_RELIGION && iPathTurns < iShrinePathTurns)
							{
								pShrineCity = pLoopCity;
								pShrinePlot = getPathEndTurnPlot();
								eShrine = eBuilding;
								iShrinePathTurns = iPathTurns;
							}
							// MOD - END - RI - Religion Rework

							if (iValue > iBestValue || (iValue == iBestValue && iPathTurns < iBestPathTurns))
							{
								iBestValue = iValue;
								pBestPlot = getPathEndTurnPlot();
								eBestBuilding = eBuilding;
								eBestSpecialist = NO_SPECIALIST;
							}
						}
						else if (bCanHurry && pLoopCity->canConstruct(eBuilding) && (isWorldWonderClass((BuildingClassTypes)iI) || bCanWork))
						{
							// maybe we can hurry a wonder...
							int iCost = pLoopCity->getProductionNeeded(eBuilding);
							int iHurryProduction = getMaxHurryProduction(pLoopCity);
							int iProgress = pLoopCity->getBuildingProduction(eBuilding);

							int iProductionRate = iCost > iHurryProduction + iProgress ? pLoopCity->getProductionDifference(iCost, iProgress, pLoopCity->getProductionModifier(eBuilding), false, 0) : 0;
							// note: currently, it is impossible for a building to be "food production".
							// also note that iProductionRate will return 0 if the city is in disorder. This may mess up our great person's decision - but it's a non-trivial problem to fix.

							if (pLoopCity->getProductionBuilding() == eBuilding)
							{
								if (bCanWork)
								{
									int iValue = pLoopCity->AI_buildingValue(eBuilding);
									iBestValue = iValue;
									pBestPlot = getPathEndTurnPlot();
									iBestPathTurns = iPathTurns;
									eBestBuilding = eBuilding;
									eBestSpecialist = NO_SPECIALIST;
								}
								iProgress += iProductionRate * iPathTurns;
							}

							if (!bCanWork)
							{
								FAssert(iHurryProduction > 0);
								int iFraction = 100 * std::min(iHurryProduction, iCost-iProgress) / std::max(1, iCost);

								if (iFraction > 10) // arbitary, and somewhat unneccessary.
								{
									FAssert(iFraction <= 100);
									int iValue = pLoopCity->AI_buildingValue(eBuilding) * 25 * iFraction / 100;

									if (iProgress + iHurryProduction < iCost)
									{
										// decrease the value, because we might still miss out!
										FAssert(iProductionRate > 0 || pLoopCity->isDisorder());
										iValue *= 12;
										iValue /= 12 + std::min(30, pLoopCity->getProductionTurnsLeft(iCost, iProgress, iProductionRate, iProductionRate));
									}

									if (iValue > iBestValue || (iValue == iBestValue && iPathTurns < iBestPathTurns))
									{
										iBestValue = iValue;
										pBestPlot = getPathEndTurnPlot();
										iBestPathTurns = iPathTurns;
										eBestBuilding = eBuilding;
										eBestSpecialist = NO_SPECIALIST;
									}
								}
							}
						}
					}
				}
			} // end safe move possible
		} // end this area
	} // end city loop.

	// MOD - START - RI - Religion Rework: a shrine is a Great Prophet's best use whenever one is within reach
	if (pShrineCity != NULL)
	{
		if (atPlot(pShrineCity->plot()))
		{
			getGroup()->pushMission(MISSION_CONSTRUCT, eShrine);
		}
		else
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pShrinePlot->getX_INLINE(), pShrinePlot->getY_INLINE(), iMoveFlags, false, false, MISSIONAI_CONSTRUCT, pShrineCity->plot());
		}
		return true;
	}
	// MOD - END - RI - Religion Rework

	// MOD - START - RI - Religion Rework: canon actions are permanent too, so they compete with join and
	// construct at the same scale (100x commerce per turn); done on the spot, in our own territory
	MissionTypes eBestCanon = NO_MISSION;
	int iTheologyValue = 0;
	int iMysticValue = 0;
	if (!bAwaitingFavourite && canCanonAction(plot(), true))
	{
		iTheologyValue = kPlayer.AI_canonActionValue(true) * 100;
		if (iTheologyValue > iBestValue)
		{
			iBestValue = iTheologyValue;
			pBestPlot = plot();
			eBestCanon = MISSION_PUBLISH_THEOLOGY;
			eBestSpecialist = NO_SPECIALIST;
			eBestBuilding = NO_BUILDING;
		}
	}
	if (!bAwaitingFavourite && canCanonAction(plot(), false)) // each is barred on its own when it would push a stat below the minimum
	{
		iMysticValue = kPlayer.AI_canonActionValue(false) * 100;
		if (iMysticValue > iBestValue)
		{
			iBestValue = iMysticValue;
			pBestPlot = plot();
			eBestCanon = MISSION_FOUND_MYSTICAL_SECT;
			eBestSpecialist = NO_SPECIALIST;
			eBestBuilding = NO_BUILDING;
		}
	}
	// MOD - END - RI - Religion Rework

	// Golden age
	int iGoldenAgeValue = 0;
	if (isGoldenAge())
	{
		iGoldenAgeValue = GET_PLAYER(getOwnerINLINE()).AI_calculateGoldenAgeValue() / GET_PLAYER(getOwnerINLINE()).unitsRequiredForGoldenAge();
		iGoldenAgeValue *= (75 + kPlayer.AI_getStrategyRand(0) % 51);
		iGoldenAgeValue /= 100;
		missions.push_back(std::pair<int, int>(iGoldenAgeValue, GP_GOLDENAGE));
	}
	//

	// Discover ("bulb tech")
	int iDiscoverValue = 0;
	TechTypes eDiscoverTech = getDiscoveryTech();
	if (eDiscoverTech != NO_TECH)
	{
		iDiscoverValue = getDiscoverResearch(eDiscoverTech);
		// if this isn't going to immediately help our research, it isn't worth as much.
		if (iDiscoverValue < GET_TEAM(getTeam()).getResearchLeft(eDiscoverTech) && kPlayer.getCurrentResearch() != eDiscoverTech)
		{
			iDiscoverValue *= 2;
			iDiscoverValue /= 3;
		}
		if (kPlayer.AI_isFirstTech(eDiscoverTech)) // founding relgions / free techs / free great people
		{
			iDiscoverValue *= 2;
		}
		// amplify the 'undiscovered' bonus based on how likely we are to try to trade the tech.
		iDiscoverValue *= 100 + (200 - GC.getLeaderHeadInfo(kPlayer.getPersonalityType()).getTechTradeKnownPercent())*GET_TEAM(getTeam()).AI_knownTechValModifier(eDiscoverTech)/100;
		iDiscoverValue /= 100;
		if (GET_TEAM(getTeam()).getAnyWarPlanCount(true) || kPlayer.AI_isDoStrategy(AI_STRATEGY_ALERT2))
		{
			iDiscoverValue *= (area()->getAreaAIType(getTeam()) == AREAAI_DEFENSIVE ? 5 : 4);
			iDiscoverValue /= 3;
		}

		iDiscoverValue *= (75 + kPlayer.AI_getStrategyRand(3) % 51);
		iDiscoverValue /= 100;
		missions.push_back(std::pair<int, int>(iDiscoverValue, GP_DISCOVER));
	}

	// SlowValue is meant to be a rough estimation of how much value we'll get from doing the best join / build mission.
	// To give this estimate, I'm going to do a rough personality-based calculation of how many turns to count.
	// Note that "iBestValue" is roughly 100x commerce per turn for our best join or build mission.
	// Also note that the commerce per turn is likely to increase as we improve our city infrastructure and so on.

	int iSlowValue = iBestValue;
	if (iSlowValue > 0)
	{
		// multiply by the full number of turns remaining
		// MOD - START - RI - Religion Rework: drop the factor of 100 first - Realism's long games overflowed here
		iSlowValue = iSlowValue / 100 * (GC.getGameINLINE().getEstimateEndTurn() - GC.getGameINLINE().getGameTurn());
		// MOD - END - RI - Religion Rework

		// construct a modifier based on what victory we might like to aim for with our personality & situation
		const CvLeaderHeadInfo& kLeader = GC.getLeaderHeadInfo(kPlayer.getPersonalityType());
		int iModifier =
			2 * std::max(kLeader.getSpaceVictoryWeight(), kPlayer.AI_isDoVictoryStrategy(AI_VICTORY_SPACE1) ? 35 : 0) +
			1 * std::max(kLeader.getCultureVictoryWeight(), kPlayer.AI_isDoVictoryStrategy(AI_VICTORY_CULTURE1) ? 35 : 0) +
			//0 * kLeader.getDiplomacyVictoryWeight() +
			-1 * std::max(kLeader.getDominationVictoryWeight(), kPlayer.AI_isDoVictoryStrategy(AI_VICTORY_DOMINATION1) ? 35 : 0) +
			-2 * std::max(kLeader.getConquestVictoryWeight(), kPlayer.AI_isDoVictoryStrategy(AI_VICTORY_CONQUEST1) ? 35 : 0);
		// If we're small, then slow & steady progress might be our best hope to keep up. So increase the modifier for small civs. (think avg. cities / our cities)
		iModifier += range(40 * GC.getGameINLINE().getNumCivCities() / std::max(1, GC.getGameINLINE().countCivPlayersAlive()*kPlayer.getNumCities()) - 50, 0, 50);

		// convert the modifier into some percentage of the remaining turns
		iModifier = range(30 + iModifier/2, 20, 80);
		// apply it
		iSlowValue *= iModifier;
		iSlowValue /= 100; // MOD - RI - Religion Rework: the excess factor of 100 is already gone

		// half the value if anyone we know is up to stage 4. (including us)
		for (PlayerTypes i = (PlayerTypes)0; i < MAX_CIV_PLAYERS; i=(PlayerTypes)(i+1))
		{
			const CvPlayerAI& kLoopPlayer = GET_PLAYER(i);
			if (kLoopPlayer.isAlive() && kLoopPlayer.AI_isDoVictoryStrategyLevel4() && GET_TEAM(getTeam()).isHasMet(kLoopPlayer.getTeam()))
			{
				iSlowValue /= 2;
				break; // just once.
			}
		}
		//if (gUnitLogLevel > 2) logBBAI("    %S GP slow modifier: %d, value: %d", GET_PLAYER(getOwnerINLINE()).getCivilizationDescription(0), range(30 + iModifier/2, 20, 80), iSlowValue);
		iSlowValue *= (75 + kPlayer.AI_getStrategyRand(6) % 51);
		iSlowValue /= 100;	
		if (bCanWork)
		{
			iSlowValue = iBestValue;
		}				
		missions.push_back(std::pair<int, int>(iSlowValue, GP_SLOW));
	}

	// Trade mission
	CvPlot* pBestTradePlot;
	int iTradeValue = AI_tradeMissionValue(pBestTradePlot, iDiscoverValue / 2);
	// make it roughly comparable to research points
	if (pBestTradePlot != NULL)
	{
		iTradeValue *= kPlayer.AI_commerceWeight(COMMERCE_GOLD);
		iTradeValue /= 100;
		iTradeValue *= kPlayer.AI_averageCommerceMultiplier(COMMERCE_RESEARCH);
		// MOD - START - Divizion By Zero Bugfix
		//iTradeValue /= kPlayer.AI_averageCommerceMultiplier(COMMERCE_GOLD);
		iTradeValue /= std::max(1, kPlayer.AI_averageCommerceMultiplier(COMMERCE_GOLD));
		// MOD - END - Divizion By Zero Bugfix
		// gold can be targeted where it is needed, but it's benefits typically aren't instant. (cf AI_knownTechValModifier)
		iTradeValue *= 130;
		iTradeValue /= 100;
		if (getGroup()->AI_getMissionAIType() == MISSIONAI_TRADE && plot()->getOwner() != getOwner())
		{
			// if we are part way through a trade mission, prefer not to turn back.
			iTradeValue *= 120;
			iTradeValue /= 100;
		}
		iTradeValue *= (75 + kPlayer.AI_getStrategyRand(9) % 51);
		iTradeValue /= 100;
		missions.push_back(std::pair<int, int>(iTradeValue, GP_TRADE));
	}

	// Great works (culture bomb)
	CvPlot* pBestCulturePlot;
	int iCultureValue = AI_greatWorkValue(pBestCulturePlot, iDiscoverValue / 2);
	if (pBestCulturePlot != 0)
	{
		missions.push_back(std::pair<int, int>(iCultureValue, GP_CULTURE));
	}

	// Sort the list!
	std::sort(missions.begin(), missions.end(), std::greater<std::pair<int, int> >());

	std::vector<std::pair<int, int> >::iterator it;

	int iChoice = 1;
	int iScoreThreshold = 0;
	for (it = missions.begin(); it != missions.end(); ++it)
	{
		if (it->first < iScoreThreshold)
			break;

		switch (it->second)
		{
		case GP_DISCOVER:
			if (canDiscover(plot()))
			{
                getGroup()->pushMission(MISSION_DISCOVER);
				if (gUnitLogLevel > 2) logBBAI("    %S chooses 'discover' (%S) with their %S (value: %d, choice #%d)", GET_PLAYER(getOwnerINLINE()).getCivilizationDescription(0), GC.getTechInfo(eDiscoverTech).getDescription(), getName(0).GetCString(), iDiscoverValue, iChoice);
				return true;
			}
			break;

		case GP_TRADE:
			{
				MissionAITypes eOldMission = getGroup()->AI_getMissionAIType(); // just used for the log message below
				if (AI_doTradeMission(pBestTradePlot))
				{
					if (gUnitLogLevel > 2) logBBAI("    %S %s 'trade mission' with their %S (value: %d, choice #%d)", GET_PLAYER(getOwnerINLINE()).getCivilizationDescription(0), eOldMission == MISSIONAI_TRADE?"continues" :"chooses", getName(0).GetCString(), iTradeValue, iChoice);
					return true;
				}
				break;
			}

		case GP_CULTURE:
			{
				MissionAITypes eOldMission = getGroup()->AI_getMissionAIType(); // just used for the log message below
				if (AI_doGreatWork(pBestCulturePlot))
				{
					if (gUnitLogLevel > 2) logBBAI("    %S %s 'great work' with their %S (value: %d, choice #%d)", GET_PLAYER(getOwnerINLINE()).getCivilizationDescription(0), eOldMission == MISSIONAI_TRADE?"continues" :"chooses", getName(0).GetCString(), iCultureValue, iChoice);
					return true;
				}
				break;
			}

		case GP_GOLDENAGE:
			if (AI_goldenAge())
			{
				if (gUnitLogLevel > 2) logBBAI("    %S chooses 'golden age' with their %S (value: %d, choice #%d)", GET_PLAYER(getOwnerINLINE()).getCivilizationDescription(0), getName(0).GetCString(), iGoldenAgeValue, iChoice);
				return true;
			}
			else if (kPlayer.AI_totalUnitAIs(AI_getUnitAIType()) < 2)
			{
				// Do we want to wait for another great person? How long will it take?
				// MOD - START - RI - Civic Evaluation Fixes
				//int iGpThreshold = kPlayer.greatPeopleThreshold();
				// MOD - END - RI - Civic Evaluation Fixes
				int iMinTurns = INT_MAX;
				//int iPercentOther; // chance of it being a different GP.
				// unfortunately, it's non-trivial to calculate the GP type probabilies. So I'm leaving it out.
				for (CvCity* pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
				{
					// MOD - START - RI - Civic Evaluation Fixes
					// (getGreatPeopleRate is 100x scaled while progress and threshold are not: every city looked ~1 turn from a GP)
					/*
					int iGpRate = pLoopCity->getGreatPeopleRate();
					if (iGpRate > 0)
					{
						int iGpProgress = pLoopCity->getGreatPeopleProgress();
						int iTurns = (iGpThreshold - iGpProgress + iGpRate - 1) / iGpRate;
						if (iTurns < iMinTurns)
							iMinTurns = iTurns;
					}
					*/
					int iTurns = pLoopCity->GPTurnsLeft(); // -1 when the city makes no great people points
					if (iTurns >= 0 && iTurns < iMinTurns)
					{
						iMinTurns = iTurns;
					}
					// MOD - END - RI - Civic Evaluation Fixes
				}

				if (iMinTurns != INT_MAX)
				{
					int iRelativeWaitTime = iMinTurns + (GC.getGameINLINE().getGameTurn() - getGameTurnCreated());
					iRelativeWaitTime *= 100;
					iRelativeWaitTime /= GC.getGameSpeedInfo(GC.getGameINLINE().getGameSpeedType()).getVictoryDelayPercent();
					// lets say 1% per turn.
					iScoreThreshold = std::max(iScoreThreshold, it->first * (100 - iRelativeWaitTime) / 100);
				}
			}
			break;

		case GP_SLOW:
			// no dedicated function for this.
			if (pBestPlot != NULL)
			{
				// MOD - START - RI - Religion Rework
				if (eBestCanon != NO_MISSION)
				{
					getGroup()->pushMission(eBestCanon);
					return true;
				}
				// MOD - END - RI - Religion Rework

				if (eBestSpecialist != NO_SPECIALIST)
				{
					if (gUnitLogLevel > 2) logBBAI("    %S %s 'join' with their %S (value: %d, choice #%d)", GET_PLAYER(getOwnerINLINE()).getCivilizationDescription(0), getGroup()->AI_getMissionAIType() == MISSIONAI_JOIN_CITY?"continues" :"chooses", getName(0).GetCString(), iSlowValue, iChoice);
					if (atPlot(pBestPlot))
					{
						getGroup()->pushMission(MISSION_JOIN, eBestSpecialist);
						return true;
					}
					else
					{
						getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), iMoveFlags, false, false, MISSIONAI_JOIN_CITY);
						return true;
					}
				}

				if (eBestBuilding != NO_BUILDING)
				{
					MissionAITypes eMissionAI = canConstruct(pBestPlot, eBestBuilding) ? MISSIONAI_CONSTRUCT : MISSIONAI_HURRY;

					if (gUnitLogLevel > 2) logBBAI("    %S %s 'build' (%S) with their %S (value: %d, choice #%d)", GET_PLAYER(getOwnerINLINE()).getCivilizationDescription(0), getGroup()->AI_getMissionAIType() == eMissionAI?"continues" :"chooses", GC.getBuildingInfo(eBestBuilding).getDescription(), getName(0).GetCString(), iSlowValue, iChoice);
					if (atPlot(pBestPlot))
					{
						if (eMissionAI == MISSIONAI_CONSTRUCT)
						{
							getGroup()->pushMission(MISSION_CONSTRUCT, eBestBuilding);
						}
						else
						{
							// switch and hurry.
							CvCity* pCity = pBestPlot->getPlotCity();
							FAssert(pCity);

							if (pCity->getProductionBuilding() != eBestBuilding)
								pCity->pushOrder(ORDER_CONSTRUCT, eBestBuilding);

							if (pCity->getProductionBuilding() == eBestBuilding && canHurry(plot()))
							{
								getGroup()->pushMission(MISSION_HURRY);
							}
							else
							{
								FAssertMsg(false, "great person cannot hurry what it intended to hurry.");
								return false;
							}
						}
						return true;
					}
					else
					{
						getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), iMoveFlags, false, false, eMissionAI);
						return true;
					}
				}
			}
			break;
		default:
			FAssertMsg(false, "Unhandled great person mission");
			break;
		}
		iChoice++;
	}
//	FAssert(iScoreThreshold > 0);
//  Assert disabled as it would harmlessly trigger on slaves all the time 
	if (gUnitLogLevel > 2) logBBAI("    %S chooses 'wait' with their %S (value: %d, dead time: %d)", GET_PLAYER(getOwnerINLINE()).getCivilizationDescription(0), getName(0).GetCString(), iScoreThreshold, GC.getGameINLINE().getGameTurn() - getGameTurnCreated());
	// MOD - START - RI - Great Person Evacuation
	if (AI_greatPersonEscape())
	{
		return true;
	}
	// MOD - END - RI - Great Person Evacuation
	return false;
}
// K-Mod end

// MOD - START - RI - Great Person Evacuation
// A great person kept for later in one of our cities: if enemies can reach the city and its defences are
// already damaged (a real siege, not a lone raider), move to a safe city. If none is reachable, use the
// great person on the spot rather than lose it with the city.
bool CvUnitAI::AI_greatPersonEscape()
{
	if (m_pUnitInfo->getWorkRate() > 0 || alwaysInvisible()) // slaves; great spies can't be attacked
	{
		return false;
	}

	CvCity* pCity = plot()->getPlotCity();
	if (pCity == NULL || pCity->getOwnerINLINE() != getOwnerINLINE())
	{
		return false;
	}

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	if (pCity->getDefenseDamage() <= 0 || kOwner.AI_getPlotDanger(plot()) <= 0)
	{
		return false;
	}

	// Evacuate: the closest other city of ours with no danger, reached by a path that avoids danger
	CvPlot* pBestPlot = NULL;
	int iShortestPath = MAX_INT;
	int iLoop;
	for (CvCity* pLoopCity = kOwner.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kOwner.nextCity(&iLoop))
	{
		if (pLoopCity == pCity || !AI_plotValid(pLoopCity->plot()))
		{
			continue;
		}
		if (kOwner.AI_getPlotDanger(pLoopCity->plot()) > 0)
		{
			continue;
		}
		int iPathTurns;
		if (generatePath(pLoopCity->plot(), 0, true, &iPathTurns) && iPathTurns < iShortestPath)
		{
			iShortestPath = iPathTurns;
			pBestPlot = getPathEndTurnPlot();
		}
	}
	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_RETREAT);
		return true;
	}

	// Trapped: bulb whatever the overshoot - losing the great person wastes all of it
	if (canDiscover(plot()))
	{
		getGroup()->pushMission(MISSION_DISCOVER);
		return true;
	}
	if (AI_goldenAge())
	{
		return true;
	}

	return false;
}
// MOD - END - RI - Great Person Evacuation

// Edited heavily for K-Mod
void CvUnitAI::AI_spyMove()
{
	PROFILE_FUNC();

	const CvTeamAI& kTeam = GET_TEAM(getTeam());
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());

	// First, let us finish any missions that we were part way through doing
	{
		CvPlot* pMissionPlot = getGroup()->AI_getMissionAIPlot();
		if (pMissionPlot != NULL)
		{
			switch (getGroup()->AI_getMissionAIType())
			{
			case MISSIONAI_GUARD_SPY:
				if (pMissionPlot->getOwner() == getOwner())
				{
					if (atPlot(pMissionPlot))
					{
						// stay here for a few turns.
						if (hasMoved())
						{
							getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GUARD_SPY, pMissionPlot);
							return;
						}
						if (GC.getGame().getSorenRandNum(6, "AI Spy continue guarding") > 0)
						{
							getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GUARD_SPY, pMissionPlot);
							return;
						}
					}
					else
					{
						// continue to the destination
						if (generatePath(pMissionPlot, 0, true))
						{
							CvPlot* pEndTurnPlot = getPathEndTurnPlot();
							getGroup()->pushMission(MISSION_MOVE_TO, pEndTurnPlot->getX_INLINE(), pEndTurnPlot->getY_INLINE(), 0, false, false, MISSIONAI_GUARD_SPY, pMissionPlot);
							return;
						}
					}
				}
				break;
			case MISSIONAI_ATTACK_SPY:
				if (pMissionPlot->getTeam() != getTeam())
				{
					if (!atPlot(pMissionPlot))
					{
						// continue to the destination
						if (generatePath(pMissionPlot, 0, true))
						{
							CvPlot* pEndTurnPlot = getPathEndTurnPlot();
							getGroup()->pushMission(MISSION_MOVE_TO, pEndTurnPlot->getX_INLINE(), pEndTurnPlot->getY_INLINE(), 0, false, false, MISSIONAI_ATTACK_SPY, pMissionPlot);
							return;
						}
					}
					else if (hasMoved())
					{
						getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_ATTACK_SPY);
						return;
					}
				}
				break;
			case MISSIONAI_EXPLORE:
				/*if (atPlot(pMissionPlot))
				{
					getGroup()->AI_setMissionAI(NO_MISSIONAI, 0, 0);
				}*/
				break;
			case MISSIONAI_LOAD_SPECIAL:
				if (AI_load(UNITAI_SPY_SEA, MISSIONAI_LOAD_SPECIAL))
					return;

			default:
				break;
			}
		}
	}

	int iSpontaneousChance = 0;
	if (plot()->isOwned() && plot()->getTeam() != getTeam())
	{
		switch (GET_PLAYER(getOwnerINLINE()).AI_getAttitude(plot()->getOwnerINLINE()))
		{
		case ATTITUDE_FURIOUS:
			iSpontaneousChance = 100;
			break;

		case ATTITUDE_ANNOYED:
			iSpontaneousChance = 50;
			break;

		case ATTITUDE_CAUTIOUS:
			iSpontaneousChance = (GC.getGameINLINE().isOption(GAMEOPTION_AGGRESSIVE_AI) ? 30 : 10);
			break;

		case ATTITUDE_PLEASED:
			iSpontaneousChance = (GC.getGameINLINE().isOption(GAMEOPTION_AGGRESSIVE_AI) ? 20 : 0);
			break;

		case ATTITUDE_FRIENDLY:
			iSpontaneousChance = 0;
			break;

		default:
			FAssert(false);
			break;
		}
		
		WarPlanTypes eWarPlan = kTeam.AI_getWarPlan(plot()->getTeam());
		if (eWarPlan != NO_WARPLAN)
		{
			if (eWarPlan == WARPLAN_LIMITED)
			{
				iSpontaneousChance += 50;
			}
			else
			{
				iSpontaneousChance += 20;
			}
		}

		if (plot()->isCity())
		{
			bool bTargetCity = false;

			// would we have more power if enemy defenses were down?
			/* original BBAI code
			int iOurPower = kOwner.AI_getOurPlotStrength(plot(),1,false,true);
			int iEnemyPower = kOwner.AI_getEnemyPlotStrength(plot(),0,false,false); // original BBAI code */
			// K-Mod note: telling AI_getEnemyPlotStrength to not count defensive bonuses is not what we want.
			// That would make it not count hills and city defence promotions; and instead count collateral damage power.
			// Instead, I'm going to count the defensive bonuses, and then try to approximately remove the city part.
			int iOurPower = kOwner.AI_localAttackStrength(plot(), getTeam(), DOMAIN_LAND, 1, true, true);
			int iEnemyPower = kOwner.AI_localDefenceStrength(plot(), NO_TEAM, DOMAIN_LAND, 0);
			{
				int iBase = 235 + (plot()->isHills() ? GC.getHILLS_EXTRA_DEFENSE() : 0);
				iEnemyPower *= iBase - plot()->getPlotCity()->getDefenseModifier(false);
				iEnemyPower /= iBase;
			}
			// cf. approximation used in AI_attackCityMove. (here we are slightly more pessimistic)

			//if( 5*iOurPower > 6*iEnemyPower && eWarPlan != NO_WARPLAN )
			if (95*iOurPower > GC.getBBAI_ATTACK_CITY_STACK_RATIO()*iEnemyPower && eWarPlan != NO_WARPLAN)
			{
				bTargetCity = true;

				if (AI_revoltCitySpy())
				{
					return;
				}

				// MOD - START - RI - Epidemic Siege Espionage
				if (AI_epidemicCitySpy())
				{
					return;
				}
				// MOD - END - RI - Epidemic Siege Espionage

				if (GC.getGame().getSorenRandNum(6, "AI Spy Skip Turn") > 0)
				{
					getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_ATTACK_SPY, plot());
					return;
				}

				if (plot()->plotCount(PUF_isSpy, -1, -1, getOwner()) > 2)
				{
					if (AI_cityOffenseSpy(5, plot()->getPlotCity()))
					{
						return;
					}
				}
			}

			// I think this spontaneous thing is bad. I'm leaving it in, but with greatly diminished probability.
			// scale for game speed
			iSpontaneousChance *= 100;
			iSpontaneousChance /= GC.getGameSpeedInfo(GC.getGame().getGameSpeedType()).getVictoryDelayPercent();
			if (GC.getGameINLINE().getSorenRandNum(1500, "AI Spy Espionage") < iSpontaneousChance)
			{
				if (AI_espionageSpy())
				{
					return;
				}
			}

			if( kOwner.AI_plotTargetMissionAIs(plot(), MISSIONAI_ASSAULT, getGroup()) > 0 )
			{
				bTargetCity = true;

				getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_ATTACK_SPY, plot());
				return;
			}
			
			if( !bTargetCity )
			{
				// normal city handling

				if (getFortifyTurns() >= GC.getCachedINT(GD_MAX_FORTIFY_TURNS))
				{
					if (AI_espionageSpy())
					{
						return;
					}
				}
				else
				{
					// If we think we'll get caught soon, then do the mission early.
					int iInterceptChance = getSpyInterceptPercent(plot()->getTeam(), false); // K-Mod
					iInterceptChance *= 100 + (GET_TEAM(getTeam()).isOpenBorders(plot()->getTeam())
						? GC.getCachedINT(GD_ESPIONAGE_SPY_NO_INTRUDE_INTERCEPT_MOD)
						: GC.getCachedINT(GD_ESPIONAGE_SPY_INTERCEPT_MOD));
					iInterceptChance /= 100;
					if (GC.getGame().getSorenRandNum(100, "AI Spy early attack") < iInterceptChance + getFortifyTurns())
					{
						if (AI_espionageSpy())
							return;
					}
				}

				if (GC.getGame().getSorenRandNum(100, "AI Spy Skip Turn") > 5)
				{
					// don't wait forever
					getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_ATTACK_SPY, plot());
					return;
				}
			}
		}
	}

	// Do with have enough points on anyone for an attack mission to be useful?
	int iAttackChance = 0;
	int iTransportChance = 0;
	{
		int iScale = 100 * (kOwner.getCurrentEra() + 1);
		int iAttackSpies = kOwner.AI_areaMissionAIs(area(), MISSIONAI_ATTACK_SPY);
		int iLocalPoints = 0;
		int iTotalPoints = 0;

		if (kOwner.AI_isDoStrategy(AI_STRATEGY_ESPIONAGE_ECONOMY))
		{
			iScale += 50 * kOwner.getCurrentEra() * (kOwner.getCurrentEra()+1);
		}

		for (int iI = 0; iI < MAX_CIV_TEAMS; iI++)
		{
			int iPoints = kTeam.getEspionagePointsAgainstTeam((TeamTypes)iI);
			iTotalPoints += iPoints;

			if (iI != getTeam() && GET_TEAM((TeamTypes)iI).isAlive() && kTeam.isHasMet((TeamTypes)iI) &&
				GET_TEAM((TeamTypes)iI).countNumCitiesByArea(area()) > 0)
			{
				int x = 100 * iPoints + iScale;
				x /= iPoints + (1 + iAttackSpies) * iScale;
				iAttackChance = std::max(iAttackChance, x);

				iLocalPoints += iPoints;
			}
		}
		iAttackChance /= kTeam.getAnyWarPlanCount(true) == 0 ? 3 : 1;
		iAttackChance /= plot()->area()->getAreaAIType(getTeam()) == AREAAI_DEFENSIVE ? 2 : 1;
		iAttackChance /= (kOwner.AI_isDoVictoryStrategy(AI_VICTORY_SPACE4) || kOwner.AI_isDoVictoryStrategy(AI_VICTORY_CULTURE3)) ? 2 : 1;
		iAttackChance *= GC.getLeaderHeadInfo(kOwner.getPersonalityType()).getEspionageWeight();
		iAttackChance /= 100;
		// scale for game speed
		iAttackChance *= 100;
		iAttackChance /= GC.getGameSpeedInfo(GC.getGame().getGameSpeedType()).getVictoryDelayPercent();

		iTransportChance = (100 * iTotalPoints - 130 * iLocalPoints) / std::max(1, iTotalPoints);
	}
	
	if (plot()->getTeam() == getTeam())
	{
		if (GC.getGame().getSorenRandNum(100, "AI Spy guard / transport") >= iAttackChance)
		{
			if (GC.getGame().getSorenRandNum(100, "AI Spy transport") < iTransportChance)
			{
				if (AI_load(UNITAI_SPY_SEA, MISSIONAI_LOAD_SPECIAL, NO_UNITAI, -1, -1, -1, 0, 0, 8))
					return;
			}

			if (AI_guardSpy(0))
			{
				return;
			}
		}

		if (!kOwner.AI_isDoStrategy(AI_STRATEGY_BIG_ESPIONAGE) && GET_TEAM(getTeam()).getAtWarCount(true) > 0 &&
			//GC.getGame().getSorenRandNum(100, "AI Spy pillage improvement") < (kOwner.AI_getStrategyRand(5) % 30)) -- K-Mod 1.36->1.37
			GC.getGame().getSorenRandNum(100, "AI Spy pillage improvement") < (kOwner.AI_getStrategyRand(5) % 36))
		{
			if (AI_bonusOffenseSpy(6))
			{
				return;
			}
		}
		else
		{
			if (AI_cityOffenseSpy(10))
			{
				return;
			}
		}
	}
	
	if (getGroup()->AI_getMissionAIType() == MISSIONAI_ATTACK_SPY && plot()->getNonObsoleteBonusType(getTeam(), true) != NO_BONUS
		&& plot()->isOwned() && kOwner.AI_isMaliciousEspionageTarget(plot()->getOwner()))
	{
		// assume this is the target of our destroy improvement mission.
		if (getFortifyTurns() >= GC.getCachedINT(GD_MAX_FORTIFY_TURNS))
		{
			if (AI_espionageSpy())
			{
				return;
			}
		}

		if (GC.getGame().getSorenRandNum(10, "AI Spy skip turn at improvement") > 0)
		{
			getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_ATTACK_SPY, plot());
			return;
		}
	}

	if( area()->getNumCities() > area()->getCitiesPerPlayer(getOwnerINLINE()) )
	{
		if (kOwner.AI_areaMissionAIs(area(), MISSIONAI_RECON_SPY) <= kOwner.AI_areaMissionAIs(area(), MISSIONAI_GUARD_SPY)+1 &&
			(getGroup()->AI_getMissionAIType() == MISSIONAI_RECON_SPY
			|| GC.getGame().getSorenRandNum(3, "AI Spy Choose Movement") > 0))
		{
			if (AI_reconSpy(3))
			{
				return;
			}
		}
		else
		{
			if (GC.getGame().getSorenRandNum(100, "AI Spy defense (2)") >= iAttackChance)
			{
				if (AI_guardSpy(0))
				{
					return;
				}
			}

			if (AI_cityOffenseSpy(20))
			{
				return;
			}
		}
	}
	
	//if (AI_load(UNITAI_SPY_SEA, MISSIONAI_LOAD_SPECIAL, NO_UNITAI, -1, -1, -1, 0, MOVE_NO_ENEMY_TERRITORY))
	if (AI_load(UNITAI_SPY_SEA, MISSIONAI_LOAD_SPECIAL))
		return;

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_ICBMMove()
{
	PROFILE_FUNC();

//	CvCity* pCity = plot()->getPlotCity();

//	if (pCity != NULL)
//	{
//		if (pCity->AI_isDanger())
//		{
//			if (!(pCity->AI_isDefended()))
//			{
//				if (AI_airCarrier())
//				{
//					return;
//				}
//			}
//		}
//	}
	
	if (airRange() > 0)
	{
		if (AI_nukeRange(airRange()))
		{
			return;
		}
	}
	else if (AI_nuke())
	{
		return;
	}

	if (isCargo())
	{
		getGroup()->pushMission(MISSION_SKIP);
		return;
	}
	
	if (airRange() > 0)
	{
		if (AI_missileLoad(UNITAI_MISSILE_CARRIER_SEA, 2, true))
		{
			return;
		}
		
		if (AI_missileLoad(UNITAI_MISSILE_CARRIER_SEA, 1, false))
		{
			return;
		}
		
		if (AI_getBirthmark() % 3 == 0)
		{
			if (AI_missileLoad(UNITAI_ATTACK_SEA, 0, false))
			{
				return;
			}
		}
		
		if (AI_airOffensiveCity())
		{
			return;
		}
	}

	getGroup()->pushMission(MISSION_SKIP);
}


void CvUnitAI::AI_workerSeaMove()
{
	PROFILE_FUNC();

	CvCity* pCity;
	
	int iI;

	if (!(getGroup()->canDefend()))
	{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      08/20/09                                jdog5000      */
/*                                                                                              */
/* Unit AI, Efficiency                                                                          */
/************************************************************************************************/
		//if (GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot()) > 0)
		if (GET_PLAYER(getOwnerINLINE()).AI_getAnyPlotDanger(plot()))
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
		{
			if (AI_retreatToCity())
			{
				return;
			}
		}
	}

	/* if (AI_improveBonus(20))
	{
		return;
	}

	if (AI_improveBonus(10))
	{
		return;
	} */ // disabled by K-Mod. .. obviously redundant.

	if (AI_improveBonus())
	{
		return;
	}

	// MOD - START - Sea Improvements
	pCity = NULL;

	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		pCity = plot()->getPlotCity();
		if (pCity == NULL)
		{
			pCity = plot()->getWorkingCity();
		}
	}

	if (pCity != NULL)
	{
		if (AI_improveCity(pCity))
		{
			return;
		}
	}

	if (AI_improveLocalPlot(3, pCity))
	{
		return;		
	}

	if (AI_nextCityToImprove(pCity))
	{
		return;
	}
	// MOD - END - Sea Improvements
	
	if (isHuman())
	{
		FAssert(isAutomated());
		if (plot()->getBonusType() != NO_BONUS)
		{
			if ((plot()->getOwnerINLINE() == getOwnerINLINE()) || (!plot()->isOwned()))
			{
				getGroup()->pushMission(MISSION_SKIP);
				return;
			}
		}
		
		for (iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
		{
			CvPlot* pLoopPlot = plotDirection(getX_INLINE(), getY_INLINE(), (DirectionTypes)iI);
			if (pLoopPlot != NULL)
			{
				if (pLoopPlot->getBonusType() != NO_BONUS)
				{
					if (pLoopPlot->isValidDomainForLocation(*this))
					{
						getGroup()->pushMission(MISSION_SKIP);
						return;						
					}					
				}
			}
		}
	}
	
	if (!(isHuman()) && (AI_getUnitAIType() == UNITAI_WORKER_SEA))
	{
		pCity = plot()->getPlotCity();

		if (pCity != NULL)
		{
			if (pCity->getOwnerINLINE() == getOwnerINLINE())
			{
				if (pCity->AI_neededSeaWorkers() == 0)
				{
					if (GC.getGameINLINE().getElapsedGameTurns() > 10)
					{
						if (GET_PLAYER(getOwnerINLINE()).calculateUnitCost() > 0)
						{
							scrap();
							return;
						}
					}
				}
				// MOD - START - RI - Sea worker build/scrap loop
				// else: the city still reports sea-work needed, but this boat found no
				// reachable, buildable target (resource only approachable through rival
				// waters, across a land spit, or past the no-reveal frontier). The boat is
				// standing on its own city tile here, so it is NOT icelocked - the old
				// unconditional scrap just made the city rebuild next turn: build -> can't
				// reach -> scrap -> rebuild. Fall through to AI_retreatToCity / MISSION_SKIP
				// below and park instead. A surviving boat also keeps the city's WORKER_SEA
				// demand satisfied (CvCityAI offsets unit-AI value by existing sea workers),
				// which is what actually breaks the loop.
				// MOD - END - RI - Sea worker build/scrap loop
			}
		}
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_barbAttackSeaMove()
{
	PROFILE_FUNC();

	/* original BTS code
	if (GC.getGameINLINE().getSorenRandNum(2, "AI Barb") == 0)
	{
		if (AI_pillageRange(1))
		{
			return;
		}
	}

	if (AI_anyAttack(2, 25))
	{
		return;
	}

	if (AI_pillageRange(4))
	{
		return;
	}

	if (AI_heal())
	{
		return;
	}
	*/
	// K-Mod
	if (AI_anyAttack(1, 51)) // safe attack
		return;

	if (AI_pillageRange(1)) // near pillage
		return;

	if (AI_heal())
		return;

	if (AI_anyAttack(1, 30)) // reckless attack
		return;

	if (GC.getGameINLINE().getSorenRandNum(10, "AI barb attack sea pillage") < 4 && AI_pillageRange(3)) // long pillage
		return;

	if (GC.getGameINLINE().getSorenRandNum(16, "AI barb attack sea chase") < 15 && AI_anyAttack(2, 45)) // chase
		return;

	// Barb ships will often hang out for a little while blockading before moving on (BBAI)
	if( (GC.getGame().getGameTurn() + AI_getBirthmark())%12 > 5 )
	{
		if( AI_pirateBlockade())
		{
			return;
		}
	}

	// (trap checking from BBAI)
	if( GC.getGameINLINE().getSorenRandNum(3, "AI Check trapped") == 0 )
	{
		// If trapped in small hole in ice or around tiny island, disband to allow other units to be generated
		bool bScrap = true;
		int iMaxRange = baseMoves() + 2;
		for (int iDX = -(iMaxRange); iDX <= iMaxRange; iDX++)
		{
			for (int iDY = -(iMaxRange); iDY <= iMaxRange; iDY++)
			{
				if( bScrap )
				{
					CvPlot* pLoopPlot = plotXY(plot()->getX_INLINE(), plot()->getY_INLINE(), iDX, iDY);
					
					if (pLoopPlot != NULL && AI_plotValid(pLoopPlot))
					{
						int iPathTurns;
						if (generatePath(pLoopPlot, 0, true, &iPathTurns))
						{
							if( iPathTurns > 1 )
							{
								bScrap = false;
							}
						}
					}
				}
			}
		}

		if( bScrap )
		{
			scrap();
			return;
		}
	}
	// K-Mod / BBAI end

	if (AI_patrol())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      02/23/10                                jdog5000      */
/*                                                                                              */
/* Pirate AI                                                                                    */
/************************************************************************************************/
void CvUnitAI::AI_pirateSeaMove()
{
	PROFILE_FUNC();

	CvArea* pWaterArea;

	// heal in defended, unthreatened forts and cities
	if (plot()->isCity(true) && (GET_PLAYER(getOwnerINLINE()).AI_localDefenceStrength(plot(), getTeam()) > 0) && !(GET_PLAYER(getOwnerINLINE()).AI_getAnyPlotDanger(plot(), 2, false)) )
	{
		if (AI_heal())
		{
			return;
		}
	}

	if (plot()->isOwned() && (plot()->getTeam() == getTeam()))
	{
		if (AI_anyAttack(2, 40))
		{
			return;			
		}
		
		//if (AI_protect(30))
		if (AI_defendTeritory(45, 0, 3, true)) // K-Mod
		{
			return;
		}
		

		if (((AI_getBirthmark() / 8) % 2) == 0)
		{
			// Previously code actually blocked grouping
			if (AI_group(UNITAI_PIRATE_SEA, -1, 1, -1, true, false, false, 8))
			{
				return;
			}
		}
	}
	else
	{
		if (AI_anyAttack(2, 51))
		{
			return;
		}
	}

	
	if (GC.getGame().getSorenRandNum(10, "AI Pirate Explore") == 0)
	{
		pWaterArea = plot()->waterArea();

		if (pWaterArea != NULL)
		{
			if (pWaterArea->getNumUnrevealedTiles(getTeam()) > 0)
			{
				if (GET_PLAYER(getOwnerINLINE()).AI_areaMissionAIs(pWaterArea, MISSIONAI_EXPLORE, getGroup()) < (GET_PLAYER(getOwnerINLINE()).AI_neededExplorers(pWaterArea)))
				{
					if (AI_exploreRange(2))
					{
						return;
					}
				}
			}
		}
	}

	if (GC.getGame().getSorenRandNum(11, "AI Pirate Pillage") == 0)
	{
		if (AI_pillageRange(1))
		{
			return;
		}
	}
	
	//Includes heal and retreat to sea routines.
	if (AI_pirateBlockade())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/


void CvUnitAI::AI_attackSeaMove()
{
	PROFILE_FUNC();
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE()); // K-Mod

/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						06/14/09	Solver & jdog5000	*/
/* 																			*/
/* 	Naval AI																*/
/********************************************************************************/
	if (plot()->isCity(true))
	{
		// K-Mod
		int iOurDefense = kOwner.AI_localDefenceStrength(plot(), getTeam(), DOMAIN_LAND, 0);
		int iEnemyOffense = kOwner.AI_localAttackStrength(plot(), NO_TEAM, DOMAIN_LAND, 2);
		// K-Mod end

		if( getDamage() > 0 )	// extra risk to leaving when wounded
		{
			iOurDefense *= 2;
		}

		if (iEnemyOffense > iOurDefense/2) // was 1 vs 1/4
		{
			if (AI_anyAttack(2, 50))
			{
				return;
			}

			if (AI_shadow(UNITAI_ASSAULT_SEA, 4, 34, false, true, baseMoves()))
			{
				return;
			}

			//if (AI_protect(35, 3))
			if (AI_defendTeritory(45, 0, 3, true)) // K-Mod
			{
				return;
			}

			if (AI_retreatToCity())
			{
				return;
			}

			if (AI_safety())
			{
				return;
			}
		}
	}
/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						END								*/
/********************************************************************************/

	if (AI_heal(30, 1))
	{
		return;
	}
	
	if (AI_anyAttack(1, 35))
	{
		return;
	}
	
	if (AI_anyAttack(2, 40))
	{
		return;
	}
	
	if (AI_seaBombardRange(6))
	{
		return;
	}
	
	if (AI_heal(50, 3))
	{
		return;
	}

	if (AI_heal())
	{
		return;
	}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      08/10/09                                jdog5000      */
/*                                                                                              */
/* Naval AI                                                                                     */
/************************************************************************************************/
	// BBAI TODO: Turn this into a function, have docked escort ships do it to
	CvCity* pCity = plot()->getPlotCity();

	if( pCity != NULL )
	{
		if( pCity->isBlockaded() )
		{
			// City under blockade
			// Attacker has low odds since anyAttack checks above passed, try to break if sufficient numbers

			int iAttackers = plot()->plotCount(PUF_isUnitAIType, UNITAI_ATTACK_SEA, -1, NO_PLAYER, getTeam(), PUF_isGroupHead, -1, -1);
			int iBlockaders = kOwner.AI_getWaterDanger(plot(), 4);

			if( iAttackers > (iBlockaders + 2) )
			{
				if( iAttackers > GC.getGameINLINE().getSorenRandNum(2*iBlockaders + 1, "AI - Break blockade") )
				{
					// BBAI TODO: Make odds scale by # of blockaders vs number of attackers
					if (AI_anyAttack(1, 15))
					{
						return;
					}
				}
			}
		}
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
	
	if (AI_group(UNITAI_CARRIER_SEA, /*iMaxGroup*/ 4, 1, -1, true, false, false, /*iMaxPath*/ 5))
	{
		return;
	}
	
	if (AI_group(UNITAI_ATTACK_SEA, /*iMaxGroup*/ 1, -1, -1, true, false, false, /*iMaxPath*/ 3))
	{
		return;
	}
	
	if (!plot()->isOwned() || !isEnemy(plot()->getTeam()))
	{
		/* original bts code
		if (AI_shadow(UNITAI_ASSAULT_SEA, 4, 34))
		{
			return;
		}
		
		if (AI_shadow(UNITAI_CARRIER_SEA, 4, 51))
		{
			return;
		}

		if (AI_group(UNITAI_ASSAULT_SEA, -1, 4, -1, false, false, false))
		{
			return;
		}
	}
	
	if (AI_group(UNITAI_CARRIER_SEA, -1, 1, -1, false, false, false))
	{
		return;
	} */
		// K-Mod / BBAI. I've changed the order of group / shadow.
		// What I'd really like is to join the assault group if the group needs escorts, but shadow if it doesn't.

		// Get at least one shadow per assault group.
		if (AI_shadow(UNITAI_ASSAULT_SEA, 1, -1, true, false, 4))
		{
			return;
		}

		// Allow several attack_sea with large flotillas 
		if (AI_group(UNITAI_ASSAULT_SEA, -1, 4, 4, false, false, false, 4, false, true, false))
		{
			return;
		}

		// allow just a couple with small asault teams
		if (AI_group(UNITAI_ASSAULT_SEA, -1, 2, -1, false, false, false, 5, false, true, false))
		{
			return;
		}

		// Otherwise, try to shadow.
		if (AI_shadow(UNITAI_ASSAULT_SEA, 4, 34, true, false, 4))
		{
			return;
		}

		if (AI_shadow(UNITAI_CARRIER_SEA, 4, 51, true, false, 5))
		{
			return;
		}
	}
	
	if (AI_group(UNITAI_CARRIER_SEA, -1, 1, -1, false, false, false, 10))
	{
		return;
	}
	// K-Mod / BBAI end
	
	if (plot()->isOwned() && (isEnemy(plot()->getTeam())))
	{
		if (AI_blockade())
		{
			return;
		}
	}

	if (AI_pillageRange(4))
	{
		return;
	}
	
	//if (AI_protect(35))
	if (AI_defendTeritory(40, 0, 8)) // K-Mod
	{
		return;
	}

	if (AI_travelToUpgradeCity())
	{
		return;
	}

	// K-Mod
	if (AI_guardBonus(10))
		return;

	if (AI_getBirthmark()%2 == 0 && AI_guardCoast()) // I want some attackSea units to just patrol the area.
		return;
	// K-Mod end

	if (AI_patrol())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_reserveSeaMove()
{
	PROFILE_FUNC();
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE()); // K-Mod

/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						06/14/09	Solver & jdog5000	*/
/* 																			*/
/* 	Naval AI																*/
/********************************************************************************/
	if (plot()->isCity(true))
	{
		// K-Mod
		int iOurDefense = kOwner.AI_localDefenceStrength(plot(), getTeam(), DOMAIN_LAND, 0);
		int iEnemyOffense = kOwner.AI_localAttackStrength(plot(), NO_TEAM, DOMAIN_LAND, 2);
		// K-Mod end

		if( getDamage() > 0 )	// extra risk to leaving when wounded
		{
			iOurDefense *= 2;
		}

		if (iEnemyOffense > iOurDefense/2) // was 1 vs 1/4
		{
			if (AI_anyAttack(2, 60))
			{
				return;
			}

			//if (AI_protect(40))
			if (AI_defendTeritory(45, 0, 3, true)) // K-Mod
			{
				return;
			}

			if (AI_shadow(UNITAI_SETTLER_SEA, 2, -1, false, true, baseMoves()))
			{
				return;
			}

			if (AI_retreatToCity())
			{
				return;
			}

			if (AI_safety())
			{
				return;
			}
		}
	}
/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						END								*/
/********************************************************************************/

	//if (AI_guardBonus(30))
	if (AI_guardBonus(15)) // K-Mod (note: this will defend seafood when we have exactly 1 of them)
	{
		return;
	}

	if (AI_heal(30, 1))
	{
		return;
	}

	if (AI_anyAttack(1, 55))
	{
		return;
	}
	
	if (AI_seaBombardRange(6))
	{
		return;
	}
	
	//if (AI_protect(40))
	if (AI_defendTeritory(45, 0, 5)) // K-Mod
	{
		return;
	}
	
	/* original bts code
	if (AI_shadow(UNITAI_SETTLER_SEA, 1, -1, true))
	{
		return;
	}

	if (AI_group(UNITAI_RESERVE_SEA, 1))
	{
		return;
	}
	
	if (bombardRate() > 0)
	{
		if (AI_shadow(UNITAI_ASSAULT_SEA, 2, 30, true))
		{
			return;
		}
	} */
	// Shadow any nearby settler sea transport out at sea
	if (AI_shadow(UNITAI_SETTLER_SEA, 2, -1, false, true, 5))
	{
		return;
	}
	
	if (AI_group(UNITAI_RESERVE_SEA, 1, -1, -1, false, false, false, 8))
	{
		return;
	}
	
	if (bombardRate() > 0)
	{
		if (AI_shadow(UNITAI_ASSAULT_SEA, 2, 30, true, false, 8))
		{
			return;
		}
	}

	if (AI_heal(50, 3))
	{
		return;
	}

	//if (AI_protect(40))
	if (AI_defendTeritory(45, 0, -1)) // K-Mod
	{
		return;
	}

	if (AI_anyAttack(3, 45))
	{
		return;
	}

	if (AI_heal())
	{
		return;
	}

	if (!isNeverInvisible())
	{
		if (AI_anyAttack(5, 35))
		{
			return;
		}
	}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      01/03/09                                jdog5000      */
/*                                                                                              */
/* Naval AI                                                                                      */
/************************************************************************************************/
	// Shadow settler transport with cargo 
	if (AI_shadow(UNITAI_SETTLER_SEA, 1, -1, true, false, 10))
	{
		return;
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

	if (AI_travelToUpgradeCity())
	{
		return;
	}

	// K-Mod
	if (AI_guardBonus(10))
		return;

	if (AI_guardCoast())
		return;
	// K-Mod end

	if (AI_patrol())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_escortSeaMove()
{
	PROFILE_FUNC();
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE()); // K-Mod

//	// if we have cargo, possibly convert to UNITAI_ASSAULT_SEA (this will most often happen with galleons)
//	// note, this should not happen when we are not the group head, so escort galleons are fine joining a group, just not as head
//	if (hasCargo() && (getUnitAICargo(UNITAI_ATTACK_CITY) > 0 || getUnitAICargo(UNITAI_ATTACK) > 0))
//	{
//		// non-zero AI_unitValue means that UNITAI_ASSAULT_SEA is valid for this unit (that is the check used everywhere)
//		if (GET_PLAYER(getOwnerINLINE()).AI_unitValue(getUnitType(), UNITAI_ASSAULT_SEA, NULL) > 0)
//		{
//			// save old group, so we can merge it back in
//			CvSelectionGroup* pOldGroup = getGroup();
//
//			// this will remove this unit from the current group
//			AI_setUnitAIType(UNITAI_ASSAULT_SEA);
//
//			// merge back the rest of the group into the new group
//			CvSelectionGroup* pNewGroup = getGroup();
//			if (pOldGroup != pNewGroup)
//			{
//				pOldGroup->mergeIntoGroup(pNewGroup);
//			}
//
//			// perform assault sea action
//			AI_assaultSeaMove();
//			return;
//		}
//	}

/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						06/14/09	Solver & jdog5000	*/
/* 																			*/
/* 	Naval AI																*/
/********************************************************************************/
	if (plot()->isCity(true)) //prioritize getting outta there
	{
		// K-Mod
		int iOurDefense = kOwner.AI_localDefenceStrength(plot(), getTeam(), DOMAIN_LAND, 0);
		int iEnemyOffense = kOwner.AI_localAttackStrength(plot(), NO_TEAM, DOMAIN_LAND, 2);
		// K-Mod end

		if( getDamage() > 0 )	// extra risk to leaving when wounded
		{
			iOurDefense *= 2;
		}

		if (iEnemyOffense > iOurDefense/2) // was 1 vs 1/4
		{
			if (AI_anyAttack(1, 60))
			{
				return;
			}

			if (AI_group(UNITAI_ASSAULT_SEA, -1, /*iMaxOwnUnitAI*/ 1, -1, /*bIgnoreFaster*/ true, false, false, /*iMaxPath*/ baseMoves()))
			{
				return;
			}

			if (AI_retreatToCity())
			{
				return;
			}

			if (AI_safety())
			{
				return;
			}
		}
	}
/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						END								*/
/********************************************************************************/

	if (AI_heal(30, 1))
	{
		return;
	}

	if (AI_anyAttack(1, 55))
	{
		return;
	}

/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						9/14/08			jdog5000		*/
/* 																			*/
/* 	Naval AI																*/
/********************************************************************************/
	// Galleons can get stuck with this AI type since they don't upgrade to any escort unit
	// Galleon escorts are much less useful once Frigates or later are available
	if (!isHuman() && !isBarbarian())
	{
		if( getCargo() > 0 && (GC.getUnitInfo(getUnitType()).getSpecialCargo() == NO_SPECIALUNIT) )
		{
			//Obsolete?
			int iValue = kOwner.AI_unitValue(getUnitType(), AI_getUnitAIType(), area());
			int iBestValue = kOwner.AI_bestAreaUnitAIValue(AI_getUnitAIType(), area());
			
			if (iValue < iBestValue)
			{
				if (kOwner.AI_unitValue(getUnitType(), UNITAI_ASSAULT_SEA, area()) > 0)
				{
					AI_setUnitAIType(UNITAI_ASSAULT_SEA);
					return;
				}

				if (kOwner.AI_unitValue(getUnitType(), UNITAI_SETTLER_SEA, area()) > 0)
				{
					AI_setUnitAIType(UNITAI_SETTLER_SEA);
					return;
				}

				scrap();
			}
		}
	}	
/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						END								*/
/********************************************************************************/
	
	if (AI_group(UNITAI_CARRIER_SEA, -1, /*iMaxOwnUnitAI*/ 0, -1, /*bIgnoreFaster*/ true))
	{
		return;
	}
		
	if (AI_group(UNITAI_ASSAULT_SEA, -1, /*iMaxOwnUnitAI*/ 0, -1, /*bIgnoreFaster*/ true, false, false, /*iMaxPath*/ 3))
	{
		return;
	}

	if (AI_heal(50, 3))
	{
		return;
	}

	if (AI_pillageRange(2))
	{
		return;
	}
	
	//if (AI_group(UNITAI_MISSILE_CARRIER_SEA, 1, 1, true))
	if (AI_group(UNITAI_MISSILE_CARRIER_SEA, 1, 1, -1, true)) // K-Mod. (presumably this is what they meant)
	{
		return;
	}

	if (AI_group(UNITAI_ASSAULT_SEA, 1, /*iMaxOwnUnitAI*/ 0, /*iMinUnitAI*/ -1, /*bIgnoreFaster*/ true))
	{
		return;
	}
	
	if (AI_group(UNITAI_ASSAULT_SEA, -1, /*iMaxOwnUnitAI*/ 2, /*iMinUnitAI*/ -1, /*bIgnoreFaster*/ true))
	{
		return;
	}
	
	if (AI_group(UNITAI_CARRIER_SEA, -1, /*iMaxOwnUnitAI*/ 2, /*iMinUnitAI*/ -1, /*bIgnoreFaster*/ true))
	{
		return;
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      01/01/09                                jdog5000      */
/*                                                                                              */
/* Naval AI                                                                                      */
/************************************************************************************************/
/* original bts code
	if (AI_group(UNITAI_ASSAULT_SEA, -1, 4, -1, true))
	{
		return;
	}
*/
	// Group only with large flotillas first
	if (AI_group(UNITAI_ASSAULT_SEA, -1, /*iMaxOwnUnitAI*/ 4, /*iMinUnitAI*/ 3, /*bIgnoreFaster*/ true))
	{
		return;
	}

	if (AI_shadow(UNITAI_SETTLER_SEA, 2, -1, false, true, 4))
	{
		return;
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/	

	if (AI_heal())
	{
		return;
	}

	if (AI_travelToUpgradeCity())
	{
		return;
	}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      04/18/10                                jdog5000      */
/*                                                                                              */
/* Naval AI                                                                                     */
/************************************************************************************************/
	// If nothing else useful to do, escort nearby large flotillas even if they're faster
	// Gives Caravel escorts something to do during the Galleon/pre-Frigate era
	if (AI_group(UNITAI_ASSAULT_SEA, -1, /*iMaxOwnUnitAI*/ 4, /*iMinUnitAI*/ 3, /*bIgnoreFaster*/ false, false, false, 4, false, true))
	{
		return;
	}

	if (AI_group(UNITAI_ASSAULT_SEA, -1, /*iMaxOwnUnitAI*/ 2, /*iMinUnitAI*/ -1, /*bIgnoreFaster*/ false, false, false, 1, false, true))
	{
		return;
	}

	// Pull back to primary area if it's not too far so primary area cities know you exist
	// and don't build more, unnecessary escorts
	/* original code
	if (AI_retreatToCity(true,false,6))
	{
		return;
	} */
	// K-Mod. We don't want to actually end our turn inside the city...
	if (AI_guardCoast(true))
		return;
	// K-Mod end
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_exploreSeaMove()
{
	PROFILE_FUNC();
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE()); // K-Mod

/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						10/21/08	Solver & jdog5000	*/
/* 																			*/
/* 	Naval AI																*/
/********************************************************************************/
	if (plot()->isCity(true)) //prioritize getting outta there
	{
		// K-Mod
		int iOurDefense = kOwner.AI_localDefenceStrength(plot(), getTeam(), DOMAIN_LAND, 0);
		int iEnemyOffense = kOwner.AI_localAttackStrength(plot(), NO_TEAM, DOMAIN_LAND, 2);
		// K-Mod end

		if( getDamage() > 0 )	// extra risk to leaving when wounded
		{
			iOurDefense *= 2;
		}

		if (iEnemyOffense > iOurDefense/2) // was 1 vs 1/4
		{
			if (!isHuman())
			{
				if (AI_anyAttack(1, 60))
				{
					return;
				}
			}

			if (AI_retreatToCity())
			{
				return;
			}

			if (AI_safety())
			{
				return;
			}
		}
	}
/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						END								*/
/********************************************************************************/

	CvArea* pWaterArea = plot()->waterArea();

	if (!isHuman())
	{
		if (AI_anyAttack(1, 60))
		{
			return;
		}
	}
	
	if (!isHuman() && !isBarbarian()) //XXX move some of this into a function? maybe useful elsewhere
	{
		//Obsolete?
		int iValue = kOwner.AI_unitValue(getUnitType(), AI_getUnitAIType(), area());
		int iBestValue = kOwner.AI_bestAreaUnitAIValue(AI_getUnitAIType(), area());
		
		if (iValue < iBestValue)
		{
			//Transform
			if (kOwner.AI_unitValue(getUnitType(), UNITAI_WORKER_SEA, area()) > 0)
			{
				AI_setUnitAIType(UNITAI_WORKER_SEA);
				return;
			}
			
			if (kOwner.AI_unitValue(getUnitType(), UNITAI_PIRATE_SEA, area()) > 0)
			{
				AI_setUnitAIType(UNITAI_PIRATE_SEA);
				return;
			}
			
			if (kOwner.AI_unitValue(getUnitType(), UNITAI_MISSIONARY_SEA, area()) > 0)
			{
				AI_setUnitAIType(UNITAI_MISSIONARY_SEA);
				return;
			}
			
			if (kOwner.AI_unitValue(getUnitType(), UNITAI_RESERVE_SEA, area()) > 0)
			{
				AI_setUnitAIType(UNITAI_RESERVE_SEA);
				return;
			}
			scrap();
			return;
		}		
	}

	if (getDamage() > 0)
	{
		// MOD - START - Feature Damage Immunity
		if ((plot()->getFeatureType() == NO_FEATURE) || (GC.getFeatureInfo(plot()->getFeatureType()).getTurnDamage() == 0) || getGroup()->isImmuneToDamageFromFeature(plot()->getFeatureType()))
		// MOD - END - Feature Damage Immunity
		{
			getGroup()->pushMission(MISSION_HEAL);
			return;
		}
	}

	if (!isHuman())
	{
		if (AI_pillageRange(1))
		{
			return;
		}
	}

	if (AI_exploreRange(4))
	{
		return;
	}

	if (!isHuman())
	{
		if (AI_pillageRange(4))
		{
			return;
		}
	}

	if (AI_explore())
	{
		return;
	}

	if (!isHuman())
	{
		if (AI_pillage())
		{
			return;
		}
	}
	
	if (!isHuman())
	{
		if (AI_travelToUpgradeCity())
		{
			return;
		}
	}

	if (!(isHuman()) && (AI_getUnitAIType() == UNITAI_EXPLORE_SEA))
	{
		pWaterArea = plot()->waterArea();

		if (pWaterArea != NULL)
		{
			if (kOwner.AI_totalWaterAreaUnitAIs(pWaterArea, UNITAI_EXPLORE_SEA) > kOwner.AI_neededExplorers(pWaterArea))
			{
				if (kOwner.calculateUnitCost() > 0)
				{
					scrap();
					return;
				}
			}
		}
	}

	if (AI_patrol())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      04/18/10                                jdog5000      */
/*                                                                                              */
/* Naval AI                                                                                     */
/************************************************************************************************/
void CvUnitAI::AI_assaultSeaMove()
{
	PROFILE_FUNC();
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE()); // K-Mod

	FAssert(AI_getUnitAIType() == UNITAI_ASSAULT_SEA);

	bool bEmpty = !getGroup()->hasCargo();
	bool bFull = getGroup()->getCargo() > 0 && getGroup()->AI_isFull();

	if (plot()->isCity(true))
	{
		// K-Mod
		int iOurDefense = kOwner.AI_localDefenceStrength(plot(), getTeam(), DOMAIN_LAND, 0);
		int iEnemyOffense = kOwner.AI_localAttackStrength(plot(), NO_TEAM, DOMAIN_LAND, 2);
		// K-Mod end

		if( getDamage() > 0 )	// extra risk to leaving when wounded
		{
			iOurDefense *= 2;
		}

		if (iEnemyOffense > iOurDefense/4) // was 1 vs 1/8
		{
			if (iEnemyOffense > iOurDefense/2) // was 1 vs 1/4
			{
				if( !bEmpty )
				{
					getGroup()->unloadAll();
				}

				if (AI_anyAttack(1, 65))
				{
					return;
				}

				// Retreat to primary area first
				if (AI_retreatToCity(true))
				{
					return;
				}

				if (AI_retreatToCity())
				{
					return;
				}

				if (AI_safety())
				{
					return;
				}
			}

			// MOD - START - RI - Island Foothold AI
			// A colonial civ ASSEMBLING an invasion does not dump here. This dump throws a part-loaded stack
			// back onto the dock whenever the city has "enemy strength" nearby - but iEnemyOffense is
			// AI_localAttackStrength with NO_TEAM, so roaming BARBARIANS count, and a colonial staging port
			// on a barbarian frontier ALWAYS has barbarians in the neighbourhood. So the very army being
			// mustered to invade them was unloaded every turn, re-boarded the next (AI_load), and never
			// assembled - the flip-flop. Genuine danger is still handled: the stronger branch above
			// (iEnemyOffense > iOurDefense/2) unloads and retreats regardless of strategy, so a colony truly
			// under assault still drops its garrison to defend; this only stops the mild "some barbs about,
			// so scatter the half-built invasion" churn.
			
			bool bColonialMustering = (AI_ISLAND_FOOTHOLD_ENABLE > 0
				&& kOwner.AI_isDoStrategy(AI_STRATEGY_COLONIAL)
				&& plot()->getOwnerINLINE() == getOwnerINLINE());
			if( !bFull && !bEmpty && !bColonialMustering )
			{
				getGroup()->unloadAll();
				getGroup()->pushMission(MISSION_SKIP);
				return;
			}
			// MOD - END - RI - Island Foothold AI
		}
	}

	// MOD - START - RI - Island Foothold AI
	// A hull that cannot cross open water is no part of a colonial expedition. COLONIAL is the
	// ocean-crossing case, so a coastal transport in the assault pool does two kinds of harm: it hoards
	// troops it can never deliver  Put the men ashore in one of our cities and stand the hull down for the
	// duration: the troops are then free to garrison or to wait for a hull that can actually sail, instead
	// of touring the coastline aboard one that cannot.
	
	if (!isBarbarian() && AI_ISLAND_FOOTHOLD_ENABLE > 0
		&& kOwner.AI_isDoStrategy(AI_STRATEGY_COLONIAL)
		&& kOwner.AI_unitImpassableCount(getUnitType()) > 0
		&& kOwner.AI_canTrainOceanCapableAI(UNITAI_ASSAULT_SEA))
	{
		if (getGroup()->hasCargo())
		{
			if (plot()->isCity() && plot()->getOwnerINLINE() == getOwnerINLINE())
			{
				getGroup()->unloadAll();
			}
			else if (AI_retreatToCity())
			{
				// Carry them home first - land units cannot step off onto open water.
				return;
			}
		}
		// Stood down: take no assault cargo while the strategy runs.
		getGroup()->pushMission(MISSION_SKIP);
		return;
	}
	// MOD - END - RI - Island Foothold AI

	if (bEmpty)
	{
		if (AI_anyAttack(1, 65))
		{
			return;
		}
		/*if (AI_anyAttack(1, 45))
		{
			return;
		}*/ // disabled by K-Mod. (redundant)
	}

	bool bReinforce = false;
	bool bAttack = false;
	bool bNoWarPlans = (GET_TEAM(getTeam()).getAnyWarPlanCount(true) == 0);
	bool bAttackBarbarian = false;
	//bool bLandWar = false;
	bool bIsBarbarian = isBarbarian();
	
	// Count forts as cities
	bool bIsCity = plot()->isCity(true);

	// Cargo if already at war
	//int iTargetReinforcementSize = (bIsBarbarian ? AI_stackOfDoomExtra() : 2);
	int iTargetReinforcementSize = (bIsBarbarian ? 2 : AI_stackOfDoomExtra()); // K-Mod. =\

	// Cargo to launch a new invasion
	int iTargetInvasionSize = 2*iTargetReinforcementSize;

	// K-Mod. If we are already en route for invasion, decrease the threshold.
	// (One reason for this decrease is that the threshold may actually increase midway through the journey. We don't want to turn back because of that!)
	if (getGroup()->AI_getMissionAIType() == MISSIONAI_ASSAULT)
	{
		iTargetReinforcementSize = iTargetReinforcementSize*2/3;
		iTargetInvasionSize = iTargetInvasionSize*2/3;
	}
	// K-Mod end

	int iCargo = getGroup()->getCargo();
	int iEscorts = getGroup()->countNumUnitAIType(UNITAI_ESCORT_SEA) + getGroup()->countNumUnitAIType(UNITAI_ATTACK_SEA);

	AreaAITypes eAreaAIType = area()->getAreaAIType(getTeam());
	//bLandWar = !bIsBarbarian && ((eAreaAIType == AREAAI_OFFENSIVE) || (eAreaAIType == AREAAI_DEFENSIVE) || (eAreaAIType == AREAAI_MASSING));
	bool bLandWar = !bIsBarbarian && kOwner.AI_isLandWar(area()); // K-Mod

	// Plot danger case handled above

	if( hasCargo() && (getUnitAICargo(UNITAI_SETTLE) > 0 || getUnitAICargo(UNITAI_WORKER) > 0) )
	{
		// Dump inappropriate load at first oppurtunity after pick up
		if( bIsCity && (plot()->getOwnerINLINE() == getOwnerINLINE()) )
		{		
			getGroup()->unloadAll();
			/* original code
			getGroup()->pushMission(MISSION_SKIP);
			return; */
			iCargo = 0; // K-Mod. I see no need to skip.
		}
		else
		{
			if( !isFull() )
			{
				if(AI_pickupStranded(NO_UNITAI, 1))
				{
					return;
				}
			}

			if (AI_retreatToCity(true))
			{
				return;
			}

			if (AI_retreatToCity())
			{
				return;
			}
		}
	}

	if (bIsCity)
	{
		CvCity* pCity = plot()->getPlotCity();

		if( pCity != NULL && (plot()->getOwnerINLINE() == getOwnerINLINE()) ) 
		{
			// split out galleys from stack of ocean capable ships
			if( kOwner.AI_unitImpassableCount(getUnitType()) == 0 && getGroup()->getNumUnits() > 1 )
			{
				//getGroup()->AI_separateImpassable();
				// K-Mod
				if (getGroup()->AI_separateImpassable())
				{
					// recalculate cached variables.
					bEmpty = !getGroup()->hasCargo();
					bFull = getGroup()->getCargo() > 0 && getGroup()->AI_isFull();
					iCargo = getGroup()->getCargo();
					iEscorts = getGroup()->countNumUnitAIType(UNITAI_ESCORT_SEA) + getGroup()->countNumUnitAIType(UNITAI_ATTACK_SEA);
				}
				// K-Mod end
			}

			// galleys with upgrade available should get that ASAP
			if( kOwner.AI_unitImpassableCount(getUnitType()) > 0 )
			{
				CvCity* pUpgradeCity = getUpgradeCity(false);
				if( pUpgradeCity != NULL && pUpgradeCity == pCity )
				{
					// Wait for upgrade, this unit is top upgrade priority
					getGroup()->pushMission(MISSION_SKIP);
					return;
				}
			}
		}

		if( (iCargo > 0) )
		{
			if( pCity != NULL )
			{
				if( (GC.getGameINLINE().getGameTurn() - pCity->getGameTurnAcquired()) <= 1 )
				{
					if( pCity->getPreviousOwner() != NO_PLAYER )
					{
						// Just captured city, probably from naval invasion.  If area targets, drop cargo and leave so as to not to be lost in quick counter attack
						if( GET_TEAM(getTeam()).countEnemyPowerByArea(plot()->area()) > 0 )
						{
							getGroup()->unloadAll();

							if( iEscorts > 2 )
							{
								if( getGroup()->countNumUnitAIType(UNITAI_ESCORT_SEA) > 1 && getGroup()->countNumUnitAIType(UNITAI_ATTACK_SEA) > 0 )
								{
									getGroup()->AI_separateAI(UNITAI_ATTACK_SEA);
									getGroup()->AI_separateAI(UNITAI_RESERVE_SEA);

									iEscorts = getGroup()->countNumUnitAIType(UNITAI_ESCORT_SEA);
								}
							}
							iCargo = getGroup()->getCargo();
						}
					}
				}
			}
		}

		if( (iCargo > 0) && (iEscorts == 0) )
		{
			if (AI_group(UNITAI_ASSAULT_SEA,-1,-1,-1,/*bIgnoreFaster*/true,false,false,/*iMaxPath*/1,false,/*bCargoOnly*/true,false,MISSIONAI_ASSAULT))
			{
				return;
			}

			if( plot()->plotCount(PUF_isUnitAIType, UNITAI_ESCORT_SEA, -1, getOwnerINLINE(), NO_TEAM, PUF_isGroupHead, -1, -1) > 0 )
			{
				// Loaded but with no escort, wait for escorts in plot to join us
				getGroup()->pushMission(MISSION_SKIP);
				return;
			}

			MissionAITypes eMissionAIType = MISSIONAI_GROUP;
			if( (kOwner.AI_unitTargetMissionAIs(this, &eMissionAIType, 1, getGroup(), 3) > 0) || (kOwner.AI_getWaterDanger(plot(), 4, false) > 0) )
			{
				// Loaded but with no escort, wait for others joining us soon or avoid dangerous waters
				getGroup()->pushMission(MISSION_SKIP);
				return;
			}
		}

		if (bLandWar)
		{
			if ( iCargo > 0 )
			{
				if( (eAreaAIType == AREAAI_DEFENSIVE) || (pCity != NULL && pCity->AI_isDanger()))
				{
					// Unload cargo when on defense or if small load of troops and can reach enemy city over land (generally less risky)
					getGroup()->unloadAll();
					getGroup()->pushMission(MISSION_SKIP);
					return;
				}
			}

			if (iCargo >= iTargetReinforcementSize)
			{
				getGroup()->AI_separateEmptyTransports();

				if( !(getGroup()->hasCargo()) )
				{
					// this unit was empty group leader
					//getGroup()->pushMission(MISSION_SKIP);
					//return;
					// K-Mod. (and I've made a second if iCargo > thing)
					FAssert(getGroup()->getNumUnits() == 1);
					iCargo = 0;
					iEscorts = 0;
				}
			}
			if (iCargo >= iTargetReinforcementSize)
			{
				// Send ready transports
				if (AI_assaultSeaReinforce(false))
				{
					return;
				}

				//if( iCargo >= iTargetInvasionSize )
				// Disabled by K-Mod. (otherwise groups trying to take a short-cut by boat will get stuck.)
				{
					if (AI_assaultSeaTransport(false, true))
					{
						return;
					}
					// MOD - START - RI - City Attack Stack Composition
					// AI_assaultSeaTransport may put junk cargo ashore and still decline to sail; recount
					iCargo = getGroup()->getCargo();
					bEmpty = (iCargo == 0);
					bFull = iCargo > 0 && getGroup()->AI_isFull();
					// MOD - END - RI - City Attack Stack Composition
				}
			}
		}
		else
		{
			if ( (eAreaAIType == AREAAI_ASSAULT) )
			{
				if( iCargo >= iTargetInvasionSize )
				{
					bAttack = true;
				}
			}
			
			if( (eAreaAIType == AREAAI_ASSAULT) || (eAreaAIType == AREAAI_ASSAULT_ASSIST) )
			{
				if( (bFull && iCargo > cargoSpace()) || (iCargo >= iTargetReinforcementSize) )
				{
					bReinforce = true;
				}
			}
		}

		/* original bbai code
		if( !bAttack && !bReinforce && (plot()->getTeam() == getTeam()) )
		{
			if( iEscorts > 3 && iEscorts > (2*getGroup()->countNumUnitAIType(UNITAI_ASSAULT_SEA)) )
			{
				// If we have too many escorts, try freeing some for others
				getGroup()->AI_separateAI(UNITAI_ATTACK_SEA);
				getGroup()->AI_separateAI(UNITAI_RESERVE_SEA);

				iEscorts = getGroup()->countNumUnitAIType(UNITAI_ESCORT_SEA);
				if( iEscorts > 3 && iEscorts > (2*getGroup()->countNumUnitAIType(UNITAI_ASSAULT_SEA)) )
				{
					getGroup()->AI_separateAI(UNITAI_ESCORT_SEA);
				}
			}
		} */
		// K-Mod, same purpose, different implementation.
		// keep ungrouping escort units until we don't have too many.
		if (!bAttack && !bReinforce && plot()->getTeam() == getTeam())
		{
			int iAssaultUnits = getGroup()->countNumUnitAIType(UNITAI_ASSAULT_SEA);
			CLLNode<IDInfo>* pEntityNode = getGroup()->headUnitNode();
			while (iEscorts > 3 && iEscorts > 2*iAssaultUnits && iEscorts > 2*iCargo && pEntityNode != NULL)
			{
				CvUnit* pLoopUnit = ::getUnit(pEntityNode->m_data);
				pEntityNode = getGroup()->nextUnitNode(pEntityNode);
				// (maybe we should adjust this to ungroup "escorts" last?)
				if (!pLoopUnit->hasCargo())
				{
					switch (pLoopUnit->AI_getUnitAIType())
					{
					case UNITAI_ATTACK_SEA:
					case UNITAI_RESERVE_SEA:
					case UNITAI_ESCORT_SEA:
						pLoopUnit->joinGroup(NULL);
						iEscorts--;
						break;
					default:
						break;
					}
				}
			}
			FAssert(!(iEscorts > 3 && iEscorts > 2*iAssaultUnits && iEscorts > 2*iCargo));
		}
		// K-Mod end

		MissionAITypes eMissionAIType = MISSIONAI_GROUP;
		if( kOwner.AI_unitTargetMissionAIs(this, &eMissionAIType, 1, getGroup(), 1) > 0 )
		{
			// Wait for units which are joining our group this turn
			getGroup()->pushMission(MISSION_SKIP);
			return;
		}

		if( !bFull )
		{
			if( bAttack )
			{
				eMissionAIType = MISSIONAI_LOAD_ASSAULT;
				if( kOwner.AI_unitTargetMissionAIs(this, &eMissionAIType, 1, getGroup(), 1) > 0 )
				{
					// Wait for cargo which will load this turn
					getGroup()->pushMission(MISSION_SKIP);
					return;
				}
			}
			else if( kOwner.AI_unitTargetMissionAIs(this, MISSIONAI_LOAD_ASSAULT) > 0 )
			{
				// Wait for cargo which is on the way
				getGroup()->pushMission(MISSION_SKIP);
				return;
			}
		}

		if( !bAttack && !bReinforce )
		{
			if ( iCargo > 0 )
			{
				if (AI_group(UNITAI_ASSAULT_SEA,-1,-1,-1,/*bIgnoreFaster*/true,false,false,/*iMaxPath*/5,false,/*bCargoOnly*/true,false,MISSIONAI_ASSAULT))
				{
					return;
				}
			}
			/* original code
			else if (plot()->getTeam() == getTeam() && getGroup()->getNumUnits() > 1)
			{
				CvCity* pCity = plot()->getPlotCity();
				if( pCity != NULL && (GC.getGameINLINE().getGameTurn() - pCity->getGameTurnAcquired()) > 10 )
				{
					if( pCity->plot()->plotCount(PUF_isAvailableUnitAITypeGroupie, UNITAI_ATTACK_CITY, -1, getOwnerINLINE()) < iTargetReinforcementSize )
					{
						// Not attacking, no cargo so release any escorts, attack ships, etc and split transports
						getGroup()->AI_makeForceSeparate();
					}
				}
			} */ // moved by K-Mod
		}
	}
	
	if (!bIsCity)
	{
		if( iCargo >= iTargetInvasionSize )
		{
			bAttack = true;
		}

		if ((iCargo >= iTargetReinforcementSize) || (bFull && iCargo > cargoSpace()))
		{
			bReinforce = true;
		}

		CvPlot* pAdjacentPlot = NULL;
		for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
		{
			pAdjacentPlot = plotDirection(getX_INLINE(), getY_INLINE(), ((DirectionTypes)iI));
			if( pAdjacentPlot != NULL )
			{
				if( iCargo > 0 )
				{
					CvCity* pAdjacentCity = pAdjacentPlot->getPlotCity();
					if( pAdjacentCity != NULL && pAdjacentCity->getOwner() == getOwnerINLINE() && pAdjacentCity->getPreviousOwner() != NO_PLAYER )
					{
						if( (GC.getGameINLINE().getGameTurn() - pAdjacentCity->getGameTurnAcquired()) < 5 )
						{
							// If just captured city and we have some cargo, dump units in city
							getGroup()->pushMission(MISSION_MOVE_TO, pAdjacentPlot->getX_INLINE(), pAdjacentPlot->getY_INLINE(), 0, false, false, NO_MISSIONAI, pAdjacentPlot);
							// K-Mod note: this use to use missionAI_assault. I've changed it because assault would suggest to the troops that they should stay onboard.
							return;
						}
					}
				}
				else 
				{
					if (pAdjacentPlot->isOwned() && isEnemy(pAdjacentPlot->getTeam()))
					{
						if( pAdjacentPlot->getNumDefenders(getOwnerINLINE()) > 2 )
						{
							// if we just made a dropoff in enemy territory, release sea bombard units to support invaders
							if ((getGroup()->countNumUnitAIType(UNITAI_ATTACK_SEA) + getGroup()->countNumUnitAIType(UNITAI_RESERVE_SEA)) > 0)
							{
								bool bMissionPushed = false;
								
								if (AI_seaBombardRange(1))
								{
									bMissionPushed = true;
								}

								CvSelectionGroup* pOldGroup = getGroup();

								//Release any Warships to finish the job.
								getGroup()->AI_separateAI(UNITAI_ATTACK_SEA);
								getGroup()->AI_separateAI(UNITAI_RESERVE_SEA);

								// Fixed bug in next line with checking unit type instead of unit AI
								if (pOldGroup == getGroup() && AI_getUnitAIType() == UNITAI_ASSAULT_SEA)
								{
									// Need to be sure all units can move
									if( getGroup()->canAllMove() )
									{
										if (AI_retreatToCity(true))
										{
											bMissionPushed = true;
										}
									}
								}

								if (bMissionPushed)
								{
									return;
								}
							}
						}
					}
				}
			}
		}

		if(iCargo > 0)
		{
			MissionAITypes eMissionAIType = MISSIONAI_GROUP;
			if( kOwner.AI_unitTargetMissionAIs(this, &eMissionAIType, 1, getGroup(), 1) > 0 )
			{
				if( iEscorts < kOwner.AI_getWaterDanger(plot(), 2, false) )
				{
					// Wait for units which are joining our group this turn (hopefully escorts)
					getGroup()->pushMission(MISSION_SKIP);
					return;
				}
			}
		}
	}

	if (bIsBarbarian)
	{
		if (getGroup()->isFull() || iCargo > iTargetInvasionSize)
		{
			if (AI_assaultSeaTransport(false))
			{
				return;
			}
			// MOD - START - RI - City Attack Stack Composition
			// AI_assaultSeaTransport may put junk cargo ashore and still decline to sail; recount
			iCargo = getGroup()->getCargo();
			bEmpty = (iCargo == 0);
			bFull = iCargo > 0 && getGroup()->AI_isFull();
			// MOD - END - RI - City Attack Stack Composition
		}
		else
		{
			if (AI_pickup(UNITAI_ATTACK_CITY, true, 5))
			{
				return;
			}

			if (AI_pickup(UNITAI_ATTACK, true, 5))
			{
				return;
			}

			if (AI_retreatToCity())
			{
				return;
			}

			if( !(getGroup()->getCargo()) )
			{
				AI_barbAttackSeaMove();
				return;
			}

			if( AI_safety() )
			{
				return;
			}

			getGroup()->pushMission(MISSION_SKIP);
			return;
		}
	}
	else
	{
		if (bAttack || bReinforce)
		{
			if( bIsCity )
			{
				getGroup()->AI_separateEmptyTransports();
			}

			if( !(getGroup()->hasCargo()) )
			{
				// this unit was empty group leader
				//getGroup()->pushMission(MISSION_SKIP);
				//return;
				bAttack = bReinforce = false; // K-Mod
				iCargo = 0;
			}
		}
		if (bAttack || bReinforce) // K-Mod
		{
			FAssert(getGroup()->hasCargo());

			//BBAI TODO: Check that group has escorts, otherwise usually wait

			if( bAttack )
			{
				if( bReinforce && (AI_getBirthmark()%2 == 0) )
				{
					if (AI_assaultSeaReinforce())
					{
						return;
					}
					bReinforce = false;
				}

				if (AI_assaultSeaTransport())
				{
					return;
				}
				// MOD - START - RI - City Attack Stack Composition
				// AI_assaultSeaTransport may put junk cargo ashore and still decline to sail; recount
				iCargo = getGroup()->getCargo();
				bEmpty = (iCargo == 0);
				bFull = iCargo > 0 && getGroup()->AI_isFull();
				// MOD - END - RI - City Attack Stack Composition
			}

			// If not enough troops for own invasion, 
			if( bReinforce )
			{
				if (AI_assaultSeaReinforce())
				{
					return;
				}
			}
		}

		// MOD - START - RI - Island Foothold AI
		// Barbarian assaults used to require a completely empty war-plan slate (bNoWarPlans),
		// which mid-game is almost never true - one distant war plan froze barb-island conquest
		// for good. Allow them whenever no war is hot or imminent and this staging area has no
		// war business of its own. Reinforcing runs from half a stack; taking a city still
		// requires the full load.
		
		bool bFootholdEnabled = (AI_ISLAND_FOOTHOLD_ENABLE > 0);
		bool bRelaxedBarbGate = !bLandWar
			&& (eAreaAIType != AREAAI_ASSAULT)
			&& (eAreaAIType != AREAAI_ASSAULT_MASSING)
			&& (eAreaAIType != AREAAI_ASSAULT_ASSIST)
			&& (GET_TEAM(getTeam()).getAtWarCount(true) == 0)
			&& !GET_TEAM(getTeam()).AI_isSneakAttackReady();
			
		// A colonial civ is a legitimate barbarian invader by definition - at peace (or riding out a war
		// that isn't going badly), frontier still open, hulls that can cross. It must be admitted
		// explicitly, because bRelaxedBarbGate above insists the area is not in an ASSAULT posture -
		// and putting the home area INTO an ASSAULT posture over a barbarian landmass is exactly what
		// makes the troops board in the first place (AI_calculateAreaAIType). Without this, the gate
		// meant to permit barbarian assaults is switched off by the very posture that enables them.
		
		bool bBarbAssaultOK = bNoWarPlans
			|| (bFootholdEnabled && (bRelaxedBarbGate || kOwner.AI_isDoStrategy(AI_STRATEGY_COLONIAL)));
			
		// TWO bars, both absolute (no birthmark). The ENTRY bar is tiny - any load may reinforce a siege
		// already in progress, and topping one up with two spare units is worth doing. The ASSAULT bar is
		// the real gate: a FRESH landing (no siege to join) must carry a concentrated, viable stack, so a
		// lone low-capacity transport does not dribble a handful of troops onto a barbarian coast and die.
		// Below the assault bar the block falls through to AI_omniGroup / AI_pickup downstream, which is
		// exactly the concentration we want - the fleet gathers more transports or more troops and tries
		// again, instead of launching under-strength. This is why the bar can be set generously: production
		// is not the bottleneck (even small civs build plenty of hulls and troops), assembling them into one
		// stack is, and a higher bar forces that assembly. AI_stackOfDoomExtra() is deliberately NOT used
		// here - it is seeded from the transport's birthmark, so it gave every fleet a different threshold
		// and turned "is this stack big enough" into a per-boat lottery.
		
		int iBarbReinforceSize = bFootholdEnabled ? 2 : iTargetReinforcementSize;
		int iBarbAssaultSize = bFootholdEnabled ? AI_COLONIAL_MIN_ASSAULT_STACK : iTargetReinforcementSize;


		if( bBarbAssaultOK && (iCargo >= iBarbReinforceSize) )
		{
			bAttackBarbarian = true;

			getGroup()->AI_separateEmptyTransports();

			if( !(getGroup()->hasCargo()) )
			{
				// this unit was empty group leader
				getGroup()->pushMission(MISSION_SKIP);
				return;
			}

			// First, feed any siege already in progress - this is ungated by stack size, because the
			// capturing units are already ashore and a boatload of anything is a useful reinforcement.
			
			FAssert(getGroup()->hasCargo());
			if (AI_assaultSeaReinforce(bAttackBarbarian))
			{
				return;
			}

			// Then, only with a concentrated stack, launch a FRESH landing to take a city. Under the
			// assault bar we deliberately do NOT land: falling through leads to AI_omniGroup / AI_pickup
			// below, which gather more transports and troops so the next attempt sails a viable stack
			// instead of dribbling a lone caravel-load onto a defended coast 
			
			if (iCargo >= iBarbAssaultSize)
			{
				FAssert(getGroup()->hasCargo());
				if (AI_assaultSeaTransport(bAttackBarbarian))
				{
					return;
				}
				// MOD - START - RI - City Attack Stack Composition
				// AI_assaultSeaTransport may put junk cargo ashore and still decline to sail; recount
				iCargo = getGroup()->getCargo();
				bEmpty = (iCargo == 0);
				bFull = iCargo > 0 && getGroup()->AI_isFull();
				// MOD - END - RI - City Attack Stack Composition
			}
			else
			{
				// Under-sized: MERGE with another loaded assault group rather than simply waiting. Without
				// this the "concentration" the assault bar relies on never happens at sea, and co-located
				// groups each below the bar sit forever.
				//
				// Neither existing grouping call can do it. The one in the assembly block is inside
				// "if (bIsCity)" and these fleets are at sea; the at-sea fall-through only groups a
				// transport that is already FULL, so a part-loaded group goes to AI_pickup and hunts for
				// more cargo instead of joining the fleet beside it. Short path only (co-located or
				// adjacent), cargo-carrying groups only, so this concentrates an invasion already gathering
				// rather than dragging distant transports off their own missions.
				
				if (AI_group(UNITAI_ASSAULT_SEA, -1, -1, -1, /*bIgnoreFaster*/ true, false, false,
					/*iMaxPath*/ 2, false, /*bCargoOnly*/ true, false, MISSIONAI_ASSAULT))
				{
					return;
				}
			}

		}
		// MOD - END - RI - Island Foothold AI
	}

	if ((bFull || bReinforce) && !bAttack)
	{
		// Group with nearby transports with units on board
		/* original code
		if (AI_group(UNITAI_ASSAULT_SEA, -1, -1, -1, true, false, false, 2, false, true, false, MISSIONAI_ASSAULT))
		{
			return;
		} */ // disabled by K-Mod. This is redundant.

		//if (AI_group(UNITAI_ASSAULT_SEA, -1, -1, -1, true, false, false, 10, false, true, false, MISSIONAI_ASSAULT))
		if (AI_omniGroup(UNITAI_ASSAULT_SEA, -1, -1, false, 0, 10, true, true, true, false, false, -1, true, true))
		{
			return;
		}
	}
	else if( !bFull )
	{
		bool bHasOneLoad = (getGroup()->getCargo() >= cargoSpace());
		bool bHasCargo = getGroup()->hasCargo();

		if (AI_pickup(UNITAI_ATTACK_CITY, !bHasCargo, (bHasOneLoad ? 3 : 7)))
		{
			return;
		}

		if (AI_pickup(UNITAI_ATTACK, !bHasCargo, (bHasOneLoad ? 3 : 7)))
		{
			return;
		}
		
		if (AI_pickup(UNITAI_COUNTER, !bHasCargo, (bHasOneLoad ? 3 : 7)))
		{
			return;
		}

		if (AI_pickup(UNITAI_ATTACK_CITY, !bHasCargo))
		{
			return;
		}

		if( !bHasCargo )
		{
			if(AI_pickupStranded(UNITAI_ATTACK_CITY))
			{
				return;
			}

			if(AI_pickupStranded(UNITAI_ATTACK))
			{
				return;
			}

			if(AI_pickupStranded(UNITAI_COUNTER))
			{
				return;
			}

			if( (getGroup()->countNumUnitAIType(AI_getUnitAIType()) == 1) )
			{
				// Try picking up any thing
				if(AI_pickupStranded())
				{
					return;
				}
			}
		}
	}

	//if (bIsCity && bLandWar && getGroup()->hasCargo())
	if (bIsCity)
	{
		FAssert(iCargo == getGroup()->getCargo());
		if (bLandWar && iCargo > 0)
		{
			// Enemy units in this player's territory
			if (kOwner.AI_countNumAreaHostileUnits(area(),true,false,false,false) > iCargo/2)
			{
				getGroup()->unloadAll();
				getGroup()->pushMission(MISSION_SKIP);
				return;
			}
		}
		// K-Mod. (moved from way higher up)
		if (iCargo == 0 && plot()->getTeam() == getTeam() && getGroup()->getNumUnits() > 1)
		{
			getGroup()->AI_separate();
			getGroup()->pushMission(MISSION_SKIP);
			return;
		}
	}
	
	if (AI_retreatToCity(true))
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/


void CvUnitAI::AI_settlerSeaMove()
{
	PROFILE_FUNC();
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE()); // K-Mod
	
	bool bEmpty = !getGroup()->hasCargo();

	// MOD - START - RI - Settler Berth
	// An escort taken along to force a passage (see below) is released once the convoy has delivered: an
	// empty transport goes about its own business again, and so does the escort. Only the others leave -
	// the head stays, as its group is the one being updated.
	if (bEmpty && getGroup()->getNumUnits() > 1)
	{
		std::vector<CvUnit*> apEscorts;
		CLLNode<IDInfo>* pEscortNode = getGroup()->headUnitNode();
		while (pEscortNode != NULL)
		{
			CvUnit* pEscortUnit = ::getUnit(pEscortNode->m_data);
			pEscortNode = getGroup()->nextUnitNode(pEscortNode);
			if (pEscortUnit != this)
			{
				apEscorts.push_back(pEscortUnit);
			}
		}
		for (size_t iI = 0; iI < apEscorts.size(); iI++)
		{
			apEscorts[iI]->joinGroup(NULL);
		}
	}
	// MOD - END - RI - Settler Berth

/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						10/21/08	Solver & jdog5000	*/
/* 																			*/
/* 	Naval AI																*/
/********************************************************************************/
	if (plot()->isCity(true))
	{
		// K-Mod
		int iOurDefense = kOwner.AI_localDefenceStrength(plot(), getTeam(), DOMAIN_LAND, 0);
		int iEnemyOffense = kOwner.AI_localAttackStrength(plot(), NO_TEAM, DOMAIN_LAND, 2);
		// K-Mod end

		if( getDamage() > 0 )	// extra risk to leaving when wounded
		{
			iOurDefense *= 2;
		}

		if (iEnemyOffense > iOurDefense/2) // was 1 vs 1/4
		{
			if( bEmpty )
			{
				if (AI_anyAttack(1, 65))
				{
					return;
				}
			}

			// Retreat to primary area first
			if (AI_retreatToCity(true))
			{
				return;
			}

			if (AI_retreatToCity())
			{
				return;
			}

			if (AI_safety())
			{
				return;
			}
		}
	}
/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						END								*/
/********************************************************************************/

	if (bEmpty)
	{
		if (AI_anyAttack(1, 65))
		{
			return;
		}
		// MOD - START - RI - Settler Berth
		// A long shot is only worth taking with a second ship to finish the job. Alone it just throws the hull
		// away - the Aztecs lost their only galley this way, with a settler waiting on the dock.
		/*
		if (AI_anyAttack(1, 40))
		*/
		if (getGroup()->getNumUnits() > 1 && AI_anyAttack(1, 40))
		// MOD - END - RI - Settler Berth
		{
			return;
		}		
	}
	
	int iSettlerCount = getUnitAICargo(UNITAI_SETTLE);
	int iWorkerCount = getUnitAICargo(UNITAI_WORKER);

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      12/07/08                                jdog5000      */
/*                                                                                              */
/* Naval AI                                                                                     */
/************************************************************************************************/
	if( hasCargo() && (iSettlerCount == 0) && (iWorkerCount == 0))
	{
		// Dump troop load at first oppurtunity after pick up
		if( plot()->isCity() && plot()->getOwnerINLINE() == getOwnerINLINE() )
		{
			getGroup()->unloadAll();
			getGroup()->pushMission(MISSION_SKIP);
			return;
		}
		else
		{
			if( !(isFull()) )
			{
				if(AI_pickupStranded(NO_UNITAI, 1))
				{
					return;
				}
			}

			if (AI_retreatToCity(true))
			{
				return;
			}

			if (AI_retreatToCity())
			{
				return;
			}
		}
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      06/02/09                                jdog5000      */
/*                                                                                              */
/* Settler AI                                                                                   */
/************************************************************************************************/
	// Don't send transport with settler and no defense
	if( (iSettlerCount > 0) && (iSettlerCount + iWorkerCount == cargoSpace()) )
	{
		// No defenders for settler
		if( plot()->isCity() && plot()->getOwnerINLINE() == getOwnerINLINE() )
		{
			getGroup()->unloadAll();
			getGroup()->pushMission(MISSION_SKIP);
			return;
		}
	} 

	// MOD - START - RI - Island Foothold AI
	// A convoy that will never be full and will never get an escort must still sail. The stock condition
	// lets a settler-carrying transport depart only when FULL, or when it already holds a city defender and
	// nobody else is inbound - so a transport with a settler, spare room, NO escort aboard and NOBODY on the
	// way satisfies neither clause and waits forever. 
	
	bool bNoEscortIsComing = (AI_ISLAND_FOOTHOLD_ENABLE > 0
		&& kOwner.AI_isDoStrategy(AI_STRATEGY_COLONIAL)
		&& getUnitAICargo(UNITAI_CITY_DEFENSE) == 0
		&& kOwner.AI_unitTargetMissionAIs(this, MISSIONAI_LOAD_SETTLER) == 0);

	if ((iSettlerCount > 0) && (isFull() || bNoEscortIsComing ||
			((getUnitAICargo(UNITAI_CITY_DEFENSE) > 0) &&
			 (kOwner.AI_unitTargetMissionAIs(this, MISSIONAI_LOAD_SETTLER) == 0))))
	// MOD - END - RI - Island Foothold AI
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
	{
		// MOD - START - RI - Settler Berth
		// Alone, a settler transport keeps clear of danger (pathValid_source), so with a hostile ship off the coast
		// it stays in port. Take along an idle armed hull lying here: two ships can force a passage one cannot,
		// and if it comes to a fight the escort is the one that gets engaged. When there is none, the city is
		// asked for a second hull (CvCityAI::AI_chooseProduction).
		if (getGroup()->getNumUnits() == 1 && kOwner.AI_getWaterDanger(plot(), 4) > 0)
		{
			CLLNode<IDInfo>* pEscortNode = plot()->headUnitNode();
			while (pEscortNode != NULL)
			{
				CvUnit* pEscortUnit = ::getUnit(pEscortNode->m_data);
				pEscortNode = plot()->nextUnitNode(pEscortNode);
				if (pEscortUnit != this && pEscortUnit->getOwnerINLINE() == getOwnerINLINE()
					&& pEscortUnit->getDomainType() == DOMAIN_SEA && pEscortUnit->canFight()
					&& pEscortUnit->getGroup()->getNumUnits() == 1 && !pEscortUnit->hasCargo()
					&& pEscortUnit->getTransportUnit() == NULL)
				{
					pEscortUnit->joinGroup(getGroup());
					break;
				}
			}
		}
		// MOD - END - RI - Settler Berth
		if (AI_settlerSeaTransport())
		{
			return;
		}
	}
	else if ((getTeam() != plot()->getTeam()) && bEmpty)
	{
		if (AI_pillageRange(3))
		{
			return;
		}
	}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      09/18/09                                jdog5000      */
/*                                                                                              */
/* Naval AI                                                                                     */
/************************************************************************************************/
	if (plot()->isCity() && plot()->getOwnerINLINE() == getOwnerINLINE() && !hasCargo())
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
	{
		AreaAITypes eAreaAI = area()->getAreaAIType(getTeam());
		// MOD - START - RI - Island Foothold AI
		// Not while colonial. This stock rule - "area is on an assault footing, so settler transports
		// beyond the first become troop carriers" - is sound for a war of conquest, but the Colonial
		// strategy puts the home area into AREAAI_ASSAULT as a matter of course (that posture is what makes
		// troops board for barbarian landmasses), and colonisation needs its settler fleet. Left unguarded,
		// the two rules mesh into a hull factory: the colonial build paths keep the settler fleet topped up
		// to its cap, this rule converts everything above ONE into an assault hull, the fleet count drops,
		// the build paths refill it, and so on for as long as the strategy holds. A civ was observed with
		// EIGHTY-TWO assault transports built this way, all idle in port, its settlers stranded on the dock
		// because the boats bought for them kept being repurposed the moment they existed.
		
		if (!kOwner.AI_isDoStrategy(AI_STRATEGY_COLONIAL))
		// MOD - END - RI - Island Foothold AI
		if ((eAreaAI == AREAAI_ASSAULT) || (eAreaAI == AREAAI_ASSAULT_MASSING))
		{
			CvArea* pWaterArea = plot()->waterArea();
			FAssert(pWaterArea != NULL);
			if (pWaterArea != NULL)
			{
				if (kOwner.AI_totalWaterAreaUnitAIs(pWaterArea, UNITAI_SETTLER_SEA) > 1)
				{
					if (kOwner.AI_unitValue(getUnitType(), UNITAI_ASSAULT_SEA, pWaterArea) > 0)
					{
						AI_setUnitAIType(UNITAI_ASSAULT_SEA);
						AI_assaultSeaMove();
						return;
					}
				}
			}
		}
	}
	
	if ((iWorkerCount > 0)
		&& kOwner.AI_unitTargetMissionAIs(this, MISSIONAI_LOAD_SETTLER) == 0)
	{
		if (isFull() || (iSettlerCount == 0))
		{
			if (AI_settlerSeaFerry())
			{
				return;
			}
		}
	}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      09/18/09                                jdog5000      */
/*                                                                                              */
/* Settler AI                                                                                   */
/************************************************************************************************/
/* original bts code
	if (AI_pickup(UNITAI_SETTLE))
	{
		return;
	}
*/
	if( !(getGroup()->hasCargo()) )
	{
		if(AI_pickupStranded(UNITAI_SETTLE))
		{
			return;
		}
	}

	if( !(getGroup()->isFull()) )
	{
		if( kOwner.AI_unitTargetMissionAIs(this, MISSIONAI_LOAD_SETTLER) > 0 )
		{
			// Wait for units on the way
			getGroup()->pushMission(MISSION_SKIP);
			return;
		}

		if( iSettlerCount > 0 )
		{
			if (AI_pickup(UNITAI_CITY_DEFENSE))
			{
				return;
			}

			// MOD - START - RI - Island Foothold AI
			// If a site this convoy could actually be sent to needs a bigger escort than we carry,
			// spare city defenders alone rarely suffice - draw on the wider garrison pool.
			//
			// Only sites this settler can really be delivered to count: skip landmasses we mean to enter
			// by capture (no settler is going there), and skip any whose requirement simply will not fit
			// aboard - a convoy bound for a quiet island must not gather escorts forever because some
			// distant barbarian continent demands a garrison it could never carry, since a successful
			// pickup returns and the convoy would then never sail at all.
			//
			// The cut-off is what this convoy can CARRY, not the staging threshold. Using the threshold
			// here was a bad mistake: it skipped exactly the sites that need more escorts than usual, on
			// the theory that their garrison gets ferried ahead instead - but the ferry has never once
			// worked in practice, so those sites got no escorts from either mechanism. A convoy would sit
			// in port carrying two defenders for a site wanting four, for eighty turns, with nothing in
			// the game able to fetch it the other two.
			
			if (AI_ISLAND_FOOTHOLD_ENABLE > 0)
			{
				bool bNeedBiggerEscort = false;
				int iDefenderCargo = AI_cargoDefenderCount();
				int iCarryable = cargoSpace() - 1; // one berth is the settler's
				for (int iI = 0; iI < kOwner.AI_getNumCitySites(); iI++)
				{
					CvPlot* pSite = kOwner.AI_getCitySite(iI);
					if (kOwner.AI_isFootholdConquestOnly(pSite->area()))
					{
						continue;
					}

					// Bring what the site wants, or a full hold, whichever is fewer. Skipping a site that
					// wants more than we can carry was wrong: it meant a small transport gathered NOTHING
					// for it - a site asking three, aboard a hull with one spare berth, produced a settler
					// shipped with no escort at all rather than with the one it could have had. Now that a
					// full boat is allowed to deliver, bringing as many as fit is exactly the right answer.
					
					int iWanted = std::min(kOwner.AI_neededFootholdDefenders(pSite->area()), iCarryable);
					if (iWanted > iDefenderCargo)
					{
						bNeedBiggerEscort = true;
						break;
					}
				}
				if (bNeedBiggerEscort)
				{
					// Reserves, and ONLY reserves. AI_pickup does not load anybody - it parks the boat at a
					// city and waits for the units to board themselves - so a role whose move function
					// never calls AI_load onto a settler transport can never answer, and the boat waits
					// there for the rest of the game. UNITAI_COUNTER and UNITAI_CITY_COUNTER are exactly
					// that: AI_counterMove contains no AI_load(UNITAI_SETTLER_SEA, ...) at all, so asking
					// for them stranded the convoy. Only AI_reserveMove and AI_cityDefenseMove board a
					// settler transport, which is why the chain is city defenders then reserves.
					//
					// Reserves matter especially: AI_pickup refuses to take a city's last city-AI defender,
					// so a small empire whose cities each hold one garrison can otherwise offer a settler
					// no escort at all. Reserves are the floating pool meant to be spent, and the colonial
					// strategy deliberately builds them.
					if (AI_pickup(UNITAI_RESERVE))
					{
						return;
					}
				}
			}
			// MOD - END - RI - Island Foothold AI
		}
		else if( cargoSpace() - 2 >= getCargo() + iWorkerCount )
		{
			if (AI_pickup(UNITAI_SETTLE, true))
			{
				return;
			}
		}
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/	
	
	//if ((GC.getGame().getGameTurn() - getGameTurnCreated()) < 8)
	if (GC.getGame().getGameTurn() - getGameTurnCreated() < 8 && plot()->waterArea() &&
		kOwner.AI_areaMissionAIs(plot()->waterArea(), MISSIONAI_EXPLORE, getGroup()) < kOwner.AI_neededExplorers(plot()->waterArea())) // K-Mod
	{
		if ((plot()->getPlotCity() == NULL) || kOwner.AI_totalAreaUnitAIs(plot()->area(), UNITAI_SETTLE) == 0)
		{
			if (AI_explore())
			{
				return;
			}
		}
	}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      09/18/09                                jdog5000      */
/*                                                                                              */
/* Naval AI                                                                                     */
/************************************************************************************************/
/* original bts code
	if (AI_pickup(UNITAI_WORKER))
	{
		return;
	}
*/
	if( !getGroup()->hasCargo() )
	{
		// Rescue stranded non-settlers
		if(AI_pickupStranded())
		{
			return;
		}
	}
	
	if( cargoSpace() - 2 < getCargo() + iWorkerCount )
	{
		// If full of workers and not going anywhere, dump them if a settler is available
		if( (iSettlerCount == 0) && (plot()->plotCount(PUF_isAvailableUnitAITypeGroupie, UNITAI_SETTLE, -1, getOwnerINLINE(), NO_TEAM, PUF_isFiniteRange) > 0) )
		{
			getGroup()->unloadAll();

			if (AI_pickup(UNITAI_SETTLE, true))
			{
				return;
			}

			return;
		}
	}
	
	if( !(getGroup()->isFull()) )
	{
		if (AI_pickup(UNITAI_WORKER))
		{
			return;
		}
	}

	// Carracks cause problems for transport upgrades, galleys can't upgrade to them and they can't
	// upgrade to galleons.  Scrap galleys, switch unit AI for stuck Carracks.
	if( plot()->isCity() && plot()->getOwnerINLINE() == getOwnerINLINE() )
	{
		//
		{
			UnitTypes eBestSettlerTransport = NO_UNIT;
			kOwner.AI_bestCityUnitAIValue(AI_getUnitAIType(), NULL, &eBestSettlerTransport);
			if( eBestSettlerTransport != NO_UNIT )
			{
				if( eBestSettlerTransport != getUnitType() && kOwner.AI_unitImpassableCount(eBestSettlerTransport) == 0 )
				{
					UnitClassTypes ePotentialUpgradeClass = (UnitClassTypes)GC.getUnitInfo(eBestSettlerTransport).getUnitClassType();
					if( !upgradeAvailable(getUnitType(), ePotentialUpgradeClass) )
					{
						getGroup()->unloadAll();

						if( kOwner.AI_unitImpassableCount(getUnitType()) > 0 )
						{
							scrap();
							return;
						}
						else
						{
							CvArea* pWaterArea = plot()->waterArea();
							FAssert(pWaterArea != NULL);
							if (pWaterArea != NULL)
							{
								if( kOwner.AI_totalUnitAIs(UNITAI_EXPLORE_SEA) == 0 )
								{
									if (kOwner.AI_unitValue(getUnitType(), UNITAI_EXPLORE_SEA, pWaterArea) > 0)
									{
										AI_setUnitAIType(UNITAI_EXPLORE_SEA);
										AI_exploreSeaMove();
										return;
									}
								}

								if( kOwner.AI_totalUnitAIs(UNITAI_SPY_SEA) == 0 )
								{
									if (kOwner.AI_unitValue(getUnitType(), UNITAI_SPY_SEA, area()) > 0)
									{
										AI_setUnitAIType(UNITAI_SPY_SEA);
										AI_spySeaMove();
										return;
									}
								}

								if( kOwner.AI_totalUnitAIs(UNITAI_MISSIONARY_SEA) == 0 )
								{
									if (kOwner.AI_unitValue(getUnitType(), UNITAI_MISSIONARY_SEA, area()) > 0)
									{
										AI_setUnitAIType(UNITAI_MISSIONARY_SEA);
										AI_missionarySeaMove();
										return;
									}
								}

								if (kOwner.AI_unitValue(getUnitType(), UNITAI_ATTACK_SEA, pWaterArea) > 0)
								{
									AI_setUnitAIType(UNITAI_ATTACK_SEA);
									AI_attackSeaMove();
									return;
								}
							}
						}
					}
				}
			}
		}
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

	if (AI_retreatToCity(true))
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_missionarySeaMove()
{
	PROFILE_FUNC();
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE()); // K-Mod

/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						10/21/08	Solver & jdog5000	*/
/* 																			*/
/* 	Naval AI																*/
/********************************************************************************/
	if (plot()->isCity(true))
	{
		// K-Mod
		int iOurDefense = kOwner.AI_localDefenceStrength(plot(), getTeam(), DOMAIN_LAND, 0);
		int iEnemyOffense = kOwner.AI_localAttackStrength(plot(), NO_TEAM, DOMAIN_LAND, 2);
		// K-Mod end

		if( getDamage() > 0 )	// extra risk to leaving when wounded
		{
			iOurDefense *= 2;
		}

		if (iEnemyOffense > iOurDefense/2) // was 1 vs 1/4
		{
			// Retreat to primary area first
			if (AI_retreatToCity(true))
			{
				return;
			}

			if (AI_retreatToCity())
			{
				return;
			}

			if (AI_safety())
			{
				return;
			}
		}
	}
/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						END								*/
/********************************************************************************/

	if (getUnitAICargo(UNITAI_MISSIONARY) > 0)
	{
		if (AI_specialSeaTransportMissionary())
		{
			return;
		}
	}
	else if (!(getGroup()->hasCargo()))
	{
		if (AI_pillageRange(4))
		{
			return;
		}
	}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      01/14/09                                jdog5000      */
/*                                                                                              */
/* Naval AI                                                                                     */
/************************************************************************************************/
	if( !(getGroup()->isFull()) )
	{
		if( kOwner.AI_unitTargetMissionAIs(this, MISSIONAI_LOAD_SPECIAL) > 0 )
		{
			// Wait for units on the way
			getGroup()->pushMission(MISSION_SKIP);
			return;
		}
	}

	if (AI_pickup(UNITAI_MISSIONARY, true))
	{
		return;
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/	
	
	if (plot()->waterArea() && kOwner.AI_areaMissionAIs(plot()->waterArea(), MISSIONAI_EXPLORE, getGroup()) < kOwner.AI_neededExplorers(plot()->waterArea())) // K-Mod
	{
		if (AI_explore())
			return;
	}

	if (AI_retreatToCity(true))
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}

// MOD - START - Inquisition
void CvUnitAI::AI_inquisitorSeaMove()
{
	PROFILE_FUNC();
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE()); // K-Mod

	if (plot()->isCity(true))
	{
		int iOurDefense = kOwner.AI_localDefenceStrength(plot(), getTeam(), DOMAIN_LAND, 0);
		int iEnemyOffense = kOwner.AI_localAttackStrength(plot(), NO_TEAM, DOMAIN_LAND, 2);

		if( getDamage() > 0 )	// extra risk to leaving when wounded
		{
			iOurDefense *= 2;
		}

		if (iEnemyOffense > iOurDefense/2) // was 1 vs 1/4
		{
			// Retreat to primary area first
			if (AI_retreatToCity(true))
			{
				return;
			}

			if (AI_retreatToCity())
			{
				return;
			}

			if (AI_safety())
			{
				return;
			}
		}
	}

	if (getUnitAICargo(UNITAI_INQUISITOR) > 0)
	{
		if (AI_specialSeaTransportInquisitor())
		{
			return;
		}
	}
	else if (!(getGroup()->hasCargo()))
	{
		if (AI_pillageRange(4))
		{
			return;
		}
	}

	if( !(getGroup()->isFull()) )
	{
		if( kOwner.AI_unitTargetMissionAIs(this, MISSIONAI_LOAD_SPECIAL) > 0 )
		{
			// Wait for units on the way
			getGroup()->pushMission(MISSION_SKIP);
			return;
		}
	}

	if (AI_pickup(UNITAI_INQUISITOR, true))
	{
		return;
	}

	if (AI_retreatToCity(true))
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}
// MOD - END - Inquisition


void CvUnitAI::AI_spySeaMove()
{
	PROFILE_FUNC();
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE()); // K-Mod

	CvCity* pCity;

/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						10/21/08	Solver & jdog5000	*/
/* 																			*/
/* 	Naval AI																*/
/********************************************************************************/
	if (plot()->isCity(true))
	{
		// K-Mod
		int iOurDefense = kOwner.AI_localDefenceStrength(plot(), getTeam(), DOMAIN_LAND, 0);
		int iEnemyOffense = kOwner.AI_localAttackStrength(plot(), NO_TEAM, DOMAIN_LAND, 2);
		// K-Mod end

		if( getDamage() > 0 )	// extra risk to leaving when wounded
		{
			iOurDefense *= 2;
		}

		if (iEnemyOffense > iOurDefense/2) // was 1 vs 1/4
		{
			// Retreat to primary area first
			if (AI_retreatToCity(true))
			{
				return;
			}

			if (AI_retreatToCity())
			{
				return;
			}

			if (AI_safety())
			{
				return;
			}
		}
	}
/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						END								*/
/********************************************************************************/

	if (getUnitAICargo(UNITAI_SPY) > 0)
	{
		if (AI_specialSeaTransportSpy())
		{
			return;
		}

		pCity = plot()->getPlotCity();

		if (pCity != NULL)
		{
			if (pCity->getOwnerINLINE() == getOwnerINLINE())
			{
				getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_ATTACK_SPY, pCity->plot());
				return;
			}
		}
	}
	else if (!(getGroup()->hasCargo()))
	{
		if (AI_pillageRange(5))
		{
			return;
		}
	}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      01/14/09                                jdog5000      */
/*                                                                                              */
/* Naval AI                                                                                     */
/************************************************************************************************/
	if( !(getGroup()->isFull()) )
	{
		if( kOwner.AI_unitTargetMissionAIs(this, MISSIONAI_LOAD_SPECIAL) > 0 )
		{
			// Wait for units on the way
			getGroup()->pushMission(MISSION_SKIP);
			return;
		}
	}

	if (AI_pickup(UNITAI_SPY, true))
	{
		return;
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/	

	if (AI_retreatToCity(true))
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_carrierSeaMove()
{
	PROFILE_FUNC();
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE()); // K-Mod

/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						10/21/08	Solver & jdog5000	*/
/* 																			*/
/* 	Naval AI																*/
/********************************************************************************/
	if (plot()->isCity(true))
	{
		// K-Mod
		int iOurDefense = kOwner.AI_localDefenceStrength(plot(), getTeam(), DOMAIN_LAND, 0);
		int iEnemyOffense = kOwner.AI_localAttackStrength(plot(), NO_TEAM, DOMAIN_LAND, 2);
		// K-Mod end

		if( getDamage() > 0 )	// extra risk to leaving when wounded
		{
			iOurDefense *= 2;
		}

		if (iEnemyOffense > iOurDefense/2) // was 1 vs 1/4
		{
			if (AI_retreatToCity(true))
			{
				return;
			}

			if (AI_retreatToCity())
			{
				return;
			}

			if (AI_safety())
			{
				return;
			}
		}
	}
/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						END								*/
/********************************************************************************/
	
	if (AI_heal(50))
	{
		return;
	}

	if (!isEnemy(plot()->getTeam()))
	{
		if (kOwner.AI_unitTargetMissionAIs(this, MISSIONAI_GROUP) > 0)
		{
			getGroup()->pushMission(MISSION_SKIP);
			return;
		}
	}
	else
	{
		if (AI_seaBombardRange(1))
		{
			return;
		}
	}
	
	if (AI_group(UNITAI_CARRIER_SEA, -1, /*iMaxOwnUnitAI*/ 1))
	{
		return;
	}

	if (getGroup()->countNumUnitAIType(UNITAI_ATTACK_SEA) + getGroup()->countNumUnitAIType(UNITAI_ESCORT_SEA) == 0)
	{
		if (plot()->isCity() && plot()->getOwnerINLINE() == getOwnerINLINE())
		{
			getGroup()->pushMission(MISSION_SKIP);
			return;
		}
		if (AI_retreatToCity())
		{
			return;
		}
	}
		
	if (getCargo() > 0)
	{
		if (AI_carrierSeaTransport())
		{
			return;
		}

		if (AI_blockade())
		{
			return;
		}

		if (AI_shadow(UNITAI_ASSAULT_SEA))
		{
			return;
		}
	}
	
	if (AI_travelToUpgradeCity())
	{
		return;
	}

	if (AI_retreatToCity(true))
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_missileCarrierSeaMove()
{
	PROFILE_FUNC();
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE()); // K-Mod

	bool bIsStealth = (getInvisibleType() != NO_INVISIBLE);

/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						06/14/09	Solver & jdog5000	*/
/* 																			*/
/* 	Naval AI																*/
/********************************************************************************/
	if (plot()->isCity(true))
	{
		// K-Mod
		int iOurDefense = kOwner.AI_localDefenceStrength(plot(), getTeam(), DOMAIN_LAND, 0);
		int iEnemyOffense = kOwner.AI_localAttackStrength(plot(), NO_TEAM, DOMAIN_LAND, 2);
		// K-Mod end

		if( getDamage() > 0 )	// extra risk to leaving when wounded
		{
			iOurDefense *= 2;
		}

		if (iEnemyOffense > iOurDefense/2) // was 1 vs 1/4
		{
			if (AI_shadow(UNITAI_ASSAULT_SEA, 1, 50, false, true, baseMoves()))
			{
				return;
			}

			if (AI_retreatToCity())
			{
				return;
			}

			if (AI_safety())
			{
				return;
			}
		}
	}
/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						END								*/
/********************************************************************************/
	
	if (plot()->isCity() && plot()->getTeam() == getTeam())
	{
		if (AI_heal())
		{
			return;
		}
	}
	
	if (((plot()->getTeam() != getTeam()) && getGroup()->hasCargo()) || getGroup()->AI_isFull())
	{
		if (bIsStealth)
		{
			if (AI_carrierSeaTransport())
			{
				return;
			}
		}
		else
		{
/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						06/14/09		jdog5000		*/
/* 																			*/
/* 	Naval AI																*/
/********************************************************************************/
			if (AI_shadow(UNITAI_ASSAULT_SEA, 1, 50, true, false, 12))
			{
				return;
			}
/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						END								*/
/********************************************************************************/
		
			if (AI_carrierSeaTransport())
			{
				return;
			}
		}
	}
//	if (AI_pickup(UNITAI_ICBM))
//	{
//		return;
//	}
//	
//	if (AI_pickup(UNITAI_MISSILE_AIR))
//	{
//		return;
//	}
	if (AI_retreatToCity())
	{
		return;
	}
	
	getGroup()->pushMission(MISSION_SKIP);
}


void CvUnitAI::AI_attackAirMove()
{
	PROFILE_FUNC();
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE()); // K-Mod

/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						10/21/08	Solver & jdog5000	*/
/* 																			*/
/* 	Air AI																	*/
/********************************************************************************/
	CvCity* pCity = plot()->getPlotCity();
	//bool bSkiesClear = true;
	//int iDX, iDY;

	// Check for sufficient defenders to stay
	int iDefenders = plot()->plotCount(PUF_canDefend, -1, -1, plot()->getOwner(), NO_TEAM, PUF_isDomainType, DOMAIN_LAND); // advc.001s

	int iAttackAirCount = plot()->plotCount(PUF_canAirAttack, -1, -1, NO_PLAYER, getTeam());
	iAttackAirCount += 2 * plot()->plotCount(PUF_isUnitAIType, UNITAI_ICBM, -1, NO_PLAYER, getTeam());

	if( plot()->isCoastalLand(GC.getMIN_WATER_SIZE_FOR_OCEAN()) )
	{
		iDefenders -= 1;
	}

	if( pCity != NULL )
	{
		if( pCity->getDefenseModifier(true) < 40 )
		{
			iDefenders -= 1;
		}

		if( pCity->getOccupationTimer() > 1 )
		{
			iDefenders -= 1;
		}
	}

	if( iAttackAirCount > iDefenders )
	{
		if (AI_airOffensiveCity())
		{
			return;
		}
	}

	// Check for direct threat to current base
	if (plot()->isCity(true))
	{
		// K-Mod
		int iOurDefense = kOwner.AI_localDefenceStrength(plot(), getTeam(), DOMAIN_LAND, 0);
		int iEnemyOffense = kOwner.AI_localAttackStrength(plot(), NO_TEAM, DOMAIN_LAND, 2);
		// K-Mod end

		if (iEnemyOffense > iOurDefense || iOurDefense == 0)
		{
			// Too risky, pull back
			if (AI_airOffensiveCity())
			{
				return;
			}

			if( canAirDefend() )
			{
				if (AI_airDefensiveCity())
				{
					return;
				}
			}
		}
		else if( iEnemyOffense > iOurDefense/3 )
		{
			if( getDamage() == 0 )
			{
				if( collateralDamage() == 0 && canAirDefend() )
				{
					if (pCity != NULL)
					{
						// Check for whether city needs this unit to air defend
						if( !(pCity->AI_isAirDefended(true,-1)) )
						{
							getGroup()->pushMission(MISSION_AIRPATROL);
							return;
						}
					}
				}

				// Attack the invaders!
				if (AI_defendBaseAirStrike())
				{
					return;
				}
				
				/*if (AI_defensiveAirStrike())
				{
					return;
				} */

				if (AI_airStrike())
				{
					return;
				}

				// If no targets, no sense staying in risky place
				if (AI_airOffensiveCity())
				{
					return;
				}

				if( canAirDefend() )
				{
					if (AI_airDefensiveCity())
					{
						return;
					}
				}
			}

			if( healTurns(plot()) > 1 )
			{
				// If very damaged, no sense staying in risky place
				if (AI_airOffensiveCity())
				{
					return;
				}

				if( canAirDefend() )
				{
					if (AI_airDefensiveCity())
					{
						return;
					}
				}
			}
			
		}
	}

	if( getDamage() > 0 )
	{
		//if (((100*currHitPoints()) / maxHitPoints()) < 40)
		{
			getGroup()->pushMission(MISSION_SKIP);
			return;
		}
		/* original bts / BBAI code. Disabled by K-Mod because it's time consuming and doesn't help much
		else
		{
			CvPlot *pLoopPlot;
			int iSearchRange = airRange();
			for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
			{
				if (!bSkiesClear) break;
				for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
				{
					pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

					if (pLoopPlot != NULL)
					{
						if (bestInterceptor(pLoopPlot) != NULL)
						{
							bSkiesClear = false;
							break;
						}
					}
				}
			}

			if (!bSkiesClear)
			{
				getGroup()->pushMission(MISSION_SKIP);
				return;
			}
		} */
	}
/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						END								*/
/********************************************************************************/

	CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());
	CvArea* pArea = area();
	int iAttackValue = kPlayer.AI_unitValue(getUnitType(), UNITAI_ATTACK_AIR, pArea);
	int iCarrierValue = kPlayer.AI_unitValue(getUnitType(), UNITAI_CARRIER_AIR, pArea);
	if (iCarrierValue > 0)
	{
		int iCarriers = kPlayer.AI_totalUnitAIs(UNITAI_CARRIER_SEA);
		if (iCarriers > 0)
		{
			UnitTypes eBestCarrierUnit = NO_UNIT;  
			kPlayer.AI_bestAreaUnitAIValue(UNITAI_CARRIER_SEA, NULL, &eBestCarrierUnit);
			if (eBestCarrierUnit != NO_UNIT)
			{
				int iCarrierAirNeeded = iCarriers * GC.getUnitInfo(eBestCarrierUnit).getCargoSpace();
				if (kPlayer.AI_totalUnitAIs(UNITAI_CARRIER_AIR) < iCarrierAirNeeded)
				{
					AI_setUnitAIType(UNITAI_CARRIER_AIR);
					getGroup()->pushMission(MISSION_SKIP);
					return;		
				}
			}
		}
	}
	
	int iDefenseValue = kPlayer.AI_unitValue(getUnitType(), UNITAI_DEFENSE_AIR, pArea);
	if (iDefenseValue > iAttackValue)
	{
		if (kPlayer.AI_bestAreaUnitAIValue(UNITAI_ATTACK_AIR, pArea) > iAttackValue)
		{
			AI_setUnitAIType(UNITAI_DEFENSE_AIR);
			getGroup()->pushMission(MISSION_SKIP);
			return;	
		}
	}

/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						10/6/08			jdog5000		*/
/* 																			*/
/* 	Air AI																	*/
/********************************************************************************/
	/* original BTS code
	if (AI_airBombDefenses())
	{
		return;
	}

	if (GC.getGameINLINE().getSorenRandNum(4, "AI Air Attack Move") == 0)
	{
		if (AI_airBombPlots())
		{
			return;
		}
	}

	if (AI_airStrike())
	{
		return;
	}
	
	if (canAirAttack())
	{
		if (AI_airOffensiveCity())
		{
			return;
		}
	}
	
	if (canRecon(plot()))
	{
		if (AI_exploreAir())
		{
			return;
		}
	}

	if (canAirDefend())
	{
		getGroup()->pushMission(MISSION_AIRPATROL);
		return;
	}
	*/
	bool bDefensive = false;
	if( pArea != NULL )
	{
		bDefensive = pArea->getAreaAIType(getTeam()) == AREAAI_DEFENSIVE;
	}

	/* if (GC.getGameINLINE().getSorenRandNum(bDefensive ? 3 : 6, "AI Air Attack Move") == 0)
	{
		if( AI_defensiveAirStrike() )
		{
			return;
		}
	} */ // disabled by K-Mod

	if (GC.getGameINLINE().getSorenRandNum(4, "AI Air Attack Move") == 0)
	{
		// only moves unit in a fort
		if (AI_travelToUpgradeCity())
		{
			return;
		}
	}

	// Support ground attacks
	/* original bts code
	if (AI_airBombDefenses())
	{
		return;
	}

	if (GC.getGameINLINE().getSorenRandNum(bDefensive ? 6 : 4, "AI Air Attack Move") == 0)
	{
		if (AI_airBombPlots())
		{
			return;
		}
	}

	if (AI_airStrike())
	{
		return;
	} */
	// K-Mod
	// Dale - FE: Fighters START
	if (AI_fighterEngage())
	{
		return;
	}
	// Dale - FE: Fighters END	
	
	if (AI_airStrike())
	{
		return;
	}
	// switched probabilities from original bts. If we're on the offense, we don't want to smash up too many improvements...
	// soon they will be _our_ improvements.
	if (GC.getGameINLINE().getSorenRandNum(bDefensive ? 4 : 6, "AI Air Attack Move") == 0)
	{
		if (AI_airBombPlots())
		{
			return;
		}
	}

	if (canAirAttack())
	{
		if (AI_airOffensiveCity())
		{
			return;
		}
	}
	else
	{
		if( canAirDefend() )
		{
			if (AI_airDefensiveCity())
			{
				return;
			}
		}
	}

	// BBAI TODO: Support friendly attacks on common enemies, if low risk?

	if (canAirDefend())
	{
		if( bDefensive || GC.getGameINLINE().getSorenRandNum(2, "AI Air Attack Move") == 0 )
		{
			getGroup()->pushMission(MISSION_AIRPATROL);
			return;
		}
	}
	
	if (canRecon(plot()))
	{
		if (AI_exploreAir())
		{
			return;
		}
	}
/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						END								*/
/********************************************************************************/

	getGroup()->pushMission(MISSION_SKIP);
	return;
}

// This function has been rewritten for K-Mod. (The new version is much simplier.)
void CvUnitAI::AI_defenseAirMove()
{
	PROFILE_FUNC();

	if (!plot()->isCity(true))
	{
		//FAssertMsg(GC.getGame().getGameTurn() - getGameTurnCreated() > 1, "defenseAir units are expected to stay in cities/forts");
		if (AI_airDefensiveCity())
			return;
	}

	CvCity* pCity = plot()->getPlotCity();

	int iEnemyOffense = GET_PLAYER(getOwnerINLINE()).AI_localAttackStrength(plot(), NO_TEAM);
	int iOurDefense = GET_PLAYER(getOwnerINLINE()).AI_localDefenceStrength(plot(), getTeam());

	if (iEnemyOffense > 2*iOurDefense || iOurDefense == 0)
	{
		// Too risky, pull out
		if (AI_airDefensiveCity())
		{
			return;
		}
	}

	int iDefNeeded = pCity ? pCity->AI_neededAirDefenders() : 0;
	int iDefHere = plot()->plotCount(PUF_isAirIntercept, -1, -1, NO_PLAYER, getTeam()) - (PUF_isAirIntercept(this, -1, -1) ? 1 : 0);
	FAssert(iDefHere >= 0);

	if (canAirDefend() && iEnemyOffense < iOurDefense && iDefHere < iDefNeeded/2)
	{
		getGroup()->pushMission(MISSION_AIRPATROL);
		return;
	}

	if (iEnemyOffense > (getDamage() == 0 ? iOurDefense/3 : iOurDefense))
	{
		if (AI_fighterEngage())
		{
			return;
		}
		// Attack the invaders!
		if (AI_defendBaseAirStrike())
		{
			return;
		}
	}

	if (getDamage() > maxHitPoints()/3)
	{
		getGroup()->pushMission(MISSION_SKIP);
		return;
	}

	if (iEnemyOffense == 0 && GC.getGameINLINE().getSorenRandNum(4, "AI Air Defense Move") == 0)
	{
		if (AI_travelToUpgradeCity())
		{
			return;
		}
	}

	bool bDefensive = area()->getAreaAIType(getTeam()) == AREAAI_DEFENSIVE;
	bool bOffensive = area()->getAreaAIType(getTeam()) == AREAAI_OFFENSIVE;
	bool bTriedAirStrike = false;
	
	// Dale - FE: Fighters START
	if (AI_fighterEngage())
	{
		return;
	}
	// Dale - FE: Fighters END

	if (!bTriedAirStrike && GC.getGameINLINE().getSorenRandNum(3, "AI_defenseAirMove airstrike") <= (bOffensive ? 1 : 0) - (bDefensive ? 1 : 0))
	{
		if (AI_airStrike())
			return;
		bTriedAirStrike = true;
	}

	if (canAirDefend() && iDefHere < iDefNeeded*2/3)
	{
		getGroup()->pushMission(MISSION_AIRPATROL);
		return;
	}

	if (!bTriedAirStrike && GC.getGameINLINE().getSorenRandNum(3, "AI_defenseAirMove airstrike2") <= (bOffensive ? 1 : 0) - (bDefensive ? 1 : 0))
	{
		if (AI_airStrike())
			return;
		bTriedAirStrike = true;
	}

	if (AI_airDefensiveCity()) // check if there's a better city to be in
	{
		return;
	}

	if (canAirDefend() && iDefHere < iDefNeeded)
	{
		getGroup()->pushMission(MISSION_AIRPATROL);
		return;
	}

	if (canRecon(plot()))
	{
		if (GC.getGame().getSorenRandNum(bDefensive ? 6 : 3, "AI defensive air recon") == 0)
		{
			if (AI_exploreAir())
			{
				return;
			}
		}
	}

	if (canAirDefend())
	{
		getGroup()->pushMission(MISSION_AIRPATROL);
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_carrierAirMove()
{
	PROFILE_FUNC();

	// XXX maybe protect land troops?

	if (getDamage() > 0)
	{
		getGroup()->pushMission(MISSION_SKIP);
		return;
	}

	if (isCargo())
	{
		/* original bts code
		int iRand = GC.getGameINLINE().getSorenRandNum(3, "AI Air Carrier Move");

		if (iRand == 2 && canAirDefend())
		{
			getGroup()->pushMission(MISSION_AIRPATROL);
			return;
		}
		else if (AI_airBombDefenses())
		{
			return;
		}
		else if (iRand == 1)
		{
			if (AI_airBombPlots())
			{
				return;
			}
			
			if (AI_airStrike())
			{
				return;
			}
		}
		else
		{
			if (AI_airStrike())
			{
				return;
			}
			
			if (AI_airBombPlots())
			{
				return;
			}
		} */
		// K-Mod
		if (canAirDefend())
		{
			int iActiveInterceptors = plot()->plotCount(PUF_isAirIntercept, -1, -1, getOwnerINLINE());
			if (GC.getGameINLINE().getSorenRandNum(16, "AI Air Carrier Move") < 4 - std::min(3, iActiveInterceptors))
			{
				getGroup()->pushMission(MISSION_AIRPATROL);
				return;
			}
		}
		// Dale - FE: Fighters START
		if (AI_fighterEngage())
		{
			return;
		}
		// Dale - FE: Fighters END		
		if (AI_airStrike())
		{
			return;
		}
		if (AI_airBombPlots())
		{
			return;
		}
		// K-Mod end

		if (AI_travelToUpgradeCity())
		{
			return;
		}

		if (canAirDefend())
		{
			getGroup()->pushMission(MISSION_AIRPATROL);
			return;
		}
		getGroup()->pushMission(MISSION_SKIP);
		return;
	}

	if (AI_airCarrier())
	{
		return;
	}

	if (AI_airDefensiveCity())
	{
		return;
	}

	if (canAirDefend())
	{
		getGroup()->pushMission(MISSION_AIRPATROL);
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_missileAirMove()
{
	PROFILE_FUNC();

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());

	CvCity* pCity = plot()->getPlotCity();

/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						10/21/08	Solver & jdog5000	*/
/* 																			*/
/* 	Air AI																	*/
/********************************************************************************/
	// includes forts
	if (!isCargo() && plot()->isCity(true))
	{
		// K-Mod
		int iOurDefense = kOwner.AI_localDefenceStrength(plot(), getTeam(), DOMAIN_LAND, 0);
		int iEnemyOffense = kOwner.AI_localAttackStrength(plot(), NO_TEAM, DOMAIN_LAND, 2);
		// K-Mod end
		
		if (iEnemyOffense > (iOurDefense/2) || iOurDefense == 0)
		{
			if (AI_airOffensiveCity())
			{
				return;
			}
		}
	}
/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						END								*/
/********************************************************************************/
	
	if (isCargo())
	{
		int iRand = GC.getGameINLINE().getSorenRandNum(3, "AI Air Missile plot bombing");
		if (iRand != 0)
		{
			if (AI_airBombPlots())
			{
				return;
			}
		}

		/* original bts code
		iRand = GC.getGameINLINE().getSorenRandNum(3, "AI Air Missile Carrier Move");
		if (iRand == 0)
		{
			if (AI_airBombDefenses())
			{
				return;
			}
			
			if (AI_airStrike())
			{
				return;
			}
		}
		else
		{	
			if (AI_airStrike())
			{
				return;
			}
			
			if (AI_airBombDefenses())
			{
				return;
			}
		} */
		// K-Mod
		// Dale - FE: Fighters START
		if (AI_fighterEngage())
		{
			return;
		}
		// Dale - FE: Fighters END		
		if (AI_airStrike())
		{
			return;
		}
		// K-Mod end
		
		if (AI_airBombPlots())
		{
			return;
		}
		
		getGroup()->pushMission(MISSION_SKIP);
		return;
	}
	
	// Dale - FE: Fighters START
	if (AI_fighterEngage())
	{
		return;
	}
	// Dale - FE: Fighters END	
	
	if (AI_airStrike())
	{
		return;
	}
	
	if (AI_missileLoad(UNITAI_MISSILE_CARRIER_SEA))
	{
		return;
	}
	
	if (AI_missileLoad(UNITAI_RESERVE_SEA, 1))
	{
		return;
	}
	
	if (AI_missileLoad(UNITAI_ATTACK_SEA, 1))
	{
		return;
	}

	/* if (AI_airBombDefenses())
	{
		return;
	} */ // disabled by K-Mod

	if (!isCargo())
	{
		if (AI_airOffensiveCity())
		{
			return;
		}
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_networkAutomated()
{
	FAssertMsg(canBuildRoute(), "canBuildRoute is expected to be true");

	if (!(getGroup()->canDefend()))
	{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      08/20/09                                jdog5000      */
/*                                                                                              */
/* Unit AI, Efficiency                                                                          */
/************************************************************************************************/
		//if (GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot()) > 0)
		if (GET_PLAYER(getOwnerINLINE()).AI_getAnyPlotDanger(plot()))
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
		{
			if (AI_retreatToCity()) // XXX maybe not do this??? could be working productively somewhere else...
			{
				return;
			}
		}
	}

	/* if (AI_improveBonus(20))
	{
		return;
	}

	if (AI_improveBonus(10))
	{
		return;
	} */
	// K-Mod
	if (AI_improveBonus())
		return;
	// K-Mod end. (I don't think AI_connectBonus() is useful either, but I haven't looked closely enough to remove it.)

	if (AI_connectBonus())
	{
		return;
	}

	if (AI_connectCity())
	{
		return;
	}

	/* if (AI_improveBonus())
	{
		return;
	} */ // disabled by K-Mod

	if (AI_routeTerritory(true))
	{
		return;
	}

	if (AI_connectBonus(false))
	{
		return;
	}

	if (AI_routeCity())
	{
		return;
	}

	if (AI_routeTerritory())
	{
		return;
	}
	
	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_cityAutomated()
{
	CvCity* pCity;

	if (!(getGroup()->canDefend()))
	{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      08/20/09                                jdog5000      */
/*                                                                                              */
/* Unit AI, Efficiency                                                                          */
/************************************************************************************************/
		//if (GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot()) > 0)
		if (GET_PLAYER(getOwnerINLINE()).AI_getAnyPlotDanger(plot()))
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
		{
			if (AI_retreatToCity()) // XXX maybe not do this??? could be working productively somewhere else...
			{
				return;
			}
		}
	}

	pCity = NULL;

	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		pCity = plot()->getWorkingCity();
	}

	if (pCity == NULL)
	{
		pCity = GC.getMapINLINE().findCity(getX_INLINE(), getY_INLINE(), getOwnerINLINE()); // XXX do team???
	}

	if (pCity != NULL)
	{
		if (AI_improveCity(pCity))
		{
			return;
		}
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


// XXX make sure we include any new UnitAITypes...
int CvUnitAI::AI_promotionValue(PromotionTypes ePromotion)
{
	// MOD - START - Temporary Promotions
	// TODO: Exclude a unit's current temporary benefits from these calculations
	// MOD - END - Temporary Promotions

	int iValue;
	int iTemp;
	int iExtra;
	//int iI;

	iValue = 0;

	const CvPromotionInfo& kPromotion = GC.getPromotionInfo(ePromotion);

	if (kPromotion.isLeader())
	{
		// Don't consume the leader as a regular promotion
		return 0;
	}

	if (kPromotion.isBlitz())
	{
		if ((AI_getUnitAIType() == UNITAI_RESERVE  && baseMoves() > 1) || 
			AI_getUnitAIType() == UNITAI_PARADROP)
		{
			iValue += 10;
		}
		else
		{
			iValue += 2;
		}
	}

	if (kPromotion.isAmphib())
	{
		if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
			  (AI_getUnitAIType() == UNITAI_ATTACK_CITY))
		{
			iValue += 5;
		}
		else
		{
			iValue++;
		}
	}

	if (kPromotion.isRiver())
	{
		if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
			  (AI_getUnitAIType() == UNITAI_ATTACK_CITY))
		{
			iValue += 5;
		}
		else
		{
			iValue++;
		}
	}

	if (kPromotion.isEnemyRoute())
	{
		if (AI_getUnitAIType() == UNITAI_PILLAGE)
		{
			iValue += 40;
		}
		else if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
			       (AI_getUnitAIType() == UNITAI_ATTACK_CITY))
		{
			iValue += 20;
		}
		else if (AI_getUnitAIType() == UNITAI_PARADROP)
		{
			iValue += 10;
		}
		else
		{
			iValue += 4;
		}
	}

	if (kPromotion.isAlwaysHeal())
	{
		if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
			  (AI_getUnitAIType() == UNITAI_ATTACK_CITY) ||
				(AI_getUnitAIType() == UNITAI_PILLAGE) ||
				(AI_getUnitAIType() == UNITAI_COUNTER) ||
				(AI_getUnitAIType() == UNITAI_ATTACK_SEA) ||
				(AI_getUnitAIType() == UNITAI_PIRATE_SEA) ||
				(AI_getUnitAIType() == UNITAI_ESCORT_SEA) ||
				(AI_getUnitAIType() == UNITAI_PARADROP))
		{
			iValue += 10;
		}
		else
		{
			iValue += 8;
		}
	}

	if (kPromotion.isHillsDoubleMove())
	{
		if (AI_getUnitAIType() == UNITAI_EXPLORE)
		{
			iValue += 20;
		}
		else
		{
			iValue += 10;
		}
	}

	if (kPromotion.isImmuneToFirstStrikes() 
		&& !immuneToFirstStrikes())
	{
		if ((AI_getUnitAIType() == UNITAI_ATTACK_CITY))
		{
			iValue += 12;			
		}
		else if ((AI_getUnitAIType() == UNITAI_ATTACK))
		{
			iValue += 8;
		}
		else
		{
			iValue += 4;
		}
	}

	iTemp = kPromotion.getVisibilityChange();
	if ((AI_getUnitAIType() == UNITAI_EXPLORE_SEA) || 
		(AI_getUnitAIType() == UNITAI_EXPLORE))
	{
		iValue += (iTemp * 40);
	}
	else if (AI_getUnitAIType() == UNITAI_PIRATE_SEA) 
	{
		iValue += (iTemp * 20);
	}

	iTemp = kPromotion.getMovesChange();
	if ((AI_getUnitAIType() == UNITAI_ATTACK_SEA) ||
		(AI_getUnitAIType() == UNITAI_PIRATE_SEA) ||
		  (AI_getUnitAIType() == UNITAI_RESERVE_SEA) ||
		  (AI_getUnitAIType() == UNITAI_ESCORT_SEA) ||
			(AI_getUnitAIType() == UNITAI_EXPLORE_SEA) ||
			(AI_getUnitAIType() == UNITAI_ASSAULT_SEA) ||
			(AI_getUnitAIType() == UNITAI_SETTLER_SEA) ||
			(AI_getUnitAIType() == UNITAI_PILLAGE) ||
			(AI_getUnitAIType() == UNITAI_ATTACK) ||
			(AI_getUnitAIType() == UNITAI_PARADROP))
	{
		iValue += (iTemp * 20);
	}
	else
	{
		iValue += (iTemp * 4);
	}

	iTemp = kPromotion.getMoveDiscountChange();
	if (AI_getUnitAIType() == UNITAI_PILLAGE)
	{
		iValue += (iTemp * 10);
	}
	else
	{
		iValue += (iTemp * 2);
	}

	iTemp = kPromotion.getAirRangeChange();
	if (AI_getUnitAIType() == UNITAI_ATTACK_AIR ||
		AI_getUnitAIType() == UNITAI_CARRIER_AIR)
	{
		iValue += (iTemp * 20);
	}
	else if (AI_getUnitAIType() == UNITAI_DEFENSE_AIR)
	{
		iValue += (iTemp * 10);
	}

	iTemp = kPromotion.getInterceptChange();
	if (AI_getUnitAIType() == UNITAI_DEFENSE_AIR)
	{
		iValue += (iTemp * 3);
	}
	// MOD - START - Fortification Units
	//else if (AI_getUnitAIType() == UNITAI_CITY_SPECIAL || AI_getUnitAIType() == UNITAI_CARRIER_AIR)
	else if (AI_getUnitAIType() == UNITAI_CITY_SPECIAL || AI_getUnitAIType() == UNITAI_FORTIFICATION || AI_getUnitAIType() == UNITAI_CARRIER_AIR)
	// MOD - END - Fortification Units
	{
		iValue += (iTemp * 2);
	}
	else
	{
		iValue += (iTemp / 10);
	}

	iTemp = kPromotion.getEvasionChange();
	if (AI_getUnitAIType() == UNITAI_ATTACK_AIR || AI_getUnitAIType() == UNITAI_CARRIER_AIR)
	{
		iValue += (iTemp * 3);
	}
	else
	{
		iValue += (iTemp / 10);
	}

	iTemp = kPromotion.getFirstStrikesChange() * 2;
	iTemp += kPromotion.getChanceFirstStrikesChange();
	if ((AI_getUnitAIType() == UNITAI_RESERVE) ||
		  (AI_getUnitAIType() == UNITAI_COUNTER) ||
			(AI_getUnitAIType() == UNITAI_CITY_DEFENSE) ||
			(AI_getUnitAIType() == UNITAI_CITY_COUNTER) ||
			(AI_getUnitAIType() == UNITAI_CITY_SPECIAL) ||
			// MOD - START - Fortification Units
			(AI_getUnitAIType() == UNITAI_FORTIFICATION) ||
			// MOD - END - Fortification Units
			(AI_getUnitAIType() == UNITAI_ATTACK))
	{
		iTemp *= 8;
		iExtra = getExtraChanceFirstStrikes() + getExtraFirstStrikes() * 2;
		iTemp *= 100 + iExtra * 15;
		iTemp /= 100;
		iValue += iTemp;
	}
	else
	{
		iValue += (iTemp * 5);
	}


	iTemp = kPromotion.getWithdrawalChange();
	// MOD - START - Capped Withdrawal Probability
	// TODO: Consider only the available increase of withdrawal, but
	// exclude the benefits of Temporary Promotions from this calculation.
	// MOD - END - Capped Withdrawal Probability
	if (iTemp != 0)
	{
		// MOD - START - Negative Withdrawal Acceptance
		//iExtra = (m_pUnitInfo->getWithdrawalProbability() + (getExtraWithdrawal() * 4));
		iExtra = std::max(0, (m_pUnitInfo->getWithdrawalProbability() + (getExtraWithdrawal() * 4)));
		// MOD - END - Negative Withdrawal Acceptance
		iTemp *= (100 + iExtra);
		iTemp /= 100;
		if ((AI_getUnitAIType() == UNITAI_ATTACK_CITY))
		{
			iValue += (iTemp * 4) / 3;
		}
		else if ((AI_getUnitAIType() == UNITAI_COLLATERAL) ||
			  (AI_getUnitAIType() == UNITAI_RESERVE) ||
			  (AI_getUnitAIType() == UNITAI_RESERVE_SEA) ||
			  getLeaderUnitType() != NO_UNIT)
		{
			iValue += iTemp * 1;
		}
		else
		{
			iValue += (iTemp / 4);
		}
	}

	iTemp = kPromotion.getCollateralDamageChange();
	if (iTemp != 0)
	{
		iExtra = (getExtraCollateralDamage());//collateral has no strong synergy (not like retreat)
		iTemp *= (100 + iExtra);
		iTemp /= 100;
		
		if (AI_getUnitAIType() == UNITAI_COLLATERAL)
		{
			iValue += (iTemp * 1);
		}
		else if (AI_getUnitAIType() == UNITAI_ATTACK_CITY)
		{
			iValue += ((iTemp * 2) / 3);
		}
		else
		{
			iValue += (iTemp / 8);
		}
	}
	
	iTemp = kPromotion.getCollateralTargetsChange();
	if (iTemp != 0)
	{
		iTemp *= collateralDamage();
		
		if (AI_getUnitAIType() == UNITAI_COLLATERAL)
		{
			iValue += (iTemp * 1);
		}
		else if (AI_getUnitAIType() == UNITAI_ATTACK_CITY)
		{
			iValue += ((iTemp * 2) / 3);
		}
		else
		{
			iValue += (iTemp / 8);
		}
	}	

	iTemp = kPromotion.getBombardRateChange();
	if (AI_getUnitAIType() == UNITAI_ATTACK_CITY)
	{
		iValue += (iTemp * 2);
	}
	else
	{
		iValue += (iTemp / 8);
	}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      04/26/10                                jdog5000      */
/*                                                                                              */
/* Unit AI                                                                                      */
/************************************************************************************************/
	iTemp = kPromotion.getEnemyHealChange();	
	if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
		(AI_getUnitAIType() == UNITAI_PILLAGE) ||
		(AI_getUnitAIType() == UNITAI_ATTACK_SEA) ||
		(AI_getUnitAIType() == UNITAI_PARADROP) ||
		(AI_getUnitAIType() == UNITAI_PIRATE_SEA))
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
	{
		iValue += (iTemp / 4);
	}
	else
	{
		iValue += (iTemp / 8);
	}

	iTemp = kPromotion.getNeutralHealChange();
	iValue += (iTemp / 8);

	iTemp = kPromotion.getFriendlyHealChange();
	if ((AI_getUnitAIType() == UNITAI_CITY_DEFENSE) ||
		  (AI_getUnitAIType() == UNITAI_CITY_COUNTER) ||
		  // MOD - START - Fortification Units
		  (AI_getUnitAIType() == UNITAI_FORTIFICATION) ||
		  // MOD - END - Fortification Units
		  (AI_getUnitAIType() == UNITAI_CITY_SPECIAL))
	{
		iValue += (iTemp / 4);
	}
	else
	{
		iValue += (iTemp / 8);
	}

	// BBAI / K-Mod
    if (getDamage() > 0 || ((AI_getBirthmark() % 8 == 0) && (AI_getUnitAIType() == UNITAI_COUNTER || 
															AI_getUnitAIType() == UNITAI_PILLAGE ||
															AI_getUnitAIType() == UNITAI_ATTACK_CITY ||
															AI_getUnitAIType() == UNITAI_RESERVE ||
															AI_getUnitAIType() == UNITAI_PIRATE_SEA ||
															AI_getUnitAIType() == UNITAI_RESERVE_SEA ||
															AI_getUnitAIType() == UNITAI_ASSAULT_SEA)) )
    {
	// BBAI / K-Mod
        iTemp = kPromotion.getSameTileHealChange() + getSameTileHeal();
        iExtra = getSameTileHeal();
        
        iTemp *= (100 + iExtra * 5);
        iTemp /= 100;
        
        if (iTemp > 0)
        {
            if (healRate(plot(), false, true) < iTemp)
            {
                iValue += iTemp * ((getGroup()->getNumUnits() > 4) ? 4 : 2);
            }
            else
            {
                iValue += (iTemp / 8);
            }
        }

        iTemp = kPromotion.getAdjacentTileHealChange();
        iExtra = getAdjacentTileHeal();
        iTemp *= (100 + iExtra * 5);
        iTemp /= 100;
        if (getSameTileHeal() >= iTemp)
        {
            iValue += (iTemp * ((getGroup()->getNumUnits() > 9) ? 4 : 2));
        }
        else
        {
            iValue += (iTemp / 4);
        }
    }

	// try to use Warlords to create super-medic units
	if (kPromotion.getAdjacentTileHealChange() > 0 || kPromotion.getSameTileHealChange() > 0)
	{
		/* original bts code PromotionTypes eLeader = NO_PROMOTION;
		for (iI = 0; iI < GC.getNumPromotionInfos(); iI++)
		{
			if (GC.getPromotionInfo((PromotionTypes)iI).isLeader())
			{
				eLeader = (PromotionTypes)iI;
			}
		}
		
		if (isHasPromotion(eLeader) && eLeader != NO_PROMOTION)
		{
			iValue += kPromotion.getAdjacentTileHealChange() + kPromotion.getSameTileHealChange();
		} */
		// K-Mod, I've changed the way we work out if we are a leader or not.
		// The original method would break if there was more than one "leader" promotion)
		for (int iI = 0; iI < GC.getNumPromotionInfos(); iI++)
		{
			if (GC.getPromotionInfo((PromotionTypes)iI).isLeader() && isHasPromotion((PromotionTypes)iI))
			{
				iValue += kPromotion.getAdjacentTileHealChange() + kPromotion.getSameTileHealChange();
				break;
			}
		}
		// K-Mod end
	}

	iTemp = kPromotion.getCombatPercent();
	if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
		(AI_getUnitAIType() == UNITAI_COUNTER) ||
		(AI_getUnitAIType() == UNITAI_CITY_COUNTER) ||
		  (AI_getUnitAIType() == UNITAI_ATTACK_SEA) ||
			(AI_getUnitAIType() == UNITAI_PARADROP) ||
			(AI_getUnitAIType() == UNITAI_PIRATE_SEA) ||
			(AI_getUnitAIType() == UNITAI_RESERVE_SEA) ||
			(AI_getUnitAIType() == UNITAI_ESCORT_SEA) ||
			(AI_getUnitAIType() == UNITAI_CARRIER_SEA) ||
			(AI_getUnitAIType() == UNITAI_ATTACK_AIR) ||
			(AI_getUnitAIType() == UNITAI_CARRIER_AIR))
	{
		iValue += (iTemp * 2);
	}
	else
	{
		iValue += (iTemp * 1);
	}

	iTemp = kPromotion.getCityAttackPercent();
	if (iTemp != 0)
	{
		if (m_pUnitInfo->getUnitAIType(UNITAI_ATTACK) || m_pUnitInfo->getUnitAIType(UNITAI_ATTACK_CITY) || m_pUnitInfo->getUnitAIType(UNITAI_ATTACK_CITY_LEMMING))
		{
			iExtra = (m_pUnitInfo->getCityAttackModifier() + (getExtraCityAttackPercent() * 2));
			iTemp *= (100 + iExtra);
			iTemp /= 100;
			if (AI_getUnitAIType() == UNITAI_ATTACK_CITY)
			{
				iValue += (iTemp * 1);
			}
			else 
			{
				iValue -= iTemp / 4;
			}
		}
	}

	iTemp = kPromotion.getCityDefensePercent();
	if (iTemp != 0)
	{
		if ((AI_getUnitAIType() == UNITAI_CITY_DEFENSE) ||
			  // MOD - START - Fortification Units
			  (AI_getUnitAIType() == UNITAI_FORTIFICATION) ||
			  // MOD - END - Fortification Units
			  (AI_getUnitAIType() == UNITAI_CITY_SPECIAL))
		{
			iExtra = m_pUnitInfo->getCityDefenseModifier() + (getExtraCityDefensePercent() * 2);
			iValue += ((iTemp * (100 + iExtra)) / 100);
		}
		else
		{
			iValue += (iTemp / 4);
		}
	}

	iTemp = kPromotion.getHillsAttackPercent();
	if (iTemp != 0)
	{
		iExtra = getExtraHillsAttackPercent();
		iTemp *= (100 + iExtra * 2);
		iTemp /= 100;
		if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
			(AI_getUnitAIType() == UNITAI_COUNTER))
		{
			iValue += (iTemp / 4);
		}
		else
		{
			iValue += (iTemp / 16);
		}
	}

	iTemp = kPromotion.getHillsDefensePercent();
	if (iTemp != 0)
	{
		iExtra = (m_pUnitInfo->getHillsDefenseModifier() + (getExtraHillsDefensePercent() * 2)); 
		iTemp *= (100 + iExtra);
		iTemp /= 100;
		if (AI_getUnitAIType() == UNITAI_CITY_DEFENSE)
		{
			if (plot()->isCity() && plot()->isHills())
			{
				iValue += (iTemp * 4) / 3;
			}
		}
		else if (AI_getUnitAIType() == UNITAI_COUNTER)
		{
			if (plot()->isHills())
			{
				iValue += (iTemp / 4);
			}
			else
			{
				iValue++;
			}
		}
		else
		{
			iValue += (iTemp / 16);
		}
	}

	iTemp = kPromotion.getRevoltProtection();
	if ((AI_getUnitAIType() == UNITAI_CITY_DEFENSE) ||
		(AI_getUnitAIType() == UNITAI_CITY_COUNTER) ||
		// MOD - START - Fortification Units
		(AI_getUnitAIType() == UNITAI_FORTIFICATION && plot()->isCity()) ||
		// MOD - END - Fortification Units
		(AI_getUnitAIType() == UNITAI_CITY_SPECIAL))
	{
		if (iTemp > 0)
		{
			PlayerTypes eOwner = plot()->calculateCulturalOwner();
			if (eOwner != NO_PLAYER && GET_PLAYER(eOwner).getTeam() != GET_PLAYER(getOwnerINLINE()).getTeam())
			{
				iValue += (iTemp / 2);
			}
		}
	}

	iTemp = kPromotion.getCollateralDamageProtection();
	if ((AI_getUnitAIType() == UNITAI_CITY_DEFENSE) ||
		(AI_getUnitAIType() == UNITAI_CITY_COUNTER) ||
		// MOD - START - Fortification Units
		(AI_getUnitAIType() == UNITAI_FORTIFICATION) ||
		// MOD - END - Fortification Units
		(AI_getUnitAIType() == UNITAI_CITY_SPECIAL))
	{
		iValue += (iTemp / 3);
	}
	else if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
		(AI_getUnitAIType() == UNITAI_COUNTER))
	{
		iValue += (iTemp / 4);
	}
	else
	{
		iValue += (iTemp / 8);
	}

	iTemp = kPromotion.getPillageChange();
	if (AI_getUnitAIType() == UNITAI_PILLAGE ||
		AI_getUnitAIType() == UNITAI_ATTACK_SEA ||
		AI_getUnitAIType() == UNITAI_PIRATE_SEA)
	{
		iValue += (iTemp / 4);
	}
	else
	{
		iValue += (iTemp / 16);
	}

	iTemp = kPromotion.getUpgradeDiscount();
	iValue += (iTemp / 16);

	iTemp = kPromotion.getExperiencePercent();
	if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
		(AI_getUnitAIType() == UNITAI_ATTACK_SEA) ||
		(AI_getUnitAIType() == UNITAI_PIRATE_SEA) ||
		(AI_getUnitAIType() == UNITAI_RESERVE_SEA) ||
		(AI_getUnitAIType() == UNITAI_ESCORT_SEA) ||
		(AI_getUnitAIType() == UNITAI_CARRIER_SEA) ||
		(AI_getUnitAIType() == UNITAI_MISSILE_CARRIER_SEA))
	{
		iValue += (iTemp * 1);
	}
	else
	{
		iValue += (iTemp / 2);
	}

	// MOD - START - Barbarian Threat Modifier
	// TODO: Move to centralized unit function?
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	const bool bRebels = false; // TODO: Consider slavery and serfdom after rebel spawning is moved into the game core
	int iBarbarianThreatModifier = 0;

	if (bRebels || !GC.getGameINLINE().isOption(GAMEOPTION_NO_BARBARIANS))
	{
		EraTypes eEra = kOwner.getCurrentEra();
		const CvEraInfo& kEra = GC.getEraInfo(eEra);
		
		if (bRebels || !(kEra.isNoBarbCities() && kEra.isNoBarbUnits()))
		{
			CvPlot* pPlot = plot();
			bool bWithinTerritory = pPlot != NULL && pPlot->getTeam() == kOwner.getTeam();

			// Scale threat by era
			iBarbarianThreatModifier = 100 / std::max(1, (int)eEra - 1);

			if (bRebels && bWithinTerritory)
			{
				// We're under threat of local rebels
				iBarbarianThreatModifier = std::max(75, iBarbarianThreatModifier);
			}
			else
			{
				if (bWithinTerritory && pPlot != NULL && pPlot->area()->isBorderObstacle(kOwner.getTeam()))
				{
					// We're safe inside the great wall
					iBarbarianThreatModifier = std::min(20, iBarbarianThreatModifier);
				}

				if (kEra.isNoBarbUnits())
				{
					// We're past the era of barbarians spawning randomly
					iBarbarianThreatModifier *= 2;
					iBarbarianThreatModifier /= 3;
				}
			}
		}
	}
	// MOD - END - Barbarian Threat Modifier
	
	// MOD - START - Advanced Experience Limits
	iTemp = kPromotion.getExtraBarbarianMaxXPValue();
	if (iTemp != 0 && iBarbarianThreatModifier != 0)
	{
		const int iNumEvaluationLevels = 12;

		int iBarbarianMaxXpValue = GC.getCachedINT(GD_BARBARIAN_MAX_XP_VALUE) + getExtraBarbarianMaxXPValue();
		int iModifier = kOwner.getLevelExperienceModifier();
		int iLevelsBeforeLimit = 0;
		int iLevelsAfterLimit = 0;

		for (int iLevelChange = 0; iLevelChange < iNumEvaluationLevels; iLevelChange++)
		{
			int iLevel = getLevel() + iLevelChange;
			int iExperienceNeeded = iLevel * iLevel + 1;

			if (iModifier != 0)
				iExperienceNeeded = (iExperienceNeeded * (100+iModifier) + 99) / 100;

			if (iExperienceNeeded <= iBarbarianMaxXpValue)
			{
				// We can attain this level before hitting the XP limit
				iLevelsBeforeLimit++;
			}
			else if (iExperienceNeeded <= iBarbarianMaxXpValue + iTemp)
			{
				// We can attain this level with this promotion
				iLevelsAfterLimit++;
			}
			else
			{
				break;
			}
		}

		// Base promotion value per level
		iTemp = 6;

		// Double value for the same set of AI types as CombatPercent
		if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
			(AI_getUnitAIType() == UNITAI_COUNTER) ||
			(AI_getUnitAIType() == UNITAI_CITY_COUNTER) ||
			(AI_getUnitAIType() == UNITAI_ATTACK_SEA) ||
			(AI_getUnitAIType() == UNITAI_RESERVE_SEA) ||
			(AI_getUnitAIType() == UNITAI_ATTACK_SEA) ||
			(AI_getUnitAIType() == UNITAI_PARADROP) ||
			(AI_getUnitAIType() == UNITAI_PIRATE_SEA) ||
			(AI_getUnitAIType() == UNITAI_RESERVE_SEA) ||
			(AI_getUnitAIType() == UNITAI_ESCORT_SEA) ||
			(AI_getUnitAIType() == UNITAI_CARRIER_SEA) ||
			(AI_getUnitAIType() == UNITAI_ATTACK_AIR) ||
			(AI_getUnitAIType() == UNITAI_CARRIER_AIR))
		{
			iTemp *= 2;
		}

		// Scale by the levels to be gained and how far away from the cap we are right now
		iTemp *= iLevelsAfterLimit;
		iTemp /= std::max(1, iLevelsBeforeLimit);

		// Scale by the threat modifier
		iTemp *= iBarbarianThreatModifier;
		iTemp /= 100;

		iValue += iTemp;
	}
	// MOD - END - Advanced Experience Limits

	// MOD - START - Extra Barbarian Combat Modifier
	iTemp = kPromotion.getExtraBarbarianCombatModifier();
	if (iTemp != 0 && iBarbarianThreatModifier != 0)
	{
		if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
			(AI_getUnitAIType() == UNITAI_COUNTER) ||
			(AI_getUnitAIType() == UNITAI_CITY_COUNTER) ||
				(AI_getUnitAIType() == UNITAI_ATTACK_SEA) ||
				(AI_getUnitAIType() == UNITAI_RESERVE_SEA) ||
				(AI_getUnitAIType() == UNITAI_ATTACK_SEA) ||
				(AI_getUnitAIType() == UNITAI_PARADROP) ||
				(AI_getUnitAIType() == UNITAI_PIRATE_SEA) ||
				(AI_getUnitAIType() == UNITAI_RESERVE_SEA) ||
				(AI_getUnitAIType() == UNITAI_ESCORT_SEA) ||
				(AI_getUnitAIType() == UNITAI_CARRIER_SEA) ||
				(AI_getUnitAIType() == UNITAI_ATTACK_AIR) ||
				(AI_getUnitAIType() == UNITAI_CARRIER_AIR))
		{
			iTemp *= 2;
		}

		iTemp *= iBarbarianThreatModifier;
		iTemp /= 100;

		iValue += iTemp;
	}
	// MOD - END - Extra Barbarian Combat Modifier

	iTemp = kPromotion.getKamikazePercent();
	if (AI_getUnitAIType() == UNITAI_ATTACK_CITY)
	{
		iValue += (iTemp / 16);
	}
	else
	{
		iValue += (iTemp / 64);
	}

	// MOD - START - Relation Caching
	for (int iRel = 0; iRel < kPromotion.getNumRelatedDomains(); iRel++)
	{
		DomainTypes eLoopDomain = (DomainTypes)kPromotion.getRelatedDomains(iRel);

		//WTF? why float and cast to int?
		//iTemp = ((int)((kPromotion.getDomainModifierPercent(iI) + getExtraDomainModifier((DomainTypes)iI)) * 100.0f));
		iTemp = kPromotion.getDomainModifierPercent(eLoopDomain);
		if (AI_getUnitAIType() == UNITAI_COUNTER)
		{
			iValue += (iTemp * 1);
		}
		else if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
			       (AI_getUnitAIType() == UNITAI_RESERVE))
		{
			iValue += (iTemp / 2);
		}
		else
		{
			iValue += (iTemp / 8);
		}
	}

	for (int iRel = 0; iRel < kPromotion.getNumRelatedTerrains(); iRel++)
	{
		TerrainTypes eLoopTerrain = (TerrainTypes)kPromotion.getRelatedTerrains(iRel);

		iTemp = kPromotion.getTerrainAttackPercent(eLoopTerrain);
		if (iTemp != 0)
		{
			iExtra = getExtraTerrainAttackPercent(eLoopTerrain);
			iTemp *= (100 + iExtra * 2);
			iTemp /= 100;
			if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
				(AI_getUnitAIType() == UNITAI_COUNTER))
			{
				if (plot()->getTerrainType() == eLoopTerrain)
				{
					iValue += (iTemp / 3);
				}
			// This is very crude, but only value terrain attack promo if standing on said terrain - then there is at least a realistic chance you'll get to use it in this terrain
				else
				{
					iValue += (iTemp / 64);
				}
			}
			else
			{
				iValue += (iTemp / 64);
			}
		}

		iTemp = kPromotion.getTerrainDefensePercent(eLoopTerrain);
		if (iTemp > 0)
		{
			iExtra =  getExtraTerrainDefensePercent(eLoopTerrain);
			iTemp *= (100 + iExtra);
			iTemp /= 100;
			if ((AI_getUnitAIType() == UNITAI_CITY_DEFENSE) || (AI_getUnitAIType() == UNITAI_CITY_SPECIAL) || (AI_getUnitAIType() == UNITAI_FORTIFICATION))
			// Terrain defense promotion should only be valuable to units that are expected to stay on the tile with said terrain 
			{
				if (plot()->getTerrainType() == eLoopTerrain)
				{
					iValue += (iTemp);
				}
				else
				{
					iValue++;
				}
			}
			else
			{
				iValue += (iTemp / 64);
			}
		}

		if (kPromotion.getTerrainDoubleMove(eLoopTerrain))
		{
			if (AI_getUnitAIType() == UNITAI_EXPLORE)
			{
				iValue += 20;
			}
			else if ((AI_getUnitAIType() == UNITAI_ATTACK) || (AI_getUnitAIType() == UNITAI_PILLAGE))
			{
				iValue += 10;
			}
			else
			{
			    iValue += 1;
			}
		}
	}

	for (int iRel = 0; iRel < kPromotion.getNumRelatedFeatures(); iRel++)
	{
		FeatureTypes eLoopFeature = (FeatureTypes)kPromotion.getRelatedFeatures(iRel);

		iTemp = kPromotion.getFeatureAttackPercent(eLoopFeature);
		if (GC.getFeatureInfo(eLoopFeature).isTerrain(plot()->getTerrainType()))
		// If the feature is possible on the plot we're currently standing on - should be all coastal for water units (if we're standing on the ocean, we're oceangoing and thus less likely to be fighting on shore tiles/features anyway), most plots for forest except when we're in the desert/ice, should significantly limit the usefulness of jungle bonus (to grassland tiles only) and limit desert-only features to units that actually found themselves in the desert 
		{
			if (iTemp != 0)
			{
				iExtra = getExtraFeatureAttackPercent(eLoopFeature);
				iTemp *= (100 + iExtra * 2);
				iTemp /= 100;
				if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
					(AI_getUnitAIType() == UNITAI_COUNTER))
				{
					iValue += (iTemp / 3);
				}
				else
				{
					iValue += (iTemp / 12);
				}
			}	

			iTemp = kPromotion.getFeatureDefensePercent(eLoopFeature);
			if (iTemp > 0)
			{
				iExtra = getExtraFeatureDefensePercent(eLoopFeature);
				iTemp *= (100 + iExtra * 2);
				iTemp /= 100;
				
				if (!noDefensiveBonus())
				{
					if (AI_getUnitAIType() == UNITAI_COUNTER)
					{
						if (plot()->getFeatureType() == eLoopFeature)
						{
							iValue += (iTemp / 3);
						}
						else
						{
							iValue++;
						}
					}
					else
					{
						iValue += (iTemp / 16);
					}
				}
			}

			if (kPromotion.getFeatureDoubleMove(eLoopFeature))
			{
				if (AI_getUnitAIType() == UNITAI_EXPLORE)
				{
					iValue += 20;
				}
				else if ((AI_getUnitAIType() == UNITAI_ATTACK) || (AI_getUnitAIType() == UNITAI_PILLAGE))
				{
					iValue += 10;
				}
				else
				{
					iValue += 1;
				}
			}
		}

		// MOD - START - Feature Damage Immunity
		if (kPromotion.getFeatureDamageImmunity(eLoopFeature))
		{
			if (AI_getUnitAIType() == UNITAI_EXPLORE)
			{
				iValue += 20;
			}
			else if ((AI_getUnitAIType() == UNITAI_ATTACK) || (AI_getUnitAIType() == UNITAI_PILLAGE))
			{
				iValue += 10;
			}
			else
			{
			    iValue += 1;
			}
		}
		// MOD - END - Feature Damage Immunity
	}

    int iOtherCombat = 0; 
    int iSameCombat = 0;
    
    for (int iI = 0; iI < GC.getNumUnitCombatInfos(); iI++)
    {
        if ((UnitCombatTypes)iI == getUnitCombatType())
        {
            iSameCombat += unitCombatModifier((UnitCombatTypes)iI);
        }
        else
        {
            iOtherCombat += unitCombatModifier((UnitCombatTypes)iI);
        }
    }
	
	for (int iRel = 0; iRel < kPromotion.getNumRelatedUnitCombats(); iRel++)
	{
		UnitCombatTypes eLoopUnitCombat = (UnitCombatTypes)kPromotion.getRelatedUnitCombats(iRel);

		iTemp = kPromotion.getUnitCombatModifierPercent(eLoopUnitCombat);
		if (iTemp == 0)
		{
			continue;
		}

		int iCombatWeight = 0;
        //Fighting their own kind
        if (eLoopUnitCombat == getUnitCombatType())
        {
            if (iSameCombat >= iOtherCombat)
            {
                iCombatWeight = 70;//"axeman takes formation"
            }
            else
            {
                iCombatWeight = 30;
            }
        }
        else
        {
            //fighting other kinds
            if (unitCombatModifier(eLoopUnitCombat) > 10)
            {
                iCombatWeight = 70;//"spearman takes formation"
            }
            else
            {
                iCombatWeight = 30;
            }
        }

		iCombatWeight *= GET_PLAYER(getOwnerINLINE()).AI_getUnitCombatWeight(eLoopUnitCombat);
		iCombatWeight /= 100;		
		
		if ((AI_getUnitAIType() == UNITAI_COUNTER) || (AI_getUnitAIType() == UNITAI_CITY_COUNTER))
		{
		    iValue += (iTemp * iCombatWeight) / 50;
		}
		else if ((AI_getUnitAIType() == UNITAI_ATTACK) ||
			       (AI_getUnitAIType() == UNITAI_RESERVE))
		{
			iValue += (iTemp * iCombatWeight) / 100;
		}
		else
		{
			iValue += (iTemp * iCombatWeight) / 200;
		}
	}
	// MOD - END - Relation Caching

	if (iValue > 0)
	{
		iValue += GC.getGameINLINE().getSorenRandNum(15, "AI Promote");
	}

	return iValue;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_shadow(UnitAITypes eUnitAI, int iMax, int iMaxRatio, bool bWithCargoOnly, bool bOutsideCityOnly, int iMaxPath, MissionAITypes eMissionAI, int iFlags)
{
	PROFILE_FUNC();

	CvUnit* pLoopUnit;
	CvUnit* pBestUnit;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iLoop;

	iBestValue = 0;
	pBestUnit = NULL;

	for(pLoopUnit = GET_PLAYER(getOwnerINLINE()).firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = GET_PLAYER(getOwnerINLINE()).nextUnit(&iLoop))
	{
		if (pLoopUnit != this)
		{
			if (AI_plotValid(pLoopUnit->plot()))
			{
				if (pLoopUnit->isGroupHead())
				{
					if (!(pLoopUnit->isCargo()))
					{
						if (eUnitAI == NO_UNITAI || pLoopUnit->AI_getUnitAIType() == eUnitAI)
						{
							if ((eMissionAI == NO_MISSIONAI || pLoopUnit->getGroup()->AI_getMissionAIType() == eMissionAI)
								&& pLoopUnit->getGroup()->baseMoves() <= getGroup()->baseMoves())
							{
								if (!bWithCargoOnly || pLoopUnit->getGroup()->hasCargo())
								{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      12/08/08                                jdog5000      */
/*                                                                                              */
/* Naval AI                                                                                     */
/************************************************************************************************/
									if( bOutsideCityOnly && pLoopUnit->plot()->isCity() )
									{
										continue;
									}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

									int iShadowerCount = GET_PLAYER(getOwnerINLINE()).AI_unitTargetMissionAIs(pLoopUnit, MISSIONAI_SHADOW, getGroup());
									if (((-1 == iMax) || (iShadowerCount < iMax)) &&
										 ((-1 == iMaxRatio) || (iShadowerCount == 0) || (((100 * iShadowerCount) / std::max(1, pLoopUnit->getGroup()->countNumUnitAIType(eUnitAI))) <= iMaxRatio)))
									{
										if (!(pLoopUnit->plot()->isVisibleEnemyUnit(this)))
										{
											if (generatePath(pLoopUnit->plot(), iFlags, true, &iPathTurns, iMaxPath))
											{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      12/08/08                                jdog5000      */
/*                                                                                              */
/* Naval AI                                                                                     */
/************************************************************************************************/
/* original bts code
												//if (iPathTurns <= iMaxPath) XXX
*/
												if (iPathTurns <= iMaxPath)
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
												{
													iValue = 1 + pLoopUnit->getGroup()->getCargo();
													iValue *= 1000;
													iValue /= 1 + iPathTurns;

													if (iValue > iBestValue)
													{
														iBestValue = iValue;
														pBestUnit = pLoopUnit;
													}
												}
											}
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if (pBestUnit != NULL)
	{
		if (atPlot(pBestUnit->plot()))
		{
			getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_SHADOW, NULL, pBestUnit);
			return true;
		}
		else
		{
			getGroup()->pushMission(MISSION_MOVE_TO_UNIT, pBestUnit->getOwnerINLINE(), pBestUnit->getID(), iFlags, false, false, MISSIONAI_SHADOW, NULL, pBestUnit);
			return true;
		}
	}

	return false;
}

// K-Mod. One group function to rule them all.
bool CvUnitAI::AI_omniGroup(UnitAITypes eUnitAI, int iMaxGroup, int iMaxOwnUnitAI, bool bStackOfDoom, int iFlags, int iMaxPath, bool bMergeGroups, bool bSafeOnly, bool bIgnoreFaster, bool bIgnoreOwnUnitType, bool bBiggerOnly, int iMinUnitAI, bool bWithCargoOnly, bool bIgnoreBusyTransports)
{
	PROFILE_FUNC();

	iFlags &= ~MOVE_DECLARE_WAR; // Don't consider war when we just want to group

	if (isCargo())
		return false;

	if (!AI_canGroupWithAIType(eUnitAI))
		return false;

	if (getDomainType() == DOMAIN_LAND && !canMoveAllTerrain())
	{
		if (area()->getNumAIUnits(getOwnerINLINE(), eUnitAI) == 0)
		{
			return false;
		}
	}

	int iOurImpassableCount = 0;
	CLLNode<IDInfo>* pUnitNode = getGroup()->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pImpassUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = getGroup()->nextUnitNode(pUnitNode);

		iOurImpassableCount = std::max(iOurImpassableCount, GET_PLAYER(getOwnerINLINE()).AI_unitImpassableCount(pImpassUnit->getUnitType()));
	}

	CvUnit* pBestUnit = NULL;
	int iBestValue = MAX_INT;

	// MOD - START - Congestion
	//PromotionTypes eCrowdedPromotionType = getCrowdedPromotionType();
	//int iUncrowdedStackSize = getCrowdedStackSize() - 1;
	// MOD - END - Congestion

	int iLoop;
	CvSelectionGroup* pLoopGroup = NULL;
	for (pLoopGroup = GET_PLAYER(getOwnerINLINE()).firstSelectionGroup(&iLoop); pLoopGroup != NULL; pLoopGroup = GET_PLAYER(getOwnerINLINE()).nextSelectionGroup(&iLoop))
	{
		CvUnit* pLoopUnit = pLoopGroup->getHeadUnit();
		if (pLoopUnit == NULL)
			continue;

		CvPlot* pPlot = pLoopUnit->plot();
		if (AI_plotValid(pPlot))
		{
			if (iMaxPath != 0 || pPlot == plot())
			{
				if (getDomainType() != DOMAIN_LAND || canMoveAllTerrain() || area() == pPlot->area())
				{
					if (AI_allowGroup(pLoopUnit, eUnitAI))
					{
						// K-Mod. I've restructed this wad of conditions so that it is easier for me to read.
						// ((removed ((heaps) of parentheses) (etc)).)
						// also, I've rearranged the order to be slightly faster for failed checks.
						// Note: the iMaxGroups & OwnUnitAI check is apparently off-by-one. This is for backwards compatibility for the original code.
						if (true
							&& (!bSafeOnly || !isEnemy(pPlot->getTeam()))
							&& (!bWithCargoOnly || pLoopUnit->getGroup()->hasCargo())
							&& (!bBiggerOnly || !bMergeGroups || pLoopGroup->getNumUnits() >= getGroup()->getNumUnits())
							&& (!bIgnoreFaster || pLoopGroup->baseMoves() <= baseMoves())
							&& (!bIgnoreOwnUnitType || pLoopUnit->getUnitType() != getUnitType())
							&& (!bIgnoreBusyTransports || !pLoopGroup->hasCargo() || (pLoopGroup->AI_getMissionAIType() != MISSIONAI_ASSAULT && pLoopGroup->AI_getMissionAIType() != MISSIONAI_REINFORCE))
							&& (iMinUnitAI == -1 || pLoopGroup->countNumUnitAIType(eUnitAI) >= iMinUnitAI)
							&& (iMaxOwnUnitAI == -1 || (bMergeGroups ? std::max(0, getGroup()->countNumUnitAIType(AI_getUnitAIType()) - 1) : 0) + pLoopGroup->countNumUnitAIType(AI_getUnitAIType()) <= iMaxOwnUnitAI + (bStackOfDoom ? AI_stackOfDoomExtra() : 0))
							// MOD - START - Congestion (RI): weigh stack congestion when merging
							&& AI_allowCongestionMerge(pPlot, pLoopGroup) // MOD - RI - Same-Plot Congestion Merge: pass the group
							// MOD - END - Congestion
							&& (iMaxGroup == -1 || (bMergeGroups ? getGroup()->getNumUnits() - 1 : 0) + pLoopGroup->getNumUnits() + GET_PLAYER(getOwnerINLINE()).AI_unitTargetMissionAIs(pLoopUnit, MISSIONAI_GROUP, getGroup()) <= iMaxGroup + (bStackOfDoom ? AI_stackOfDoomExtra() : 0))
							&& (pLoopGroup->AI_getMissionAIType() != MISSIONAI_GUARD_CITY || !pLoopGroup->plot()->isCity() || pLoopGroup->plot()->plotCount(PUF_isMissionAIType, MISSIONAI_GUARD_CITY, -1, getOwnerINLINE()) > pLoopGroup->plot()->getPlotCity()->AI_minDefenders())
							// MOD - START - RI - City Attack Stack Composition: don't dilute city attack stacks below the capable-attacker floor
							&& (eUnitAI != UNITAI_ATTACK_CITY || AI_allowCityAttackStackJoin(pLoopGroup, bMergeGroups))
							// MOD - END - RI - City Attack Stack Composition
							// MOD - RI - City Assault Feeder: never re-absorb a staged feeder via the generic merge (only the controlled feed moves its units)
							&& (eUnitAI != UNITAI_ATTACK_CITY || pLoopGroup->AI_getMissionAIType() != MISSIONAI_REINFORCE)
							// MOD - START - RI - Turn hang fix: an always-hostile unit (e.g. Privateer) treats every
							// foreign unit as an enemy and cannot coexist, so it can never peacefully move onto an
							// enemy-occupied plot to group there. Targeting one livelocks in MISSION_MOVE_TO_UNIT /
							// groupMove "left behind". Skip such targets (this is what the FAssert below was watching for).
							&& !pPlot->isVisibleEnemyUnit(this)
							// MOD - END - RI - Turn hang fix
							)
						{
							FAssert(!pPlot->isVisibleEnemyUnit(this))
							if (iOurImpassableCount > 0 || AI_getUnitAIType() == UNITAI_ASSAULT_SEA)
							{
								int iTheirImpassableCount = 0;
								pUnitNode = pLoopGroup->headUnitNode();
								while (pUnitNode != NULL)
								{
									CvUnit* pImpassUnit = ::getUnit(pUnitNode->m_data);
									pUnitNode = pLoopGroup->nextUnitNode(pUnitNode);

									iTheirImpassableCount = std::max(iTheirImpassableCount, GET_PLAYER(getOwnerINLINE()).AI_unitImpassableCount(pImpassUnit->getUnitType()));
								}

								if( iOurImpassableCount != iTheirImpassableCount )
								{
									continue;
								}
							}

							int iPathTurns = 0;
							if (atPlot(pPlot) || generatePath(pPlot, iFlags, true, &iPathTurns, iMaxPath))
							{
								int iCost = 100 * (iPathTurns * iPathTurns + 1);
								iCost *= 4 + pLoopGroup->getCargo();
								iCost /= 2 + pLoopGroup->getNumUnits();
								/*int iSizeMod = 10*std::max(getGroup()->getNumUnits(), pLoopGroup->getNumUnits());
								iSizeMod /= std::min(getGroup()->getNumUnits(), pLoopGroup->getNumUnits());
								iCost *= iSizeMod * iSizeMod;
								iCost /= 1000; */

								if (iCost < iBestValue)
								{
									iBestValue = iCost;
									pBestUnit = pLoopUnit;
								}
							}
						}
					}
				}
			}
		}
	}
	
	if (pBestUnit != NULL)
	{
		if (!atPlot(pBestUnit->plot()))
		{
			if (!bMergeGroups && getGroup()->getNumUnits() > 1)
				joinGroup(NULL); // might as well leave our current group behind, since they won't be merging anyway.
			getGroup()->pushMission(MISSION_MOVE_TO_UNIT, pBestUnit->getOwnerINLINE(), pBestUnit->getID(), iFlags, false, false, MISSIONAI_GROUP, NULL, pBestUnit);
		}
		if (atPlot(pBestUnit->plot()))
		{
			if (bMergeGroups)
				getGroup()->mergeIntoGroup(pBestUnit->getGroup());
			else
				joinGroup(pBestUnit->getGroup());
		}
		return true;
	}

	return false;
}
// K-Mod end

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      02/22/10                                jdog5000      */
/*                                                                                              */
/* Unit AI                                                                                      */
/************************************************************************************************/
// Added new options to aid transport grouping
// Returns true if a group was joined or a mission was pushed...
bool CvUnitAI::AI_group(UnitAITypes eUnitAI, int iMaxGroup, int iMaxOwnUnitAI, int iMinUnitAI, bool bIgnoreFaster, bool bIgnoreOwnUnitType, bool bStackOfDoom, int iMaxPath, bool bAllowRegrouping, bool bWithCargoOnly, bool bInCityOnly, MissionAITypes eIgnoreMissionAIType)
{
	// K-Mod. I've completely gutted this function. It's now basically just a wrapper for AI_omniGroup.
	// This is part of the process of phasing the function out.

	// unsupported features:
	FAssert(!bInCityOnly);
	FAssert(eIgnoreMissionAIType == NO_MISSIONAI || (eUnitAI == UNITAI_ASSAULT_SEA && eIgnoreMissionAIType == MISSIONAI_ASSAULT));
	// .. and now the function.

	if (!bAllowRegrouping)
	{
		if (getGroup()->getNumUnits() > 1)
		{
			return false;
		}
	}

	return AI_omniGroup(eUnitAI, iMaxGroup, iMaxOwnUnitAI, bStackOfDoom, 0, iMaxPath, true, true, bIgnoreFaster, bIgnoreOwnUnitType, false, iMinUnitAI, bWithCargoOnly, eIgnoreMissionAIType == MISSIONAI_ASSAULT);
}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

bool CvUnitAI::AI_groupMergeRange(UnitAITypes eUnitAI, int iMaxRange, bool bBiggerOnly, bool bAllowRegrouping, bool bIgnoreFaster)
{
	// K-Mod. I've completely gutted this function. It's now basically just a wrapper for AI_omniGroup.
	// This is part of the process of phasing the function out.

	if (isCargo())
	{
		return false;
	}

    if (!bAllowRegrouping)
	{
		if (getGroup()->getNumUnits() > 1)
		{
			return false;
		}
	}

	// approximate max path based on range.
	int iMaxPath = 1;
	while (AI_searchRange(iMaxPath) < iMaxRange)
		iMaxPath++;

	return AI_omniGroup(eUnitAI, -1, -1, false, 0, iMaxPath, true, false, bIgnoreFaster, false, bBiggerOnly);
}

// K-Mod
// Look for the nearest suitable transport. Return a pointer to the transport unit.
// (the bulk of this function was moved straight out of AI_load. I've fixed it up a bit, but I didn't write most of it.)
CvUnit* CvUnitAI::AI_findTransport(UnitAITypes eUnitAI, int iFlags, int iMaxPath, UnitAITypes eTransportedUnitAI, int iMinCargo, int iMinCargoSpace, int iMaxCargoSpace, int iMaxCargoOurUnitAI)
{
	/*if (getDomainType() == DOMAIN_LAND && !canMoveAllTerrain())
	{
		if (area()->getNumAIUnits(getOwnerINLINE(), eUnitAI) == 0)
		{
			return false;
		}
	}*/ // disabled, because this would exclude boats sailing on the coast.

	// K-Mod
	if (eUnitAI != NO_UNITAI && GET_PLAYER(getOwnerINLINE()).AI_getNumAIUnits(eUnitAI) == 0)
		return NULL;
	// K-Mod end

	int iBestValue = MAX_INT;
	CvUnit* pBestUnit = 0;
	
	const int iLoadMissionAICount = 4;
	MissionAITypes aeLoadMissionAI[iLoadMissionAICount] = {MISSIONAI_LOAD_ASSAULT, MISSIONAI_LOAD_SETTLER, MISSIONAI_LOAD_SPECIAL, MISSIONAI_ATTACK_SPY};

	int iCurrentGroupSize = getGroup()->getNumUnits();

	// MOD - START - RI - Island Foothold AI
	// While COLONIAL, an overseas expedition may not FORM on a hull that cannot cross open water. This is
	// the right place to refuse it: every AI_load passes through here, so the fleet is never assembled in
	// the first place rather than unpicked afterwards. Unpicking alone does not work - a transport that
	// puts its troops ashore on its own turn simply has them march back aboard on theirs, and the pair
	// flip-flop forever while the men burn their moves boarding. Observed before this check existed: nine
	// coastal transports carrying thirty-five troops, assembled in port under COLONIAL and then unable to
	// reach any target, the nearest lying fifteen tiles away across ocean. Hoisted out of the loop because
	// AI_canTrainOceanCapableAI sweeps every unit class. Assault only - coastal ferrying of settlers along
	// one's own coastline is legitimate and is left alone.
	
	const CvPlayerAI& kFindOwner = GET_PLAYER(getOwnerINLINE());
	bool bRefuseCoastalHull = (eUnitAI == UNITAI_ASSAULT_SEA
		&& AI_ISLAND_FOOTHOLD_ENABLE > 0
		&& kFindOwner.AI_isDoStrategy(AI_STRATEGY_COLONIAL)
		&& kFindOwner.AI_canTrainOceanCapableAI(UNITAI_ASSAULT_SEA));
	// MOD - END - RI - Island Foothold AI

	// MOD - START - RI - City Attack Stack Composition
	// The invasion launch (AI_assaultSeaTransport) puts offensive cargo that isn't capable or siege ashore in a
	// home port while it is below the capable floor, and it would simply board again - a board/eject loop every
	// turn. So refuse, at boarding, exactly the transports whose offensive load this group would leave below that
	// floor, with the launch check's own exceptions (barbarians, a barbarian siege being fed). A group that brings
	// no junk is never refused: it can only raise the share.
	bool bCompositionFloor = false;
	int iOurOffensive = 0;
	int iOurCapable = 0;
	int iMinCapablePercent = AI_CITY_ATTACK_STACK_MIN_CAPABLE_PERCENT;
	if (eUnitAI == UNITAI_ASSAULT_SEA && !isBarbarian()
		&& !(AI_ISLAND_FOOTHOLD_ENABLE > 0 && kFindOwner.AI_hasBarbSiegeInProgress()))
	{
		CLLNode<IDInfo>* pOurNode = getGroup()->headUnitNode();
		while (pOurNode != NULL)
		{
			CvUnit* pOurUnit = ::getUnit(pOurNode->m_data);
			pOurNode = getGroup()->nextUnitNode(pOurNode);
			if (ca_isOffensiveCargoRole(pOurUnit->AI_getUnitAIType()))
			{
				iOurOffensive++;
				if (ca_isCapableOrSiege(pOurUnit, kFindOwner))
				{
					iOurCapable++;
				}
			}
		}
		bCompositionFloor = (iOurCapable < iOurOffensive);
		if (kFindOwner.AI_isDoStrategy(AI_STRATEGY_CRUSH))
		{
			iMinCapablePercent /= 2;
		}
	}
	// MOD - END - RI - City Attack Stack Composition

	int iLoop;
	for (CvUnit* pLoopUnit = GET_PLAYER(getOwnerINLINE()).firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = GET_PLAYER(getOwnerINLINE()).nextUnit(&iLoop))
	{
		if (pLoopUnit->cargoSpace() <= 0 || (pLoopUnit->getArea() != getArea() && !pLoopUnit->plot()->isAdjacentToArea(getArea())) || !canLoadUnit(pLoopUnit, pLoopUnit->plot())) // K-Mod
			continue;

		// MOD - RI - Island Foothold AI: no colonial expedition boards a hull that cannot cross.
		if (bRefuseCoastalHull && kFindOwner.AI_unitImpassableCount(pLoopUnit->getUnitType()) > 0)
			continue;

		UnitAITypes eLoopUnitAI = pLoopUnit->AI_getUnitAIType();
		if (eUnitAI == NO_UNITAI || eLoopUnitAI == eUnitAI)
		{
			int iCargoSpaceAvailable = pLoopUnit->cargoSpaceAvailable(getSpecialUnitType(), getDomainType());
			iCargoSpaceAvailable -= GET_PLAYER(getOwnerINLINE()).AI_unitTargetMissionAIs(pLoopUnit, aeLoadMissionAI, iLoadMissionAICount, getGroup());
			if (iCargoSpaceAvailable > 0)
			{
				if ((eTransportedUnitAI == NO_UNITAI || pLoopUnit->getUnitAICargo(eTransportedUnitAI) > 0) &&
					(iMinCargo == -1 || pLoopUnit->getCargo() >= iMinCargo))
				{
					// Use existing count of cargo space available
					if ((iMinCargoSpace == -1) || (iCargoSpaceAvailable >= iMinCargoSpace))
					{
						if ((iMaxCargoSpace == -1) || (iCargoSpaceAvailable <= iMaxCargoSpace))
						{
							if ((iMaxCargoOurUnitAI == -1) || (pLoopUnit->getUnitAICargo(AI_getUnitAIType()) <= iMaxCargoOurUnitAI))
							{
								if (!(pLoopUnit->plot()->isVisibleEnemyUnit(this)))
								{	// <f1rpo> (advc.046) Don't join a mission to nowhere
									CvUnit const* u = pLoopUnit->getGroup()->AI_getMissionAIUnit();
									if(u != NULL && u->plot()->getTeam() != getTeam() && u->plot() != plot())
										continue; // </f1rpo>
									// MOD - START - RI - City Attack Stack Composition
									if (bCompositionFloor)
									{
										int iOffensive = iOurOffensive;
										int iCapable = iOurCapable;
										CvPlot* pTransportPlot = pLoopUnit->plot();
										CLLNode<IDInfo>* pCargoNode = pTransportPlot->headUnitNode();
										while (pCargoNode != NULL)
										{
											CvUnit* pCargoUnit = ::getUnit(pCargoNode->m_data);
											pCargoNode = pTransportPlot->nextUnitNode(pCargoNode);
											CvUnit* pCargoTransport = pCargoUnit->getTransportUnit();
											if (pCargoTransport != NULL && pCargoTransport->getGroup() == pLoopUnit->getGroup()
												&& ca_isOffensiveCargoRole(pCargoUnit->AI_getUnitAIType()))
											{
												iOffensive++;
												if (ca_isCapableOrSiege(pCargoUnit, kFindOwner))
												{
													iCapable++;
												}
											}
										}
										if (100 * iCapable < iMinCapablePercent * iOffensive)
										{
											continue;
										}
									}
									// MOD - END - RI - City Attack Stack Composition
									CvPlot* pUnitTargetPlot = pLoopUnit->getGroup()->AI_getMissionAIPlot();
									if (pUnitTargetPlot == NULL || pUnitTargetPlot->getTeam() == getTeam() || (!pUnitTargetPlot->isOwned() || !isPotentialEnemy(pUnitTargetPlot->getTeam(), pUnitTargetPlot)))
									{
										int iPathTurns = 0;
										if (atPlot(pLoopUnit->plot()) || generatePath(pLoopUnit->plot(), iFlags, true, &iPathTurns, iMaxPath))
										{
											// prefer a transport that can hold as much of our group as possible 
											int iValue = 5*std::max(0, iCurrentGroupSize - iCargoSpaceAvailable) + iPathTurns;

											if (iValue < iBestValue)
											{
												iBestValue = iValue;
												pBestUnit = pLoopUnit;
											}
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}
	return pBestUnit;
}
// K-Mod end

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      04/18/10                                jdog5000      */
/*                                                                                              */
/* War tactics AI, Unit AI                                                                      */
/************************************************************************************************/
// Returns true if we loaded onto a transport or a mission was pushed...
bool CvUnitAI::AI_load(UnitAITypes eUnitAI, MissionAITypes eMissionAI, UnitAITypes eTransportedUnitAI, int iMinCargo, int iMinCargoSpace, int iMaxCargoSpace, int iMaxCargoOurUnitAI, int iFlags, int iMaxPath, int iMaxTransportPath)
{
	PROFILE_FUNC();

	if (getCargo() > 0)
	{
		return false;
	}

	if (isCargo())
	{
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}
	CvUnit* pBestUnit = AI_findTransport(eUnitAI, iFlags, iMaxPath, eTransportedUnitAI, iMinCargo, iMinCargoSpace, iMaxCargoSpace, iMaxCargoOurUnitAI); // K-Mod
	//if( pBestUnit != NULL && iMaxTransportPath < MAX_INT )
	if (pBestUnit != NULL && iMaxTransportPath < MAX_INT && (eUnitAI == UNITAI_ASSAULT_SEA || eUnitAI == UNITAI_SPY_SEA)) // K-Mod
	{
		// Can transport reach enemy in requested time
		bool bFoundEnemyPlotInRange = false;
		int iPathTurns;
		int iRange = iMaxTransportPath * pBestUnit->baseMoves();
		CvPlot* pAdjacentPlot = NULL;
		// K-Mod. use a separate pathfinder for the transports, so that we don't reset our current path data.
		KmodPathFinder temp_finder;
		temp_finder.SetSettings(CvPathSettings(pBestUnit->getGroup(), iFlags & MOVE_DECLARE_WAR, iMaxTransportPath, GC.getMOVE_DENOMINATOR()));
		//

		for( int iDX = -iRange; (iDX <= iRange && !bFoundEnemyPlotInRange); iDX++ )
		{
			for( int iDY = -iRange; (iDY <= iRange && !bFoundEnemyPlotInRange); iDY++ )
			{
				//CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
				CvPlot* pLoopPlot = plotXY(pBestUnit->getX_INLINE(), pBestUnit->getY_INLINE(), iDX, iDY); // K-Mod

				if( pLoopPlot != NULL )
				{
					if( pLoopPlot->isCoastalLand() )
					{
						if( pLoopPlot->isOwned() )
						{
							if( isPotentialEnemy(pLoopPlot->getTeam(), pLoopPlot) && !isBarbarian() )
							{
								if( pLoopPlot->area()->getCitiesPerPlayer(pLoopPlot->getOwnerINLINE()) > 0 )
								{
									// Transport cannot enter land plot without cargo, so generate path only works properly if
									// land units are already loaded
									
									for( int iI = 0; (iI < NUM_DIRECTION_TYPES && !bFoundEnemyPlotInRange); iI++ )
									{
										pAdjacentPlot = plotDirection(getX_INLINE(), getY_INLINE(), (DirectionTypes)iI);
										if (pAdjacentPlot != NULL)
										{
											if( pAdjacentPlot->isWater() )
											{
												//if( pBestUnit->generatePath(pAdjacentPlot, 0, true, &iPathTurns, iMaxTransportPath) )
												if (temp_finder.GeneratePath(pAdjacentPlot))
												{
													/* if (pBestUnit->getPathLastNode()->m_iData1 == 0)
													{
														iPathTurns++;
													}*/
													iPathTurns = temp_finder.GetPathTurns() + (temp_finder.GetFinalMoves() == 0 ? 1 : 0); // K-Mod

													if( iPathTurns <= iMaxTransportPath )
													{
														bFoundEnemyPlotInRange = true;
													}
												}
											}
										}
									}
								}
							}
						}
					}
				}
			}
		}

		if( !bFoundEnemyPlotInRange )
		{
			pBestUnit = NULL;
		}
	}


	if (pBestUnit != NULL)
	{
		// MOD - START - RI - Truthful AI_load
		CvPlot* pLoadOldPlot = plot();
		int iLoadOldMovesLeft = movesLeft();
		// MOD - END - RI - Truthful AI_load

		if (atPlot(pBestUnit->plot()))
		{
			CvSelectionGroup* pRemainderGroup = NULL; // K-Mod renamed from 'pOtherGroup'
			getGroup()->setTransportUnit(pBestUnit, &pRemainderGroup); // XXX is this dangerous (not pushing a mission...) XXX air units?

			// If part of large group loaded, then try to keep loading the rest
			if( eUnitAI == UNITAI_ASSAULT_SEA && eMissionAI == MISSIONAI_LOAD_ASSAULT )
			{
				if( pRemainderGroup != NULL && pRemainderGroup->getNumUnits() > 0 )
				{
					if( pRemainderGroup->getHeadUnitAI() == AI_getUnitAIType() )
					{
						if (pRemainderGroup->getHeadUnit()->AI_load( eUnitAI, eMissionAI, eTransportedUnitAI, iMinCargo, iMinCargoSpace, iMaxCargoSpace, iMaxCargoOurUnitAI, iFlags, 0, iMaxTransportPath ))
							pRemainderGroup->AI_setForceSeparate(false); // K-Mod
					}
					else if( eTransportedUnitAI == NO_UNITAI && iMinCargo < 0 && iMinCargoSpace < 0 && iMaxCargoSpace < 0 && iMaxCargoOurUnitAI < 0 )
					{
						if (pRemainderGroup->getHeadUnit()->AI_load( eUnitAI, eMissionAI, NO_UNITAI, -1, -1, -1, -1, iFlags, 0, iMaxTransportPath ))
							pRemainderGroup->AI_setForceSeparate(false); // K-Mod
					}
				}
			}
			// K-Mod - just for efficiency, I'll take care of the force separate stuff here.
			if (pRemainderGroup && pRemainderGroup->AI_isForceSeparate())
				pRemainderGroup->AI_separate();
			// K-Mod end

			// MOD - START - RI - Truthful AI_load
			if (!ai_loadTookEffect(this, pLoadOldPlot, iLoadOldMovesLeft))
			{
				return false;
			}
			// MOD - END - RI - Truthful AI_load
			return true;
		}
		else
		{
			// MOD - START - RI - Best Defender Stays
			// continueMission vetoes MISSION_MOVE_TO_UNIT for a city-defence group that is its own city's best defender,
			// so walking to this transport would be dropped on the spot; leave it to units that may leave (boarding a
			// transport already on our plot, above, is unaffected)
			if (getGroup()->getHeadUnitAI() == UNITAI_CITY_DEFENSE && plot()->isCity() && plot()->getTeam() == getTeam())
			{
				CvUnit* pBestDefender = plot()->getBestDefender(getOwnerINLINE());
				if (pBestDefender != NULL && pBestDefender->getGroup() == getGroup())
				{
					return false;
				}
			}
			// MOD - END - RI - Best Defender Stays

			// BBAI TODO: To split or not to split?
			// K-Mod. How about we this:
			// Split the group only if it is going to take more than 1 turn to get to the transport.
			if (generatePath(pBestUnit->plot(), iFlags, true, 0, 1))
			{
				// only 1 turn. Don't split.
				getGroup()->pushMission(MISSION_MOVE_TO_UNIT, pBestUnit->getOwnerINLINE(), pBestUnit->getID(), iFlags, false, false, eMissionAI, NULL, pBestUnit);
				// MOD - START - RI - Truthful AI_load
				if (!ai_loadTookEffect(this, pLoadOldPlot, iLoadOldMovesLeft))
				{
					return false;
				}
				// MOD - END - RI - Truthful AI_load
				return true;
			}
			else
			{
				// (bbai code. split the group)
				int iCargoSpaceAvailable = pBestUnit->cargoSpaceAvailable(getSpecialUnitType(), getDomainType());
				FAssertMsg(iCargoSpaceAvailable > 0, "best unit has no space");

				// split our group to fit on the transport
				CvSelectionGroup* pRemainderGroup = NULL;
				CvSelectionGroup* pSplitGroup = getGroup()->splitGroup(iCargoSpaceAvailable, this, &pRemainderGroup);			
				FAssertMsg(pSplitGroup, "splitGroup failed");
				FAssertMsg(getGroupID() == pSplitGroup->getID(), "splitGroup failed to put head unit in the new group");

				if (pSplitGroup != NULL)
				{
					CvPlot* pOldPlot = pSplitGroup->plot();
					pSplitGroup->pushMission(MISSION_MOVE_TO_UNIT, pBestUnit->getOwnerINLINE(), pBestUnit->getID(), iFlags, false, false, eMissionAI, NULL, pBestUnit);
					/* bool bMoved = (pSplitGroup->plot() != pOldPlot);
					if (!bMoved && pOtherGroup != NULL)
					{
						joinGroup(pOtherGroup);
					}
					return bMoved;
					*/ // K-Mod. (that block is obsolete)
					// K-Mod - just for efficiency, I'll take care of the force separate stuff here.
					if (pRemainderGroup && pRemainderGroup->AI_isForceSeparate())
						pRemainderGroup->AI_separate();
					// K-Mod end
					// MOD - START - RI - Truthful AI_load
					if (!ai_loadTookEffect(this, pLoadOldPlot, iLoadOldMovesLeft))
					{
						return false;
					}
					// MOD - END - RI - Truthful AI_load
					return true;
				}
			}
			// K-Mod end
		}
	}

	return false;
}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/


// Returns true if a mission was pushed...
bool CvUnitAI::AI_guardCityBestDefender()
{
	CvCity* pCity;
	CvPlot* pPlot;

	pPlot = plot();
	pCity = pPlot->getPlotCity();

	if (pCity != NULL)
	{
		if (pCity->getOwnerINLINE() == getOwnerINLINE())
		{
			if (pPlot->getBestDefender(getOwnerINLINE()) == this)
			{
				// MOD - START - Ranged Strike AI
				AI_rangeAttackOrFortify(0, false, false, MISSIONAI_GUARD_CITY);
				// MOD - END - Ranged Strike AI
				return true;
			}
		}
	}

	return false;
}

// K-Mod
bool CvUnitAI::AI_guardCityOnlyDefender()
{
	FAssert(getGroup()->getNumUnits() == 1);

	CvCity* pPlotCity = plot()->getPlotCity();
	if (pPlotCity && pPlotCity->getOwnerINLINE() == getOwnerINLINE())
	{
		if (plot()->plotCount(PUF_isMissionAIType, MISSIONAI_GUARD_CITY, -1, getOwnerINLINE()) <= (getGroup()->AI_getMissionAIType() == MISSIONAI_GUARD_CITY ? 1 : 0))
		{
			// MOD - START - Ranged Strike AI
			AI_rangeAttackOrFortify(0, false, false, noDefensiveBonus() ? NO_MISSIONAI : MISSIONAI_GUARD_CITY);
			// MOD - END - Ranged Strike AI
			return true;
		}
	}
	return false;
}
// K-Mod end

bool CvUnitAI::AI_guardCityMinDefender(bool bSearch)
{
	PROFILE_FUNC();

	CvCity* pPlotCity = plot()->getPlotCity();
	if ((pPlotCity != NULL) && (pPlotCity->getOwnerINLINE() == getOwnerINLINE()))
	{
		/* original bts code
		int iCityDefenderCount = pPlotCity->plot()->plotCount(PUF_isUnitAIType, UNITAI_CITY_DEFENSE, -1, getOwnerINLINE());
		if ((iCityDefenderCount - 1) < pPlotCity->AI_minDefenders())
		{
			if ((iCityDefenderCount <= 2) || (GC.getGame().getSorenRandNum(5, "AI shuffle defender") != 0))
			{
				getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GUARD_CITY, NULL);
				return true;
			}
		}*/

		// K-mod
		// Note. For this check, we only count UNITAI_CITY_DEFENSE. But in the bSearch case, we count all guard_city units.
		int iDefendersHave = plot()->plotCount(PUF_isMissionAIType, MISSIONAI_GUARD_CITY, -1, getOwnerINLINE(), NO_TEAM, AI_getUnitAIType() == UNITAI_CITY_DEFENSE ? PUF_isUnitAIType : 0, UNITAI_CITY_DEFENSE);

		if (getGroup()->AI_getMissionAIType() == MISSIONAI_GUARD_CITY)
			iDefendersHave--;

		if (iDefendersHave < pPlotCity->AI_minDefenders())
		{
			if (iDefendersHave <= 1 || GC.getGame().getSorenRandNum(area()->getNumAIUnits(getOwnerINLINE(), UNITAI_CITY_DEFENSE) + 5, "AI shuffle defender") > 1)
			{
				// MOD - START - Ranged Strike AI
				AI_rangeAttackOrFortify(0, false, false, MISSIONAI_GUARD_CITY);
				// MOD - END - Ranged Strike AI
				return true;
			}
		}
		// K-Mod end
	}

	if (bSearch)
	{
		int iBestValue = 0;
		CvPlot* pBestPlot = NULL;
		CvPlot* pBestGuardPlot = NULL;
		
		CvCity* pLoopCity;
		int iLoop;

		int iCurrentTurn = GC.getGame().getGameTurn();
		for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
		{
			if (AI_plotValid(pLoopCity->plot()))
			{
				//int iDefendersHave = pLoopCity->plot()->plotCount(PUF_isUnitAIType, UNITAI_CITY_DEFENSE, -1, getOwnerINLINE());
				// K-Mod
				int iDefendersHave = pLoopCity->plot()->plotCount(PUF_isMissionAIType, MISSIONAI_GUARD_CITY, -1, getOwnerINLINE());
				if (pPlotCity == pLoopCity && getGroup()->AI_getMissionAIType() == MISSIONAI_GUARD_CITY)
					iDefendersHave--;
				// K-Mod end
				int iDefendersNeed = pLoopCity->AI_minDefenders();

				if (iDefendersHave < iDefendersNeed)
				{
					if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
					{
						iDefendersHave += GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_GUARD_CITY, getGroup());
						if (iDefendersHave < iDefendersNeed + 1)
						{
							int iPathTurns;
							//if (!atPlot(pLoopCity->plot()) && generatePath(pLoopCity->plot(), 0, true, &iPathTurns))
							if (generatePath(pLoopCity->plot(), 0, true, &iPathTurns, 10)) // K-Mod. (also deleted "if (iPathTurns < 10)")
							{
								/* original bts code
								int iValue = (iDefendersNeed - iDefendersHave) * 20;
								iValue += 2 * std::min(15, iCurrentTurn - pLoopCity->getGameTurnAcquired());
								if (pLoopCity->isOccupation())
								{
									iValue += 5;
								}

								iValue -= iPathTurns;
								*/
								// K-Mod
								int iValue = (iDefendersNeed - iDefendersHave) * 10;
								iValue += iDefendersHave <= 0 ? 10 : 0;

								iValue += 2 * pLoopCity->getCultureLevel();
								iValue += pLoopCity->getPopulation() / 3;
								iValue += pLoopCity->isOccupation() ? 8 : 0;
								iValue -= iPathTurns;
								// K-Mod end

								if (iValue > iBestValue)
								{
									iBestValue = iValue;
									pBestPlot = getPathEndTurnPlot();
									pBestGuardPlot = pLoopCity->plot();
								}
							}
						}
					}
				}
			}
		}
		if (pBestPlot != NULL)
		{
			if (atPlot(pBestGuardPlot))
			{
				FAssert(pBestGuardPlot == pBestPlot);
				getGroup()->pushMission(isFortifyable() ? MISSION_FORTIFY : MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GUARD_CITY, NULL);
				return true;
			}
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_GUARD_CITY, pBestGuardPlot);
			return true;
		}
	}
	
	return false;
}

// MOD - START - RI - Settler Escort
// A city defender donates itself to a settler waiting in its city for an escort. Settler escorts used to
// come almost only from attack and reserve units, because a city defender stays home while its city is at
// AI_minDefenders - and a young city always is - so settlers left with whatever attack or recon unit was
// around. A settler is worth a temporary dip in the garrison: the city keeps its best defender and at least
// AI_SETTLER_DONOR_MIN_GARRISON guard units, and the escort AI_chooseProduction queues for the settler
// refills the gap. Only joins where it helps: the settler is short of escorts, or it has no unit that can
// hold a city and this unit can. Returns true if we joined a settler.
bool CvUnitAI::AI_joinWaitingSettler()
{
	PROFILE_FUNC();

	CvCity* pCity = plot()->getPlotCity();
	if (pCity == NULL || pCity->getOwnerINLINE() != getOwnerINLINE())
	{
		return false;
	}

	if (getGroup()->getNumUnits() != 1 || isCargo())
	{
		return false;
	}

	if (area()->getAreaAIType(getTeam()) == AREAAI_DEFENSIVE)
	{
		return false;
	}

	// (the caller has already ruled out danger)
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());

	// the city's best defender stays
	CvUnit* pBestDefender = plot()->getBestDefender(getOwnerINLINE());
	if (pBestDefender == NULL || pBestDefender->getGroup() == getGroup())
	{
		return false;
	}

	int iGarrisonLeft = plot()->plotCount(PUF_isMissionAIType, MISSIONAI_GUARD_CITY, -1, getOwnerINLINE());
	if (getGroup()->AI_getMissionAIType() == MISSIONAI_GUARD_CITY)
	{
		iGarrisonLeft--;
	}
	if (iGarrisonLeft < AI_SETTLER_DONOR_MIN_GARRISON)
	{
		return false;
	}

	bool bDefenderType = m_pUnitInfo->getUnitAIType(UNITAI_CITY_DEFENSE);

	CLLNode<IDInfo>* pUnitNode = plot()->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = plot()->nextUnitNode(pUnitNode);

		if (pLoopUnit->getOwnerINLINE() != getOwnerINLINE() || pLoopUnit->AI_getUnitAIType() != UNITAI_SETTLE
			|| !pLoopUnit->isGroupHead() || pLoopUnit->isCargo())
		{
			continue;
		}

		CvSelectionGroup* pSettlerGroup = pLoopUnit->getGroup();
		if (pSettlerGroup->AI_getMissionAIType() == MISSIONAI_LOAD_SETTLER)
		{
			continue; // boarding a transport - we might not fit
		}

		bool bNeedDefenderType = false;
		int iShortfall = kOwner.AI_settlerEscortShortfall(pSettlerGroup, pCity, bNeedDefenderType);
		iShortfall -= kOwner.AI_unitTargetMissionAIs(pLoopUnit, MISSIONAI_GROUP, getGroup());

		if (iShortfall <= 0 && !(bNeedDefenderType && bDefenderType))
		{
			continue;
		}

		joinGroup(pSettlerGroup);
		if (getGroup() != pSettlerGroup)
		{
			continue; // canJoinGroup refused
		}

		return true;
	}

	return false;
}
// MOD - END - RI - Settler Escort

// Returns true if a mission was pushed...
// K-Mod. This function was so full of useless cruft and duplicated code and double-counting mistakes...
// I've deleted the bulk of the old code, and rewritten it to be much much simplier - and also better.
bool CvUnitAI::AI_guardCity(bool bLeave, bool bSearch, int iMaxPath, int iFlags)
{
	PROFILE_FUNC();

	// MOD - START - Immobile Defenders (Ungomma)
	// Barbarian forts *are* city defenders
	//FAssert(getDomainType() == DOMAIN_LAND);
	FAssert(getDomainType() == DOMAIN_LAND || getDomainType() == DOMAIN_IMMOBILE);
	// MOD - END - Immobile Defenders (Ungomma)
	FAssert(canDefend());

	CvPlot* pEndTurnPlot = NULL;
	CvPlot* pBestGuardPlot = NULL;


	CvPlot* pPlot = plot();
	CvCity* pCity = pPlot->getPlotCity();

	if (pCity != NULL && pCity->getOwnerINLINE() == getOwnerINLINE())
	{
		int iExtra; // additional defenders needed.
		if (bLeave && !pCity->AI_isDanger())
		{
			iExtra = -1;
		}
		else
		{
			iExtra = bSearch ? 0 : GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(pPlot, 2);
		}

		if (pPlot->plotCount(PUF_canDefendGroupHead, -1, -1, getOwnerINLINE(), NO_TEAM, AI_isCityAIType() ? PUF_isCityAIType : 0)
					< pCity->AI_neededDefenders() + 1 + iExtra) // +1 because this unit is being counted as a defender.
		{
			// don't bother searching. We're staying here.
			bSearch = false;
			pEndTurnPlot = plot();
			pBestGuardPlot = plot();
		}
	}

	if (bSearch)
	{
		int iBestValue = 0;

		int iLoop;
		for (CvCity* pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
		{
			if (AI_plotValid(pLoopCity->plot()))
			{
				// BBAI efficiency: check area for land units
				if( (getDomainType() == DOMAIN_LAND) && (pLoopCity->area() != area()) && !(getGroup()->canMoveAllTerrain()) )
					continue;

				//if (!pLoopCity->AI_isDefended((!AI_isCityAIType() ? pLoopCity->plot()->plotCount(PUF_canDefendGroupHead, -1, -1, getOwnerINLINE(), NO_TEAM, PUF_isNotCityAIType) : 0)))
				// K-Mod
				int iDefendersNeeded = pLoopCity->AI_neededDefenders();
				int iDefendersHave = pLoopCity->plot()->plotCount(PUF_canDefendGroupHead, -1, -1, getOwnerINLINE(), NO_TEAM, AI_isCityAIType() ? PUF_isCityAIType : 0);
				if (pCity == pLoopCity)
					iDefendersHave-=getGroup()->getNumUnits();
				if (iDefendersHave < iDefendersNeeded)
				// K-Mod end
				{
					if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
					{
						if ((GC.getGame().getGameTurn() - pLoopCity->getGameTurnAcquired() < 10) || GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_GUARD_CITY, getGroup()) < 2)
						{
							int iPathTurns;
							if (!atPlot(pLoopCity->plot()) && generatePath(pLoopCity->plot(), iFlags, true, &iPathTurns, iMaxPath))
							{
								if (iPathTurns <= iMaxPath)
								{
									int iValue = 1000 * (1 + iDefendersNeeded - iDefendersHave);
									iValue /= 1 + iPathTurns + iDefendersHave;
									if (iValue > iBestValue)
									{
										iBestValue = iValue;
										pEndTurnPlot = getPathEndTurnPlot();
										pBestGuardPlot = pLoopCity->plot();
										FAssert(!atPlot(pEndTurnPlot));
										if (iMaxPath == 1 || iBestValue >= 500)
											break; // we found a good city. No need to waste any more time looking.
									}
								}
							}
						}
					}
				}
			}
		}
	}
	if (pEndTurnPlot != NULL && pBestGuardPlot != NULL)
	{
		CvSelectionGroup* pOldGroup = getGroup();
		CvUnit* pEjectedUnit = getGroup()->AI_ejectBestDefender(pPlot);

		if (!pEjectedUnit)
		{
			FAssertMsg(false, "AI_ejectBestDefender failed to choose a candidate for AI_guardCity.");
			pEjectedUnit = this;
			if (getGroup()->getNumUnits() > 0)
				joinGroup(0);
		}

		FAssert(pEjectedUnit);

		// If the unit is not suited for defense, do not use MISSIONAI_GUARD_CITY.
		MissionAITypes eMissionAI = pEjectedUnit->noDefensiveBonus() ? NO_MISSIONAI : MISSIONAI_GUARD_CITY;
		if (atPlot(pBestGuardPlot))
		{
			pEjectedUnit->getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, eMissionAI, 0);
		}
		else
		{
			FAssert(bSearch);
			FAssert(!atPlot(pEndTurnPlot));
			pEjectedUnit->getGroup()->pushMission(MISSION_MOVE_TO, pEndTurnPlot->getX_INLINE(), pEndTurnPlot->getY_INLINE(), iFlags, false, false, eMissionAI, pBestGuardPlot);
		}

		if (pEjectedUnit->getGroup() == pOldGroup || pEjectedUnit == this)
			return true;
		else
			return false;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_guardCityAirlift()
{
	PROFILE_FUNC();

	CvCity* pCity;
	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	int iValue;
	int iBestValue;
	int iLoop;

	if (getGroup()->getNumUnits() > 1)
	{
		return false;
	}

	pCity = plot()->getPlotCity();

	if (pCity == NULL)
	{
		return false;
	}

	if (pCity->getMaxAirlift() == 0)
	{
		return false;
	}

	iBestValue = 0;
	pBestPlot = NULL;

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (pLoopCity != pCity)
		{
			if (canAirliftAt(pCity->plot(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()))
			{
				if (!(pLoopCity->AI_isDefended((!AI_isCityAIType()) ? pLoopCity->plot()->plotCount(PUF_canDefendGroupHead, -1, -1, getOwnerINLINE(), NO_TEAM, PUF_isNotCityAIType) : 0)))	// XXX check for other team's units?
				{
					iValue = pLoopCity->getPopulation();

					if (pLoopCity->AI_isDanger())
					{
						iValue *= 2;
					}

					if (iValue > iBestValue)
					{
						iBestValue = iValue;
						pBestPlot = pLoopCity->plot();
						FAssert(pLoopCity != pCity);
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_AIRLIFT, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}

// K-Mod.
// This function will use our naval unit to block the coast outside our cities.
bool CvUnitAI::AI_guardCoast(bool bPrimaryOnly, int iFlags, int iMaxPath)
{
	PROFILE_FUNC();

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());

	CvPlot* pBestCityPlot = 0;
	CvPlot* pEndTurnPlot = 0;
	int iBestValue = 0;

	int iLoop;
	for (CvCity* pLoopCity = kOwner.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kOwner.nextCity(&iLoop))
	{
		if (!pLoopCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()) || (bPrimaryOnly && !kOwner.AI_isPrimaryArea(pLoopCity->area())))
			continue;

		int iCoastPlots = 0;

		for (DirectionTypes i = (DirectionTypes)0; i < NUM_DIRECTION_TYPES; i=(DirectionTypes)(i+1))
		{
			CvPlot* pAdjacentPlot = plotDirection(pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), i);

			if (pAdjacentPlot && pAdjacentPlot->isWater() && pAdjacentPlot->area()->getNumTiles() >= GC.getMIN_WATER_SIZE_FOR_OCEAN())
				iCoastPlots++;
		}

		int iBaseValue = iCoastPlots > 0
			? 1000 * pLoopCity->AI_neededDefenders() / (iCoastPlots + 3) // arbitrary units (AI_cityValue is a bit slower)
			: 0;

		iBaseValue /= kOwner.AI_isLandWar(pLoopCity->area()) ? 2 : 1;

		if (iBaseValue <= iBestValue)
			continue;

		iBaseValue *= 4;
		iBaseValue /= 4 + kOwner.AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_GUARD_COAST, getGroup(), 1);

		if (iBaseValue <= iBestValue)
			continue;

		for (DirectionTypes i = (DirectionTypes)0; i < NUM_DIRECTION_TYPES; i=(DirectionTypes)(i+1))
		{
			CvPlot* pAdjacentPlot = plotDirection(pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), i);

			if (!pAdjacentPlot || !pAdjacentPlot->isWater() || pAdjacentPlot->area()->getNumTiles() < GC.getMIN_WATER_SIZE_FOR_OCEAN() || pAdjacentPlot->getTeam() != getTeam())
				continue;

			int iValue = iBaseValue;

			iValue *= 2;
			iValue /= pAdjacentPlot->getBonusType(getTeam()) == NO_BONUS ? 3 : 2;
			iValue *= 3;
			iValue /= std::max(3, (atPlot(pAdjacentPlot) ? 1-getGroup()->getNumUnits() : 1)+pAdjacentPlot->plotCount(PUF_isMissionAIType, MISSIONAI_GUARD_COAST, -1, getOwnerINLINE()));

			int iPathTurns;
			if (iValue > iBestValue && generatePath(pAdjacentPlot, iFlags, true, &iPathTurns, iMaxPath))
			{
				iValue *= 4;
				iValue /= 3 + iPathTurns;

				if (iValue > iBestValue)
				{
					iBestValue = iValue;
					pBestCityPlot = pLoopCity->plot();
					pEndTurnPlot = getPathEndTurnPlot();
				}
			}
		}
	}

	if (pEndTurnPlot)
	{
		if (atPlot(pEndTurnPlot))
		{
			getGroup()->pushMission(canSeaPatrol(pEndTurnPlot) ? MISSION_SEAPATROL : MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GUARD_COAST, pBestCityPlot);
		}
		else
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pEndTurnPlot->getX_INLINE(), pEndTurnPlot->getY_INLINE(), iFlags, false, false, MISSIONAI_GUARD_COAST, pBestCityPlot);
		}
		return true;
	}

	return false;
}
// K-Mod end


// Returns true if a mission was pushed...
bool CvUnitAI::AI_guardBonus(int iMinValue)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestGuardPlot;
	//ImprovementTypes eImprovement; // K-Mod made this obsolete
	BonusTypes eNonObsoleteBonus;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iI;

	iBestValue = 0;
	pBestPlot = NULL;
	pBestGuardPlot = NULL;

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot))
		{
			if (pLoopPlot->getOwnerINLINE() == getOwnerINLINE())
			{
				eNonObsoleteBonus = pLoopPlot->getNonObsoleteBonusType(getTeam(), true);

				//if (eNonObsoleteBonus != NO_BONUS)
				if (eNonObsoleteBonus != NO_BONUS && pLoopPlot->isValidDomainForAction(*this)) // K-Mod. (boats shouldn't defend forts!)
				{
					//iValue = GET_PLAYER(getOwnerINLINE()).AI_bonusVal(eNonObsoleteBonus);
					iValue = GET_PLAYER(getOwnerINLINE()).AI_bonusVal(eNonObsoleteBonus, 0); // K-Mod

					iValue += std::max(0, 200 * GC.getBonusInfo(eNonObsoleteBonus).getAIObjective());

					if (pLoopPlot->getPlotGroupConnectedBonus(getOwnerINLINE(), eNonObsoleteBonus) == 1)
					{
						iValue *= 2;
					}

					if (iValue > iMinValue)
					{
						if (!(pLoopPlot->isVisibleEnemyUnit(this)))
						{
							//if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_GUARD_BONUS, getGroup()) == 0)
							// K-Mod
							iValue *= 2;
							iValue /= 2 + GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_GUARD_BONUS, getGroup());
							if (iValue > iMinValue)
							// K-Mod end
							{
								if (generatePath(pLoopPlot, 0, true, &iPathTurns))
								{
									iValue *= 1000;

									iValue /= iPathTurns + 4; // was +1

									if (iValue > iBestValue)
									{
										iBestValue = iValue;
										pBestPlot = getPathEndTurnPlot();
										pBestGuardPlot = pLoopPlot;
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestGuardPlot != NULL))
	{
		if (atPlot(pBestGuardPlot))
		{
			//getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GUARD_BONUS, pBestGuardPlot);
			getGroup()->pushMission(canSeaPatrol(pBestGuardPlot) ? MISSION_SEAPATROL : (isFortifyable() ? MISSION_FORTIFY : MISSION_SKIP), -1, -1, 0, false, false, MISSIONAI_GUARD_BONUS, pBestGuardPlot); // K-Mod
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_GUARD_BONUS, pBestGuardPlot);
			return true;
		}
	}

	return false;
}

int CvUnitAI::AI_getPlotDefendersNeeded(CvPlot* pPlot, int iExtra)
{
	int iNeeded = iExtra;
	BonusTypes eNonObsoleteBonus = pPlot->getNonObsoleteBonusType(getTeam());
	if (eNonObsoleteBonus != NO_BONUS)
	{
		iNeeded += (GET_PLAYER(getOwnerINLINE()).AI_bonusVal(eNonObsoleteBonus, 1) + 10) / 19;
	}

	int iDefense = pPlot->defenseModifier(getTeam(), true);

	iNeeded += (iDefense + 25) / 50;

	// MOD - START - RI - Fort Aid AI
	// aid-supplying strongpoints are force multipliers; garrison them when contested
	// (the quiet-interior gate below still zeroes this in peaceful territory)
	if (pPlot->AI_improvementAidStrengthEstimate(this) > 0)
	{
		iNeeded++;
	}
	// MOD - END - RI - Fort Aid AI

	if (iNeeded == 0)
	{
		return 0;
	}

	iNeeded += GET_PLAYER(getOwnerINLINE()).AI_getPlotAirbaseValue(pPlot) / 50;

	int iNumHostiles = 0;
	int iNumPlots = 0;

	int iRange = 2;
	for (int iX = -iRange; iX <= iRange; iX++)
	{
		for (int iY = -iRange; iY <= iRange; iY++)
		{
			CvPlot* pLoopPlot = plotXY(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iX, iY);
			if (pLoopPlot != NULL)
			{
				iNumHostiles += pLoopPlot->getNumVisibleEnemyDefenders(this);
				if ((pLoopPlot->getTeam() != getTeam()) || pLoopPlot->isCoastalLand())
				{
				    iNumPlots++;
                    if (isEnemy(pLoopPlot->getTeam()))
                    {
                        iNumPlots += 4;
                    }
				}
			}
		}
	}

	if ((iNumHostiles == 0) && (iNumPlots < 4))
	{
		if (iNeeded > 1)
		{
			iNeeded = 1;
		}
		else
		{
			iNeeded = 0;
		}
	}

	return iNeeded;
}

bool CvUnitAI::AI_guardFort(bool bSearch)
{
	PROFILE_FUNC();
	
	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		ImprovementTypes eImprovement = plot()->getImprovementType();
		if (eImprovement != NO_IMPROVEMENT)
		{
			if (GC.getImprovementInfo(eImprovement).isActsAsCity())
			{
				if (plot()->plotCount(PUF_isCityAIType, -1, -1, getOwnerINLINE()) <= AI_getPlotDefendersNeeded(plot(), 0))
				{
					getGroup()->pushMission(isFortifyable() ? MISSION_FORTIFY : MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GUARD_BONUS, plot());
					return true;
				}
			}
		}
	}
	
	if (!bSearch)
	{
		return false;
	}

	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;
	CvPlot* pBestGuardPlot = NULL;

	// MOD - START - Fort indexing
	CLLNode<XYCoords>* pFortNode = GC.getMapINLINE().headFortsNode();

	while (pFortNode != NULL)
	{
		CvPlot* pLoopPlot = GC.getMapINLINE().plotSorenINLINE(pFortNode->m_data.iX, pFortNode->m_data.iY);
		
		if (AI_plotValid(pLoopPlot) && !atPlot(pLoopPlot))
		{
			if (pLoopPlot->getOwnerINLINE() == getOwnerINLINE())
			{
				int iValue = AI_getPlotDefendersNeeded(pLoopPlot, 0);

				if (iValue > 0)
				{
					if (!(pLoopPlot->isVisibleEnemyUnit(this)))
					{
						if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_GUARD_BONUS, getGroup()) < iValue)
						{
							int iPathTurns;
							if (generatePath(pLoopPlot, 0, true, &iPathTurns))
							{
								iValue *= 1000;

								iValue /= (iPathTurns + 2);

								if (iValue > iBestValue)
								{
									iBestValue = iValue;
									pBestPlot = getPathEndTurnPlot();
									pBestGuardPlot = pLoopPlot;
								}
							}
						}
					}
				}
			}
		}
		pFortNode = GC.getMapINLINE().nextFortsNode(pFortNode);
	}
	// MOD - END - Fort indexing

	if ((pBestPlot != NULL) && (pBestGuardPlot != NULL))
	{
		if (atPlot(pBestGuardPlot))
		{
			getGroup()->pushMission(isFortifyable() ? MISSION_FORTIFY : MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GUARD_BONUS, pBestGuardPlot);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_GUARD_BONUS, pBestGuardPlot);
			return true;
		}
	}

	return false;
}
// Returns true if a mission was pushed...
bool CvUnitAI::AI_guardCitySite()
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestGuardPlot;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iI;

	iBestValue = 0;
	pBestPlot = NULL;
	pBestGuardPlot = NULL;

	// MOD - START - RI - Island Foothold AI
	bool bFootholdEnabled = (AI_ISLAND_FOOTHOLD_ENABLE > 0);
	int iStageThreshold = AI_FOOTHOLD_STAGE_THRESHOLD;
	// MOD - END - RI - Island Foothold AI

	for (iI = 0; iI < GET_PLAYER(getOwnerINLINE()).AI_getNumCitySites(); iI++)
	{
		pLoopPlot = GET_PLAYER(getOwnerINLINE()).AI_getCitySite(iI);

		// MOD - START - RI - Island Foothold AI
		// Stock allows a single guard per planned site (the test below was "== 0"). A barb-contested
		// foothold is garrisoned before its settler arrives, so it must be able to accumulate the
		// whole escort requirement - with a cap of one, staging would stall at a lone defender and
		// AI_isFootholdReady could never be satisfied. Ordinary sites keep the stock cap of one.
		
		int iMaxGuards = 1;
		if (bFootholdEnabled)
		{
			int iNeeded = GET_PLAYER(getOwnerINLINE()).AI_neededFootholdDefenders(pLoopPlot->area());
			if (iNeeded > iStageThreshold)
			{
				iMaxGuards = iNeeded;
			}
		}

		if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_GUARD_CITY, getGroup()) < iMaxGuards)
		// MOD - END - RI - Island Foothold AI
		{
			// K-Mod. I've switched the order of the following two if statements, for efficiency.
			iValue = pLoopPlot->getFoundValue(getOwnerINLINE());
			if (iValue > iBestValue)
			{
				if (generatePath(pLoopPlot, 0, true, &iPathTurns))
				{
					iBestValue = iValue;
					pBestPlot = getPathEndTurnPlot();
					pBestGuardPlot = pLoopPlot;
				}
			}
		}
	}
	
	if ((pBestPlot != NULL) && (pBestGuardPlot != NULL))
	{
		if (atPlot(pBestGuardPlot))
		{
			getGroup()->pushMission(isFortifyable() ? MISSION_FORTIFY : MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GUARD_CITY, pBestGuardPlot);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_GUARD_CITY, pBestGuardPlot);
			return true;
		}
	}

	return false;
}



// Returns true if a mission was pushed...
bool CvUnitAI::AI_guardSpy(int iRandomPercent)
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	CvPlot* pBestGuardPlot;
	int iValue;
	int iBestValue;
	int iLoop;

	iBestValue = 0;
	pBestPlot = NULL;
	pBestGuardPlot = NULL;

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (AI_plotValid(pLoopCity->plot()))
		{
			// if (!(pLoopCity->plot()->isVisibleEnemyUnit(this))) // disabled by K-Mod. This isn't required for spies...
			{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      08/19/09                                jdog5000      */
/*                                                                                              */
/* Unit AI, Efficiency                                                                          */
/************************************************************************************************/
				// BBAI efficiency: check area for land units
				if( (getDomainType() == DOMAIN_LAND) && (pLoopCity->area() != area()) && !(getGroup()->canMoveAllTerrain()) )
				{
					continue;
				}

				iValue = 0;

				if( GET_PLAYER(getOwnerINLINE()).AI_isDoVictoryStrategy(AI_VICTORY_SPACE4) )
				{
					if( pLoopCity->isCapital() )
					{
						iValue += 30;
					}
					else if( pLoopCity->isProductionProject() )
					{
						iValue += 5;
					}
				}

				if( GET_PLAYER(getOwnerINLINE()).AI_isDoVictoryStrategy(AI_VICTORY_CULTURE3) )
				{
					if( pLoopCity->getCultureLevel() >= (GC.getNumCultureLevelInfos() - 2))
					{
						iValue += 10;
					}
				}
				
				if (pLoopCity->isProductionUnit())
				{
					if (isLimitedUnitClass((UnitClassTypes)(GC.getUnitInfo(pLoopCity->getProductionUnit()).getUnitClassType())))
					{
						iValue += 4;
					}
				}
				else if (pLoopCity->isProductionBuilding())
				{
					if (isLimitedWonderClass((BuildingClassTypes)(GC.getBuildingInfo(pLoopCity->getProductionBuilding()).getBuildingClassType())))
					{
						iValue += 5;
					}
				}
				else if (pLoopCity->isProductionProject())
				{
					if (isLimitedProject(pLoopCity->getProductionProject()))
					{
						iValue += 6;
					}
				}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

				if (iValue > 0)
				{
					if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_GUARD_SPY, getGroup()) == 0)
					{
						int iPathTurns;
						if (generatePath(pLoopCity->plot(), 0, true, &iPathTurns))
						{
							iValue *= 100 + GC.getGameINLINE().getSorenRandNum(iRandomPercent, "AI Guard Spy");
							//iValue /= 100;
							iValue /= iPathTurns + 1;

							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = getPathEndTurnPlot();
								pBestGuardPlot = pLoopCity->plot();
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestGuardPlot != NULL))
	{
		if (atPlot(pBestGuardPlot))
		{
			getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_GUARD_SPY, pBestGuardPlot);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_GUARD_SPY, pBestGuardPlot);
			return true;
		}
	}

	return false;
}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      10/25/09                                jdog5000      */
/*                                                                                              */
/* Espionage AI                                                                                 */
/************************************************************************************************/					
/*
// Never used BTS functions ... 

// Returns true if a mission was pushed...
bool CvUnitAI::AI_destroySpy()
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	CvCity* pBestCity;
	CvPlot* pBestPlot;
	int iValue;
	int iBestValue;
	int iLoop;
	int iI;

	iBestValue = 0;
	pBestPlot = NULL;
	pBestCity = NULL;

	for (iI = 0; iI < MAX_CIV_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).isAlive())
		{
			if (GET_PLAYER((PlayerTypes)iI).getTeam() != getTeam())
			{
				if (GET_PLAYER(getOwnerINLINE()).AI_getAttitude((PlayerTypes)iI) <= ATTITUDE_ANNOYED)
				{
					for (pLoopCity = GET_PLAYER((PlayerTypes)iI).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER((PlayerTypes)iI).nextCity(&iLoop))
					{
						if (AI_plotValid(pLoopCity->plot()))
						{
							if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_ATTACK_SPY, getGroup()) == 0)
							{
								if (generatePath(pLoopCity->plot(), 0, true))
								{
									iValue = (pLoopCity->getPopulation() * 2);

									iValue += pLoopCity->getYieldRate(YIELD_PRODUCTION);

									if (atPlot(pLoopCity->plot()))
									{
										iValue *= 4;
										iValue /= 3;
									}

									if (iValue > iBestValue)
									{
										iBestValue = iValue;
										pBestPlot = getPathEndTurnPlot();
										pBestCity = pLoopCity;
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestCity != NULL))
	{
		if (atPlot(pBestCity->plot()))
		{
			if (canDestroy(pBestCity->plot()))
			{
				if (pBestCity->getProduction() > ((pBestCity->getProductionNeeded() * 2) / 3))
				{
					if (pBestCity->isProductionUnit())
					{
						if (isLimitedUnitClass((UnitClassTypes)(GC.getUnitInfo(pBestCity->getProductionUnit()).getUnitClassType())))
						{
							getGroup()->pushMission(MISSION_DESTROY);
							return true;
						}
					}
					else if (pBestCity->isProductionBuilding())
					{
						if (isLimitedWonderClass((BuildingClassTypes)(GC.getBuildingInfo(pBestCity->getProductionBuilding()).getBuildingClassType())))
						{
							getGroup()->pushMission(MISSION_DESTROY);
							return true;
						}
					}
					else if (pBestCity->isProductionProject())
					{
						if (isLimitedProject(pBestCity->getProductionProject()))
						{
							getGroup()->pushMission(MISSION_DESTROY);
							return true;
						}
					}
				}
			}

			getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_ATTACK_SPY, pBestCity->plot());
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_ATTACK_SPY, pBestCity->plot());
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_sabotageSpy()
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestSabotagePlot;
	bool abPlayerAngry[MAX_PLAYERS];
	ImprovementTypes eImprovement;
	BonusTypes eNonObsoleteBonus;
	int iValue;
	int iBestValue;
	int iI;

	for (iI = 0; iI < MAX_PLAYERS; iI++)
	{
		abPlayerAngry[iI] = false;

		if (GET_PLAYER((PlayerTypes)iI).isAlive())
		{
			if (GET_PLAYER((PlayerTypes)iI).getTeam() != getTeam())
			{
				if (GET_PLAYER(getOwnerINLINE()).AI_getAttitude((PlayerTypes)iI) <= ATTITUDE_ANNOYED)
				{
					abPlayerAngry[iI] = true;
				}
			}
		}
	}

	iBestValue = 0;
	pBestPlot = NULL;
	pBestSabotagePlot = NULL;

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot))
		{
			if (pLoopPlot->isOwned())
			{
				if (pLoopPlot->getTeam() != getTeam())
				{
					if (abPlayerAngry[pLoopPlot->getOwnerINLINE()])
					{
						eNonObsoleteBonus = pLoopPlot->getNonObsoleteBonusType(pLoopPlot->getTeam());

						if (eNonObsoleteBonus != NO_BONUS)
						{
							eImprovement = pLoopPlot->getImprovementType();

							if ((eImprovement != NO_IMPROVEMENT) && GC.getImprovementInfo(eImprovement).isImprovementBonusTrade(eNonObsoleteBonus))
							{
								if (canSabotage(pLoopPlot))
								{
									iValue = GET_PLAYER(pLoopPlot->getOwnerINLINE()).AI_bonusVal(eNonObsoleteBonus);

									if (pLoopPlot->isConnectedToCapital() && (pLoopPlot->getPlotGroupConnectedBonus(pLoopPlot->getOwnerINLINE(), eNonObsoleteBonus) == 1))
									{
										iValue *= 3;
									}

									if (iValue > 25)
									{
										if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_ATTACK_SPY, getGroup()) == 0)
										{
											if (generatePath(pLoopPlot, 0, true))
											{
												if (iValue > iBestValue)
												{
													iBestValue = iValue;
													pBestPlot = getPathEndTurnPlot();
													pBestSabotagePlot = pLoopPlot;
												}
											}
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestSabotagePlot != NULL))
	{
		if (atPlot(pBestSabotagePlot))
		{
			getGroup()->pushMission(MISSION_SABOTAGE);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_ATTACK_SPY, pBestSabotagePlot);
			return true;
		}
	}

	return false;
}


bool CvUnitAI::AI_pickupTargetSpy()
{
	PROFILE_FUNC();

	CvCity* pCity;
	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	CvPlot* pBestPickupPlot;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iLoop;

	pCity = plot()->getPlotCity();

	if (pCity != NULL)
	{
		if (pCity->getOwnerINLINE() == getOwnerINLINE())
		{
			if (pCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
			{
				getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_ATTACK_SPY, pCity->plot());
				return true;
			}
		}
	}

	iBestValue = MAX_INT;
	pBestPlot = NULL;
	pBestPickupPlot = NULL;

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (AI_plotValid(pLoopCity->plot()))
		{
			if (pLoopCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
			{
				if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
				{
					if (!atPlot(pLoopCity->plot()) && generatePath(pLoopCity->plot(), 0, true, &iPathTurns))
					{
						iValue = iPathTurns;

						if (iValue < iBestValue)
						{
							iBestValue = iValue;
							pBestPlot = getPathEndTurnPlot();
							pBestPickupPlot = pLoopCity->plot();
							FAssert(!atPlot(pBestPlot));
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestPickupPlot != NULL))
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_ATTACK_SPY, pBestPickupPlot);
		return true;
	}

	return false;
}
*/
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/


// Returns true if a mission was pushed...
bool CvUnitAI::AI_chokeDefend()
{
	CvCity* pCity;
	int iPlotDanger;

	FAssert(AI_isCityAIType());

	// XXX what about amphib invasions?

	pCity = plot()->getPlotCity();

	if (pCity != NULL)
	{
		if (pCity->getOwnerINLINE() == getOwnerINLINE())
		{
			if (pCity->AI_neededDefenders() > 1)
			{
				if (pCity->AI_isDefended(pCity->plot()->plotCount(PUF_canDefendGroupHead, -1, -1, getOwnerINLINE(), NO_TEAM, PUF_isNotCityAIType)))
				{
					iPlotDanger = GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 3);

					if (iPlotDanger <= 4)
					{
						//if (AI_anyAttack(1, 65, 0, std::max(0, (iPlotDanger - 1))))
						if (AI_anyAttack(1, 65, 0, iPlotDanger > 1 ? 2 : 0)) // K-Mod
						{
							return true;
						}
					}
				}
			}
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_heal(int iDamagePercent, int iMaxPath)
{
	PROFILE_FUNC();

	CLLNode<IDInfo>* pEntityNode;
	std::vector<CvUnit*> aeDamagedUnits;
	CvSelectionGroup* pGroup;
	CvUnit* pLoopUnit;
	int iTotalDamage;
	int iTotalHitpoints;
	int iHurtUnitCount;
	bool bRetreat;
	
	if (plot()->getFeatureType() != NO_FEATURE)
	{
		if (GC.getFeatureInfo(plot()->getFeatureType()).getTurnDamage() != 0)
		{
			// MOD - START - Feature Damage Immunity
			if (!getGroup()->isImmuneToDamageFromFeature(plot()->getFeatureType()))
			{
				//Pass through
				//(actively seeking a safe spot may result in unit getting stuck)
				return false;
			}
			// MOD - END - Feature Damage Immunity
		}
	}
	
	pGroup = getGroup();
	
	if (iDamagePercent == 0)
	{
	    iDamagePercent = 10;	    
	}	

	bRetreat = false;
	
    if (getGroup()->getNumUnits() == 1)
	{
	    if (getDamage() > 0)
        {
        	
            if (plot()->isCity() || (healTurns(plot()) == 1))
            {
                if (!(isAlwaysHeal()))
                {
                    getGroup()->pushMission(MISSION_HEAL, -1, -1, 0, false, false, MISSIONAI_HEAL);
                    return true;
                }
            }
        }
        return false;
	}
	
	iMaxPath = std::min(iMaxPath, 2);

	pEntityNode = getGroup()->headUnitNode();

    iTotalDamage = 0;
    iTotalHitpoints = 0;
    iHurtUnitCount = 0;
	while (pEntityNode != NULL)
	{
		pLoopUnit = ::getUnit(pEntityNode->m_data);
		FAssert(pLoopUnit != NULL);
		pEntityNode = pGroup->nextUnitNode(pEntityNode);

		int iDamageThreshold = (pLoopUnit->maxHitPoints() * iDamagePercent) / 100;

		if (NO_UNIT != getLeaderUnitType())
		{
			iDamageThreshold /= 2;
		}
		
		if (pLoopUnit->getDamage() > 0)
		{
		    iHurtUnitCount++;
		}
		iTotalDamage += pLoopUnit->getDamage();
		iTotalHitpoints += pLoopUnit->maxHitPoints();
		

		if (pLoopUnit->getDamage() > iDamageThreshold)
		{
			bRetreat = true;

			if (!(pLoopUnit->hasMoved()))
			{
				if (!(pLoopUnit->isAlwaysHeal()))
				{
					if (pLoopUnit->healTurns(pLoopUnit->plot()) <= iMaxPath)
					{
					    aeDamagedUnits.push_back(pLoopUnit);
					}
				}
			}
		}
	}
	if (iHurtUnitCount == 0)
	{
	    return false;
	}
	
	bool bPushedMission = false;
    if (plot()->isCity() && (plot()->getOwnerINLINE() == getOwnerINLINE()))
	{
		FAssertMsg(((int) aeDamagedUnits.size()) <= iHurtUnitCount, "damaged units array is larger than our hurt unit count");

		for (unsigned int iI = 0; iI < aeDamagedUnits.size(); iI++)
		{
			CvUnit* pUnitToHeal = aeDamagedUnits[iI];
			if (pGroup->getNumUnits() > 2)
			{
				pUnitToHeal->joinGroup(NULL);
			}
			pUnitToHeal->getGroup()->pushMission(MISSION_HEAL, -1, -1, 0, false, false, MISSIONAI_HEAL);

			// note, removing the head unit from a group will force the group to be completely split if non-human
			if (pUnitToHeal == this)
			{
				bPushedMission = true;
			}

			iHurtUnitCount--;
		}
	}
	
	if ((iHurtUnitCount * 2) > pGroup->getNumUnits())
	{
		FAssertMsg(pGroup->getNumUnits() > 0, "group now has zero units");
	
	    if (AI_moveIntoCity(2))
		{
			return true;
		}
		else if (healRate(plot()) > 10)
	    {
            pGroup->pushMission(MISSION_HEAL, -1, -1, 0, false, false, MISSIONAI_HEAL);
            return true;
	    }
	}
	
	return bPushedMission;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_afterAttack()
{
	if (!isMadeAttack())
	{
		return false;
	}
	
	if (!canFight())
	{
		return false;
	}

	if (isBlitz())
	{
		return false;
	}

	// K-Mod. Large groups may still have important stuff to do!
	if (getGroup()->getNumUnits() > 2)
		return false;
	// K-Mod end

	if (getDomainType() == DOMAIN_LAND)
	{
		if (AI_guardCity(false, true, 1))
		{
			return true;
		}

		// K-Mod. We might be able to capture an undefended city, or at least a worker. (think paratrooper)
		// (note: it's also possible that we are asking our group partner to attack something.)
		// (also, note that AI_anyAttack will favour undefended cities over workers.)
		if (AI_anyAttack(1, 65))
		{
			return true;
		}
		// K-Mod end
	}

	if (AI_pillageRange(1))
	{
		return true;
	}

	if (AI_retreatToCity(false, false, 1))
	{
		return true;
	}

	if (AI_hide())
	{
		return true;
	}

	if (AI_goody(1))
	{
		return true;
	}

	if (AI_pillageRange(2))
	{
		return true;
	}

	if (AI_defend())
	{
		return true;
	}

	if (AI_safety())
	{
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_goldenAge()
{
	if (canGoldenAge(plot()))
	{
		getGroup()->pushMission(MISSION_GOLDEN_AGE);
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
// This function has been edited for K-Mod
// MOD - START - RI - Religion Rework
// How much a missionary of eReligion wants ePlayer's cities, in percent (0 = not at all): the weighting
// AI_spreadReligion has always used, shared with rallying the faithful so the two values compare.
int CvUnitAI::AI_religionSpreadPlayerPercent(ReligionTypes eReligion, PlayerTypes ePlayer) const
{
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	const CvPlayer& kLoopPlayer = GET_PLAYER(ePlayer);
	const int iI = ePlayer;
	bool bCultureVictory = kOwner.AI_isDoVictoryStrategy(AI_VICTORY_CULTURE2);
	bool bHasHolyCity = GET_TEAM(getTeam()).hasHolyCity(eReligion);
	CvCity* pReligionHolyCity = GC.getGameINLINE().getHolyCity(eReligion);
	bool bOwnShrine = (pReligionHolyCity != NULL && pReligionHolyCity->getOwnerINLINE() == getOwnerINLINE() && pReligionHolyCity->hasShrine(eReligion));
	bool bForeignSpreadWorthwhile = (eReligion == kOwner.getStateReligion()) ? bHasHolyCity : bOwnShrine;
	// MOD - START - RI - Religion Rework: while we await our favourite, our own cities only - and nothing once it is in reach
	if (kOwner.AI_isAwaitingFavouriteReligion() && (ePlayer != getOwnerINLINE() || kOwner.AI_isFavouriteReligionWithinReach()))
	{
		return 0;
	}
	// MOD - END - RI - Religion Rework

	int iPlayerMultiplierPercent = 0;

	if (kLoopPlayer.getTeam() != getTeam() && canEnterTerritory(kLoopPlayer.getTeam()))
	{
		//if (bHasHolyCity)
		if (bForeignSpreadWorthwhile) // MOD - RI - Religion Rework
		{
			iPlayerMultiplierPercent = 100;
			if (!bCultureVictory || (eReligion == kOwner.getStateReligion()))
			{
				if (kLoopPlayer.getStateReligion() == NO_RELIGION)
				{
					if (0 == (kLoopPlayer.getNonStateReligionHappiness()))
					{
						iPlayerMultiplierPercent += 600;
					}
				}
				else if (kLoopPlayer.getStateReligion() == eReligion)
				{
					iPlayerMultiplierPercent += 300;
				}
				else
				{
					if (kLoopPlayer.hasHolyCity(kLoopPlayer.getStateReligion()))
					{
						iPlayerMultiplierPercent += 50;
					}
					else
					{
						iPlayerMultiplierPercent += 300;
					}
				}
				
				int iReligionCount = kLoopPlayer.countTotalHasReligion();
				//int iCityCount = kOwner.getNumCities();
				int iCityCount = kLoopPlayer.getNumCities(); // K-Mod!
				//magic formula to produce normalized adjustment factor based on religious infusion
				int iAdjustment = (100 * (iCityCount + 1));
				iAdjustment /= ((iCityCount + 1) + iReligionCount);
				iAdjustment = (((iAdjustment - 25) * 4) / 3);
				
				iAdjustment = std::max(10, iAdjustment);
				
				iPlayerMultiplierPercent *= iAdjustment;
				iPlayerMultiplierPercent /= 100;
			}
		}
	}
	else if (iI == getOwnerINLINE())
	{
		iPlayerMultiplierPercent = (bCultureVictory ? 1600 : 400) + (kOwner.getStateReligion() == eReligion ? 100 : 0);
	}
	else if (bHasHolyCity && kLoopPlayer.getTeam() == getTeam())
	{
		iPlayerMultiplierPercent = kLoopPlayer.getStateReligion() == eReligion ? 600 : 300;
	}

	return iPlayerMultiplierPercent;
}

// The share of a conversion's worth (percent) that rallying eReligion in pCity protects or adds, from the gap
// between its temporary Zeal / Devotion and the rally level - so a boost still running is worth little.
int CvUnitAI::AI_rallyGainPercent(const CvCity* pCity, ReligionTypes eReligion) const
{
	const int iCap = GC.getCachedINT(GD_RELIGION_RALLY_PERCENT);
	const int iZealGap = std::max(0, iCap - pCity->getReligionZealChange(eReligion));
	const int iDevotionGap = std::max(0, iCap - pCity->getReligionDevotionChange(eReligion));
	if (iZealGap == 0 && iDevotionGap == 0)
	{
		return 0;
	}
	const CvPlayer& kCityOwner = GET_PLAYER(pCity->getOwnerINLINE());
	int iGain = 0;

	// A dent: the faith may lapse before the dent fades on its own (about trainPercent / decay turns),
	// or - while an inquisition is under way here - fall to the next attempt.
	bool bDented = (pCity->getReligionDevotionDent(eReligion) > 0);
	if (bDented)
	{
		int iHorizon = GC.getGameSpeedInfo(GC.getGameINLINE().getGameSpeedType()).getTrainPercent() / std::max(1, GC.getCachedINT(GD_RELIGION_TEMP_DECAY_PERCENT));
		int iLoss = pCity->getReligionApostasyChance(eReligion) * iHorizon / 100;
		ReligionTypes eOwnerState = kCityOwner.getStateReligion();
		if (pCity->getPersecutionAngerTimer() > 0 && eOwnerState != NO_RELIGION && eOwnerState != eReligion)
		{
			int iStrength = kCityOwner.getReligionProjectedZeal(eOwnerState) * GC.getCachedINT(GD_RELIGION_INQUISITOR_ZEAL_PERCENT) / 100;
			iLoss += iStrength * 100 / std::max(1, iStrength + pCity->getReligionDevotion(eReligion));
		}
		iGain += std::min(100, iLoss);
	}

	if (pCity->getOwnerINLINE() == getOwnerINLINE())
	{
		// Zeal unhappiness: our State religion's Zeal quiets the minorities; a minority's Zeal stirs them
		std::vector<int> aiZeal(GC.getNumReligionInfos(), 0);
		aiZeal[eReligion] = iZealGap;
		iGain += 30 * (pCity->getTotalReligionZealUnhappiness() - pCity->getTotalReligionZealUnhappiness(&aiZeal[0]));

		// our priests' Devotion pay
		for (int iSpecialist = 0; iSpecialist < GC.getNumSpecialistInfos(); iSpecialist++)
		{
			int iCount = pCity->getSpecialistCount((SpecialistTypes)iSpecialist) + pCity->getFreeSpecialistCount((SpecialistTypes)iSpecialist);
			if (iCount > 0)
			{
				iGain += 20 * iCount * (pCity->getDevotionSpecialistCommerce((SpecialistTypes)iSpecialist, COMMERCE_GOLD, iDevotionGap)
					- pCity->getDevotionSpecialistCommerce((SpecialistTypes)iSpecialist, COMMERCE_GOLD));
			}
		}

		// a Zeal threshold it would open (a monastery), not already built or under way
		for (int iClass = 0; iClass < GC.getNumBuildingClassInfos(); iClass++)
		{
			BuildingTypes eLoopBuilding = (BuildingTypes)GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(iClass);
			if (eLoopBuilding == NO_BUILDING || pCity->getNumBuilding(eLoopBuilding) > 0 || pCity->getProductionBuilding() == eLoopBuilding)
			{
				continue;
			}
			const CvBuildingInfo& kLoopBuilding = GC.getBuildingInfo(eLoopBuilding);
			int iRequired = kLoopBuilding.getPrereqLocalReligionZeal();
			if (iRequired > 0 && kLoopBuilding.getReligionForStats() == eReligion && pCity->getReligionZeal(eReligion) < iRequired
				&& pCity->getReligionZealWith(eReligion, iZealGap) >= iRequired && pCity->canConstruct(eLoopBuilding, false, true))
			{
				iGain += 100;
				break;
			}
		}
	}

	// the holy city first - once its boost has faded to half, or a dent appears
	if (iGain > 0 && pCity->isHolyCity(eReligion) && (bDented || iZealGap * 2 >= iCap))
	{
		iGain *= 2;
	}

	return std::max(0, iGain);
}

// Rally where it is worth more than bValue's best conversion. Values share AI_spreadReligion's scale:
// (16 + 4 x population) x player weighting x share of a conversion's worth x 1000 / (path turns + 2).
bool CvUnitAI::AI_rallyFaithful(bool bDryRun, int* piBestValue)
{
	PROFILE_FUNC();

	if (piBestValue != NULL)
	{
		*piBestValue = 0;
	}
	ReligionTypes eReligion = getRallyReligion();
	if (eReligion == NO_RELIGION)
	{
		return false;
	}

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	CvCity* pHolyCity = GC.getGameINLINE().getHolyCity(eReligion);
	bool bAbroad = (pHolyCity != NULL && pHolyCity->getOwnerINLINE() == getOwnerINLINE());

	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;
	CvPlot* pBestRallyPlot = NULL;
	for (int iI = 0; iI < MAX_PLAYERS; iI++)
	{
		const CvPlayer& kLoopPlayer = GET_PLAYER((PlayerTypes)iI);
		if (!kLoopPlayer.isAlive() || (iI != getOwnerINLINE() && !bAbroad))
		{
			continue;
		}
		int iPlayerPercent = AI_religionSpreadPlayerPercent(eReligion, (PlayerTypes)iI);
		if (iPlayerPercent <= 0)
		{
			continue;
		}
		int iLoop;
		for (CvCity* pLoopCity = kLoopPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kLoopPlayer.nextCity(&iLoop))
		{
			if (!AI_plotValid(pLoopCity->plot()) || pLoopCity->area() != area() || !canRallyFaithful(pLoopCity->plot())
				|| pLoopCity->plot()->isVisibleEnemyUnit(this) || kOwner.AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_SPREAD, getGroup()) > 0)
			{
				continue;
			}
			int iGain = AI_rallyGainPercent(pLoopCity, eReligion);
			int iPathTurns;
			if (iGain <= 0 || !generatePath(pLoopCity->plot(), MOVE_NO_ENEMY_TERRITORY, true, &iPathTurns))
			{
				continue;
			}
			int iValue = (16 + pLoopCity->getPopulation() * 4) * iPlayerPercent / 100 * iGain / 100;
			iValue *= 1000;
			iValue /= (iPathTurns + 2);
			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				pBestPlot = getPathEndTurnPlot();
				pBestRallyPlot = pLoopCity->plot();
			}
		}
	}

	if (piBestValue != NULL)
	{
		*piBestValue = iBestValue;
	}
	if (bDryRun || pBestPlot == NULL || pBestRallyPlot == NULL)
	{
		return false;
	}
	if (atPlot(pBestRallyPlot))
	{
		getGroup()->pushMission(MISSION_RALLY_FAITHFUL);
	}
	else
	{
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_NO_ENEMY_TERRITORY, false, false, MISSIONAI_SPREAD, pBestRallyPlot);
	}
	return true;
}
// MOD - END - RI - Religion Rework

bool CvUnitAI::AI_spreadReligion(int iMinValue)
{
	PROFILE_FUNC();

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE()); // K-Mod

	bool bCultureVictory = kOwner.AI_isDoVictoryStrategy(AI_VICTORY_CULTURE2);

	ReligionTypes eReligion = NO_RELIGION;

	if (kOwner.getStateReligion() != NO_RELIGION)
	{
		if (m_pUnitInfo->getReligionSpreads(kOwner.getStateReligion()) > 0)
		{
			eReligion = kOwner.getStateReligion();
		}
	}

	if (eReligion == NO_RELIGION)
	{
		for (int iI = 0; iI < GC.getNumReligionInfos(); iI++)
		{
			//if (bCultureVictory || GET_TEAM(getTeam()).hasHolyCity((ReligionTypes)iI))
			{
				if (m_pUnitInfo->getReligionSpreads((ReligionTypes)iI) > 0)
				{
					eReligion = ((ReligionTypes)iI);
					break;
				}
			}
		}
	}

	if (eReligion == NO_RELIGION)
	{
		return false;
	}

	bool bHasHolyCity = GET_TEAM(getTeam()).hasHolyCity(eReligion);
	bool bHasAnyHolyCity = bHasHolyCity;
	if (!bHasAnyHolyCity)
	{
		for (int iI = 0; !bHasAnyHolyCity && iI < GC.getNumReligionInfos(); iI++)
		{
			bHasAnyHolyCity = GET_TEAM(getTeam()).hasHolyCity((ReligionTypes)iI);
		}
	}

	// (foreign spread of a non-state religion only pays through its shrine's gold: see AI_religionSpreadPlayerPercent)

	int iBestValue = iMinValue; // MOD - RI - Religion Rework: a rally may be worth more
	CvPlot* pBestPlot = NULL;
	CvPlot* pBestSpreadPlot = NULL;

	// BBAI TODO: Could also use CvPlayerAI::AI_missionaryValue to determine which player to target ...
	for (int iI = 0; iI < MAX_PLAYERS; iI++)
	{
		const CvPlayer& kLoopPlayer = GET_PLAYER((PlayerTypes)iI);

		if (kLoopPlayer.isAlive())
		{
		    int iPlayerMultiplierPercent = AI_religionSpreadPlayerPercent(eReligion, (PlayerTypes)iI); // MOD - RI - Religion Rework: shared with rallying

			if (iPlayerMultiplierPercent > 0)
			{
				int iLoop;
				for (CvCity* pLoopCity = kLoopPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kLoopPlayer.nextCity(&iLoop))
				{
					if (AI_plotValid(pLoopCity->plot()) && pLoopCity->area() == area())
					{
						//if (canSpread(pLoopCity->plot(), eReligion))
						if (kOwner.AI_deduceCitySite(pLoopCity) && canSpread(pLoopCity->plot(), eReligion))
						{
							if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
							{
								if (kOwner.AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_SPREAD, getGroup()) == 0)
								{
									int iPathTurns;
									if (generatePath(pLoopCity->plot(), MOVE_NO_ENEMY_TERRITORY, true, &iPathTurns))
									{
										int iValue = 16 + pLoopCity->getPopulation() * 4; // was 7 +

										iValue *= iPlayerMultiplierPercent;
										iValue /= 100;
										
										// MOD - START - RI - Religion Rework
										/* BtS religion-count preference, replaced by the real chance of success
										int iCityReligionCount = pLoopCity->getReligionCount();
										int iReligionCountFactor = iCityReligionCount;

										if (kLoopPlayer.getTeam() == kOwner.getTeam())
										{
											// count cities with no religion the same as cities with 2 religions
											// prefer a city with exactly 1 religion already
											if (iCityReligionCount == 0)
											{
												iReligionCountFactor = 2;
											}
											else if (iCityReligionCount == 1)
											{
												iValue *= 2;
											}
										}
										else
										{
											// absolutely prefer cities with zero religions
											if (iCityReligionCount == 0)
											{
												iValue *= 2;
											}

											// not our city, so prefer the lowest number of religions (increment so no divide by zero)
											iReligionCountFactor++;
										}

										iValue /= iReligionCountFactor;
										*/
										int iSpreadChance = getSpreadReligionChance(eReligion, pLoopCity);
										iValue = (iSpreadChance < GC.getCachedINT(GD_RELIGION_AI_MISSIONARY_MIN_CHANCE)) ? 0 : iValue * iSpreadChance / 100;

										// Our team's cities: follow the city owner's religious civics.
										if (kLoopPlayer.getTeam() == kOwner.getTeam())
										{
											int iNonStateHappiness = kLoopPlayer.getNonStateReligionHappiness();
											if (eReligion == kLoopPlayer.getStateReligion())
											{
												// Single-religion civics: bring the state religion to cities held by another faith.
												if (iNonStateHappiness < 0 && pLoopCity->getReligionCount() > 0)
												{
													iValue *= 2;
												}
											}
											else if (iNonStateHappiness < 0)
											{
												iValue = 0; // an extra religion here costs happiness
											}
											else if (iNonStateHappiness > 0)
											{
												iValue *= 2; // Free Religion: every extra religion is worth happiness
											}
										}
										// MOD - END - RI - Religion Rework

										FAssert(iPathTurns > 0);
										
										bool bForceMove = false;
										if (isHuman())
										{
											//If human, prefer to spread to the player where automated from.
											if (plot()->getOwnerINLINE() == pLoopCity->getOwnerINLINE())
											{
												iValue *= 10;
												if (pLoopCity->isRevealed(getTeam(), false))
												{
													bForceMove = true;
												}
											}
										}

										iValue *= 1000;

										if (iPathTurns > 0)
											iValue /= (iPathTurns + 2);

										if (iValue > iBestValue)
										{
											iBestValue = iValue;
											pBestPlot = bForceMove ? pLoopCity->plot() : getPathEndTurnPlot();
											pBestSpreadPlot = pLoopCity->plot();
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestSpreadPlot != NULL))
	{
		if (atPlot(pBestSpreadPlot))
		{
			getGroup()->pushMission(MISSION_SPREAD, eReligion);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_NO_ENEMY_TERRITORY, false, false, MISSIONAI_SPREAD, pBestSpreadPlot);
			return true;
		}
	}

	return false;
}

// MOD - START - Inquisition
// Returns true if a mission was pushed...
// MOD - START - RI - Religion Rework: targets valued by CvPlayerAI::AI_inquisitionValue, the faith named
bool CvUnitAI::AI_removeReligion()
{
	PROFILE_FUNC();

	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	CvCity* pLoopCity;
	CvPlot* pBestPlot = NULL;
	CvPlot* pBestRemovePlot = NULL;
	ReligionTypes eBestReligion = NO_RELIGION;
	int iBestValue = 0;
	int iPathTurns;
	int iLoop;

	for (int iI = 0; iI < MAX_PLAYERS; iI++)
	{
		CvPlayer& kLoopPlayer = GET_PLAYER((PlayerTypes)iI);
		if (kLoopPlayer.isAlive() && (canEnterTerritory(kLoopPlayer.getTeam()) || getTeam() == kLoopPlayer.getTeam()))
		{
			for (pLoopCity = kLoopPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kLoopPlayer.nextCity(&iLoop))
			{
				if (!AI_plotValid(pLoopCity->plot()) || pLoopCity->plot()->isVisibleEnemyUnit(getOwnerINLINE()))
				{
					continue;
				}
				ReligionTypes eTarget = NO_RELIGION;
				int iCityValue = kOwner.AI_inquisitionCityValue(this, pLoopCity, &eTarget);
				if (iCityValue <= 0)
				{
					continue;
				}
				if (kOwner.AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_REMOVE_RELIGION, getGroup()) > 0)
				{
					continue;
				}
				if (!generatePath(pLoopCity->plot(), MOVE_NO_ENEMY_TERRITORY, true, &iPathTurns))
				{
					continue;
				}
				FAssert(iPathTurns > 0);
				int iValue = iCityValue * 1000 / (iPathTurns + 1);
				if (iValue > iBestValue)
				{
					iBestValue = iValue;
					pBestPlot = getPathEndTurnPlot();
					pBestRemovePlot = pLoopCity->plot();
					eBestReligion = eTarget;
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestRemovePlot != NULL))
	{
		if (atPlot(pBestRemovePlot))
		{
			getGroup()->pushMission(MISSION_REMOVE_RELIGION, eBestReligion);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_NO_ENEMY_TERRITORY, false, false, MISSIONAI_REMOVE_RELIGION, pBestRemovePlot);
			return true;
		}
	}

	return false;
}
// MOD - END - RI - Religion Rework
// MOD - END - Inquisition

// MOD - START - RI - Religion Rework
// A secular agitator: in one of our own cities, agitate against a religion or create one of its timed effect buildings
// (productivity; defend the motherland) - whichever is worth most after the journey.
bool CvUnitAI::AI_agitatorMove()
{
	PROFILE_FUNC();

	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	BuildingTypes eProduction = NO_BUILDING;
	BuildingTypes eDefence = NO_BUILDING;
	for (int iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		if (m_pUnitInfo->getBuildings(iI))
		{
			const CvBuildingInfo& kBuilding = GC.getBuildingInfo((BuildingTypes)iI);
			if (kBuilding.getWarWearinessModifier() < 0 || kBuilding.getConscriptAngerModifier() < 0)
			{
				eDefence = (BuildingTypes)iI;
			}
			else if (kBuilding.getYieldChange(YIELD_PRODUCTION) > 0)
			{
				eProduction = (BuildingTypes)iI;
			}
		}
	}

	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;
	CvPlot* pBestTargetPlot = NULL;
	ReligionTypes eBestReligion = NO_RELIGION;
	BuildingTypes eBestBuilding = NO_BUILDING;
	int iLoop;
	for (CvCity* pLoopCity = kOwner.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kOwner.nextCity(&iLoop))
	{
		CvPlot* pCityPlot = pLoopCity->plot();
		if (!AI_plotValid(pCityPlot) || pLoopCity->area() != area() || pCityPlot->isVisibleEnemyUnit(this)
			|| kOwner.AI_plotTargetMissionAIs(pCityPlot, MISSIONAI_REMOVE_RELIGION, getGroup()) > 0
			|| kOwner.AI_plotTargetMissionAIs(pCityPlot, MISSIONAI_CONSTRUCT, getGroup()) > 0)
		{
			continue;
		}

		ReligionTypes eTarget = NO_RELIGION;
		int iRemoveValue = kOwner.AI_inquisitionCityValue(this, pLoopCity, &eTarget);
		int iDefenceValue = (eDefence != NO_BUILDING && canConstruct(pCityPlot, eDefence)) ? kOwner.AI_agitationDefenceValue(pLoopCity, eDefence) : 0;
		int iProductionValue = (eProduction != NO_BUILDING && canConstruct(pCityPlot, eProduction)) ? kOwner.AI_agitationProductionValue(pLoopCity, eProduction) : 0;

		int iCityValue = 0;
		ReligionTypes eCityReligion = NO_RELIGION;
		BuildingTypes eCityBuilding = NO_BUILDING;
		if (iRemoveValue > iCityValue)
		{
			iCityValue = iRemoveValue;
			eCityReligion = eTarget;
		}
		if (iDefenceValue > iCityValue)
		{
			iCityValue = iDefenceValue;
			eCityReligion = NO_RELIGION;
			eCityBuilding = eDefence;
		}
		if (iProductionValue > iCityValue)
		{
			iCityValue = iProductionValue;
			eCityReligion = NO_RELIGION;
			eCityBuilding = eProduction;
		}

		int iPathTurns = 0;
		bool bPath = (iCityValue > 0 && generatePath(pCityPlot, MOVE_NO_ENEMY_TERRITORY, true, &iPathTurns));

		if (!bPath)
		{
			continue;
		}
		int iValue = iCityValue * 1000 / (iPathTurns + 1);
		if (iValue > iBestValue)
		{
			iBestValue = iValue;
			pBestPlot = getPathEndTurnPlot();
			pBestTargetPlot = pCityPlot;
			eBestReligion = eCityReligion;
			eBestBuilding = eCityBuilding;
		}
	}

	if (pBestPlot == NULL || pBestTargetPlot == NULL)
	{
		return false;
	}

	if (atPlot(pBestTargetPlot))
	{
		if (eBestBuilding != NO_BUILDING)
		{
			getGroup()->pushMission(MISSION_CONSTRUCT, eBestBuilding);
		}
		else
		{
			// an agitator has only its generic order (against the most zealous faith, which eBestReligion already is)
			getGroup()->pushMission(MISSION_REMOVE_RELIGION, NO_RELIGION);
		}
		return true;
	}

	FAssert(!atPlot(pBestPlot));
	getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_NO_ENEMY_TERRITORY, false, false,
		(eBestBuilding != NO_BUILDING) ? MISSIONAI_CONSTRUCT : MISSIONAI_REMOVE_RELIGION, pBestTargetPlot);
	return true;
}
// MOD - END - RI - Religion Rework

// K-Mod: I've basically rewritten this whole function.
// Returns true if a mission was pushed...
bool CvUnitAI::AI_spreadCorporation()
{
	PROFILE_FUNC();

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());

	CorporationTypes eCorporation = NO_CORPORATION;	

	for (int iI = 0; iI < GC.getNumCorporationInfos(); ++iI)
	{
		if (m_pUnitInfo->getCorporationSpreads((CorporationTypes)iI) > 0)
		{
			eCorporation = ((CorporationTypes)iI);
			break;
		}
	}

	//if (NO_CORPORATION == eCorporation)
	if (NO_CORPORATION == eCorporation || !kOwner.isActiveCorporation(eCorporation))
	{
		return false;
	}
	bool bHasHQ = GET_TEAM(getTeam()).hasHeadquarters(eCorporation);

	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;
	CvPlot* pBestSpreadPlot = NULL;

	// K-Mod
	// first, if we are already doing a spread mission, continue that.
	if (getGroup()->AI_getMissionAIType() == MISSIONAI_SPREAD_CORPORATION)
	{
		CvPlot* pMissionPlot = getGroup()->AI_getMissionAIPlot();
		if (pMissionPlot != NULL &&
			pMissionPlot->getPlotCity() != NULL &&
			canSpreadCorporation(pMissionPlot, eCorporation, true) && // don't check gold here
			!pMissionPlot->isVisibleEnemyUnit(this) &&
			generatePath(pMissionPlot, MOVE_NO_ENEMY_TERRITORY, true))
		{
			pBestPlot = getPathEndTurnPlot();
			pBestSpreadPlot = pMissionPlot;
		}
	}

	if (pBestSpreadPlot == NULL)
	{
		PlayerTypes eTargetPlayer = NO_PLAYER;

		if (isHuman())
			eTargetPlayer = plot()->isOwned() ? plot()->getOwnerINLINE() : getOwnerINLINE();

		if (eTargetPlayer == NO_PLAYER ||
			GET_PLAYER(eTargetPlayer).isNoCorporations() || GET_PLAYER(eTargetPlayer).isNoForeignCorporations() ||
			GET_PLAYER(eTargetPlayer).countCorporations(eCorporation, area()) >= area()->getCitiesPerPlayer(eTargetPlayer))
		{
			if (kOwner.AI_executiveValue(area(), eCorporation, &eTargetPlayer, true) <= 0)
				return false; // corp is not worth spreading in this region.
		}

		for (int iI = 0; iI < MAX_CIV_PLAYERS; iI++)
		{
			const CvPlayerAI& kLoopPlayer = GET_PLAYER((PlayerTypes)iI);
			if (kLoopPlayer.isAlive() && canEnterTerritory(kLoopPlayer.getTeam()) && area()->getCitiesPerPlayer((PlayerTypes)iI) > 0)
			{
				AttitudeTypes eAttitude = GET_TEAM(getTeam()).AI_getAttitude(kLoopPlayer.getTeam());
				if (iI == eTargetPlayer || getTeam() == kLoopPlayer.getTeam())
				{
					int iLoop;
					for (CvCity* pLoopCity = kLoopPlayer.firstCity(&iLoop); pLoopCity; pLoopCity = kLoopPlayer.nextCity(&iLoop))
					{
						if (AI_plotValid(pLoopCity->plot()) &&
							pLoopCity->getArea() == getArea() &&
							kOwner.AI_deduceCitySite(pLoopCity) &&
							canSpreadCorporation(pLoopCity->plot(), eCorporation) &&
							!pLoopCity->plot()->isVisibleEnemyUnit(this) &&
							kOwner.AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_SPREAD_CORPORATION, getGroup()) == 0)
						{
							int iPathTurns;
							if (generatePath(pLoopCity->plot(), MOVE_NO_ENEMY_TERRITORY, true, &iPathTurns))
							{
								int iValue = 0;
								iValue += bHasHQ ? 1000 : 0; // we should probably calculate the true HqValue, but I couldn't be bothered right now.
								if (pLoopCity->getTeam() == getTeam())
								{
									const CvPlayerAI& kCityOwner = GET_PLAYER(pLoopCity->getOwnerINLINE());
									iValue += kCityOwner.AI_corporationValue(eCorporation, pLoopCity);

									for (CorporationTypes i = (CorporationTypes)0; i < GC.getNumCorporationInfos(); i=(CorporationTypes)(i+1))
									{
										if (pLoopCity->isHasCorporation(i) && GC.getGameINLINE().isCompetingCorporation(i, eCorporation))
										{
											iValue -= kCityOwner.AI_corporationValue(i, pLoopCity) + (GET_TEAM(getTeam()).hasHeadquarters(i) ? 1100 : 100);
											// cf. iValue before AI_corporationValue is added.
										}
									}
								}
								if (iValue < 0)
									continue;

								iValue += 10 + pLoopCity->getPopulation() * 2; // bigger are expected to spread corps faster, I guess.

								if (iI == eTargetPlayer)
									iValue *= 2;

								iValue *= 1000;

								iValue /= (iPathTurns + 1);

								if (iValue > iBestValue)
								{
									iBestValue = iValue;
									pBestPlot = isHuman() ? pLoopCity->plot() : getPathEndTurnPlot();
									pBestSpreadPlot = pLoopCity->plot();
								}
							}
						}
					}
				}
			}
		}
	}
	// K-Mod end

	// (original code deleted)

	if (pBestPlot != NULL && pBestSpreadPlot != NULL)
	{
		if (atPlot(pBestSpreadPlot))
		{
			if (canSpreadCorporation(pBestSpreadPlot, eCorporation))
			{
				getGroup()->pushMission(MISSION_SPREAD_CORPORATION, eCorporation);
				return true;
			}
			//else
			else if (GET_PLAYER(getOwnerINLINE()).getGold() < spreadCorporationCost(eCorporation, pBestSpreadPlot->getPlotCity()))
			{
				// wait for more money
				getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_SPREAD_CORPORATION, pBestSpreadPlot);
				return true;
			}
			// FAssertMsg(false, "AI_spreadCorporation has taken us to a bogus pBestSpreadPlot");
			// this can happen from time to time. For example, when the player loses their only corp resources while the exec is en route.
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_NO_ENEMY_TERRITORY, false, false, MISSIONAI_SPREAD_CORPORATION, pBestSpreadPlot);
			return true;
		}
	}

	return false;
}

bool CvUnitAI::AI_spreadReligionAirlift()
{
	PROFILE_FUNC();

	CvPlot* pBestPlot;
	ReligionTypes eReligion;
	int iValue;
	int iBestValue;
	int iI;

	if (getGroup()->getNumUnits() > 1)
	{
		return false;
	}

	CvCity* pCity = plot()->getPlotCity();

	if (pCity == NULL)
	{
		return false;
	}

	if (pCity->getMaxAirlift() == 0)
	{
		return false;
	}

	//bool bCultureVictory = GET_PLAYER(getOwnerINLINE()).AI_isDoStrategy(AI_STRATEGY_CULTURE2);
	eReligion = NO_RELIGION;

	if (eReligion == NO_RELIGION)
	{
		if (GET_PLAYER(getOwnerINLINE()).getStateReligion() != NO_RELIGION)
		{
			if (m_pUnitInfo->getReligionSpreads(GET_PLAYER(getOwnerINLINE()).getStateReligion()) > 0)
			{
				eReligion = GET_PLAYER(getOwnerINLINE()).getStateReligion();
			}
		}
	}

	if (eReligion == NO_RELIGION)
	{
		for (iI = 0; iI < GC.getNumReligionInfos(); iI++)
		{
			//if (bCultureVictory || GET_TEAM(getTeam()).hasHolyCity((ReligionTypes)iI))
			{
				if (m_pUnitInfo->getReligionSpreads((ReligionTypes)iI) > 0)
				{
					eReligion = ((ReligionTypes)iI);
					break;
				}
			}
		}
	}

	if (eReligion == NO_RELIGION)
	{
		return false;
	}

	iBestValue = 0;
	pBestPlot = NULL;

	for (int iI = 0; iI < MAX_PLAYERS; iI++)
	{
		CvPlayer& kLoopPlayer = GET_PLAYER((PlayerTypes)iI);
		if (kLoopPlayer.isAlive() && (getTeam() == kLoopPlayer.getTeam()))
		{
			int iLoop;
			for (CvCity* pLoopCity = kLoopPlayer.firstCity(&iLoop); NULL != pLoopCity; pLoopCity = kLoopPlayer.nextCity(&iLoop))
			{
				if (canAirliftAt(pCity->plot(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()))
				{
					if (canSpread(pLoopCity->plot(), eReligion))
					{
						if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_SPREAD, getGroup()) == 0)
						{
/************************************************************************************************/
/* UNOFFICIAL_PATCH                       08/04/09                                jdog5000      */
/*                                                                                              */
/* Unit AI                                                                                      */
/************************************************************************************************/
							// Don't airlift where there's already one of our unit types (probably just airlifted)
							if( pLoopCity->plot()->plotCount(PUF_isUnitType, getUnitType(), -1, getOwnerINLINE()) > 0 )
							{
								continue;
							}
/************************************************************************************************/
/* UNOFFICIAL_PATCH                        END                                                  */
/************************************************************************************************/

							iValue = (7 + (pLoopCity->getPopulation() * 4));
							
							// MOD - START - RI - Religion Rework
							/* BtS religion-count preference, replaced by the real chance of success (as in AI_spreadReligion)
							int iCityReligionCount = pLoopCity->getReligionCount();
							int iReligionCountFactor = iCityReligionCount;

							// count cities with no religion the same as cities with 2 religions
							// prefer a city with exactly 1 religion already
							if (iCityReligionCount == 0)
							{
								iReligionCountFactor = 2;
							}
							else if (iCityReligionCount == 1)
							{
								iValue *= 2;
							}
							
							iValue /= iReligionCountFactor;
							*/
							int iSpreadChance = getSpreadReligionChance(eReligion, pLoopCity);
							iValue = (iSpreadChance < GC.getCachedINT(GD_RELIGION_AI_MISSIONARY_MIN_CHANCE)) ? 0 : iValue * iSpreadChance / 100;
							// MOD - END - RI - Religion Rework
							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = pLoopCity->plot();
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_AIRLIFT, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_SPREAD, pBestPlot);
		return true;
	}

	return false;	
}

bool CvUnitAI::AI_spreadCorporationAirlift()
{
	PROFILE_FUNC();
	
	if (getGroup()->getNumUnits() > 1)
	{
		return false;
	}

	CvCity* pCity = plot()->getPlotCity();

	if (pCity == NULL)
	{
		return false;
	}

	if (pCity->getMaxAirlift() == 0)
	{
		return false;
	}
	
	CorporationTypes eCorporation = NO_CORPORATION;	

	for (int iI = 0; iI < GC.getNumCorporationInfos(); ++iI)
	{
		if (m_pUnitInfo->getCorporationSpreads((CorporationTypes)iI) > 0)
		{
			eCorporation = ((CorporationTypes)iI);
			break;
		}
	}

	if (NO_CORPORATION == eCorporation)
	{
		return false;
	}

	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;

	for (int iI = 0; iI < MAX_PLAYERS; iI++)
	{
		CvPlayer& kLoopPlayer = GET_PLAYER((PlayerTypes)iI);
		if (kLoopPlayer.isAlive() && (getTeam() == kLoopPlayer.getTeam()))
		{
			int iLoop;
			for (CvCity* pLoopCity = kLoopPlayer.firstCity(&iLoop); NULL != pLoopCity; pLoopCity = kLoopPlayer.nextCity(&iLoop))
			{
				if (canAirliftAt(pCity->plot(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()))
				{
					if (canSpreadCorporation(pLoopCity->plot(), eCorporation))
					{
						if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_SPREAD_CORPORATION, getGroup()) == 0)
						{
/************************************************************************************************/
/* UNOFFICIAL_PATCH                       08/04/09                                jdog5000      */
/*                                                                                              */
/* Unit AI                                                                                      */
/************************************************************************************************/
							// Don't airlift where there's already one of our unit types (probably just airlifted)
							if( pLoopCity->plot()->plotCount(PUF_isUnitType, getUnitType(), -1, getOwnerINLINE()) > 0 )
							{
								continue;
							}
/************************************************************************************************/
/* UNOFFICIAL_PATCH                        END                                                  */
/************************************************************************************************/

							int iValue = (pLoopCity->getPopulation() * 4);

							if (pLoopCity->getOwnerINLINE() == getOwnerINLINE())
							{
								iValue *= 4;
							}
							else
							{
								iValue *= 3;
							}
							
							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = pLoopCity->plot();
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_AIRLIFT, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_SPREAD, pBestPlot);
		return true;
	}

	return false;	
}
	
// Returns true if a mission was pushed...
bool CvUnitAI::AI_discover(bool bThisTurnOnly, bool bFirstResearchOnly)
{
	TechTypes eDiscoverTech;
	bool bIsFirstTech;
	int iPercentWasted = 0;

	if (canDiscover(plot()))
	{
		eDiscoverTech = getDiscoveryTech();
		bIsFirstTech = (GET_PLAYER(getOwnerINLINE()).AI_isFirstTech(eDiscoverTech));

        if (bFirstResearchOnly && !bIsFirstTech)
        {
            return false;
        }

		iPercentWasted = (100 - ((getDiscoverResearch(eDiscoverTech) * 100) / getDiscoverResearch(NO_TECH)));
		FAssert(((iPercentWasted >= 0) && (iPercentWasted <= 100)));


        if (getDiscoverResearch(eDiscoverTech) >= GET_TEAM(getTeam()).getResearchLeft(eDiscoverTech))
        {
            if ((iPercentWasted < 51) && bFirstResearchOnly && bIsFirstTech)
            {
                getGroup()->pushMission(MISSION_DISCOVER);
                return true;
            }

            if (iPercentWasted < (bIsFirstTech ? 31 : 11))
            {
                //I need a good way to assess if the tech is actually valuable...
                //but don't have one.
                getGroup()->pushMission(MISSION_DISCOVER);
                return true;
            }
        }
        else if (bThisTurnOnly)
        {
            return false;
        }

        if (iPercentWasted <= 11)
        {
            if (GET_PLAYER(getOwnerINLINE()).getCurrentResearch() == eDiscoverTech)
            {
                getGroup()->pushMission(MISSION_DISCOVER);
                return true;
            }
        }
    }
	return false;
}

// Returns true if a mission was pushed...
bool CvUnitAI::AI_lead(std::vector<UnitAITypes>& aeUnitAITypes)
{
	PROFILE_FUNC();

	FAssertMsg(!isHuman(), "isHuman did not return false as expected");
	FAssertMsg(AI_getUnitAIType() != NO_UNITAI, "AI_getUnitAIType() is not expected to be equal with NO_UNITAI");
	FAssert(NO_PLAYER != getOwnerINLINE());

	CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());

	// MOD - START - Realism Great General Logic
	// The caller will be the judge of whether joining is warranted
	/*
	bool bNeedLeader = false;
	for (int iI = 0; iI < MAX_CIV_TEAMS; iI++)
	{
		CvTeamAI& kLoopTeam = GET_TEAM((TeamTypes)iI);
		if (isEnemy((TeamTypes)iI))
		{
			if (kLoopTeam.countNumUnitsByArea(area()) > 0)
			{
				bNeedLeader = true;
				break;
			}
		}
	}
	*/

	bool bNeedLeader = true;
	// MOD - END - Realism Great General Logic

	// MOD - START - RI - GG No Enemy Territory
	// A lone general must not march through enemy land to reach its target (the final step onto the target's plot is still allowed).
	// Barbarians are at war with everyone, so they keep the old flags.
	int iLeadFlags = MOVE_AVOID_ENEMY_WEIGHT_3;
	if (!kOwner.isBarbarian())
	{
		iLeadFlags |= MOVE_NO_ENEMY_TERRITORY;
	}
	// MOD - END - RI - GG No Enemy Territory

	CvUnit* pBestUnit = NULL;
	CvPlot* pBestPlot = NULL;

	// AI may use Warlords to create super-medic units
	CvUnit* pBestStrUnit = NULL;
	CvPlot* pBestStrPlot = NULL;

	CvUnit* pBestHealUnit = NULL;
	CvPlot* pBestHealPlot = NULL;

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      05/14/10                                jdog5000      */
/*                                                                                              */
/* Great People AI, Unit AI                                                                     */
/************************************************************************************************/
	if (bNeedLeader)
	{
		int iBestStrength = 0;
		int iBestHealing = 0;
		int iLoop;
		for (CvUnit* pLoopUnit = kOwner.firstUnit(&iLoop); pLoopUnit; pLoopUnit = kOwner.nextUnit(&iLoop))
		{
			bool bValid = isWorldUnitClass(pLoopUnit->getUnitClassType());

			if( !bValid )
			{
				for (uint iI = 0; iI < aeUnitAITypes.size(); iI++)
				{
					if (pLoopUnit->AI_getUnitAIType() == aeUnitAITypes[iI] || NO_UNITAI == aeUnitAITypes[iI])
					{
						bValid = true;
						break;
					}
				}
			}

			if( bValid )
			{
				if (canLead(pLoopUnit->plot(), pLoopUnit->getID()) > 0)
				{
					if (AI_plotValid(pLoopUnit->plot()))
					{
						if (!(pLoopUnit->plot()->isVisibleEnemyUnit(this)))
						{
							if( pLoopUnit->combatLimit() == 100 )
							{
								// MOD - START - RI - GG No Enemy Territory
								/*
								if (generatePath(pLoopUnit->plot(), MOVE_AVOID_ENEMY_WEIGHT_3, true))
								*/
								if (generatePath(pLoopUnit->plot(), iLeadFlags, true))
								// MOD - END - RI - GG No Enemy Territory
								{
									// pick the unit with the highest current strength
									int iCombatStrength = pLoopUnit->currCombatStr(NULL, NULL);

									iCombatStrength *= 30 + pLoopUnit->getExperience();
									iCombatStrength /= 30;

									if( GC.getUnitClassInfo(pLoopUnit->getUnitClassType()).getMaxGlobalInstances() > -1 )
									{
										iCombatStrength *= 1 + GC.getUnitClassInfo(pLoopUnit->getUnitClassType()).getMaxGlobalInstances();
										iCombatStrength /= std::max(1, GC.getUnitClassInfo(pLoopUnit->getUnitClassType()).getMaxGlobalInstances());
									}

									if (iCombatStrength > iBestStrength)
									{
										iBestStrength = iCombatStrength;
										pBestStrUnit = pLoopUnit;
										pBestStrPlot = getPathEndTurnPlot();
									}
									
									// or the unit with the best healing ability
									int iHealing = pLoopUnit->getSameTileHeal() + pLoopUnit->getAdjacentTileHeal();
									if (iHealing > iBestHealing)
									{
										iBestHealing = iHealing;
										pBestHealUnit = pLoopUnit;
										pBestHealPlot = getPathEndTurnPlot();
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if( AI_getBirthmark() % 3 == 0 && pBestHealUnit != NULL )
	{
		pBestPlot = pBestHealPlot;
		pBestUnit = pBestHealUnit;
	}
	else
	{
		pBestPlot = pBestStrPlot;
		pBestUnit = pBestStrUnit;
	}

	if (pBestPlot)
	{
		if (atPlot(pBestPlot) && pBestUnit)
		{
			if( gUnitLogLevel > 2 )
			{
				CvWString szString;
				getUnitAIString(szString, pBestUnit->AI_getUnitAIType());

				logBBAI("      Great general %d for %S chooses to lead %S with UNITAI %S", getID(), GET_PLAYER(getOwnerINLINE()).getCivilizationDescription(0), pBestUnit->getName(0).GetCString(), szString.GetCString());
			}
			getGroup()->pushMission(MISSION_LEAD, pBestUnit->getID());
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			// MOD - START - RI - GG No Enemy Territory
			/*
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_AVOID_ENEMY_WEIGHT_3);
			*/
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), iLeadFlags);
			// MOD - END - RI - GG No Enemy Territory
			return true;
		}
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

	return false;
}

// Returns true if a mission was pushed... 
// iMaxCounts = 1 would mean join a city if there's no existing joined GP of that type.
bool CvUnitAI::AI_join(int iMaxCount)
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	SpecialistTypes eBestSpecialist;
	int iValue;
	int iBestValue;
	int iLoop;
	int iI;
	int iCount;

	iBestValue = 0;
	pBestPlot = NULL;
	eBestSpecialist = NO_SPECIALIST;
	iCount = 0;

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      08/19/09                                jdog5000      */
/*                                                                                              */
/* Unit AI, Efficiency                                                                          */
/************************************************************************************************/
		// BBAI efficiency: check same area
		if ((pLoopCity->area() == area()) && AI_plotValid(pLoopCity->plot()))
		{
			if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
			{
				if (generatePath(pLoopCity->plot(), MOVE_SAFE_TERRITORY, true))
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
				{
					for (iI = 0; iI < GC.getNumSpecialistInfos(); iI++)
					{
						bool bDoesJoin = false;
						SpecialistTypes eSpecialist = (SpecialistTypes)iI;
						if (m_pUnitInfo->getGreatPeoples(eSpecialist))
						{
							bDoesJoin = true;
						}
						if (bDoesJoin)
						{
							iCount += pLoopCity->getSpecialistCount(eSpecialist);
							if (iCount >= iMaxCount)
							{
								return false;
							}
						}
						
						if (canJoin(pLoopCity->plot(), ((SpecialistTypes)iI)))
						{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      08/20/09                                jdog5000      */
/*                                                                                              */
/* Unit AI, Efficiency                                                                          */
/************************************************************************************************/
							//if (GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(pLoopCity->plot(), 2) == 0)
							if ( !(GET_PLAYER(getOwnerINLINE()).AI_getAnyPlotDanger(pLoopCity->plot(), 2)) )
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
							{
								//iValue = pLoopCity->AI_specialistValue(((SpecialistTypes)iI), pLoopCity->AI_avoidGrowth(), false);
								iValue = pLoopCity->AI_permanentSpecialistValue((SpecialistTypes)iI); // K-Mod
								if (iValue > iBestValue)
								{
									iBestValue = iValue;
									pBestPlot = getPathEndTurnPlot();
									eBestSpecialist = ((SpecialistTypes)iI);
								}
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (eBestSpecialist != NO_SPECIALIST))
	{
		if (atPlot(pBestPlot))
		{
			getGroup()->pushMission(MISSION_JOIN, eBestSpecialist);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      03/09/09                                jdog5000      */
/*                                                                                              */
/* Unit AI                                                                                      */
/************************************************************************************************/
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_SAFE_TERRITORY);
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
			return true;
		}
	}

	return false;
}

// Returns true if a mission was pushed... 
// iMaxCount = 1 would mean construct only if there are no existing buildings 
//   constructed by this GP type.
bool CvUnitAI::AI_construct(int iMaxCount, int iMaxSingleBuildingCount, int iThreshold)
{
	PROFILE_FUNC();

	// MOD - START - Efficiency
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());

	// MOD - START - Debugging
	/*
	CvWString szBuffer;
	szBuffer.Format(L"%s %s considering construction", GET_PLAYER(getOwnerINLINE()).getReplayName(), getName().GetCString());
	gDLL->getInterfaceIFace()->addMessage(GC.getGameINLINE().getActivePlayer(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_NEWTURN", MESSAGE_TYPE_MAJOR_EVENT, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_WHITE"));
	*/
	// MOD - END - Debugging

	// Create a list of buildings that we can construct
	std::vector<BuildingTypes> aeBuildingTypes;

	// MOD - START - Relation Caching
	for (int iRel = 0; iRel < m_pUnitInfo->getNumRelatedBuildingClasses(); iRel++)
	{
		BuildingClassTypes eLoopBuildingClass = (BuildingClassTypes)m_pUnitInfo->getRelatedBuildingClasses(iRel);
		BuildingTypes eLoopBuilding = (BuildingTypes)GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(eLoopBuildingClass);

		if (eLoopBuilding != NO_BUILDING)
		{
			if ((m_pUnitInfo->getForceBuildings(eLoopBuilding)) || (m_pUnitInfo->getBuildings(eLoopBuilding)))
			{
				if (kOwner.getBuildingClassCount(eLoopBuildingClass) < iMaxSingleBuildingCount)
				{
					aeBuildingTypes.push_back(eLoopBuilding);
				}
			}
		}
	}
	// MOD - END - Relation Caching

	if (aeBuildingTypes.size() == 0)
	{
		// Nothing to construct
		// MOD - START - Debugging
		/*
		szBuffer.Format(L"%s has nothing to construct", GET_PLAYER(getOwnerINLINE()).getReplayName());
		gDLL->getInterfaceIFace()->addMessage(GC.getGameINLINE().getActivePlayer(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_NEWTURN", MESSAGE_TYPE_MAJOR_EVENT, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_WHITE"));
		*/
		// MOD - END - Debugging
		return false;
	}

	CvPlot* pBestPlot = NULL;
	CvPlot* pBestConstructPlot = NULL;

	BuildingTypes eBestBuilding  = NO_BUILDING;

	int iValue;
	int iBestValue  = 0;
	int iLoop;
	int iCount = 0;
	// MOD - END - Efficiency

	for (CvCity* pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (AI_plotValid(pLoopCity->plot()) && pLoopCity->area() == area())
		{
			if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
			{
				//if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_CONSTRUCT, getGroup()) == 0)
				// above line disabled by K-Mod, because there are different types of buildings to construct...
				{
					// MOD - START - Efficiency
					/*
					for (iI = 0; iI < GC.getNumBuildingClassInfos(); iI++)
					{
						BuildingTypes eBuilding = (BuildingTypes)GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(iI);

						if (NO_BUILDING != eBuilding)
						{
							bool bDoesBuild = false;
							if ((m_pUnitInfo->getForceBuildings(eBuilding))
								|| (m_pUnitInfo->getBuildings(eBuilding)))
							{
								bDoesBuild = true;
							}
								
							if (bDoesBuild && (pLoopCity->getNumBuilding(eBuilding) > 0))
							{
								iCount++;
								if (iCount >= iMaxCount)
								{
									return false;
								}
							}
								
							if (bDoesBuild && GET_PLAYER(getOwnerINLINE()).getBuildingClassCount((BuildingClassTypes)GC.getBuildingInfo(eBuilding).getBuildingClassType()) < iMaxSingleBuildingCount)
							{
								//if (canConstruct(pLoopCity->plot(), eBuilding))
								if (canConstruct(pLoopCity->plot(), eBuilding) && generatePath(pLoopCity->plot(), MOVE_NO_ENEMY_TERRITORY, true))
								{
									iValue = pLoopCity->AI_buildingValue(eBuilding);

									if ((iValue > iThreshold) && (iValue > iBestValue))
									{
										iBestValue = iValue;
										pBestPlot = getPathEndTurnPlot();
										pBestConstructPlot = pLoopCity->plot();
										eBestBuilding = eBuilding;
									}
								}
							}
						}
					}
					*/

					for (uint iJ = 0; iJ < aeBuildingTypes.size(); iJ++)
					{
						BuildingTypes eBuilding = aeBuildingTypes[iJ];

						// Note: Because the building list has already been filtered by
						//       iMaxSingleBuildingCount, this logic could come out a little
						//       differently than the original; but iMaxCount is never used
						//       with iMaxSingleBuildingCount.
						//
						//       iMaxCount is stupid anyway because it doesn't even check
						//       all cities, just the ones in this area that we can get
						//       to safely
						if (pLoopCity->getNumBuilding(eBuilding) > 0)
						{
							iCount++;
							if (iCount >= iMaxCount)
							{
								return false;
							}
						}	

						//if (canConstruct(pLoopCity->plot(), eBuilding))
						if (canConstruct(pLoopCity->plot(), eBuilding) && generatePath(pLoopCity->plot(), MOVE_NO_ENEMY_TERRITORY, true))
						{
							iValue = pLoopCity->AI_buildingValue(eBuilding);

							// MOD - START - Building Construction Flavor
							/*
							if ((iValue > iThreshold) && (iValue > iBestValue))
							{
								iBestValue = iValue;
								pBestPlot = getPathEndTurnPlot();
								pBestConstructPlot = pLoopCity->plot();
								eBestBuilding = eBuilding;
							}
							*/
							if (iValue > iThreshold)
							{
								iValue *= (GC.getGameINLINE().getSorenRandNum(25, "AI Construct Building Value") + 100);
								iValue /= 100;

								if (iValue > iBestValue)
								{
									iBestValue = iValue;
									pBestPlot = getPathEndTurnPlot();
									pBestConstructPlot = pLoopCity->plot();
									eBestBuilding = eBuilding;
								}
							}
							// MOD - END - Building Construction Flavor
						}
					}
					// MOD - END - Efficiency
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestConstructPlot != NULL) && (eBestBuilding != NO_BUILDING))
	{
		if (atPlot(pBestConstructPlot))
		{
			// MOD - START - Debugging
			/*
			szBuffer.Format(L"%s constructing %s", GET_PLAYER(getOwnerINLINE()).getReplayName(), GC.getBuildingInfo(eBestBuilding).getTextKeyWide());
			gDLL->getInterfaceIFace()->addMessage(GC.getGameINLINE().getActivePlayer(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_NEWTURN", MESSAGE_TYPE_MAJOR_EVENT, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_WHITE"));
			*/
			// MOD - END - Debugging
			getGroup()->pushMission(MISSION_CONSTRUCT, eBestBuilding);
			return true;
		}
		else
		{
			// MOD - START - Debugging
			/*
			szBuffer.Format(L"%s moving to construct %s", GET_PLAYER(getOwnerINLINE()).getReplayName(), GC.getBuildingInfo(eBestBuilding).getTextKeyWide());
			gDLL->getInterfaceIFace()->addMessage(GC.getGameINLINE().getActivePlayer(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_NEWTURN", MESSAGE_TYPE_MAJOR_EVENT, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_WHITE"));
			*/
			// MOD - END - Debugging
			FAssert(!atPlot(pBestPlot));
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      03/09/09                                jdog5000      */
/*                                                                                              */
/* Unit AI                                                                                      */
/************************************************************************************************/
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_NO_ENEMY_TERRITORY, false, false, MISSIONAI_CONSTRUCT, pBestConstructPlot);
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
			return true;
		}
	}

	// MOD - START - Debugging
	/*
	szBuffer.Format(L"%s couldn't find a suitable building to build", GET_PLAYER(getOwnerINLINE()).getReplayName());
	gDLL->getInterfaceIFace()->addMessage(GC.getGameINLINE().getActivePlayer(), false, GC.getEVENT_MESSAGE_TIME(), szBuffer, "AS2D_NEWTURN", MESSAGE_TYPE_MAJOR_EVENT, NULL, (ColorTypes)GC.getInfoTypeForString("COLOR_WHITE"));
	*/
	// MOD - END - Debugging
	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_switchHurry()
{
	CvCity* pCity;
	BuildingTypes eBestBuilding;
	int iValue;
	int iBestValue;
	int iI;

	pCity = plot()->getPlotCity();

	if ((pCity == NULL) || (pCity->getOwnerINLINE() != getOwnerINLINE()))
	{
		return false;
	}

	iBestValue = 0;
	eBestBuilding = NO_BUILDING;

	for (iI = 0; iI < GC.getNumBuildingClassInfos(); iI++)
	{
		if (isWorldWonderClass((BuildingClassTypes)iI))
		{
			BuildingTypes eBuilding = (BuildingTypes)GC.getCivilizationInfo(getCivilizationType()).getCivilizationBuildings(iI);

			if (NO_BUILDING != eBuilding)
			{
				if (pCity->canConstruct(eBuilding))
				{
					if (pCity->getBuildingProduction(eBuilding) == 0)
					{
						if (getMaxHurryProduction(pCity) >= pCity->getProductionNeeded(eBuilding))
						{
							iValue = pCity->AI_buildingValue(eBuilding);

							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								eBestBuilding = eBuilding;
							}
						}
					}
				}
			}
		}
	}

	if (eBestBuilding != NO_BUILDING)
	{
		pCity->pushOrder(ORDER_CONSTRUCT, eBestBuilding);

		if (pCity->getProductionBuilding() == eBestBuilding)
		{
			if (canHurry(plot()))
			{
				getGroup()->pushMission(MISSION_HURRY);
				return true;
			}
		}

		FAssert(false);
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_hurry()
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	CvPlot* pBestHurryPlot;
	bool bHurry;
	int iTurnsLeft;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iLoop;

	iBestValue = 0;
	pBestPlot = NULL;
	pBestHurryPlot = NULL;

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      08/19/09                                jdog5000      */
/*                                                                                              */
/* Unit AI, Efficiency                                                                          */
/************************************************************************************************/
		// BBAI efficiency: check same area
		if ((pLoopCity->area() == area()) && AI_plotValid(pLoopCity->plot()))
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
		{
			if ( canHurry(pLoopCity->plot()))
			{
				if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
				{
					if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_HURRY, getGroup()) == 0)
					{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      04/03/09                                jdog5000      */
/*                                                                                              */
/* Unit AI                                                                                      */
/************************************************************************************************/
						if (generatePath(pLoopCity->plot(), MOVE_NO_ENEMY_TERRITORY, true, &iPathTurns))
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
						{
							bHurry = false;

							if (pLoopCity->isProductionBuilding())
							{
								if (isWorldWonderClass((BuildingClassTypes)(GC.getBuildingInfo(pLoopCity->getProductionBuilding()).getBuildingClassType())))
								{
									bHurry = true;
								}
							}

							if (bHurry)
							{
								iTurnsLeft = pLoopCity->getProductionTurnsLeft();

								iTurnsLeft -= iPathTurns;

								if (iTurnsLeft > 8)
								{
									iValue = iTurnsLeft;

									if (iValue > iBestValue)
									{
										iBestValue = iValue;
										pBestPlot = getPathEndTurnPlot();
										pBestHurryPlot = pLoopCity->plot();
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestHurryPlot != NULL))
	{
		if (atPlot(pBestHurryPlot))
		{
			getGroup()->pushMission(MISSION_HURRY);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      03/09/09                                jdog5000      */
/*                                                                                              */
/* Unit AI                                                                                      */
/************************************************************************************************/
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_NO_ENEMY_TERRITORY, false, false, MISSIONAI_HURRY, pBestHurryPlot);
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
/* disabled by K-Mod. obsolete.
bool CvUnitAI::AI_greatWork()
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	CvPlot* pBestGreatWorkPlot;
	int iValue;
	int iBestValue;
	int iLoop;

	iBestValue = 0;
	pBestPlot = NULL;
	pBestGreatWorkPlot = NULL;

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		// BBAI efficiency: check same area
		if ((pLoopCity->area() == area()) && AI_plotValid(pLoopCity->plot()))
		{
			if (canGreatWork(pLoopCity->plot()))
			{
				if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
				{
					if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_GREAT_WORK, getGroup()) == 0)
					{
						if (generatePath(pLoopCity->plot(), MOVE_NO_ENEMY_TERRITORY, true))
						{
							iValue = pLoopCity->AI_calculateCulturePressure(true);
							iValue -= ((100 * pLoopCity->getCulture(pLoopCity->getOwnerINLINE())) / std::max(1, getGreatWorkCulture(pLoopCity->plot())));
							if (iValue > 0)
							{
								if (iValue > iBestValue)
								{
									iBestValue = iValue;
									pBestPlot = getPathEndTurnPlot();
									pBestGreatWorkPlot = pLoopCity->plot();
								}
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestGreatWorkPlot != NULL))
	{
		if (atPlot(pBestGreatWorkPlot))
		{
			getGroup()->pushMission(MISSION_GREAT_WORK);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_NO_ENEMY_TERRITORY, false, false, MISSIONAI_GREAT_WORK, pBestGreatWorkPlot);
			return true;
		}
	}

	return false;
} */


// Returns true if a mission was pushed...
bool CvUnitAI::AI_offensiveAirlift()
{
	PROFILE_FUNC();

	CvCity* pCity;
	CvCity* pTargetCity;
	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	int iValue;
	int iBestValue;
	int iLoop;

	if (getGroup()->getNumUnits() > 1)
	{
		return false;
	}

	if (area()->getTargetCity(getOwnerINLINE()) != NULL)
	{
		return false;
	}

	pCity = plot()->getPlotCity();

	if (pCity == NULL)
	{
		return false;
	}

	if (pCity->getMaxAirlift() == 0)
	{
		return false;
	}

	iBestValue = 0;
	pBestPlot = NULL;

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (pLoopCity->area() != pCity->area())
		{
			if (canAirliftAt(pCity->plot(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()))
			{
				pTargetCity = pLoopCity->area()->getTargetCity(getOwnerINLINE());

				if (pTargetCity != NULL)
				{
					/* AreaAITypes eAreaAIType = pTargetCity->area()->getAreaAIType(getTeam());
					if (((eAreaAIType == AREAAI_OFFENSIVE) || (eAreaAIType == AREAAI_DEFENSIVE) || (eAreaAIType == AREAAI_MASSING))
						|| pTargetCity->AI_isDanger()) */
					if (GET_PLAYER(getOwnerINLINE()).AI_isLandWar(pTargetCity->area()) || pTargetCity->AI_isDanger()) // K-Mod
					{
						iValue = 10000;

						iValue *= (GET_PLAYER(getOwnerINLINE()).AI_militaryWeight(pLoopCity->area()) + 10);
						iValue /= (GET_PLAYER(getOwnerINLINE()).AI_totalAreaUnitAIs(pLoopCity->area(), AI_getUnitAIType()) + 10);

						iValue += std::max(1, ((GC.getMapINLINE().maxStepDistance() * 2) - GC.getMapINLINE().calculatePathDistance(pLoopCity->plot(), pTargetCity->plot())));
						
						if (AI_getUnitAIType() == UNITAI_PARADROP)
						{
							CvCity* pNearestEnemyCity = GC.getMapINLINE().findCity(pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), NO_PLAYER, NO_TEAM, false, false, getTeam());

							if (pNearestEnemyCity != NULL)
							{
								int iDistance = plotDistance(pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), pNearestEnemyCity->getX_INLINE(), pNearestEnemyCity->getY_INLINE());
								if (iDistance <= getDropRange())
								{
									iValue *= 5;
								}
							}
						}

						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestPlot = pLoopCity->plot();
							FAssert(pLoopCity != pCity);
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_AIRLIFT, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_paradrop(int iRange)
{
	PROFILE_FUNC();

	if (getGroup()->getNumUnits() > 1)
	{
		return false;
	}
	int iParatrooperCount = plot()->plotCount(PUF_isUnitAIType, UNITAI_PARADROP, -1, getOwnerINLINE());
	FAssert(iParatrooperCount > 0);

	CvPlot* pPlot = plot();

	if (!canParadrop(pPlot))
	{
		return false;
	}

	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;

	int iSearchRange = AI_searchRange(iRange);

	for (int iDX = -iSearchRange; iDX <= iSearchRange; ++iDX)
	{
		for (int iDY = -iSearchRange; iDY <= iSearchRange; ++iDY)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (isPotentialEnemy(pLoopPlot->getTeam(), pLoopPlot))
				{
					if (canParadropAt(pPlot, pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
					{
						int iValue = 0;

						PlayerTypes eTargetPlayer = pLoopPlot->getOwnerINLINE();
						FAssert(NO_PLAYER != eTargetPlayer);

/************************************************************************************************/
/* UNOFFICIAL_PATCH                       08/01/08                                jdog5000      */
/*                                                                                              */
/* Bugfix                                                                                       */
/************************************************************************************************/
/* original BTS code
						if (NO_BONUS != pLoopPlot->getBonusType())
						{
							iValue += GET_PLAYER(eTargetPlayer).AI_bonusVal(pLoopPlot->getBonusType()) - 10;
						}
*/
						// Bonus values for bonuses the AI has are less than 10 for non-strategic resources... since this is
						// in the AI territory they probably have it
						if (NO_BONUS != pLoopPlot->getNonObsoleteBonusType(getTeam()))
						{
							iValue += std::max(1,GET_PLAYER(eTargetPlayer).AI_bonusVal(pLoopPlot->getBonusType(), 0) - 10);
						}
/************************************************************************************************/
/* UNOFFICIAL_PATCH                        END                                                  */
/************************************************************************************************/

						for (int i = -1; i <= 1; ++i)
						{
							for (int j = -1; j <= 1; ++j)
							{
								CvPlot* pAdjacentPlot = plotXY(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), i, j);
								if (NULL != pAdjacentPlot)
								{
									CvCity* pAdjacentCity = pAdjacentPlot->getPlotCity();

									if (NULL != pAdjacentCity)
									{
										if (pAdjacentCity->getOwnerINLINE() == eTargetPlayer)
										{
											int iAttackerCount = GET_PLAYER(getOwnerINLINE()).AI_adjacentPotentialAttackers(pAdjacentPlot, true);
											int iDefenderCount = pAdjacentPlot->getNumVisibleEnemyDefenders(this);
											iValue += 20 * (AI_attackOdds(pAdjacentPlot, true) - ((50 * iDefenderCount) / (iParatrooperCount + iAttackerCount)));
										}
									}
								}
							}
						}
						
						if (iValue > 0)
						{
							iValue += pLoopPlot->defenseModifier(getTeam(), ignoreBuildingDefense());

							CvUnit* pInterceptor = bestInterceptor(pLoopPlot);
							if (NULL != pInterceptor)
							{
								int iInterceptProb = isSuicide() ? 100 : pInterceptor->currInterceptionProbability();

								iInterceptProb *= std::max(0, (100 - evasionProbability()));
								iInterceptProb /= 100;

								iValue *= std::max(0, 100 - iInterceptProb / 2);
								iValue /= 100;
							}
						}

						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestPlot = pLoopPlot;

							FAssert(pBestPlot != pPlot);
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_PARADROP, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_protect(int iOddsThreshold, int iMaxPathTurns, int iFlags)
{
	PROFILE_FUNC();

	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;

	for (int iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (pLoopPlot->getOwnerINLINE() == getOwnerINLINE())
		{
			if (AI_plotValid(pLoopPlot))
			{
				if (pLoopPlot->isVisibleEnemyUnit(this))
				{		
					if (!atPlot(pLoopPlot)) 
					{
						// BBAI efficiency: Check area for land units
						if( (getDomainType() != DOMAIN_LAND) || (pLoopPlot->area() == area()) || getGroup()->canMoveAllTerrain() )
						{
							// BBAI efficiency: Most of the time, path will exist and odds will be checked anyway.  When path doesn't exist, checking path
							// takes longer.  Therefore, check odds first.
							//iValue = getGroup()->AI_attackOdds(pLoopPlot, true);
							int iValue = AI_getWeightedOdds(pLoopPlot, false); // K-Mod
							BonusTypes eBonus = pLoopPlot->getNonObsoleteBonusType(getTeam()); // K-Mod

							//if ((iValue >= AI_finalOddsThreshold(pLoopPlot, iOddsThreshold)) && (iValue*50 > iBestValue))
							if (iValue >= iOddsThreshold && (eBonus != NO_BONUS || iValue*50 > iBestValue)) // K-Mod
							{
								int iPathTurns;
								if( generatePath(pLoopPlot, iFlags, true, &iPathTurns, iMaxPathTurns) )
								{
									// BBAI TODO: Other units targeting this already (if path turns > 1 or 0)?
									if( iPathTurns <= iMaxPathTurns )
									{
										iValue *= 100;

										iValue /= (2 + iPathTurns);

										// K-Mod
										if (eBonus != NO_BONUS)
										{
											iValue *= 10 + GET_PLAYER(getOwnerINLINE()).AI_bonusVal(eBonus, 0);
											iValue /= 10;
										}
										// K-Mod end
									
										if (iValue > iBestValue)
										{
											iBestValue = iValue;
											pBestPlot = getPathEndTurnPlot();
											FAssert(!atPlot(pBestPlot));
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), iFlags);
		return true;
	}

	return false;
}

// Returns true if a mission was pushed...
bool CvUnitAI::AI_patrol()
{
	PROFILE_FUNC();

	CvPlot* pAdjacentPlot;
	CvPlot* pBestPlot;
	int iValue;
	int iBestValue;
	int iI;

	iBestValue = 0;
	pBestPlot = NULL;

	for (iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		pAdjacentPlot = plotDirection(getX_INLINE(), getY_INLINE(), ((DirectionTypes)iI));

		if (pAdjacentPlot != NULL)
		{
			if (AI_plotValid(pAdjacentPlot))
			{
				if (!(pAdjacentPlot->isVisibleEnemyUnit(this)))
				{
					if (generatePath(pAdjacentPlot, 0, true))
					{
						iValue = (1 + GC.getGameINLINE().getSorenRandNum(10000, "AI Patrol"));

						if (isBarbarian())
						{
							if (!(pAdjacentPlot->isOwned()))
							{
								iValue += 20000;
							}

							if (!(pAdjacentPlot->isAdjacentOwned()))
							{
								iValue += 10000;
							}
						}
						else
						{
							if (pAdjacentPlot->isRevealedGoody(getTeam()))
							{
								iValue += 100000;
							}

							if (pAdjacentPlot->getOwnerINLINE() == getOwnerINLINE())
							{
								iValue += 10000;
							}
						}

						// MOD - START - RI - Reef-aware patrol
						// Don't end the patrol turn on a damaging feature (reefs) when a safe plot is
						// available. The penalty outweighs the territory bonus and the random roll but
						// not a goody hut; if every candidate is damaging, patrol fails and the caller's
						// retreat/safety fallbacks take over.
						if (pAdjacentPlot->getFeatureType() != NO_FEATURE
							&& GC.getFeatureInfo(pAdjacentPlot->getFeatureType()).getTurnDamage() > 0
							&& !getGroup()->isImmuneToDamageFromFeature(pAdjacentPlot->getFeatureType()))
						{
							iValue -= 50000;
						}
						// MOD - END - RI - Reef-aware patrol

						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestPlot = getPathEndTurnPlot();
							FAssert(!atPlot(pBestPlot));
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_PATROL);
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_defend()
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	int iSearchRange;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iDX, iDY;

	if (AI_defendPlot(plot()))
	{
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}

	iSearchRange = AI_searchRange(1);

	iBestValue = 0;
	pBestPlot = NULL;

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot	= plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (AI_plotValid(pLoopPlot))
				{
					if (AI_defendPlot(pLoopPlot))
					{
						if (!(pLoopPlot->isVisibleEnemyUnit(this)))
						{
							if (!atPlot(pLoopPlot) && generatePath(pLoopPlot, 0, true, &iPathTurns, 1))
							{
								if (iPathTurns <= 1)
								{
									iValue = (1 + GC.getGameINLINE().getSorenRandNum(10000, "AI Defend"));

									if (iValue > iBestValue)
									{
										iBestValue = iValue;
										pBestPlot = pLoopPlot;
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      12/06/08                                jdog5000      */
/*                                                                                              */
/* Unit AI                                                                                      */
/************************************************************************************************/
		if( !(pBestPlot->isCity()) && (getGroup()->getNumUnits() > 1) )
		{
			//getGroup()->AI_makeForceSeparate();
			joinGroup(0); // K-Mod. (AI_makeForceSeparate is a complete waste of time here.)
		}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

		FAssert(!atPlot(pBestPlot));
		// MOD - START - RI - Truthful AI_defend
		// The ungrouping above hands the order to a brand-new solo group, and the move can then fail to take:
		// the unit stays put with its moves, yet AI_defend still reports success, so AI_attackMove returns and
		// the unit is asked the same question again on the next pass. With omniGroup re-merging the stack for
		// free each time, the player's turn can never end (measured on turn 1568: one fusilier ejected 434
		// times, re-merged 873 times, every AI_update returning false). If the order did not take, spend the
		// turn instead of coming back to the same decision.
		const int iStartX = getX_INLINE();
		const int iStartY = getY_INLINE();
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_DEFEND);
		if (at(iStartX, iStartY) && getGroup()->readyToMove())
		{
			getGroup()->pushMission(MISSION_SKIP);
		}
		// MOD - END - RI - Truthful AI_defend
		return true;
	}

	return false;
}


// This function has been edited for K-Mod
bool CvUnitAI::AI_safety()
{
	PROFILE_FUNC();

	int iSearchRange = AI_searchRange(1);

	int iBestValue = 0;
	CvPlot* pBestPlot = 0;
	bool bEnemyTerritory = isEnemy(plot()->getTeam());
	bool bIgnoreDanger = false;

	//for (iPass = 0; iPass < 2; iPass++)
	do // K-Mod. What's the point of the first pass if it is just ignored? (see break condition at the end)
	{
		for (int iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
		{
			for (int iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
			{
				CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

				if (pLoopPlot && AI_plotValid(pLoopPlot) && !pLoopPlot->isVisibleEnemyUnit(this))
				{
					int iPathTurns;
					if (generatePath(pLoopPlot, bIgnoreDanger ? MOVE_IGNORE_DANGER : 0, true, &iPathTurns, 1))
					{
						int iCount = 0;

						CLLNode<IDInfo>* pUnitNode = pLoopPlot->headUnitNode();

						while (pUnitNode != NULL)
						{
							CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
							pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);

							if (pLoopUnit->getOwnerINLINE() == getOwnerINLINE())
							{
								if (pLoopUnit->canDefend())
								{
									CvUnit* pHeadUnit = pLoopUnit->getGroup()->getHeadUnit();
									FAssert(pHeadUnit != NULL);
									FAssert(getGroup()->getHeadUnit() == this);

									if (pHeadUnit != this)
									{
										if (pHeadUnit->isWaiting() || !(pHeadUnit->canMove()))
										{
											FAssert(pLoopUnit != this);
											FAssert(pHeadUnit != getGroup()->getHeadUnit());
											iCount++;
										}
									}
								}
							}
						}

						int iValue = (iCount * 100);

						iValue += pLoopPlot->defenseModifier(getTeam(), false);
						// MOD - START - RI - Fort Aid AI
						iValue += pLoopPlot->AI_improvementAidStrengthEstimate(this);
						// MOD - END - RI - Fort Aid AI

						// K-Mod
						iValue += (bEnemyTerritory ? !isEnemy(pLoopPlot->getTeam(), pLoopPlot) : pLoopPlot->getTeam() == getTeam()) ? 30 : 0;
						iValue += pLoopPlot->isValidRoute(this) ? 25 : 0;
						// K-Mod end

						if (atPlot(pLoopPlot))
						{
							iValue += 50;
						}
						else
						{
							iValue += GC.getGameINLINE().getSorenRandNum(50, "AI Safety");
						}

						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestPlot = pLoopPlot;
						}
					}
				}
			}
		}
		// K-Mod
		if (!pBestPlot)
		{
			if (bIgnoreDanger)
				break; // no suitable plot, even when ignoring danger
			else
				bIgnoreDanger = true; // try harder next time
		}
		// K-Mod end
	} while (!pBestPlot);

	if (pBestPlot != NULL)
	{
		if (atPlot(pBestPlot))
		{
			// MOD - START - Ranged Strike AI
			AI_rangeAttackOrSkip();
			// MOD - END - Ranged Strike AI
			return true;
		}
		else
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), bIgnoreDanger ? MOVE_IGNORE_DANGER : 0);
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_hide()
{
	PROFILE_FUNC();

	CLLNode<IDInfo>* pUnitNode;
	CvUnit* pLoopUnit;
	CvUnit* pHeadUnit;
	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	bool bValid;
	int iSearchRange;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iCount;
	int iDX, iDY;
	int iI;

	if (getInvisibleType() == NO_INVISIBLE)
	{
		return false;
	}

	iSearchRange = AI_searchRange(1);

	iBestValue = 0;
	pBestPlot = NULL;

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot	= plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (AI_plotValid(pLoopPlot))
				{
					bValid = true;

					for (iI = 0; iI < MAX_TEAMS; iI++)
					{
						if (GET_TEAM((TeamTypes)iI).isAlive())
						{
							if (pLoopPlot->isInvisibleVisible(((TeamTypes)iI), getInvisibleType()))
							{
								bValid = false;
								break;
							}
						}
					}

					if (bValid)
					{
						if (!(pLoopPlot->isVisibleEnemyUnit(this)))
						{
							if (generatePath(pLoopPlot, 0, true, &iPathTurns, 1))
							{
								if (iPathTurns <= 1)
								{
									iCount = 1;

									pUnitNode = pLoopPlot->headUnitNode();

									while (pUnitNode != NULL)
									{
										pLoopUnit = ::getUnit(pUnitNode->m_data);
										pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);

										if (pLoopUnit->getOwnerINLINE() == getOwnerINLINE())
										{
											if (pLoopUnit->canDefend())
											{
												pHeadUnit = pLoopUnit->getGroup()->getHeadUnit();
												FAssert(pHeadUnit != NULL);
												FAssert(getGroup()->getHeadUnit() == this);

												if (pHeadUnit != this)
												{
													if (pHeadUnit->isWaiting() || !(pHeadUnit->canMove()))
													{
														FAssert(pLoopUnit != this);
														FAssert(pHeadUnit != getGroup()->getHeadUnit());
														iCount++;
													}
												}
											}
										}
									}

									iValue = (iCount * 100);

									iValue += pLoopPlot->defenseModifier(getTeam(), false);

									if (atPlot(pLoopPlot))
									{
										iValue += 50;
									}
									else
									{
										iValue += GC.getGameINLINE().getSorenRandNum(50, "AI Hide");
									}

									if (iValue > iBestValue)
									{
										iBestValue = iValue;
										pBestPlot = pLoopPlot;
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		if (atPlot(pBestPlot))
		{
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}
		else
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_goody(int iRange)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
//	CvPlot* pAdjacentPlot;
	CvPlot* pBestPlot;
	int iSearchRange;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iDX, iDY;
//	int iI;

	if (isBarbarian())
	{
		return false;
	}

	iSearchRange = AI_searchRange(iRange);

	iBestValue = 0;
	pBestPlot = NULL;

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot	= plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (AI_plotValid(pLoopPlot))
				{
					if (pLoopPlot->isRevealedGoody(getTeam()))
					{
						if (!(pLoopPlot->isVisibleEnemyUnit(this)))
						{
							if (!atPlot(pLoopPlot) && generatePath(pLoopPlot, 0, true, &iPathTurns, iRange))
							{
								if (iPathTurns <= iRange)
								{
									iValue = (1 + GC.getGameINLINE().getSorenRandNum(10000, "AI Goody"));

									iValue /= (iPathTurns + 1);

									if (iValue > iBestValue)
									{
										iBestValue = iValue;
										pBestPlot = getPathEndTurnPlot();
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_explore()
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pAdjacentPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestExplorePlot;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iI, iJ;

	iBestValue = 0;
	pBestPlot = NULL;
	pBestExplorePlot = NULL;
	
	bool bNoContact = (GC.getGameINLINE().countCivTeamsAlive() > GET_TEAM(getTeam()).getHasMetCivCount(true));
	const CvTeam& kTeam = GET_TEAM(getTeam()); // K-Mod

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		PROFILE("AI_explore 1");

		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot))
		{
			iValue = 0;

			if (pLoopPlot->isRevealedGoody(getTeam()))
			{
				iValue += 100000;
			}

			if (iValue > 0 || GC.getGameINLINE().getSorenRandNum(4, "AI make explore faster ;)") == 0)
			{
				if (!(pLoopPlot->isRevealed(getTeam(), false)))
				{
					iValue += 10000;
				}
				// XXX is this too slow?
				for (iJ = 0; iJ < NUM_DIRECTION_TYPES; iJ++)
				{
					PROFILE("AI_explore 2");

					pAdjacentPlot = plotDirection(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), ((DirectionTypes)iJ));

					if (pAdjacentPlot != NULL)
					{
						if (!(pAdjacentPlot->isRevealed(getTeam(), false)))
						{
							iValue += 1000;
						}
						/* original bts code
						else if (bNoContact)
						{
							if (pAdjacentPlot->getRevealedTeam(getTeam(), false) != pAdjacentPlot->getTeam())
							{
								iValue += 100;
							}
						} */
						// K-Mod. Not only is the original code cheating, it also doesn't help us meet anyone!
						// The goal here is to try to meet teams which we have already seen through map trading.
						if (bNoContact && pAdjacentPlot->getRevealedOwner(kTeam.getID(), false) != NO_PLAYER) // note: revealed team can be set before the plot is actually revealed.
						{
							if (!kTeam.isHasMet(pAdjacentPlot->getRevealedTeam(kTeam.getID(), false)))
								iValue += 100;
						}
						// K-Mod end
					}
				}

				if (iValue > 0)
				{
					if (!(pLoopPlot->isVisibleEnemyUnit(this)))
					{
						if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_EXPLORE, getGroup(), 3) == 0)
						{
							if (!atPlot(pLoopPlot) && generatePath(pLoopPlot, MOVE_NO_ENEMY_TERRITORY, true, &iPathTurns))
							{
								iValue += GC.getGameINLINE().getSorenRandNum(250 * abs(xDistance(getX_INLINE(), pLoopPlot->getX_INLINE())) + abs(yDistance(getY_INLINE(), pLoopPlot->getY_INLINE())), "AI explore");

								if (pLoopPlot->isAdjacentToLand())
								{
									iValue += 10000;
								}

								if (pLoopPlot->isOwned())
								{
									iValue += 5000;
								}

								iValue /= 3 + std::max(1, iPathTurns);

								if (iValue > iBestValue)
								{
									iBestValue = iValue;
									pBestPlot = pLoopPlot->isRevealedGoody(getTeam()) ? getPathEndTurnPlot() : pLoopPlot;
									pBestExplorePlot = pLoopPlot;
								}
							}
						}
					}
				}
			}		
		}
	}

	if ((pBestPlot != NULL) && (pBestExplorePlot != NULL))
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_NO_ENEMY_TERRITORY, false, false, MISSIONAI_EXPLORE, pBestExplorePlot);
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_exploreRange(int iRange)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pAdjacentPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestExplorePlot;
	int iSearchRange;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iDX, iDY;
	int iI;

	iSearchRange = AI_searchRange(iRange);

	iBestValue = 0;
	pBestPlot = NULL;
	pBestExplorePlot = NULL;

	int iImpassableCount = GET_PLAYER(getOwnerINLINE()).AI_unitImpassableCount(getUnitType());

	const CvTeam& kTeam = GET_TEAM(getTeam()); // K-Mod
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE()); // f1rpo
	
	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			PROFILE("AI_exploreRange 1");

			pLoopPlot	= plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (AI_plotValid(pLoopPlot))
				{
					iValue = 0;

					if (pLoopPlot->isRevealedGoody(getTeam()))
					{
						iValue += 100000;
					}

					if (!(pLoopPlot->isRevealed(getTeam(), false)))
					{
						iValue += 10000;
						// <f1rpo> (advc.031d)
						for (int i = 0; i < kOwner.AI_getNumCitySites(); i++)
						{
							int iDist = plotDistance(kOwner.AI_getCitySite(i), pLoopPlot);
							iValue += 1600 * std::max(0, 4 - iDist);
						} // </f1rpo>						
					}

					// K-Mod. Try to meet teams that we have seen through map trading
					if (pLoopPlot->getRevealedOwner(kTeam.getID(), false) != NO_PLAYER && !kTeam.isHasMet(pLoopPlot->getRevealedTeam(kTeam.getID(), false)))
						iValue += 1000;
					// K-Mod end

					for (iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
					{
						PROFILE("AI_exploreRange 2");

						pAdjacentPlot = plotDirection(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), ((DirectionTypes)iI));

						if (pAdjacentPlot != NULL)
						{
							if (!(pAdjacentPlot->isRevealed(getTeam(), false)))
							{
								iValue += 1000;
							}
						}
					}

					if (iValue > 0)
					{
						if (!(pLoopPlot->isVisibleEnemyUnit(this)))
						{
							PROFILE("AI_exploreRange 3");

							if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_EXPLORE, getGroup(), 3) == 0)
							{
								PROFILE("AI_exploreRange 4");

								if (!atPlot(pLoopPlot) && generatePath(pLoopPlot, MOVE_NO_ENEMY_TERRITORY, true, &iPathTurns, iRange))
								{
									if (iPathTurns <= iRange)
									{
										iValue += GC.getGameINLINE().getSorenRandNum(10000, "AI Explore");

										if (pLoopPlot->isAdjacentToLand())
										{
											iValue += 10000;
										}

										if (pLoopPlot->isOwned())
										{
											iValue += 5000;
										}
										
										if (!isHuman())
										{
											int iDirectionModifier = 100;

											if (AI_getUnitAIType() == UNITAI_EXPLORE_SEA && iImpassableCount == 0)
											{
												iDirectionModifier += (50 * (abs(iDX) + abs(iDY))) / iSearchRange;
												if (GC.getGame().circumnavigationAvailable())
												{
													if (GC.getMap().isWrapX())
													{
														if ((iDX * ((AI_getBirthmark() % 2 == 0) ? 1 : -1)) > 0)
														{
															iDirectionModifier *= 150 + ((iDX * 100) / iSearchRange);
														}
														else
														{
															iDirectionModifier /= 2;
														}
													}
													if (GC.getMap().isWrapY())
													{
														if ((iDY * (((AI_getBirthmark() >> 1) % 2 == 0) ? 1 : -1)) > 0)
														{
															iDirectionModifier *= 150 + ((iDY * 100) / iSearchRange);
														}
														else
														{
															iDirectionModifier /= 2;
														}
													}
												}
												iValue *= iDirectionModifier;
												iValue /= 100;
											}
										}

										if (iValue > iBestValue)
										{
											iBestValue = iValue;
											if (getDomainType() == DOMAIN_LAND)
											{
												pBestPlot = getPathEndTurnPlot();
											}
											else
											{
												pBestPlot = pLoopPlot;
											}
											pBestExplorePlot = pLoopPlot;
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestExplorePlot != NULL))
	{
		PROFILE("AI_exploreRange 5");

		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_NO_ENEMY_TERRITORY, false, false, MISSIONAI_EXPLORE, pBestExplorePlot);
		return true;
	}

	return false;
}

// Returns target city
// This function has been heavily edited for K-Mod (and I got sick of putting "K-Mod" tags all over the place)
CvCity* CvUnitAI::AI_pickTargetCity(int iFlags, int iMaxPathTurns, bool bHuntBarbs)
{
	PROFILE_FUNC();

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE()); // K-Mod

	CvCity* pBestCity = NULL;
	int iBestValue = 0;
	// K-Mod
	int iOurOffence = -1; // We calculate this for the first city only.
	CvUnit* pBestTransport = 0;
	// iLoadTurns < 0 implies we should look for a transport; otherwise, it is the number of turns to reach the transport.
	// Also, we only consider using transports if we aren't in enemy territory.
	int iLoadTurns = isEnemy(plot()->getTeam()) ? MAX_INT : -1;
	KmodPathFinder transport_path;
	// K-Mod end

	CvCity* pTargetCity = area()->getTargetCity(getOwnerINLINE());

	for (int iI = 0; iI < (bHuntBarbs ? MAX_PLAYERS : MAX_CIV_PLAYERS); iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).isAlive() && ::isPotentialEnemy(getTeam(), GET_PLAYER((PlayerTypes)iI).getTeam()))
		{
			int iLoop;
			for (CvCity* pLoopCity = GET_PLAYER((PlayerTypes)iI).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER((PlayerTypes)iI).nextCity(&iLoop))
			{
				// MOD - START - RI - Fort Assault Restraint
				// A fort-defended city is no target until we could field gunpowder attackers at all. The test is on the
				// PLAYER, not on this group: gating target choice on the group's own composition deadlocked the AI - a
				// siege/melee stack could not pick the city, so it never marched there and no gun unit ever joined it.
				// Whether this particular stack may storm it is decided at the attack (AI_mayAssaultFortWithGroup).
				if (!kOwner.AI_mayAssaultFortPlot(pLoopCity->plot(), true))
				{
					continue;
				}
				// MOD - END - RI - Fort Assault Restraint
				if (AI_plotValid(pLoopCity->plot()) && (pLoopCity->area() == area()))
				{
					if (AI_potentialEnemy(GET_PLAYER((PlayerTypes)iI).getTeam(), pLoopCity->plot()))
					{
						if (kOwner.AI_deduceCitySite(pLoopCity))
						{
							// K-Mod. Look for either a direct land path, or a sea transport path.
							int iPathTurns = MAX_INT;
							bool bLandPath = generatePath(pLoopCity->plot(), iFlags, true, &iPathTurns, iMaxPathTurns);

							if (pLoopCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()) && (pBestTransport || iLoadTurns < 0))
							{
								// add a random bias in favour of land paths, so that not all stacks try to use boats.
								int iLandBias = AI_getBirthmark()%6 + (AI_getBirthmark() % (bLandPath ? 3 : 6) ? 6 : 1);
								if (!pBestTransport && iPathTurns > iLandBias + 2)
								{
									pBestTransport = AI_findTransport(UNITAI_ASSAULT_SEA, iFlags, std::min(iMaxPathTurns, iPathTurns));
									if (pBestTransport)
									{
										generatePath(pBestTransport->plot(), iFlags, true, &iLoadTurns);
										FAssert(iLoadTurns > 0 && iLoadTurns < MAX_INT);
										iLoadTurns += iLandBias;
										FAssert(iLoadTurns > 0);
									}
									else
										iLoadTurns = MAX_INT; // just to indicate the we shouldn't look for a transport again.
								}
								int iMaxTransportTurns = std::min(iMaxPathTurns, iPathTurns) - iLoadTurns;

								if (pBestTransport && iMaxTransportTurns > 0)
								{
									transport_path.SetSettings(pBestTransport->getGroup(), iFlags & MOVE_DECLARE_WAR, iMaxTransportTurns, GC.getMOVE_DENOMINATOR());
									if (transport_path.GeneratePath(pLoopCity->plot()))
									{
										// faster by boat
										FAssert(transport_path.GetPathTurns() + iLoadTurns <= iPathTurns);
										iPathTurns = transport_path.GetPathTurns() + iLoadTurns;
									}
								}
							}

							if (iPathTurns < iMaxPathTurns)
							{
								// If city is visible and our force already in position is dominantly powerful or we have a huge force
								// already on the way, pick a different target
								int iEnemyDefence = -1; // used later.
								int iOffenceEnRoute = kOwner.AI_cityTargetStrengthByPath(pLoopCity, getGroup(), iPathTurns);
								if (pLoopCity->isVisible(getTeam(), false))
								{
									if (GET_PLAYER(pLoopCity->getOwnerINLINE()).isBarbarian())
									{
										iEnemyDefence = kOwner.AI_localDefenceStrength(pLoopCity->plot(), NO_TEAM, DOMAIN_LAND, true, 0); //Barbarians won't shift around their city defenses
									}	
									else 
									{
										iEnemyDefence = kOwner.AI_localDefenceStrength(
												pLoopCity->plot(), NO_TEAM, DOMAIN_LAND,
												/*	f1rpo (bugfix): Probably a remnant of
													bDefensiveBonuses=true in BBAI's AI_getEnemyPlotStrength. */
												//true,
												iPathTurns > 1 ? 2 : 0);
									}
									if (iPathTurns > 2)
									{
										int iAttackRatio = ((GC.getMAX_CITY_DEFENSE_DAMAGE()-pLoopCity->getDefenseDamage()) * GC.getBBAI_SKIP_BOMBARD_BASE_STACK_RATIO() + pLoopCity->getDefenseDamage() * GC.getBBAI_SKIP_BOMBARD_MIN_STACK_RATIO()) / std::max(1, GC.getMAX_CITY_DEFENSE_DAMAGE());

										if (100 * iOffenceEnRoute > iAttackRatio * iEnemyDefence)
										{
											continue;
										}
									}
								}

								if (iOurOffence == -1)
								{
									// note: with bCheckCanAttack == false, AI_sumStrength should be roughly the same regardless of which city we are targetting.
									// ... except if lots of our units have a hills-attack promotion or something like that.
									iOurOffence = getGroup()->AI_sumStrength(pLoopCity->plot());
								}
								FAssert(iOurOffence > 0);
								int iTotalOffence = iOurOffence + iOffenceEnRoute;

								int iValue = 0;
								if (AI_getUnitAIType() == UNITAI_ATTACK_CITY) //lemming?
								{
									iValue = kOwner.AI_targetCityValue(pLoopCity, false, false);
								}
								else
								{
									iValue = kOwner.AI_targetCityValue(pLoopCity, true, true);
								}
								// adjust value based on defensive bonuses
								{
									int iMod =
										std::min(8, getGroup()->getBombardTurns(pLoopCity)) * pLoopCity->getDefenseModifier(false) / 8
										+ (pLoopCity->plot()->isHills() ? GC.getHILLS_EXTRA_DEFENSE() : 0);
									iValue *= std::max(25, 125 - iMod);
									iValue /= 25; // the denominator is arbitrary, and unimportant.
									// note: the value reduction from high defences which are bombardable should not be more than
									// the value reduction from simply having higher iPathTurns.
								}
								// MOD - START - RI - prefer cities we can actually TAKE, not just juicy ones. The wall discount above
								// reflects only the defence MODIFIER, never the GARRISON size, so a lightly-held border town and a
								// 30-defender fortress of equal walls/pop scored the same - the root of the capital fixation.
								// iEnemyDefence (the real defenders) was computed only to SKIP covered cities; use it to VALUE the
								// target too: scale by our force vs the city's defence, so a modest takeable city beats an unbeatable
								// capital unless our force can crush the capital outright (then it wins on base value, as it should).
								{
									int iDef = iEnemyDefence;
									if (iDef <= 0) // fogged: don't let an unscouted fortress read as a soft touch
										iDef = kOwner.AI_estimateCityDefence(pLoopCity);
									if (iDef > 0)
									{
										int iTakeRatio = 100 * iTotalOffence / iDef; // percent of the garrison our force covers
										iValue = iValue * range(iTakeRatio, 20, 125) / 125; // full value once we outweigh it; floor 1/5
									}
								}
								// MOD - END - RI - prefer cities we can actually take


								// prefer cities which are close to the main target.
								if (pLoopCity == pTargetCity)
								{
									iValue *= 2;
								}
								else if (pTargetCity != NULL)
								{
									int iStepsFromTarget = stepDistance(
										pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(),
										pTargetCity->getX_INLINE(), pTargetCity->getY_INLINE());

									iValue *= 124 - 2*std::min(12, iStepsFromTarget);
									iValue /= 100;
								}

								if (area()->getAreaAIType(getTeam()) == AREAAI_DEFENSIVE)
								{
									iValue *= 100 + pLoopCity->calculateCulturePercent(getOwnerINLINE()); // was 50
									iValue /= 125; // was 50 (unimportant)
								}

								// boost value if we can see that the city is poorly defended, or if our existing armies need help there
								if (pLoopCity->isVisible(getTeam(), false) && iPathTurns < 6)
								{
									FAssert(iEnemyDefence != -1);
									if (iOffenceEnRoute > iEnemyDefence/3 && iOffenceEnRoute < iEnemyDefence)
									{
										iValue *= 100 + (9 * iTotalOffence > 10 * iEnemyDefence ? 30 : 15);
										iValue /= 100;
									}
									else if (iOurOffence > iEnemyDefence)
									{
										// dont' boost it by too much, otherwise human players will exploit us. :(
										int iCap = 100 + 100 * (6 - iPathTurns) / 5;
										iValue *= std::min(iCap, 100 * iOurOffence / std::max(1, iEnemyDefence));
										iValue /= 100;
										// an additional bonus if we're already adjacent
										// (we can afford to be generous with this bonus, because the enemy has no time to bring in reinforcements)
										if (iPathTurns <= 1)
										{
											iValue *= std::min(300, 150 * iOurOffence / std::max(1, iEnemyDefence));
											iValue /= 100;
										}
									}
								}
								// Reduce the value if we can see, or remember, that the city is well defended.
								// Note. This adjustment can be more heavy handed because it is harder to feign strong defence than weak defence.
								iEnemyDefence = GET_TEAM(getTeam()).AI_getStrengthMemory(pLoopCity->plot());
								if (iEnemyDefence > iTotalOffence)
								{
									// a more sensitive adjustment than usual (w/ modifier on the denominator), so as not to be too deterred before bombarding.
									iEnemyDefence *= 130;
									iEnemyDefence /= 130 + (bombardRate() > 0 ? pLoopCity->getDefenseModifier(false) : 0);
									WarPlanTypes eWarPlan = GET_TEAM(kOwner.getTeam()).AI_getWarPlan(pLoopCity->getTeam());
									// If we aren't fully committed to the war, then focus on taking easy cities - but try not to be completely predictable.
									bool bCherryPick = eWarPlan == WARPLAN_LIMITED || eWarPlan == WARPLAN_PREPARING_LIMITED || eWarPlan == WARPLAN_DOGPILE;
									bCherryPick = bCherryPick && (AI_unitBirthmarkHash(GC.getGameINLINE().getElapsedGameTurns()/4) % 4);

									int iBase = bCherryPick ? 100 : 110;
									if (100 * iEnemyDefence > iBase * iTotalOffence) // an uneven comparison, just in case we can get some air support or other help somehow.
									{
										iValue *= bCherryPick
											? std::max(20, (3 * iBase * iTotalOffence - iEnemyDefence) / (2*iEnemyDefence))
											: std::max(33, iBase * iTotalOffence / iEnemyDefence);
										iValue /= 100;
									}
								}
								// A const-random component, so that the AI doesn't always go for the same city.
								iValue *= 80 + AI_unitPlotHash(pLoopCity->plot()) % 41;
								iValue /= 100;

								iValue *= 1000;

								// If city is minor civ, less interesting
								if (GET_PLAYER(pLoopCity->getOwnerINLINE()).isMinorCiv() || GET_PLAYER(pLoopCity->getOwnerINLINE()).isBarbarian())
								{
									//iValue /= 2;
									iValue /= 3; // K-Mod
								}

								// If stack has poor bombard, direct towards lower defense cities
								//iPathTurns += std::min(12, getGroup()->getBombardTurns(pLoopCity)/4);
								//iPathTurns += bombardRate() > 0 ? std::min(5, getGroup()->getBombardTurns(pLoopCity)/3) : 0; // K-Mod
								// (already taken into account.)

								iValue /= 8 + iPathTurns*iPathTurns; // was 4+

								if (iValue > iBestValue)
								{
									iBestValue = iValue;
									pBestCity = pLoopCity;
								}
							}
						} // end if revealed.
						// K-Mod. If no city in the area is revealed,
						// then assume the AI is able to deduce the position of the closest city.
						else if (iBestValue == 0 && !pLoopCity->isBarbarian() && (!pBestCity ||
							stepDistance(getX_INLINE(), getY_INLINE(), pBestCity->getX_INLINE(), pBestCity->getY_INLINE()) >
							stepDistance(getX_INLINE(), getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE())))
						{
							if (generatePath(pLoopCity->plot(), iFlags, true, 0, iMaxPathTurns))
								pBestCity = pLoopCity;
						}
						// K-Mod end
					}
				}
			}
		}
	}

	return pBestCity;
}

// MOD - START - RI - City Attack Stack Composition
// Helpers for steering the composition of AI city attack stacks, built around the capability
// predicate CvPlayerAI::AI_isCapableCityAttacker. They drive the AI_omniGroup join gate, the
// AI_attackCityMove launch floor and trim, and the naval assault cargo floor.

// Number of units in the group that are capable city attackers per CvPlayerAI::AI_isCapableCityAttacker.
static int countCapableCityAttackers(const CvSelectionGroup* pGroup)
{
	const CvPlayerAI& kOwner = GET_PLAYER(pGroup->getOwnerINLINE());
	int iCount = 0;
	CLLNode<IDInfo>* pUnitNode = pGroup->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pGroup->nextUnitNode(pUnitNode);
		if (pLoopUnit != NULL && kOwner.AI_isCapableCityAttacker(pLoopUnit->getUnitType(), pLoopUnit->area()))
		{
			iCount++;
		}
	}
	return iCount;
}

// MOD - START - RI - Siege Allowance
static void ca_addGroupUnits(const CvSelectionGroup* pGroup, std::vector<CvUnit*>& aUnits)
{
	for (CLLNode<IDInfo>* pNode = pGroup->headUnitNode(); pNode != NULL; pNode = pGroup->nextUnitNode(pNode))
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		if (pLoopUnit != NULL)
			aUnits.push_back(pLoopUnit);
	}
}

// Composition of a (prospective) city attack force for the capable-attacker floor. A stack needs its siege, but
// siege is never a capable attacker, so counting it as junk made every rule fight the siege train: the floor
// refused it at home and the trim stripped it out again. Siege up to the per-stack allowance (AI_siegeWanted,
// sized on the force's other units) now counts as neither capable nor junk; siege beyond it is junk as before.
// The first siege units in list order are the allowed ones. Returns how many siege units were allowed.
static int ca_siegeNeutralComposition(const std::vector<CvUnit*>& aUnits, const CvPlayerAI& kOwner, int& iCapable, int& iTotal)
{
	int iSiege = 0;
	int iNonSiege = 0;
	UnitTypes eSiege = NO_UNIT;
	for (size_t i = 0; i < aUnits.size(); i++)
	{
		if (aUnits[i]->bombardRate() > 0)
		{
			iSiege++;
			if (eSiege == NO_UNIT)
				eSiege = aUnits[i]->getUnitType();
		}
		else
		{
			iNonSiege++;
		}
	}
	int iAllowed = std::min(iSiege, kOwner.AI_siegeWanted(iNonSiege, eSiege));

	iCapable = 0;
	iTotal = 0;
	int iSiegeSeen = 0;
	for (size_t i = 0; i < aUnits.size(); i++)
	{
		if (aUnits[i]->bombardRate() > 0 && iSiegeSeen < iAllowed)
		{
			iSiegeSeen++;
			continue;
		}
		iTotal++;
		if (kOwner.AI_isCapableCityAttacker(aUnits[i]->getUnitType(), aUnits[i]->area()))
			iCapable++;
	}
	return iAllowed;
}
// MOD - END - RI - Siege Allowance

// Units that can actually take a city: can attack (not onlyDefensive), can capture (not noCapture),
// and can deliver the killing blow (combatLimit >= 100). Bombard-only artillery, siege and tanks fail.
static int countCaptureCapable(const CvSelectionGroup* pGroup)
{
	int iCount = 0;
	CLLNode<IDInfo>* pUnitNode = pGroup->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pGroup->nextUnitNode(pUnitNode);
		if (pLoopUnit != NULL && pLoopUnit->canAttack() && !pLoopUnit->isNoCapture()
			&& pLoopUnit->combatLimit() >= 100)
		{
			iCount++;
		}
	}
	return iCount;
}

// A join/merge into a city attack stack must not push its share of capable city attackers below
// AI_CITY_ATTACK_STACK_MIN_CAPABLE_PERCENT. Exempt for barbarians (limited unit pool) and under
// AI_STRATEGY_CRUSH (deliberately throwing everything we have, composition is moot). One non-capable
// unit is always allowed, so a small gathering nucleus can still pick up its first escort.
bool CvUnitAI::AI_allowCityAttackStackJoin(const CvSelectionGroup* pTargetGroup, bool bMergeGroups) const
{
	if (isBarbarian())
	{
		return true;
	}

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	if (kOwner.AI_isDoStrategy(AI_STRATEGY_CRUSH))
	{
		return true;
	}

	// MOD - START - RI - Siege Allowance: all three compositions count siege within the allowance as neutral
	std::vector<CvUnit*> aJoining;
	if (bMergeGroups)
		ca_addGroupUnits(getGroup(), aJoining);
	else
		aJoining.push_back(const_cast<CvUnitAI*>(this));
	std::vector<CvUnit*> aTarget;
	ca_addGroupUnits(pTargetGroup, aTarget);
	std::vector<CvUnit*> aCombined(aJoining);
	aCombined.insert(aCombined.end(), aTarget.begin(), aTarget.end());

	int iJoiningTotal, iJoiningCapable, iTargetTotal, iTargetCapable, iTotal, iCapable;
	ca_siegeNeutralComposition(aJoining, kOwner, iJoiningCapable, iJoiningTotal);
	ca_siegeNeutralComposition(aTarget, kOwner, iTargetCapable, iTargetTotal);
	ca_siegeNeutralComposition(aCombined, kOwner, iCapable, iTotal);

	// Adding only capable units can never lower the ratio - nor can siege the combined force still has room for.
	if (iJoiningCapable == iJoiningTotal || iTotal - iCapable <= iTargetTotal - iTargetCapable)
	{
		return true;
	}
	// MOD - START - RI - Capable Joiner
	// A joiner that itself meets the floor cannot worsen the target: the combined share lies between the two. If the
	// target is below the floor the merge lifts it, and the home trim then sheds the rest. Run 7: a composition-OK
	// SIZE group stood on the same plot as a bigger junk-heavy group, neither able to join the other (379 pairs).
	if (iJoiningCapable > 0 && 100 * iJoiningCapable >= AI_CITY_ATTACK_STACK_MIN_CAPABLE_PERCENT * iJoiningTotal)
	{
		return true;
	}
	// MOD - END - RI - Capable Joiner
	// MOD - END - RI - Siege Allowance

	if (iTotal - iCapable <= 1)
	{
		return true;
	}

	if (100 * iCapable >= AI_CITY_ATTACK_STACK_MIN_CAPABLE_PERCENT * iTotal)
	{
		return true;
	}

	// Below the floor: still allow merges that don't worsen either side's capable share, so
	// equal-quality fragments (e.g. two attrition-hit stacks) can recombine. The launch floor in
	// AI_attackCityMove keeps the result from marching while below par, and the home-territory
	// trim sheds its excess junk once regrouped.
	return iCapable * iTargetTotal >= iTargetCapable * iTotal
		&& iCapable * iJoiningTotal >= iJoiningCapable * iTotal;
}

// Split non-capable units off the group until it meets the capable-attacker floor. Never splits
// this unit itself, and does nothing when the group has no capable core to trim down to (an
// all-junk group stays together as de facto garrison -- the launch floor keeps it home anyway).
// Split units form their own groups and get fresh orders on their next AI update.
void CvUnitAI::AI_trimNonCapableCityAttackers()
{
	CvSelectionGroup* pGroup = getGroup();
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());

	// MOD - START - RI - Trim Recomputes Siege Allowance
	// Each split can shrink the siege allowance (it is sized on the non-siege units), turning allowed siege back
	// into junk. Counting the allowance once and just decrementing iTotal stopped the trim at a ratio the stack
	// no longer had; AI_allowCityAttackStackJoin, which recomputes, then readmitted the split unit, and every
	// readmission woke the waiting stack - the turn-1285 relivelock. Recompute after every split.
	// Bounded: each step removes one unit or stops.
	while (true)
	{
		// MOD - START - RI - Siege Allowance: the allowed siege is kept and left out of the ratio
		std::vector<CvUnit*> aUnits;
		ca_addGroupUnits(pGroup, aUnits);
		int iTotal, iCapable;
		int iAllowedSiege = ca_siegeNeutralComposition(aUnits, kOwner, iCapable, iTotal);
		if (iCapable == 0 || 100 * iCapable >= AI_CITY_ATTACK_STACK_MIN_CAPABLE_PERCENT * iTotal)
		{
			return;
		}

		CvUnit* pSplit = NULL;
		int iSiegeSeen = 0;
		for (size_t iU = 0; iU < aUnits.size(); iU++)
		{
			CvUnit* pLoopUnit = aUnits[iU];
			if (pLoopUnit->bombardRate() > 0 && iSiegeSeen < iAllowedSiege)
			{
				iSiegeSeen++; // same units ca_siegeNeutralComposition left out (first in list order)
				continue;
			}
			// MOD - END - RI - Siege Allowance

			if (pLoopUnit != this
				&& !kOwner.AI_isCapableCityAttacker(pLoopUnit->getUnitType(), pLoopUnit->area()))
			{
				pSplit = pLoopUnit;
				break;
			}
		}
		if (pSplit == NULL)
		{
			return;
		}
		pSplit->joinGroup(NULL);
	}
	// MOD - END - RI - Trim Recomputes Siege Allowance
}
// MOD - END - RI - City Attack Stack Composition


// MOD - START - RI - City Assault Feeder
// Spearhead priority of a unit: capable city-attackers, then siege (collateral) and ranged (standoff
// fire) belong at the gate; plain soakers are shed first (they become the feeder's shield/reserve).
static int ca_spearheadScore(const CvUnit* pU, const CvPlayerAI& kOwner)
{
	int s = 0;
	if (kOwner.AI_isCapableCityAttacker(pU->getUnitType(), pU->area())) s += 4;
	if (pU->bombardRate() > 0) s += 2;
	if (pU->isRangeStrikeCapable()) s += 2;
	if (pU->baseMoves() >= 2) s += 1;
	return s;
}
static bool ca_scoreLess(const std::pair<int,CvUnit*>& a, const std::pair<int,CvUnit*>& b)
{
	return a.first < b.first;
}

// Combined post-bombard strength (as a % of the city's defence, like iComparePostBombard) of EVERY one of
// our ATTACK_CITY groups standing within iRange tiles of the city. iRange 1 (adjacent) is the whole force that
// can strike this turn - the gate for the simultaneous multi-plot assault. iRange 2 is the force on the scene,
// used to appraise whether to hold or retreat (MOD - RI - Collective Assault Appraisal).
int CvUnitAI::AI_cityAssaultCombinedCompare(const CvCity* pCity, int iRange) const
{
	if (pCity == NULL)
		return 0;
	CvPlot* pCityPlot = pCity->plot();
	int iOur = 0;
	std::vector<int> aSeen;
	for (int iDX = -iRange; iDX <= iRange; iDX++)
	for (int iDY = -iRange; iDY <= iRange; iDY++)
	{
		CvPlot* pAdj = plotXY(pCityPlot->getX_INLINE(), pCityPlot->getY_INLINE(), iDX, iDY);
		if (pAdj == NULL || pAdj == pCityPlot) continue;
		CLLNode<IDInfo>* pn = pAdj->headUnitNode();
		while (pn != NULL)
		{
			CvUnit* pU = ::getUnit(pn->m_data);
			pn = pAdj->nextUnitNode(pn);
			if (pU == NULL || pU->getTeam() != getTeam()) continue;
			CvSelectionGroup* pG = pU->getGroup();
			if (pG == NULL || pG->getHeadUnit() == NULL) continue;
			if (pG->getHeadUnit()->AI_getUnitAIType() != UNITAI_ATTACK_CITY) continue;
			bool bSeen = false;
			for (int j = 0; j < (int)aSeen.size(); j++) { if (aSeen[j] == pG->getID()) { bSeen = true; break; } }
			if (bSeen) continue;
			aSeen.push_back(pG->getID());
			iOur += pG->AI_sumStrength(pCityPlot, DOMAIN_LAND, true);
		}
	}
	if (iOur <= 0)
		return 0;

	int iDef = GET_PLAYER(getOwnerINLINE()).AI_localDefenceStrength(pCityPlot, NO_TEAM, DOMAIN_LAND, 0);
	int iCompare = 100 * iOur / std::max(1, iDef);
	// post-bombard adjustment, mirroring AI_attackCityMove's iComparePostBombard math
	int iBombardTurns = getGroup()->getBombardTurns((CvCity*)pCity);
	int iDefMod = pCity->getDefenseModifier(false);
	int iReduced = iDefMod * std::min(20, iBombardTurns) / 20;
	int iBase = 210 + (pCityPlot->isHills() ? GC.getHILLS_EXTRA_DEFENSE() : 0);
	return iCompare * iBase / std::max(1, iBase + iReduced - iDefMod);
}

// Over-cap stack at the gate -> spread it across the usable tiles around the city (<= iCap on each) so the
// whole force can strike simultaneously with no congestion penalty. Sub-stacks are tagged MISSIONAI_REINFORCE
// (merge-excluded, driven by AI_cityAssaultCoAttack). The gate group holds this turn while they position.
// Returns true if a spread happened.
bool CvUnitAI::AI_cityAssaultSpread(CvCity* pTargetCity, int iCap)
{
	CvSelectionGroup* pGroup = getGroup();
	if (pTargetCity == NULL || getDomainType() != DOMAIN_LAND || iCap < 1 || pGroup->getNumUnits() <= iCap)
		return false;
	CvPlot* pCityPlot = pTargetCity->plot();

	// MOD - RI - City Assault Spread Gate: a garrison that outnumbers our whole stack is congested at least as
	// badly as we are, and splitting only hands it smaller targets - in both test saves the split halves fell
	// below the ratio and retreated. Keep the stack whole against a bigger garrison.
	if (pCityPlot->getNumVisibleEnemyDefenders(this) > pGroup->getNumUnits())
		return false;

	// first congestion level = smallest sub-stack worth splitting off (dynamic, per-team)
	int iMinSub = RI_congestionOnset(getTeam(), false);
	if (iMinSub == MAX_INT || iMinSub < 1) iMinSub = 1;

	// usable OTHER tiles that have real congestion headroom: only split to a tile where the sub-stack lands
	// uncongested (room for at least a viable stack after counting who's already standing there), so the split
	// actually buys a congestion benefit rather than just relocating the penalty.
	std::vector<CvPlot*> aTiles;
	std::vector<int> aHead;
	for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		CvPlot* pAdj = plotDirection(pCityPlot->getX_INLINE(), pCityPlot->getY_INLINE(), (DirectionTypes)iI);
		if (pAdj == NULL || pAdj == plot()) continue;
		if (pAdj->area() != area() || !AI_plotValid(pAdj) || pAdj->isVisibleEnemyUnit(this)) continue;
		int iHead = iCap - pAdj->getCombatUnitDomainCount(getTeam(), DOMAIN_LAND);
		if (iHead < iMinSub) continue; // no uncongested room here -> splitting to it buys nothing
		aTiles.push_back(pAdj);
		aHead.push_back(iHead);
	}
	if (aTiles.empty())
		return false; // no tile can take a beneficial sub-stack -> attack piled up

	int iOverflow = pGroup->getNumUnits() - iCap;
	int iNeedPos = (pGroup->getNumUnits() + iCap - 1) / iCap; // positions to get every tile <= iCap
	int iSubTiles = std::min((int)aTiles.size(), iNeedPos - 1);
	iSubTiles = std::min(iSubTiles, iOverflow / iMinSub);      // each sub-stack >= the first congestion level
	if (iSubTiles < 1)
		return false;

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	std::vector<std::pair<int,CvUnit*> > aUnits;
	CLLNode<IDInfo>* pNode = pGroup->headUnitNode();
	while (pNode != NULL)
	{
		CvUnit* pU = ::getUnit(pNode->m_data);
		pNode = pGroup->nextUnitNode(pNode);
		if (pU == NULL || pU == this) continue; // the head anchors the gate stack
		aUnits.push_back(std::make_pair(ca_spearheadScore(pU, kOwner), pU));
	}
	std::sort(aUnits.begin(), aUnits.end(), ca_scoreLess); // ascending -> best taken from the back

	std::vector<CvSelectionGroup*> aSub(iSubTiles, (CvSelectionGroup*)NULL);
	int iGateKept = 1; // this unit stays on the gate
	int iRR = 0;
	for (int i = (int)aUnits.size() - 1; i >= 0; i--) // best first
	{
		CvUnit* pU = aUnits[i].second;
		if (iGateKept < iCap) { iGateKept++; continue; } // fill the gate to the cap first
		// deal to a sub-tile round-robin, skipping full ones
		for (int tries = 0; tries < iSubTiles; tries++)
		{
			int t = iRR % iSubTiles; iRR++;
			int iCur = (aSub[t] == NULL) ? 0 : aSub[t]->getNumUnits();
			if (iCur < aHead[t])
			{
				pU->joinGroup(aSub[t]);
				if (aSub[t] == NULL) aSub[t] = pU->getGroup();
				break;
			}
		}
	}

	int iSpread = 0;
	for (int t = 0; t < iSubTiles; t++)
	{
		if (aSub[t] == NULL) continue;
		aSub[t]->pushMission(MISSION_MOVE_TO, aTiles[t]->getX_INLINE(), aTiles[t]->getY_INLINE(), MOVE_AVOID_ENEMY_WEIGHT_2, false, false, MISSIONAI_REINFORCE, aTiles[t]);
		iSpread++;
	}
	if (iSpread == 0)
		return false;

	// gate holds this turn while the sub-stacks position; it strikes via the combined gate next turn.
	pGroup->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_ASSAULT, pCityPlot);
	return true;
}

// A spread sub-stack (MISSIONAI_REINFORCE, land, an adjacent staging tile as its mission plot): move to its
// tile, then join the simultaneous strike once the COMBINED adjacent force clears the ratio. Returns false
// when the target city is gone / unreachable, so the group falls back to normal AI_attackCityMove behaviour.
bool CvUnitAI::AI_cityAssaultCoAttack()
{
	CvSelectionGroup* pGroup = getGroup();
	if (getDomainType() != DOMAIN_LAND || pGroup->AI_getMissionAIType() != MISSIONAI_REINFORCE)
		return false;
	CvPlot* pTile = pGroup->AI_getMissionAIPlot();
	if (pTile == NULL)
		return false;

	CvCity* pCity = NULL; // the enemy city this staging tile is adjacent to
	for (int iI = 0; iI < NUM_DIRECTION_TYPES && pCity == NULL; iI++)
	{
		CvPlot* pAdj = plotDirection(pTile->getX_INLINE(), pTile->getY_INLINE(), (DirectionTypes)iI);
		if (pAdj != NULL && pAdj->getPlotCity() != NULL && isEnemy(pAdj->getPlotCity()->getTeam(), pAdj))
			pCity = pAdj->getPlotCity();
	}
	if (pCity == NULL)
		return false; // city taken / gone -> resume normal behaviour

	// MOD - START - RI - City Assault Spread Release
	// The combined strike needs the gate stack we were split from. If no ATTACK_CITY group of ours other than a
	// spread sub-stack is still within 2 tiles of the city (the gate may sit 2 out), it has withdrawn or died, and
	// holding here only bleeds us out at the walls. Drop the reservation and let normal behaviour take over.
	bool bSpearhead = false;
	for (int iDX = -2; iDX <= 2 && !bSpearhead; iDX++)
	{
		for (int iDY = -2; iDY <= 2 && !bSpearhead; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(pCity->getX_INLINE(), pCity->getY_INLINE(), iDX, iDY);
			if (pLoopPlot == NULL)
				continue;
			for (CLLNode<IDInfo>* pNode = pLoopPlot->headUnitNode(); pNode != NULL && !bSpearhead; pNode = pLoopPlot->nextUnitNode(pNode))
			{
				CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
				if (pLoopUnit == NULL || pLoopUnit->getTeam() != getTeam())
					continue;
				CvSelectionGroup* pLoopGroup = pLoopUnit->getGroup();
				if (pLoopGroup == pGroup || pLoopGroup->getHeadUnit() == NULL)
					continue;
				if (pLoopGroup->getHeadUnit()->AI_getUnitAIType() == UNITAI_ATTACK_CITY
					&& pLoopGroup->AI_getMissionAIType() != MISSIONAI_REINFORCE)
				{
					bSpearhead = true;
				}
			}
		}
	}
	if (!bSpearhead)
	{
		pGroup->AI_setMissionAI(NO_MISSIONAI, NULL, NULL);
		return false;
	}
	// MOD - END - RI - City Assault Spread Release

	if (!atPlot(pTile))
	{
		if (generatePath(pTile, MOVE_AVOID_ENEMY_WEIGHT_2, true, NULL, 4))
		{
			pGroup->pushMission(MISSION_MOVE_TO, pTile->getX_INLINE(), pTile->getY_INLINE(), MOVE_AVOID_ENEMY_WEIGHT_2, false, false, MISSIONAI_REINFORCE, pTile);
			return true;
		}
		return false; // can't reach the assigned tile -> drop the reservation
	}

	int iRatio = GC.getBBAI_ATTACK_CITY_STACK_RATIO();
	int iCombined = AI_cityAssaultCombinedCompare(pCity);
	if (iCombined >= iRatio)
	{
		if (AI_stackAttackCity(1)) // combined gate validated; strike regardless of our own size
			return true;
	}
	pGroup->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_REINFORCE, pTile); // hold, keep the reservation
	return true;
}
// MOD - END - RI - City Assault Feeder

// Returns true if a mission was pushed...
bool CvUnitAI::AI_goToTargetCity(int iFlags, int iMaxPathTurns, CvCity* pTargetCity )
{
	PROFILE_FUNC();

	CvPlot* pAdjacentPlot;
	CvPlot* pBestPlot;
	CvPlot* pEndTurnPlot = NULL; // K-Mod
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iI;

	if( pTargetCity == NULL )
	{
		pTargetCity = AI_pickTargetCity(iFlags, iMaxPathTurns);
	}

	if (pTargetCity != NULL)
	{
		PROFILE("CvUnitAI::AI_targetCity plot attack");
		iBestValue = 0;
		pBestPlot = NULL;

		if (0 == (iFlags & MOVE_THROUGH_ENEMY))
		{
			for (iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
			{
				pAdjacentPlot = plotDirection(pTargetCity->getX_INLINE(), pTargetCity->getY_INLINE(), ((DirectionTypes)iI));

				if (pAdjacentPlot != NULL)
				{
					if (AI_plotValid(pAdjacentPlot))
					{
						if (!(pAdjacentPlot->isVisibleEnemyUnit(this))) // K-Mod TODO: consider fighting for the best plot.
						{
							if (generatePath(pAdjacentPlot, iFlags, true, &iPathTurns, iMaxPathTurns))
							{
								if( iPathTurns <= iMaxPathTurns )
								{
									iValue = std::max(0, (pAdjacentPlot->defenseModifier(getTeam(), false) + 100));
									// MOD - START - RI - Fort Aid AI
									// a fort adjacent to the target city is a prime assault base: aid keeps working when we attack out of it
									iValue += pAdjacentPlot->AI_improvementAidStrengthEstimate(this);
									// MOD - END - RI - Fort Aid AI

									if (!(pAdjacentPlot->isRiverCrossing(directionXY(pAdjacentPlot, pTargetCity->plot()))))
									{
										iValue += (12 * -(GC.getRIVER_ATTACK_MODIFIER()));
									}

									if (!isEnemy(pAdjacentPlot->getTeam(), pAdjacentPlot))
									{
										iValue += 100;                                
									}

									if( atPlot(pAdjacentPlot) )
									{
										iValue += 50;
									}

									iValue = std::max(1, iValue);

									iValue *= 1000;

									iValue /= (iPathTurns + 1);

									if (iValue > iBestValue)
									{
										iBestValue = iValue;
										//pBestPlot = getPathEndTurnPlot();
										// K-Mod
										pBestPlot = pAdjacentPlot;
										pEndTurnPlot = getPathEndTurnPlot();
										// K-Mod end
									}
								}
							}
						}
					}
				}
			}
		}
		else
		{
			pBestPlot =  pTargetCity->plot();
			// K-mod. As far as I know, nothing actually uses this flag here.. but that doesn't mean we should let the code be wrong.
			if (!generatePath(pBestPlot, iFlags, true, &iPathTurns, iMaxPathTurns) || iPathTurns > iMaxPathTurns)
				return false;
			pEndTurnPlot = getPathEndTurnPlot();
			// K-mod end
		}

		if (pBestPlot != NULL)
		{
			FAssert(!(pTargetCity->at(pEndTurnPlot)) || 0 != (iFlags & MOVE_THROUGH_ENEMY)); // no suicide missions...
			// K-Mod note: it may be possible for this assert to fail if the city is so weak that ATTACK_STACK_MOVE would choose to just walk through it.
			if (!atPlot(pEndTurnPlot))
			{
				//getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), iFlags);
				// K-Mod
				if (AI_considerPathDOW(pEndTurnPlot, iFlags))
				{
					// regenerate the path, just incase we want to take a different route after the DOW
					// (but don't bother recalculating the best destination)
					// Note. if the best destination happens to be on the border, and have a stack of defenders on it, this will make us attack them.\
					// That's bad. I'll try to fix that in the future.
					if (!generatePath(pBestPlot, iFlags, false))
						return false;
					pEndTurnPlot = getPathEndTurnPlot();
				}
				// I'm going to use MISSIONAI_ASSAULT signal to our spies and other units that we're attacking this city.
				getGroup()->pushMission(MISSION_MOVE_TO, pEndTurnPlot->getX_INLINE(), pEndTurnPlot->getY_INLINE(), iFlags, false, false, MISSIONAI_ASSAULT, pTargetCity->plot());
				// K-Mod end
				return true;
			}
		}
	}

	return false;
}

bool CvUnitAI::AI_pillageAroundCity(CvCity* pTargetCity, int iBonusValueThreshold, int iFlags, int iMaxPathTurns)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestPillagePlot;
	int iPathTurns;
	int iValue;
	int iBestValue;

	iBestValue = 0;
	pBestPlot = NULL;
	pBestPillagePlot = NULL;

	// K-Mod
	if (!isEnemy(pTargetCity->getTeam()) && !getGroup()->AI_isDeclareWar(pTargetCity->plot()))
	{
		return false;
	}
	// K-Mod end

	for( int iI = 0; iI < NUM_CITY_PLOTS; iI++ )
	{
		pLoopPlot = pTargetCity->getCityIndexPlot(iI);

		if (pLoopPlot != NULL)
		{
			if (AI_plotValid(pLoopPlot) && !(pLoopPlot->isBarbarian()))
			{
				if (potentialWarAction(pLoopPlot) && (pLoopPlot->getTeam() == pTargetCity->getTeam()))
				{
                    if (canPillage(pLoopPlot))
                    {
                        if (!(pLoopPlot->isVisibleEnemyUnit(this)))
                        {
                            if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_PILLAGE, getGroup()) == 0)
                            {
                                if (generatePath(pLoopPlot, iFlags, true, &iPathTurns, iMaxPathTurns))
                                {
									if (getPathFinder().GetFinalMoves() == 0)
                                    {
                                        iPathTurns++;
                                    }

                                    if ( iPathTurns <= iMaxPathTurns )
                                    {
                                        iValue = AI_pillageValue(pLoopPlot, iBonusValueThreshold);

										iValue *= 1000 + 30*(pLoopPlot->defenseModifier(getTeam(),false));

                                        //iValue /= (iPathTurns + 1);
										iValue /= std::max(1, iPathTurns); // K-Mod

										// if not at war with this plot owner, then devalue plot if we already inside this owner's borders
										// (because declaring war will pop us some unknown distance away)
										if (!isEnemy(pLoopPlot->getTeam()) && plot()->getTeam() == pLoopPlot->getTeam())
										{
											iValue /= 10;
										}

                                        if (iValue > iBestValue)
                                        {
                                            iBestValue = iValue;
                                            pBestPlot = getPathEndTurnPlot();
                                            pBestPillagePlot = pLoopPlot;
                                        }
                                    }
                                }
                            }
                        }
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestPillagePlot != NULL))
	{
		/* original code
		if (atPlot(pBestPillagePlot) && !isEnemy(pBestPillagePlot->getTeam()))
		{
			//getGroup()->groupDeclareWar(pBestPillagePlot, true);
			// rather than declare war, just find something else to do, since we may already be deep in enemy territory
			return false;
		} */ // disabled by K-Mod. (also see new code at top.)
		// K-Mod
		FAssert(getGroup()->AI_isDeclareWar());
		
		if (!isEnemy(pBestPillagePlot->getTeam()))
		{
			CvTeamAI& kOurTeam = GET_TEAM(getTeam());
			TeamTypes eTargetTeam = pBestPillagePlot->getTeam();
			
			if (kOurTeam.AI_isSneakAttackReady(eTargetTeam) && kOurTeam.canDeclareWar(eTargetTeam) && kOurTeam.getPower(false) < GET_TEAM(eTargetTeam).getPower(false))
			// Do NOT poke the bear just to do some pillaging
			{
				return false;
			}
		}
		
		if (AI_considerPathDOW(pBestPlot, iFlags))
		{
			if (!generatePath(pBestPillagePlot, iFlags, true, &iPathTurns))
				return false;
			pBestPlot = getPathEndTurnPlot();
		}
		// K-Mod end
		
		if (atPlot(pBestPillagePlot))
		{
			//if (isEnemy(pBestPillagePlot->getTeam()))
			FAssert(isEnemy(pBestPillagePlot->getTeam())); // K-Mod
			{
				getGroup()->pushMission(MISSION_PILLAGE, -1, -1, 0, false, false, MISSIONAI_PILLAGE, pBestPillagePlot);
				return true;
			}
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), iFlags, false, false, MISSIONAI_PILLAGE, pBestPillagePlot);
			return true;
		}
	}

	return false;
}

// Returns true if a mission was pushed...
// This function has been completely rewriten (and greatly simplified) for K-Mod
bool CvUnitAI::AI_bombardCity()
{
	// check if we need to declare war before bombarding!
	for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		CvPlot* pLoopPlot = plotDirection(plot()->getX_INLINE(), plot()->getY_INLINE(), ((DirectionTypes)iI));

		if (pLoopPlot != NULL && pLoopPlot->isCity())
		{
			AI_considerDOW(pLoopPlot);
			break; // assume there can only be one city adjacent to us.
		}
	}

	// MOD - START - RI - Bombard Before Range Strike: any unit in the stack can bombard, not only the head
	// (the head is often a melee unit, which made the whole siege train skip bombarding)
	CvUnit* pBombarder = NULL;
	for (CLLNode<IDInfo>* pNode = getGroup()->headUnitNode(); pNode != NULL && pBombarder == NULL; pNode = getGroup()->nextUnitNode(pNode))
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		if (pLoopUnit != NULL && pLoopUnit->canBombard(plot()))
			pBombarder = pLoopUnit;
	}
	if (pBombarder == NULL)
		return false;

	CvCity* pBombardCity = pBombarder->bombardTarget(plot());
	// MOD - END - RI - Bombard Before Range Strike

	FAssertMsg(pBombardCity != NULL, "BombardCity is not assigned a valid value");

	int iAttackOdds = getGroup()->AI_attackOdds(pBombardCity->plot(), true);
	int iBase = GC.getBBAI_SKIP_BOMBARD_BASE_STACK_RATIO();
	int iMin = GC.getBBAI_SKIP_BOMBARD_MIN_STACK_RATIO();
	int iBombardTurns = getGroup()->getBombardTurns(pBombardCity);
	iBase = (iBase * (GC.getMAX_CITY_DEFENSE_DAMAGE()-pBombardCity->getDefenseDamage()) + iMin * pBombardCity->getDefenseDamage())/std::max(1, GC.getMAX_CITY_DEFENSE_DAMAGE());
	int iThreshold = (iBase * (100 - iAttackOdds) + (1 + iBombardTurns/2) * iMin * iAttackOdds) / (100 + (iBombardTurns/2) * iAttackOdds);
	int iComparison = getGroup()->AI_compareStacks(pBombardCity->plot(), true);

	if (iComparison > iThreshold)
	{
		if( gUnitLogLevel > 2 ) logBBAI("      Stack skipping bombard of %S with compare %d, starting odds %d, bombard turns %d, threshold %d", pBombardCity->getName().GetCString(), iComparison, iAttackOdds, iBombardTurns, iThreshold);
		return false;
	}
	
	// Weirdly enough, this wasn't checked - it was possible to get "true" on a city with 0 defenses
	if (iBombardTurns == 0)
	{
		return false;
	}
    

	//getGroup()->pushMission(MISSION_BOMBARD);
	getGroup()->pushMission(MISSION_BOMBARD, -1, -1, 0, false, false, MISSIONAI_ASSAULT, pBombardCity->plot()); // K-Mod
	return true;
}

// Returns true if a mission was pushed...
// This function has been been heavily edited for K-Mod.
bool CvUnitAI::AI_cityAttack(int iRange, int iOddsThreshold, int iFlags, bool bFollow)
{
	PROFILE_FUNC();

	FAssert(canMove());

	int iSearchRange = bFollow ? 1 : AI_searchRange(iRange);
	bool bDeclareWar = iFlags & MOVE_DECLARE_WAR;

	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;

	for (int iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (int iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (AI_plotValid(pLoopPlot))
				{
					if (pLoopPlot->isCity() && (bDeclareWar ? AI_potentialEnemy(pLoopPlot->getTeam(), pLoopPlot) : isEnemy(pLoopPlot->getTeam(), pLoopPlot)))
					{
						// MOD - START - RI - Fort Assault Restraint
						if (!AI_mayAssaultFortWithGroup(pLoopPlot))
						{
							continue;
						}
						// MOD - END - RI - Fort Assault Restraint
						int iPathTurns;
						if (!atPlot(pLoopPlot) && (bFollow ? canMoveOrAttackInto(pLoopPlot, bDeclareWar) : generatePath(pLoopPlot, iFlags, true, &iPathTurns, iRange)))
						{
							int iValue = pLoopPlot->getNumVisiblePotentialEnemyDefenders(this) == 0 ? 100 : AI_getWeightedOdds(pLoopPlot, true);

							if (iValue >= iOddsThreshold)
							{
								if (iValue > iBestValue)
								{
									iBestValue = iValue;
									pBestPlot = ((bFollow) ? pLoopPlot : getPathEndTurnPlot());
									FAssert(!atPlot(pBestPlot));
								}
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		// K-Mod
		if (AI_considerPathDOW(pBestPlot, iFlags))
		{
			// after DOW, we might not be able to get to our target this turn... but try anyway.
			if (!generatePath(pBestPlot, iFlags, false))
				return false;
			if (bFollow && pBestPlot != getPathEndTurnPlot())
				return false;
			pBestPlot = getPathEndTurnPlot();
		}
		if (bFollow && pBestPlot->getNumVisiblePotentialEnemyDefenders(this) == 0)
		{
			FAssert(pBestPlot->getPlotCity() != 0);
			// we need to ungroup this unit so that we can move into the city.
			joinGroup(0);
			bFollow = false;
		}
		// K-Mod end
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), iFlags | (bFollow ? MOVE_DIRECT_ATTACK | MOVE_SINGLE_ATTACK : 0));
		return true;
	}

	return false;
}

// Returns true if a mission was pushed...
// This function has been been writen for K-Mod. (it started getting messy, so I deleted most of the old code)
// bFollow implies AI_follow conditions - ie. not everyone in the group can move, and this unit might not be the group leader.
// MOD - START - RI - Fort Assault Restraint
// May THIS group attack pPlot? Normally a fort-defended plot needs a gunpowder attacker in the group, but a stack that
// overwhelms the defenders (FORT_ASSAULT_OVERWHELMING_RATIO) may storm it without one, so a gathered force is never
// stuck waiting for a gun unit that does not come. Both are moot before the owner can field gunpowder attackers at all.
bool CvUnitAI::AI_mayAssaultFortWithGroup(const CvPlot* pPlot) const
{
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());

	if (kOwner.AI_mayAssaultFortPlot(pPlot, kOwner.AI_groupHasGunpowderAttacker(getGroup())))
	{
		return true;
	}

	if (!kOwner.AI_canAssaultForts())
	{
		return false;
	}

	const int iRatio = GC.getCachedINT(GD_FORT_ASSAULT_OVERWHELMING_RATIO);
	if (iRatio <= 0)
	{
		return false;
	}

	return getGroup()->AI_compareStacks(pPlot, true) >= iRatio;
}
// MOD - END - RI - Fort Assault Restraint

bool CvUnitAI::AI_anyAttack(int iRange, int iOddsThreshold, int iFlags, int iMinStack, bool bAllowCities, bool bFollow)
{
	PROFILE_FUNC();

	FAssert(canMove());

	// MOD - START - Ranged Strike AI
	//if (AI_rangeAttack(iRange))
	if (AI_rangeAttack())
	// MOD - END - Ranged Strike AI
	{
		return true;
	}

	int iSearchRange = bFollow ? 1 : AI_searchRange(iRange);
	bool bDeclareWar = iFlags & MOVE_DECLARE_WAR;

	CvPlot* pBestPlot = NULL;

	for (int iDX = -iSearchRange; iDX <= iSearchRange; iDX++)
	{
		for (int iDY = -iSearchRange; iDY <= iSearchRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot == NULL || !AI_plotValid(pLoopPlot))
				continue;

			if (!bAllowCities && pLoopPlot->isCity())
				continue;

			// MOD - START - RI - Fort Assault Restraint
			if (!AI_mayAssaultFortWithGroup(pLoopPlot))
				continue;
			// MOD - END - RI - Fort Assault Restraint

			if (bDeclareWar
				? !pLoopPlot->isVisiblePotentialEnemyUnit(getOwnerINLINE()) && !(pLoopPlot->isCity() && AI_potentialEnemy(pLoopPlot->getPlotCity()->getTeam(), pLoopPlot))
				: !pLoopPlot->isVisibleEnemyUnit(this) && !pLoopPlot->isEnemyCity(*this))
			{
				continue;
			}

			int iEnemyDefenders = bDeclareWar ? pLoopPlot->getNumVisiblePotentialEnemyDefenders(this) : pLoopPlot->getNumVisibleEnemyDefenders(this);
			if (iEnemyDefenders < iMinStack)
				continue;

			if (!atPlot(pLoopPlot) && (bFollow ? getGroup()->canMoveOrAttackInto(pLoopPlot, bDeclareWar, true) : generatePath(pLoopPlot, iFlags, true, 0, iRange)))
			{
				int iOdds = iEnemyDefenders == 0 ? (pLoopPlot->isCity() ? 101 : 100) : AI_getWeightedOdds(pLoopPlot, false); // 101 for cities, because that's a better thing to capture.
				if (iOdds >= iOddsThreshold)
				{
					iOddsThreshold = iOdds;
					pBestPlot = bFollow ? pLoopPlot : getPathEndTurnPlot();
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		
		if (bDeclareWar && !isEnemy(pBestPlot->getTeam()))
		{
			CvTeamAI& kOurTeam = GET_TEAM(getTeam());
			TeamTypes eTargetTeam = pBestPlot->getTeam();
			
			if (eTargetTeam != NO_TEAM)
			{
				if (kOurTeam.AI_isSneakAttackReady(eTargetTeam) && kOurTeam.canDeclareWar(eTargetTeam) && kOurTeam.getPower(false) < GET_TEAM(eTargetTeam).getPower(false))
				{
					// I know this worker looks very tempting, but let's not anger someone stronger than us just because of that
					return false;
				}	
			}

		}		
		
		// K-Mod
		if (AI_considerPathDOW(pBestPlot, iFlags))
		{
			// after DOW, we might not be able to get to our target this turn... but try anyway.
			if (!generatePath(pBestPlot, iFlags))
				return false;
			if (bFollow && pBestPlot != getPathEndTurnPlot())
				return false;
			pBestPlot = getPathEndTurnPlot();
		}
		if (bFollow && pBestPlot->getNumVisiblePotentialEnemyDefenders(this) == 0 && canAttack())
		{
			// we need to ungroup to capture the undefended unit / city. (because not everyone in our group can move)
			joinGroup(0);
			bFollow = false;
		}
		// K-Mod end
		/* FAssertMsg(false,"Let's break the loop"); */
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), iFlags | (bFollow ? MOVE_DIRECT_ATTACK | MOVE_SINGLE_ATTACK : 0));
		return true;
	}

	return false;
}


// MOD - START - Ranged Strike AI
CvPlot* CvUnitAI::AI_rangeStrikeTargetPlot(int iSearchRange) const
{
	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;

	for (int iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (int iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				//if (pLoopPlot->isVisibleEnemyUnit(this) || (pLoopPlot->isCity() && AI_potentialEnemy(pLoopPlot->getTeam())))
				if (pLoopPlot->isVisibleEnemyUnit(this)) // K-Mod
				{
					if (!atPlot(pLoopPlot) && canRangeStrikeAt(plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
					{
						int iValue = GET_PLAYER(getOwnerINLINE()).AI_localDefenceStrength(plot(), NO_TEAM, DOMAIN_LAND, 0);
						iValue += 1000;

						if (pLoopPlot->isEnemyCity(*this))
						{
							// Always prefer to target cities
							iValue += 1000;
						}

						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestPlot = pLoopPlot;
						}
					}
				}
			}
		}
	}

	return pBestPlot;
}
// MOD - END - Ranged Strike AI

// Returns true if a mission was pushed...
// MOD - START - Ranged Strike AI
bool CvUnitAI::AI_rangeAttack(int iFlags, bool bAppend, bool bManual, MissionAITypes eMissionAI, CvPlot* pMissionAIPlot, CvUnit* pMissionAIUnit)
{
	FAssert(canMove());

	if (!canRangeStrike())
	{
		return false;
	}

	CvPlot* pBestPlot = AI_rangeStrikeTargetPlot(airRange());
	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_RANGE_ATTACK, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), iFlags, bAppend, bManual, eMissionAI, pMissionAIPlot, pMissionAIUnit);
		return true;
	}

	return false;
}

bool CvUnitAI::AI_rangeAttackCity()
{
	FAssert(canMove());

	CvPlot* pTargetCityPlot = NULL;

	// check if we need to declare war before bombarding!
	for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		CvPlot* pLoopPlot = plotDirection(plot()->getX_INLINE(), plot()->getY_INLINE(), ((DirectionTypes)iI));

		if (pLoopPlot != NULL && pLoopPlot->isCity())
		{
			pTargetCityPlot = pLoopPlot;
			AI_considerDOW(pLoopPlot);
			break; // assume there can only be one city adjacent to us.
		}
	}

	if (pTargetCityPlot == NULL)
		return false;

	if (!ca_groupCanRangeStrikeAt(getGroup(), pTargetCityPlot)) // MOD - RI - Bombard Before Range Strike: any unit, not just the head
		return false;

	int iAttackOdds = getGroup()->AI_attackOdds(pTargetCityPlot, true);
	int iStackComparison = getGroup()->AI_compareStacks(pTargetCityPlot, true);

	if (iAttackOdds > GC.getSKIP_RANGE_ATTACK_MIN_BEST_ATTACK_ODDS() && iStackComparison >= GC.getSKIP_RANGE_ATTACK_MIN_STACK_RATIO())
	{
		if( gUnitLogLevel > 2 ) logBBAI("      Stack skipping range attack of %S with compare %d, starting odds %d, threshold %d", pTargetCityPlot->getPlotCity()->getName().GetCString(), iStackComparison, iAttackOdds);
		return false;
	}

	// MOD - START - RI - Bombard Before Range Strike: while any of our siege can still bring this city's
	// defences down, do that instead - MISSION_RANGE_ATTACK would spend those same units on the garrison.
	for (CLLNode<IDInfo>* pNode = getGroup()->headUnitNode(); pNode != NULL; pNode = getGroup()->nextUnitNode(pNode))
	{
		CvUnit* pLoopUnit = ::getUnit(pNode->m_data);
		if (pLoopUnit != NULL && pLoopUnit->canBombard(plot()) && pLoopUnit->bombardTarget(plot()) == pTargetCityPlot->getPlotCity())
		{
			getGroup()->pushMission(MISSION_BOMBARD, -1, -1, 0, false, false, MISSIONAI_ASSAULT, pTargetCityPlot);
			return true;
		}
	}
	// MOD - END - RI - Bombard Before Range Strike

	getGroup()->pushMission(MISSION_RANGE_ATTACK, pTargetCityPlot->getX_INLINE(), pTargetCityPlot->getY_INLINE(), 0, false, false, MISSIONAI_ASSAULT, pTargetCityPlot);

	return true;
}

bool CvUnitAI::AI_rangeAttackOrSkip(int iFlags, bool bAppend, bool bManual, MissionAITypes eMissionAI, CvPlot* pMissionAIPlot, CvUnit* pMissionAIUnit)
{
	if (AI_rangeAttack(iFlags, bAppend, bManual, eMissionAI, pMissionAIPlot, pMissionAIUnit))
	{
		return true;
	}
	else
	{
		getGroup()->pushMission(MISSION_SKIP, -1, -1, iFlags, bAppend, bManual, eMissionAI, pMissionAIPlot, pMissionAIUnit);
		return true;
	}
}

bool CvUnitAI::AI_rangeAttackOrFortify(int iFlags, bool bAppend, bool bManual, MissionAITypes eMissionAI, CvPlot* pMissionAIPlot, CvUnit* pMissionAIUnit)
{
	if (AI_rangeAttack(iFlags, bAppend, bManual, eMissionAI, pMissionAIPlot, pMissionAIUnit))
	{
		return true;
	}
	else
	{
		getGroup()->pushMission(isFortifyable() ? MISSION_FORTIFY : MISSION_SKIP, -1, -1, iFlags, bAppend, bManual, eMissionAI, pMissionAIPlot, pMissionAIUnit);
		return true;
	}
}
// MOD - END - Ranged Strike AI

// (heavily edited for K-Mod)
bool CvUnitAI::AI_leaveAttack(int iRange, int iOddsThreshold, int iStrengthThreshold)
{
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE()); // K-Mod

	FAssert(canMove());

	int iSearchRange = iRange;

	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;

	CvCity* pCity = plot()->getPlotCity();

	if ((pCity != NULL) && (pCity->getOwnerINLINE() == getOwnerINLINE()))
	{
		/*int iOurStrength = GET_PLAYER(getOwnerINLINE()).AI_getOurPlotStrength(plot(), 0, false, false);
		int iEnemyStrength = GET_PLAYER(getOwnerINLINE()).AI_getEnemyPlotStrength(plot(), 2, false, false);*/
		// K-Mod
		int iOurDefence = kOwner.AI_localDefenceStrength(plot(), getTeam());
		int iEnemyStrength = kOwner.AI_localAttackStrength(plot(), NO_TEAM, DOMAIN_LAND, 2);
		// K-Mod end
		if (iEnemyStrength > 0)
		{
			if (iOurDefence * 100 / iEnemyStrength < iStrengthThreshold)
			{
				// K-Mod.
				// We should only heed to the threshold if we either we have enough defence to hold the city,
				// or we don't have enough attack force to wipe the enemy out.
				// (otherwise, we are better off attacking than defending.)
				if (iEnemyStrength < iOurDefence
					|| kOwner.AI_localAttackStrength(plot(), getTeam(), DOMAIN_LAND, 0, false, false, true)
					 < kOwner.AI_localDefenceStrength(plot(), NO_TEAM, DOMAIN_LAND, 2, false))
				// K-Mod end
					return false;
			}
			if (plot()->plotCount(PUF_canDefendGroupHead, -1, -1, getOwnerINLINE(), NO_TEAM, PUF_isDomainType, DOMAIN_LAND) <= getGroup()->getNumUnits()) // advc.001s
			{
				return false;
			}
		}
	}

	for (int iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (int iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot == NULL || !AI_plotValid(pLoopPlot))
				continue;

			/*if (pLoopPlot->isVisibleEnemyUnit(this) || (pLoopPlot->isCity() && AI_potentialEnemy(pLoopPlot->getTeam(), pLoopPlot)))
			{
				//if (pLoopPlot->getNumVisibleEnemyDefenders(this) > 0) */
			if (pLoopPlot->isVisibleEnemyDefender(this)) // K-Mod
			{
				// MOD - START - RI - Fort Assault Restraint
				if (!AI_mayAssaultFortWithGroup(pLoopPlot))
				{
					continue;
				}
				// MOD - END - RI - Fort Assault Restraint
				if (!atPlot(pLoopPlot) && generatePath(pLoopPlot, 0, true, 0, iRange))
				{
					//iValue = getGroup()->AI_attackOdds(pLoopPlot, true);
					int iValue = AI_getWeightedOdds(pLoopPlot, false); // K-Mod

					//if (iValue >= AI_finalOddsThreshold(pLoopPlot, iOddsThreshold))
					if (iValue >= iOddsThreshold) // K-mod
					{
						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestPlot = getPathEndTurnPlot();
							FAssert(!atPlot(pBestPlot));
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		// K-Mod note: no AI_considerDOW here.
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_COUNTER_ATTACK);
		return true;
	}

	return false;
}

// K-Mod. Defend nearest city against invading attack stacks.
bool CvUnitAI::AI_defensiveCollateral(int iThreshold, int iSearchRange)
{
	PROFILE_FUNC();
	FAssert(collateralDamage() > 0);

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());

	CvPlot* pDefencePlot = 0;
	
	if (plot()->isCity(false, getTeam()))
		pDefencePlot = plot();
	else
	{
		int iClosest = MAX_INT;
		for (int iDX = -iSearchRange; iDX <= iSearchRange; iDX++)
		{
			for (int iDY = -iSearchRange; iDY <= iSearchRange; iDY++)
			{
				CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

				if (pLoopPlot && pLoopPlot->isCity(false, getTeam()))
				{
					if (kOwner.AI_getAnyPlotDanger(pLoopPlot))
					{
						pDefencePlot = pLoopPlot;
						break;
					}

					int iDist = std::max(std::abs(iDX), std::abs(iDY));
					if (iDist < iClosest)
					{
						iClosest = iDist;
						pDefencePlot = pLoopPlot;
					}
				}
			}
		}
	}

	if (pDefencePlot == NULL)
		return false;

	int iEnemyAttack = kOwner.AI_localAttackStrength(pDefencePlot, NO_TEAM, getDomainType(), iSearchRange);
	int iOurDefence = kOwner.AI_localDefenceStrength(pDefencePlot, getTeam(), getDomainType(), 0);
	bool bDanger = iEnemyAttack > iOurDefence;

	CvPlot* pBestPlot = NULL;

	for (int iDX = -iSearchRange; iDX <= iSearchRange; iDX++)
	{
		for (int iDY = -iSearchRange; iDY <= iSearchRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			if (pLoopPlot && AI_plotValid(pLoopPlot) && !atPlot(pLoopPlot))
			{
				int iEnemies = pLoopPlot->getNumVisibleEnemyDefenders(this);
				int iPathTurns;
				if (iEnemies > 0 && generatePath(pLoopPlot, 0, true, &iPathTurns, 1))
				{
					// MOD - START - RI - Fort Assault Restraint
					if (!AI_mayAssaultFortWithGroup(pLoopPlot))
					{
						continue;
					}
					// MOD - END - RI - Fort Assault Restraint
					bool bValid = false;
					//int iValue = getGroup()->AI_attackOdds(pLoopPlot, false);
					int iValue = AI_getWeightedOdds(pLoopPlot);

					if (iValue > 0 && iEnemies >= std::min(4, collateralDamageMaxUnits()))
					{
						int iOurAttack = kOwner.AI_localAttackStrength(pLoopPlot, getTeam(), getDomainType(), iSearchRange, true, true, true);
						int iEnemyDefence = kOwner.AI_localDefenceStrength(pLoopPlot, NO_TEAM, getDomainType(), 0);

						iValue += std::max(0, (bDanger ? 75 : 45) * (3 * iOurAttack - iEnemyDefence) / std::max(1, 3*iEnemyDefence));
						// note: the scale is choosen to be around +50% when attack == defence, while in danger.
						if (bDanger && std::max(std::abs(iDX), std::abs(iDY)) <= 1)
						{
							// enemy is ready to attack, and strong enough to win. We might as well hit them.
							iValue += 20;
						}
					}

					if (iValue >= iThreshold)
					{
						iThreshold = iValue;
						pBestPlot = getPathEndTurnPlot();
					}
				}
			}
		} // dy
	} // dx

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}

// K-Mod.
// bLocal is just to help with the efficiency of this function for short-range checks. It means that we should look only in nearby plots.
// the default (bLocal == false) is to look at every plot on the map!
bool CvUnitAI::AI_defendTeritory(int iThreshold, int iFlags, int iMaxPathTurns, bool bLocal)
{
	PROFILE_FUNC();

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());

	CvPlot* pEndTurnPlot = NULL;
	int iBestValue = 0;

	//for (int iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	// I'm going to use a loop equivalent to the above when !bLocal; and a loop in a square around our unit if bLocal.
	int i = 0;
	int iRange = bLocal ? AI_searchRange(iMaxPathTurns) : 0;
	int iPlots = bLocal ? (2*iRange+1)*(2*iRange+1) : GC.getMapINLINE().numPlotsINLINE();
	if (bLocal && iPlots >= GC.getMapINLINE().numPlotsINLINE())
	{
		bLocal = false;
		iRange = 0;
		iPlots = GC.getMapINLINE().numPlotsINLINE();
		// otherwise it's just silly.
	}
	FAssert(!bLocal || iRange > 0);
	while (i < iPlots)
	{
		CvPlot* pLoopPlot = bLocal
			? plotXY(getX_INLINE(), getY_INLINE(), -iRange + i % (2*iRange+1), -iRange + i / (2*iRange+1))
			: GC.getMapINLINE().plotByIndexINLINE(i);
		i++; // for next cycle.

		if (pLoopPlot && pLoopPlot->getTeam() == getTeam() && AI_plotValid(pLoopPlot))
		{
			if (pLoopPlot->isVisibleEnemyUnit(this))
			{
				// MOD - START - RI - Fort Assault Restraint
				if (!AI_mayAssaultFortWithGroup(pLoopPlot))
				{
					continue;
				}
				// MOD - END - RI - Fort Assault Restraint
				int iPathTurns;
				if (generatePath(pLoopPlot, iFlags, true, &iPathTurns, iMaxPathTurns))
				{
					int iOdds = AI_getWeightedOdds(pLoopPlot);
					int iValue = iOdds;

					if (iOdds > 0 && iOdds < 100 && iThreshold > 0)
					{
						int iOurAttack = kOwner.AI_localAttackStrength(pLoopPlot, getTeam(), getDomainType(), 2, true, true, true);
						int iEnemyDefence = kOwner.AI_localDefenceStrength(pLoopPlot, NO_TEAM, getDomainType(), 0);

						if (iOurAttack > iEnemyDefence && iEnemyDefence > 0)
						{
							/*int iBonus = 100 - iOdds;
							iBonus -= iBonus * 4*iBonus / (4*iBonus + 100*(iOurAttack-iEnemyDefence)/iEnemyDefence);

							FAssert(iBonus >= 0);
							FAssert(iBonus <= 100 - iOdds);

							iValue += iBonus;*/
							iValue += 100 * (iOdds+15) * (iOurAttack-iEnemyDefence)/((iThreshold+100) * iEnemyDefence);
						}
					}

					if (iValue >= iThreshold)
					{
						BonusTypes eBonus = pLoopPlot->getNonObsoleteBonusType(getTeam());
						iValue *= 100 + (eBonus != NO_BONUS ? 3*kOwner.AI_bonusVal(eBonus, 0)/2 : 0) + (pLoopPlot->getWorkingCity() ? 20 : 0);

						if (pLoopPlot->getOwnerINLINE() != getOwnerINLINE())
							iValue = 2*iValue/3;

						if (iPathTurns > 1)
							iValue /= iPathTurns + 2;

						if (iOdds >= iThreshold)
							iValue = 4*iValue/3;

						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pEndTurnPlot = getPathEndTurnPlot();
						}
					}
				}
			}
		}
	}

	if (pEndTurnPlot != NULL)
	{
		FAssert(!atPlot(pEndTurnPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pEndTurnPlot->getX_INLINE(), pEndTurnPlot->getY_INLINE(), iFlags, false, false, MISSIONAI_DEFEND);
		return true;
	}

	return false;
}
// K-Mod end

// iAttackThreshold is the minimum ratio for our attack / their defence.
// iRiskThreshold is the minimum ratio for their attack / our defence adjusted for stack size
// note: iSearchRange is /not/ the number of turns. It is the number of steps. iSearchRange < 1 means 'automatic'
// Only 1-turn moves are considered here.
bool CvUnitAI::AI_stackVsStack(int iSearchRange, int iAttackThreshold, int iRiskThreshold, int iFlags)
{
	PROFILE_FUNC();

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());

	if (iSearchRange < 1)
	{
		iSearchRange = AI_searchRange(1);
	}

	//int iOurDefence = kOwner.AI_localDefenceStrength(plot(), getTeam());
	int iOurDefence = getGroup()->AI_sumStrength(0); // not counting defensive bonuses

	CvPlot* pBestPlot = NULL;
	int iBestValue = 0;

	for (int iDX = -iSearchRange; iDX <= iSearchRange; iDX++)
	{
		for (int iDY = -iSearchRange; iDY <= iSearchRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			if (pLoopPlot && AI_plotValid(pLoopPlot) && !atPlot(pLoopPlot))
			{
				int iEnemies = pLoopPlot->getNumVisibleEnemyDefenders(this);
				int iPathTurns;
				if (iEnemies > 0 && generatePath(pLoopPlot, iFlags, true, &iPathTurns, 1))
				{
					// MOD - START - RI - Fort Assault Restraint
					if (!AI_mayAssaultFortWithGroup(pLoopPlot))
					{
						continue;
					}
					// MOD - END - RI - Fort Assault Restraint
					int iEnemyAttack = kOwner.AI_localAttackStrength(pLoopPlot, NO_TEAM, getDomainType(), 0, false);

					int iRiskRatio = 100 * iEnemyAttack / std::max(1, iOurDefence);
					// adjust risk ratio based on the relative numbers of units.
					iRiskRatio *= 50 + 50 * (getGroup()->getNumUnits()+3) / std::min(iEnemies+3, getGroup()->getNumUnits()+3);
					iRiskRatio /= 100;
					//
					if (iRiskRatio < iRiskThreshold)
						continue;

					int iAttackRatio = getGroup()->AI_compareStacks(pLoopPlot, true);
					if (iAttackRatio < iAttackThreshold)
						continue;

					int iValue = iAttackRatio * iRiskRatio;

					if (iValue > iBestValue)
					{
						iBestValue = iValue;
						pBestPlot = pLoopPlot;
						FAssert(pBestPlot == getPathEndTurnPlot());
					}
				}
			}
		} // dy
	} // dx

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		if (gUnitLogLevel >= 2)
		{
			logBBAI("    Stack for player %d (%S) uses StackVsStack attack with value %d", getOwner(), GET_PLAYER(getOwnerINLINE()).getCivilizationDescription(0), iBestValue);
		}
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), iFlags, false, false, MISSIONAI_COUNTER_ATTACK, pBestPlot);
		return true;
	}

	return false;
}
// K-Moe end

// Returns true if a mission was pushed...
bool CvUnitAI::AI_blockade()
{
	PROFILE_FUNC();

	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;
	CvPlot* pBestBlockadePlot = NULL;

	int iFlags = MOVE_DECLARE_WAR; // K-Mod

	for (int iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot))
		{
			if (potentialWarAction(pLoopPlot))
			{
				CvCity* pCity = pLoopPlot->getWorkingCity();

				if (pCity != NULL)
				{
					if (pCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
					{
						if (!(pCity->isBarbarian()))
						{
							FAssert(isEnemy(pCity->getTeam()) || GET_TEAM(getTeam()).AI_getWarPlan(pCity->getTeam()) != NO_WARPLAN);

							if (!(pLoopPlot->isVisibleEnemyUnit(this)) && canPlunder(pLoopPlot))
							{
								if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_BLOCKADE, getGroup(), 2) == 0)
								{
									int iPathTurns;
									if (generatePath(pLoopPlot, iFlags, true, &iPathTurns))
									{
										int iValue = 1;

										iValue += std::min(pCity->getPopulation(), pCity->countNumWaterPlots());

										iValue += GET_PLAYER(getOwnerINLINE()).AI_adjacentPotentialAttackers(pCity->plot());

										iValue += (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pCity->plot(), MISSIONAI_ASSAULT, getGroup(), 2) * 3);

										if (getGroup()->canBombard(pLoopPlot)) // f1rpo: check group
										{
											iValue *= 2;
										}

										iValue *= 1000;

										iValue /= (iPathTurns + 1);
										
										if (iPathTurns == 1)
										{
											//Prefer to have movement remaining to Bombard + Plunder
											iValue *= 1 + std::min(2, getPathFinder().GetFinalMoves());
										}

										// if not at war with this plot owner, then devalue plot if we already inside this owner's borders
										// (because declaring war will pop us some unknown distance away)
										if (!isEnemy(pLoopPlot->getTeam()) && plot()->getTeam() == pLoopPlot->getTeam())
										{
											iValue /= 10;
										}

										if (iValue > iBestValue)
										{
											iBestValue = iValue;
											pBestPlot = getPathEndTurnPlot();
											pBestBlockadePlot = pLoopPlot;
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestBlockadePlot != NULL))
	{
		FAssert(canPlunder(pBestBlockadePlot));
		if (atPlot(pBestBlockadePlot) && !isEnemy(pBestBlockadePlot->getTeam(), pBestBlockadePlot))
		{
			//getGroup()->groupDeclareWar(pBestBlockadePlot, true);
			AI_considerPathDOW(pBestBlockadePlot, iFlags); // K-Mod
		}

		if (atPlot(pBestBlockadePlot))
		{
			if (getGroup()->canBombard(plot())) // f1rpo: check group
			{
				getGroup()->pushMission(MISSION_BOMBARD, -1, -1, 0, false, false, MISSIONAI_BLOCKADE, pBestBlockadePlot);
			}

			//getGroup()->pushMission(MISSION_PLUNDER, -1, -1, 0, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BLOCKADE, pBestBlockadePlot);
			getGroup()->pushMission(MISSION_PLUNDER, -1, -1, 0, true, false, MISSIONAI_BLOCKADE, pBestBlockadePlot); // K-Mod
			
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), iFlags, false, false, MISSIONAI_BLOCKADE, pBestBlockadePlot);
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
// K-Mod todo: this function is very slow on large maps. Consider rewritting it!
bool CvUnitAI::AI_pirateBlockade()
{
	PROFILE_FUNC();
	
	int iPathTurns;
	int iValue;
	int iI;
	
	std::vector<int> aiDeathZone(GC.getMapINLINE().numPlotsINLINE(), 0);
	
	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);
		if (AI_plotValid(pLoopPlot) || (pLoopPlot->isCity() && pLoopPlot->isAdjacentToArea(area())))
		{
			if (pLoopPlot->isOwned() && (pLoopPlot->getTeam() != getTeam()))
			{
				int iBestHostileMoves = 0;
				CLLNode<IDInfo>* pUnitNode = pLoopPlot->headUnitNode();
				while (pUnitNode != NULL)
				{
					CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
					pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);
					if (isEnemy(pLoopUnit->getTeam(), pLoopUnit->plot()))
					{
						if (pLoopUnit->getDomainType() == DOMAIN_SEA && !pLoopUnit->isInvisible(getTeam(), false))
						{
							if (pLoopUnit->canAttack())
							{
								if (pLoopUnit->currEffectiveStr(NULL, NULL, NULL) > currEffectiveStr(pLoopPlot, pLoopUnit, NULL))
								{
									iBestHostileMoves = std::max(iBestHostileMoves, pLoopUnit->baseMoves());
								}
							}
						}
					}
				}
				if (iBestHostileMoves > 0)
				{
					for (int iX = -iBestHostileMoves; iX <= iBestHostileMoves; iX++)
					{
						for (int iY = -iBestHostileMoves; iY <= iBestHostileMoves; iY++)
						{
							CvPlot * pRangePlot = plotXY(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), iX, iY);
							if (pRangePlot != NULL)
							{
								aiDeathZone[GC.getMap().plotNumINLINE(pRangePlot->getX_INLINE(), pRangePlot->getY_INLINE())]++;
							}
						}
					}
				}
			}
		}
	}
	
	bool bIsInDanger = aiDeathZone[GC.getMap().plotNumINLINE(getX_INLINE(), getY_INLINE())] > 0;
	
	if (!bIsInDanger)
	{
		if (getDamage() > 0)
		{
			if (!plot()->isOwned() && !plot()->isAdjacentOwned())
			{
				if (AI_retreatToCity(false, false, 1 + getDamage() / 20))
				{
					return true;
				}
				getGroup()->pushMission(MISSION_SKIP);
				return true;
			}
		}
	}
	
	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;
	CvPlot* pBestBlockadePlot = NULL;
	bool bBestIsForceMove = false;
	bool bBestIsMove = false;
	
	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot))
		{
			if (!(pLoopPlot->isVisibleEnemyUnit(this)) && canPlunder(pLoopPlot))
			{
				if (GC.getGame().getSorenRandNum(4, "AI Pirate Blockade") == 0)
				{
					if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_BLOCKADE, getGroup(), 3) == 0)
					{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      01/17/09                                jdog5000      */
/*                                                                                              */
/* Pirate AI                                                                                    */
/************************************************************************************************/
/* original bts code
						if (generatePath(pLoopPlot, 0, true, &iPathTurns))
*/
						if (generatePath(pLoopPlot, MOVE_AVOID_ENEMY_WEIGHT_3, true, &iPathTurns))
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
						{
							int iBlockadedCount = 0;
							int iPopulationValue = 0;
							int iRange = GC.getCachedINT(GD_SHIP_BLOCKADE_RANGE) - 1;
							for (int iX = -iRange; iX <= iRange; iX++)
							{
								for (int iY = -iRange; iY <= iRange; iY++)
								{
									CvPlot* pRangePlot = plotXY(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), iX, iY);
									if (pRangePlot != NULL)
									{
										bool bPlotBlockaded = false;
										if (pRangePlot->isWater() && pRangePlot->isOwned() && isEnemy(pRangePlot->getTeam(), pLoopPlot))
										{
											bPlotBlockaded = true;
											iBlockadedCount += pRangePlot->getBlockadedCount(pRangePlot->getTeam());
										}
										
										if (!bPlotBlockaded)
										{
											CvCity* pPlotCity = pRangePlot->getPlotCity();
											if (pPlotCity != NULL)
											{
												if (isEnemy(pPlotCity->getTeam(), pLoopPlot))															
												{
													int iCityValue = 3 + pPlotCity->getPopulation();
													iCityValue *= (atWar(getTeam(), pPlotCity->getTeam()) ? 1 : 3);
													if (GET_PLAYER(pPlotCity->getOwnerINLINE()).isNoForeignTrade())
													{
														iCityValue /= 2;
													}
													iPopulationValue += iCityValue;
													
												}
											}
										}
									}
								}
							}
							iValue = iPopulationValue;
							
							iValue *= 1000;
							
							iValue /= 16 + iBlockadedCount;
							
							bool bMove = getPathFinder().GetPathTurns() == 1 && getPathFinder().GetFinalMoves() > 0;
							if (atPlot(pLoopPlot))
							{
								iValue *= 3;
							}
							else if (bMove)
							{
								iValue *= 2;
							}
							
							int iDeath = aiDeathZone[GC.getMap().plotNumINLINE(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE())];
							
							bool bForceMove = false;
							if (iDeath)
							{
								iValue /= 10;
							}
							else if (bIsInDanger && (iPathTurns <= 2) && (0 == iPopulationValue))
							{
								if (getPathFinder().GetFinalMoves() == 0)
								{
									if (!pLoopPlot->isAdjacentOwned())
									{
										int iRand = GC.getGame().getSorenRandNum(2500, "AI Pirate Retreat");
										iValue += iRand;
										if (iRand > 1000)
										{
											iValue += GC.getGame().getSorenRandNum(2500, "AI Pirate Retreat");
											bForceMove = true;
										}
									}
								}
							}
							
							if (!bForceMove)
							{
								iValue /= iPathTurns + 1;
							}
							
							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = bForceMove ? pLoopPlot : getPathEndTurnPlot();
								pBestBlockadePlot = pLoopPlot;
								bBestIsForceMove = bForceMove;
								bBestIsMove = bMove;
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestBlockadePlot != NULL))
	{
		FAssert(canPlunder(pBestBlockadePlot));

		if (atPlot(pBestBlockadePlot))
		{
			//getGroup()->pushMission(MISSION_PLUNDER, -1, -1, 0, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BLOCKADE, pBestBlockadePlot);
			getGroup()->pushMission(MISSION_PLUNDER, -1, -1, 0, true, false, MISSIONAI_BLOCKADE, pBestBlockadePlot); // K-Mod
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			if (bBestIsForceMove)
			{
				getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_AVOID_ENEMY_WEIGHT_3);
				return true;
			}
			else
			{
				getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_AVOID_ENEMY_WEIGHT_3, false, false, MISSIONAI_BLOCKADE, pBestBlockadePlot);
				if (bBestIsMove)
				{
					//getGroup()->pushMission(MISSION_PLUNDER, -1, -1, 0, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BLOCKADE, pBestBlockadePlot);
					getGroup()->pushMission(MISSION_PLUNDER, -1, -1, 0, true, false, MISSIONAI_BLOCKADE, pBestBlockadePlot); // K-Mod
				}
				return true;
			}
		}
	}

	return false;
}

// Returns true if a mission was pushed...
bool CvUnitAI::AI_seaBombardRange(int iMaxRange)
{
	PROFILE_FUNC();
	
	// cached values
	CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());
	CvPlot* pPlot = plot();
	CvSelectionGroup* pGroup = getGroup();
	
	// can any unit in this group bombard?
	bool bHasBombardUnit = false;
	bool bBombardUnitCanBombardNow = false;
	CLLNode<IDInfo>* pUnitNode = pGroup->headUnitNode();
	while (pUnitNode != NULL && !bBombardUnitCanBombardNow)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pGroup->nextUnitNode(pUnitNode);

		if (pLoopUnit->bombardRate() > 0)
		{
			bHasBombardUnit = true;

			if (pLoopUnit->canMove() && !pLoopUnit->isMadeAttack())
			{
				bBombardUnitCanBombardNow = true;
			}
		}
	}

	if (!bHasBombardUnit)
	{
		return false;
	}

	// best match
	CvPlot* pBestPlot = NULL;
	CvPlot* pBestBombardPlot = NULL;
	int iBestValue = 0;
	
	// iterate over plots at each range
	for (int iDX = -(iMaxRange); iDX <= iMaxRange; iDX++)
	{
		for (int iDY = -(iMaxRange); iDY <= iMaxRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iDX, iDY);
			
			if (pLoopPlot != NULL && AI_plotValid(pLoopPlot))
			{
				CvCity* pBombardCity = bombardTarget(pLoopPlot);

				if (pBombardCity != NULL && isEnemy(pBombardCity->getTeam(), pLoopPlot) && pBombardCity->getDefenseDamage() < GC.getMAX_CITY_DEFENSE_DAMAGE())
				{
					int iPathTurns;
					if (generatePath(pLoopPlot, 0, true, &iPathTurns, 1 + iMaxRange/baseMoves()))
					{
/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						6/24/08				jdog5000	*/
/* 																			*/
/* 	Naval AI																*/
/********************************************************************************/
						// Loop construction doesn't guarantee we can get there anytime soon, could be on other side of narrow continent
						if (iPathTurns <= (1 + iMaxRange/baseMoves()))
						{
							// Check only for supporting our own ground troops first, if none will look for another target
							int iValue = (kPlayer.AI_plotTargetMissionAIs(pBombardCity->plot(), MISSIONAI_ASSAULT, NULL, 2) * 3);
							iValue += (kPlayer.AI_adjacentPotentialAttackers(pBombardCity->plot(), true));
							
							if (iValue > 0)
							{
								iValue *= 1000;

								iValue /= (iPathTurns + 1);
								
								if (iPathTurns == 1)
								{
									//Prefer to have movement remaining to Bombard + Plunder
									iValue *= 1 + std::min(2, getPathFinder().GetFinalMoves());
								}

								if (iValue > iBestValue)
								{
									iBestValue = iValue;
									pBestPlot = getPathEndTurnPlot();
									pBestBombardPlot = pLoopPlot;
								}
							}
						}
/********************************************************************************/
/* 	BETTER_BTS_AI_MOD							END							*/
/********************************************************************************/
					}
				}
			}
		}
	}

/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						6/24/08				jdog5000	*/
/* 																			*/
/* 	Naval AI																*/
/********************************************************************************/
	// If no troops of ours to support, check for other bombard targets
	if( (pBestPlot == NULL) && (pBestBombardPlot == NULL) )
	{
		if( (AI_getUnitAIType() != UNITAI_ASSAULT_SEA) )
		{
			for (int iDX = -(iMaxRange); iDX <= iMaxRange; iDX++)
			{
				for (int iDY = -(iMaxRange); iDY <= iMaxRange; iDY++)
				{
					CvPlot* pLoopPlot = plotXY(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iDX, iDY);
					
					if (pLoopPlot != NULL && AI_plotValid(pLoopPlot))
					{
						CvCity* pBombardCity = bombardTarget(pLoopPlot);

						// Consider city even if fully bombarded, causes ship to camp outside blockading instead of twitching between
						// cities after bombarding to 0
						if (pBombardCity != NULL && isEnemy(pBombardCity->getTeam(), pLoopPlot) && pBombardCity->getTotalDefense(false) > 0)
						{
							int iPathTurns;
							if (generatePath(pLoopPlot, 0, true, &iPathTurns, 1 + iMaxRange/baseMoves()))
							{	
								// Loop construction doesn't guarantee we can get there anytime soon, could be on other side of narrow continent
								if (iPathTurns <= 1 + iMaxRange/baseMoves())
								{
									int iValue = std::min(20,pBombardCity->getDefenseModifier(false)/2); 

									// Inclination to support attacks by others
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      08/20/09                                jdog5000      */
/*                                                                                              */
/* Unit AI, Efficiency                                                                          */
/************************************************************************************************/
									//if( GET_PLAYER(pBombardCity->getOwnerINLINE()).AI_getPlotDanger(pBombardCity->plot(), 2, false) > 0 )
									if( GET_PLAYER(pBombardCity->getOwnerINLINE()).AI_getAnyPlotDanger(pBombardCity->plot(), 2, false) )
									{
										iValue += 60;
									}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

									// Inclination to bombard a different nearby city to extend the reach of blockade
									if( GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pBombardCity->plot(), MISSIONAI_BLOCKADE, getGroup(), 3) == 0 )
									{
										iValue += 35 + pBombardCity->getPopulation();
									}

									// Small inclination to bombard area target, not too large so as not to tip our hand
									if( pBombardCity == pBombardCity->area()->getTargetCity(getOwnerINLINE()) )
									{
										iValue += 10;
									}
										
									if (iValue > 0)
									{
										iValue *= 1000;

										iValue /= (iPathTurns + 1);
										
										if (iPathTurns == 1)
										{
											//Prefer to have movement remaining to Bombard + Plunder
											iValue *= 1 + std::min(2, getPathFinder().GetFinalMoves());
										}

										if (iValue > iBestValue)
										{
											iBestValue = iValue;
											pBestPlot = getPathEndTurnPlot();
											pBestBombardPlot = pLoopPlot;
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}
	/********************************************************************************/
	/* 	BETTER_BTS_AI_MOD							END							*/
	/********************************************************************************/
	
	if ((pBestPlot != NULL) && (pBestBombardPlot != NULL))
	{
		if (atPlot(pBestBombardPlot))
		{
			// if we are at the plot from which to bombard, and we have a unit that can bombard this turn, do it
			if (bBombardUnitCanBombardNow && pGroup->canBombard(pBestBombardPlot))
			{
				getGroup()->pushMission(MISSION_BOMBARD, -1, -1, 0, false, false, MISSIONAI_BLOCKADE, pBestBombardPlot);

				// if city bombarded enough, wake up any units that were waiting to bombard this city
				CvCity* pBombardCity = bombardTarget(pBestBombardPlot); // is NULL if city cannot be bombarded any more
				if (pBombardCity == NULL || pBombardCity->getDefenseDamage() < ((GC.getMAX_CITY_DEFENSE_DAMAGE()*5)/6))
				{
					kPlayer.AI_wakePlotTargetMissionAIs(pBestBombardPlot, MISSIONAI_BLOCKADE, getGroup());
				}
			}
			// otherwise, skip until next turn, when we will surely bombard
			else if (canPlunder(pBestBombardPlot))
			{
				getGroup()->pushMission(MISSION_PLUNDER, -1, -1, 0, false, false, MISSIONAI_BLOCKADE, pBestBombardPlot);
			}
			else
			{
				getGroup()->pushMission(MISSION_SKIP);
			}

			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_BLOCKADE, pBestBombardPlot);
			return true;
		}
	}

	return false;
}



// Returns true if a mission was pushed...
bool CvUnitAI::AI_pillage(int iBonusValueThreshold, int iFlags)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestPillagePlot;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iI;

	iBestValue = 0;
	pBestPlot = NULL;
	pBestPillagePlot = NULL;

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot) && !(pLoopPlot->isBarbarian()))
		{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      02/22/10                                jdog5000      */
/*                                                                                              */
/* Unit AI, Efficiency                                                                          */
/************************************************************************************************/
			//if (potentialWarAction(pLoopPlot))
			if( pLoopPlot->isOwned() && isEnemy(pLoopPlot->getTeam(),pLoopPlot) )
			{
			    CvCity * pWorkingCity = pLoopPlot->getWorkingCity();

			    if (pWorkingCity != NULL)
			    {
					if ((pWorkingCity != area()->getTargetCity(getOwnerINLINE())
						/*  f1rpo (bugfix): Barbarians perhaps shouldn't have a target city at all.
							At any rate, they should not exclude that city from pillaging. */
						|| isBarbarian())
						&& canPillage(pLoopPlot))
                    {
                        if (!(pLoopPlot->isVisibleEnemyUnit(this)))
                        {
                            if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_PILLAGE, getGroup(), 1) == 0)
                            {
								iValue = AI_pillageValue(pLoopPlot, iBonusValueThreshold);
								iValue *= 1000;

								// if not at war with this plot owner, then devalue plot if we already inside this owner's borders
								// (because declaring war will pop us some unknown distance away)
								if (!isEnemy(pLoopPlot->getTeam()) && plot()->getTeam() == pLoopPlot->getTeam())
								{
									iValue /= 10;
								}

								if( iValue > iBestValue )
								{
									if (generatePath(pLoopPlot, iFlags, true, &iPathTurns))
									{
										iValue /= (iPathTurns + 1);

										if (iValue > iBestValue)
										{
											iBestValue = iValue;
											pBestPlot = getPathEndTurnPlot();
											pBestPillagePlot = pLoopPlot;
										}
									}
                                }
							}
                        }
                    }
			    }
			}
		}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
	}

	if ((pBestPlot != NULL) && (pBestPillagePlot != NULL))
	{
		if (atPlot(pBestPillagePlot) && !isEnemy(pBestPillagePlot->getTeam()))
		{
			//getGroup()->groupDeclareWar(pBestPillagePlot, true);
			// rather than declare war, just find something else to do, since we may already be deep in enemy territory
			return false;
		}
		
		if (atPlot(pBestPillagePlot))
		{
			if (isEnemy(pBestPillagePlot->getTeam()))
			{
				getGroup()->pushMission(MISSION_PILLAGE, -1, -1, 0, false, false, MISSIONAI_PILLAGE, pBestPillagePlot);
				return true;
			}
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), iFlags, false, false, MISSIONAI_PILLAGE, pBestPillagePlot);
			return true;
		}
	}

	return false;
}

bool CvUnitAI::AI_canPillage(CvPlot& kPlot) const
{
	if (isEnemy(kPlot.getTeam(), &kPlot))
	{
		return true;
	}

	if (!kPlot.isOwned())
	{
		bool bPillageUnowned = true;

		for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS && bPillageUnowned; ++iPlayer)
		{
			int iIndx;
			CvPlayer& kLoopPlayer = GET_PLAYER((PlayerTypes)iPlayer);
			if (!isEnemy(kLoopPlayer.getTeam(), &kPlot))
			{
				for (CvCity* pCity = kLoopPlayer.firstCity(&iIndx); NULL != pCity; pCity = kLoopPlayer.nextCity(&iIndx))
				{
					if (kPlot.getPlotGroup((PlayerTypes)iPlayer) == pCity->plot()->getPlotGroup((PlayerTypes)iPlayer))
					{
						bPillageUnowned = false;
						break;
					}

				}
			}
		}

		if (bPillageUnowned)
		{
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_pillageRange(int iRange, int iBonusValueThreshold, int iFlags)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestPillagePlot;
	int iSearchRange;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iDX, iDY;

	iSearchRange = AI_searchRange(iRange);

	iBestValue = 0;
	pBestPlot = NULL;
	pBestPillagePlot = NULL;

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (AI_plotValid(pLoopPlot) && !(pLoopPlot->isBarbarian()))
				{
					if (potentialWarAction(pLoopPlot))
					{
                        CvCity * pWorkingCity = pLoopPlot->getWorkingCity();

                        if (pWorkingCity != NULL)
                        {
                            if (!(pWorkingCity == area()->getTargetCity(getOwnerINLINE())) && canPillage(pLoopPlot))
                            {
                                if (!(pLoopPlot->isVisibleEnemyUnit(this)))
                                {
                                    if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_PILLAGE, getGroup()) == 0)
                                    {
                                        if (generatePath(pLoopPlot, iFlags, true, &iPathTurns, iRange))
                                        {
											if (getPathFinder().GetFinalMoves() == 0)
                                            {
                                                iPathTurns++;
                                            }

                                            if (iPathTurns <= iRange)
                                            {
                                                iValue = AI_pillageValue(pLoopPlot, iBonusValueThreshold);

                                                iValue *= 1000;

                                                iValue /= (iPathTurns + 1);

												// if not at war with this plot owner, then devalue plot if we already inside this owner's borders
												// (because declaring war will pop us some unknown distance away)
												if (!isEnemy(pLoopPlot->getTeam()) && plot()->getTeam() == pLoopPlot->getTeam())
												{
													iValue /= 10;
												}

                                                if (iValue > iBestValue)
                                                {
                                                    iBestValue = iValue;
                                                    pBestPlot = getPathEndTurnPlot();
                                                    pBestPillagePlot = pLoopPlot;
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestPillagePlot != NULL))
	{
		if (atPlot(pBestPillagePlot) && !isEnemy(pBestPillagePlot->getTeam()))
		{
			//getGroup()->groupDeclareWar(pBestPillagePlot, true);
			// rather than declare war, just find something else to do, since we may already be deep in enemy territory
			return false;
		}
		
		if (atPlot(pBestPillagePlot))
		{
			if (isEnemy(pBestPillagePlot->getTeam()))
			{
				getGroup()->pushMission(MISSION_PILLAGE, -1, -1, 0, false, false, MISSIONAI_PILLAGE, pBestPillagePlot);
				return true;
			}
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), iFlags, false, false, MISSIONAI_PILLAGE, pBestPillagePlot);
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_found(int iFlags)
{
	PROFILE_FUNC();
//
//	CvPlot* pLoopPlot;
//	CvPlot* pBestPlot;
//	CvPlot* pBestFoundPlot;
//	int iPathTurns;
//	int iValue;
//	int iBestValue;
//	int iI;
//
//	iBestValue = 0;
//	pBestPlot = NULL;
//	pBestFoundPlot = NULL;
//
//	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
//	{
//		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);
//
//		if (AI_plotValid(pLoopPlot) && (pLoopPlot != plot() || GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(pLoopPlot, 1) <= pLoopPlot->plotCount(PUF_canDefend, -1, -1, getOwnerINLINE())))
//		{
//			if (canFound(pLoopPlot))
//			{
//				iValue = pLoopPlot->getFoundValue(getOwnerINLINE());
//
//				if (iValue > 0)
//				{
//					if (!(pLoopPlot->isVisibleEnemyUnit(this)))
//					{
//						if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_FOUND, getGroup(), 3) == 0)
//						{
//							if (generatePath(pLoopPlot, MOVE_SAFE_TERRITORY, true, &iPathTurns))
//							{
//								iValue *= 1000;
//
//								iValue /= (iPathTurns + 1);
//
//								if (iValue > iBestValue)
//								{
//									iBestValue = iValue;
//									pBestPlot = getPathEndTurnPlot();
//									pBestFoundPlot = pLoopPlot;
//								}
//							}
//						}
//					}
//				}
//			}
//		}
//	}

	int iPathTurns;
	int iValue;
	int iBestFoundValue = 0;
	CvPlot* pBestPlot = NULL;
	CvPlot* pBestFoundPlot = NULL;

	// MOD - START - RI - Settler Escort
	// While the settler stands in one of our cities, it leaves only with a proper escort: at least
	// AI_SETTLER_MIN_ESCORTS defending units, one of them a unit that can hold a city (see
	// AI_settlerEscortShortfall). Defenders already on their way to the site count towards the number.
	// The stock rule - any single defender - used to send settlers off with one attack or recon unit,
	// which then became the new city's entire garrison. Outside a city the stock rule still applies, so a
	// settler already on the road never turns back. Once the settler is older than
	// AI_SETTLER_ESCORT_PATIENCE turns the stock rule applies in the city too, so a city that cannot
	// produce or spare escorts does not hold its settler forever.
	const CvPlayerAI& kEscortOwner = GET_PLAYER(getOwnerINLINE());
	CvCity* pEscortCity = plot()->getPlotCity();
	bool bInOwnCity = (pEscortCity != NULL && pEscortCity->getOwnerINLINE() == getOwnerINLINE());
	int iSettlerAge = GC.getGameINLINE().getGameTurn() - getGameTurnCreated();
	bool bStrictEscort = (bInOwnCity && iSettlerAge <= AI_SETTLER_ESCORT_PATIENCE);
	int iEscortShortfall = 0;
	bool bNeedDefenderType = false;
	if (bInOwnCity)
	{
		iEscortShortfall = kEscortOwner.AI_settlerEscortShortfall(getGroup(), pEscortCity, bNeedDefenderType);
	}
	// MOD - END - RI - Settler Escort


	for (int iI = 0; iI < GET_PLAYER(getOwnerINLINE()).AI_getNumCitySites(); iI++)
	{
		CvPlot* pCitySitePlot = GET_PLAYER(getOwnerINLINE()).AI_getCitySite(iI);
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      10/23/09                                jdog5000      */
/*                                                                                              */
/* Settler AI                                                                                   */
/************************************************************************************************/
/* orginal BTS code
		if (pCitySitePlot->getArea() == getArea())
*/
		if (pCitySitePlot->getArea() == getArea() || canMoveAllTerrain())
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
		{
			if (canFound(pCitySitePlot))
			{
				if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pCitySitePlot, MISSIONAI_FOUND, getGroup()) == 0)
				{
					// MOD - START - RI - Settler Escort
					//if (getGroup()->canDefend() || GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pCitySitePlot, MISSIONAI_GUARD_CITY) > 0)
					bool bEscorted;
					if (bStrictEscort)
					{
						bEscorted = (!bNeedDefenderType
							&& (iEscortShortfall == 0 || iEscortShortfall <= kEscortOwner.AI_plotTargetMissionAIs(pCitySitePlot, MISSIONAI_GUARD_CITY)));
					}
					else
					{
						bEscorted = (getGroup()->canDefend() || kEscortOwner.AI_plotTargetMissionAIs(pCitySitePlot, MISSIONAI_GUARD_CITY) > 0);
					}
					if (bEscorted)
					// MOD - END - RI - Settler Escort
					{
						if (generatePath(pCitySitePlot, iFlags, true, &iPathTurns))
						{
							// MOD - START - RI - Settler Barbarian Danger
							// don't step onto a plot AI_settleMove would flee from next turn (see AI_settlerWouldFlee)
							CvPlot* pEndTurnPlot = getPathEndTurnPlot();
							if (!atPlot(pEndTurnPlot) && AI_settlerWouldFlee(pEndTurnPlot))
							{
								continue;
							}
							// MOD - END - RI - Settler Barbarian Danger
							if (!pCitySitePlot->isVisible(getTeam(), false) || !pCitySitePlot->isVisibleEnemyUnit(this) || (iPathTurns > 1 && getGroup()->canDefend())) // K-Mod
							{
								iValue = pCitySitePlot->getFoundValue(getOwnerINLINE());
								iValue *= 1000;
								//iValue /= (iPathTurns + 1);
								iValue /= iPathTurns + (getGroup()->canDefend() ? 4 : 1); // K-Mod
								if (iValue > iBestFoundValue)
								{
									iBestFoundValue = iValue;
									pBestPlot = getPathEndTurnPlot();
									pBestFoundPlot = pCitySitePlot;
								}
							}
						}
					}
				}
			}
		}
	}


	if ((pBestPlot != NULL) && (pBestFoundPlot != NULL))
	{
		if (atPlot(pBestFoundPlot))
		{
			if( gUnitLogLevel >= 2 )
			{
				logBBAI("    Settler founding at site %d, %d", pBestFoundPlot->getX_INLINE(), pBestFoundPlot->getY_INLINE());
			}
			getGroup()->pushMission(MISSION_FOUND, -1, -1, 0, false, false, MISSIONAI_FOUND, pBestFoundPlot);
			return true;
		}
		else
		{
			if( gUnitLogLevel >= 2 )
			{
				logBBAI("    Settler heading for site %d, %d", pBestFoundPlot->getX_INLINE(), pBestFoundPlot->getY_INLINE());
			}
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), iFlags, false, false, MISSIONAI_FOUND, pBestFoundPlot);
			return true;
		}
	}


	return false;
}


/* original bts code - disabled by K-Mod
// Returns true if a mission was pushed...
bool CvUnitAI::AI_foundRange(int iRange, bool bFollow)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestFoundPlot;
	int iSearchRange;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iDX, iDY;

	iSearchRange = AI_searchRange(iRange);

	iBestValue = 0;
	pBestPlot = NULL;
	pBestFoundPlot = NULL;

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot	= plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (AI_plotValid(pLoopPlot) && (pLoopPlot != plot() || GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(pLoopPlot, 1) <= pLoopPlot->plotCount(PUF_canDefend, -1, -1, getOwnerINLINE())))
				{
					if (canFound(pLoopPlot))
					{
						iValue = pLoopPlot->getFoundValue(getOwnerINLINE());

						if (iValue > iBestValue)
						{
							if (!(pLoopPlot->isVisibleEnemyUnit(this)))
							{
								if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_FOUND, getGroup(), 3) == 0)
								{
									if (generatePath(pLoopPlot, MOVE_SAFE_TERRITORY, true, &iPathTurns))
									{
										if (iPathTurns <= iRange)
										{
											iBestValue = iValue;
											pBestPlot = getPathEndTurnPlot();
											pBestFoundPlot = pLoopPlot;
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestFoundPlot != NULL))
	{
		if (atPlot(pBestFoundPlot))
		{
			getGroup()->pushMission(MISSION_FOUND, -1, -1, 0, false, false, MISSIONAI_FOUND, pBestFoundPlot);
			return true;
		}
		else if (!bFollow)
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_SAFE_TERRITORY, false, false, MISSIONAI_FOUND, pBestFoundPlot);
			return true;
		}
	}

	return false;
} */

// K-Mod: this function simply checks if we are standing at our target destination
// and if we are, we issue the found command and return true.
// I've disabled (badly flawed) AI_foundRange, which was previously used for 'follow' AI.
bool CvUnitAI::AI_foundFollow()
{
	if (canFound(plot()) && getGroup()->AI_getMissionAIPlot() == plot() && getGroup()->AI_getMissionAIType() == MISSIONAI_FOUND)
	{
		if( gUnitLogLevel >= 2 )
		{
			logBBAI("    Settler founding at plot %d, %d (follow)", getX_INLINE(), getY_INLINE());
		}
		getGroup()->pushMission(MISSION_FOUND);
		return true;
	}

	return false;
}

// K-Mod. helper function for AI_assaultSeaTransport. (just to avoid code duplication)
static int estimateAndCacheCityDefence(CvPlayerAI& kPlayer, CvCity* pCity, std::map<CvCity*, int>& city_defence_cache)
{
	// calculate the city's defences, or read from the cache if we've already done it.
	std::map<CvCity*, int>::iterator city_it = city_defence_cache.find(pCity);
	int iDefenceStrength = -1;
	if (city_it == city_defence_cache.end())
	{
		if (pCity->plot()->isVisible(kPlayer.getTeam(), false))
		{
			iDefenceStrength = kPlayer.AI_localDefenceStrength(pCity->plot(), NO_TEAM);
		}
		else
		{
			// If we don't have vision of the city, we should try to estimate its strength based the expected number of defenders.
			int iUnitStr = GET_PLAYER(pCity->getOwnerINLINE()).getTypicalUnitValue(UNITAI_CITY_DEFENSE, DOMAIN_LAND) * GC.getGameINLINE().getBestLandUnitCombat() / 100;
			iDefenceStrength = std::max(GET_TEAM(kPlayer.getTeam()).AI_getStrengthMemory(pCity->plot()), pCity->AI_neededDefenders()*iUnitStr);
		}
		city_defence_cache[pCity] = iDefenceStrength;
	}
	else
	{
		// use the cached value
		iDefenceStrength = city_it->second;
	}
	return iDefenceStrength;
}
// K-Mod end

// Returns true if a mission was pushed...
// This fucntion has been mostly rewritten for K-Mod.
bool CvUnitAI::AI_assaultSeaTransport(bool bAttackBarbs, bool bLocal)
{
	PROFILE_FUNC();

	//bool bIsAttackCity = (getUnitAICargo(UNITAI_ATTACK_CITY) > 0);

	FAssert(getGroup()->hasCargo());
	//FAssert(bIsAttackCity || getGroup()->getUnitAICargo(UNITAI_ATTACK) > 0);

	/* original bts code
	if (!canCargoAllMove())
	{
		return false;
	} */ // disabled by K-Mod. (this is now checked in AI_assaultGoTo)

	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());

	// MOD - START - RI - City Attack Stack Composition: invasion cargo respects the same composition floor
	// as land stacks (half under CRUSH; barbarians exempt via the enclosing check). In a home port,
	// eject junk down to the floor first -- ejected units get fresh orders, typically garrison duty --
	// and with no capable core at all unload everything, freeing the transports. If the hold is still
	// below the floor (e.g. at sea after a mauling), decline to pick an assault target this turn and
	// fall through to AI_assaultSeaMove's other options.
	//
	// MOD - RI - Island Foothold AI: a siege already at a barbarian city's gates is fed with whatever is to
	// hand. These rules are written for LAUNCHING an invasion - a wave that must arrive able to win on its
	// own - which is a different question from topping up one that has already arrived. The units that can
	// take the city are standing there; what they need is more bodies, and refusing to ship them because
	// this boatload lacks its own capture core just leaves the siege to wither while a rival walks in.
	// Barbarians only: against a civ, scratch loads sailing into a war zone is how stacks die piecemeal.
	
	bool bFeedingBarbSiege = (bAttackBarbs && !isBarbarian()
		&& AI_ISLAND_FOOTHOLD_ENABLE > 0
		&& kOwner.AI_hasBarbSiegeInProgress());

	if (!isBarbarian() && !bFeedingBarbSiege)
	{
		int iMinPercent = AI_CITY_ATTACK_STACK_MIN_CAPABLE_PERCENT;
		if (kOwner.AI_isDoStrategy(AI_STRATEGY_CRUSH))
		{
			iMinPercent /= 2;
		}

		// iTotal/iCapable cover offensive-role cargo only (ca_isOffensiveCargoRole): defenders, medics and generals
		// sailing with the invasion are its garrison and support, not junk. The capture-core rule counts all cargo.
		int iCargoTotal = 0;
		int iTotal = 0;
		int iCapable = 0;
		int iCaptureCore = 0;
		std::vector<CvUnit*> aJunkCargo;
		CLLNode<IDInfo>* pCargoNode = plot()->headUnitNode();
		while (pCargoNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pCargoNode->m_data);
			pCargoNode = plot()->nextUnitNode(pCargoNode);
			if (pLoopUnit != NULL)
			{
				CvUnit* pTransport = pLoopUnit->getTransportUnit();
				if (pTransport != NULL && pTransport->getGroup() == getGroup())
				{
					iCargoTotal++;
					if (pLoopUnit->canAttack() && !pLoopUnit->isNoCapture() && pLoopUnit->combatLimit() >= 100)
					{
						iCaptureCore++;
					}
					// Siege always counts and is never junk. The capable test measures a unit against the
					// best assault unit we could train, which is the wrong question to ask of a support
					// arm: a catapult is not a bad swordsman, it is the thing that opens the wall so the
					// swordsmen can get in.

					if (ca_isOffensiveCargoRole(pLoopUnit->AI_getUnitAIType()))
					{
						iTotal++;
						if (ca_isCapableOrSiege(pLoopUnit, kOwner))
						{
							iCapable++;
						}
						else
						{
							aJunkCargo.push_back(pLoopUnit);
						}
					}
				}
			}
		}

		// The invasion must carry at least a couple of units that can actually take the city.
		if (iCargoTotal > 0 && iCaptureCore < 2)
		{
			return false;
		}

		// Garrison and support alone are no invasion.
		if (iCargoTotal > 0 && iTotal == 0)
		{
			return false;
		}

		// NOTE: do not add a "wait here until a siege unit boards" rule. It was tried and reverted: it
		// looks bounded because the siege is standing in the same plot and canLoadUnit() says it fits, but
		// loading is initiated by the LAND unit - the siege boards only if its own move function decides
		// to - so the transport can sit in port indefinitely waiting for a decision that is not ours to
		// make. 

		if (iTotal > 0 && 100 * iCapable < iMinPercent * iTotal)
		{
			if (plot()->isCity() && plot()->getOwnerINLINE() == getOwnerINLINE())
			{
				for (size_t i = 0; i < aJunkCargo.size(); i++)
				{
					if (iCapable > 0 && 100 * iCapable >= iMinPercent * iTotal)
					{
						break;
					}
					if (aJunkCargo[i]->canUnload())
					{
						aJunkCargo[i]->unload();
						iTotal--;
					}
				}
			}

			if (iTotal == 0 || 100 * iCapable < iMinPercent * iTotal)
			{
				return false;
			}
		}
	}
	// MOD - END - RI - City Attack Stack Composition

	int iLimitedAttackers = 0;
	int iAmphibiousAttackers = 0;
	int iAmphibiousAttackStrength = 0;
	int iLandedAttackStrength = 0;
	int iCollateralDamageScale = estimateCollateralWeight(0, getTeam());
	std::map<CvCity*, int> city_defence_cache;

	std::vector<CvUnit*> aGroupCargo;
	CLLNode<IDInfo>* pUnitNode = plot()->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = plot()->nextUnitNode(pUnitNode);
		CvUnit* pTransport = pLoopUnit->getTransportUnit();
		if (pTransport != NULL && pTransport->getGroup() == getGroup())
		{
			aGroupCargo.push_back(pLoopUnit);
			// K-Mod. Gather some data for later...
			iLimitedAttackers += (pLoopUnit->combatLimit() < 100 ? 1 : 0);
			iAmphibiousAttackers += (pLoopUnit->isAmphib() ? 1 : 0);

			// Estimate attack strength, both for landed assaults and amphibious assaults.
			//
			// Unfortunately, we can't use AI_localAttackStrength because that may miscount
			// depending on whether there is another group on this plot and things like that,
			// and we can't use AI_sumStrength because that currently only works for groups.
			// What we have here is a list of cargo units rather than a group.
			if (pLoopUnit->canAttack())
			{
				int iUnitStr = pLoopUnit->currEffectiveStr(NULL, NULL);

				iUnitStr *= 100 + 4 * pLoopUnit->firstStrikes() + 2 * pLoopUnit->chanceFirstStrikes();
				iUnitStr /= 100;

				if (pLoopUnit->collateralDamage() > 0)
					iUnitStr += pLoopUnit->baseCombatStr() * iCollateralDamageScale * pLoopUnit->collateralDamage() * pLoopUnit->collateralDamageMaxUnits() / 10000;

				iLandedAttackStrength += iUnitStr;

				if (pLoopUnit->combatLimit() >= 100 && pLoopUnit->canMove() && (!pLoopUnit->isMadeAttack() || pLoopUnit->isBlitz()))
				{
					if (!pLoopUnit->isAmphib())
						iUnitStr += iUnitStr * GC.getAMPHIB_ATTACK_MODIFIER() / 100;

					iAmphibiousAttackStrength += iUnitStr;
				}
			}
			// K-Mod end
		}
	}

	int iFlags = MOVE_AVOID_ENEMY_WEIGHT_3 | MOVE_DECLARE_WAR; // K-Mod
	int iCargo = getGroup()->getCargo();
	FAssert(iCargo > 0);

	// MOD - START - RI - Fort Assault Restraint
	// Which owners' land is worth landing on at all (per owner+area, since the test walks their whole city list)
	std::map<std::pair<int, int>, bool> assaultable_owner_area;
	// MOD - END - RI - Fort Assault Restraint
	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;
	CvPlot* pBestAssaultPlot = NULL;

	bool bOnTheWay = (plot()->isWater());
	int iPowerRatioThreshold = (bOnTheWay ? 80 : 100);
	
	// K-Mod note: I've restructured and rewritten this section for efficiency, clarity, and sometimes even to improve the AI!
	// Most of the original code has been deleted.
	for (int iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (!pLoopPlot->isRevealed(getTeam(), false))
			continue;
		if (!pLoopPlot->isOwned())
			continue;
		if (!bAttackBarbs && pLoopPlot->isBarbarian() && !kOwner.isMinorCiv())
			continue;
		if (!pLoopPlot->isCoastalLand())
			continue;
		if (!isPotentialEnemy(pLoopPlot->getTeam(), pLoopPlot))
			continue;

		// MOD - START - RI - Fort Assault Restraint
		// A fort-defended city is no landing objective until we could field gunpowder attackers at all, and neither is
		// land whose owner holds nothing else on it that we could take. Tested on the PLAYER rather than on this cargo:
		// refusing to land a stack that happens to carry no gun unit shut colonial invasions down entirely. The landed
		// stack still decides at the city whether it may storm it.
		if (pLoopPlot->isCity())
		{
			if (!kOwner.AI_mayAssaultFortPlot(pLoopPlot, true))
				continue;
		}
		else
		{
			std::pair<int, int> key(pLoopPlot->getOwnerINLINE(), pLoopPlot->getArea());
			std::map<std::pair<int, int>, bool>::iterator it = assaultable_owner_area.find(key);
			if (it == assaultable_owner_area.end())
			{
				it = assaultable_owner_area.insert(std::make_pair(key, kOwner.AI_hasAssaultableCityOf(pLoopPlot->getOwnerINLINE(), pLoopPlot->area(), true))).first;
			}
			if (!it->second)
				continue;
		}
		// MOD - END - RI - Fort Assault Restraint

		// Let's not start planning a naval invasion against someone stronger than us, the logistics is challenging as it is already and let's call it off if the balance of power shifted radically in the meantime
		if (!isEnemy(pLoopPlot->getTeam()))
		{
			if (GET_TEAM(getTeam()).getPower(false) <= GET_TEAM(pLoopPlot->getTeam()).getPower(false) * iPowerRatioThreshold / 100)
			{
				continue;
			}
		}

		// Note: currently these condtions mean we will never land to invade land-locked enemies

		int iTargetCities = pLoopPlot->area()->getCitiesPerPlayer(pLoopPlot->getOwnerINLINE());
		if (iTargetCities == 0)
		{
			continue;
		}

		int iPathTurns;
		if (!generatePath(pLoopPlot, iFlags, true, &iPathTurns))
		{
			continue;
		}

		CvCity* pCity = pLoopPlot->getPlotCity();
		// If the plot can't be seen, then just roughly estimate what the AI might think is there...
		int iEnemyDefenders = (pLoopPlot->isVisible(getTeam(), false) || GET_TEAM(getTeam()).AI_getStrengthMemory(pLoopPlot))
			? pLoopPlot->getNumVisiblePotentialEnemyDefenders(this)
			: (pCity ? pCity->AI_neededDefenders() : 0);

		int iBaseValue = 10 + std::min(9, 3*iTargetCities);
		int iValueMultiplier = 100;

		// if there are defenders, we should decide whether or not it is worth attacking them amphibiously.
		if (iEnemyDefenders > 0)
		{
			if ((iLimitedAttackers > 0 || iAmphibiousAttackers < iCargo/2) && iEnemyDefenders*3 > 2*(iCargo-iLimitedAttackers))
			{
				continue;
			}

			int iDefenceStrength = -1;
			if (pCity)
				iDefenceStrength = estimateAndCacheCityDefence(kOwner, pCity, city_defence_cache);
			else
				iDefenceStrength = pLoopPlot->isVisible(getTeam(), false) ? kOwner.AI_localDefenceStrength(pLoopPlot, NO_TEAM) : GET_TEAM(kOwner.getTeam()).AI_getStrengthMemory(pLoopPlot);
			// Note: the amphibious attack modifier is already taken into account by AI_localAttackStrength,
			// but I'm going to apply a similar penality again just to discourage the AI from attacking amphibiously when they don't need to.
			iDefenceStrength -= iDefenceStrength * GC.getAMPHIB_ATTACK_MODIFIER() * (iCargo - iAmphibiousAttackers) / (100*iCargo);

			if (iAmphibiousAttackStrength * 100 < iDefenceStrength * GC.getBBAI_ATTACK_CITY_STACK_RATIO())
			{
				continue;
			}

			if (pCity == NULL)
				if (iAmphibiousAttackStrength != 0)
					iValueMultiplier = iValueMultiplier * (iAmphibiousAttackStrength - iDefenceStrength*std::min(iCargo-iLimitedAttackers, iEnemyDefenders)/iEnemyDefenders) / iAmphibiousAttackStrength;
		}

		if (pCity == NULL)
		{
			// consider landing on strategic resources
			iBaseValue += AI_pillageValue(pLoopPlot, 15);

			// prefer to land on a defensive plot, but not with a river between us and the city
			int iModifier = 0;
			if (pCity && pLoopPlot->isRiverCrossing(directionXY(pLoopPlot, pCity->plot())))
				iModifier += GC.getRIVER_ATTACK_MODIFIER()/10;

			iModifier += pLoopPlot->defenseModifier(getTeam(), false) / 10;

			iValueMultiplier = (100+iModifier)*iValueMultiplier / 100;

			// Look look for adjacent cities.
			for (DirectionTypes dir = (DirectionTypes)0; dir < NUM_DIRECTION_TYPES; dir=(DirectionTypes)(dir+1))
			{
				CvPlot* pAdjacentPlot = plotDirection(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), dir);
				if (pAdjacentPlot == NULL)
					continue;

				pCity = pAdjacentPlot->getPlotCity();

				if (pCity != NULL)
				{
					if (pCity->getOwnerINLINE() == pLoopPlot->getOwnerINLINE())
						break;
					else
						pCity = NULL;
				}
			}
		}


		if (pCity != NULL)
		{
			int iDefenceStrength = estimateAndCacheCityDefence(kOwner, pCity, city_defence_cache);

			FAssert(isPotentialEnemy(pCity->getTeam(), pLoopPlot));
			iBaseValue += kOwner.AI_targetCityValue(pCity, false, false); // maybe false, true?

			if (pCity->plot() == pLoopPlot)
				iValueMultiplier*=pLoopPlot->isVisible(getTeam(), false) ? 5 : 2; // apparently we can take the city amphibiously
			else
			{
				// prefer to join existing assaults. (maybe we should calculate the actual attack strength here and roll it into the strength comparison modifier below)
				int iModifier = std::min(kOwner.AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_ASSAULT, getGroup()) + kOwner.AI_adjacentPotentialAttackers(pCity->plot()), 2*iCargo) * 100 / iCargo;
				iValueMultiplier = (100+iModifier)*iValueMultiplier / 100;

				// Prefer to target cities that we can defeat.
				// However, keep in mind that if we often won't be able to see the city to gauge their defenses.


				if (iDefenceStrength > 0 || pLoopPlot->isVisible(getTeam(), false)) // otherwise, assume we have no idea what's there.
				{
					if (pLoopPlot->isVisible(getTeam(), false))
						iModifier = std::min(100, 125*iLandedAttackStrength / std::max(1, iDefenceStrength) - 25);
					else
						iModifier = std::min(50, 75*iLandedAttackStrength / std::max(1, iDefenceStrength) - 25);
				}

				iValueMultiplier = (100+iModifier)*iValueMultiplier / 100;
			}
		}

		// Continue attacking in area we have already captured cities
		if (pLoopPlot->area()->getCitiesPerPlayer(getOwnerINLINE()) > 0)
		{
			if (pCity != NULL && (bLocal || pCity->AI_playerCloseness(getOwnerINLINE()) > 5))
			{
				iValueMultiplier = iValueMultiplier*3/2;
			}
		}
		else if (bLocal)
		{
			iValueMultiplier = iValueMultiplier*2/3;
		}

		// K-Mod note: It would be nice to use the pathfinder again here
		// to make sure we aren't landing a long way from any enemy cities;
		// otherwise the AI might get into a loop of contantly dropping
		// off units which just walk back to the city to be dropped off again.
		// (maybe some other time)

		FAssert(iPathTurns > 0);

		/* some old bts code. The ideas here are worth remembering, but the execution is not suitable.
		if (iPathTurns == 1)
		{
			if (pCity != NULL)
			{
				if (pCity->area()->getNumCities() > 1)
				{
					iValue *= 2;
				}
			}
		}

		iValue *= 1000;

		if (iTargetCities <= iAssaultsHere)
		{
			iValue /= 2;
		}

		if (iTargetCities == 1)
		{
			if (iCargo > 7)
			{
				iValue *= 3;
				iValue /= iCargo - 4;
			}
		}

		if (pLoopPlot->isCity())
		{
			if (iEnemyDefenders * 3 > iCargo)
			{
				iValue /= 10;
			}
			else
			{
				iValue *= iCargo;
				iValue /= std::max(1, (iEnemyDefenders * 3));
			}
		}
		else
		{
			if (0 == iEnemyDefenders)
			{
				iValue *= 4;
				iValue /= 3;
			}
			else
			{
				iValue /= iEnemyDefenders;
			}
		}

		// if more than 3 turns to get there, then put some randomness into our preference of distance
		// +/- 33%
		if (iPathTurns > 3)
		{
			int iPathAdjustment = GC.getGameINLINE().getSorenRandNum(67, "AI Assault Target");

			iPathTurns *= 66 + iPathAdjustment;
			iPathTurns /= 100;
		}

		iValue /= (iPathTurns + 1); */
		// K-Mod. A bit of randomness is good, but if it's random every turn then it will lead to inconsistent decisions.
		// So.. if we're already en-route somewhere, try to keep going there.
		if (pCity && getGroup()->AI_getMissionAIPlot() && stepDistance(getGroup()->AI_getMissionAIPlot(), pCity->plot()) <= 1)
		{
			iValueMultiplier *= 150;
			iValueMultiplier /= 100;
		}
		else if (iPathTurns > 2)
		{
			//iValue *= 60 + GC.getGameINLINE().getSorenRandNum(81, "AI Assault Target");
			iValueMultiplier *= 60 + (AI_unitPlotHash(pLoopPlot, getGroup()->getNumUnits()) % 81);
			iValueMultiplier /= 100;
		}
		int iValue = iBaseValue * iValueMultiplier / (iPathTurns +2);
		// K-Mod end

		if (iValue > iBestValue)
		{
			iBestValue = iValue;
			pBestPlot = getPathEndTurnPlot();
			pBestAssaultPlot = pLoopPlot;
		}
	}

	if (pBestPlot != NULL && pBestAssaultPlot != NULL)
	{
		return AI_transportGoTo(pBestPlot, pBestAssaultPlot, iFlags, MISSIONAI_ASSAULT);
	}


	return false;
}

// Returns true if a mission was pushed...
// This function has been heavily edited and restructured by K-Mod. It includes some bbai changes.
bool CvUnitAI::AI_assaultSeaReinforce(bool bAttackBarbs)
{
	PROFILE_FUNC();

	bool bIsAttackCity = (getUnitAICargo(UNITAI_ATTACK_CITY) > 0);

	FAssert(getGroup()->hasCargo());
	FAssert(getGroup()->canAllMove()); // K-Mod (replacing a BBAI check that I'm sure is unnecessary.)

	std::vector<CvUnit*> aGroupCargo;
	CLLNode<IDInfo>* pUnitNode = plot()->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = plot()->nextUnitNode(pUnitNode);
		CvUnit* pTransport = pLoopUnit->getTransportUnit();
		if (pTransport != NULL && pTransport->getGroup() == getGroup())
		{
			aGroupCargo.push_back(pLoopUnit);
		}
	}

	// bool bCity = plot()->isCity(true,getTeam());
	// K-Mod note: bCity was used in a few places, but it should not be. If we make a decision based on being in a city, then we'll just change our mind as soon as we leave the city!

	int iCargo = getGroup()->getCargo();
	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;
	CvPlot* pBestAssaultPlot = NULL;
	// MOD - START - Multiple City Water Areas
	//CvArea* pWaterArea = plot()->waterArea();
	int iNumWaterAreas;
	CvArea* aWaterAreas[MAX_CITY_WATER_AREAS];
	plot()->waterAreas(aWaterAreas, iNumWaterAreas, true);
	// MOD - END - Multiple City Water Areas
	bool bCanMoveAllTerrain = getGroup()->canMoveAllTerrain();
	int iFlags = MOVE_AVOID_ENEMY_WEIGHT_3; // K-Mod. (no declare war)

	// Loop over nearby plots for groups in enemy territory to reinforce
	int iRange = 2*getGroup()->baseMoves();
	for (int iDX = -(iRange); iDX <= iRange; iDX++)
	{
		for (int iDY = -(iRange); iDY <= iRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot && isEnemy(pLoopPlot->getTeam(), pLoopPlot))
			{
				// MOD - START - Multiple City Water Areas
				//if ( bCanMoveAllTerrain || (pWaterArea != NULL && pLoopPlot->isAdjacentToArea(pWaterArea)) )
				bool bSameWaterArea = bCanMoveAllTerrain;
				if (!bSameWaterArea)
				{
					for (int iJ = 0; iJ < iNumWaterAreas; iJ++)
					{
						if (pLoopPlot->isAdjacentToArea(aWaterAreas[iJ]))
						{
							bSameWaterArea = true;
							break;
						}
					}
				}

				if (bSameWaterArea)
				// MOD - END - Multiple City Water Areas
				{
					int iTargetCities = pLoopPlot->area()->getCitiesPerPlayer(pLoopPlot->getOwnerINLINE());

					if (iTargetCities > 0)
					{
						int iOurFightersHere = pLoopPlot->getNumDefenders(getOwnerINLINE());

						if( iOurFightersHere > 2 )
						{
							int iPathTurns;
							if (generatePath(pLoopPlot, iFlags, true, &iPathTurns, 2))
							{
								CvPlot* pEndTurnPlot = getPathEndTurnPlot();

								int iValue = 10*iTargetCities;
								iValue += 8*iOurFightersHere;
								iValue += 3*GET_PLAYER(getOwnerINLINE()).AI_adjacentPotentialAttackers(pLoopPlot);

								iValue *= 100;

								iValue /= (iPathTurns + 1);

								if (iValue > iBestValue)
								{
									iBestValue = iValue;
									pBestPlot = pEndTurnPlot;
									pBestAssaultPlot = pLoopPlot;
								}
							}
						}
					}
				}
			}
		}
	}

	// MOD - START - RI - Island Foothold AI
	// Answer the barbarian sieges that are asking for men. The loop above cannot do this: it searches only
	// 2*baseMoves around the transport, and every siege this feature exists for is across an ocean - so our
	// stacks held at the gates indefinitely waiting for reinforcements that home ports never even considered
	// sending. Widening that search to the map is not affordable: it runs per transport, per turn. The owner
	// publishes its sieges once per turn instead - see CvPlayerAI::AI_cacheBarbSiegePlots - and we read that
	// list here: a handful of plots, no scan.
	// Values on the same scale as the loop above, so a siege competes with ordinary reinforcement rather
	// than pre-empting it, and loses on distance like anything else.
	bool bBestIsBarbSiege = false;
	if (!isBarbarian() && iCargo > 0 && AI_ISLAND_FOOTHOLD_ENABLE > 0)
	{
		const std::vector<int>& aiSiegePlots = GET_PLAYER(getOwnerINLINE()).AI_getBarbSiegePlots();
		int iMaxPath = AI_FOOTHOLD_SIEGE_REINFORCE_MAX_TURNS;

		// Hold course. The siege list is rebuilt from unit positions every turn, and a besieging stack
		// shuffles between the plots around its city - so its entry moves a tile most turns. Re-ranking
		// against the moved plot (and against every OTHER siege, at new distances) had transports flipping
		// targets and tacking mid-ocean instead of delivering. If we are already sailing a REINFORCE
		// mission whose destination is adjacent to a currently-live siege plot, that siege is still on and
		// still ours: keep sailing, consider nothing else this turn.
		CvPlot* pStickyPlot = NULL;
		if (getGroup()->AI_getMissionAIType() == MISSIONAI_REINFORCE)
		{
			CvPlot* pMissionPlot = getGroup()->AI_getMissionAIPlot();
			if (pMissionPlot != NULL)
			{
				for (uint iI = 0; iI < aiSiegePlots.size(); iI++)
				{
					CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(aiSiegePlots[iI]);
					if (pLoopPlot != NULL && stepDistance(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(),
						pMissionPlot->getX_INLINE(), pMissionPlot->getY_INLINE()) <= 1)
					{
						pStickyPlot = pMissionPlot;
						break;
					}
				}
			}
		}

		for (uint iI = 0; iI < aiSiegePlots.size(); iI++)
		{
			CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(aiSiegePlots[iI]);
			if (pLoopPlot == NULL)
			{
				continue;
			}

			if (pStickyPlot != NULL && pLoopPlot != pStickyPlot
				&& stepDistance(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(),
					pStickyPlot->getX_INLINE(), pStickyPlot->getY_INLINE()) > 1)
			{
				continue;
			}

			// Must be able to put the cargo ashore there.
			bool bSameWaterArea = bCanMoveAllTerrain;
			if (!bSameWaterArea)
			{
				for (int iJ = 0; iJ < iNumWaterAreas; iJ++)
				{
					if (pLoopPlot->isAdjacentToArea(aWaterAreas[iJ]))
					{
						bSameWaterArea = true;
						break;
					}
				}
			}

			if (!bSameWaterArea)
			{
				continue;
			}

			int iOurFightersHere = pLoopPlot->getNumDefenders(getOwnerINLINE());
			int iPathTurns;
			if (iOurFightersHere > 0 && generatePath(pLoopPlot, iFlags, true, &iPathTurns, iMaxPath))
			{
				int iValue = 10 * pLoopPlot->area()->getCitiesPerPlayer(BARBARIAN_PLAYER);
				iValue += 8 * iOurFightersHere;
				iValue += 3 * GET_PLAYER(getOwnerINLINE()).AI_adjacentPotentialAttackers(pLoopPlot);
				iValue *= 100;
				iValue /= (iPathTurns + 1);

				if (iValue > iBestValue)
				{
					iBestValue = iValue;
					pBestPlot = getPathEndTurnPlot();
					pBestAssaultPlot = pLoopPlot;
					bBestIsBarbSiege = true;
				}
			}
		}
	}
	// MOD - END - RI - Island Foothold AI


	if (pBestPlot && pBestAssaultPlot)
		return AI_transportGoTo(pBestPlot, pBestAssaultPlot, iFlags, MISSIONAI_REINFORCE);

	// Loop over other transport groups, looking for synchronized landing
	int iLoop;
	for(CvSelectionGroup* pLoopSelectionGroup = GET_PLAYER(getOwnerINLINE()).firstSelectionGroup(&iLoop); pLoopSelectionGroup; pLoopSelectionGroup = GET_PLAYER(getOwnerINLINE()).nextSelectionGroup(&iLoop))
	{
		if (pLoopSelectionGroup != getGroup())
		{
			//if (pLoopSelectionGroup->AI_getMissionAIType() == MISSIONAI_ASSAULT)
			if (pLoopSelectionGroup->AI_getMissionAIType() == MISSIONAI_ASSAULT && pLoopSelectionGroup->getHeadUnitAI() == UNITAI_ASSAULT_SEA) // K-Mod. (b/c assault is also used for ground units)
			{
				CvPlot* pLoopPlot = pLoopSelectionGroup->AI_getMissionAIPlot();

				if (pLoopPlot && isPotentialEnemy(pLoopPlot->getTeam(), pLoopPlot))
				{
					// MOD - START - Multiple City Water Areas
					//if ( bCanMoveAllTerrain || (pWaterArea != NULL && pLoopPlot->isAdjacentToArea(pWaterArea)) )
					bool bSameWaterArea = bCanMoveAllTerrain;
					if (!bSameWaterArea)
					{
						for (int iJ = 0; iJ < iNumWaterAreas; iJ++)
						{
							if (pLoopPlot->isAdjacentToArea(aWaterAreas[iJ]))
							{
								bSameWaterArea = true;
								break;
							}
						}
					}

					if (bSameWaterArea)
					// MOD - END - Multiple City Water Areas
					{
						int iTargetCities = pLoopPlot->area()->getCitiesPerPlayer(pLoopPlot->getOwnerINLINE());
						if (iTargetCities <= 0)
							continue;

						int iAssaultsHere = pLoopSelectionGroup->getCargo();

						if (iAssaultsHere < 3)
							continue;

						int iPathTurns;
						if (generatePath(pLoopPlot, iFlags, true, &iPathTurns))
						{
							CvPlot* pEndTurnPlot = getPathEndTurnPlot();

							int iOtherPathTurns = MAX_INT;
							//if (pLoopSelectionGroup->generatePath(pLoopSelectionGroup->plot(), pLoopPlot, iFlags, true, &iOtherPathTurns))
							// K-Mod. Use a different pathfinder, so that we don't clear our path data.
							KmodPathFinder loop_path;
							loop_path.SetSettings(pLoopSelectionGroup, iFlags, iPathTurns);
							if (loop_path.GeneratePath(pLoopPlot))
								// K-Mod end
							{
								//iOtherPathTurns += 1;
								iOtherPathTurns = loop_path.GetPathTurns(); // (K-Mod note: I'm not convinced the +1 thing is a good idea.)
							}
							else
							{
								continue;
							}

							FAssert(iOtherPathTurns <= iPathTurns);
							if (iPathTurns >= iOtherPathTurns + 5)
								continue;

							bool bCanCargoAllUnload = true;
							int iEnemyDefenders = pLoopPlot->getNumVisibleEnemyDefenders(this);
							if (iEnemyDefenders > 0 || pLoopPlot->isCity())
							{
								for (uint i = 0; i < aGroupCargo.size(); ++i)
								{
									CvUnit* pAttacker = aGroupCargo[i];
									if (!pLoopPlot->hasDefender(true, NO_PLAYER, pAttacker->getOwnerINLINE(), pAttacker, true))
									{
										bCanCargoAllUnload = false;
										break;
									}
									else if( pLoopPlot->isCity() && !(pLoopPlot->isVisible(getTeam(),false)) )
									{
										// Artillery can't naval invade, so don't try
										if( pAttacker->combatLimit() < 100 )
										{
											bCanCargoAllUnload = false;
											break;
										}
									}
								}
							}

							int iValue = (iAssaultsHere * 5);
							iValue += iTargetCities*10;

							iValue *= 100;

							/* original bts code
							// if more than 3 turns to get there, then put some randomness into our preference of distance
							// +/- 33%
							if (iPathTurns > 3)
							{
								int iPathAdjustment = GC.getGameINLINE().getSorenRandNum(67, "AI Assault Target");

								iPathTurns *= 66 + iPathAdjustment;
								iPathTurns /= 100;
							}
							iValue /= (iPathTurns + 1);
							*/
							// K-Mod. More consistent randomness, to prevent decisions from oscillating.
							iValue *= 70 + (AI_unitPlotHash(pLoopPlot, getGroup()->getNumUnits()) % 61);
							iValue /= 100;

							iValue /= (iPathTurns + 2);
							// K-Mod end

							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = pEndTurnPlot;
								pBestAssaultPlot = pLoopPlot;
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot && pBestAssaultPlot)
		return AI_transportGoTo(pBestPlot, pBestAssaultPlot, iFlags, MISSIONAI_REINFORCE);

	// Reinforce our cities in need
	for (CvCity* pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		// MOD - START - Multiple City Water Areas
		//if( bCanMoveAllTerrain || (pWaterArea != NULL && (pLoopCity->waterArea(true) == pWaterArea || pLoopCity->secondWaterArea() == pWaterArea)) )
		bool bSameWaterArea = bCanMoveAllTerrain;
		if (!bSameWaterArea)
		{
			int iNumCityWaterAreas;
			CvArea* aCityWaterAreas[MAX_CITY_WATER_AREAS];
			pLoopCity->waterAreas(aCityWaterAreas, iNumCityWaterAreas, true);
			for (int iI = 0; iI < iNumCityWaterAreas; iI++)
			{
				for (int iJ = 0; iJ < iNumWaterAreas; iJ++)
				{
					if (aCityWaterAreas[iI] == aWaterAreas[iJ])
					{
						bSameWaterArea = true;
						break;
					}
				}
			}
		}

		if (bSameWaterArea)
		// MOD - END - Multiple City Water Areas
		{
			int iValue = 0;
			if(pLoopCity->area()->getAreaAIType(getTeam()) == AREAAI_DEFENSIVE)
			{
				iValue = 3;
			}
			else if(pLoopCity->area()->getAreaAIType(getTeam()) == AREAAI_OFFENSIVE)
			{
				iValue = 2;
			}
			else if(pLoopCity->area()->getAreaAIType(getTeam()) == AREAAI_MASSING)
			{
				iValue = 1;
			}
			// MOD - START - RI - Island Foothold AI
			// Shipping defenders to our own cities on a barb-shared landmass is not an offensive
			// operation - allow it even when war plans elsewhere block barbarian assaults.
			else if( (bAttackBarbs || AI_ISLAND_FOOTHOLD_ENABLE > 0)
				&& (pLoopCity->area()->getCitiesPerPlayer(BARBARIAN_PLAYER) > 0) )
			// MOD - END - RI - Island Foothold AI
			{
				iValue = 1;
			}
			else
				continue;

			bool bCityDanger = pLoopCity->AI_isDanger();

			// MOD - START - RI - Island Foothold AI
			// A colony of ours on a landmass where barbarian cities remain, and where we mean to take them
			// (the area is MASSING), is a staging post and wants troops shipped to it - not because it is
			// in trouble, but because that is how the attack gets mounted at all. Every condition below is
			// about a city already in trouble (on the defensive, in danger, freshly captured), so a quiet
			// colony sitting on the barbarians' doorstep asked for nothing and got nothing: its owner
			// would ferry troops over only once the barbarians were already at its walls. That is how an
			// easy pair of neighbouring barbarian cities can survive for the rest of the game a few tiles
			// from a colony perfectly capable of taking them.
			//
			// Prey rather than barbarians specifically, which is what carries this to the world-map
			// scenarios: there the colony sits beside hunter-gatherer civs instead, and a colony that must
			// raise its own conquering army from a single newly founded city would take centuries to do it.
			// The mainland is where the production is, so the mainland ships the troops. HOSTILE prey only -
			// a quiet colony beside natives we are at peace with is not staging anything and should not be
			// pulling an army across the ocean; once war preparations begin it becomes a staging post and
			// this opens.
			// OFFENSIVE as well as MASSING, which matters only now that prey can be a real civ. Against
			// barbarians the colonised landmass sits at MASSING indefinitely, because OFFENSIVE is reached
			// only via bDeclaredTargets and nobody declares war on barbarians. A prey war walks a posture
			// CYCLE instead: MASSING while the war plan is preparing, then OFFENSIVE for the first ten turns
			// of the war proper (AI_getAtWarCounter < 10), then back to MASSING. Keyed on MASSING alone the
			// ferry would therefore cut out for precisely the ten turns after the declaration - the point at
			// which the campaign most needs feeding - and resume once the opening was already lost. Both
			// postures mean the same thing here: there is a war to prosecute on that landmass and the colony
			// is where the troops must land.
			AreaAITypes eColonyAreaAI = pLoopCity->area()->getAreaAIType(getTeam());
			bool bBarbStagingPost = (AI_ISLAND_FOOTHOLD_ENABLE > 0
				&& GET_PLAYER(getOwnerINLINE()).AI_countPreyCitiesInArea(pLoopCity->area(), true) > 0
				&& (eColonyAreaAI == AREAAI_MASSING || eColonyAreaAI == AREAAI_OFFENSIVE));
			// MOD - END - RI - Island Foothold AI

			//if( (bCity && pLoopCity->area() != area()) || bCityDanger || ((GC.getGameINLINE().getGameTurn() - pLoopCity->getGameTurnAcquired()) < 10 && pLoopCity->getPreviousOwner() != NO_PLAYER) )
			if (pLoopCity->area()->getAreaAIType(getTeam()) == AREAAI_DEFENSIVE || bCityDanger || bBarbStagingPost || (GC.getGameINLINE().getGameTurn() - pLoopCity->getGameTurnAcquired() < 10 && pLoopCity->getPreviousOwner() != NO_PLAYER)) // K-Mod
			{
				int iOurPower = std::max(1, pLoopCity->area()->getPower(getOwnerINLINE()));
				// Enemy power includes barb power
				int iEnemyPower = GET_TEAM(getTeam()).countEnemyPowerByArea(pLoopCity->area());

				// Don't send troops to areas we are dominating already
				// Don't require presence of enemy cities, just a dangerous force
				if( iOurPower < (3*iEnemyPower) )
				{
					int iPathTurns;
					if (generatePath(pLoopCity->plot(), iFlags, true, &iPathTurns))
					{
						iValue *= 10*pLoopCity->AI_cityThreat();

						iValue += 20 * GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_ASSAULT, getGroup());

						iValue *= std::min(iEnemyPower, 3*iOurPower);
						iValue /= iOurPower;

						iValue *= 100;

						// if more than 3 turns to get there, then put some randomness into our preference of distance
						// +/- 33%
						if (iPathTurns > 3)
						{
							int iPathAdjustment = GC.getGameINLINE().getSorenRandNum(67, "AI Assault Target");

							iPathTurns *= 66 + iPathAdjustment;
							iPathTurns /= 100;
						}

						iValue /= (iPathTurns + 6);

						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							//pBestPlot = (bCityDanger ? getPathEndTurnPlot() : pLoopCity->plot());
							pBestPlot = getPathEndTurnPlot(); // K-Mod (why did they have that other stuff?)
							pBestAssaultPlot = pLoopCity->plot();
						}
					}
				}
			}
		}
	}

	if (pBestPlot && pBestAssaultPlot)
	{
		return AI_transportGoTo(pBestPlot, pBestAssaultPlot, iFlags, MISSIONAI_REINFORCE);
	}

	// assist master in attacking
	if( GET_TEAM(getTeam()).isAVassal() )
	{
		TeamTypes eMasterTeam = NO_TEAM;

		for( int iI = 0; iI < MAX_CIV_TEAMS; iI++ )
		{
			if( GET_TEAM(getTeam()).isVassal((TeamTypes)iI) )
			{
				eMasterTeam = (TeamTypes)iI;
			}
		}

		if( (eMasterTeam != NO_TEAM) && GET_TEAM(getTeam()).isOpenBorders(eMasterTeam) )
		{
			for( int iI = 0; iI < MAX_CIV_PLAYERS; iI++ )
			{
				if( GET_PLAYER((PlayerTypes)iI).getTeam() == eMasterTeam )
				{
					for (CvCity* pLoopCity = GET_PLAYER((PlayerTypes)iI).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER((PlayerTypes)iI).nextCity(&iLoop))
					{
						if (pLoopCity->area() == area())
							continue; // otherwise we can just walk there. (probably)

						int iValue = 0;
						switch (pLoopCity->area()->getAreaAIType(eMasterTeam))
						{
						case AREAAI_OFFENSIVE:
							iValue = 2;
							break;

						case AREAAI_MASSING:
							iValue = 1;
							break;

						default:
							continue; // not an appropriate area.
						}

						// MOD - START - Multiple City Water Areas
						//if( bCanMoveAllTerrain || (pWaterArea != NULL && (pLoopCity->waterArea(true) == pWaterArea || pLoopCity->secondWaterArea() == pWaterArea)) )
						bool bSameWaterArea = bCanMoveAllTerrain;
						if (!bSameWaterArea)
						{
							int iNumCityWaterAreas;
							CvArea* aCityWaterAreas[MAX_CITY_WATER_AREAS];
							pLoopCity->waterAreas(aCityWaterAreas, iNumCityWaterAreas, true);
							for (int iI = 0; iI < iNumCityWaterAreas; iI++)
							{
								for (int iJ = 0; iJ < iNumWaterAreas; iJ++)
								{
									if (aCityWaterAreas[iI] == aWaterAreas[iJ])
									{
										bSameWaterArea = true;
										break;
									}
								}
							}
						}

						if (bSameWaterArea)
						// MOD - END - Multiple City Water Areas
						{
							int iOurPower = std::max(1, pLoopCity->area()->getPower(getOwnerINLINE()));
							iOurPower += GET_TEAM(eMasterTeam).countPowerByArea(pLoopCity->area());
							// Enemy power includes barb power
							int iEnemyPower = GET_TEAM(eMasterTeam).countEnemyPowerByArea(pLoopCity->area());

							// Don't send troops to areas we are dominating already
							// Don't require presence of enemy cities, just a dangerous force
							if( iOurPower < (2*iEnemyPower) )
							{
								int iPathTurns;
								if (generatePath(pLoopCity->plot(), iFlags, true, &iPathTurns))
								{
									iValue *= pLoopCity->AI_cityThreat();

									iValue += 10 * GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_ASSAULT, getGroup());

									iValue *= std::min(iEnemyPower, 3*iOurPower);
									iValue /= iOurPower;

									iValue *= 100;

									// if more than 3 turns to get there, then put some randomness into our preference of distance
									// +/- 33%
									if (iPathTurns > 3)
									{
										int iPathAdjustment = GC.getGameINLINE().getSorenRandNum(67, "AI Assault Target");

										iPathTurns *= 66 + iPathAdjustment;
										iPathTurns /= 100;
									}

									iValue /= (iPathTurns + 1);

									if (iValue > iBestValue)
									{
										iBestValue = iValue;
										pBestPlot = getPathEndTurnPlot();
										pBestAssaultPlot = pLoopCity->plot();
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot && pBestAssaultPlot)
		return AI_transportGoTo(pBestPlot, pBestAssaultPlot, iFlags, MISSIONAI_REINFORCE);

	return false;
}

// K-Mod. General function for moving assault groups - to reduce code duplication.
bool CvUnitAI::AI_transportGoTo(CvPlot* pEndTurnPlot, CvPlot* pTargetPlot, int iFlags, MissionAITypes eMissionAI)
{
	FAssert(pEndTurnPlot && pTargetPlot);
	FAssert(!pEndTurnPlot->isImpassable());

	if (getGroup()->AI_getMissionAIType() != eMissionAI)
	{
		// Cancel missions of all those coming to join departing transport
		int iLoop = 0;
		CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());

		for (CvSelectionGroup* pLoopGroup = kOwner.firstSelectionGroup(&iLoop); pLoopGroup != NULL; pLoopGroup = kOwner.nextSelectionGroup(&iLoop))
		{
			if (pLoopGroup != getGroup())
			{
				if (pLoopGroup->AI_getMissionAIType() == MISSIONAI_GROUP)
				{
					CvUnit* pMissionUnit = pLoopGroup->AI_getMissionAIUnit();

					if (pMissionUnit && pMissionUnit->getGroup() == getGroup() && !pLoopGroup->isFull())
					{
						pLoopGroup->clearMissionQueue();
						pLoopGroup->AI_setMissionAI(NO_MISSIONAI, 0, 0);
					}
				}
			}
		}
	}

	if (atPlot(pTargetPlot))
	{
		getGroup()->unloadAll(); // XXX is this dangerous (not pushing a mission...) XXX air units?

		getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, eMissionAI, pTargetPlot); // as per previous comment, let's push a mission
		
		return true;
	}
	else
	{
		if (getGroup()->isAmphibPlot(pTargetPlot))
		{
			// If target is actually an amphibious landing from pEndTurnPlot, then set pEndTurnPlot = pTargetPlot so that we can land this turn.
			if (pTargetPlot != pEndTurnPlot && stepDistance(pTargetPlot, pEndTurnPlot) == 1)
			{
				pEndTurnPlot = pTargetPlot;
			}

			// if our cargo isn't going to be ready to land, just wait.
			if (pTargetPlot == pEndTurnPlot && !getGroup()->canCargoAllMove())
			{
				// MOD - START - RI - Island Foothold AI
				// ...but NOT indefinitely against a barbarian target. Loading a unit finishes its moves
				// (CvUnit::setTransportUnit -> finishMoves), so a transport that tops its cargo up the same
				// turn it reaches the target can never satisfy canCargoAllMove - the just-boarded unit is
				// spent - and it sits at the gates forever, re-loading and re-waiting (the "reinforcements
				// just sit on their ships next to the barbarian city" livelock.
				
				int iCargoStuck = 0, iCargoMovable = 0;
				CLLNode<IDInfo>* pWaitNode = plot()->headUnitNode();
				while (pWaitNode != NULL)
				{
					CvUnit* pWaitUnit = ::getUnit(pWaitNode->m_data);
					pWaitNode = plot()->nextUnitNode(pWaitNode);
					if (pWaitUnit != NULL && pWaitUnit->isCargo()
						&& pWaitUnit->getTransportUnit()->getGroup() == getGroup()
						&& pWaitUnit->getDomainType() == DOMAIN_LAND)
					{
						if (pWaitUnit->canMove()) iCargoMovable++;
						else iCargoStuck++;
					}
				}

				// Partial landing is ONLY for REINFORCING an existing siege - never for an initial assault.
				// A reinforcement lands on ground our stack already holds (a plain disembark onto a
				// friendly-occupied plot, which always succeeds), so landing the movers now and the rest
				// next turn just accretes the siege. An initial ASSAULT lands amphibiously onto a still-
				// defended barbarian tile - and a lone mover often cannot win that assault, so it stays
				// aboard, still movable, and the group's move-loop re-tries the same landing over and over
				// within the one turn
				
				bool bLandBarbPartial = (AI_ISLAND_FOOTHOLD_ENABLE > 0
					&& pTargetPlot->isBarbarian() && iCargoMovable > 0
					&& eMissionAI == MISSIONAI_REINFORCE);


				if (!bLandBarbPartial)
				{
					getGroup()->pushMission(MISSION_SKIP, -1, -1, iFlags, false, false, eMissionAI, pTargetPlot);
					return true;
				}
				// else fall through: land the cargo that can move; the spent (just-loaded) units follow next turn.
				// MOD - END - RI - Island Foothold AI
			}
		}

		// declare war if we need to. (Note: AI_considerPathDOW checks for the declare war flag.)
		if (AI_considerPathDOW(pEndTurnPlot, iFlags))
		{
			if (!generatePath(pTargetPlot, iFlags, false))
				return false;
			pEndTurnPlot = getPathEndTurnPlot();
		}

		// Group all moveable land units together before landing,
		// this will help the AI to think more clearly about attacking on the next turn.
		if (pEndTurnPlot == pTargetPlot && !pTargetPlot->isWater() && !pTargetPlot->isCity())
		{
			CvSelectionGroup* pCargoGroup = NULL;
			CLLNode<IDInfo>* pUnitNode = getGroup()->headUnitNode();

			while (pUnitNode != NULL)
			{
				CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
				pUnitNode = getGroup()->nextUnitNode(pUnitNode);

				std::vector<CvUnit*> cargo_units;
				pLoopUnit->getCargoUnits(cargo_units);

				for (size_t i = 0; i < cargo_units.size(); i++)
				{
					if (cargo_units[i]->getGroup() != pCargoGroup &&
						cargo_units[i]->getDomainType() == DOMAIN_LAND && cargo_units[i]->canMove())
					{
						if (pCargoGroup)
						{
							cargo_units[i]->joinGroup(pCargoGroup);
						}
						else
						{
							if (!cargo_units[i]->getGroup()->canAllMove())
							{
								cargo_units[i]->joinGroup(NULL); // separate from units that can't move.
							}
							pCargoGroup = cargo_units[i]->getGroup();
						}
					}
				}
			}
		}

		if (atPlot(pEndTurnPlot))
		{
			getGroup()->pushMission(MISSION_SKIP, -1, -1, iFlags, false, false, eMissionAI, pTargetPlot);
			return true;
		}
		getGroup()->pushMission(MISSION_MOVE_TO, pEndTurnPlot->getX_INLINE(), pEndTurnPlot->getY_INLINE(), iFlags, false, false, eMissionAI, pTargetPlot);
		return true;
	}
}
// K-Mod end

// Returns true if a mission was pushed...

// Number of units aboard this group's transports that can hold ground after unloading.
int CvUnitAI::AI_cargoDefenderCount() const
{
	int iCount = 0;
	CvPlot* pPlot = plot();
	CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);
		CvUnit* pTransport = pLoopUnit->getTransportUnit();
		if (pTransport != NULL && pTransport->getGroup() == getGroup() && pLoopUnit->canDefend())
		{
			iCount++;
		}
	}
	return iCount;
}
// MOD - END - RI - Island Foothold AI

bool CvUnitAI::AI_settlerSeaTransport()
{
	PROFILE_FUNC();

	CLLNode<IDInfo>* pUnitNode;
	CvUnit* pLoopUnit;
	CvPlot* pLoopPlot;
	CvPlot* pPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestFoundPlot;
	CvArea* pWaterArea;
	bool bValid;
	int iValue;
	int iBestValue;
	int iI;

	FAssert(getCargo() > 0);
	FAssert(getUnitAICargo(UNITAI_SETTLE) > 0);

	if (!getGroup()->canCargoAllMove())
	{
		return false;
	}

	//New logic should allow some new tricks like 
	//unloading settlers when a better site opens up locally
	//and delivering settlers
	//to inland sites

	pWaterArea = plot()->waterArea();
	FAssertMsg(pWaterArea != NULL, "Ship out of water?");

	CvUnit* pSettlerUnit = NULL;
	pPlot = plot();
	pUnitNode = pPlot->headUnitNode();

	while (pUnitNode != NULL)
	{
		pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);

		if (pLoopUnit->getTransportUnit() == this)
		{
			if (pLoopUnit->AI_getUnitAIType() == UNITAI_SETTLE)
			{
				pSettlerUnit = pLoopUnit;
				break;
			}
		}
	}
	
	FAssert(pSettlerUnit != NULL);
	
	int iAreaBestFoundValue = 0;
	CvPlot* pAreaBestPlot = NULL;

	int iOtherAreaBestFoundValue = 0;
	CvPlot* pOtherAreaBestPlot = NULL;

	KmodPathFinder land_path;
	land_path.SetSettings(pSettlerUnit->getGroup(), MOVE_SAFE_TERRITORY);

	for (iI = 0; iI < GET_PLAYER(getOwnerINLINE()).AI_getNumCitySites(); iI++)
	{
		CvPlot* pCitySitePlot = GET_PLAYER(getOwnerINLINE()).AI_getCitySite(iI);
		if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pCitySitePlot, MISSIONAI_FOUND, getGroup()) == 0)
		{
			iValue = pCitySitePlot->getFoundValue(getOwnerINLINE());
			//if (pCitySitePlot->getArea() == getArea())
			if (pCitySitePlot->getArea() == getArea() && land_path.GeneratePath(pCitySitePlot)) // K-Mod
			{
				if (iValue > iAreaBestFoundValue)
				{
					iAreaBestFoundValue = iValue;
					pAreaBestPlot = pCitySitePlot;
				}
			}
			else
			{
				if (iValue > iOtherAreaBestFoundValue)
				{
					iOtherAreaBestFoundValue = iValue;
					pOtherAreaBestPlot = pCitySitePlot;
				}
			}
		}
	}
	if ((0 == iAreaBestFoundValue) && (0 == iOtherAreaBestFoundValue))
	{
		return false;
	}
	
	if (iAreaBestFoundValue > iOtherAreaBestFoundValue)
	{
		//let the settler walk.
		getGroup()->unloadAll();
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}
	
	iBestValue = 0;
	pBestPlot = NULL;
	pBestFoundPlot = NULL;

	// MOD - START - RI - Island Foothold AI
	int iDefenderCargo = AI_cargoDefenderCount();
	bool bFootholdEnabled = (AI_ISLAND_FOOTHOLD_ENABLE > 0);
	// MOD - END - RI - Island Foothold AI

	for (iI = 0; iI < GET_PLAYER(getOwnerINLINE()).AI_getNumCitySites(); iI++)
	{
		CvPlot* pCitySitePlot = GET_PLAYER(getOwnerINLINE()).AI_getCitySite(iI);
		if (!(pCitySitePlot->isVisibleEnemyUnit(this)))
		{
			// MOD - START - RI - Island Foothold AI
			// Don't deliver a settler to a barb-contested landmass unless it can hold: either enough
			// escorts ride aboard, or enough have already been staged and fortified on the site. And
			// don't deliver one at all where the way in is to capture a barbarian city instead.
			//
			// Unless the ship is full, in which case this is simply everything we can bring, and refusing
			// gains nothing: a full convoy cannot pick up more escorts (the gathering code lives behind
			// !isFull()) and cannot deliver, so it sails in circles for the rest of the game. The
			// requirement is written in defenders, but a hull holds what it holds - a small early
			// transport carrying a settler has ONE berth left, so a site asking for three could never be
			// served no matter how many defenders were standing on the dock. Observed: a civ's convoys
			// blocked 482 times carrying one escort against a requirement of three, never founding
			// anything. Better to land with a full boat than to never land at all; the requirement still
			// governs whether we sail at all and where we go, which is what it is for.
			
			if (GET_PLAYER(getOwnerINLINE()).AI_isFootholdConquestOnly(pCitySitePlot->area())
				|| (!getGroup()->isFull()
					&& !GET_PLAYER(getOwnerINLINE()).AI_isFootholdReady(pCitySitePlot, iDefenderCargo)))
			{
				if (bFootholdEnabled)
				{
					continue;
				}
			}
			// MOD - END - RI - Island Foothold AI
			if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pCitySitePlot, MISSIONAI_FOUND, getGroup(), 4) == 0)
			{
				int iPathTurns;
				// BBAI TODO: Nearby plots too if much shorter (settler walk from there)
				// also, if plots are in area player already has cities, then may not be coastal ... (see Earth 1000 AD map for Inca)
				if (generatePath(pCitySitePlot, 0, true, &iPathTurns))
				{
					iValue = pCitySitePlot->getFoundValue(getOwnerINLINE());
					iValue *= 1000;
					iValue /= (2 + iPathTurns);

					// MOD - START - RI - Island Foothold AI
					// Stay with the site we are already sailing to. This choice is remade from scratch
					// every turn and is divided by path turns, so as the boat moves the ranking between
					// comparable sites flips and it turns around: a settler transport would tour the map
					// for twenty turns chasing whichever site was momentarily nearest, and deliver
					// nothing. (AI_assaultSeaTransport carries the same tie-break for exactly this
					// reason - "if we're already en-route somewhere, try to keep going there" - but the
					// settler path never got it.) A rival site must now be clearly better to make us
					// change our mind, not merely a tile closer this turn.
					
					if (getGroup()->AI_getMissionAIType() == MISSIONAI_FOUND
						&& getGroup()->AI_getMissionAIPlot() == pCitySitePlot)
					{
						iValue = iValue * 3 / 2;
					}
					// MOD - END - RI - Island Foothold AI

					if (iValue > iBestValue)
					{
						iBestValue = iValue;
						pBestPlot = getPathEndTurnPlot();
						pBestFoundPlot = pCitySitePlot;
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestFoundPlot != NULL))
	{
		FAssert(!(pBestPlot->isImpassable()));

		if ((pBestPlot == pBestFoundPlot) || (stepDistance(pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), pBestFoundPlot->getX_INLINE(), pBestFoundPlot->getY_INLINE()) == 1))
		{
			if (atPlot(pBestFoundPlot))
			{
				unloadAll(); // XXX is this dangerous (not pushing a mission...) XXX air units?
				getGroup()->setActivityType(ACTIVITY_AWAKE); // K-Mod
				return true;
			}
			else
			{
				getGroup()->pushMission(MISSION_MOVE_TO, pBestFoundPlot->getX_INLINE(), pBestFoundPlot->getY_INLINE(), 0, false, false, MISSIONAI_FOUND, pBestFoundPlot);
				return true;
			}
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_FOUND, pBestFoundPlot);
			return true;
		}
	}

	//Try original logic
	//(sometimes new logic breaks)
	pPlot = plot();

	iBestValue = 0;
	pBestPlot = NULL;
	pBestFoundPlot = NULL;
	
	int iMinFoundValue = GET_PLAYER(getOwnerINLINE()).AI_getMinFoundValue();

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		//if (pLoopPlot->isCoastalLand())
		// K-Mod. Only consider areas we have explored, and only land if we know there is something we want to settle.
		int iAreaBest; // (currently unused)
		if (pLoopPlot->isCoastalLand() && pLoopPlot->isRevealed(getTeam(), false) && GET_PLAYER(getOwnerINLINE()).AI_getNumAreaCitySites(pLoopPlot->getArea(), iAreaBest) > 0)
		// K-Mod end
		{
			iValue = pLoopPlot->getFoundValue(getOwnerINLINE());

			if ((iValue > iBestValue) && (iValue >= iMinFoundValue))
			{
				bValid = false;

				pUnitNode = pPlot->headUnitNode();

				while (pUnitNode != NULL)
				{
					pLoopUnit = ::getUnit(pUnitNode->m_data);
					pUnitNode = pPlot->nextUnitNode(pUnitNode);

					if (pLoopUnit->getTransportUnit() == this)
					{
						if (pLoopUnit->canFound(pLoopPlot))
						{
							bValid = true;
							break;
						}
					}
				}

				// MOD - START - RI - Island Foothold AI
				if (bValid && bFootholdEnabled)
				{
					// Same "a full boat has brought all it can" allowance as the loop above.
					if (GET_PLAYER(getOwnerINLINE()).AI_isFootholdConquestOnly(pLoopPlot->area())
						|| (!getGroup()->isFull()
							&& !GET_PLAYER(getOwnerINLINE()).AI_isFootholdReady(pLoopPlot, iDefenderCargo)))
					{
						bValid = false;
					}
				}
				// MOD - END - RI - Island Foothold AI

				if (bValid)
				{
					if (!(pLoopPlot->isVisibleEnemyUnit(this)))
					{
						if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_FOUND, getGroup(), 4) == 0)
						{
							if (generatePath(pLoopPlot, 0, true))
							{
								iBestValue = iValue;
								pBestPlot = getPathEndTurnPlot();
								pBestFoundPlot = pLoopPlot;
							}
						}
					}
				}
			}
		}
	}
	
	if ((pBestPlot != NULL) && (pBestFoundPlot != NULL))
	{
		FAssert(!(pBestPlot->isImpassable()));

		if ((pBestPlot == pBestFoundPlot) || (stepDistance(pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), pBestFoundPlot->getX_INLINE(), pBestFoundPlot->getY_INLINE()) == 1))
		{
			if (atPlot(pBestFoundPlot))
			{
				unloadAll(); // XXX is this dangerous (not pushing a mission...) XXX air units?
				getGroup()->setActivityType(ACTIVITY_AWAKE); // K-Mod
				return true;
			}
			else
			{
				getGroup()->pushMission(MISSION_MOVE_TO, pBestFoundPlot->getX_INLINE(), pBestFoundPlot->getY_INLINE(), 0, false, false, MISSIONAI_FOUND, pBestFoundPlot);
				return true;
			}
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_FOUND, pBestFoundPlot);
			return true;
		}
	}
	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_settlerSeaFerry()
{
	PROFILE_FUNC();

	FAssert(getCargo() > 0);
	FAssert(getUnitAICargo(UNITAI_WORKER) > 0);

	if (!getGroup()->canCargoAllMove())
	{
		return false;
	}

	CvArea* pWaterArea = plot()->waterArea();
	FAssertMsg(pWaterArea != NULL, "Ship out of water?");

	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;
	CvPlot* pBestIslandPlot = NULL; // advc.040
	
	CvCity* pLoopCity;
	int iLoop;
	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		int iValue = pLoopCity->AI_getWorkersNeeded()
				// f1rpo: Just as we subtract AI_totalAreaUnitAIs a few lines below
				- pLoopCity->AI_getWorkersHave();
		if (iValue > 0)
		{
			iValue -= GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_FOUND, getGroup());
			if (iValue > 0)
			{
				int iPathTurns;
				if (generatePath(pLoopCity->plot(), 0, true, &iPathTurns))
				{
					iValue += std::max(0, (GET_PLAYER(getOwnerINLINE()).AI_neededWorkers(pLoopCity->area()) - GET_PLAYER(getOwnerINLINE()).AI_totalAreaUnitAIs(pLoopCity->area(), UNITAI_WORKER)));
					iValue *= 1000;
					iValue /= 4 + iPathTurns;
					if (atPlot(pLoopCity->plot()))
					{
						iValue += 100;
					}
					else
					{
						iValue += GC.getGame().getSorenRandNum(100, "AI settler sea ferry");
					}
					if (iValue > iBestValue)
					{
						iBestValue = iValue;
						pBestPlot = pLoopCity->plot();							
					}
				}
			}
		}
	}
	
	// <advc.040> Also target unimproved bonus plots on small disconnected islands
	{
		for (int iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
		{
			CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);
			if (pLoopPlot->isWater())
				continue;
			if (pLoopPlot->getOwnerINLINE() != getOwnerINLINE())
				continue;
			CvArea* pLandArea = pLoopPlot->area();
			if (pLandArea->getNumTiles() >= 4)
				continue;
			if (pLandArea->getCitiesPerPlayer(getOwnerINLINE()) > 0)
				continue;
			if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_FOUND, getGroup()) > 0)
				continue;
			BuildTypes eBestBuild = NO_BUILD;
			CvCity* pWorkingCity = pLoopPlot->getWorkingCity();
			if (pWorkingCity != NULL)
			{
				// Within a city's working radius -- use the full cached AI evaluation
				int iTileIndex = pWorkingCity->getCityPlotIndex(pLoopPlot);
				int iBuildTemp = pWorkingCity->AI_getBestBuild(iTileIndex);
				if (iBuildTemp != NO_BUILD)
					eBestBuild = (BuildTypes)iBuildTemp;
			}
			else
			{
				// Remote island -- only a bonus resource trade-connection justifies the trip
				BonusTypes eBonus = pLoopPlot->getNonObsoleteBonusType(getTeam());
				if (eBonus != NO_BONUS)
				{
					CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());
					for (int iBuild = 0; iBuild < GC.getNumBuildInfos() && eBestBuild == NO_BUILD; iBuild++)
					{
						ImprovementTypes eImpr = (ImprovementTypes)GC.getBuildInfo((BuildTypes)iBuild).getImprovement();
						if (eImpr == NO_IMPROVEMENT)
							continue;
						if (!kOwner.doesImprovementConnectBonus(eImpr, eBonus))
							continue;
						if (pLoopPlot->getImprovementType() != eImpr)
							eBestBuild = (BuildTypes)iBuild;
					}
				}
			}
			if (eBestBuild == NO_BUILD)
				continue;
			int iPathTurns;
			if (!generatePath(pLoopPlot, 0, true, &iPathTurns))
				continue;
			int iValue = 500;
			iValue /= 4 + iPathTurns;
			iValue += GC.getGame().getSorenRandNum(50, "AI settler sea ferry island");
			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				pBestIslandPlot = pLoopPlot;
				pBestPlot = getPathEndTurnPlot();
			}
		}
	}

	if (pBestIslandPlot != NULL)
	{
		if (atPlot(pBestIslandPlot))
		{
			unloadAll(); // XXX is this dangerous (not pushing a mission...) XXX air units?
			getGroup()->setActivityType(ACTIVITY_AWAKE); // K-Mod
			return true;
		}
		else if (stepDistance(pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(),
				 pBestIslandPlot->getX_INLINE(), pBestIslandPlot->getY_INLINE()) <= 1)
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBestIslandPlot->getX_INLINE(), pBestIslandPlot->getY_INLINE(), 0, false, false, MISSIONAI_FOUND, pBestIslandPlot);
			return true;
		}
		else
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_FOUND, pBestIslandPlot);
			return true;
		}
	}
	else if (pBestPlot != NULL)
	{
		if (atPlot(pBestPlot))
		{
			unloadAll(); // XXX is this dangerous (not pushing a mission...) XXX air units?
			getGroup()->setActivityType(ACTIVITY_AWAKE); // K-Mod
			return true;
		}
		else
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_FOUND, pBestPlot);
			return true;
		}
	}
	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_specialSeaTransportMissionary()
{
	//PROFILE_FUNC();

	CLLNode<IDInfo>* pUnitNode;
	CvCity* pCity;
	CvUnit* pMissionaryUnit;
	CvUnit* pLoopUnit;
	CvPlot* pLoopPlot;
	CvPlot* pPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestSpreadPlot;
	int iPathTurns;
	int iValue;
	int iCorpValue;
	int iBestValue;
	int iI, iJ;
	bool bExecutive = false;

	FAssert(getCargo() > 0);
	FAssert(getUnitAICargo(UNITAI_MISSIONARY) > 0);

	if (!getGroup()->canCargoAllMove())
	{
		return false;
	}

	pPlot = plot();

	pMissionaryUnit = NULL;

	pUnitNode = pPlot->headUnitNode();

	while (pUnitNode != NULL)
	{
		pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);

		if (pLoopUnit->getTransportUnit() == this)
		{
			if (pLoopUnit->AI_getUnitAIType() == UNITAI_MISSIONARY)
			{
				pMissionaryUnit = pLoopUnit;
				break;
			}
		}
	}

	if (pMissionaryUnit == NULL)
	{
		return false;
	}

	iBestValue = 0;
	pBestPlot = NULL;
	pBestSpreadPlot = NULL;

	// XXX what about non-coastal cities?
	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (pLoopPlot->isCoastalLand())
		{
			pCity = pLoopPlot->getPlotCity();

			if (pCity != NULL)
			{
				iValue = 0;
				iCorpValue = 0;

				for (iJ = 0; iJ < GC.getNumReligionInfos(); iJ++)
				{
					if (pMissionaryUnit->canSpread(pLoopPlot, ((ReligionTypes)iJ)))
					{
						if (GET_PLAYER(getOwnerINLINE()).getStateReligion() == ((ReligionTypes)iJ))
						{
							iValue += 3;
						}

						if (GET_PLAYER(getOwnerINLINE()).hasHolyCity((ReligionTypes)iJ))
						{
							iValue++;
						}
					}
				}

				for (iJ = 0; iJ < GC.getNumCorporationInfos(); iJ++)
				{
					if (pMissionaryUnit->canSpreadCorporation(pLoopPlot, ((CorporationTypes)iJ)))
					{
						if (GET_PLAYER(getOwnerINLINE()).hasHeadquarters((CorporationTypes)iJ))
						{
							iCorpValue += 3;
						}
					}
				}

				if (iValue > 0)
				{
					if (!(pLoopPlot->isVisibleEnemyUnit(this)))
					{
						if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_SPREAD, getGroup()) == 0)
						{
							if (generatePath(pLoopPlot, 0, true, &iPathTurns))
							{
								iValue *= pCity->getPopulation();

								if (pCity->getOwnerINLINE() == getOwnerINLINE())
								{
									iValue *= 4;
								}
								else if (pCity->getTeam() == getTeam())
								{
									iValue *= 3;
								}

								if (pCity->getReligionCount() == 0)
								{
									iValue *= 2;
								}

								iValue /= (pCity->getReligionCount() + 1);

								FAssert(iPathTurns > 0);

								if (iPathTurns == 1)
								{
									iValue *= 2;
								}

								iValue *= 1000;

								iValue /= (iPathTurns + 1);

								if (iValue > iBestValue)
								{
									iBestValue = iValue;
									pBestPlot = getPathEndTurnPlot();
									pBestSpreadPlot = pLoopPlot;
									bExecutive = false;
								}
							}
						}
					}
				}

				if (iCorpValue > 0)
				{
					if (!(pLoopPlot->isVisibleEnemyUnit(this)))
					{
						if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_SPREAD_CORPORATION, getGroup()) == 0)
						{
							if (generatePath(pLoopPlot, 0, true, &iPathTurns))
							{
								iCorpValue *= pCity->getPopulation();

								FAssert(iPathTurns > 0);

								if (iPathTurns == 1)
								{
/************************************************************************************************/
/* UNOFFICIAL_PATCH                       02/22/10                                jdog5000      */
/*                                                                                              */
/* Bugfix                                                                                       */
/************************************************************************************************/
/* original bts code
									iValue *= 2;
*/
									iCorpValue *= 2;
/************************************************************************************************/
/* UNOFFICIAL_PATCH                        END                                                  */
/************************************************************************************************/
								}

								iCorpValue *= 1000;

								iCorpValue /= (iPathTurns + 1);

								if (iCorpValue > iBestValue)
								{
									iBestValue = iCorpValue;
									pBestPlot = getPathEndTurnPlot();
									pBestSpreadPlot = pLoopPlot;
									bExecutive = true;
								}
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestSpreadPlot != NULL))
	{
		FAssert(!(pBestPlot->isImpassable()) || canMoveImpassable());

		if ((pBestPlot == pBestSpreadPlot) || (stepDistance(pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), pBestSpreadPlot->getX_INLINE(), pBestSpreadPlot->getY_INLINE()) == 1))
		{
			if (atPlot(pBestSpreadPlot))
			{
				unloadAll(); // XXX is this dangerous (not pushing a mission...) XXX air units?
				getGroup()->setActivityType(ACTIVITY_AWAKE); // K-Mod
				return true;
			}
			else
			{
				getGroup()->pushMission(MISSION_MOVE_TO, pBestSpreadPlot->getX_INLINE(), pBestSpreadPlot->getY_INLINE(), 0, false, false, bExecutive ? MISSIONAI_SPREAD_CORPORATION : MISSIONAI_SPREAD, pBestSpreadPlot);
				return true;
			}
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, bExecutive ? MISSIONAI_SPREAD_CORPORATION : MISSIONAI_SPREAD, pBestSpreadPlot);
			return true;
		}
	}

	return false;
}

// MOD - START - Inquisition
// Returns true if a mission was pushed...
bool CvUnitAI::AI_specialSeaTransportInquisitor()
{
	PROFILE_FUNC();

	CLLNode<IDInfo>* pUnitNode;
	CvCity* pCity;
	CvUnit* pInquisitorUnit;
	CvUnit* pLoopUnit;
	CvPlot* pLoopPlot;
	CvPlot* pPlot;
	CvPlot* pBestPlot;
	CvPlot* pBestRemovePlot;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iI;

	FAssert(getCargo() > 0);
	FAssert(getUnitAICargo(UNITAI_INQUISITOR) > 0);

	if (!getGroup()->canCargoAllMove())
	{
		return false;
	}

	pPlot = plot();

	pInquisitorUnit = NULL;

	pUnitNode = pPlot->headUnitNode();

	while (pUnitNode != NULL)
	{
		pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);

		if (pLoopUnit->getTransportUnit() == this)
		{
			if (pLoopUnit->AI_getUnitAIType() == UNITAI_INQUISITOR)
			{
				pInquisitorUnit = pLoopUnit;
				break;
			}
		}
	}

	if (pInquisitorUnit == NULL)
	{
		return false;
	}

	iBestValue = 0;
	pBestPlot = NULL;
	pBestRemovePlot = NULL;

	// XXX what about non-coastal cities?
	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (pLoopPlot->isCoastalLand())
		{
			pCity = pLoopPlot->getPlotCity();

			if (pCity != NULL)
			{
				// MOD - START - RI - Religion Rework: valued as on land
				iValue = GET_PLAYER(getOwnerINLINE()).AI_inquisitionCityValue(pInquisitorUnit, pCity);
				// MOD - END - RI - Religion Rework

				if (iValue > 0)
				{
					if (!(pLoopPlot->isVisibleEnemyUnit(getOwnerINLINE())))
					{
						if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_REMOVE_RELIGION, getGroup()) == 0)
						{
							if (generatePath(pLoopPlot, 0, true, &iPathTurns))
							{
								FAssert(iPathTurns > 0);

								if (iPathTurns == 1)
								{
									iValue *= 2;
								}

								iValue *= 1000;

								iValue /= (iPathTurns + 1);

								if (iValue > iBestValue)
								{
									iBestValue = iValue;
									pBestPlot = getPathEndTurnPlot();
									pBestRemovePlot = pLoopPlot;
								}
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestRemovePlot != NULL))
	{
		FAssert(!(pBestPlot->isImpassable()));

		if ((pBestPlot == pBestRemovePlot) || (stepDistance(pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), pBestRemovePlot->getX_INLINE(), pBestRemovePlot->getY_INLINE()) == 1))
		{
			if (atPlot(pBestRemovePlot))
			{
				unloadAll(); // XXX is this dangerous (not pushing a mission...) XXX air units?
				return true;
			}
			else
			{
				getGroup()->pushMission(MISSION_MOVE_TO, pBestRemovePlot->getX_INLINE(), pBestRemovePlot->getY_INLINE(), 0, false, false, MISSIONAI_REMOVE_RELIGION, pBestRemovePlot);
				return true;
			}
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_REMOVE_RELIGION, pBestRemovePlot);
			return true;
		}
	}

	return false;
}
// MOD - END - Inquisition


// The body of this function has been completely deleted and rewriten for K-Mod
// Returns true if a mission was pushed...
bool CvUnitAI::AI_specialSeaTransportSpy()
{
	const CvTeamAI& kOurTeam = GET_TEAM(getTeam());
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());

	std::vector<int> base_value(MAX_CIV_PLAYERS);

	int iTotalPoints = kOurTeam.getTotalUnspentEspionage();

	int iBestValue = 0;
	PlayerTypes eBestTarget = NO_PLAYER;

	for (int i = 0; i < MAX_CIV_PLAYERS; i++)
	{
		const CvPlayerAI& kLoopPlayer = GET_PLAYER((PlayerTypes)i);

		if (kLoopPlayer.getTeam() == getTeam() || !kOurTeam.isHasMet(kLoopPlayer.getTeam()))
		{
			base_value[i] = 0;
		}
		else
		{
			int iValue = 1000 * kOurTeam.getEspionagePointsAgainstTeam(kLoopPlayer.getTeam()) / std::max(1, iTotalPoints);

			if (kOwner.AI_isMaliciousEspionageTarget((PlayerTypes)i))
				iValue = 3*iValue/2;

			if (kOurTeam.isAtWar(kLoopPlayer.getTeam()) && !isInvisible(kLoopPlayer.getTeam(), false))
			{
				iValue /= 3; // it might be too risky.
			}

			if (kOurTeam.AI_hasCitiesInPrimaryArea(kLoopPlayer.getTeam()))
				iValue /= 6;

			iValue *= 100 - kOurTeam.AI_getAttitudeWeight(kLoopPlayer.getTeam())/2;

			base_value[i] = iValue; // of order 1000 * percentage of espionage. (~20000)

			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				eBestTarget = (PlayerTypes)i;
			}
		}
	}

	if (eBestTarget == NO_PLAYER)
		return false;

	iBestValue = 0; // was best player value, now it is best plot value
	CvPlot* pTargetPlot = 0;
	CvPlot* pEndTurnPlot = 0;

	for (int i = 0; i < GC.getMapINLINE().numPlotsINLINE(); i++)
	{
		CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(i);
		PlayerTypes ePlotOwner = pLoopPlot->getRevealedOwner(getTeam(), false);

		// only consider coast plots, owned by civ teams, with base value greater than the current best
		if (ePlotOwner == NO_PLAYER || ePlotOwner >= MAX_CIV_PLAYERS || !pLoopPlot->isCoastalLand() || iBestValue >= base_value[ePlotOwner] || pLoopPlot->area()->getCitiesPerPlayer(ePlotOwner) == 0)
			continue;

		//FAssert(pLoopPlot->isRevealed(getTeam(), false)); // otherwise, how do we have a revealed owner?
		// Actually, the owner gets revealed when any of the adjacent plots are visable - so this assert is not always true. I think it's fair to consider this plot anyway.

		int iValue = base_value[ePlotOwner];

		iValue *= 2;
		iValue /= 2 + kOwner.AI_totalAreaUnitAIs(pLoopPlot->area(), UNITAI_SPY);

		CvCity* pPlotCity = pLoopPlot->getPlotCity();
		if (pPlotCity && !kOurTeam.isAtWar(GET_PLAYER(ePlotOwner).getTeam())) // don't go directly to cities if we are at war.
		{
			iValue *= 100;
			iValue /= std::max(100, 3 * kOwner.getEspionageMissionCostModifier(NO_ESPIONAGEMISSION, ePlotOwner, pLoopPlot));
		}
		else
		{
			iValue /= 5;
		}

		if (GET_PLAYER(ePlotOwner).AI_isDoVictoryStrategyLevel4() && !GET_PLAYER(ePlotOwner).AI_isPrimaryArea(pLoopPlot->area()))
		{
			iValue /= 4;
		}

		FAssert(iValue <= base_value[ePlotOwner]);
		int iPathTurns;
		if (iValue > iBestValue && generatePath(pLoopPlot, 0, true, &iPathTurns))
		{
			iValue *= 10;
			iValue /= 3 + iPathTurns;
			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				pTargetPlot = pLoopPlot;
				pEndTurnPlot = getPathEndTurnPlot();
			}
		}
	}

	if (pTargetPlot)
	{
		if (atPlot(pTargetPlot))
		{
			getGroup()->unloadAll();
			getGroup()->setActivityType(ACTIVITY_AWAKE);
			return true; // no actual mission pushed, but we need to rethink our next move.
		}
		else
		{
			if (canMoveInto(pEndTurnPlot) || getGroup()->canCargoAllMove()) // (without this, we could get into an infinite loop when the cargo isn't ready to move)
			{
				if (gUnitLogLevel > 2 && pTargetPlot->getOwnerINLINE() != NO_PLAYER && generatePath(pTargetPlot, 0, true, 0, 1))
				{
					logBBAI("      %S lands sea-spy in %S territory. (%d percent of unspent points)", // apparently it's impossible to actually use a % sign in this Microsoft version of vsnprintf. madness
						kOurTeam.getName().GetCString(), GET_PLAYER(pTargetPlot->getOwnerINLINE()).getCivilizationDescription(0), kOurTeam.getEspionagePointsAgainstTeam(pTargetPlot->getTeam())*100/iTotalPoints);
				}

				getGroup()->pushMission(MISSION_MOVE_TO, pEndTurnPlot->getX_INLINE(), pEndTurnPlot->getY_INLINE(), 0, false, false, MISSIONAI_ATTACK_SPY, pTargetPlot);
				return true;
			}
			else
			{
				// need to wait for our cargo to be ready
				getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_ATTACK_SPY, pTargetPlot);
				return true;
			}
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_carrierSeaTransport()
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pLoopPlotAir;
	CvPlot* pBestPlot;
	CvPlot* pBestCarrierPlot;
	int iMaxAirRange;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iDX, iDY;
	int iI;

	iMaxAirRange = 0;

	std::vector<CvUnit*> aCargoUnits;
	getCargoUnits(aCargoUnits);
	for (uint i = 0; i < aCargoUnits.size(); ++i)
	{
		iMaxAirRange = std::max(iMaxAirRange, aCargoUnits[i]->airRange());
	}

	if (iMaxAirRange == 0)
	{
		return false;
	}

	iBestValue = 0;
	pBestPlot = NULL;
	pBestCarrierPlot = NULL;

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      02/22/10                                jdog5000      */
/*                                                                                              */
/* Naval AI, War tactics, Efficiency                                                            */
/************************************************************************************************/
	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot))
		{
			if (pLoopPlot->isAdjacentToLand())
			{
				if (!(pLoopPlot->isVisibleEnemyUnit(this)))
				{
					iValue = 0;

					for (iDX = -(iMaxAirRange); iDX <= iMaxAirRange; iDX++)
					{
						for (iDY = -(iMaxAirRange); iDY <= iMaxAirRange; iDY++)
						{
							pLoopPlotAir = plotXY(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), iDX, iDY);

							if (pLoopPlotAir != NULL)
							{
								if (plotDistance(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), pLoopPlotAir->getX_INLINE(), pLoopPlotAir->getY_INLINE()) <= iMaxAirRange)
								{
									if (!(pLoopPlotAir->isBarbarian()))
									{
										if (potentialWarAction(pLoopPlotAir))
										{
											if (pLoopPlotAir->isCity())
											{
												iValue += 3;

												// BBAI: Support invasions
												iValue += (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlotAir, MISSIONAI_ASSAULT, getGroup(), 2) * 6);
											}

											if (pLoopPlotAir->getImprovementType() != NO_IMPROVEMENT)
											{
												iValue += 2;
											}

											if (plotDistance(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), pLoopPlotAir->getX_INLINE(), pLoopPlotAir->getY_INLINE()) <= iMaxAirRange/2)
											{
												// BBAI: Support/air defense for land troops
												iValue += pLoopPlotAir->plotCount(PUF_canDefend, -1, -1, getOwnerINLINE());
											}
										}
									}
								}
							}
						}
					}

					if( iValue > 0 )
					{
						iValue *= 1000;

						for (int iDirection = 0; iDirection < NUM_DIRECTION_TYPES; iDirection++)
						{
							CvPlot* pDirectionPlot = plotDirection(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), (DirectionTypes)iDirection);
							if (pDirectionPlot != NULL)
							{
								if (pDirectionPlot->isCity() && isEnemy(pDirectionPlot->getTeam(), pLoopPlot))
								{
									iValue /= 2;
									break;
								}
							}
						}

						if (iValue > iBestValue)
						{
							bool bStealth = (getInvisibleType() != NO_INVISIBLE);
							if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_CARRIER, getGroup(), bStealth ? 5 : 3) <= (bStealth ? 0 : 3))
							{
								if (generatePath(pLoopPlot, 0, true, &iPathTurns))
								{
									iValue /= (iPathTurns + 1);

									if (iValue > iBestValue)
									{
										iBestValue = iValue;
										pBestPlot = getPathEndTurnPlot();
										pBestCarrierPlot = pLoopPlot;
									}
								}
							}
						}
					}
				}
			}
		}
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

	if ((pBestPlot != NULL) && (pBestCarrierPlot != NULL))
	{
		if (atPlot(pBestCarrierPlot))
		{
			if (getGroup()->hasCargo())
			{
				CvPlot* pPlot = plot();

				int iNumUnits = pPlot->getNumUnits();

				for (int i = 0; i < iNumUnits; ++i)
				{
					bool bDone = true;
					CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();
					while (pUnitNode != NULL)
					{
						CvUnit* pCargoUnit = ::getUnit(pUnitNode->m_data);
						pUnitNode = pPlot->nextUnitNode(pUnitNode);
					
						if (pCargoUnit->isCargo())
						{
							FAssert(pCargoUnit->getTransportUnit() != NULL);
							if (pCargoUnit->getOwnerINLINE() == getOwnerINLINE() && (pCargoUnit->getTransportUnit()->getGroup() == getGroup()) && (pCargoUnit->getDomainType() == DOMAIN_AIR))
							{
								if (pCargoUnit->canMove() && pCargoUnit->isGroupHead())
								{
									// careful, this might kill the cargo group
									if (pCargoUnit->getGroup()->AI_update())
									{
										bDone = false;
										break;
									}
								}
							}
						}
					}

					if (bDone)
					{
						break;
					}
				}
			}

			if (canPlunder(pBestCarrierPlot))
			{
				getGroup()->pushMission(MISSION_PLUNDER, -1, -1, 0, false, false, MISSIONAI_CARRIER, pBestCarrierPlot);
			}
			else
			{
				getGroup()->pushMission(MISSION_SKIP);
			}
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_CARRIER, pBestCarrierPlot);
			return true;
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_connectPlot(CvPlot* pPlot, int iRange)
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	int iLoop;

	FAssert(canBuildRoute());

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      08/19/09                                jdog5000      */
/*                                                                                              */
/* Unit AI, Efficiency                                                                          */
/************************************************************************************************/
	// BBAI efficiency: check area for land units before generating paths
	if( (getDomainType() == DOMAIN_LAND) && (pPlot->area() != area()) && !(getGroup()->canMoveAllTerrain()) )
	{
		return false;
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

	if (!(pPlot->isVisibleEnemyUnit(this)))
	{
		if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pPlot, MISSIONAI_BUILD, getGroup(), iRange) == 0)
		{
			if (generatePath(pPlot, MOVE_SAFE_TERRITORY, true))
			{
				for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
				{
					if (!(pPlot->isConnectedTo(pLoopCity)))
					{
						FAssertMsg(pPlot->getPlotCity() != pLoopCity, "pPlot->getPlotCity() is not expected to be equal with pLoopCity");

						if (plot()->getPlotGroup(getOwnerINLINE()) == pLoopCity->plot()->getPlotGroup(getOwnerINLINE()))
						{
							getGroup()->pushMission(MISSION_ROUTE_TO, pPlot->getX_INLINE(), pPlot->getY_INLINE(), MOVE_SAFE_TERRITORY, false, false, MISSIONAI_BUILD, pPlot);
							return true;
						}
					}
				}

				for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
				{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      08/19/09                                jdog5000      */
/*                                                                                              */
/* Unit AI, Efficiency                                                                          */
/************************************************************************************************/
					// BBAI efficiency: check same area
					if( (pLoopCity->area() != pPlot->area()) )
					{
						continue;
					}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

					if (!(pPlot->isConnectedTo(pLoopCity)))
					{
						FAssertMsg(pPlot->getPlotCity() != pLoopCity, "pPlot->getPlotCity() is not expected to be equal with pLoopCity");

						if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
						{
							if (generatePath(pLoopCity->plot(), MOVE_SAFE_TERRITORY, true))
							{
								if (atPlot(pPlot)) // need to test before moving...
								{
									getGroup()->pushMission(MISSION_ROUTE_TO, pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), MOVE_SAFE_TERRITORY, false, false, MISSIONAI_BUILD, pPlot);
								}
								else
								{
									getGroup()->pushMission(MISSION_ROUTE_TO, pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), MOVE_SAFE_TERRITORY, false, false, MISSIONAI_BUILD, pPlot);
									//getGroup()->pushMission(MISSION_ROUTE_TO, pPlot->getX_INLINE(), pPlot->getY_INLINE(), MOVE_SAFE_TERRITORY, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BUILD, pPlot);
									getGroup()->pushMission(MISSION_ROUTE_TO, pPlot->getX_INLINE(), pPlot->getY_INLINE(), MOVE_SAFE_TERRITORY, true, false, MISSIONAI_BUILD, pPlot); // K-Mod
								}

								return true;
							}
						}
					}
				}

				// <advc.040> Small island with no cities -- just build a road on the target tile. isBonusNetwork requires a route; isTradeNetworkConnected (bBonusFromSmallIsland) handles the ocean plot-group connection.
				if (pPlot->area()->getNumTiles() < 4 &&
					pPlot->area()->getCitiesPerPlayer(getOwnerINLINE()) == 0)
				{
					BuildTypes eRoadBuild = NO_BUILD;
					if (getGroup()->getBestBuildRoute(pPlot, &eRoadBuild) != NO_ROUTE)
					{
						FAssert(eRoadBuild != NO_BUILD);
						if (atPlot(pPlot))
						{
							getGroup()->pushMission(MISSION_BUILD, eRoadBuild, -1, 0, false, false, MISSIONAI_BUILD, pPlot);
						}
						else
						{
							getGroup()->pushMission(MISSION_MOVE_TO, pPlot->getX_INLINE(), pPlot->getY_INLINE(), MOVE_SAFE_TERRITORY, false, false, MISSIONAI_BUILD, pPlot);
							getGroup()->pushMission(MISSION_BUILD, eRoadBuild, -1, 0, true, false, MISSIONAI_BUILD, pPlot);
						}
						return true;
					}
				}
				// </advc.040>
			}
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_improveCity(CvCity* pCity)
{
	PROFILE_FUNC();

	CvPlot* pBestPlot;
	BuildTypes eBestBuild;
	MissionTypes eMission;

	if (AI_bestCityBuild(pCity, &pBestPlot, &eBestBuild, NULL, this))
	{
		FAssertMsg(pBestPlot != NULL, "BestPlot is not assigned a valid value");
		FAssertMsg(eBestBuild != NO_BUILD, "BestBuild is not assigned a valid value");
		FAssertMsg(eBestBuild < GC.getNumBuildInfos(), "BestBuild is assigned a corrupt value");
		// MOD - START - RI - Worker Road Restraint
		// Only lay road on the way when the build is a route itself or the trip also connects an unconnected city
		/*if ((plot()->getWorkingCity() != pCity) || (GC.getBuildInfo(eBestBuild).getRoute() != NO_ROUTE))
		{
			eMission = MISSION_ROUTE_TO;
		}
		else
		{
			eMission = MISSION_MOVE_TO;
			if (pBestPlot && generatePath(pBestPlot) && getPathFinder().GetPathTurns() == 1 && getPathFinder().GetFinalMoves() == 0)
			{
				if (pBestPlot->getRouteType() != NO_ROUTE)
				{
					eMission = MISSION_ROUTE_TO;
				}
			}
			else if (plot()->getRouteType() == NO_ROUTE)
			{
				int iPlotMoveCost = 0;
				iPlotMoveCost = ((plot()->getFeatureType() == NO_FEATURE) ? GC.getTerrainInfo(plot()->getTerrainType()).getMovementCost() : GC.getFeatureInfo(plot()->getFeatureType()).getMovementCost());

				if (plot()->isHills())
				{
					iPlotMoveCost += GC.getHILLS_EXTRA_MOVEMENT();
				}
				if (iPlotMoveCost > 1)
				{
					eMission = MISSION_ROUTE_TO;
				}
			}
		}*/
		if ((GC.getBuildInfo(eBestBuild).getRoute() != NO_ROUTE) || ((plot()->getWorkingCity() != pCity) && !pCity->isConnectedToCapital()))
		{
			eMission = MISSION_ROUTE_TO;
		}
		else
		{
			eMission = MISSION_MOVE_TO;
		}
		// MOD - END - RI - Worker Road Restraint

		eBestBuild = AI_betterPlotBuild(pBestPlot, eBestBuild);

		getGroup()->pushMission(eMission, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_BUILD, pBestPlot);
		//getGroup()->pushMission(MISSION_BUILD, eBestBuild, -1, 0, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BUILD, pBestPlot);
		getGroup()->pushMission(MISSION_BUILD, eBestBuild, -1, 0, true, false, MISSIONAI_BUILD, pBestPlot); // K-Mod

		return true;
	}

	return false;
}

// MOD - START - RI - Improvement Adjacency Yields
// Last-resort job once pCity has nothing else to build: put an adjacency source on an owned plot outside every
// city radius, cardinally next to a receiver pCity works. Valued only by what it gives those neighbours (its own
// yield is unworkable). Unimproved, bonus-free plots only, and never a build that removes a feature, so it can't
// tear anything up, fight the bonus pass, or deforest for +1.
bool CvUnitAI::AI_improveCityFringe(CvCity* pCity)
{
	PROFILE_FUNC();

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	int iFoodMultiplier = 0, iProductionMultiplier = 0, iCommerceMultiplier = 0, iDesiredFoodChange = 0;
	bool bMultipliers = false;

	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;
	BuildTypes eBestBuild = NO_BUILD;

	for (int iI = 0; iI < NUM_CITY_PLOTS; iI++)
	{
		CvPlot* pReceiverPlot = plotCity(pCity->getX_INLINE(), pCity->getY_INLINE(), iI);
		if (pReceiverPlot == NULL || pReceiverPlot->getWorkingCity() != pCity)
			continue;
		ImprovementTypes eReceiver = pReceiverPlot->getImprovementType();
		if (eReceiver == NO_IMPROVEMENT || !GC.getImprovementInfo(eReceiver).isAdjacencyReceiver())
			continue;

		for (int iDir = 0; iDir < NUM_CARDINALDIRECTION_TYPES; iDir++)
		{
			CvPlot* pLoopPlot = plotCardinalDirection(pReceiverPlot->getX_INLINE(), pReceiverPlot->getY_INLINE(), (CardinalDirectionTypes)iDir);
			if (pLoopPlot == NULL || pLoopPlot->isCityRadius() || pLoopPlot->getOwnerINLINE() != getOwnerINLINE())
				continue;
			if (pLoopPlot->getImprovementType() != NO_IMPROVEMENT || pLoopPlot->getNonObsoleteBonusType(getTeam()) != NO_BONUS)
				continue;
			if (!AI_plotValid(pLoopPlot) || pLoopPlot->isVisibleEnemyUnit(this))
				continue;
			if (kOwner.AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_BUILD, getGroup()) > 0)
				continue;

			for (int iJ = 0; iJ < GC.getNumImprovementInfos(); iJ++)
			{
				ImprovementTypes eSource = (ImprovementTypes)iJ;
				const CvImprovementInfo& kSource = GC.getImprovementInfo(eSource);
				if (!kSource.isAdjacencySource())
					continue;

				if (!bMultipliers)
				{
					pCity->AI_getYieldMultipliers(iFoodMultiplier, iProductionMultiplier, iCommerceMultiplier, iDesiredFoodChange);
					bMultipliers = true;
				}
				// same weights as AI_getImprovementValue
				int iValue = pLoopPlot->calculateAdjacentImprovementYieldProvided(eSource, YIELD_FOOD, getOwnerINLINE()) * iFoodMultiplier
					+ pLoopPlot->calculateAdjacentImprovementYieldProvided(eSource, YIELD_PRODUCTION, getOwnerINLINE()) * 80 * iProductionMultiplier / 100
					+ pLoopPlot->calculateAdjacentImprovementYieldProvided(eSource, YIELD_COMMERCE, getOwnerINLINE()) * 40 * iCommerceMultiplier / 100;
				if (iValue <= iBestValue)
					continue;

				for (int iRel = 0; iRel < kSource.getNumBuilds(); iRel++)
				{
					BuildTypes eBuild = (BuildTypes)kSource.getBuilds(iRel);
					if (!canBuild(pLoopPlot, eBuild))
						continue;
					if (pLoopPlot->getFeatureType() != NO_FEATURE && GC.getBuildInfo(eBuild).isFeatureRemove(pLoopPlot->getFeatureType()))
						continue;
					iBestValue = iValue;
					pBestPlot = pLoopPlot;
					eBestBuild = eBuild;
					break;
				}
			}
		}
	}

	if (pBestPlot == NULL || !generatePath(pBestPlot, 0, true))
	{
		return false;
	}

	getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_BUILD, pBestPlot);
	getGroup()->pushMission(MISSION_BUILD, eBestBuild, -1, 0, true, false, MISSIONAI_BUILD, pBestPlot);
	return true;
}
// MOD - END - RI - Improvement Adjacency Yields

bool CvUnitAI::AI_improveLocalPlot(int iRange, CvCity* pIgnoreCity)
{
	
	int iX, iY;
	
	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;
	BuildTypes eBestBuild = NO_BUILD;
	bool bLeaveFortsAlone = false;	
	
	if (isAutomated())
	{
		bLeaveFortsAlone = true;
	}
	
	for (iX = -iRange; iX <= iRange; iX++)
	{
		for (iY = -iRange; iY <= iRange; iY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iX, iY);
			// K-Mod note: I've turn the all-encompassing if blocks into !if continues.
			if (pLoopPlot == NULL || !pLoopPlot->isCityRadius())
				continue;

			if (pLoopPlot != NULL && bLeaveFortsAlone)
			{
				if (pLoopPlot->getImprovementType() != NO_IMPROVEMENT)
				{
					if (GC.getImprovementInfo(pLoopPlot->getImprovementType()).isOutsideBorders())
					{
						continue;
					}
				}
			}

			CvCity* pCity = pLoopPlot->getWorkingCity();
			if (pCity == NULL || pCity->getOwnerINLINE() != getOwnerINLINE())
				continue;

  			if (pLoopPlot->getFeatureType() != NO_FEATURE && pLoopPlot->isWater())
				{
					if (GC.getFeatureInfo(pLoopPlot->getFeatureType()).getGrowthProbability() > 0)
					{
						FAssertMsg(pLoopPlot->isWater(), "Water tile evaluated");
						if (canBuild(pLoopPlot, (BuildTypes)GC.getInfoTypeForString("BUILD_BREAK_ICE")))
							{
							FAssertMsg(canBuild(pLoopPlot, (BuildTypes)GC.getInfoTypeForString("BUILD_BREAK_ICE")), "Water tile evaluated, can build!");	
							eBestBuild = (BuildTypes)GC.getInfoTypeForString("BUILD_BREAK_ICE");
							getGroup()->pushMission(MISSION_MOVE_TO, pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), 0, false, false, MISSIONAI_BUILD, pLoopPlot);
							getGroup()->pushMission(MISSION_BUILD, eBestBuild, -1, 0, true, false, MISSIONAI_BUILD, pLoopPlot); 
							continue;
							}
					}
				}				
			// Means you're an icebreaker and you just found your life's purpose  

			if (pIgnoreCity != NULL && pCity == pIgnoreCity)
				continue;

			if (!AI_plotValid(pLoopPlot))
				continue;			

			int iIndex = pCity->getCityPlotIndex(pLoopPlot);
			if (iIndex == CITY_HOME_PLOT || pCity->AI_getBestBuild(iIndex) == NO_BUILD)
				continue;

			if (pIgnoreCity != NULL && pCity->AI_getWorkersHave()-(plot()->getWorkingCity() == pCity ? 1 : 0) >= (1 + pCity->AI_getWorkersNeeded() * 2) / 3)
				continue;
			// K-Mod note. This was the original condition for the rest of the block:
			//if (((NULL == pIgnoreCity) || ((pCity->AI_getWorkersNeeded() > 0) && (pCity->AI_getWorkersHave() < (1 + pCity->AI_getWorkersNeeded() * 2 / 3)))) && (pCity->AI_getBestBuild(iIndex) != NO_BUILD))

			if (!canBuild(pLoopPlot, pCity->AI_getBestBuild(iIndex)))
				continue;

			if (GET_PLAYER(getOwnerINLINE()).isHumanOption(PLAYEROPTION_SAFE_AUTOMATION)) // MOD - RI - Autoplay Ignores Player Options
			{
				if (pLoopPlot->getImprovementType() != NO_IMPROVEMENT && pLoopPlot->getImprovementType() != GC.getCachedINT(GD_RUINS_IMPROVEMENT))
					continue;
			}

			/* original bts code
			if (bAllowed)
			{
				if (pLoopPlot->getImprovementType() != NO_IMPROVEMENT && GC.getBuildInfo(pCity->AI_getBestBuild(iIndex)).getImprovement() != NO_IMPROVEMENT)
				{
					bAllowed = false;
				}
			} */ // K-Mod. I don't think it's a good idea to disallow improvement changes here. So I'm changing it to have a cutoff value instead.
			if (pCity->AI_getBestBuildValue(iIndex) <= 1)
				continue;
			//

			int iValue = pCity->AI_getBestBuildValue(iIndex);
			int iPathTurns;
			if (generatePath(pLoopPlot, 0, true, &iPathTurns))
			{
				int iMaxWorkers = 1;
				if (plot() == pLoopPlot)
				{
					iValue *= 3;
					iValue /= 2;
				}
				else if (getPathFinder().GetFinalMoves() == 0)
				{
					iPathTurns++;
				}
				else if (iPathTurns <= 1)
				{
					iMaxWorkers = AI_calculatePlotWorkersNeeded(pLoopPlot, pCity->AI_getBestBuild(iIndex));
				}

				if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_BUILD, getGroup()) < iMaxWorkers)
				{
					iValue *= 1000;
					iValue /= 1 + iPathTurns;

					if (iValue > iBestValue)
					{
						iBestValue = iValue;
						pBestPlot = pLoopPlot;
						eBestBuild = pCity->AI_getBestBuild(iIndex);
					}
				}
			}
		}
	}
	
	if (pBestPlot != NULL)
	{
	    FAssertMsg(eBestBuild != NO_BUILD, "BestBuild is not assigned a valid value");
	    FAssertMsg(eBestBuild < GC.getNumBuildInfos(), "BestBuild is assigned a corrupt value");

		FAssert(pBestPlot->getWorkingCity() != NULL);
		if (NULL != pBestPlot->getWorkingCity())
		{
			// MOD - START - Sea Improvements
			if (getDomainType() == DOMAIN_SEA)
			{
				pBestPlot->getWorkingCity()->AI_changeSeaWorkersHave(+1);

				if (plot()->getWorkingCity() != NULL)
				{
					plot()->getWorkingCity()->AI_changeSeaWorkersHave(-1);
				}
			}
			else
			{
				pBestPlot->getWorkingCity()->AI_changeWorkersHave(+1);

				if (plot()->getWorkingCity() != NULL)
				{
					plot()->getWorkingCity()->AI_changeWorkersHave(-1);
				}
			}
			// MOD - END - Sea Improvements
		}
		MissionTypes eMission = MISSION_MOVE_TO;

		int iPathTurns;
		if (generatePath(pBestPlot, 0, true, &iPathTurns) && getPathFinder().GetPathTurns() == 1 && getPathFinder().GetFinalMoves() == 0)
		{
			if (pBestPlot->getRouteType() != NO_ROUTE)
			{
				eMission = MISSION_ROUTE_TO;
			}				
		}
		else if (plot()->getRouteType() == NO_ROUTE)
		{
			int iPlotMoveCost = 0;
			iPlotMoveCost = ((plot()->getFeatureType() == NO_FEATURE) ? GC.getTerrainInfo(plot()->getTerrainType()).getMovementCost() : GC.getFeatureInfo(plot()->getFeatureType()).getMovementCost());

			if (plot()->isHills())
			{
				iPlotMoveCost += GC.getHILLS_EXTRA_MOVEMENT();
			}
			if (iPlotMoveCost > 1)
			{
				eMission = MISSION_ROUTE_TO;
			}
		}
		
		eBestBuild = AI_betterPlotBuild(pBestPlot, eBestBuild);

		getGroup()->pushMission(eMission, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_BUILD, pBestPlot);
		//getGroup()->pushMission(MISSION_BUILD, eBestBuild, -1, 0, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BUILD, pBestPlot);
		getGroup()->pushMission(MISSION_BUILD, eBestBuild, -1, 0, true, false, MISSIONAI_BUILD, pBestPlot); // K-Mod
		return true;
	}
	
	return false;
}

// Returns true if a mission was pushed...
bool CvUnitAI::AI_nextCityToImprove(CvCity* pCity)
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	CvPlot* pPlot;
	CvPlot* pBestPlot;
	BuildTypes eBuild;
	BuildTypes eBestBuild;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iLoop;

	iBestValue = 0;
	eBestBuild = NO_BUILD;
	pBestPlot = NULL;

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (pLoopCity != pCity)
		{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      02/22/10                                jdog5000      */
/*                                                                                              */
/* Worker AI, Efficiency                                                                        */
/************************************************************************************************/
			// BBAI efficiency: check area for land units before path generation
			if( (getDomainType() == DOMAIN_LAND) && (pLoopCity->area() != area()) && !(getGroup()->canMoveAllTerrain()) )
			{
				continue;
			}

			//iValue = pLoopCity->AI_totalBestBuildValue(area());
			// MOD - START - Sea Improvements
			int iWorkersNeeded;
			int iWorkersHave;
			if (getDomainType() == DOMAIN_SEA)
			{
				iWorkersNeeded = pLoopCity->AI_getSeaWorkersNeeded();
				iWorkersHave = pLoopCity->AI_getSeaWorkersHave();
			}
			else
			{
				iWorkersNeeded = pLoopCity->AI_getWorkersNeeded();
				iWorkersHave = pLoopCity->AI_getWorkersHave();
			}
			// MOD - END - Sea Improvements
			
			iValue = std::max(0, iWorkersNeeded - iWorkersHave) * 100;
			iValue += iWorkersNeeded * 10;
			iValue *= (iWorkersNeeded + 1);
			iValue /= (iWorkersHave + 1);

			if (iValue > 0)
			{
				if (AI_bestCityBuild(pLoopCity, &pPlot, &eBuild, NULL, this))
				{
					FAssert(pPlot != NULL);
					FAssert(eBuild != NO_BUILD);

					if( AI_plotValid(pPlot) )
					{
						iValue *= 1000;

						if (pLoopCity->isCapital())
						{
							iValue *= 2;
						}

						if( iValue > iBestValue )
						{
							if( generatePath(pPlot, 0, true, &iPathTurns) )
							{
								iValue /= (iPathTurns + 1);

								if (iValue > iBestValue)
								{
									iBestValue = iValue;
									eBestBuild = eBuild;
									pBestPlot = pPlot;
									//FAssert(!atPlot(pBestPlot) || NULL == pCity || pCity->AI_getWorkersNeeded() == 0 || pCity->AI_getWorkersHave() > pCity->AI_getWorkersNeeded() + 1);
								}
							}
						}
					}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
	    FAssertMsg(eBestBuild != NO_BUILD, "BestBuild is not assigned a valid value");
	    FAssertMsg(eBestBuild < GC.getNumBuildInfos(), "BestBuild is assigned a corrupt value");
	    if (plot()->getWorkingCity() != NULL)
	    {
			// MOD - START - Sea Improvements
			if (getDomainType() == DOMAIN_SEA)
			{
				plot()->getWorkingCity()->AI_changeSeaWorkersHave(-1);
			}
			else
			{
				plot()->getWorkingCity()->AI_changeWorkersHave(-1);
			}
			// MOD - END - Sea Improvements
	    }

		FAssert(pBestPlot->getWorkingCity() != NULL || GC.getBuildInfo(eBestBuild).getImprovement() == NO_IMPROVEMENT);
		if (NULL != pBestPlot->getWorkingCity())
		{
			// MOD - START - Sea Improvements
			if (getDomainType() == DOMAIN_SEA)
			{
				pBestPlot->getWorkingCity()->AI_changeWorkersHave(+1);
			}
			else
			{
				pBestPlot->getWorkingCity()->AI_changeSeaWorkersHave(+1);
			}
			// MOD - END - Sea Improvements
		}
		
		eBestBuild = AI_betterPlotBuild(pBestPlot, eBestBuild);

		// MOD - START - RI - Worker Road Restraint
		// Only lay road on the way when the target's city still needs connecting
		//getGroup()->pushMission(MISSION_ROUTE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_BUILD, pBestPlot);
		MissionTypes eMission = MISSION_MOVE_TO;
		if (pBestPlot->getWorkingCity() != NULL && !pBestPlot->getWorkingCity()->isConnectedToCapital())
		{
			eMission = MISSION_ROUTE_TO;
		}
		getGroup()->pushMission(eMission, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_BUILD, pBestPlot);
		// MOD - END - RI - Worker Road Restraint
		//getGroup()->pushMission(MISSION_BUILD, eBestBuild, -1, 0, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BUILD, pBestPlot);
		getGroup()->pushMission(MISSION_BUILD, eBestBuild, -1, 0, true, false, MISSIONAI_BUILD, pBestPlot); // K-Mod
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_nextCityToImproveAirlift()
{
	PROFILE_FUNC();

	CvCity* pCity;
	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	int iValue;
	int iBestValue;
	int iLoop;

	if (getGroup()->getNumUnits() > 1)
	{
		return false;
	}

	pCity = plot()->getPlotCity();

	if (pCity == NULL)
	{
		return false;
	}

	if (pCity->getMaxAirlift() == 0)
	{
		return false;
	}

	iBestValue = 0;
	pBestPlot = NULL;

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (pLoopCity != pCity)
		{
			if (canAirliftAt(pCity->plot(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()))
			{
				iValue = pLoopCity->AI_totalBestBuildValue(pLoopCity->area());

				if (iValue > iBestValue)
				{
					iBestValue = iValue;
					pBestPlot = pLoopCity->plot();
					FAssert(pLoopCity != pCity);
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_AIRLIFT, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_irrigateTerritory()
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	ImprovementTypes eImprovement;
	BuildTypes eBuild;
	BuildTypes eBestBuild;
	BuildTypes eBestTempBuild;
	BonusTypes eNonObsoleteBonus;
	bool bValid;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iBestTempBuildValue;
	int iI, iJ;

	iBestValue = 0;
	eBestBuild = NO_BUILD;
	pBestPlot = NULL;

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot))
		{
			if (pLoopPlot->getOwnerINLINE() == getOwnerINLINE()) // XXX team???
			{
				if (pLoopPlot->getWorkingCity() == NULL)
				{
					eImprovement = pLoopPlot->getImprovementType();

					if ((eImprovement == NO_IMPROVEMENT) || !(GET_PLAYER(getOwnerINLINE()).isHumanOption(PLAYEROPTION_SAFE_AUTOMATION) && !(eImprovement == (GC.getCachedINT(GD_RUINS_IMPROVEMENT))))) // MOD - RI - Autoplay Ignores Player Options
					{
						if ((eImprovement == NO_IMPROVEMENT) || !(GC.getImprovementInfo(eImprovement).isCarriesIrrigation()))
						{
							eNonObsoleteBonus = pLoopPlot->getNonObsoleteBonusType(getTeam());

							//if ((eImprovement == NO_IMPROVEMENT) || (eNonObsoleteBonus == NO_BONUS) || !(GC.getImprovementInfo(eImprovement).isImprovementBonusTrade(eNonObsoleteBonus)))
							if (eImprovement == NO_IMPROVEMENT || eNonObsoleteBonus == NO_BONUS || !GET_PLAYER(getOwnerINLINE()).doesImprovementConnectBonus(eImprovement, eNonObsoleteBonus))
							{
								// MOD - START - RI - Local Fresh Water
								if (pLoopPlot->isIrrigationAvailableEx(true, true))
								// MOD - END - RI - Local Fresh Water
								{
									iBestTempBuildValue = MAX_INT;
									eBestTempBuild = NO_BUILD;

									for (iJ = 0; iJ < GC.getNumBuildInfos(); iJ++)
									{
										eBuild = ((BuildTypes)iJ);
										FAssertMsg(eBuild < GC.getNumBuildInfos(), "Invalid Build");

										if (GC.getBuildInfo(eBuild).getImprovement() != NO_IMPROVEMENT)
										{
											if (GC.getImprovementInfo((ImprovementTypes)(GC.getBuildInfo(eBuild).getImprovement())).isCarriesIrrigation())
											{
												if (canBuild(pLoopPlot, eBuild))
												{
													iValue = 10000;

													iValue /= (GC.getBuildInfo(eBuild).getTime() + 1);

													// XXX feature production???

													if (iValue < iBestTempBuildValue)
													{
														iBestTempBuildValue = iValue;
														eBestTempBuild = eBuild;
													}
												}
											}
										}
									}

									if (eBestTempBuild != NO_BUILD)
									{
										bValid = true;

										// K-Mod. (I didn't want it to be this way...)
										/* original bts code
										if (GET_PLAYER(getOwnerINLINE()).isHumanOption(PLAYEROPTION_LEAVE_FORESTS)) // MOD - RI - Autoplay Ignores Player Options
										{
											if (pLoopPlot->getFeatureType() != NO_FEATURE)
											{
												if (GC.getBuildInfo(eBestTempBuild).isFeatureRemove(pLoopPlot->getFeatureType()))
												{
													if (GC.getFeatureInfo(pLoopPlot->getFeatureType()).getYieldChange(YIELD_PRODUCTION) > 0)
													{
														bValid = false;
													}
												}
											}
										} */
										if (pLoopPlot->getFeatureType() != NO_FEATURE)
										{
											if (GC.getBuildInfo(eBestTempBuild).isFeatureRemove(pLoopPlot->getFeatureType()))
											{
												const CvFeatureInfo& kFeatureInfo = GC.getFeatureInfo(pLoopPlot->getFeatureType());
												if ((GC.getGame().getGwEventTally() >= 0 && kFeatureInfo.getWarmingDefense() > 0) ||
													(GET_PLAYER(getOwnerINLINE()).isHumanOption(PLAYEROPTION_LEAVE_FORESTS) && kFeatureInfo.getYieldChange(YIELD_PRODUCTION) > 0)) // MOD - RI - Autoplay Ignores Player Options
												{
													bValid = false;
												}
											}
										}
										// K-Mod end

										if (bValid)
										{
											if (!(pLoopPlot->isVisibleEnemyUnit(this)))
											{
												if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_BUILD, getGroup(), 1) == 0)
												{
													if (generatePath(pLoopPlot, 0, true, &iPathTurns)) // XXX should this actually be at the top of the loop? (with saved paths and all...)
													{
														iValue = 10000;

														iValue /= (iPathTurns + 1);

														if (iValue > iBestValue)
														{
															iBestValue = iValue;
															eBestBuild = eBestTempBuild;
															pBestPlot = pLoopPlot;
														}
													}
												}
											}
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssertMsg(eBestBuild != NO_BUILD, "BestBuild is not assigned a valid value");
		FAssertMsg(eBestBuild < GC.getNumBuildInfos(), "BestBuild is assigned a corrupt value");

		// MOD - START - RI - Worker Road Restraint
		//getGroup()->pushMission(MISSION_ROUTE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_BUILD, pBestPlot);
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_BUILD, pBestPlot);
		// MOD - END - RI - Worker Road Restraint
		//getGroup()->pushMission(MISSION_BUILD, eBestBuild, -1, 0, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BUILD, pBestPlot);
		getGroup()->pushMission(MISSION_BUILD, eBestBuild, -1, 0, true, false, MISSIONAI_BUILD, pBestPlot); // K-Mod

		return true;
	}

	return false;
}

void CvUnitAI::AI_automateUpgradeFarms()
{
	if (!(getGroup()->canDefend()))
	{
		if (GET_PLAYER(getOwnerINLINE()).AI_getAnyPlotDanger(plot()))
		{
			if (AI_retreatToCity()) // XXX maybe not do this??? could be working productively somewhere else...
			{
				return;
			}
		}
	}

	if (AI_upgradeFarmsAutomated())
	{
		return;
	}		

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}

bool CvUnitAI::AI_upgradeFarmsAutomated()
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	ImprovementTypes ePlotImprovement;
	BuildTypes eBestBuild;
	BuildTypes eProperBuild;
	bool bValid;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iI, iJ;

	iBestValue = 0;
	eBestBuild = NO_BUILD;
	eProperBuild = NO_BUILD;
	pBestPlot = NULL;
	
	CvPlayer& kOwner = GET_PLAYER(getOwnerINLINE());
	
	ImprovementClassTypes eFarmClass = (ImprovementClassTypes)GC.getInfoTypeForString("IMPROVEMENTCLASS_FARM");

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot))
		{
			if (pLoopPlot->getOwnerINLINE() == getOwnerINLINE()) 
			{
				if (pLoopPlot->getWorkingCity() != NULL)
				{
					ePlotImprovement = pLoopPlot->getImprovementType();

					if (ePlotImprovement != NO_IMPROVEMENT)
					{
						const CvImprovementInfo& kPlotImprovement = GC.getImprovementInfo(pLoopPlot->getImprovementType());	
						if ((ImprovementClassTypes)kPlotImprovement.getImprovementClassType() == eFarmClass)
						{
							if (eBestBuild == NO_BUILD)
							// The first time we find a farm, we assess what the best farm at that plot is; the general assumption is that what is best in one place, is best everywhere, in terms of IMPROVEMENTCLASS_FARM. If you make modifications to RI that change that (for instance introducing farms heavily dependent on specific terrain type), the logic will break down.
							{
								for (int iI = 0; iI < GC.getNumImprovementInfos(); iI++)
								{	
									ImprovementTypes eImprovement = ((ImprovementTypes)iI);
									const CvImprovementInfo& kImprovement = GC.getImprovementInfo(eImprovement);			
									ImprovementClassTypes eImprovementClass = (ImprovementClassTypes)kImprovement.getImprovementClassType();
									int iYieldDiffOld = 0;		
									
									for (iJ = 0; iJ < NUM_YIELD_TYPES; iJ++)
									{		
										iYieldDiffOld += pLoopPlot->calculateImprovementYieldChange(pLoopPlot->getImprovementType(), (YieldTypes)iJ, getOwnerINLINE(), false, false, pLoopPlot->getWorkingCity());
									}	
									
									if (eImprovementClass == eFarmClass)
									{
										int iYieldDiff = 0;
										for (iJ = 0; iJ < NUM_YIELD_TYPES; iJ++)
										{		
											iYieldDiff += pLoopPlot->calculateImprovementYieldChange(eImprovement, (YieldTypes)iJ, getOwnerINLINE(), false, false, pLoopPlot->getWorkingCity());
										}	
										if (iYieldDiffOld < iYieldDiff)
										{
											for (int iRel = 0; iRel < kImprovement.getNumBuilds(); iRel++)
											{
												BuildTypes eBuild = (BuildTypes)kImprovement.getBuilds(iRel);
												if (canBuild(pLoopPlot, eBuild)) 
												{
													eBestBuild = eBuild; 
												}
											}
										}
										else
										{
											if (iYieldDiffOld == iYieldDiff)
											{
												if (kImprovement.getNumRelatedCivics() < 1)
												// if we get the same yields without any associated civics, this is a mechanized farm, which is better in the long run	
												{
													for (int iRel = 0; iRel < kPlotImprovement.getNumBuilds(); iRel++)
													{
														BuildTypes eBuild = (BuildTypes)kImprovement.getBuilds(iRel);
														if (canBuild(pLoopPlot, eBuild)) 
														{
															eBestBuild = eBuild; 
														}	
													}
												}
												if ((kPlotImprovement.getNumRelatedCivics() > 0) && (kImprovement.getNumRelatedCivics() > 0))
												{
													int iCivicDiff = 0;
													for (int iRel = 0; iRel < kPlotImprovement.getNumRelatedCivics(); iRel++)
													{
														CivicTypes eLoopCivic = (CivicTypes)kPlotImprovement.getRelatedCivics(iRel);
														if (kOwner.isCivic(eLoopCivic))
														{
															const CvCivicInfo& kLoopCivic = GC.getCivicInfo(eLoopCivic);
															for (iJ = 0; iJ < NUM_YIELD_TYPES; iJ++)
															{
																if (GC.getCivicInfo(eLoopCivic).getImprovementYieldChanges(ePlotImprovement, iJ) != GC.getCivicInfo(eLoopCivic).getImprovementYieldChanges(eImprovement, iJ))
																{
																	iCivicDiff += (GC.getCivicInfo(eLoopCivic).getImprovementYieldChanges(ePlotImprovement, iJ) - GC.getCivicInfo(eLoopCivic).getImprovementYieldChanges(eImprovement, iJ));
																}
															}
														}
													}
													
													if (iCivicDiff > 0)
													// if current farm is only as good as new one due to bonuses from current civics, it can safely be replaced	
													{
														for (int iRel = 0; iRel < kPlotImprovement.getNumBuilds(); iRel++)
														{
															BuildTypes eBuild = (BuildTypes)kImprovement.getBuilds(iRel);
															if (canBuild(pLoopPlot, eBuild)) 
															{
																eBestBuild = eBuild; 
															}	
														}
													}
												}												
												
											}
										}
									}
								}
								if (eBestBuild == NO_BUILD)
								{
									// We checked them all and found nothing better - means this is already the best farm
									for (int iRel = 0; iRel < kPlotImprovement.getNumBuilds(); iRel++)
									{
										BuildTypes eBuild = (BuildTypes)kPlotImprovement.getBuilds(iRel);
										if (kOwner.canBuild(eBuild)) 
										{
											eBestBuild = eBuild; 
										}
									}
								}
								if (eBestBuild == NO_BUILD)
								{
									FAssertMsg(eBestBuild != NO_BUILD, "This farm is the best we can have and apparently we can't build more of them somehow!");
									continue;
								}
							}
														
							bool bSubOptimal = (GC.getBuildInfo(eBestBuild).getImprovement() != pLoopPlot->getImprovementType());
							
							if (bSubOptimal)
							{
								if (canBuild(pLoopPlot, eBestBuild)) 
								{
										eProperBuild = eBestBuild;				
								}
								
								if (eProperBuild != NO_BUILD)
								{
									bValid = true;

									if (bValid)
									{
										if (!(pLoopPlot->isVisibleEnemyUnit(this)))
										{
											if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_BUILD, getGroup(), 1) == 0)
											{
												if (generatePath(pLoopPlot, 0, true, &iPathTurns)) // XXX should this actually be at the top of the loop? (with saved paths and all...)
												{
													iValue = 10000;

													iValue /= (iPathTurns + 1);

													if (iValue > iBestValue)
													{
														iBestValue = iValue;
														pBestPlot = pLoopPlot;
													}
												}
											}
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if (eProperBuild != NO_BUILD && pBestPlot != NULL)
	{
		FAssertMsg(eProperBuild != NO_BUILD, "BestBuild is not assigned a valid value");
		FAssertMsg(eProperBuild < GC.getNumBuildInfos(), "BestBuild is assigned a corrupt value");

		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_BUILD, pBestPlot);
		getGroup()->pushMission(MISSION_BUILD, eProperBuild, -1, 0, true, false, MISSIONAI_BUILD, pBestPlot); // K-Mod

		return true;
	}

	return false;
}

// MOD - START - RI - Mechanise Farms Automation
// A deliberately "dumb" companion to AI_automateUpgradeFarms: it evaluates nothing,
// it just replaces every farm-class improvement with the mechanised farm.
void CvUnitAI::AI_automateMechaniseFarms()
{
	if (!(getGroup()->canDefend()))
	{
		if (GET_PLAYER(getOwnerINLINE()).AI_getAnyPlotDanger(plot()))
		{
			if (AI_retreatToCity()) // XXX maybe not do this??? could be working productively somewhere else...
			{
				return;
			}
		}
	}

	if (AI_mechaniseFarmsAutomated())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}

bool CvUnitAI::AI_mechaniseFarmsAutomated()
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot = NULL;
	ImprovementTypes ePlotImprovement;
	BuildTypes eBestBuild = NO_BUILD;
	int iPathTurns;
	int iValue;
	int iBestValue = 0;
	int iI;

	ImprovementClassTypes eFarmClass = (ImprovementClassTypes)GC.getInfoTypeForString("IMPROVEMENTCLASS_FARM");
	ImprovementTypes eMechFarm = (ImprovementTypes)GC.getInfoTypeForString("IMPROVEMENT_FARM_MECHANIZED");

	if (eMechFarm == NO_IMPROVEMENT)
	{
		return false;
	}

	const CvImprovementInfo& kMechFarm = GC.getImprovementInfo(eMechFarm);

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot))
		{
			if (pLoopPlot->getOwnerINLINE() == getOwnerINLINE())
			{
				if (pLoopPlot->getWorkingCity() != NULL)
				{
					ePlotImprovement = pLoopPlot->getImprovementType();

					// A farm that isn't already mechanised is our only target - no yield or civic assessment.
					if (ePlotImprovement != NO_IMPROVEMENT && ePlotImprovement != eMechFarm)
					{
						const CvImprovementInfo& kPlotImprovement = GC.getImprovementInfo(ePlotImprovement);
						if ((ImprovementClassTypes)kPlotImprovement.getImprovementClassType() == eFarmClass)
						{
							BuildTypes eProperBuild = NO_BUILD;
							for (int iRel = 0; iRel < kMechFarm.getNumBuilds(); iRel++)
							{
								BuildTypes eBuild = (BuildTypes)kMechFarm.getBuilds(iRel);
								if (canBuild(pLoopPlot, eBuild))
								{
									eProperBuild = eBuild;
								}
							}

							if (eProperBuild != NO_BUILD)
							{
								if (!(pLoopPlot->isVisibleEnemyUnit(this)))
								{
									if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_BUILD, getGroup(), 1) == 0)
									{
										if (generatePath(pLoopPlot, 0, true, &iPathTurns))
										{
											iValue = 10000;

											iValue /= (iPathTurns + 1);

											if (iValue > iBestValue)
											{
												iBestValue = iValue;
												pBestPlot = pLoopPlot;
												eBestBuild = eProperBuild;
											}
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if (eBestBuild != NO_BUILD && pBestPlot != NULL)
	{
		FAssertMsg(eBestBuild < GC.getNumBuildInfos(), "BestBuild is assigned a corrupt value");

		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_BUILD, pBestPlot);
		getGroup()->pushMission(MISSION_BUILD, eBestBuild, -1, 0, true, false, MISSIONAI_BUILD, pBestPlot); // K-Mod

		return true;
	}

	return false;
}
// MOD - END - RI - Mechanise Farms Automation

bool CvUnitAI::AI_fortTerritory(bool bCanal, bool bAirbase)
{
	PROFILE_FUNC();

	// K-Mod. This function currently only handles canals and airbases. So if we want neither, just abort.
	if (!bCanal && !bAirbase)
		return false;
	// K-Mod end

	int iBestValue = 0;
	BuildTypes eBestBuild = NO_BUILD;
	CvPlot* pBestPlot = NULL;

	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	for (int iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot))
		{
			if (pLoopPlot->getOwnerINLINE() == getOwnerINLINE()) // XXX team???
			{
				// MOD - START - RI - Fort Aid AI
				// team-agnostic fort aid makes a fort next to one of our cities a ready-made
				// staging tile for an assault on that city - never build one there
				if (pLoopPlot->getImprovementType() == NO_IMPROVEMENT && !pLoopPlot->isAdjacentTeamCity(getTeam()))
				// MOD - END - RI - Fort Aid AI
				{
					int iValue = 0;
					iValue += bCanal ? kOwner.AI_getPlotCanalValue(pLoopPlot) : 0;
					iValue += bAirbase ? kOwner.AI_getPlotAirbaseValue(pLoopPlot) : 0;

					if (iValue > 0)
					{
						int iBestTempBuildValue = MAX_INT;
						BuildTypes eBestTempBuild = NO_BUILD;

						// K-Mod note: the following code may choose the improvement poorly if there are multiple fort options to choose from.
						// I don't want to spend time fixing it now, because K-Mod only has one type of fort anyway.
						for (int iJ = 0; iJ < GC.getNumBuildInfos(); iJ++)
						{
							BuildTypes eBuild = ((BuildTypes)iJ);
							FAssertMsg(eBuild < GC.getNumBuildInfos(), "Invalid Build");

							if (GC.getBuildInfo(eBuild).getImprovement() != NO_IMPROVEMENT)
							{
								if (GC.getImprovementInfo((ImprovementTypes)(GC.getBuildInfo(eBuild).getImprovement())).isActsAsCity())
								{
								    if (GC.getImprovementInfo((ImprovementTypes)(GC.getBuildInfo(eBuild).getImprovement())).getDefenseModifier() > 0)
								    {
										// MOD - START - RI - Fort Spacing
                                        //if (canBuild(pLoopPlot, eBuild))
                                        if (canBuild(pLoopPlot, eBuild) && !kOwner.AI_isFortSpacingBlocked(pLoopPlot, (ImprovementTypes)GC.getBuildInfo(eBuild).getImprovement()))
										// MOD - END - RI - Fort Spacing
                                        {
                                            iValue = 10000;

                                            iValue /= (GC.getBuildInfo(eBuild).getTime() + 1);

                                            if (iValue < iBestTempBuildValue)
                                            {
                                                iBestTempBuildValue = iValue;
                                                eBestTempBuild = eBuild;
                                            }
                                        }
                                    }
								}
							}
						}

						if (eBestTempBuild != NO_BUILD)
						{
							if (!(pLoopPlot->isVisibleEnemyUnit(this)))
							{
								bool bValid = true;

								if (GET_PLAYER(getOwnerINLINE()).isHumanOption(PLAYEROPTION_LEAVE_FORESTS)) // MOD - RI - Autoplay Ignores Player Options
								{
									if (pLoopPlot->getFeatureType() != NO_FEATURE)
									{
										if (GC.getBuildInfo(eBestTempBuild).isFeatureRemove(pLoopPlot->getFeatureType()))
										{
											if (GC.getFeatureInfo(pLoopPlot->getFeatureType()).getYieldChange(YIELD_PRODUCTION) > 0)
											{
												bValid = false;
											}
										}
									}
								}

								if (bValid)
								{
									if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_BUILD, getGroup(), 3) == 0)
									{
										int iPathTurns;
										if (generatePath(pLoopPlot, 0, true, &iPathTurns))
										{
											iValue *= 1000;
											iValue /= (iPathTurns + 1);

											if (iValue > iBestValue)
											{
												iBestValue = iValue;
												eBestBuild = eBestTempBuild;
												pBestPlot = pLoopPlot;
											}
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssertMsg(eBestBuild != NO_BUILD, "BestBuild is not assigned a valid value");
		FAssertMsg(eBestBuild < GC.getNumBuildInfos(), "BestBuild is assigned a corrupt value");

		// MOD - START - RI - Worker Road Restraint
		//getGroup()->pushMission(MISSION_ROUTE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_BUILD, pBestPlot);
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_BUILD, pBestPlot);
		// MOD - END - RI - Worker Road Restraint
		//getGroup()->pushMission(MISSION_BUILD, eBestBuild, -1, 0, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BUILD, pBestPlot);
		getGroup()->pushMission(MISSION_BUILD, eBestBuild, -1, 0, true, false, MISSIONAI_BUILD, pBestPlot); // K-Mod

		return true;
	}
	return false;
}

// Returns true if a mission was pushed...
//bool CvUnitAI::AI_improveBonus(int iMinValue, CvPlot** ppBestPlot, BuildTypes* peBestBuild, int* piBestValue)
bool CvUnitAI::AI_improveBonus() // K-Mod. (all that junk wasn't being used anyway.)
{
	PROFILE_FUNC();

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());

	bool bBestBuildIsRoute = false;

	int iBestValue = 0;
	int iBestResourceValue = 0;
	BuildTypes eBestBuild = NO_BUILD;
	CvPlot* pBestPlot = NULL;

	bool bCanRoute = canBuildRoute();

	for (int iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (pLoopPlot->getOwnerINLINE() == getOwnerINLINE() && AI_plotValid(pLoopPlot))
		{
			bool bCanImprove = (pLoopPlot->area() == area());
			if (!bCanImprove)
			{
				if (DOMAIN_SEA == getDomainType() && pLoopPlot->isWater() && plot()->isAdjacentToArea(pLoopPlot->area()))
				{
					bCanImprove = true;
				}
			}

			if (bCanImprove)
			{
				BonusTypes eNonObsoleteBonus = pLoopPlot->getNonObsoleteBonusType(getTeam());

				if (eNonObsoleteBonus != NO_BONUS)
				{
					bool bIsConnected = pLoopPlot->isConnectedToCapital(getOwnerINLINE());
					if ((pLoopPlot->getWorkingCity() != NULL) || (bIsConnected || bCanRoute))
					{
						/* original bts code
						ImprovementTypes eImprovement = pLoopPlot->getImprovementType();
						bool bDoImprove = false;

						if (eImprovement == NO_IMPROVEMENT)
						{
							bDoImprove = true;
						}
						else if (GC.getImprovementInfo(eImprovement).isActsAsCity() || GC.getImprovementInfo(eImprovement).isImprovementBonusTrade(eNonObsoleteBonus))
						{
							bDoImprove = false;
						}
						else if (eImprovement == (ImprovementTypes)(GC.getCachedINT(GD_RUINS_IMPROVEMENT)))
						{
							bDoImprove = true;
						}
						else if (!GET_PLAYER(getOwnerINLINE()).isHumanOption(PLAYEROPTION_SAFE_AUTOMATION)) // MOD - RI - Autoplay Ignores Player Options
                        {
                        	bDoImprove = true;
                        }

						int iBestTempBuildValue = MAX_INT;
						BuildTypes eBestTempBuild = NO_BUILD; */

						// K-Mod. Simplier, and better.
						bool bDoImprove = true;
						ImprovementTypes eImprovement = pLoopPlot->getImprovementType();
						CvCity* pWorkingCity = pLoopPlot->getWorkingCity();
						BuildTypes eBestTempBuild = NO_BUILD;

						if (eImprovement != NO_IMPROVEMENT &&
							((kOwner.isHumanOption(PLAYEROPTION_SAFE_AUTOMATION) && eImprovement != GC.getCachedINT(GD_RUINS_IMPROVEMENT)) || // MOD - RI - Autoplay Ignores Player Options
							kOwner.doesImprovementConnectBonus(eImprovement, eNonObsoleteBonus)))
						{
							bDoImprove = false;
						}
						else if (pWorkingCity)
						{
							// Let "best build" handle improvement replacements near cities.
							BuildTypes eBuild = pWorkingCity->AI_getBestBuild(plotCityXY(pWorkingCity, pLoopPlot));
							if (eBuild != NO_BUILD && kOwner.doesImprovementConnectBonus((ImprovementTypes)GC.getBuildInfo(eBuild).getImprovement(), eNonObsoleteBonus) && canBuild(pLoopPlot, eBuild))
							{
								bDoImprove = true;
								eBestTempBuild = eBuild;
							}
							else
								bDoImprove = false;
						}
						// K-Mod end

						//if (bDoImprove)
						if (bDoImprove && eBestTempBuild == NO_BUILD) // K-Mod
						{
							// MOD - START - RI - Fort Spacing
							// iValue below is 10000 / (build time + 1), so the fastest build has the HIGHEST value.
							// The inherited code kept the lowest, i.e. the slowest build, which made a fort (600)
							// beat the bonus's own pasture/plantation/mine (400-500) on every unworked resource.
							//int iBestTempBuildValue = MAX_INT; // K-Mod
							int iBestTempBuildValue = 0;
							// MOD - END - RI - Fort Spacing
							for (int iJ = 0; iJ < GC.getNumBuildInfos(); iJ++)
							{
								BuildTypes eBuild = ((BuildTypes)iJ);

								//if (GC.getBuildInfo(eBuild).getImprovement() != NO_IMPROVEMENT)
								{
									//if (GC.getImprovementInfo((ImprovementTypes) GC.getBuildInfo(eBuild).getImprovement()).isImprovementBonusTrade(eNonObsoleteBonus) || (!pLoopPlot->isCityRadius() && GC.getImprovementInfo((ImprovementTypes) GC.getBuildInfo(eBuild).getImprovement()).isActsAsCity()))
									if (kOwner.doesImprovementConnectBonus((ImprovementTypes)GC.getBuildInfo(eBuild).getImprovement(), eNonObsoleteBonus)) // K-Mod
									{
										// MOD - START - RI - Fort Spacing
										//if (canBuild(pLoopPlot, eBuild))
										if (canBuild(pLoopPlot, eBuild) && !kOwner.AI_isFortSpacingBlocked(pLoopPlot, (ImprovementTypes)GC.getBuildInfo(eBuild).getImprovement()))
										// MOD - END - RI - Fort Spacing
										{
											if ((pLoopPlot->getFeatureType() == NO_FEATURE) || !GC.getBuildInfo(eBuild).isFeatureRemove(pLoopPlot->getFeatureType()) || !kOwner.isHumanOption(PLAYEROPTION_LEAVE_FORESTS)) // MOD - RI - Autoplay Ignores Player Options
											{
												int iValue = 10000;

												iValue /= (GC.getBuildInfo(eBuild).getTime() + 1);

												// XXX feature production???

												// MOD - START - RI - Fort Spacing
												//if (iValue < iBestTempBuildValue)
												if (iValue > iBestTempBuildValue)
												// MOD - END - RI - Fort Spacing
												{
													iBestTempBuildValue = iValue;
													eBestTempBuild = eBuild;
												}
											}
										}
									}
								}
							}
						}
						if (eBestTempBuild == NO_BUILD)
						{
							bDoImprove = false;
						}

						if ((eBestTempBuild != NO_BUILD) || (bCanRoute && !bIsConnected))
						{
							int iPathTurns;
							if (generatePath(pLoopPlot, 0, true, &iPathTurns))
							{
								int iValue = kOwner.AI_bonusVal(eNonObsoleteBonus, 1);

								if (bDoImprove)
								{
									eImprovement = (ImprovementTypes)GC.getBuildInfo(eBestTempBuild).getImprovement();
									FAssert(eImprovement != NO_IMPROVEMENT);
									//iValue += (GC.getImprovementInfo((ImprovementTypes) GC.getBuildInfo(eBestTempBuild).getImprovement()))
									// MOD - START - Advanced Yield and Commerce Effects
									//iValue += 5 * pLoopPlot->calculateImprovementYieldChange(eImprovement, YIELD_FOOD, getOwnerINLINE(), false);
									iValue += 5 * pLoopPlot->calculateImprovementYieldChange(eImprovement, YIELD_FOOD, getOwnerINLINE(), false, false, pWorkingCity);
									// MOD - END - Advanced Yield and Commerce Effects
									iValue += 5 * pLoopPlot->calculateNatureYield(YIELD_FOOD, getTeam(), (pLoopPlot->getFeatureType() == NO_FEATURE) ? true : GC.getBuildInfo(eBestTempBuild).isFeatureRemove(pLoopPlot->getFeatureType()));
								}

								iValue += std::max(0, 100 * GC.getBonusInfo(eNonObsoleteBonus).getAIObjective());

								if (kOwner.getNumTradeableBonuses(eNonObsoleteBonus) == 0)
								{
									iValue *= 2;
								}

								int iMaxWorkers = 1;
								if ((eBestTempBuild != NO_BUILD) && (!GC.getBuildInfo(eBestTempBuild).isKill()))
								{
									//allow teaming.
									iMaxWorkers = AI_calculatePlotWorkersNeeded(pLoopPlot, eBestTempBuild);
									if (getPathFinder().GetFinalMoves() == 0)
									{
										iMaxWorkers = std::min((iMaxWorkers + 1) / 2, 1 + kOwner.AI_baseBonusVal(eNonObsoleteBonus) / 20);
									}
								}

								if ((kOwner.AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_BUILD, getGroup()) < iMaxWorkers)
									&& (!bDoImprove || (pLoopPlot->getBuildTurnsLeft(eBestTempBuild, 0, 0) > (iPathTurns * 2 - 1))))
								{
									if (bDoImprove)
									{
										iValue *= 1000;

										if (iPathTurns == 1 && getPathFinder().GetFinalMoves() != 0)
										{
											iValue *= 2;
										}

										iValue /= (iPathTurns + 1);

										if (pLoopPlot->isCityRadius())
										{
											iValue *= 2;
										}

										if (iValue > iBestValue)
										{
											iBestValue = iValue;
											eBestBuild = eBestTempBuild;
											pBestPlot = pLoopPlot;
											bBestBuildIsRoute = false;
											iBestResourceValue = iValue;
										}
									}
									else
									{
										FAssert(bCanRoute && !bIsConnected);
										eImprovement = pLoopPlot->getImprovementType();
										//if ((eImprovement != NO_IMPROVEMENT) && (GC.getImprovementInfo(eImprovement).isImprovementBonusTrade(eNonObsoleteBonus)))
										if (kOwner.doesImprovementConnectBonus(eImprovement, eNonObsoleteBonus))
										{
											iValue *= 1000;
											iValue /= (iPathTurns + 1);

											if (iValue > iBestValue)
											{
												iBestValue = iValue;
												eBestBuild = NO_BUILD;
												pBestPlot = pLoopPlot;
												bBestBuildIsRoute = true;
											}
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	/* original bts code
	if ((iBestValue < iMinValue) && (NULL != ppBestPlot))
	{
		FAssert(NULL != peBestBuild);
		FAssert(NULL != piBestValue);

		*ppBestPlot = pBestPlot;
		*peBestBuild = eBestBuild;
		*piBestValue = iBestResourceValue;
	} */ // disabled by K-Mod. This is clearly wrong. But even if it was fixed it isn't useful anyway, so I'm removing it.

	if (pBestPlot != NULL)
	{
		if (eBestBuild != NO_BUILD)
		{
			FAssertMsg(!bBestBuildIsRoute, "BestBuild should not be a route");
			FAssertMsg(eBestBuild < GC.getNumBuildInfos(), "BestBuild is assigned a corrupt value");


			MissionTypes eBestMission = MISSION_MOVE_TO;

			if ((pBestPlot->getWorkingCity() == NULL) || !pBestPlot->getWorkingCity()->isConnectedToCapital())
			{
				eBestMission = MISSION_ROUTE_TO;
			}
			else
			{
				int iDistance = stepDistance(getX_INLINE(), getY_INLINE(), pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
				int iPathTurns;
				if (generatePath(pBestPlot, 0, false, &iPathTurns))
				{
					if (iPathTurns >= iDistance)
					{
						eBestMission = MISSION_ROUTE_TO;
					}
				}
			}

			eBestBuild = AI_betterPlotBuild(pBestPlot, eBestBuild);
			getGroup()->pushMission(eBestMission, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_BUILD, pBestPlot);
			//getGroup()->pushMission(MISSION_BUILD, eBestBuild, -1, 0, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BUILD, pBestPlot);
			getGroup()->pushMission(MISSION_BUILD, eBestBuild, -1, 0, true, false, MISSIONAI_BUILD, pBestPlot); // K-Mod

			return true;
		}
		else if (bBestBuildIsRoute)
		{
			if (AI_connectPlot(pBestPlot))
			{
				return true;
			}
			/*else
			{
				// the plot may be connected, but not connected to capital, if capital is not on same area, or if civ has no capital (like barbarians)
				FAssertMsg(false, "Expected that a route could be built to eBestPlot");
			}*/
		}
		else
		{
			FAssert(false);
		}
	}

	return false;
}

//returns true if a mission is pushed
//if eBuild is NO_BUILD, assumes a route is desired.
bool CvUnitAI::AI_improvePlot(CvPlot* pPlot, BuildTypes eBuild)
{
	FAssert(pPlot != NULL);
	
	if (eBuild != NO_BUILD)
	{
		FAssertMsg(eBuild < GC.getNumBuildInfos(), "BestBuild is assigned a corrupt value");
		
		eBuild = AI_betterPlotBuild(pPlot, eBuild);
		if (!atPlot(pPlot))
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pPlot->getX_INLINE(), pPlot->getY_INLINE(), 0, false, false, MISSIONAI_BUILD, pPlot);
		}
		//getGroup()->pushMission(MISSION_BUILD, eBuild, -1, 0, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BUILD, pPlot);
		getGroup()->pushMission(MISSION_BUILD, eBuild, -1, 0, true, false, MISSIONAI_BUILD, pPlot); // K-Mod

		return true;
	}
	else if (canBuildRoute())
	{
		if (AI_connectPlot(pPlot))
		{
			return true;
		}
	}
	
	return false;
	
}

BuildTypes CvUnitAI::AI_betterPlotBuild(CvPlot* pPlot, BuildTypes eBuild)
{
	FAssert(pPlot != NULL);
	FAssert(eBuild != NO_BUILD);
	bool bBuildRoute = false;
	bool bClearFeature = false;
	
	FeatureTypes eFeature = pPlot->getFeatureType();
	
	CvBuildInfo& kOriginalBuildInfo = GC.getBuildInfo(eBuild);
	
	if (kOriginalBuildInfo.getRoute() != NO_ROUTE)
	{
		return eBuild;
	}
	
	int iWorkersNeeded = AI_calculatePlotWorkersNeeded(pPlot, eBuild);
	
	/********************************************************************************/
	/* 	BETTER_BTS_AI_MOD						7/31/08				jdog5000	*/
	/* 																			*/
	/* 	Bugfix																	*/
	/********************************************************************************/
	//if ((pPlot->getBonusType() == NO_BONUS) && (pPlot->getWorkingCity() != NULL))
	if ((pPlot->getNonObsoleteBonusType(getTeam()) == NO_BONUS) && (pPlot->getWorkingCity() != NULL))
	{
		iWorkersNeeded = std::max(1, std::min(iWorkersNeeded, pPlot->getWorkingCity()->AI_getWorkersHave()));
	}
	/********************************************************************************/
	/* 	BETTER_BTS_AI_MOD						END								*/
	/********************************************************************************/

	if (eFeature != NO_FEATURE)
	{
		CvFeatureInfo& kFeatureInfo = GC.getFeatureInfo(eFeature);
		if (kOriginalBuildInfo.isFeatureRemove(eFeature))
		{
			if ((kOriginalBuildInfo.getImprovement() == NO_IMPROVEMENT) || (!pPlot->isBeingWorked() || (kFeatureInfo.getYieldChange(YIELD_FOOD) + kFeatureInfo.getYieldChange(YIELD_PRODUCTION)) <= 0))
			{
				bClearFeature = true;
			}
		}
		
		if ((kFeatureInfo.getMovementCost() > 1) && (iWorkersNeeded > 1))
		{
			bBuildRoute = true;
		}
	}
	
	/********************************************************************************/
	/* 	BETTER_BTS_AI_MOD						7/31/08				jdog5000	*/
	/* 																			*/
	/* 	Bugfix																	*/
	/********************************************************************************/
	//if (pPlot->getBonusType() != NO_BONUS)
	if (pPlot->getNonObsoleteBonusType(getTeam()) != NO_BONUS)
	{
		bBuildRoute = true;
	}
	else if (pPlot->isHills())
	{
		if ((GC.getHILLS_EXTRA_MOVEMENT() > 0) && (iWorkersNeeded > 1))
		{
			bBuildRoute = true;
		}
	}
	/********************************************************************************/
	/* 	BETTER_BTS_AI_MOD						END								*/
	/********************************************************************************/
	
	if (pPlot->getRouteType() != NO_ROUTE)
	{
		bBuildRoute = false;
	}
	
	BuildTypes eBestBuild = NO_BUILD;
	int iBestValue = 0;
	for (int iBuild = 0; iBuild < GC.getNumBuildInfos(); iBuild++)
	{
		BuildTypes eBuild = ((BuildTypes)iBuild);
		CvBuildInfo& kBuildInfo = GC.getBuildInfo(eBuild);
		
		
		RouteTypes eRoute = (RouteTypes)kBuildInfo.getRoute();
		if ((bBuildRoute && (eRoute != NO_ROUTE)) || (bClearFeature && kBuildInfo.isFeatureRemove(eFeature)))
		{
			if (canBuild(pPlot, eBuild))
			{
				int iValue = 10000;
				
				if (bBuildRoute && (eRoute != NO_ROUTE))
				{
					iValue *= (1 + GC.getRouteInfo(eRoute).getValue());
					iValue /= 2;
					
					/********************************************************************************/
					/* 	BETTER_BTS_AI_MOD						7/31/08				jdog5000	*/
					/* 																			*/
					/* 	Bugfix																	*/
					/********************************************************************************/
					//if if (pPlot->getBonusType() != NO_BONUS)
					if (pPlot->getNonObsoleteBonusType(getTeam()) != NO_BONUS)
					{
						iValue *= 2;
					}
					/********************************************************************************/
					/* 	BETTER_BTS_AI_MOD						END								*/
					/********************************************************************************/
					
					if (pPlot->getWorkingCity() != NULL)
					{
						iValue *= 2 + iWorkersNeeded + ((pPlot->isHills() && (iWorkersNeeded > 1)) ? 2 * GC.getHILLS_EXTRA_MOVEMENT() : 0);
						iValue /= 3;
					}
					ImprovementTypes eImprovement = (ImprovementTypes)kOriginalBuildInfo.getImprovement();
					if (eImprovement != NO_IMPROVEMENT)
					{
						int iRouteMultiplier = ((GC.getImprovementInfo(eImprovement).getRouteYieldChanges(eRoute, YIELD_FOOD)) * 100);
						iRouteMultiplier += ((GC.getImprovementInfo(eImprovement).getRouteYieldChanges(eRoute, YIELD_PRODUCTION)) * 100);
						iRouteMultiplier += ((GC.getImprovementInfo(eImprovement).getRouteYieldChanges(eRoute, YIELD_COMMERCE)) * 60);
						iValue *= 100 + iRouteMultiplier;
						iValue /= 100;
					}
					
					int iPlotGroupId = -1;
					for (int iDirection = 0; iDirection < NUM_DIRECTION_TYPES; iDirection++)
					{
						CvPlot* pLoopPlot = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), (DirectionTypes)iDirection);
						if (pLoopPlot != NULL)
						{
							if (pPlot->isRiver() || (pLoopPlot->getRouteType() != NO_ROUTE))
							{
								CvPlotGroup* pLoopGroup = pLoopPlot->getPlotGroup(getOwnerINLINE());
								if (pLoopGroup != NULL)
								{
									if (pLoopGroup->getID() != -1)
									{
										if (pLoopGroup->getID() != iPlotGroupId)
										{
											//This plot bridges plot groups, so route it.
											iValue *= 4;
											break;
										}
										else
										{
											iPlotGroupId = pLoopGroup->getID();
										}
									}
								}
							}
						}
					}	
				}

				iValue /= (kBuildInfo.getTime() + 1);

				if (iValue > iBestValue)
				{
					iBestValue = iValue;
					eBestBuild = eBuild;
				}
			}
		}
	}
	
	if (eBestBuild == NO_BUILD)
	{
		return eBuild;
	}
	return eBestBuild;	
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_connectBonus(bool bTestTrade)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	BonusTypes eNonObsoleteBonus;
	int iI;

	// XXX how do we make sure that we can build roads???

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot))
		{
			if (pLoopPlot->getOwnerINLINE() == getOwnerINLINE()) // XXX team???
			{
				eNonObsoleteBonus = pLoopPlot->getNonObsoleteBonusType(getTeam());

				if (eNonObsoleteBonus != NO_BONUS)
				{
					if (!(pLoopPlot->isConnectedToCapital()))
					{
						//if (!bTestTrade || ((pLoopPlot->getImprovementType() != NO_IMPROVEMENT) && (GC.getImprovementInfo(pLoopPlot->getImprovementType()).isImprovementBonusTrade(eNonObsoleteBonus))))
						if (!bTestTrade || GET_PLAYER(getOwnerINLINE()).doesImprovementConnectBonus(pLoopPlot->getImprovementType(), eNonObsoleteBonus))
						{
							if (AI_connectPlot(pLoopPlot))
							{
								return true;
							}
						}
					}
				}
			}
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_connectCity()
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	int iLoop;

	// XXX how do we make sure that we can build roads???

    pLoopCity = plot()->getWorkingCity();
    if (pLoopCity != NULL)
    {
        if (AI_plotValid(pLoopCity->plot()))
        {
            if (!(pLoopCity->isConnectedToCapital()))
            {
                if (AI_connectPlot(pLoopCity->plot(), 1))
                {
                    return true;
                }
            }
        }
    }

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (AI_plotValid(pLoopCity->plot()))
		{
			if (!(pLoopCity->isConnectedToCapital()))
			{
				if (AI_connectPlot(pLoopCity->plot(), 1))
				{
					return true;
				}
			}
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_routeCity()
{
	PROFILE_FUNC();

	CvCity* pRouteToCity;
	CvCity* pLoopCity;
	int iLoop;

	FAssert(canBuildRoute());

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (AI_plotValid(pLoopCity->plot()))
		{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      02/22/10                                jdog5000      */
/*                                                                                              */
/* Unit AI, Efficiency                                                                          */
/************************************************************************************************/
			// BBAI efficiency: check area for land units before generating path
			if( (getDomainType() == DOMAIN_LAND) && (pLoopCity->area() != area()) && !(getGroup()->canMoveAllTerrain()) )
			{
				continue;
			}

			pRouteToCity = pLoopCity->AI_getRouteToCity();

			if (pRouteToCity != NULL)
			{
				if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
				{
					if (!(pRouteToCity->plot()->isVisibleEnemyUnit(this)))
					{
						if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pRouteToCity->plot(), MISSIONAI_BUILD, getGroup()) == 0)
						{
							if (generatePath(pLoopCity->plot(), MOVE_SAFE_TERRITORY, true))
							{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
								if (generatePath(pRouteToCity->plot(), MOVE_SAFE_TERRITORY, true))
								{
									getGroup()->pushMission(MISSION_ROUTE_TO, pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), MOVE_SAFE_TERRITORY, false, false, MISSIONAI_BUILD, pRouteToCity->plot());
									//getGroup()->pushMission(MISSION_ROUTE_TO, pRouteToCity->getX_INLINE(), pRouteToCity->getY_INLINE(), MOVE_SAFE_TERRITORY, (getGroup()->getLengthMissionQueue() > 0), false, MISSIONAI_BUILD, pRouteToCity->plot());
									getGroup()->pushMission(MISSION_ROUTE_TO, pRouteToCity->getX_INLINE(), pRouteToCity->getY_INLINE(), MOVE_SAFE_TERRITORY, true, false, MISSIONAI_BUILD, pRouteToCity->plot()); // K-Mod

									return true;
								}
							}
						}
					}
				}
			}
		}
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_routeTerritory(bool bImprovementOnly)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	ImprovementTypes eImprovement;
	RouteTypes eBestRoute;
	bool bValid;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iI, iJ;

	// XXX how do we make sure that we can build roads???

	FAssert(canBuildRoute());

	iBestValue = 0;
	pBestPlot = NULL;

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot))
		{
			if (pLoopPlot->getOwnerINLINE() == getOwnerINLINE()) // XXX team???
			{
				eBestRoute = GET_PLAYER(getOwnerINLINE()).getBestRoute(pLoopPlot);

				if (eBestRoute != NO_ROUTE)
				{
					if (eBestRoute != pLoopPlot->getRouteType())
					{
						if (bImprovementOnly)
						{
							bValid = false;

							eImprovement = pLoopPlot->getImprovementType();

							if (eImprovement != NO_IMPROVEMENT)
							{
								for (iJ = 0; iJ < NUM_YIELD_TYPES; iJ++)
								{
									if (GC.getImprovementInfo(eImprovement).getRouteYieldChanges(eBestRoute, iJ) > 0)
									{
										bValid = true;
										break;
									}
								}
							}
						}
						else
						{
							// MOD - START - RI - Worker Road Restraint
							// Don't carpet the territory with filler roads: only improved or resource plots qualify
							//bValid = true;
							bValid = (pLoopPlot->getImprovementType() != NO_IMPROVEMENT || pLoopPlot->getNonObsoleteBonusType(getTeam()) != NO_BONUS);
							// MOD - END - RI - Worker Road Restraint
						}

						if (bValid)
						{
							if (!(pLoopPlot->isVisibleEnemyUnit(this)))
							{
								if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_BUILD, getGroup(), 1) == 0)
								{
									if (generatePath(pLoopPlot, MOVE_SAFE_TERRITORY, true, &iPathTurns))
									{
										iValue = 10000;

										iValue /= (iPathTurns + 1);

										if (iValue > iBestValue)
										{
											iBestValue = iValue;
											pBestPlot = pLoopPlot;
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_ROUTE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_SAFE_TERRITORY, false, false, MISSIONAI_BUILD, pBestPlot);
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_travelToUpgradeCity()
{
	PROFILE_FUNC();

	// is there a city which can upgrade us?
	CvCity* pUpgradeCity = getUpgradeCity(/*bSearch*/ true);
	if (pUpgradeCity != NULL)
	{
		// cache some stuff
		CvPlot* pPlot = plot();
		bool bSeaUnit = (getDomainType() == DOMAIN_SEA);
		bool bCanAirliftUnit = (getDomainType() == DOMAIN_LAND);
		bool bShouldSkipToUpgrade = (getDomainType() != DOMAIN_AIR);

		// if we at the upgrade city, stop, wait to get upgraded
		if (pUpgradeCity->plot() == pPlot)
		{
			if (!bShouldSkipToUpgrade)
			{
				return false;
			}
			
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}

		if (DOMAIN_AIR == getDomainType())
		{
			FAssert(!atPlot(pUpgradeCity->plot()));
			getGroup()->pushMission(MISSION_MOVE_TO, pUpgradeCity->getX_INLINE(), pUpgradeCity->getY_INLINE());
			return true;
		}

		// find the closest city
		CvCity* pClosestCity = pPlot->getPlotCity();
		bool bAtClosestCity = (pClosestCity != NULL);
		if (pClosestCity == NULL)
		{
			pClosestCity = pPlot->getWorkingCity();
		}
		if (pClosestCity == NULL)
		{
			pClosestCity = GC.getMapINLINE().findCity(getX_INLINE(), getY_INLINE(), NO_PLAYER, getTeam(), true, bSeaUnit);
		}

		// can we path to the upgrade city?
		int iUpgradeCityPathTurns;
		CvPlot* pThisTurnPlot = NULL;
		bool bCanPathToUpgradeCity = generatePath(pUpgradeCity->plot(), 0, true, &iUpgradeCityPathTurns);
		if (bCanPathToUpgradeCity)
		{
			pThisTurnPlot = getPathEndTurnPlot();
		}
		
		// if we close to upgrade city, head there 
		if (NULL != pThisTurnPlot && NULL != pClosestCity && (pClosestCity == pUpgradeCity || iUpgradeCityPathTurns < 4))
		{
			FAssert(!atPlot(pThisTurnPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pThisTurnPlot->getX_INLINE(), pThisTurnPlot->getY_INLINE());
			return true;
		}
		
		// check for better airlift choice
		if (bCanAirliftUnit && NULL != pClosestCity && pClosestCity->getMaxAirlift() > 0)
		{
			// if we at the closest city, then do the airlift, or wait
			if (bAtClosestCity)
			{
				// can we do the airlift this turn?
				if (canAirliftAt(pClosestCity->plot(), pUpgradeCity->getX_INLINE(), pUpgradeCity->getY_INLINE()))
				{
					getGroup()->pushMission(MISSION_AIRLIFT, pUpgradeCity->getX_INLINE(), pUpgradeCity->getY_INLINE());
					return true;
				}
				// wait to do it next turn
				else
				{
					getGroup()->pushMission(MISSION_SKIP);
					return true;
				}
			}
			
			int iClosestCityPathTurns;
			CvPlot* pThisTurnPlotForAirlift = NULL;
			bool bCanPathToClosestCity = generatePath(pClosestCity->plot(), 0, true, &iClosestCityPathTurns);
			if (bCanPathToClosestCity)
			{
				pThisTurnPlotForAirlift = getPathEndTurnPlot();
			}
			
			// is the closest city closer pathing? If so, move toward closest city
			if (NULL != pThisTurnPlotForAirlift && (!bCanPathToUpgradeCity || iClosestCityPathTurns < iUpgradeCityPathTurns))
			{
				FAssert(!atPlot(pThisTurnPlotForAirlift));
				getGroup()->pushMission(MISSION_MOVE_TO, pThisTurnPlotForAirlift->getX_INLINE(), pThisTurnPlotForAirlift->getY_INLINE(), 0, false, false, MISSIONAI_UPGRADE);
				return true;
			}
		}
		
		// did not have better airlift choice, go ahead and path to the upgrade city
		if (NULL != pThisTurnPlot)
		{
			FAssert(!atPlot(pThisTurnPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pThisTurnPlot->getX_INLINE(), pThisTurnPlot->getY_INLINE(), 0, false, false, MISSIONAI_UPGRADE);
			return true;
		}
	}

	return false;
}

// Returns true if a mission was pushed...
// K-Mod. The bAirlift parameter now means that airlift cities will be priotised, but other cities are still accepted.
bool CvUnitAI::AI_retreatToCity(bool bPrimary, bool bPrioritiseAirlift, int iMaxPath)
{
	PROFILE_FUNC();

	// MOD - START - RI - Prudent Fort Pillage
	// Leaving a fort we held on enemy ground: deny it to the enemy first, provided the stack keeps the moves to go on.
	// Returning true lets the group update loop come straight back here with the fort gone.
	if (isEnemy(plot()->getTeam(), plot()) && canPillage(plot()) && AI_isFortWorthHolding(plot()) && AI_groupHasSpareMove())
	{
		getGroup()->pushMission(MISSION_PILLAGE, -1, -1, 0, false, false, MISSIONAI_PILLAGE, plot());
		return true;
	}
	// MOD - END - RI - Prudent Fort Pillage

	//int iCurrentDanger = GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot());
	int iCurrentDanger = getGroup()->alwaysInvisible() ? 0 : GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot()); // K-Mod

	CvCity* pCity = plot()->getPlotCity();

	if (0 == iCurrentDanger)
	{
		if (pCity != NULL)
		{
			if (pCity->getOwnerINLINE() == getOwnerINLINE())
			{
				if (!bPrimary || GET_PLAYER(getOwnerINLINE()).AI_isPrimaryArea(pCity->area()))
				{
					if (!bPrioritiseAirlift || (pCity->getMaxAirlift() > 0))
					{
						//if (!(pCity->plot()->isVisibleEnemyUnit(this)))
						{
							getGroup()->pushMission(MISSION_SKIP);
							return true;
						}
					}
				}
			}
		}
	}

	//for (iPass = 0; iPass < 4; iPass++)
	// K-Mod. originally; pass 0 required the dest to have less plot danger unless the unit could fight; pass 1 was just an ordinary move; 
	// pass 2 was a 1 turn move with "ignore plot danger" and pass 3 was the full iMaxPath with ignore plot danger.
	// I've changed it so that if the unit can fight, the pass 0 just skipped (because it's the same as the pass 1)
	// and pass 2 is always skipped because it's a useless test.
	// -- and I've renumbered the passes.
	CvPlot* pBestPlot = NULL;
	int iShortestPath = MAX_INT;

	// f1rpo (bugfix): Domain check added; otherwise, plot danger isn't checked for ships.
	for (int iPass = (getGroup()->canDefend() && getDomainType() == DOMAIN_LAND ? 1 : 0) ; iPass < 3; iPass++)
	{
		int iLoop;
		bool bNeedsAirlift = false;
		for (CvCity* pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
		{
			if (!AI_plotValid(pLoopCity->plot()))
				continue;

			if (bPrimary && !GET_PLAYER(getOwnerINLINE()).AI_isPrimaryArea(pLoopCity->area()))
				continue;

			if (bNeedsAirlift && pLoopCity->getMaxAirlift() == 0)
				continue;

			int iPathTurns;
			if (generatePath(pLoopCity->plot(), (iPass >= 2 ? MOVE_IGNORE_DANGER : 0), true, &iPathTurns, iMaxPath)) // was iPass >= 3
			{
				// Water units can't defend a city
				// Any unthreatened city acceptable on 0th pass, solves problem where sea units
				// would oscillate in and out of threatened city because they had iCurrentDanger = 0
				// on turns outside city

				if (iPass > 0 || GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(pLoopCity->plot()) <= iCurrentDanger)
				{
					// If this is the first viable air-lift city, then reset iShortestPath.
					if (bPrioritiseAirlift && !bNeedsAirlift && pLoopCity->getMaxAirlift() > 0)
					{
						bNeedsAirlift = true;
						iShortestPath = MAX_INT;
					}

					if (iPathTurns < iShortestPath)
					{
						iShortestPath = iPathTurns;
						pBestPlot = getPathEndTurnPlot();
					}
				}
			}
		}

		if (pBestPlot != NULL)
		{
			break;
		}

		if (getGroup()->alwaysInvisible())
		{
			break;
		}
	}

	if (pBestPlot != NULL)
	{
		if (atPlot(pBestPlot))
			getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_RETREAT);
		else
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_IGNORE_DANGER, false, false, MISSIONAI_RETREAT); // was iPass >= 3
		return true;
	}

	if (pCity != NULL)
	{
		if (pCity->getTeam() == getTeam())
		{
			getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_RETREAT);
			return true;
		}
	}

	// MOD - START - RI - Trapped Ship
	// A full search (any city, no path limit) found no way to any of our cities. For a ship outside our territory
	// the way home is blocked, typically by a civ we have no open borders with.
	if (getDomainType() == DOMAIN_SEA && !bPrimary && !bPrioritiseAirlift && iMaxPath == MAX_INT && AI_trappedShip())
	{
		return true; // disbanded
	}
	// MOD - END - RI - Trapped Ship

	return false;
}

// MOD - START - RI - Trapped Ship
// Called when a ship's full retreat search found no path to any of our cities. Outside our own territory that means
// the way home is blocked, typically by a civ we have no open borders with. Counts consecutive trapped turns for the
// whole group; once the blockage has outlasted both 30 turns and two peace treaties (time for a war on the blocking
// civ to reopen the way), the group disbands along with its cargo. Returns true if it did.
bool CvUnitAI::AI_trappedShip()
{
	// barbarian ships spawn at sea with no city to go home to; that is their normal state
	if (isBarbarian() || plot()->getTeam() == getTeam())
	{
		return false;
	}

	CvSelectionGroup* pGroup = getGroup();
	int iTurn = GC.getGameINLINE().getGameTurn();

	if (m_iTrappedLastTurn != iTurn && m_iTrappedLastTurn != iTurn - 1)
	{
		m_iTrappedSinceTurn = iTurn; // a new trap, or the previous one was broken off
	}

	// the whole group is trapped together; stamp every ship, so the count carries on if another ship becomes the head
	CLLNode<IDInfo>* pUnitNode = pGroup->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnitAI* pLoopUnit = (CvUnitAI*)::getUnit(pUnitNode->m_data);
		pUnitNode = pGroup->nextUnitNode(pUnitNode);
		pLoopUnit->m_iTrappedSinceTurn = m_iTrappedSinceTurn;
		pLoopUnit->m_iTrappedLastTurn = iTurn;
	}

	if (iTurn - m_iTrappedSinceTurn < std::max(30, 2 * GC.getCachedINT(GD_PEACE_TREATY_LENGTH)))
	{
		return false;
	}

	// cargo first: in a city, killing a transport would only unload its cargo
	std::vector<CvUnit*> aUnits;
	pUnitNode = pGroup->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pGroup->nextUnitNode(pUnitNode);
		std::vector<CvUnit*> aCargo;
		pLoopUnit->getCargoUnits(aCargo);
		aUnits.insert(aUnits.end(), aCargo.begin(), aCargo.end());
		aUnits.push_back(pLoopUnit);
	}
	for (size_t i = 0; i < aUnits.size(); i++)
	{
		aUnits[i]->scrap();
	}
	return true;
}

// MOD - END - RI - Trapped Ship

// K-Mod
// Decide whether or not this group is stranded.
// If they are stranded, try to walk towards the coast.
// If we're on the coast, wait to be rescued!
bool CvUnitAI::AI_handleStranded(int iFlags)
{
	PROFILE_FUNC();

	if (isCargo())
	{
		// MOD - START - RI - Idle Transport Cargo
		// (K-Mod asserted here while pinning down how cargo gets here.) Answer: a sleeping cargo group is force-updated each
		// turn its transport ends idle with no pending mission - a deliberate wait (joiners, water danger, feeding a siege
		// from a friendly port) or a transport with no way home (AI_trappedShip). Its own move logic then has nothing to do
		// from aboard; the transport steers, so just wait.
		// MOD - END - RI - Idle Transport Cargo
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}

	if (isHuman())
		return false;

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());

	// return false if the group is not stranded.
	int iDummy;
	if (area()->getNumAIUnits(getOwnerINLINE(), UNITAI_SETTLE) > 0 && kOwner.AI_getNumAreaCitySites(getArea(), iDummy) > 0)
	{
		return false;
	}

	if (area()->getNumCities() > 0)
	{
		if (plot()->getTeam() == getTeam())
			return false;

		if (getGroup()->isHasPathToAreaPlayerCity(getOwnerINLINE(), iFlags))
		{
			return false;
		}

		if ((canFight() || isSpy()) && getGroup()->isHasPathToAreaEnemyCity(true, iFlags))
		{
			return false;
		}
	}

	// ok.. so the group is standed.
	// Try to get to the coast.
	if (!plot()->isCoastalLand())
	{
		// maybe we were already on our way?
		CvPlot* pMissionPlot = 0;
		CvPlot* pEndTurnPlot = 0;
		if (getGroup()->AI_getMissionAIType() == MISSIONAI_STRANDED)
		{
			pMissionPlot = getGroup()->AI_getMissionAIPlot();
			if (pMissionPlot && pMissionPlot->isCoastalLand() && !pMissionPlot->isVisibleEnemyUnit(this) && generatePath(pMissionPlot, iFlags, true))
			{
				// The current mission looks good enough. Don't bother searching for a better option.
				pEndTurnPlot = getPathEndTurnPlot();
			}
			else
			{
				// the current mission plot is not suitable. We'll have to search.
				pMissionPlot = 0;
			}
		}
		if (!pMissionPlot)
		{
			// look for the clostest coastal plot in this area
			int iShortestPath = MAX_INT;

			for (int i = 0; i < GC.getMapINLINE().numPlotsINLINE(); i++)
			{
				CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(i);

				if (pLoopPlot->getArea() == getArea() && pLoopPlot->isCoastalLand())
				{
					// TODO: check that the water isnt' blocked by ice.
					int iPathTurns;
					if (generatePath(pLoopPlot, iFlags, true, &iPathTurns, iShortestPath))
					{
						FAssert(iPathTurns <= iShortestPath);
						iShortestPath = iPathTurns;
						pEndTurnPlot = getPathEndTurnPlot();
						pMissionPlot = pLoopPlot;
						if (iPathTurns <= 1)
							break;
					}
				}
			}
		}

		if (pMissionPlot)
		{
			FAssert(pEndTurnPlot);
			getGroup()->pushMission(MISSION_MOVE_TO, pEndTurnPlot->getX_INLINE(), pEndTurnPlot->getY_INLINE(), iFlags, false, false, MISSIONAI_STRANDED, pMissionPlot);
			return true;
		}
	}

	// Hopefully we're on the coast. (but we might not be - if we couldn't find a path to the coast)
	// try to load into a passing boat
	// Calling AI_load will check all of our boats; so before we do that, I'm going to just see if there are any boats on adjacent plots.
	for (int i = NO_DIRECTION; i < NUM_DIRECTION_TYPES; i++)
	{
		CvPlot* pAdjacentPlot = plotDirection(getX_INLINE(), getY_INLINE(), (DirectionTypes)i);

		if (pAdjacentPlot && canLoad(pAdjacentPlot))
		{
			// ok. there is something we can load into - but lets use the (slow) official function to actually issue the load command.
			if (AI_load(NO_UNITAI, NO_MISSIONAI, NO_UNITAI, -1, -1, -1, -1, iFlags, 1))
				return true;
			else // if that didn't do it, nothing will
				break;
		}
	}

	// raise the 'stranded' flag, and wait to be rescued.
	getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_STRANDED, plot());
	return true;
}
// K-Mod end

// Returns true if a mission was pushed...
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      01/15/09                                jdog5000      */
/*                                                                                              */
/* Naval AI                                                                                     */
/************************************************************************************************/
/* original bts code
bool CvUnitAI::AI_pickup(UnitAITypes eUnitAI)
*/
bool CvUnitAI::AI_pickup(UnitAITypes eUnitAI, bool bCountProduction, int iMaxPath)
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
{
	PROFILE_FUNC();

	CvCity* pCity;
	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	CvPlot* pBestPickupPlot;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iLoop;

	FAssert(cargoSpace() > 0);
	if (0 == cargoSpace())
	{
		return false;
	}

	pCity = plot()->getPlotCity();

	if (pCity != NULL)
	{
		if (pCity->getOwnerINLINE() == getOwnerINLINE())
		{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      01/23/09                                jdog5000      */
/*                                                                                              */
/* Naval AI                                                                                     */
/************************************************************************************************/
/* original bts code
			if (pCity->plot()->plotCount(PUF_isUnitAIType, eUnitAI, -1, getOwnerINLINE()) > 0)
			{
				if ((AI_getUnitAIType() != UNITAI_ASSAULT_SEA) || pCity->AI_isDefended(-1))
				{
*/
			if( (GC.getGameINLINE().getGameTurn() - pCity->getGameTurnAcquired()) > 15 || (GET_TEAM(getTeam()).countEnemyPowerByArea(pCity->area()) == 0) )
			{
				bool bConsider = false;

				if(AI_getUnitAIType() == UNITAI_ASSAULT_SEA)
				{
					// Improve island hopping
					if( pCity->area()->getAreaAIType(getTeam()) == AREAAI_DEFENSIVE )
					{
						bConsider = false;
					}
					else if( eUnitAI == UNITAI_ATTACK_CITY && !(pCity->AI_isDanger()) )
					{
						bConsider = (pCity->plot()->plotCount(PUF_canDefend, -1, -1, getOwnerINLINE(), NO_TEAM, PUF_isDomainType, DOMAIN_LAND) > pCity->AI_neededDefenders());
					}
					else
					{
						bConsider = pCity->AI_isDefended(-1);
					}
				}
				else if(AI_getUnitAIType() == UNITAI_SETTLER_SEA)
				{
					if( eUnitAI == UNITAI_CITY_DEFENSE )
					{
						bConsider = (pCity->plot()->plotCount(PUF_canDefendGroupHead, -1, -1, getOwnerINLINE(), NO_TEAM, PUF_isCityAIType) > 1);
					}
					else
					{
						bConsider = true;
					}
				}
				else
				{
					bConsider = true;
				}
				
				if ( bConsider )
				{
					// only count units which are available to load 
					int iCount = pCity->plot()->plotCount(PUF_isAvailableUnitAITypeGroupie, eUnitAI, -1, getOwnerINLINE(), NO_TEAM, PUF_isFiniteRange);
					
					if (bCountProduction && (pCity->getProductionUnitAI() == eUnitAI))
					{
						if( pCity->getProductionTurnsLeft() < 4 )
						{
							CvUnitInfo& kUnitInfo = GC.getUnitInfo(pCity->getProductionUnit());
							if ((kUnitInfo.getDomainType() != DOMAIN_AIR) || kUnitInfo.getAirRange() > 0)
							{
								iCount++;
							}
						}
					}

					if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pCity->plot(), MISSIONAI_PICKUP, getGroup()) < ((iCount + (cargoSpace() - 1)) / cargoSpace()))
					{
						getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_PICKUP, pCity->plot());
						return true;
					}
				}
			}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
		}
	}

	iBestValue = 0;
	pBestPlot = NULL;
	pBestPickupPlot = NULL;

	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if (AI_plotValid(pLoopCity->plot()))
		{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      01/23/09                                jdog5000      */
/*                                                                                              */
/* Naval AI                                                                                     */
/************************************************************************************************/
			if( (GC.getGameINLINE().getGameTurn() - pLoopCity->getGameTurnAcquired()) > 15 || (GET_TEAM(getTeam()).countEnemyPowerByArea(pLoopCity->area()) == 0) )
			{
				bool bConsider = false;

				if(AI_getUnitAIType() == UNITAI_ASSAULT_SEA)
				{
					if( pLoopCity->area()->getAreaAIType(getTeam()) == AREAAI_DEFENSIVE )
					{
						bConsider = false;
					}
					else if( eUnitAI == UNITAI_ATTACK_CITY && !(pLoopCity->AI_isDanger()) )
					{
						// Improve island hopping
						bConsider = (pLoopCity->plot()->plotCount(PUF_canDefend, -1, -1, getOwnerINLINE(), NO_TEAM, PUF_isDomainType, DOMAIN_LAND) > pLoopCity->AI_neededDefenders());
					}
					else
					{
						bConsider = pLoopCity->AI_isDefended(-1);
					}
				}
				else if(AI_getUnitAIType() == UNITAI_SETTLER_SEA)
				{
					if( eUnitAI == UNITAI_CITY_DEFENSE )
					{
						bConsider = (pLoopCity->plot()->plotCount(PUF_canDefendGroupHead, -1, -1, getOwnerINLINE(), NO_TEAM, PUF_isCityAIType) > 1);
					}
					else
					{
						bConsider = true;
					}
				}
				else
				{
					bConsider = true;
				}

				if ( bConsider )
				{
					// only count units which are available to load, have had a chance to move since being built
					int iCount = pLoopCity->plot()->plotCount(PUF_isAvailableUnitAITypeGroupie, eUnitAI, -1, getOwnerINLINE(), NO_TEAM, (bCountProduction ? PUF_isFiniteRange : PUF_isFiniteRangeAndNotJustProduced));

					iValue = iCount * 10;
					
					if (bCountProduction && (pLoopCity->getProductionUnitAI() == eUnitAI))
					{
						CvUnitInfo& kUnitInfo = GC.getUnitInfo(pLoopCity->getProductionUnit());
						if ((kUnitInfo.getDomainType() != DOMAIN_AIR) || kUnitInfo.getAirRange() > 0)
						{
							iValue++;
							iCount++;
						}
					}

					if (iValue > 0)
					{
						iValue += pLoopCity->getPopulation();

						if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
						{
							if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_PICKUP, getGroup()) < ((iCount + (cargoSpace() - 1)) / cargoSpace()))
							{
								if( !(pLoopCity->AI_isDanger()) )
								{
									if (!atPlot(pLoopCity->plot()) && generatePath(pLoopCity->plot(), MOVE_AVOID_ENEMY_WEIGHT_3, true, &iPathTurns))
									{
										if( AI_getUnitAIType() == UNITAI_ASSAULT_SEA )
										{
											if( pLoopCity->area()->getAreaAIType(getTeam()) == AREAAI_ASSAULT )
											{
												iValue *= 4;
											}
											else if( pLoopCity->area()->getAreaAIType(getTeam()) == AREAAI_ASSAULT_ASSIST )
											{
												iValue *= 2;
											}
										}

										iValue *= 1000;

										iValue /= (iPathTurns + 3);

										if( (iValue > iBestValue) && (iPathTurns <= iMaxPath) )
										{
											iBestValue = iValue;
											// Do one turn along path, then reevaluate
											// Causes update of destination based on troop movement
											//pBestPlot = pLoopCity->plot();
											pBestPlot = getPathEndTurnPlot();
											pBestPickupPlot = pLoopCity->plot();

											if( pBestPlot == NULL || atPlot(pBestPlot) )
											{
												//FAssert(false);
												pBestPlot = pBestPickupPlot;
											}
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

	if ((pBestPlot != NULL) && (pBestPickupPlot != NULL))
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_AVOID_ENEMY_WEIGHT_3, false, false, MISSIONAI_PICKUP, pBestPickupPlot);
		return true;
	}

	return false;
}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      02/22/10                                jdog5000      */
/*                                                                                              */
/* Naval AI                                                                                     */
/************************************************************************************************/
// Returns true if a mission was pushed...
// (this function has been significantly edited for K-Mod)
bool CvUnitAI::AI_pickupStranded(UnitAITypes eUnitAI, int iMaxPath)
{
	PROFILE_FUNC();

	FAssert(cargoSpace() > 0);
	if (0 == cargoSpace())
	{
		return false;
	}

	if( isBarbarian() )
	{
		return false;
	}

	int iBestValue = 0;
	CvUnit* pBestUnit = 0;

	CvPlot* pEndTurnPlot = 0;
	CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());

	int iLoop;
	for(CvSelectionGroup* pLoopGroup = kPlayer.firstSelectionGroup(&iLoop); pLoopGroup != NULL; pLoopGroup = kPlayer.nextSelectionGroup(&iLoop))
	{
		if( pLoopGroup->isStranded() )
		{
			CvUnit* pHeadUnit = pLoopGroup->getHeadUnit();
			if( pHeadUnit == NULL )
			{
				continue;
			}

			if( (eUnitAI != NO_UNITAI) && (pHeadUnit->AI_getUnitAIType() != eUnitAI) )
			{
				continue;
			}

			//pLoopPlot = pHeadUnit->plot();
			CvPlot* pPickupPlot = pLoopGroup->AI_getMissionAIPlot(); // K-Mod

			if( pPickupPlot == NULL  )
			{
				continue;
			}

			if( !(pPickupPlot->isCoastalLand())  && !canMoveAllTerrain() )
			{
				continue;
			}

			// Units are stranded, attempt rescue

			int iCount = pLoopGroup->getNumUnits();
			
			if( 1000*iCount > iBestValue )
			{
				CvPlot* pTargetPlot = 0;
				int iPathTurns = MAX_INT;

				for (int iI = NO_DIRECTION; iI < NUM_DIRECTION_TYPES; iI++)
				{
					CvPlot* pAdjacentPlot = plotDirection(pPickupPlot->getX_INLINE(), pPickupPlot->getY_INLINE(), ((DirectionTypes)iI));

					if (pAdjacentPlot && (atPlot(pAdjacentPlot) || canMoveInto(pAdjacentPlot)) && generatePath(pAdjacentPlot, 0, true, &iPathTurns, iMaxPath))
					{
						pTargetPlot = getPathEndTurnPlot();
						break;
					}
				}

				if (pTargetPlot)
				{
					FAssert(iMaxPath < 0 || iPathTurns <= iMaxPath);

					MissionAITypes eMissionAIType = MISSIONAI_PICKUP;
					iCount -= GET_PLAYER(getOwnerINLINE()).AI_unitTargetMissionAIs(pHeadUnit, &eMissionAIType, 1, getGroup(), iPathTurns) * cargoSpace(); // estimate

					int iValue = 1000*iCount;

					iValue /= (iPathTurns + 1);

					if (iValue > iBestValue)
					{
						iBestValue = iValue;
						pBestUnit = pHeadUnit;
						pEndTurnPlot = pTargetPlot;
					}
				}
			}
		}
	}

	if (pBestUnit)
	{
		FAssert(pEndTurnPlot);
		if (atPlot(pEndTurnPlot))
		{
			getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_PICKUP, 0, pBestUnit);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestUnit->plot()));
			//getGroup()->pushMission(MISSION_MOVE_TO_UNIT, pBestUnit->getOwnerINLINE(), pBestUnit->getID(), MOVE_AVOID_ENEMY_WEIGHT_3, false, false, MISSIONAI_PICKUP, NULL, pBestUnit);
			getGroup()->pushMission(MISSION_MOVE_TO, pEndTurnPlot->getX_INLINE(), pEndTurnPlot->getY_INLINE(), 0, false, false, MISSIONAI_PICKUP, 0, pBestUnit);
			return true;
		}
	}

	return false;
}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/


// Returns true if a mission was pushed...
bool CvUnitAI::AI_airOffensiveCity()
{
	//PROFILE_FUNC();

	CvPlot* pBestPlot;
	int iValue;
	int iBestValue;
	int iI;

	FAssert(canAirAttack() || nukeRange() >= 0);

	iBestValue = 0;
	pBestPlot = NULL;

/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						04/25/08			jdog5000		*/
/* 																				*/
/* 	Air AI																		*/
/********************************************************************************/
	/* original BTS code

	*/
	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		// Limit to cities and forts, true for any city but only this team's forts
		if (pLoopPlot->isCity(true, getTeam()))
		{
			if (pLoopPlot->getTeam() == getTeam() || (pLoopPlot->isOwned() && GET_TEAM(pLoopPlot->getTeam()).isVassal(getTeam())))
			{
				if (atPlot(pLoopPlot) || canMoveInto(pLoopPlot))
				{
					iValue = AI_airOffenseBaseValue( pLoopPlot );

					if (iValue > iBestValue)
					{
						iBestValue = iValue;
						pBestPlot = pLoopPlot;
					}
				}
			}
		}
	}
	
	if (pBestPlot != NULL)
	{
		if (!atPlot(pBestPlot))
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_SAFE_TERRITORY);
			return true;
		}
	}
/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						END									*/
/********************************************************************************/

	return false;
}

/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						04/25/10			jdog5000		*/
/* 																				*/
/* 	Air AI																		*/
/********************************************************************************/
// Function for ranking the value of a plot as a base for offensive air units
int CvUnitAI::AI_airOffenseBaseValue( CvPlot* pPlot )
{
	if( pPlot == NULL || pPlot->area() == NULL )
	{
		return 0;
	}

	CvCity* pNearestEnemyCity = NULL;
	int iRange = 0;
	int iTempValue = 0;
	int iOurDefense = 0;
	int iOurOffense = 0;
	int iEnemyOffense = 0;
	int iEnemyDefense = 0;
	int iDistance = 0;

	CvPlot* pLoopPlot = NULL;
	CvCity* pCity = pPlot->getPlotCity();

	int iDefenders = pPlot->plotCount(PUF_canDefend, -1, -1, pPlot->getOwner(), NO_TEAM, PUF_isDomainType, DOMAIN_LAND); // advc.001s

	int iAttackAirCount = pPlot->plotCount(PUF_canAirAttack, -1, -1, NO_PLAYER, getTeam());
	iAttackAirCount += 2 * pPlot->plotCount(PUF_isUnitAIType, UNITAI_ICBM, -1, NO_PLAYER, getTeam());
	if (atPlot(pPlot))
	{
		iAttackAirCount += canAirAttack() ? -1 : 0;
		iAttackAirCount += (nukeRange() >= 0) ? -2 : 0;
	}

	if( pPlot->isCoastalLand(GC.getMIN_WATER_SIZE_FOR_OCEAN()) )
	{
		iDefenders -= 1;
	}

	if( pCity != NULL )
	{
		if( pCity->getDefenseModifier(true) < 40 )
		{
			iDefenders -= 1;
		}

		if( pCity->getOccupationTimer() > 1 )
		{
			iDefenders -= 1;
		}
	}

	// Consider threat from nearby enemy territory
	iRange = 1;
	int iBorderDanger = 0;

	for (int iDX = -(iRange); iDX <= iRange; iDX++)
	{
		for (int iDY = -(iRange); iDY <= iRange; iDY++)
		{
			pLoopPlot = plotXY(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (pLoopPlot->area() == pPlot->area() && pLoopPlot->isOwned())
				{
				    iDistance = stepDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE());
				    if( pLoopPlot->getTeam() != getTeam() && !(GET_TEAM(pLoopPlot->getTeam()).isVassal(getTeam())) )
					{
						if( iDistance == 1 )
						{
							iBorderDanger++;
						}

						if (atWar(pLoopPlot->getTeam(), getTeam()))
						{
							if (iDistance == 1)
							{
								iBorderDanger += 2;
							}
							else if ((iDistance == 2) && (pLoopPlot->isRoute()))
							{
								iBorderDanger += 2;
							}
						}
					}
				}
			}
		}
	}

	iDefenders -= std::min(2,(iBorderDanger + 1)/3);
	
	// Don't put more attack air units on plot than effective land defenders ... too large a risk
	if (iAttackAirCount >= (iDefenders) || iDefenders <= 0)
	{
		return 0;
	}
	
	bool bAnyWar = (GET_TEAM(getTeam()).getAnyWarPlanCount(true) > 0);

	int iValue = 0;

	if( bAnyWar )
	{
		// Don't count assault assist, don't want to weight defending colonial coasts when homeland might be under attack
		bool bAssault = (pPlot->area()->getAreaAIType(getTeam()) == AREAAI_ASSAULT) || (pPlot->area()->getAreaAIType(getTeam()) == AREAAI_ASSAULT_MASSING);

		// Loop over operational range
		iRange = airRange();

		for (int iDX = -(iRange); iDX <= iRange; iDX++)
		{
			for (int iDY = -(iRange); iDY <= iRange; iDY++)
			{
				pLoopPlot = plotXY(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iDX, iDY);
				
				if ((pLoopPlot != NULL && pLoopPlot->area() != NULL))
				{
					iDistance = plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE());

					if( iDistance <= iRange )
					{
						bool bDefensive = pLoopPlot->area()->getAreaAIType(getTeam()) == AREAAI_DEFENSIVE;
						bool bOffensive = pLoopPlot->area()->getAreaAIType(getTeam()) == AREAAI_OFFENSIVE;

						// Value system is based around 1 enemy military unit in our territory = 10 pts
						iTempValue = 0;					

						if( pLoopPlot->isWater() )
						{
							if( pLoopPlot->isVisible(getTeam(),false) && !pLoopPlot->area()->isLake()  )
							{
								// Defend ocean
								iTempValue = 1;
								
								if( pLoopPlot->isOwned() )
								{
									if( pLoopPlot->getTeam() == getTeam() )
									{
										iTempValue += 1;
									}
									else if ((pLoopPlot->getTeam() != getTeam()) && GET_TEAM(getTeam()).AI_getWarPlan(pLoopPlot->getTeam()) != NO_WARPLAN)
									{
										iTempValue += 1;
									}
								}

								// Low weight for visible ships cause they will probably move
								iTempValue += 2*pLoopPlot->getNumVisibleEnemyDefenders(this);

								if( bAssault )
								{
									iTempValue *= 2;
								}
							}
						}
						else 
						{
							if( !(pLoopPlot->isOwned()) )
							{
								if( iDistance < (iRange - 2) )
								{
									// Target enemy troops in neutral territory
									iTempValue += 4*pLoopPlot->getNumVisibleEnemyDefenders(this);
								}
							}
							else if( pLoopPlot->getTeam() == getTeam() )
							{
								iTempValue = 0;

								if( iDistance < (iRange - 2) )
								{
									// Target enemy troops in our territory
									iTempValue += 5*pLoopPlot->getNumVisibleEnemyDefenders(this);

									if( pLoopPlot->getOwnerINLINE() == getOwnerINLINE() )
									{
										if( GET_PLAYER(getOwnerINLINE()).AI_isPrimaryArea(pLoopPlot->area()) )
										{
											iTempValue *= 3;
										}
										else
										{
											iTempValue *= 2;
										}
									}

									if( bDefensive )
									{
										iTempValue *= 2;
									}
								}
							}
							else if ((pLoopPlot->getTeam() != getTeam()) && GET_TEAM(getTeam()).AI_getWarPlan(pLoopPlot->getTeam()) != NO_WARPLAN)
							{
								// Attack opponents land territory
								iTempValue = 3;

								CvCity* pLoopCity = pLoopPlot->getPlotCity();

								if (pLoopCity != NULL)
								{
									// Target enemy cities
									iTempValue += (3*pLoopCity->getPopulation() + 30);

									//if( canAirBomb(pPlot) && pLoopCity->isBombardable(this) )
									if (canAirBombAt(pPlot, pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE())) // K-Mod
									{
										iTempValue *= 2;
									}

									if( pLoopPlot->area()->getTargetCity(getOwnerINLINE()) == pLoopCity )
									{
										iTempValue *= 2;
									}

									if( pLoopCity->AI_isDanger() )
									{
										// Multiplier for nearby troops, ours, teammate's, and any other enemy of city
										iTempValue *= 3;
									}
								}
								else
								{
									if( iDistance < (iRange - 2) )
									{
										// Support our troops in enemy territory
										iTempValue += 15*pLoopPlot->getNumDefenders(getOwnerINLINE());

										// Target enemy troops adjacent to our territory
										if( pLoopPlot->isAdjacentTeam(getTeam(),true) )
										{
											iTempValue += 7*pLoopPlot->getNumVisibleEnemyDefenders(this);
										}
									}

									// Weight resources
									if (canAirBombAt(pPlot, pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
									{
										if (pLoopPlot->getBonusType(getTeam()) != NO_BONUS)
										{
											iTempValue += 8*std::max(2, GET_PLAYER(pLoopPlot->getOwnerINLINE()).AI_bonusVal(pLoopPlot->getBonusType(getTeam()),0)/10);
										}
									}
								}

								if( (pLoopPlot->area()->getAreaAIType(getTeam()) == AREAAI_OFFENSIVE) )
								{
									// Extra weight for enemy territory in offensive areas
									iTempValue *= 2;
								}

								if( GET_PLAYER(getOwnerINLINE()).AI_isPrimaryArea(pLoopPlot->area()) )
								{
									iTempValue *= 3;
									iTempValue /= 2;
								}

								if( pLoopPlot->isBarbarian() )
								{
									iTempValue /= 2;
								}
							}
						}

						iValue += iTempValue;
					}
				}
			}
		}

		// Consider available defense, direct threat to potential base
		// K-Mod
		iOurDefense = GET_PLAYER(getOwnerINLINE()).AI_localDefenceStrength(pPlot, getTeam(), DOMAIN_LAND, 0);
		iEnemyOffense = GET_PLAYER(getOwnerINLINE()).AI_localAttackStrength(pPlot, NO_TEAM, DOMAIN_LAND, 2);
		// K-Mod end

		if( 3*iEnemyOffense > iOurDefense || iOurDefense == 0 )
		{
			iValue *= iOurDefense;
			iValue /= std::max(1,3*iEnemyOffense);
		}

		// Value forts less, they are generally riskier bases
		if( pCity == NULL )
		{
			iValue *= 2;
			iValue /= 3;
		}
	}
	else
	{
		if( pPlot->getOwnerINLINE() != getOwnerINLINE() )
		{
			// Keep planes at home when not in real wars
			return 0;
		}

		// If no wars, use prior logic with added value to keeping planes safe from sneak attack
		if (pCity != NULL)
		{
			/* original bts code
			iValue = (pCity->getPopulation() + 20);
			iValue += pCity->AI_cityThreat(); */

			// K-Mod. Try not to waste airspace which we need for air defenders; but use the needed air defenders as a proxy for good offense placement.
			// AI_cityThreat has arbitrary scale, so it should not be added to population like that.
			// (the rest of this function still needs some work, but this bit was particularly problematic.)
			int iDefNeeded = static_cast<CvCityAI*>(pCity)->AI_neededAirDefenders();
			int iDefHere = pPlot->plotCount(PUF_isAirIntercept, -1, -1, NO_PLAYER, getTeam()) - (atPlot(pPlot) && PUF_isAirIntercept(this, -1, -1) ? 1 : 0);
			int iSpace = pPlot->airUnitSpaceAvailable(getTeam()) + (atPlot(pPlot) ? 1 : 0);
			iValue = pCity->getPopulation() + 20;
			iValue *= std::min(iDefNeeded+1, iDefHere+iSpace);
			if (iDefNeeded > iSpace+iDefHere)
			{
				FAssert(iDefNeeded > 0);
				// drop value to zero if we can't even fit half of the air defenders we need here.
				iValue *= 2*(iSpace+iDefHere) - iDefNeeded;
				iValue /= iDefNeeded;
			}
			// K-Mod end
		}
		else
		{
			if( iDefenders > 0 )
			{
				iValue = (pCity != NULL) ? 0 : GET_PLAYER(getOwnerINLINE()).AI_getPlotAirbaseValue(pPlot);
				iValue /= 6;
			}
		}

		iValue += std::min(24, 3*(iDefenders - iAttackAirCount));

		if( GET_PLAYER(getOwnerINLINE()).AI_isPrimaryArea(pPlot->area()) )
		{
			iValue *= 4;
			iValue /= 3;
		}

		// No real enemies, check for minor civ or barbarian cities where attacks could be supported
		pNearestEnemyCity = GC.getMapINLINE().findCity(pPlot->getX_INLINE(), pPlot->getY_INLINE(), NO_PLAYER, NO_TEAM, false, false, getTeam());

		if (pNearestEnemyCity != NULL)
		{
			iDistance = plotDistance(pPlot->getX_INLINE(), pPlot->getY_INLINE(), pNearestEnemyCity->getX_INLINE(), pNearestEnemyCity->getY_INLINE());
			if (iDistance > airRange())
			{
				iValue /= 10 * (2 + airRange());
			}
			else
			{
				iValue /= 2 + iDistance;
			}
		}
	}
	
	if (pPlot->getOwnerINLINE() == getOwnerINLINE())
	{
		// Bases in our territory better than teammate's
		iValue *= 2;
	}
	else if( pPlot->getTeam() == getTeam() )
	{
		// Our team's bases are better than vassal plots
		iValue *= 3;
		iValue /= 2;
	}

	return iValue;
}
/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						END								*/
/********************************************************************************/

// Returns true if a mission was pushed...
// Most of this function has been rewritten for K-Mod, using bbai as the base version. (old code deleted.)
bool CvUnitAI::AI_airDefensiveCity()
{
	PROFILE_FUNC();

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE()); // K-Mod

	FAssert(getDomainType() == DOMAIN_AIR);
	FAssert(canAirDefend());

	if (canAirDefend() && getDamage() == 0)
	{
		CvCity* pCity = plot()->getPlotCity();

		if (pCity && pCity->getOwnerINLINE() == getOwnerINLINE())
		{
			int iExistingAirDefenders = plot()->plotCount(PUF_isAirIntercept, -1, -1, getOwnerINLINE());
			if (PUF_isAirIntercept(this, -1, -1))
				iExistingAirDefenders--;
			int iNeedAirDefenders = pCity->AI_neededAirDefenders();

			if (iExistingAirDefenders < iNeedAirDefenders/2 && iExistingAirDefenders < 3)
			{
				// Be willing to defend with a couple of planes even if it means their doom.
				getGroup()->pushMission(MISSION_AIRPATROL);
				return true;
			}

			if (iExistingAirDefenders < iNeedAirDefenders)
			{
				// Stay if city is threatened or if we're well short of our target, but not if capture is imminent.
				int iEnemyOffense = kOwner.AI_localAttackStrength(plot(), NO_TEAM, DOMAIN_LAND, 2);

				if (iEnemyOffense > 0 || iExistingAirDefenders < iNeedAirDefenders/2)
				{
					int iOurDefense = kOwner.AI_localDefenceStrength(plot(), getTeam());
					if (iEnemyOffense < iOurDefense)
					{
						getGroup()->pushMission(MISSION_AIRPATROL);
						return true;
					}
				}
			}
		}
	}
	
	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;

	int iLoop;
	for (CvCity* pLoopCity = kOwner.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kOwner.nextCity(&iLoop))
	{
		if (!canAirDefend(pLoopCity->plot()))
			continue;

		if (!atPlot(pLoopCity->plot()) && !canMoveInto(pLoopCity->plot()))
			continue;

		bool bCurrentPlot = atPlot(pLoopCity->plot());

		int iExistingAirDefenders = pLoopCity->plot()->plotCount(PUF_isAirIntercept, -1, -1, pLoopCity->getOwnerINLINE());
		if (bCurrentPlot && PUF_isAirIntercept(this, -1, -1))
			iExistingAirDefenders--;
		int iNeedAirDefenders = pLoopCity->AI_neededAirDefenders();
		int iAirSpaceAvailable = pLoopCity->plot()->airUnitSpaceAvailable(kOwner.getTeam()) + (bCurrentPlot ? 1 : 0);

		if (iNeedAirDefenders > iExistingAirDefenders || iAirSpaceAvailable > 1)
		{
			/* int iValue = pLoopCity->getPopulation() + pLoopCity->AI_cityThreat();
			iValue *= 100;
			iValue *= std::max(1, 3 + iNeedAirDefenders - iExistingAirDefenders); */
			// K-Mod note: AI_cityThreat is too expensive for this stuff, and it's already taken into account by AI_neededAirDefenders anyway

			int iOurDefense = kOwner.AI_localDefenceStrength(pLoopCity->plot(), getTeam(), DOMAIN_LAND, 0);
			int iEnemyOffense = kOwner.AI_localAttackStrength(pLoopCity->plot(), NO_TEAM, DOMAIN_LAND, 2);

			int iValue = 10 + iAirSpaceAvailable;
			iValue *= 10 * std::max(0, iNeedAirDefenders - iExistingAirDefenders) + 1;

			if (bCurrentPlot && iAirSpaceAvailable > 1)
				iValue = iValue * 4/3;

			if( kOwner.AI_isPrimaryArea(pLoopCity->area()) )
			{
				iValue *= 4;
				iValue /= 3;
			}

			if (pLoopCity->getPreviousOwner() != getOwnerINLINE())
			{
				iValue *= (GC.getGameINLINE().getGameTurn() - pLoopCity->getGameTurnAcquired() < 20 ? 3 : 4);
				iValue /= 5;
			}

			// Reduce value of endangered city, it may be too late to help
			if (iEnemyOffense > 0)
			{
				if (iOurDefense == 0)
					iValue = 0;
				else if (iEnemyOffense*4 > iOurDefense*3)
				{
					// note: this will drop to zero when iEnemyOffense = 1.5 * iOurDefence.
					iValue *= 6*iOurDefense - 4*iEnemyOffense;
					iValue /= 3*iOurDefense;
				}
			}

			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				pBestPlot = pLoopCity->plot();
			}
		}
	}

	if (pBestPlot != NULL && !atPlot(pBestPlot))
	{
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}


// Returns true if a mission was pushed...
bool CvUnitAI::AI_airCarrier()
{
	//PROFILE_FUNC();
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE()); // K-Mod

	CvUnit* pLoopUnit;
	CvUnit* pBestUnit;
	int iValue;
	int iBestValue;
	int iLoop;

	if (getCargo() > 0)
	{
		return false;
	}

	if (isCargo())
	{
		if (canAirDefend())
		{
			getGroup()->pushMission(MISSION_AIRPATROL);
			return true;
		}
		else
		{
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}
	}

	iBestValue = 0;
	pBestUnit = NULL;

	for(pLoopUnit = kOwner.firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = kOwner.nextUnit(&iLoop))
	{
		if (canLoadUnit(pLoopUnit, pLoopUnit->plot()))
		{
			iValue = 10;

			if (!(pLoopUnit->plot()->isCity()))
			{
				iValue += 20;
			}

			if (pLoopUnit->plot()->isOwned())
			{
				if (isEnemy(pLoopUnit->plot()->getTeam(), pLoopUnit->plot()))
				{
					iValue += 20;
				}
			}
			else
			{
				iValue += 10;
			}

			iValue /= (pLoopUnit->getCargo() + 1);

			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				pBestUnit = pLoopUnit;
			}
		}
	}

	if (pBestUnit != NULL)
	{
		if (atPlot(pBestUnit->plot()))
		{
			setTransportUnit(pBestUnit); // XXX is this dangerous (not pushing a mission...) XXX air units?
			return true;
		}
		else
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBestUnit->getX_INLINE(), pBestUnit->getY_INLINE());
			return true;
		}
	}

	return false;
}

bool CvUnitAI::AI_missileLoad(UnitAITypes eTargetUnitAI, int iMaxOwnUnitAI, bool bStealthOnly)
{
	//PROFILE_FUNC();

	CvUnit* pBestUnit = NULL;
	int iBestValue = 0;
	int iLoop;
	CvUnit* pLoopUnit;
	for(pLoopUnit = GET_PLAYER(getOwnerINLINE()).firstUnit(&iLoop); pLoopUnit != NULL; pLoopUnit = GET_PLAYER(getOwnerINLINE()).nextUnit(&iLoop))
	{
		if (!bStealthOnly || pLoopUnit->getInvisibleType() != NO_INVISIBLE)
		{
			if (pLoopUnit->AI_getUnitAIType() == eTargetUnitAI)
			{
				if ((iMaxOwnUnitAI == -1) || (pLoopUnit->getUnitAICargo(AI_getUnitAIType()) <= iMaxOwnUnitAI))
				{
					if (canLoadUnit(pLoopUnit, pLoopUnit->plot()))
					{
						int iValue = 100;
						
						iValue += GC.getGame().getSorenRandNum(100, "AI missile load");

						iValue *= 1 + pLoopUnit->getCargo();

						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestUnit = pLoopUnit;
						}
					}
				}
			}
		}
	}

	if (pBestUnit != NULL)
	{
		if (atPlot(pBestUnit->plot()))
		{
			setTransportUnit(pBestUnit); // XXX is this dangerous (not pushing a mission...) XXX air units?
			return true;
		}
		else
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pBestUnit->getX_INLINE(), pBestUnit->getY_INLINE());
			setTransportUnit(pBestUnit);
			return true;
		}
	}

	return false;	
	
}


// Returns true if a mission was pushed...
// K-Mod. I'm rewritten this function so that it now considers bombarding city defences and bombing improvements
// as well as air strikes against enemy troops. Also, it now prefers to hit targets that are in our territory.
bool CvUnitAI::AI_airStrike(int iThreshold)
{
	PROFILE_FUNC();

	int iSearchRange = airRange();

	int iBestValue = iThreshold + isSuicide() && m_pUnitInfo->getProductionCost() > 0 ? m_pUnitInfo->getProductionCost() * 5 / 6 : 0;
	CvPlot* pBestPlot = NULL;
	bool bBombard = false; // K-Mod. bombard (city / improvement), rather than air strike (damage)

	for (int iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (int iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				int iStrikeValue = 0;
				int iBombValue = 0;
				int iAdjacentAttackers = 0; // (only count adjacent units if we can air-strike)
				int iAssaultEnRoute = pLoopPlot->isCity() ? GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_ASSAULT, getGroup(), 1) : 0;

				// TODO: consider changing the evaluation system so that instead of simply counting units, it counts attack / defence power.

				// air strike (damage)
				if (canMoveInto(pLoopPlot, true))
				{
					iAdjacentAttackers += GET_PLAYER(getOwnerINLINE()).AI_adjacentPotentialAttackers(pLoopPlot);
					//if (pLoopPlot->isWater() || (iPotentialAttackers > 0) || pLoopPlot->isAdjacentTeam(getTeam()))
					{
						CvUnit* pDefender = pLoopPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), this, true);

						FAssert(pDefender != NULL);
						FAssert(pDefender->canDefend());

						int iDamage = airCombatDamage(pDefender);
						int iDefenders = pLoopPlot->getNumVisibleEnemyDefenders(this);

						iStrikeValue = std::max(0, std::min(pDefender->getDamage() + iDamage, airCombatLimit()) - pDefender->getDamage());

						iStrikeValue += iDamage * collateralDamage() * std::min(iDefenders - 1, collateralDamageMaxUnits()) / 200;

						iStrikeValue *= (3 + iAdjacentAttackers + iAssaultEnRoute / 2);
						iStrikeValue /= (iAdjacentAttackers + iAssaultEnRoute > 0 ? 4 : 6) + std::min(iAdjacentAttackers + iAssaultEnRoute / 2, iDefenders)/2;

						if (pLoopPlot->isCity(true, pDefender->getTeam()))
						{
							// units heal more easily in a city / fort
							iStrikeValue *= 3;
							iStrikeValue /= 4;
						}
						if (pLoopPlot->isWater() && (iAdjacentAttackers > 0 || pLoopPlot->getTeam() == getTeam()))
						{
							iStrikeValue *= 3;
						}
						else if (pLoopPlot->isAdjacentTeam(getTeam())) // prefer defensive strikes
						{
							iStrikeValue *= 2;
						}
					}
				}
				// bombard (destroy improvement / city defences)
				if (canAirBombAt(plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
				{
					if (pLoopPlot->isCity())
					{
						const CvCity* pCity = pLoopPlot->getPlotCity();
						iBombValue = std::max(0, std::min(pCity->getDefenseDamage() + airBombCurrRate(), GC.getMAX_CITY_DEFENSE_DAMAGE()) - pCity->getDefenseDamage());
						iBombValue *= iAdjacentAttackers + 2*iAssaultEnRoute + (area()->getAreaAIType(getTeam()) == AREAAI_OFFENSIVE ? 5 : 1);
						iBombValue /= 2;
					}
					else
					{
						BonusTypes eBonus = pLoopPlot->getNonObsoleteBonusType(getTeam(), true);
						if (eBonus != NO_BONUS && pLoopPlot->isOwned() && canAirBombAt(plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
						{
							iBombValue = GET_PLAYER(pLoopPlot->getOwner()).AI_bonusVal(eBonus, -1);
							iBombValue += GET_PLAYER(pLoopPlot->getOwner()).AI_bonusVal(eBonus, 0);
						}
					}
				}
				// factor in air defenses but try to avoid using bestInterceptor, because that's a slow function.
				if (iBombValue > iBestValue || iStrikeValue > iBestValue) // values only decreased from here on.
				{
					if (isSuicide())
					{
						iStrikeValue /= 2;
						iBombValue /= 2;
					}
					else if (!canAirDefend()) // assume that air defenders are strong.. and that they are willing to fight
					{
						CvUnit* pInterceptor = bestInterceptor(pLoopPlot);

						if (pInterceptor != NULL)
						{
							int iInterceptProb = pInterceptor->currInterceptionProbability();

							iInterceptProb *= std::max(0, (100 - evasionProbability()));
							iInterceptProb /= 100;

							iStrikeValue *= std::max(0, 100 - iInterceptProb / 2);
							iStrikeValue /= 100;
							iBombValue *= std::max(0, 100 - iInterceptProb / 2);
							iBombValue /= 100;
						}
					}

					if (iStrikeValue > iBestValue || iBombValue > iBestValue)
					{
						bBombard = iBombValue > iStrikeValue;
						iBestValue = std::max(iBombValue, iStrikeValue);
						pBestPlot = pLoopPlot;
						FAssert(!atPlot(pBestPlot));
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		if (bBombard)
			getGroup()->pushMission(MISSION_AIRBOMB, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		else
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}

// Air strike around base city
// Returns true if a mission was pushed...
bool CvUnitAI::AI_defendBaseAirStrike()
{
	PROFILE_FUNC();

	CvUnit* pDefender;
	CvUnit* pInterceptor;
	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	int iDamage;
	int iInterceptProb;
	int iValue;
	int iBestValue;
	int iDX, iDY;

	// Only search around base
	int iSearchRange = 2;

	iBestValue = (isSuicide() && m_pUnitInfo->getProductionCost() > 0) ? (15 * m_pUnitInfo->getProductionCost()) : 0;
	pBestPlot = NULL;

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (canMoveInto(pLoopPlot, true) && !pLoopPlot->isWater()) // Only true of plots this unit can airstrike
				{
					if( plot()->area() == pLoopPlot->area() )
					{
						iValue = 0;

						pDefender = pLoopPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), this, true);

						FAssert(pDefender != NULL);
						FAssert(pDefender->canDefend());

						iDamage = airCombatDamage(pDefender);

						iValue = std::max(0, (std::min((pDefender->getDamage() + iDamage), airCombatLimit()) - pDefender->getDamage()));

						iValue += ((iDamage * collateralDamage()) * std::min((pLoopPlot->getNumVisibleEnemyDefenders(this) - 1), collateralDamageMaxUnits())) / (2*100);

						// Weight towards stronger units
						iValue *= (pDefender->currCombatStr(NULL,NULL,NULL) + 2000);
						iValue /= 2000;

						// Weight towards adjacent stacks
						if( plotDistance(plot()->getX_INLINE(), plot()->getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()) == 1 )
						{
							iValue *= 5;
							iValue /= 4;
						}

						pInterceptor = bestInterceptor(pLoopPlot);

						if (pInterceptor != NULL)
						{
							iInterceptProb = isSuicide() ? 100 : pInterceptor->currInterceptionProbability();

							iInterceptProb *= std::max(0, (100 - evasionProbability()));
							iInterceptProb /= 100;

							iValue *= std::max(0, 100 - iInterceptProb / 2);
							iValue /= 100;
						}

						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestPlot = pLoopPlot;
							FAssert(!atPlot(pBestPlot));
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}
/********************************************************************************/
/* 	BETTER_BTS_AI_MOD						END								*/
/********************************************************************************/

bool CvUnitAI::AI_airBombPlots()
{
	//PROFILE_FUNC();

	CvUnit* pInterceptor;
	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	int iSearchRange;
	int iInterceptProb;
	int iValue;
	int iBestValue;
	int iDX, iDY;

	iSearchRange = airRange();

	iBestValue = 0;
	pBestPlot = NULL;

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot	= plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (!pLoopPlot->isCity() && pLoopPlot->isOwned() && pLoopPlot != plot())
				{
					if (canAirBombAt(plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
					{
						iValue = 0;
						iValue += GC.getGameINLINE().getSorenRandNum(3, "AI Air Bomb");

						if (pLoopPlot->getBonusType(pLoopPlot->getTeam()) != NO_BONUS)
						{
							iValue += AI_pillageValue(pLoopPlot, 15);

							iValue += GC.getGameINLINE().getSorenRandNum(10, "AI Air Bomb");
						}
						else if (isSuicide())
						{
							//This should only be reached when the unit is desperate to die
							iValue += AI_pillageValue(pLoopPlot);
							// Guided missiles lean towards destroying resource-producing tiles as opposed to improvements like Towns
							if (pLoopPlot->getBonusType(pLoopPlot->getTeam()) != NO_BONUS)
							{
								//and even more so if it's a resource
								iValue += GET_PLAYER(pLoopPlot->getOwnerINLINE()).AI_bonusVal(pLoopPlot->getBonusType(pLoopPlot->getTeam()), 0);
							}
						}

						if (iValue > 0)
						{

							/* original bts code
							pInterceptor = bestInterceptor(pLoopPlot);

							if (pInterceptor != NULL)
							{
								iInterceptProb = isSuicide() ? 100 : pInterceptor->currInterceptionProbability();

								iInterceptProb *= std::max(0, (100 - evasionProbability()));
								iInterceptProb /= 100;

								iValue *= std::max(0, 100 - iInterceptProb / 2);
								iValue /= 100;
							} */
							// K-Mod. Try to avoid using bestInterceptor... because that's a slow function.
							if (isSuicide())
							{
								iValue /= 2;
							}
							else if (!canAirDefend()) // assume that air defenders are strong.. and that they are willing to fight
							{
								pInterceptor = bestInterceptor(pLoopPlot);

								if (pInterceptor != NULL)
								{
									iInterceptProb = pInterceptor->currInterceptionProbability();

									iInterceptProb *= std::max(0, (100 - evasionProbability()));
									iInterceptProb /= 100;

									iValue *= std::max(0, 100 - iInterceptProb / 2);
									iValue /= 100;
								}
							}
							// K-Mod end

							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = pLoopPlot;
								FAssert(!atPlot(pBestPlot));
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_AIRBOMB, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}	

/* disabled by K-Mod - this is now handled in AI_airStrike.
bool CvUnitAI::AI_airBombDefenses()
{
	//PROFILE_FUNC();

	CvCity* pCity;
	CvUnit* pInterceptor;
	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	int iSearchRange;
	int iPotentialAttackers;
	int iInterceptProb;
	int iValue;
	int iBestValue;
	int iDX, iDY;

	iSearchRange = airRange();

	iBestValue = 0;
	pBestPlot = NULL;

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot	= plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				pCity = pLoopPlot->getPlotCity();
				if (pCity != NULL)
				{
					iValue = 0;

					if (canAirBombAt(plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
					{
						iPotentialAttackers = GET_PLAYER(getOwnerINLINE()).AI_adjacentPotentialAttackers(pLoopPlot);
						iPotentialAttackers += std::max(0, GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pCity->plot(), NO_MISSIONAI, getGroup(), 2) - 4);

						if (iPotentialAttackers > 1)
						{
							iValue += std::max(0, (std::min((pCity->getDefenseDamage() + airBombCurrRate()), GC.getMAX_CITY_DEFENSE_DAMAGE()) - pCity->getDefenseDamage()));

							iValue *= 4 + iPotentialAttackers;

							if (pCity->AI_isDanger())
							{
								iValue *= 2;
							}

							if (pCity == pCity->area()->getTargetCity(getOwnerINLINE()))
							{
								iValue *= 2;
							}
						}

						if (iValue > 0)
						{
							pInterceptor = bestInterceptor(pLoopPlot);

							if (pInterceptor != NULL)
							{
								iInterceptProb = isSuicide() ? 100 : pInterceptor->currInterceptionProbability();

								iInterceptProb *= std::max(0, (100 - evasionProbability()));
								iInterceptProb /= 100;

								iValue *= std::max(0, 100 - iInterceptProb / 2);
								iValue /= 100;
							}

							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = pLoopPlot;
								FAssert(!atPlot(pBestPlot));
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_AIRBOMB, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;	
	
} */

bool CvUnitAI::AI_exploreAir()
{
	PROFILE_FUNC();
	
	CvPlayer& kPlayer = GET_PLAYER(getOwnerINLINE());
	int iLoop;
	CvCity* pLoopCity;
	CvPlot* pBestPlot = NULL;
	int iBestValue = 0;
	
	for (int iI = 0; iI < MAX_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).isAlive() && !GET_PLAYER((PlayerTypes)iI).isBarbarian())
		{
			if (GET_PLAYER((PlayerTypes)iI).getTeam() != getTeam())
			{
				for (pLoopCity = GET_PLAYER((PlayerTypes)iI).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER((PlayerTypes)iI).nextCity(&iLoop))
				{
					if (!pLoopCity->isVisible(getTeam(), false))
					{
						if (canReconAt(plot(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()))
						{
							int iValue = 1 + GC.getGame().getSorenRandNum(15, "AI explore air");
							if (isEnemy(GET_PLAYER((PlayerTypes)iI).getTeam()))
							{
								iValue += 10;
								iValue += std::min(10,  pLoopCity->area()->getNumAIUnits(getOwnerINLINE(), UNITAI_ATTACK_CITY));
								iValue += 10 * kPlayer.AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_ASSAULT);
							}
							
							iValue *= plotDistance(getX_INLINE(), getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE());
							
							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = pLoopCity->plot();								
							}
						}
					}
				}
			}
		}
	}
	
	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_RECON, pBestPlot->getX(), pBestPlot->getY());
		return true;
	}
	
	return false;	
}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      06/02/09                                jdog5000      */
/*                                                                                              */
/* Player Interface                                                                             */
/************************************************************************************************/
int CvUnitAI::AI_exploreAirPlotValue( CvPlot* pPlot )
{
	// <f1rpo> Don't cheat with visibility (no need)
	CvTeam const& kOurTeam = GET_TEAM(getTeam());
	if (!pPlot->isRevealed(kOurTeam.getID(), false))
		return 50; // </f1rpo>
	int iValue = 0;
	//if (pPlot->isVisible(getTeam(), false))
	// f1rpo (bugfix): We're _not_ interested in exploring visible tiles
	if (!pPlot->isVisible(kOurTeam.getID(), false))
	{
		iValue++;

		if (!pPlot->isOwned())
		{
			iValue++;
		}

		if (!pPlot->isImpassable())
		{
			iValue *= 4;

			if (pPlot->isWater() || pPlot->getArea() == getArea())
			{
				iValue *= 2;
			}
		}
	}

	return iValue;
}

bool CvUnitAI::AI_exploreAir2()
{
	PROFILE_FUNC();
	
	CvPlayer& kPlayer = GET_PLAYER(getOwnerINLINE());
	CvPlot* pLoopPlot = NULL;
	CvPlot* pBestPlot = NULL;
	int iBestValue = 0;

	int iDX, iDY;
	int iSearchRange = airRange();
	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if( pLoopPlot != NULL )
			{
				if( !pLoopPlot->isVisible(getTeam(),false) )
				{
					if (canReconAt(plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
					{
						int iValue = AI_exploreAirPlotValue( pLoopPlot );

						for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
						{
							DirectionTypes eDirection = (DirectionTypes) iI;
							//CvPlot* pAdjacentPlot = plotDirection(getX_INLINE(), getY_INLINE(), eDirection);
							// f1rpo (bugfix):
							CvPlot* pAdjacentPlot = plotDirection(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), eDirection);
							if (pAdjacentPlot != NULL)
							{
								if( !pAdjacentPlot->isVisible(getTeam(),false) )
								{
									iValue += AI_exploreAirPlotValue( pAdjacentPlot );
								}
							}
						}

						iValue += GC.getGame().getSorenRandNum(25, "AI explore air");
						iValue *= std::min(7, plotDistance(getX_INLINE(), getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()));
		
						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestPlot = pLoopPlot;								
						}
					}
				}
			}
		}
	}
	
	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_RECON, pBestPlot->getX(), pBestPlot->getY());
		return true;
	}
	
	return false;	
}

void CvUnitAI::AI_exploreAirMove()
{
	if( AI_exploreAir() )
	{
		return;
	}

	if( AI_exploreAir2() )
	{
		return;
	}

	if( canAirDefend() )
	{
		getGroup()->pushMission(MISSION_AIRPATROL);
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/


// Returns true if a mission was pushed...
// This function has been completely rewritten for K-Mod.
bool CvUnitAI::AI_nuke()
{
	PROFILE_FUNC();

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	const CvTeamAI& kTeam = GET_TEAM(kOwner.getTeam());

	/*
	bool bDanger = kOwner.AI_getAnyPlotDanger(plot(), 2); // consider changing this to something smarter
	int iWarRating = kTeam.AI_getWarSuccessRating();
	// iBaseWeight is the civ-independant part of the weight for civilian damage evaluation
	int iBaseWeight = 10;
	iBaseWeight += kOwner.AI_isDoVictoryStrategy(AI_VICTORY_CONQUEST3) || GC.getGameINLINE().isOption(GAMEOPTION_AGGRESSIVE_AI) ? 20 : 0;
	iBaseWeight += kOwner.AI_isDoVictoryStrategy(AI_VICTORY_CONQUEST4) ? 20 : 0;
	iBaseWeight += std::max(0, -iWarRating);
	iBaseWeight -= std::max(0, iWarRating - 50); // don't completely destroy them if we want to keep their land.

	CvPlot* pBestTarget = 0;
	// the initial value of iBestValue is the threshold for action. (cf. units of AI_nukeValue)
	int iBestValue = std::max(0, 4 * getUnitInfo().getProductionCost());
	iBestValue += bDanger || kOwner.AI_isDoStrategy(AI_STRATEGY_DAGGER) ? 20 : 100;
	iBestValue *= std::max(1, kOwner.getNumNukeUnits() + 2 * kOwner.getNumCities());
	iBestValue /= std::max(1, 2 * kOwner.getNumNukeUnits() + (bDanger ? 2 : 1) * kOwner.getNumCities());
	iBestValue *= 150 + iWarRating;
	iBestValue /= 150;
	*/

	// MOD - START - Better Nukes
	CvPlot* pBestTarget = 0;

	int iWarRating = kTeam.AI_getWarSuccessRating();
	bool bDanger = kOwner.AI_getAnyPlotDanger(plot(), 2);
	bool bAggresive = kOwner.AI_isDoStrategy(AI_STRATEGY_CRUSH | AI_STRATEGY_DAGGER | AI_STRATEGY_FINAL_WAR) || 
				      kOwner.AI_isDoVictoryStrategy(AI_VICTORY_CONQUEST4 | AI_VICTORY_DOMINATION4);
	int iNuclearWinterLevel = GC.getGameINLINE().getNuclearWinterLevel();
	int iWillingnessToFireNukePercent = GC.getCachedINT(GD_AI_WILLINGNESS_TO_FIRE_NUKE_PERCENT);

	int iBaseWeight = 10;
	iBaseWeight += GC.getGameINLINE().isOption(GAMEOPTION_AGGRESSIVE_AI) ? 20 : 0;
	iBaseWeight += bAggresive ? 20 : 0;
	iBaseWeight += std::max(0, -iWarRating);
	iBaseWeight -= std::max(0, iWarRating - 40); // Prevent complete desctruction

	int iBestValue = std::max(0, 8 * getUnitInfo().getProductionCost());
	iBestValue += bDanger || bAggresive ? 0 : 1000;
	iBestValue += iNuclearWinterLevel * 100;
	iBestValue *= 120 + std::max(-100, iWarRating * 3);
	iBestValue /= 120;

#ifdef BETTER_NUKES_LOGS
	logBBAI("      ======================================");
	logBBAI("      Finding suitable target for nuclear strike...");
	logBBAI("      iWarRating = %d, bDanger = %d, bAggresive = %d, iNuclearWinterLevel = %d, iBaseWeight = %d, iBestValue = %d",
				   iWarRating, (int)bDanger, (int)bAggresive, iNuclearWinterLevel, iBaseWeight, iBestValue);
	logBBAI("      ======================================");
#endif
	// MOD - END - Better Nukes

	for (PlayerTypes i = (PlayerTypes)0; i < MAX_CIV_PLAYERS; i = (PlayerTypes)(i+1))
	{
		const CvPlayer& kLoopPlayer = GET_PLAYER(i);
		if (kLoopPlayer.isAlive() && isEnemy(kLoopPlayer.getTeam()))
		{
			int iDestructionWeight = iBaseWeight - kOwner.AI_getAttitudeWeight(i) / 2 + std::min(60, 5 * kOwner.AI_getMemoryCount(i, MEMORY_NUKED_US) + 2 * kOwner.AI_getMemoryCount(i, MEMORY_NUKED_FRIEND));
			int iLoop;
			for (CvCity* pLoopCity = kLoopPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kLoopPlayer.nextCity(&iLoop))
			{
				// note: we could use "AI_deduceCitySite" here, but if we can't see the city, then we can't properly judge its target value anyway.
				if (pLoopCity->isRevealed(getTeam(), false) && canNukeAt(plot(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE()))
				{
					CvPlot* pTarget;
					int iValue = AI_nukeValue(pLoopCity->plot(), nukeRange(), pTarget, iDestructionWeight);
					iValue /= (kTeam.AI_getWarPlan(pLoopCity->getTeam()) == WARPLAN_LIMITED && iWarRating > -10) ? 2 : 1;
					iValue = iValue * iWillingnessToFireNukePercent / 100;

					if (iValue > iBestValue)
					{
						iBestValue = iValue;
						pBestTarget = pTarget;
					}
				}
			}
		}
	}

	if (pBestTarget)
	{
#ifdef BETTER_NUKES_LOGS
		logBBAI("      Nuclear target accepted! iBestValue = %d, X = %d, Y = %d", iBestValue, pBestTarget->getX_INLINE(), pBestTarget->getY_INLINE());
#endif

		FAssert(canNukeAt(plot(), pBestTarget->getX_INLINE(), pBestTarget->getY_INLINE()));
		getGroup()->pushMission(MISSION_NUKE, pBestTarget->getX_INLINE(), pBestTarget->getY_INLINE());
		return true;
	}
	else
	{
#ifdef BETTER_NUKES_LOGS
		logBBAI("      No suitable targets for nuclear strike! iBestValue = %d", iBestValue);
#endif
	}

	return false;
}

// this function has been completely rewritten for K-Mod
bool CvUnitAI::AI_nukeRange(int iRange)
{
	PROFILE_FUNC();


	// int iThresholdValue = 60 + std::max(0, 3 * getUnitInfo().getProductionCost());
	// if (!GET_PLAYER(getOwnerINLINE()).AI_getAnyPlotDanger(plot(), DANGER_RANGE))
	// 	iThresholdValue = iThresholdValue * 3/2;

	// MOD - START - Better Nukes
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	const CvTeamAI& kTeam = GET_TEAM(kOwner.getTeam());

	int iWarRating = kTeam.AI_getWarSuccessRating();
	bool bDanger = kOwner.AI_getAnyPlotDanger(plot(), 2);
	bool bAggresive = kOwner.AI_isDoStrategy(AI_STRATEGY_CRUSH | AI_STRATEGY_DAGGER | AI_STRATEGY_FINAL_WAR) || 
				      kOwner.AI_isDoVictoryStrategy(AI_VICTORY_CONQUEST4 | AI_VICTORY_DOMINATION4);
	int iNuclearWinterLevel = GC.getGameINLINE().getNuclearWinterLevel();
	int iWillingnessToFireNukePercent = GC.getCachedINT(GD_AI_WILLINGNESS_TO_FIRE_NUKE_PERCENT);

	int iThresholdValue = std::max(0, 10 * getUnitInfo().getProductionCost());
	iThresholdValue += bDanger || bAggresive ? 0 : 1000;
	iThresholdValue += iNuclearWinterLevel * 100;
	iThresholdValue *= 120 + std::max(-100, iWarRating * 3);
	iThresholdValue /= 120;

#ifdef BETTER_NUKES_LOGS
	logBBAI("      ======================================");
	logBBAI("      Finding suitable target for tactical nuclear strike...");
	logBBAI("      iWarRating = %d, bDanger = %d, bAggresive = %d, iNuclearWinterLevel = %d, iThresholdValue = %d",
				   iWarRating, (int)bDanger, (int)bAggresive, iNuclearWinterLevel, iThresholdValue);
	logBBAI("      ======================================");
#endif
	// MOD - END - Better Nukes

	CvPlot* pTargetPlot = 0;
	int iNukeValue = AI_nukeValue(plot(), iRange, pTargetPlot);
	iNukeValue = iNukeValue * iWillingnessToFireNukePercent / 100;

	if (iNukeValue > iThresholdValue)
	{
#ifdef BETTER_NUKES_LOGS
		logBBAI("      Tactical nuclear target accepted! iNukeValue = %d, X = %d, Y = %d", iNukeValue, pTargetPlot->getX_INLINE(), pTargetPlot->getY_INLINE());
#endif

		FAssert(pTargetPlot && canNukeAt(plot(), pTargetPlot->getX_INLINE(), pTargetPlot->getY_INLINE()));
		getGroup()->pushMission(MISSION_NUKE, pTargetPlot->getX_INLINE(), pTargetPlot->getY_INLINE());
		return true;
	}
	else
	{
#ifdef BETTER_NUKES_LOGS
		logBBAI("      No suitable targets for tactical nuclear strike! iBestValue = %d", iNukeValue);
#endif
	}

	return false;
}

#if 0 // old code disabled by K-Mod
bool CvUnitAI::AI_nukeRange(int iRange)
{
	CvPlot* pBestPlot = NULL;
	int iBestValue = 0;
	for (int iDX = -(iRange); iDX <= iRange; iDX++)
	{
		for (int iDY = -(iRange); iDY <= iRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			
			if (pLoopPlot != NULL)
			{
				if (canNukeAt(plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
				{
					int iValue = -99;
					
					for (int iDX2 = -(nukeRange()); iDX2 <= nukeRange(); iDX2++)
					{
						for (int iDY2 = -(nukeRange()); iDY2 <= nukeRange(); iDY2++)
						{
							CvPlot* pLoopPlot2 = plotXY(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), iDX2, iDY2);

							if (pLoopPlot2 != NULL)
							{
								int iEnemyCount = 0;
								int iTeamCount = 0;
								int iNeutralCount = 0;
								int iDamagedEnemyCount = 0;
								
								CLLNode<IDInfo>* pUnitNode;
								CvUnit* pLoopUnit;
								pUnitNode = pLoopPlot2->headUnitNode();
								while (pUnitNode != NULL)
								{
									pLoopUnit = ::getUnit(pUnitNode->m_data);
									pUnitNode = pLoopPlot2->nextUnitNode(pUnitNode);
									
									if (!pLoopUnit->isNukeImmune())
									{
										if (pLoopUnit->getTeam() == getTeam())
										{
											iTeamCount++;
										}
										else if (!pLoopUnit->isInvisible(getTeam(), false))
										{
											if (isEnemy(pLoopUnit->getTeam()))
											{
												iEnemyCount++;
												if (pLoopUnit->getDamage() * 2 > pLoopUnit->maxHitPoints())
												{
													iDamagedEnemyCount++;
												}
											}
											else
											{
												iNeutralCount++;
											}
										}
									}
								}
								
								//iValue += (iEnemyCount + iDamagedEnemyCount) * (pLoopPlot2->isWater() ? 25 : 12);
								iValue += (iEnemyCount + std::min(0, iEnemyCount/2-iDamagedEnemyCount)) * (pLoopPlot2->isWater() ? 25 : 12); // K-Mod
								iValue -= iTeamCount * 15;
								iValue -= iNeutralCount * 20;
								
								
								int iMultiplier = 1;
								if (pLoopPlot2->getTeam() == getTeam())
								{
									iMultiplier = -2;
								}
								else if (isEnemy(pLoopPlot2->getTeam()))
								{
									iMultiplier = 1;
								}
								else if (!pLoopPlot2->isOwned())
								{
									iMultiplier = 0;
								}
								else
								{
									iMultiplier = -10;
								}
								
								if (pLoopPlot2->getImprovementType() != NO_IMPROVEMENT)
								{
									iValue += iMultiplier * 10;
								}

								/********************************************************************************/
								/* 	BETTER_BTS_AI_MOD						7/31/08				jdog5000	*/
								/* 																			*/
								/* 	Bugfix																	*/
								/********************************************************************************/
								// This could also have been considered a minor AI cheat
								//if (pLoopPlot2->getBonusType() != NO_BONUS)
								if (pLoopPlot2->getNonObsoleteBonusType(getTeam()) != NO_BONUS)
								{
									iValue += iMultiplier * 20;
								}
								/********************************************************************************/
								/* 	BETTER_BTS_AI_MOD						END								*/
								/********************************************************************************/
								
								if (pLoopPlot2->isCity())
								{
									iValue += std::max(0, iMultiplier * (-20 + 15 * pLoopPlot2->getPlotCity()->getPopulation()));
								}
							}
						}
					}
					
					if (iValue > iBestValue)
					{
						iBestValue = iValue;
						pBestPlot = pLoopPlot;
					}
				}
			}
		}
	}
	
	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_NUKE, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}
	
	return false;
}
#endif // end old AI_nukeRnage code.

// K-Mod. Get the best trade mission value.
// Note. The iThreshold parameter is only there to improve efficiency.
int CvUnitAI::AI_tradeMissionValue(CvPlot*& pBestPlot, int iThreshold)
{
	pBestPlot = NULL;

	int iBestValue = 0;
	int iBestPathTurns = INT_MAX;
	int iLoop;

	if (getUnitInfo().getBaseTrade() <= 0 && getUnitInfo().getTradeMultiplier() <= 0)
		return 0;

	for (int iI = 0; iI < MAX_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).isAlive())
		{
			for (CvCity* pLoopCity = GET_PLAYER((PlayerTypes)iI).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER((PlayerTypes)iI).nextCity(&iLoop))
			{
				if (AI_plotValid(pLoopCity->plot()) && !pLoopCity->plot()->isVisibleEnemyUnit(this))
				{
					int iValue = getTradeGold(pLoopCity->plot());
					int iPathTurns;

					if (iValue >= iThreshold && canTrade(pLoopCity->plot()))
					{
						if (generatePath(pLoopCity->plot(), MOVE_NO_ENEMY_TERRITORY, true, &iPathTurns))
						{
							if (iValue / (4 + iPathTurns) > iBestValue / (4 + iBestPathTurns))
							{
								iBestValue = iValue;
								iBestPathTurns = iPathTurns;
								pBestPlot = getPathEndTurnPlot();
								iThreshold = std::max(iThreshold, iBestValue * 4 / (4 + iBestPathTurns));
							}
						}
					}
				}
			}
		}
	}

	return iBestValue;
}

// K-Mod. Move to destination for a trade mission. (pTradePlot is either the target city, or the end-turn plot.)
bool CvUnitAI::AI_doTradeMission(CvPlot* pTradePlot)
{
	if (pTradePlot != NULL)
	{
		if (atPlot(pTradePlot))
		{
			FAssert(canTrade(pTradePlot));
			if (canTrade(pTradePlot))
			{
				getGroup()->pushMission(MISSION_TRADE);
				return true;
			}
		}
		else
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pTradePlot->getX_INLINE(), pTradePlot->getY_INLINE(), MOVE_NO_ENEMY_TERRITORY, false, false, MISSIONAI_TRADE);
			return true;
		}
	}

	return false;
}

// find the best place to do create a great work (culture bomb)
int CvUnitAI::AI_greatWorkValue(CvPlot*& pBestPlot, int iThreshold)
{
	pBestPlot = NULL;

	int iBestValue = 0;
	int iBestPathTurns = INT_MAX;
	int iLoop;

	if (getUnitInfo().getGreatWorkCulture() == 0)
		return 0;

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	for (CvCity* pLoopCity = kOwner.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kOwner.nextCity(&iLoop))
	{
		if (AI_plotValid(pLoopCity->plot()) && !pLoopCity->plot()->isVisibleEnemyUnit(this))
		{
			int iValue = getGreatWorkCulture(pLoopCity->plot()) * kOwner.AI_commerceWeight(COMMERCE_CULTURE, pLoopCity) / 100;
			// commerceWeight takes into account culture pressure and cultural victory strategy.
			// However, it is intended to be used for evaluating steady culture rates rather than bursts.
			// Therefore the culture-pressure side of it is probably under-rated, and the cultural
			// victory part is based on current culture rather than turns to legendary.
			// Also, it doesn't take into account the possibility of flipping enemy cities.
			// ... But it's a good start.
			int iPathTurns;

			if (iValue >= iThreshold && canGreatWork(pLoopCity->plot()))
			{
				if (generatePath(pLoopCity->plot(), MOVE_NO_ENEMY_TERRITORY, true, &iPathTurns))
				{
					if (iValue / (4 + iPathTurns) > iBestValue / (4 + iBestPathTurns))
					{
						iBestValue = iValue;
						iBestPathTurns = iPathTurns;
						pBestPlot = getPathEndTurnPlot();
						iThreshold = std::max(iThreshold, iBestValue * 4 / (4 + iBestPathTurns));
					}
				}
			}
		}
	}

	return iBestValue;
}

// create great work if we're at pCulturePlot, otherwise just move towards pCulturePlot.
bool CvUnitAI::AI_doGreatWork(CvPlot* pCulturePlot)
{
	if (pCulturePlot != NULL)
	{
		if (atPlot(pCulturePlot))
		{
			FAssert(canGreatWork(pCulturePlot));
			if (canGreatWork(pCulturePlot))
			{
				getGroup()->pushMission(MISSION_GREAT_WORK);
				return true;
			}
		}
		else
		{
			getGroup()->pushMission(MISSION_MOVE_TO, pCulturePlot->getX_INLINE(), pCulturePlot->getY_INLINE(), MOVE_NO_ENEMY_TERRITORY, false, false, MISSIONAI_GREAT_WORK);
			return true;
		}
	}

	return false;
}

// K-Mod end

bool CvUnitAI::AI_infiltrate()
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	CvPlot* pBestPlot;

	int iPathTurns;
	int iValue;
	int iBestValue;
	int iLoop;
	int iI;

	iBestValue = 0;
	pBestPlot = NULL;
	
	if (canInfiltrate(plot()))
	{
		getGroup()->pushMission(MISSION_INFILTRATE);
		return true;
	}
	
	for (iI = 0; iI < MAX_PLAYERS; iI++)
	{
		if ((GET_PLAYER((PlayerTypes)iI).isAlive()) && GET_PLAYER((PlayerTypes)iI).getTeam() != getTeam())
		{
			for (pLoopCity = GET_PLAYER((PlayerTypes)iI).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER((PlayerTypes)iI).nextCity(&iLoop))
			{
				if (canInfiltrate(pLoopCity->plot()))
				{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      02/22/10                                jdog5000      */
/*                                                                                              */
/* Unit AI, Efficiency                                                                          */
/************************************************************************************************/
					// BBAI efficiency: check area for land units before generating path
					if( (getDomainType() == DOMAIN_LAND) && (pLoopCity->area() != area()) && !(getGroup()->canMoveAllTerrain()) )
					{
						continue;
					}

					iValue = getEspionagePoints(pLoopCity->plot());
					
					if (iValue > iBestValue)
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
					{
						if (generatePath(pLoopCity->plot(), 0, true, &iPathTurns))
						{
							FAssert(iPathTurns > 0);
							
							if (getPathFinder().GetFinalMoves() == 0)
							{
								iPathTurns++;
							}

							iValue /= 1 + iPathTurns;

							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = pLoopCity->plot();
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL))
	{
		if (atPlot(pBestPlot))
		{
			getGroup()->pushMission(MISSION_INFILTRATE);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
			//getGroup()->pushMission(MISSION_INFILTRATE, -1, -1, 0, (getGroup()->getLengthMissionQueue() > 0));
			getGroup()->pushMission(MISSION_INFILTRATE, -1, -1, 0, true); // K-Mod
			return true;
		}
	}

	return false;
}

bool CvUnitAI::AI_reconSpy(int iRange)
{
	PROFILE_FUNC();
	CvPlot* pLoopPlot;
	int iX, iY;
	
	CvPlot* pBestPlot = NULL;
	CvPlot* pBestTargetPlot = NULL;
	int iBestValue = 0;
	
	int iSearchRange = AI_searchRange(iRange);

	for (iX = -iSearchRange; iX <= iSearchRange; iX++)
	{
		for (iY = -iSearchRange; iY <= iSearchRange; iY++)
		{
			pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iX, iY);
			int iDistance = stepDistance(0, 0, iX, iY);
			if ((iDistance > 0) && (pLoopPlot != NULL) && AI_plotValid(pLoopPlot))
			{
				int iValue = 0;
				if (pLoopPlot->getPlotCity() != NULL)
				{
					iValue += GC.getGameINLINE().getSorenRandNum(2400, "AI Spy Scout City"); // was 4000
				}
				
				if (pLoopPlot->getBonusType(getTeam()) != NO_BONUS)
				{
					iValue += GC.getGameINLINE().getSorenRandNum(800, "AI Spy Recon Bonus"); // was 1000
				}
				
				for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
				{
					CvPlot* pAdjacentPlot = plotDirection(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), ((DirectionTypes)iI));

					if (pAdjacentPlot != NULL)
					{
						if (!pAdjacentPlot->isRevealed(getTeam(), false))
						{
							iValue += 500;
						}
						else if (!pAdjacentPlot->isVisible(getTeam(), false))
						{
							iValue += 200;
						}
					}
				}
				// K-Mod
				if (pLoopPlot->getTeam() == getTeam())
					iValue /= 4;
				else if (isPotentialEnemy(pLoopPlot->getTeam(), pLoopPlot))
					iValue *= 2;
				// K-Mod end


				if (iValue > 0)
				{
					int iPathTurns;
					if (generatePath(pLoopPlot, 0, true, &iPathTurns, iRange))
					{
						if (iPathTurns <= iRange)
						{
							// don't give each and every plot in range a value before generating the patch (performance hit)
							iValue += GC.getGameINLINE().getSorenRandNum(250, "AI Spy Scout Best Plot");

							iValue *= iDistance;

							/* Can no longer perform missions after having moved
							if (getPathLastNode()->m_iData2 == 1)
							{
								if (getPathLastNode()->m_iData1 > 0)
								{
									//Prefer to move and have movement remaining to perform a kill action.
									iValue *= 2;
								}
							} */

							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestTargetPlot = getPathEndTurnPlot();
								pBestPlot = pLoopPlot;
							}
						}
					}
				}
			}
		}
	}
	
	if ((pBestPlot != NULL) && (pBestTargetPlot != NULL))
	{
		if (atPlot(pBestTargetPlot))
		{
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}
		else
		{
			/* original bts code
			getGroup()->pushMission(MISSION_MOVE_TO, pBestTargetPlot->getX_INLINE(), pBestTargetPlot->getY_INLINE());
			getGroup()->pushMission(MISSION_SKIP); */
			// K-Mod. (skip turn after each step of a recon mission? strange)
			getGroup()->pushMission(MISSION_MOVE_TO, pBestTargetPlot->getX_INLINE(), pBestTargetPlot->getY_INLINE(), 0, false, false, MISSIONAI_RECON_SPY, pBestPlot);
			// K-Mod end
			return true;
		}
	}

	return false;
}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      10/25/09                               jdog5000        */
/*                                                                                               */
/* Espionage AI                                                                                  */
/************************************************************************************************/
/// \brief Spy decision on whether to cause revolt in besieged city
///
/// Have spy breakdown city defenses if we have troops in position to capture city this turn.
bool CvUnitAI::AI_revoltCitySpy()
{
	PROFILE_FUNC();

	CvCity* pCity = plot()->getPlotCity();

	FAssert(pCity != NULL);

	if( pCity == NULL )
	{
		return false;
	}

	if( !(GET_TEAM(getTeam()).isAtWar(pCity->getTeam())) )
	{
		return false;
	}

	if( pCity->isDisorder() )
	{
		return false;
	}

	// K-Mod
	if (100 * (GC.getMAX_CITY_DEFENSE_DAMAGE() - pCity->getDefenseDamage())/std::max(1, GC.getMAX_CITY_DEFENSE_DAMAGE()) < 15)
		return false;
	// K-Mod end

	/* original BBAI code
	int iOurPower = GET_PLAYER(getOwnerINLINE()).AI_getOurPlotStrength(plot(),1,false,true);
	int iEnemyDefensePower = GET_PLAYER(getOwnerINLINE()).AI_getEnemyPlotStrength(plot(),0,true,false);
	int iEnemyPostPower = GET_PLAYER(getOwnerINLINE()).AI_getEnemyPlotStrength(plot(),0,false,false);

	if( iOurPower > 2*iEnemyDefensePower )
	{
		return false;
	}

	if( iOurPower < iEnemyPostPower )
	{
		return false;
	}

	if( 10*iEnemyDefensePower < 11*iEnemyPostPower )
	{
		return false;
	} */ // Disabled by K-Mod. The power comparisons are done in AI_spyMove().

	for (int iMission = 0; iMission < GC.getNumEspionageMissionInfos(); ++iMission)
	{
		CvEspionageMissionInfo& kMissionInfo = GC.getEspionageMissionInfo((EspionageMissionTypes)iMission);
		if ((kMissionInfo.getCityRevoltCounter() > 0) || (kMissionInfo.getPlayerAnarchyCounter() > 0))
		{
			/* if (!GET_PLAYER(getOwnerINLINE()).canDoEspionageMission((EspionageMissionTypes)iMission, pCity->getOwnerINLINE(), pCity->plot(), -1, this))
			{
				continue;
			}
			
			if (!espionage((EspionageMissionTypes)iMission, -1))
			{
				continue;
			}

			return true; */
			// K-Mod
			if (GET_PLAYER(getOwnerINLINE()).canDoEspionageMission((EspionageMissionTypes)iMission, pCity->getOwnerINLINE(), pCity->plot(), -1, this))
			{
				if (gUnitLogLevel > 2) logBBAI("      %S uses city revolt at %S.", GET_PLAYER(getOwnerINLINE()).getCivilizationDescription(0), pCity->getName().GetCString());
				getGroup()->pushMission(MISSION_ESPIONAGE, iMission);
				return true;
			}
			// K-Mod end
		}
	}

	return false;
}

// MOD - START - RI - Epidemic Siege Espionage
/// Have spy poison the water of a city we are about to assault, so an epidemic weakens its garrison.
/// Valued by CvPlayerAI::AI_espionageVal; only fires when that value exceeds the mission cost.
bool CvUnitAI::AI_epidemicCitySpy()
{
	PROFILE_FUNC();

	CvCity* pCity = plot()->getPlotCity();

	if (pCity == NULL || !GET_TEAM(getTeam()).isAtWar(pCity->getTeam()))
	{
		return false;
	}

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());

	for (int iMission = 0; iMission < GC.getNumEspionageMissionInfos(); ++iMission)
	{
		if (GC.getEspionageMissionInfo((EspionageMissionTypes)iMission).getCityPoisonWaterCounter() > 0)
		{
			if (kOwner.canDoEspionageMission((EspionageMissionTypes)iMission, pCity->getOwnerINLINE(), plot(), -1, this))
			{
				int iCost = kOwner.getEspionageMissionCost((EspionageMissionTypes)iMission, pCity->getOwnerINLINE(), plot(), -1, this);
				if (kOwner.AI_espionageVal(pCity->getOwnerINLINE(), (EspionageMissionTypes)iMission, plot(), -1) > iCost)
				{
					getGroup()->pushMission(MISSION_ESPIONAGE, iMission);
					return true;
				}
			}
		}
	}

	return false;
}
// MOD - END - RI - Epidemic Siege Espionage

// K-Mod, I've moved the pathfinding check out of this function.
//int CvUnitAI::AI_getEspionageTargetValue(CvPlot* pPlot, int iMaxPath)
int CvUnitAI::AI_getEspionageTargetValue(CvPlot* pPlot)
{
	PROFILE_FUNC();

	CvTeamAI& kTeam = GET_TEAM(getTeam());
	int iValue = 0;

	if (pPlot->isOwned() && pPlot->getTeam() != getTeam() && !GET_TEAM(getTeam()).isVassal(pPlot->getTeam()))
	{
		if (AI_plotValid(pPlot))
		{
			CvCity* pCity = pPlot->getPlotCity();
			if (pCity != NULL)
			{
				iValue += pCity->getPopulation();
				iValue += pCity->plot()->calculateCulturePercent(getOwnerINLINE())/8;

				int iRand = GC.getGame().getSorenRandNum(6, "AI spy choose city");
				iValue += iRand * iRand;

				if( area()->getTargetCity(getOwnerINLINE()) == pCity )
				{
					iValue += 30;
				}

				if( GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pPlot, MISSIONAI_ASSAULT, getGroup()) > 0 )
				{
					iValue += 30;
				}
				// K-Mod. Dilute the effect of population, and take cost modifiers into account.
				iValue += 10;
				iValue *= 100;
				iValue /= GET_PLAYER(getOwnerINLINE()).getEspionageMissionCostModifier(NO_ESPIONAGEMISSION, pCity->getOwner(), pPlot);
				// K-Mod end.
			}
			else
			{
				BonusTypes eBonus = pPlot->getNonObsoleteBonusType(getTeam(), true);
				if (eBonus != NO_BONUS)
				{
					iValue += GET_PLAYER(pPlot->getOwnerINLINE()).AI_baseBonusVal(eBonus) - 10;
				}
			}
			/* original bts code (moved out of this function)
			int iPathTurns;
			if (generatePath(pPlot, 0, true, &iPathTurns))
			{
				if (iPathTurns <= iMaxPath)
				{
					if (kTeam.AI_getWarPlan(pPlot->getTeam()) == NO_WARPLAN)
					{
						iValue *= 1;
					}
					else if (kTeam.AI_isSneakAttackPreparing(pPlot->getTeam()))
					{
						iValue *= (pPlot->isCity()) ? 15 : 10;						
					}
					else
					{
						iValue *= 3;
					}

					iValue *= 3;
					iValue /= (3 + GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pPlot, MISSIONAI_ATTACK_SPY, getGroup()));
				}
			} */
		}
	}

	return iValue;
}

// heavily edited for K-Mod
bool CvUnitAI::AI_cityOffenseSpy(int iMaxPath, CvCity* pSkipCity)
{
	PROFILE_FUNC();

	int iBestValue = 0;
	CvPlot* pBestPlot = NULL;
	CvPlot* pEndTurnPlot = NULL;

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	const CvTeamAI& kTeam = GET_TEAM(getTeam());

	const int iEra = kOwner.getCurrentEra();
	int iBaselinePoints = 50 * iEra * (iEra+1); // cf the "big espionage" minimum value.
	int iAverageUnspentPoints;
	{
		int iTeamCount = 0;
		int iTotalUnspentPoints = 0;
		for (int iI = 0; iI < MAX_CIV_TEAMS; iI++)
		{
			const CvTeam& kLoopTeam = GET_TEAM((TeamTypes)iI);
			if (iI != getTeam() && kLoopTeam.isAlive() && !kTeam.isVassal((TeamTypes)iI))
			{
				iTotalUnspentPoints += kTeam.getEspionagePointsAgainstTeam((TeamTypes)iI);
				iTeamCount++;
			}
		}
		iAverageUnspentPoints = iTotalUnspentPoints /= std::max(1, iTeamCount);
	}


	for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; ++iPlayer)
	{
		CvPlayer& kLoopPlayer = GET_PLAYER((PlayerTypes)iPlayer);
		if (kLoopPlayer.isAlive() && kLoopPlayer.getTeam() != getTeam() && !GET_TEAM(getTeam()).isVassal(kLoopPlayer.getTeam()))
		{
			int iTeamWeight = 1000;
			iTeamWeight *= kTeam.getEspionagePointsAgainstTeam(kLoopPlayer.getTeam());
			iTeamWeight /= std::max(1, iAverageUnspentPoints+iBaselinePoints);

			iTeamWeight *= 400 - kTeam.AI_getAttitudeWeight(kLoopPlayer.getTeam());
			iTeamWeight /= 500;

			iTeamWeight *= kTeam.AI_getWarPlan(kLoopPlayer.getTeam()) != NO_WARPLAN ? 2 : 1;
			iTeamWeight *= kTeam.AI_isSneakAttackPreparing(kLoopPlayer.getTeam()) ? 2 : 1;

			iTeamWeight *= kOwner.AI_isMaliciousEspionageTarget((PlayerTypes)iPlayer) ? 3 : 2;
			iTeamWeight /= 2;

			if (iTeamWeight < 200 && GC.getGame().getSorenRandNum(10, "AI team target saving throw") != 0)
			{
				// low weight. Probably friendly attitude and below average points.
				// don't target this team.
				continue;
			}

			int iLoop;
			for (CvCity* pLoopCity = kLoopPlayer.firstCity(&iLoop); NULL != pLoopCity; pLoopCity = kLoopPlayer.nextCity(&iLoop))
			{
				if (pLoopCity == pSkipCity || !kOwner.AI_deduceCitySite(pLoopCity))
				{
					continue;
				}

				if (pLoopCity->area() == area() || canMoveAllTerrain())
				{
					CvPlot* pLoopPlot = pLoopCity->plot();
					if (AI_plotValid(pLoopPlot))
					{
						int iPathTurns;
						if (generatePath(pLoopPlot, 0, true, &iPathTurns, iMaxPath) && iPathTurns <= iMaxPath)
						{
							int iValue = AI_getEspionageTargetValue(pLoopPlot);

							iValue *= 5;
							iValue /= (5 + GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_ATTACK_SPY, getGroup()));
							iValue *= iTeamWeight;
							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = pLoopPlot;
								pEndTurnPlot = getPathEndTurnPlot();
							}
						}
					}
				}
			}
		}
	}
	
	if (pBestPlot != NULL)
	{
		if (atPlot(pBestPlot))
		{
			getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_ATTACK_SPY);
		}
		else
		{
			FAssert(pEndTurnPlot != NULL);
			getGroup()->pushMission(MISSION_MOVE_TO, pEndTurnPlot->getX(), pEndTurnPlot->getY(), 0, false, false, MISSIONAI_ATTACK_SPY, pBestPlot);
		}
		return true;
	}
	
	return false;
}

bool CvUnitAI::AI_bonusOffenseSpy(int iRange)
{
	PROFILE_FUNC();

	CvPlot* pBestPlot = NULL;
	CvPlot* pEndTurnPlot = NULL;

	int iBestValue = 10;

	int iSearchRange = AI_searchRange(iRange);

	for (int iX = -iSearchRange; iX <= iSearchRange; iX++)
	{
		for (int iY = -iSearchRange; iY <= iSearchRange; iY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iX, iY);

			if (NULL != pLoopPlot && pLoopPlot->getNonObsoleteBonusType(getTeam(), true) != NO_BONUS)
			{
				if( pLoopPlot->isOwned() && pLoopPlot->getTeam() != getTeam() )
				{
					/* original code
					// Only move to plots where we will run missions
					if (GET_PLAYER(getOwnerINLINE()).AI_getAttitudeWeight(pLoopPlot->getOwner()) < (GC.getGameINLINE().isOption(GAMEOPTION_AGGRESSIVE_AI) ? 51 : 1)
						|| GET_TEAM(getTeam()).AI_getWarPlan(pLoopPlot->getTeam()) != NO_WARPLAN )
					{
						int iValue = AI_getEspionageTargetValue(pLoopPlot, iRange);
						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestPlot = pLoopPlot;								
						}
					}*/

					// K-Mod. I think this is only worthwhile when at war...
					//if (kOwner.AI_isMaliciousEspionageTarget(pLoopPlot->getOwner()))
					if (GET_TEAM(getTeam()).isAtWar(pLoopPlot->getTeam()))
					{
						int iPathTurns;
						if (generatePath(pLoopPlot, 0, true, &iPathTurns, iRange) && iPathTurns <= iRange)
						{
							int iValue = AI_getEspionageTargetValue(pLoopPlot);
							//iValue *= GET_TEAM(getTeam()).AI_getWarPlan(pLoopPlot->getTeam()) != NO_WARPLAN ? 3: 1;
							//iValue *= GET_TEAM(getTeam()).AI_isSneakAttackPreparing(pLoopPlot->getTeam()) ? 2 : 1;

							iValue *= 4;
							iValue /= (4 + GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_ATTACK_SPY, getGroup()));
							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								pBestPlot = pLoopPlot;
								pEndTurnPlot = getPathEndTurnPlot();
							}
						}

					}
					// K-Mod end
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		if (atPlot(pBestPlot))
		{	
			getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_ATTACK_SPY);
			return true;
		}
		else
		{
			/* original code
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_ATTACK_SPY);			
			getGroup()->pushMission(MISSION_SKIP, -1, -1, 0, false, false, MISSIONAI_ATTACK_SPY); */
			// K-Mod
			FAssert(pEndTurnPlot != NULL);
			getGroup()->pushMission(MISSION_MOVE_TO, pEndTurnPlot->getX(), pEndTurnPlot->getY(), 0, false, false, MISSIONAI_ATTACK_SPY, pBestPlot);
			// K-Mod end
			return true;
		}
	}

	return false;
}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

//Returns true if the spy performs espionage.
bool CvUnitAI::AI_espionageSpy()
{
	PROFILE_FUNC();

	if (!canEspionage(plot()))
	{
		return false;
	}
	
	EspionageMissionTypes eBestMission = NO_ESPIONAGEMISSION;
	CvPlot* pTargetPlot = NULL;
	PlayerTypes eTargetPlayer = NO_PLAYER;
	int iExtraData = -1;
	
	//eBestMission = GET_PLAYER(getOwnerINLINE()).AI_bestPlotEspionage(plot(), eTargetPlayer, pTargetPlot, iExtraData);
	eBestMission = AI_bestPlotEspionage(eTargetPlayer, pTargetPlot, iExtraData);
	if (NO_ESPIONAGEMISSION == eBestMission)
	{
		return false;
	}

	if (!GET_PLAYER(getOwnerINLINE()).canDoEspionageMission(eBestMission, eTargetPlayer, pTargetPlot, iExtraData, this))
	{
		return false;
	}
	
	/* original bts code
	if (!espionage(eBestMission, iExtraData))
	{
		return false;
	} */
	// K-Mod
	getGroup()->pushMission(MISSION_ESPIONAGE, eBestMission, iExtraData);
	
	return true;
}

// K-Mod edition. (This use to be a CvPlayerAI:: function.)
EspionageMissionTypes CvUnitAI::AI_bestPlotEspionage(PlayerTypes& eTargetPlayer, CvPlot*& pPlot, int& iData) const
{
	PROFILE_FUNC();

	CvPlot* pSpyPlot = plot();
	const CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());
	bool bBigEspionage = kPlayer.AI_isDoStrategy(AI_STRATEGY_BIG_ESPIONAGE);

	FAssert(pSpyPlot != NULL);

	int iSpyValue = 3*kPlayer.getProductionNeeded(getUnitType()) + 60;
	if (kPlayer.getCapitalCity() != NULL)
	{
		iSpyValue += stepDistance(getX(), getY(), kPlayer.getCapitalCity()->getX(), kPlayer.getCapitalCity()->getY()) / 2;
	}
	
	pPlot = NULL;
	iData = -1;

	EspionageMissionTypes eBestMission = NO_ESPIONAGEMISSION;
	int iBestValue = 0;

	int iEspionageRate = kPlayer.getCommerceRate(COMMERCE_ESPIONAGE);
	
	if (pSpyPlot->isOwned())
	{
		TeamTypes eTargetTeam = pSpyPlot->getTeam();

		if (eTargetTeam != getTeam())
		{
			int iEspPoints = GET_TEAM(getTeam()).getEspionagePointsAgainstTeam(eTargetTeam);

			// estimate risk cost of losing the spy while trying to escape
			int iBaseIntercept = 0;
			{
				int iTargetTotal = GET_TEAM(eTargetTeam).getEspionagePointsEver();
				int iOurTotal = GET_TEAM(getTeam()).getEspionagePointsEver();
				iBaseIntercept += (GC.getCachedINT(GD_ESPIONAGE_INTERCEPT_SPENDING_MAX) * iTargetTotal) / std::max(1, iTargetTotal + iOurTotal);

				if (GET_TEAM(eTargetTeam).getCounterespionageModAgainstTeam(getTeam()) > 0)
					iBaseIntercept += GC.getCachedINT(GD_ESPIONAGE_INTERCEPT_COUNTERESPIONAGE_MISSION);
			}
			int iEscapeCost = 2*iSpyValue * iBaseIntercept * (100+GC.getCachedINT(GD_ESPIONAGE_SPY_MISSION_ESCAPE_MOD)) / 10000;

			// One espionage mission loop to rule them all.
			for (int iMission = 0; iMission < GC.getNumEspionageMissionInfos(); ++iMission)
			{
				CvEspionageMissionInfo& kMissionInfo = GC.getEspionageMissionInfo((EspionageMissionTypes)iMission);
				int iTestData = 1;
				if (kMissionInfo.getBuyTechCostFactor() > 0)
				{
					iTestData = GC.getNumTechInfos();
				}
				else if (kMissionInfo.getDestroyProjectCostFactor() > 0)
				{
					iTestData = GC.getNumProjectInfos();
				}
				else if (kMissionInfo.getDestroyBuildingCostFactor() > 0)
				{
					iTestData = GC.getNumBuildingInfos();
				}

				// estimate the risk cost of losing the spy.
				int iOverhead = iEscapeCost + iSpyValue * iBaseIntercept * (100 + kMissionInfo.getDifficultyMod()) / 10000;

				for (iTestData-- ; iTestData >= 0; iTestData--)
				{
					int iCost = kPlayer.getEspionageMissionCost((EspionageMissionTypes)iMission, pSpyPlot->getOwner(), pSpyPlot, iTestData, this);
					if (iCost < 0 || (iCost <= iEspPoints && !kPlayer.canDoEspionageMission((EspionageMissionTypes)iMission, pSpyPlot->getOwnerINLINE(), pSpyPlot, iTestData, this)))
						continue; // we can't do the mission, and cost is not the limiting factor.

					int iValue = kPlayer.AI_espionageVal(pSpyPlot->getOwner(), (EspionageMissionTypes)iMission, pSpyPlot, iTestData);
					iValue *= 80 + GC.getGameINLINE().getSorenRandNum(60, "AI best espionage mission");
					iValue /= 100;
					iValue -= iOverhead;
					iValue -= iCost * (bBigEspionage ? 2 : 1) * iCost / std::max(1, iCost + GET_TEAM(getTeam()).getEspionagePointsAgainstTeam(eTargetTeam));

					// If we can't do the mission yet, don't completely give up. It might be worth saving points for.
					if (!kPlayer.canDoEspionageMission((EspionageMissionTypes)iMission, pSpyPlot->getOwner(), pSpyPlot, iTestData, this))
					{
						// Is cost is the reason we can't do the mission?
						if (GET_TEAM(getTeam()).isHasTech((TechTypes)kMissionInfo.getTechPrereq()))
						{
							FAssert(iCost > iEspPoints); // (see condition at the top of the loop)
							// Scale the mission value based on how long we think it will take to get the points.

							int iTurns = (iCost - iEspPoints) / std::max(1, iEspionageRate);
							iTurns *= bBigEspionage? 1 : 2;
							// The number of turns is approximated (poorly) by assuming our entire esp rate is targeting eTargetTeam.
							iValue *= 3;
							iValue /= iTurns + 3;
							// eg, 1 turn left -> 3/4. 2 turns -> 3/5, 3 turns -> 3/6. Etc.
						}
						else
						{
							// Ok. Now it's time to give up. (Even if we're researching the prereq tech right now - too bad.)
							iValue = 0;
						}
					}

					// Block small missions when using "big espionage", unless the mission is really good value.
					if (bBigEspionage
						&& iValue < 50*kPlayer.getCurrentEra()*(kPlayer.getCurrentEra()+1) // 100, 300, 600, 1000, 1500, ...
						&& iValue < (kPlayer.AI_isDoStrategy(AI_STRATEGY_ESPIONAGE_ECONOMY) ? 4 : 2)*iCost)
					{
						iValue = 0;
					}

					if (iValue > iBestValue)
					{
						iBestValue = iValue;
						eBestMission = (EspionageMissionTypes)iMission;
						eTargetPlayer = pSpyPlot->getOwner();
						pPlot = pSpyPlot;
						iData = iTestData;
					}
				}
			}
			// K-Mod end
		}
	}
	if (gUnitLogLevel > 2 && eBestMission != NO_ESPIONAGEMISSION)
	{
		// The following assert isn't a problem or a bug. I just want to know when it happens, for testing purposes.
		//FAssertMsg(!kPlayer.AI_isDoStrategy(AI_STRATEGY_ESPIONAGE_ECONOMY) || GC.getEspionageMissionInfo(eBestMission).getBuyTechCostFactor() > 0 || GC.getEspionageMissionInfo(eBestMission).getDestroyProjectCostFactor() > 0, "Potentially wasteful AI use of espionage.");
		//
		logBBAI("      %S chooses %S as their best%s espionage mission (value: %d, cost: %d).", GET_PLAYER(getOwnerINLINE()).getCivilizationDescription(0), GC.getEspionageMissionInfo(eBestMission).getText(), bBigEspionage?" (big)":"", iBestValue, kPlayer.getEspionageMissionCost(eBestMission, eTargetPlayer, pPlot, iData, this));
	}

	return eBestMission;
}

bool CvUnitAI::AI_moveToStagingCity()
{
	PROFILE_FUNC();

	CvPlot* pStagingPlot = NULL;
	CvPlot* pEndTurnPlot = NULL;

	int iBestValue = 0;

	int iWarCount = 0;
	TeamTypes eTargetTeam = NO_TEAM;
	CvTeam& kTeam = GET_TEAM(getTeam());
	for (int iI = 0; iI < MAX_TEAMS; iI++)
	{
		if ((iI != getTeam()) && GET_TEAM((TeamTypes)iI).isAlive())
		{
			if (kTeam.AI_isSneakAttackPreparing((TeamTypes)iI))
			{
				eTargetTeam = (TeamTypes)iI;
				iWarCount++;
			}			
		}		
	}

	if (iWarCount > 1)
	{
		eTargetTeam = NO_TEAM;
	}

	int iLoop;
	for (CvCity* pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if ((pLoopCity->area() == area()) && AI_plotValid(pLoopCity->plot()))
		{
			// BBAI TODO: Need some knowledge of whether this is a good city to attack from ... only get that
			// indirectly from threat.
			int iValue = pLoopCity->AI_cityThreat();

			// Have attack stacks in assault areas move to coastal cities for faster loading
			if( (area()->getAreaAIType(getTeam()) == AREAAI_ASSAULT) || (area()->getAreaAIType(getTeam()) == AREAAI_ASSAULT_MASSING) )
			{
				CvArea* pWaterArea = pLoopCity->waterArea();
				if( pWaterArea != NULL && GET_TEAM(getTeam()).AI_isWaterAreaRelevant(pWaterArea) )
				{
					// BBAI TODO:  Need a better way to determine which cities should serve as invasion launch locations

					// Inertia so units don't just chase transports around the map
					iValue = iValue/2;
					if( pLoopCity->area()->getAreaAIType(getTeam()) == AREAAI_ASSAULT )
					{
						// If in assault, transports may be at sea ... tend to stay where they left from
						// to speed reinforcement
						iValue += pLoopCity->plot()->plotCount(PUF_isAvailableUnitAITypeGroupie, UNITAI_ATTACK_CITY, -1, getOwnerINLINE());
					}

					// Attraction to cities which are serving as launch/pickup points
					iValue += 3*pLoopCity->plot()->plotCount(PUF_isUnitAIType, UNITAI_ASSAULT_SEA, -1, getOwnerINLINE());
					iValue += 2*pLoopCity->plot()->plotCount(PUF_isUnitAIType, UNITAI_ESCORT_SEA, -1, getOwnerINLINE());
					iValue += 5*GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopCity->plot(), MISSIONAI_PICKUP);
				}
				else
				{
					iValue = iValue/8;
				}
			}

			if (iValue*200 > iBestValue)
			{
				int iPathTurns;
				if (generatePath(pLoopCity->plot(), MOVE_AVOID_ENEMY_WEIGHT_3, true, &iPathTurns))
				{
					iValue *= 1000;
					iValue /= (5 + iPathTurns);
					if ((pLoopCity->plot() != plot()) && pLoopCity->isVisible(eTargetTeam, false))
					{
						iValue /= 2;
					}

					if (iValue > iBestValue)
					{
						iBestValue = iValue;
						pStagingPlot = pLoopCity->plot();
						pEndTurnPlot = getPathEndTurnPlot();
					}
				}
			}
		}
	}

	if (pStagingPlot != NULL)
	{
		if (atPlot(pStagingPlot))
		{
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}
		else
		{
			//getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
			getGroup()->pushMission(MISSION_MOVE_TO, pEndTurnPlot->getX_INLINE(), pEndTurnPlot->getY_INLINE(), MOVE_AVOID_ENEMY_WEIGHT_3, false, false, MISSIONAI_GROUP, pStagingPlot); // K-Mod
			return true;
		}
	}

	return false;
}

/*
bool CvUnitAI::AI_seaRetreatFromCityDanger()
{
	if (plot()->isCity(true) && GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 2) > 0) //prioritize getting outta there
	{
		if (AI_anyAttack(2, 40))
		{
			return true;
		}

		if (AI_anyAttack(4, 50))
		{
			return true;
		}

		if (AI_retreatToCity())
		{
			return true;
		}

		if (AI_safety())
		{
			return true;
		}
	}
	return false;
}

bool CvUnitAI::AI_airRetreatFromCityDanger()
{
	if (plot()->isCity(true))
	{
		CvCity* pCity = plot()->getPlotCity();
		if (GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(plot(), 2) > 0 || (pCity != NULL && !pCity->AI_isDefended()))
		{
			if (AI_airOffensiveCity())
			{
				return true;
			}

			if (canAirDefend() && AI_airDefensiveCity())
			{
				return true;
			}
		}
	}
	return false;
}

bool CvUnitAI::AI_airAttackDamagedSkip()
{
	if (getDamage() == 0)
	{
		return false;
	}

	bool bSkip = (currHitPoints() * 100 / maxHitPoints() < 40);
	if (!bSkip)
	{
		int iSearchRange = airRange();
		bool bSkiesClear = true;
		for (int iDX = -iSearchRange; iDX <= iSearchRange && bSkiesClear; iDX++)
		{
			for (int iDY = -iSearchRange; iDY <= iSearchRange && bSkiesClear; iDY++)
			{
				CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);	
				if (pLoopPlot != NULL)
				{
					if (bestInterceptor(pLoopPlot) != NULL)
					{
						bSkiesClear = false;
						break;
					}
				}
			}
		}
		bSkip = !bSkiesClear;
	}

	if (bSkip)
	{
		getGroup()->pushMission(MISSION_SKIP);
		return true;
	}

	return false;
}
*/

// Returns true if a mission was pushed or we should wait for another unit to bombard...
bool CvUnitAI::AI_followBombard()
{
	/*CLLNode<IDInfo>* pUnitNode;
	CvUnit* pLoopUnit;
	CvPlot* pAdjacentPlot1;
	CvPlot* pAdjacentPlot2;
	int iI, iJ; */ // K-mod disabled

	if (getGroup()->canBombard(plot())) // f1rpo: check group
	{
		getGroup()->pushMission(MISSION_BOMBARD);
		return true;
	}

	// K-Mod note: I've disabled the following code because it seems like a timewaster with very little benefit.
	// The code checks if we are standing next to a city, and then checks if we have any other readyToMove group
	// next to the same city which can bombard... if so, return true.
	// I suppose the point of the code is to block our units from issuing a follow-attack order if we still have
	// some bombarding to do. -- But in my opinion, such checks, if we want them, should be done by the attack code.
	/* original bts code
	if (getDomainType() == DOMAIN_LAND)
	{
		for (iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
		{
			pAdjacentPlot1 = plotDirection(getX_INLINE(), getY_INLINE(), ((DirectionTypes)iI));

			if (pAdjacentPlot1 != NULL)
			{
				if (pAdjacentPlot1->isCity())
				{
					if (AI_potentialEnemy(pAdjacentPlot1->getTeam(), pAdjacentPlot1))
					{
						for (iJ = 0; iJ < NUM_DIRECTION_TYPES; iJ++)
						{
							pAdjacentPlot2 = plotDirection(pAdjacentPlot1->getX_INLINE(), pAdjacentPlot1->getY_INLINE(), ((DirectionTypes)iJ));

							if (pAdjacentPlot2 != NULL)
							{
								pUnitNode = pAdjacentPlot2->headUnitNode();

								while (pUnitNode != NULL)
								{
									pLoopUnit = ::getUnit(pUnitNode->m_data);
									pUnitNode = pAdjacentPlot2->nextUnitNode(pUnitNode);

									if (pLoopUnit->getOwnerINLINE() == getOwnerINLINE())
									{
										if (pLoopUnit->canBombard(pAdjacentPlot2))
										{
											if (pLoopUnit->isGroupHead())
											{
												if (pLoopUnit->getGroup() != getGroup())
												{
													if (pLoopUnit->getGroup()->readyToMove())
													{
														return true;
													}
												}
											}
										}
									}
								}
							}
						}
					}
				}
			}
		}
	} */

	return false;
}


// Returns true if the unit has found a potential enemy...
bool CvUnitAI::AI_potentialEnemy(TeamTypes eTeam, const CvPlot* pPlot)
{
	PROFILE_FUNC();

	if (getGroup()->AI_isDeclareWar(pPlot))
	{
		return isPotentialEnemy(eTeam, pPlot);
	}
	else
	{
		return isEnemy(eTeam, pPlot);
	}
}


// Returns true if this plot needs some defense...
bool CvUnitAI::AI_defendPlot(CvPlot* pPlot)
{
	CvCity* pCity;

	if (!canDefend(pPlot))
	{
		return false;
	}

	pCity = pPlot->getPlotCity();

	if (pCity != NULL)
	{
		if (pCity->getOwnerINLINE() == getOwnerINLINE())
		{
			if (pCity->AI_isDanger())
			{
				return true;
			}
		}
	}
	else
	{
		if (pPlot->plotCount(PUF_canDefendGroupHead, -1, -1, getOwnerINLINE(), NO_TEAM, PUF_isDomainType, getDomainType()) <= ((atPlot(pPlot)) ? 1 : 0)) // advc.001s
		{
			if (pPlot->plotCount(PUF_cannotDefend, -1, -1, getOwnerINLINE()) > 0)
			{
				return true;
			}

//			if (pPlot->defenseModifier(getTeam(), false) >= 50 && pPlot->isRoute() && pPlot->getTeam() == getTeam())
//			{
//				return true;
//			}
		}
	}

	return false;
}

int CvUnitAI::AI_pillageValue(CvPlot* pPlot, int iBonusValueThreshold)
{
	FAssert(canPillage(pPlot) || canAirBombAt(plot(), pPlot->getX_INLINE(), pPlot->getY_INLINE()) || (getGroup()->getCargo() > 0));

	if (!(pPlot->isOwned()))
	{
		return 0;
	}

	// MOD - START - RI - Prudent Fort Pillage
	// pillage takes the improvement before the route, so the road under a fort must not be the reason to destroy it
	if (getDomainType() != DOMAIN_AIR && AI_isFortWorthHolding(pPlot))
	{
		return 0;
	}
	// MOD - END - RI - Prudent Fort Pillage

	int iValue = 0;

	int iBonusValue = 0;
	// eNonObsoleteBonus = pPlot->getNonObsoleteBonusType(pPlot->getTeam(), true);
	BonusTypes eNonObsoleteBonus = pPlot->isRevealed(getTeam(), false) ? pPlot->getNonObsoleteBonusType(pPlot->getTeam(), true) : NO_BONUS; // K-Mod
	if (eNonObsoleteBonus != NO_BONUS)
	{
		//iBonusValue = (GET_PLAYER(pPlot->getOwnerINLINE()).AI_bonusVal(eNonObsoleteBonus));
		iBonusValue = GET_PLAYER(pPlot->getOwnerINLINE()).AI_bonusVal(eNonObsoleteBonus, 0); // K-Mod
	}
	
	if (iBonusValueThreshold > 0)
	{
		if (eNonObsoleteBonus == NO_BONUS)
		{
			return 0;
		}
		else if (iBonusValue < iBonusValueThreshold)
		{
			return 0;
		}
	}

	if (getDomainType() != DOMAIN_AIR)
	{
		if (pPlot->isRoute())
		{
			iValue++;
			if (eNonObsoleteBonus != NO_BONUS)
			{
				//iValue += iBonusValue * 4;
				iValue += iBonusValue; // K-Mod. (many more iBonusValues will be added again later anyway)
			}

			for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
			{
				//pAdjacentPlot = plotDirection(getX_INLINE(), getY_INLINE(), ((DirectionTypes)iI));
				CvPlot* pAdjacentPlot = plotDirection(pPlot->getX_INLINE(), pPlot->getY_INLINE(), (DirectionTypes)iI); // K-Mod, bugfix

				if (pAdjacentPlot != NULL && pAdjacentPlot->getTeam() == pPlot->getTeam())
				{
					if (pAdjacentPlot->isCity())
					{
						iValue += 10;
					}

					if (!(pAdjacentPlot->isRoute()))
					{
						if (!(pAdjacentPlot->isWater()) && !(pAdjacentPlot->isImpassable()))
						{
							iValue += 2;
						}
					}
				}
			}
		}
	}

	/*if (pPlot->getImprovementDuration() > ((pPlot->isWater()) ? 20 : 5))
	{
		eImprovement = pPlot->getImprovementType();
	}
	else
	{
		eImprovement = pPlot->getRevealedImprovementType(getTeam(), false);
	}*/
	ImprovementTypes eImprovement = pPlot->getImprovementDuration() > 20 ? pPlot->getImprovementType() : pPlot->getRevealedImprovementType(getTeam(), false);

	// MOD - START - RI - Spare Unique Improvements
	// pillage takes the improvement before the route, so a road on this plot must not be the reason to destroy it either
	if (AI_isImprovementWorthSparing(pPlot, eImprovement))
	{
		return 0;
	}
	// MOD - END - RI - Spare Unique Improvements

	if (eImprovement != NO_IMPROVEMENT)
	{
		// MOD - START - Advanced Yield and Commerce Effects
		/*
		if (pPlot->getWorkingCity() != NULL)
		{
			iValue += (pPlot->calculateImprovementYieldChange(eImprovement, YIELD_FOOD, pPlot->getOwnerINLINE()) * 5);
			iValue += (pPlot->calculateImprovementYieldChange(eImprovement, YIELD_PRODUCTION, pPlot->getOwnerINLINE()) * 4);
			iValue += (pPlot->calculateImprovementYieldChange(eImprovement, YIELD_COMMERCE, pPlot->getOwnerINLINE()) * 3);
		}
		*/
		CvCity* pWorkingCity = pPlot->getWorkingCity();
		if (pWorkingCity != NULL)
		{
			iValue += (pPlot->calculateImprovementYieldChange(eImprovement, YIELD_FOOD, pPlot->getOwnerINLINE(), false, false, pWorkingCity) * 5);
			iValue += (pPlot->calculateImprovementYieldChange(eImprovement, YIELD_PRODUCTION, pPlot->getOwnerINLINE(), false, false, pWorkingCity) * 4);
			iValue += (pPlot->calculateImprovementYieldChange(eImprovement, YIELD_COMMERCE, pPlot->getOwnerINLINE(), false, false, pWorkingCity) * 3);
		}
		// MOD - END - Advanced Yield and Commerce Effects

		if (getDomainType() != DOMAIN_AIR)
		{
			iValue += GC.getImprovementInfo(eImprovement).getPillageGold();
		}

		if (eNonObsoleteBonus != NO_BONUS)
		{
			//if (GC.getImprovementInfo(eImprovement).isImprovementBonusTrade(eNonObsoleteBonus))
			if (GET_PLAYER(pPlot->getOwnerINLINE()).doesImprovementConnectBonus(eImprovement, eNonObsoleteBonus)) // K-Mod
			{
				int iTempValue = iBonusValue * 4;

				if (pPlot->isConnectedToCapital() && (pPlot->getPlotGroupConnectedBonus(pPlot->getOwnerINLINE(), eNonObsoleteBonus) == 1))
				{
					iTempValue *= 2;
				}

				iValue += iTempValue;
			}
		}
	}

	return iValue;
}

// MOD - START - RI - Spare Unique Improvements
// True when pPlot's unique improvement should be left standing: whoever ends up with the city keeps it, and a unique
// improvement is likely better than what could replace it, so that holds for a civ's own uniques as well. Once the city
// is out of reach this no longer applies, and the improvement is pillaged like any other.
bool CvUnitAI::AI_isImprovementWorthSparing(const CvPlot* pPlot, ImprovementTypes eImprovement) const
{
	if (isBarbarian() || getDomainType() == DOMAIN_AIR || eImprovement == NO_IMPROVEMENT
		|| !GC.getImprovementInfo(eImprovement).isUniqueImprovement())
	{
		return false;
	}
	CvCity* pCity = pPlot->getWorkingCity();
	return pCity != NULL && AI_hasCityCaptureProspect(pCity);
}

// True when this group plus the groups heading for pCity come close enough to its defence to make capture realistic.
// The bar is deliberately below BBAI_ATTACK_CITY_STACK_RATIO: this asks whether the city is within reach, not whether
// to attack it this turn.
bool CvUnitAI::AI_hasCityCaptureProspect(CvCity* pCity) const
{
	PROFILE_FUNC();

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	const CvPlot* pCityPlot = pCity->plot();

	int iDefence;
	if (pCityPlot->isVisible(getTeam(), false))
	{
		iDefence = kOwner.AI_localDefenceStrength(pCityPlot, NO_TEAM, DOMAIN_LAND, 0);
	}
	else
	{
		iDefence = GET_TEAM(getTeam()).AI_getStrengthMemory(pCityPlot);
		if (iDefence <= 0)
		{
			iDefence = kOwner.AI_estimateCityDefence(pCity); // never scouted is not the same as undefended
		}
	}

	const int iRatio = GC.getCachedINT(GD_AI_PILLAGE_CAPTURE_PROSPECT_RATIO);
	int iForce = getGroup()->AI_sumStrength(pCityPlot, DOMAIN_LAND);
	if (100 * iForce < iRatio * iDefence) // the group loop below is the expensive part
	{
		iForce += kOwner.AI_cityTargetStrengthByPath(pCity, getGroup(), 6);
	}
	return 100 * iForce >= iRatio * iDefence;
}
// MOD - END - RI - Spare Unique Improvements

// MOD - START - RI - Prudent Fort Pillage
// True when this unit would receive aid from pPlot's improvement while standing there. A non-raider stack keeps such
// a fort rather than pillage the ground it fights from; it denies the fort to the enemy only on the way out
// (AI_retreatToCity). Raider groups (UNITAI_PILLAGE head - attack units always outrank it for head) pillage as before.
bool CvUnitAI::AI_isFortWorthHolding(const CvPlot* pPlot) const
{
	if (getDomainType() != DOMAIN_LAND || AI_getUnitAIType() == UNITAI_PILLAGE)
	{
		return false;
	}
	return pPlot->AI_improvementAidStrengthEstimate(this) > 0;
}

// The stack is holding this tile. An empty enemy fort next to it is where counter-attacks come from: fort aid travels
// with an attacker leaving the plot, and the owner gets the tile defence. Send one unit (never the head, the one with
// the most moves left) to pillage it. If it can't step back the same turn, it only goes when it would hold the cleared
// tile against the enemy attack strength around it.
void CvUnitAI::AI_scrubAdjacentForts(int iFlags)
{
	if (getDomainType() != DOMAIN_LAND || getGroup()->getNumUnits() < 2)
	{
		return;
	}

	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());

	for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		CvPlot* pAdjacentPlot = plotDirection(getX_INLINE(), getY_INLINE(), (DirectionTypes)iI);
		if (pAdjacentPlot == NULL || !isEnemy(pAdjacentPlot->getTeam(), pAdjacentPlot))
		{
			continue;
		}

		ImprovementTypes eImprovement = pAdjacentPlot->getImprovementType();
		if (eImprovement == NO_IMPROVEMENT)
		{
			continue;
		}
		const CvImprovementInfo& kImprovement = GC.getImprovementInfo(eImprovement);
		if (kImprovement.getDefenseModifier() <= 0 && kImprovement.getNumAidTypes() == 0)
		{
			continue;
		}
		if (pAdjacentPlot->isVisibleEnemyUnit(this))
		{
			continue; // occupied: an attack target, not a pillage target
		}

		// Held by us or an ally (team mate, vassal, master, pact partner - pacts are RI's alliances): theirs to keep.
		// A civ that merely shares our enemy is a rival for the spoils, so a fort it holds is still fair game.
		bool bAllyHolds = false;
		CLLNode<IDInfo>* pPlotUnitNode = pAdjacentPlot->headUnitNode();
		while (pPlotUnitNode != NULL && !bAllyHolds)
		{
			CvUnit* pPlotUnit = ::getUnit(pPlotUnitNode->m_data);
			pPlotUnitNode = pAdjacentPlot->nextUnitNode(pPlotUnitNode);

			TeamTypes eUnitTeam = pPlotUnit->getTeam();
			bAllyHolds = (eUnitTeam == getTeam()
				|| GET_TEAM(eUnitTeam).isVassal(getTeam())
				|| GET_TEAM(getTeam()).isVassal(eUnitTeam)
				|| GET_TEAM(getTeam()).isDefensivePact(eUnitTeam));
		}
		if (bAllyHolds)
		{
			continue;
		}

		CvUnit* pBestUnit = NULL;
		int iBestMovesLeft = 0;
		CLLNode<IDInfo>* pUnitNode = getGroup()->headUnitNode();
		while (pUnitNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
			pUnitNode = getGroup()->nextUnitNode(pUnitNode);

			if (pLoopUnit == this || !pLoopUnit->canPillage(pAdjacentPlot) || !pLoopUnit->canMoveInto(pAdjacentPlot))
			{
				continue;
			}
			// must still have moves after stepping in, or it can't pillage this turn
			if (pLoopUnit->movesLeft() - pAdjacentPlot->movementCost(pLoopUnit, plot()) <= 0)
			{
				continue;
			}
			if (pLoopUnit->movesLeft() > iBestMovesLeft)
			{
				iBestMovesLeft = pLoopUnit->movesLeft();
				pBestUnit = pLoopUnit;
			}
		}
		if (pBestUnit == NULL)
		{
			continue;
		}

		bool bCanReturn = pBestUnit->movesLeft() - pAdjacentPlot->movementCost(pBestUnit, plot()) - GC.getMOVE_DENOMINATOR() > 0;
		if (!bCanReturn)
		{
			// the fort is gone once pillaged, so it is rated on bare ground
			int iOurDefence = pBestUnit->currEffectiveStr(pAdjacentPlot, NULL);
			iOurDefence *= 100 + 4 * pBestUnit->firstStrikes() + 2 * pBestUnit->chanceFirstStrikes();
			iOurDefence /= 100;
			int iEnemyOffence = kOwner.AI_localAttackStrength(pAdjacentPlot, NO_TEAM, DOMAIN_LAND, 1);
			if (iOurDefence <= iEnemyOffence)
			{
				continue;
			}
		}

		pBestUnit->joinGroup(NULL);
		CvSelectionGroup* pDetached = pBestUnit->getGroup();
		pDetached->pushMission(MISSION_MOVE_TO, pAdjacentPlot->getX_INLINE(), pAdjacentPlot->getY_INLINE(), iFlags, false, false, MISSIONAI_PILLAGE, pAdjacentPlot);
		pDetached->pushMission(MISSION_PILLAGE, -1, -1, 0, true, false, MISSIONAI_PILLAGE, pAdjacentPlot);
		if (bCanReturn)
		{
			pDetached->pushMission(MISSION_MOVE_TO, getX_INLINE(), getY_INLINE(), iFlags, true);
		}
	}
}

// True when every unit in the group keeps at least a full move after one of them pillages.
bool CvUnitAI::AI_groupHasSpareMove() const
{
	CLLNode<IDInfo>* pUnitNode = getGroup()->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = getGroup()->nextUnitNode(pUnitNode);
		if (pLoopUnit->movesLeft() <= GC.getMOVE_DENOMINATOR())
		{
			return false;
		}
	}
	return true;
}
// MOD - END - RI - Prudent Fort Pillage

// K-Mod.
// Return the value of the best nuke target in the range specified, and set pBestTarget to be the specific target plot.
// The return value is roughly in units of production.
int CvUnitAI::AI_nukeValue(CvPlot* pCenterPlot, int iSearchRange, CvPlot*& pBestTarget, int iCivilianTargetWeight) const
{
	PROFILE_FUNC();

	FAssert(pCenterPlot);

	int iMilitaryTargetWeight = 100;

	typedef std::map<CvPlot*, int> plotMap_t;
	plotMap_t affected_plot_values;
	int iBestValue = 0; // note: value is divided by 100 at the end
	pBestTarget = 0;

	for (int iX = -iSearchRange; iX <= iSearchRange; iX++)
	{
		for (int iY = -iSearchRange; iY <= iSearchRange; iY++)
		{
			CvPlot* pLoopTarget = plotXY(pCenterPlot, iX, iY);
			if (!pLoopTarget || !canNukeAt(plot(), pLoopTarget->getX_INLINE(), pLoopTarget->getY_INLINE()))
				continue;

			bool bValid = true;
			// Note: canNukeAt checks that we aren't hitting any 3rd party targets, so we don't have to worry about checking that elsewhere

			int iTargetValue = 0;

			for (int jX = -nukeRange(); bValid && jX <= nukeRange(); jX++)
			{
				for (int jY = -nukeRange(); bValid && jY <= nukeRange(); jY++)
				{
					CvPlot* pLoopPlot = plotXY(pLoopTarget, jX, jY);
					if (!pLoopPlot)
						continue;

					plotMap_t::iterator plot_it = affected_plot_values.find(pLoopPlot);
					if (plot_it != affected_plot_values.end())
					{
						if (plot_it->second == INT_MIN)
							bValid = false;
						else
							iTargetValue += plot_it->second;
						continue;
					}
					// plot evaluation:
					int iPlotValue = 0;

					// value for improvements / bonuses etc.
					if (bValid && pLoopPlot->isOwned())
					{
						bool bEnemy = isEnemy(pLoopPlot->getTeam(), pLoopPlot);
						FAssert(bEnemy || pLoopPlot->getTeam() == getTeam()); // it is owned, and we aren't allowed to nuke neutrals; so it is either enemy or ours.

						ImprovementTypes eImprovement = pLoopPlot->getRevealedImprovementType(getTeam(), false);
						BonusTypes eBonus = pLoopPlot->getNonObsoleteBonusType(getTeam());
						const CvPlayerAI& kPlotOwner = GET_PLAYER(pLoopPlot->getOwnerINLINE());

						if (eImprovement != NO_IMPROVEMENT)
						{
							const CvImprovementInfo& kImprovement = GC.getImprovementInfo(eImprovement);
							if (!kImprovement.isPermanent())
							{
								// arbitrary values, sorry.
								iPlotValue += 8 * (bEnemy ? iCivilianTargetWeight : -50);
								if (kImprovement.getImprovementPillage() != NO_IMPROVEMENT)
								{
									iPlotValue += (kImprovement.getImprovementUpgrade() == NO_IMPROVEMENT ? 32 : 16) * (bEnemy ? iCivilianTargetWeight : -50);
								}
							}
						}
						if (eBonus != NO_BONUS)
						{
							iPlotValue += 8 * (bEnemy ? iCivilianTargetWeight : -50);
							if (kPlotOwner.doesImprovementConnectBonus(eImprovement, eBonus))
							{
								// assume that valueable bonuses are military targets, because the enemy might be using the bonus to build weapons.
								iPlotValue += kPlotOwner.AI_bonusVal(eBonus, 0) * (bEnemy ? iMilitaryTargetWeight : -100);
							}
						}
					}

					// consider military units if the plot is visible. (todo: increase value of military units that we can chase down this turn, maybe.)
					if (bValid && pLoopPlot->isVisible(getTeam(), false))
					{
						CLLNode<IDInfo>* pUnitNode = pLoopPlot->headUnitNode();
						while (pUnitNode)
						{
							CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
							pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);

							if (!pLoopUnit->isInvisible(getTeam(), false, true)) // I'm going to allow the AI to cheat here by seeing cargo units. (Human players can usually guess when a ship is loaded...)
							{
								if (pLoopUnit->isEnemy(getTeam(), pLoopPlot))
								{
									int iUnitValue = std::max(1, pLoopUnit->getUnitInfo().getProductionCost());
									// decrease the value for wounded units. (it might be nice to only do this if we are in a position to attack with ground forces...)
									int x = 100 * (pLoopUnit->maxHitPoints() - pLoopUnit->currHitPoints()) / std::max(1, pLoopUnit->maxHitPoints());
									iUnitValue -= iUnitValue*x*x/10000;
									iPlotValue += iMilitaryTargetWeight * iUnitValue;
								}
								else // non enemy unit
								{
									if (pLoopUnit->getTeam() == getTeam())
									{
										// nuking our own units... sometimes acceptable
										int x = pLoopUnit->getUnitInfo().getProductionCost();
										if (x > 0)
											iPlotValue -= iMilitaryTargetWeight * x;
										else
											bValid = false; // assume this is a special unit.
									}
									else
									{
										FAssertMsg(false, "3rd party unit being considered for nuking.");
									}
								}
							}
						} // end unit loop
					} // end plot visible

					if (bValid && pLoopPlot->isCity() && pLoopPlot->getPlotCity()->isRevealed(getTeam(), false))
					{
						CvCity* pLoopCity = pLoopPlot->getPlotCity(); // I can imagine some cases where this actually isn't pCity. Can you?

						// it might even be one of our own cities, so be careful!
						if (!isEnemy(pLoopCity->getTeam(), pLoopPlot))
						{
							bValid = false;
						}
						else
						{
							// the values used here are quite arbitrary.
							iPlotValue += iCivilianTargetWeight * 2 * (pLoopCity->getCultureLevel() + 2) * pLoopCity->getPopulation();

							// note, it is possible to see which buildings the city has by looking at the map. This is not secret information.
							for (BuildingTypes i = (BuildingTypes)0; i < GC.getNumBuildingInfos(); i=(BuildingTypes)(i+1))
							{
								if (pLoopCity->getNumRealBuilding(i) > 0)
								{
									const CvBuildingInfo& kBuildingInfo = GC.getBuildingInfo(i);
									if (!kBuildingInfo.isNukeImmune())
										iPlotValue += iCivilianTargetWeight * pLoopCity->getNumRealBuilding(i) * std::max(0, kBuildingInfo.getProductionCost());
								}
							}

							// if we don't have vision of the city, just assume that there are at least a couple of defenders, and count that into our evaluation.
							if (!pLoopPlot->isVisible(getTeam(), false))
							{
								UnitTypes eBasicUnit = pLoopCity->getConscriptUnit();
								int iBasicCost = std::max(10, eBasicUnit != NO_UNIT ? GC.getUnitInfo(eBasicUnit).getProductionCost() : 0);
								int iExpectedUnits = 1 + ((1 + pLoopCity->getCultureLevel()) * pLoopCity->getPopulation() + pLoopCity->getHighestPopulation()/2) / std::max(1, pLoopCity->getHighestPopulation());

								iPlotValue += iMilitaryTargetWeight * iExpectedUnits * iBasicCost;
							}
						}
					}
					// end of plot evaluation
					affected_plot_values[pLoopPlot] = bValid ? iPlotValue : INT_MIN;
					iTargetValue += iPlotValue;
				}
			}

			/*
			if (bValid && iTargetValue > iBestValue)
			{
				pBestTarget = pLoopTarget;
				iBestValue = iTargetValue;
			}
			*/

			// MOD - START - Better Nukes
			if (bValid)
			{
				CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());

				bool bAggresive = kOwner.AI_isDoStrategy(AI_STRATEGY_CRUSH | AI_STRATEGY_DAGGER | AI_STRATEGY_FINAL_WAR) ||
								  kOwner.AI_isDoVictoryStrategy(AI_VICTORY_CONQUEST4 | AI_VICTORY_DOMINATION4);
				int iWarRatingThreshold = bAggresive ? -50 : -75;
				int iWarRating = GET_TEAM(kOwner.getTeam()).AI_getWarSuccessRating();
				int iWarRatingScaled = std::max(1, iWarRating - iWarRatingThreshold);
				bool bPreventStrike = false;

				// Sometimes AI nukes its own territory with a direct neighbourhood of enemy city, 
				// as long as they didn't strike us first we try to not do it too
				for (int jX = -nukeRange(); !bPreventStrike && jX <= nukeRange(); jX++)
				{
					for (int jY = -nukeRange(); !bPreventStrike && jY <= nukeRange(); jY++)
					{
						CvPlot* pLoopPlot = plotXY(pLoopTarget, jX, jY);
						if (!pLoopPlot)
							continue;

						if (pLoopPlot->getOwnerINLINE() != NO_PLAYER)
						{
							CvPlayerAI& kLoopPlayer = GET_PLAYER(pLoopPlot->getOwnerINLINE());
							if (kLoopPlayer.getID() != kOwner.getID())
							{
								int iNuclearWeaponsUsed =
									kOwner.AI_getMemoryCount(kLoopPlayer.getID(), MEMORY_NUKED_US) +
									kOwner.AI_getMemoryCount(kLoopPlayer.getID(), MEMORY_NUKED_FRIEND) +
									kLoopPlayer.AI_getMemoryCount(kOwner.getID(), MEMORY_NUKED_US) +
									kLoopPlayer.AI_getMemoryCount(kOwner.getID(), MEMORY_NUKED_FRIEND);

								if (iNuclearWeaponsUsed == 0)
								{
									bPreventStrike = true;
									break;
								}
							}
						}

						CLLNode<IDInfo>* pUnitNode = pLoopPlot->headUnitNode();
						while (pUnitNode)
						{
							CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
							pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);

							CvPlayerAI& kUnitOwner = GET_PLAYER(pLoopUnit->getOwnerINLINE());
							if (kUnitOwner.getID() != kOwner.getID())
							{
								int iNuclearWeaponsUsed =
									kOwner.AI_getMemoryCount(kUnitOwner.getID(), MEMORY_NUKED_US) +
									kOwner.AI_getMemoryCount(kUnitOwner.getID(), MEMORY_NUKED_FRIEND) +
									kUnitOwner.AI_getMemoryCount(kOwner.getID(), MEMORY_NUKED_US) +
									kUnitOwner.AI_getMemoryCount(kOwner.getID(), MEMORY_NUKED_FRIEND);

								if (iNuclearWeaponsUsed == 0)
								{
									bPreventStrike = true;
									break;
								}
							}
						}
					}
				}

#ifdef BETTER_NUKES_LOGS
				logBBAI("      First nuclear strike parameters: bAggresive = %d, bPreventStrike = %d, iWarRatingThreshold = %d, iWarRating = %d, iWarRatingScaled = %d", 
								(int)bAggresive, (int)bPreventStrike, iWarRatingThreshold, iWarRating, iWarRatingScaled);
#endif

				// Try to not use nuclear weapon first unless the situation gets bad or the enemy is known from using it too much, scale iTargetValue with war rating
				if (bPreventStrike && iWarRating > iWarRatingThreshold)
				{
					iTargetValue /= iWarRatingScaled;
#ifdef BETTER_NUKES_LOGS
					logBBAI("      We are not going to start nuclear war first: bPreventStrike = %d, iWarRating = %d, iWarRatingThreshold = %d", (int)bPreventStrike, iWarRating, iWarRatingThreshold);
#endif
				}

				if (iTargetValue > iBestValue)
				{
					pBestTarget = pLoopTarget;
					iBestValue = iTargetValue;
				}
			}
			// MOD - END - Better Nukes
		}
	}
	return iBestValue / 100;
}


int CvUnitAI::AI_searchRange(int iRange)
{
	if (iRange == 0)
	{
		return 0;
	}

	if (flatMovementCost() || (getDomainType() == DOMAIN_SEA))
	{
		return (iRange * baseMoves());
	}
	else
	{
		return ((iRange + 1) * (baseMoves() + 1));
	}
}


// XXX at some point test the game with and without this function...
bool CvUnitAI::AI_plotValid(CvPlot* pPlot)
{
	PROFILE_FUNC();

	if (m_pUnitInfo->isNoRevealMap() && willRevealByMove(pPlot))
	{
		return false;
	}

	switch (getDomainType())
	{
	case DOMAIN_SEA:
		if (pPlot->isWater() || canMoveAllTerrain())
		{
			return true;
		}
		else if (pPlot->isFriendlyCity(*this, true) && pPlot->isCoastalLand())
		{
			return true;
		}
		break;

	case DOMAIN_AIR:
		FAssert(false);
		break;

	case DOMAIN_LAND:
		if (pPlot->getArea() == getArea() || canMoveAllTerrain())
		{
			return true;
		}
		break;

	case DOMAIN_IMMOBILE:
		// MOD - START - Immobile Defenders (Ungomma)
		// Note from Josh (2012-07-26): I'm not sure what the implications of doing this are.
		//                              Would this let someone move a missile from a city to a fort?
		// TODO: Check behavior of this in-game
		//FAssert(false);
		return pPlot->isFriendlyCity(*this, true);
		// MOD - END - Immobile Defenders (Ungomma)
		break;

	default:
		FAssert(false);
		break;
	}

	return false;
}

#if 0
int CvUnitAI::AI_finalOddsThreshold(CvPlot* pPlot, int iOddsThreshold)
{
// K-Mod note: This functions is trash.
// This is what makes the AI suicide huge stacks of units against a small group of powerful defenders.
// Imagine 2 units with defence and drill promotions, standing in a hills-forest fort...

// So... I intend to change the AI to never use this function.
	PROFILE_FUNC();

	CvCity* pCity;

	int iFinalOddsThreshold;

	iFinalOddsThreshold = iOddsThreshold;

	pCity = pPlot->getPlotCity();

	if (pCity != NULL)
	{
		if (pCity->getDefenseDamage() < ((GC.getMAX_CITY_DEFENSE_DAMAGE() * 3) / 4))
		{
			iFinalOddsThreshold += std::max(0, (pCity->getDefenseDamage() - pCity->getLastDefenseDamage() - (GC.getCachedINT(GD_CITY_DEFENSE_DAMAGE_HEAL_RATE) * 2)));
		}
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      03/29/10                                jdog5000      */
/*                                                                                              */
/* War tactics AI                                                                               */
/************************************************************************************************/
/* original bts code
	if (pPlot->getNumVisiblePotentialEnemyDefenders(this) == 1)
	{
		if (pCity != NULL)
		{
			iFinalOddsThreshold *= 2;
			iFinalOddsThreshold /= 3;
		}
		else
		{
			iFinalOddsThreshold *= 7;
			iFinalOddsThreshold /= 8;
		}
	}

	if ((getDomainType() == DOMAIN_SEA) && !getGroup()->hasCargo())
	{
		iFinalOddsThreshold *= 3;
		iFinalOddsThreshold /= 2 + getGroup()->getNumUnits();
	}
	else
	{
		iFinalOddsThreshold *= 6;
		iFinalOddsThreshold /= (3 + GET_PLAYER(getOwnerINLINE()).AI_adjacentPotentialAttackers(pPlot, true) + ((stepDistance(getX_INLINE(), getY_INLINE(), pPlot->getX_INLINE(), pPlot->getY_INLINE()) > 1) ? 1 : 0) + ((AI_isCityAIType()) ? 2 : 0));
	}
*/
	int iDefenders = pPlot->getNumVisiblePotentialEnemyDefenders(this);

	// More aggressive if only one enemy defending city
	if (iDefenders == 1 && pCity != NULL)
	{
		iFinalOddsThreshold *= 2;
		iFinalOddsThreshold /= 3;
	}

	if ((getDomainType() == DOMAIN_SEA) && !getGroup()->hasCargo())
	{
		iFinalOddsThreshold *= 3 + (iDefenders/2);
		iFinalOddsThreshold /= 2 + getGroup()->getNumUnits();
	}
	else
	{
		iFinalOddsThreshold *= 6 + (iDefenders/((pCity != NULL) ? 1 : 2));
		int iDivisor = 3;
		iDivisor += GET_PLAYER(getOwnerINLINE()).AI_adjacentPotentialAttackers(pPlot, true);
		iDivisor += ((stepDistance(getX_INLINE(), getY_INLINE(), pPlot->getX_INLINE(), pPlot->getY_INLINE()) > 1) ? getGroup()->getNumUnits() : 0);
		iDivisor += (AI_isCityAIType() ? 2 : 0);
		iFinalOddsThreshold /= iDivisor;
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

	return range(iFinalOddsThreshold, 1, 99);
}
#endif

// K-Mod. A new odds-adjusting function to replace the seriously flawed CvUnitAI::AI_finalOddsThreshold function.
// (note: I would like to put this in CvSelectionGroupAI ... but - well - I don't need to say it, right?
int CvUnitAI::AI_getWeightedOdds(CvPlot* pPlot, bool bPotentialEnemy)
{
	PROFILE_FUNC();
	int iOdds;
	CvUnit* pAttacker = getGroup()->AI_getBestGroupAttacker(pPlot, bPotentialEnemy, iOdds);
	if (!pAttacker)
		return 0;
	CvUnit* pDefender = pPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), pAttacker, !bPotentialEnemy, bPotentialEnemy);

	if (!pDefender)
		return 100;

	int iAdjustedOdds = iOdds;

	// adjust the values based on the relative production cost of the units.
	{
		int iOurCost = pAttacker->getUnitInfo().getProductionCost();
		int iTheirCost = pDefender->getUnitInfo().getProductionCost();
		if (iOurCost > 0 && iTheirCost > 0 && iOurCost != iTheirCost)
		{
			//iAdjustedOdds += iOdds * (100 - iOdds) * 2 * iTheirCost / (iOurCost + iTheirCost) / 100;
			//iAdjustedOdds -= iOdds * (100 - iOdds) * 2 * iOurCost / (iOurCost + iTheirCost) / 100;
			int x = iOdds * (100 - iOdds) * 2 / (iOurCost + iTheirCost + 20);
			iAdjustedOdds += x * (iTheirCost - iOurCost) / 100;
		}
	}
	// similarly, adjust based on the LFB value (slightly diluted)
	{
		int iDilution = GC.getLFBBasedOnExperience() + GC.getLFBBasedOnHealer() + ROUND_DIVIDE(10 * GC.getLFBBasedOnExperience() * (GC.getGameINLINE().getCurrentEra() - GC.getGameINLINE().getStartEra() + 1), std::max(1, GC.getNumEraInfos() - GC.getGameINLINE().getStartEra()));
		int iOurValue = pAttacker->LFBgetRelativeValueRating() + iDilution;
		int iTheirValue = pDefender->LFBgetRelativeValueRating() + iDilution;

		int x = iOdds * (100 - iOdds) * 2 / std::max(1, iOurValue + iTheirValue);
		iAdjustedOdds += x * (iTheirValue - iOurValue) / 100;
	}

	// adjust down if the enemy is on a defensive tile - we'd prefer to attack them on open ground.
	if (!pDefender->noDefensiveBonus())
	{
		iAdjustedOdds -= (100 - iOdds) * pPlot->defenseModifier(pDefender->getTeam(), false) / (getDomainType() == DOMAIN_SEA ? 100 : 300);
	}

	// MOD - START - RI - Fort Aid AI
	// prefer luring an aided garrison out over storming it (the aid itself is already in iOdds)
	{
		int iDefenderAid = pPlot->AI_improvementAidStrengthEstimate(pDefender);
		if (iDefenderAid > 0)
		{
			iAdjustedOdds -= (100 - iOdds) * iDefenderAid / 300;
		}

		// if our attacker enjoys fort aid where it stands but must move before striking,
		// iOdds was computed with promotions it will have lost by combat time - deflate accordingly
		int iAttackerAid = pAttacker->plot()->AI_improvementAidStrengthEstimate(pAttacker);
		if (iAttackerAid > 0 && stepDistance(pAttacker->getX_INLINE(), pAttacker->getY_INLINE(), pPlot->getX_INLINE(), pPlot->getY_INLINE()) > 1)
		{
			iAdjustedOdds -= iOdds * (100 - iOdds) * iAttackerAid / 10000;
		}
	}
	// MOD - END - RI - Fort Aid AI

	// adjust the odds up if the enemy is wounded. We want to attack them now before they heal.
	iAdjustedOdds += iOdds * (100 - iOdds) * pDefender->getDamage() / (100 * pDefender->maxHitPoints());
	// adjust the odds down if our attacker is wounded - but only if healing is viable.
	if (pAttacker->isHurt() && pAttacker->healRate(pAttacker->plot()) > 10)
		iAdjustedOdds -= iOdds * (100 - iOdds) * pAttacker->getDamage() / (100 * pAttacker->maxHitPoints());

	// We're extra keen to take cites when we can...
	if (pPlot->isCity() && pPlot->getNumVisiblePotentialEnemyDefenders(pAttacker) == 1)
	{
		iAdjustedOdds += (100 - iOdds) / 3;
	}

	// one more thing... unfortunately, the sea AI isn't evolved enough to do without something as painful as this...
	if (getDomainType() == DOMAIN_SEA && !getGroup()->hasCargo())
	{
		// I'm sorry about this. I really am. I'll try to make it better one day...
		int iDefenders = pPlot->getNumVisiblePotentialEnemyDefenders(pAttacker);
		iAdjustedOdds *= 2 + getGroup()->getNumUnits();
		iAdjustedOdds /= 3 + std::min(iDefenders/2, getGroup()->getNumUnits());
	}
	
	if (pDefender->isAlwaysHostile(pPlot) && getDomainType() == DOMAIN_SEA && pPlot->getNumVisiblePotentialEnemyDefenders(pAttacker) < pPlot->getNumUnits())
	{
		return 0;
	}

	return range(iAdjustedOdds, 1, 99);
}

// A simple hash of the unit's birthmark.
// This is to be used for getting a 'random' number which depends on the unit but which does not vary from turn to turn.
unsigned CvUnitAI::AI_unitBirthmarkHash(int iExtra) const
{
	unsigned iHash = AI_getBirthmark() + iExtra;
	iHash *= 2654435761; // golden ratio of 2^32;
	return iHash;
}

// another 'random' hash, but which depends on a particular plot
unsigned CvUnitAI::AI_unitPlotHash(const CvPlot* pPlot, int iExtra) const
{
	return AI_unitBirthmarkHash(GC.getMapINLINE().plotNumINLINE(pPlot->getX_INLINE(), pPlot->getY_INLINE()) + iExtra);
}
// K-Mod end

int CvUnitAI::AI_stackOfDoomExtra() const
{
	//return ((AI_getBirthmark() % (1 + GET_PLAYER(getOwnerINLINE()).getCurrentEra())) + 4);
	// K-Mod
	const CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	int iFlavourExtra = kOwner.AI_getFlavorValue(FLAVOR_MILITARY)/2 + (kOwner.AI_getFlavorValue(FLAVOR_MILITARY) > 0 ? 8 : 4);
	int iEra = kOwner.getCurrentEra();
	// 4 base. then rand between 0 and ... (1 or 2 + iEra + flavour * era ratio)
	return AI_getBirthmark() % ((kOwner.AI_isDoStrategy(AI_STRATEGY_CRUSH) ? 2 : 1) + iEra + (iEra+1)*iFlavourExtra/std::max(1, GC.getNumEraInfos())) + 4;
	// K-Mod end
}

// MOD - START - Congestion (Realism)
// Role-based: a stack's congestion tolerance follows what it's FOR, not where it currently stands; a city attack stack will likely find itself in enemy territory, while a city defender stack likely won't.
bool CvUnitAI::AI_isStackRoleOffensive() const
{
	switch (AI_getUnitAIType())
	{
	case UNITAI_ATTACK_CITY:
	case UNITAI_ATTACK_CITY_LEMMING:
	case UNITAI_ATTACK:
	case UNITAI_PILLAGE:
		return true;
	default:
		break;
	}
	AreaAITypes eAreaAI = area()->getAreaAIType(getTeam());
	return (eAreaAI == AREAAI_OFFENSIVE || eAreaAI == AREAAI_ASSAULT
		|| eAreaAI == AREAAI_ASSAULT_MASSING || eAreaAI == AREAAI_MASSING);
}

// Max (own-team, land) combat units we want on pPlot under RI's Congestion system.
// Offensive: deepest band that still HEALS in enemy territory (medics on the plot raise it).
// Defensive: tolerate up to ~L4 (-20% combat). MAX_INT when congestion doesn't apply.
int CvUnitAI::AI_congestionUnitCap(const CvPlot* pPlot, bool bOffensive) const
{
	if (getDomainType() != DOMAIN_LAND)
		return MAX_INT;

	TeamTypes eTeam = getTeam();
	bool bIsCity = pPlot->isCity(true, eTeam);
	const CvDomainInfo& kDomain = GC.getDomainInfo(DOMAIN_LAND);
	int iNumTypes = kDomain.getNumCongestionTypes(bIsCity);
	if (iNumTypes == 0)
		return MAX_INT;

	int iThreshold = bIsCity ? GET_TEAM(eTeam).getInsideCityCongestionThreshold()
	                         : GET_TEAM(eTeam).getOutsideCityCongestionThreshold();

	int iMinCombat = bOffensive ? -15 : -20;

	int iCap = -1;
	int iLowestMin = MAX_INT;
	for (int iI = 0; iI < iNumTypes; iI++)
	{
		const CvCongestionInfo& kCongestion = GC.getCongestionInfo((CongestionTypes)kDomain.getCongestionTypes(bIsCity, iI));
		const CvPromotionInfo& kPromo = GC.getPromotionInfo((PromotionTypes)kCongestion.getPromotionType());

		iLowestMin = std::min(iLowestMin, kCongestion.getMinUnits() + iThreshold);

		if (kPromo.getCombatPercent() >= iMinCombat)
		{
			int iMax = (kCongestion.getMaxUnits() == MAX_UNSIGNED_SHORT)
				? MAX_INT : kCongestion.getMaxUnits() + iThreshold;
			iCap = std::max(iCap, iMax);
		}
	}

	if (iCap < 0) // even the mildest band is unacceptable -> stay below all congestion
		return std::max(0, iLowestMin - 1);
	return iCap;
}

bool CvUnitAI::AI_allowCongestionMerge(const CvPlot* pTargetPlot, const CvSelectionGroup* pTargetGroup) const
{
	if (getDomainType() != DOMAIN_LAND || pTargetPlot == NULL)
		return true;

	int iCap = AI_congestionUnitCap(pTargetPlot, AI_isStackRoleOffensive());
	if (iCap == MAX_INT)
		return true;

	int iCurrent = pTargetPlot->getCombatUnitDomainCount(getTeam(), DOMAIN_LAND);

	int iOurs = 0; // our land combat units that would join the plot
	CLLNode<IDInfo>* pUnitNode = getGroup()->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = getGroup()->nextUnitNode(pUnitNode);
		if (pLoopUnit->getDomainType() == DOMAIN_LAND && pLoopUnit->getUnitCombatType() != NO_UNITCOMBAT)
			iOurs++;
	}

	// MOD - START - RI - Same-Plot Congestion Merge
	// Joining a group on our own plot moves nobody: the plot's congestion is unchanged (iCurrent already counts us,
	// so iCurrent + iOurs double-counted our group). What the merge changes is the size of the group that will march
	// out, so cap that instead. Run 6: ~75% of held attack-city fragments shared a plot, blocked here.
	if (pTargetGroup != NULL && atPlot(pTargetPlot))
	{
		int iTheirs = 0;
		for (CLLNode<IDInfo>* pTheirNode = pTargetGroup->headUnitNode(); pTheirNode != NULL; pTheirNode = pTargetGroup->nextUnitNode(pTheirNode))
		{
			const CvUnit* pTheirUnit = ::getUnit(pTheirNode->m_data);
			if (pTheirUnit != NULL && pTheirUnit->getDomainType() == DOMAIN_LAND && pTheirUnit->getUnitCombatType() != NO_UNITCOMBAT)
				iTheirs++;
		}
		return iOurs + iTheirs <= iCap;
	}
	// MOD - END - RI - Same-Plot Congestion Merge

	if (iCurrent + iOurs <= iCap)
		return true; // stays within our acceptable congestion band

	// MOD - START - RI - Barbarian Stack Dispersal
	// No terminal-band exception for barbarians on a barbarian-only landmass: it would pull every roaming stack into one
	// 30+ megastack, and AI_barbDisperseStack would keep splitting it back out.
	if (AI_isBarbarianOnlyArea())
		return false;
	// MOD - END - RI - Barbarian Stack Dispersal

	// Above the acceptable band: allow only if the plot is ALREADY at the terminal band, where extra units add no further penalty.
	bool bIsCity = pTargetPlot->isCity(true, getTeam());
	const CvDomainInfo& kDomain = GC.getDomainInfo(DOMAIN_LAND);
	int iThreshold = bIsCity ? GET_TEAM(getTeam()).getInsideCityCongestionThreshold()
	                         : GET_TEAM(getTeam()).getOutsideCityCongestionThreshold();
	int iNumTypes = kDomain.getNumCongestionTypes(bIsCity);
	for (int iI = 0; iI < iNumTypes; iI++)
	{
		const CvCongestionInfo& kCongestion = GC.getCongestionInfo((CongestionTypes)kDomain.getCongestionTypes(bIsCity, iI));
		if (kCongestion.getMaxUnits() == MAX_UNSIGNED_SHORT
			&& iCurrent >= kCongestion.getMinUnits() + iThreshold)
			return true;
	}
	return false;
}
// MOD - END - Congestion

// MOD - START - RI - Barbarian Stack Dispersal
// A barbarian land unit on a landmass where every city is barbarian and no civ unit has ever set foot -- no civ to march
// on, so roaming stacks just sit in cities. Once a civ unit has landed, this stays false for the rest of the game.
bool CvUnitAI::AI_isBarbarianOnlyArea() const
{
	if (!isBarbarian() || getDomainType() != DOMAIN_LAND)
		return false;
	CvArea* pArea = area();
	return pArea->getNumCities() > 0 && pArea->getNumCities() == pArea->getCitiesPerPlayer(BARBARIAN_PLAYER)
		&& !pArea->isCivUnitVisited();
}

static bool RI_isBarbDisperseCandidate(const CvUnit* pUnit)
{
	if (!pUnit->canMove() || pUnit->getDomainType() != DOMAIN_LAND || pUnit->getUnitCombatType() == NO_UNITCOMBAT)
		return false;
	switch (pUnit->AI_getUnitAIType())
	{
	case UNITAI_ATTACK:
	case UNITAI_ATTACK_CITY:
	case UNITAI_COLLATERAL:
	case UNITAI_PILLAGE:
		return true;
	default:
		return false;
	}
}

// Land combat units of ePlayer on pPlot that are only passing through: their group is marching under a dispersal order
// (MISSIONAI_REINFORCE) to some other plot. They are not part of pPlot's stack and must not count toward its load.
static int RI_barbTransitCount(const CvPlot* pPlot, PlayerTypes ePlayer)
{
	int iCount = 0;
	CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = pPlot->nextUnitNode(pUnitNode);
		if (pLoopUnit->getOwnerINLINE() != ePlayer || pLoopUnit->getDomainType() != DOMAIN_LAND || pLoopUnit->getUnitCombatType() == NO_UNITCOMBAT)
			continue;
		CvSelectionGroup* pGroup = pLoopUnit->getGroup();
		if (pGroup->AI_getMissionAIType() == MISSIONAI_REINFORCE && pGroup->AI_getMissionAIPlot() != pPlot)
			iCount++;
	}
	return iCount;
}

// A possible destination city for AI_barbDisperseStack. File scope: C++03 can't use a local type as a template argument.
struct RI_BarbDisperseCandidate
{
	CvPlot* pPlot;
	int iLoad;        // residents + units marching in
	int iDist;
	bool operator<(const RI_BarbDisperseCandidate& kOther) const
	{
		return iLoad != kOther.iLoad ? iLoad < kOther.iLoad : iDist < kOther.iDist;
	}
};

// On a barbarian-only landmass, a city whose land stack is past the offensive congestion cap sends part of it to the least
// loaded barbarian city in reach: half the difference between the two loads, so repeated calls level the cities out.
// Units already marching to a city (MISSIONAI_REINFORCE, not yet arrived) count toward its load.
bool CvUnitAI::AI_barbDisperseStack()
{
	PROFILE_FUNC();

	if (!AI_isBarbarianOnlyArea())
		return false;

	CvCity* pCity = plot()->getPlotCity();
	if (pCity == NULL || pCity->getOwnerINLINE() != getOwnerINLINE())
		return false;

	int iCap = AI_congestionUnitCap(plot(), true);
	if (iCap == MAX_INT)
		return false;

	// Residents only: a dispersal group stopping here for the night is someone else's excess.
	int iCount = plot()->getCombatUnitDomainCount(getTeam(), DOMAIN_LAND) - RI_barbTransitCount(plot(), getOwnerINLINE());
	if (iCount <= iCap)
		return false;

	if (!RI_isBarbDisperseCandidate(this))
		return false;

	// Cheap early-out: if even the least loaded city on this landmass (at the start of the turn, ignoring distance) is within
	// a unit of ours, no city could take anything and the full search below could only come up empty. Once the landmass is
	// evenly spread, that is the case every turn.
	CvPlayerAI& kOwner = GET_PLAYER(getOwnerINLINE());
	const int iMinLoad = kOwner.AI_getBarbAreaMinLoad(getArea());
	if (iMinLoad >= 0 && iCount - iMinLoad < 2)
		return false;

	// Movable roaming units of our group, ourselves first.
	std::vector<CvUnit*> aMovers;
	aMovers.push_back(this);
	CLLNode<IDInfo>* pUnitNode = getGroup()->headUnitNode();
	while (pUnitNode != NULL)
	{
		CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
		pUnitNode = getGroup()->nextUnitNode(pUnitNode);
		if (pLoopUnit != this && RI_isBarbDisperseCandidate(pLoopUnit))
			aMovers.push_back(pLoopUnit);
	}

	// The reach scales with the map: BARBARIAN_DISPERSE_MAX_PATH_PERCENT of its larger dimension, in path turns.
	const CvMap& kMap = GC.getMapINLINE();
	const int iMaxPath = std::max(1, std::max(kMap.getGridWidthINLINE(), kMap.getGridHeightINLINE())
		* GC.getCachedINT(GD_BARBARIAN_DISPERSE_MAX_PATH_PERCENT) / 100);

	// Gather the other barbarian cities on this landmass with their loads.
	std::vector<RI_BarbDisperseCandidate> aCandidates;
	int iLoop;
	for (CvCity* pLoopCity = kOwner.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kOwner.nextCity(&iLoop))
	{
		if (pLoopCity == pCity || pLoopCity->area() != area())
			continue;
		CvPlot* pLoopPlot = pLoopCity->plot();
		if (!AI_plotValid(pLoopPlot))
			continue;

		RI_BarbDisperseCandidate kCandidate;
		kCandidate.pPlot = pLoopPlot;
		kCandidate.iLoad = pLoopPlot->getCombatUnitDomainCount(getTeam(), DOMAIN_LAND) - RI_barbTransitCount(pLoopPlot, getOwnerINLINE());
		int iGroupLoop;
		for (CvSelectionGroup* pLoopGroup = kOwner.firstSelectionGroup(&iGroupLoop); pLoopGroup != NULL; pLoopGroup = kOwner.nextSelectionGroup(&iGroupLoop))
		{
			if (pLoopGroup->AI_getMissionAIType() == MISSIONAI_REINFORCE && pLoopGroup->AI_getMissionAIPlot() == pLoopPlot
				&& pLoopGroup->plot() != pLoopPlot)
			{
				kCandidate.iLoad += pLoopGroup->getNumUnits();
			}
		}
		kCandidate.iDist = stepDistance(getX_INLINE(), getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE());
		aCandidates.push_back(kCandidate);
	}

	// Least loaded first (nearer first on equal load); the first one we can reach in time wins, so we usually path only once or
	// twice. Once loads come within a unit of ours, sending anything wouldn't even them out, and nothing further down can either.
	std::sort(aCandidates.begin(), aCandidates.end());

	CvPlot* pBestPlot = NULL;
	int iBestLoad = MAX_INT;
	for (int iI = 0; iI < (int)aCandidates.size(); iI++)
	{
		if (aCandidates[iI].iLoad > iCount - 2)
			break;
		if (generatePath(aCandidates[iI].pPlot, 0, true, NULL, iMaxPath))
		{
			pBestPlot = aCandidates[iI].pPlot;
			iBestLoad = aCandidates[iI].iLoad;
			break;
		}
	}

	if (pBestPlot == NULL)
		return false;

	int iSend = std::min((int)aMovers.size(), (iCount - iBestLoad) / 2);
	FAssert(iSend >= 1);

	// Split the movers into a group of their own and march it off.
	joinGroup(NULL);
	for (int i = 1; i < iSend; i++)
	{
		aMovers[i]->joinGroup(getGroup());
	}
	getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_REINFORCE, pBestPlot);
	return true;
}
// MOD - END - RI - Barbarian Stack Dispersal

// This function has been significantly modified for K-Mod
bool CvUnitAI::AI_stackAttackCity(int iPowerThreshold)
{
    PROFILE_FUNC();
	CvPlot* pCityPlot = NULL;
	int iSearchRange = 1;

	FAssert(canMove());

	for (int iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (int iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL && AI_plotValid(pLoopPlot))
			{
				//if (pLoopPlot->isCity() || (pLoopPlot->isCity(true) && pLoopPlot->isVisibleEnemyUnit(this)))
				if (pLoopPlot->isCity()) // K-Mod. We want to attack a city. We don't care about guarded forts!
				{
					// MOD - START - RI - Fort Assault Restraint
					if (!AI_mayAssaultFortWithGroup(pLoopPlot))
					{
						continue; // fort-defended and this stack may not storm it; another adjacent city still might be
					}
					// MOD - END - RI - Fort Assault Restraint
					if (AI_potentialEnemy(pLoopPlot->getTeam(), pLoopPlot))
					{
						//if (!atPlot(pLoopPlot) && ((bFollow) ? canMoveInto(pLoopPlot, /*bAttack*/ true, /*bDeclareWar*/ true) : (generatePath(pLoopPlot, 0, true, &iPathTurns) && (iPathTurns <= iRange))))
						if (!atPlot(pLoopPlot) && getGroup()->canMoveOrAttackInto(pLoopPlot, true, true))
						{
							// K-Mod
							if (iPowerThreshold < 0)
							{
								// basic threshold calculation.
								CvCity* pCity = pLoopPlot->getPlotCity();
								// This automatic threshold calculation is used by AI_follow; and so we can't assume this unit is the head of the group.
								// ... But I think it's fair to assume that if our group has any bombard, it the head unit will have it.
								if (getGroup()->getHeadUnit()->bombardRate() > 0)
								{
									// if we can bombard, then we should do a rough calculation to give us a 'skip bombard' threshold.
									iPowerThreshold = ((GC.getMAX_CITY_DEFENSE_DAMAGE()-pCity->getDefenseDamage()) * GC.getBBAI_SKIP_BOMBARD_BASE_STACK_RATIO() + pCity->getDefenseDamage() * GC.getBBAI_SKIP_BOMBARD_MIN_STACK_RATIO()) / std::max(1, GC.getMAX_CITY_DEFENSE_DAMAGE());
								}
								else
								{
									// if we have no bombard ability - just use the minimum threshold
									iPowerThreshold = GC.getBBAI_SKIP_BOMBARD_MIN_STACK_RATIO();
								}
								FAssert(iPowerThreshold >= GC.getBBAI_ATTACK_CITY_STACK_RATIO());
							}
							// K-Mod end

							if (getGroup()->AI_compareStacks(pLoopPlot, true) >= iPowerThreshold)
							{
								pCityPlot = pLoopPlot;
							}
						}
					}
					break; // there can only be one.
				}
			}
		}
	}

	if (pCityPlot != NULL)
	{
		if( gUnitLogLevel >= 1 && pCityPlot->getPlotCity() != NULL )
		{
			logBBAI("    Stack for player %d (%S) decides to attack city %S with stack ratio %d", getOwner(), GET_PLAYER(getOwnerINLINE()).getCivilizationDescription(0), pCityPlot->getPlotCity()->getName(0).GetCString(), getGroup()->AI_compareStacks(pCityPlot, true) );
			logBBAI("    City %S has defense modifier %d, %d with ignore building", pCityPlot->getPlotCity()->getName(0).GetCString(), pCityPlot->getPlotCity()->getDefenseModifier(false), pCityPlot->getPlotCity()->getDefenseModifier(true) );
		}

		FAssert(!atPlot(pCityPlot));
		AI_considerDOW(pCityPlot);
		getGroup()->pushMission(MISSION_MOVE_TO, pCityPlot->getX_INLINE(), pCityPlot->getY_INLINE(), pCityPlot->isVisibleEnemyDefender(this) ? MOVE_DIRECT_ATTACK : 0);
		return true;
	}

	return false;
}

bool CvUnitAI::AI_moveIntoCity(int iRange)
{
    PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	int iSearchRange = iRange;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iDX, iDY;

	FAssert(canMove());

	iBestValue = 0;
	pBestPlot = NULL;
	
	if (plot()->isCity())
	{
	    return false;
	}

	iSearchRange = AI_searchRange(iRange);

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			
			if (pLoopPlot != NULL)
			{
				if (AI_plotValid(pLoopPlot) && (!isEnemy(pLoopPlot->getTeam(), pLoopPlot)))
				{
					if (pLoopPlot->isCity() || (pLoopPlot->isCity(true)))
					{
                        if (canMoveInto(pLoopPlot, false) && (generatePath(pLoopPlot, 0, true, &iPathTurns, 1) && (iPathTurns <= 1)))
                        {
                            iValue = 1;
                            if (pLoopPlot->getPlotCity() != NULL)
                            {
                                 iValue += pLoopPlot->getPlotCity()->getPopulation();                                
                            }
                            
                            if (iValue > iBestValue)
                            {
                                iBestValue = iValue;
                                pBestPlot = getPathEndTurnPlot();
                                FAssert(!atPlot(pBestPlot));
                            }
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}

//bolsters the culture of the weakest city.
//returns true if a mission is pushed.
/* disabled by K-Mod. (not currently used)
bool CvUnitAI::AI_artistCultureVictoryMove()
{
    bool bGreatWork = false;
    bool bJoin = true;

    if (!(GET_PLAYER(getOwnerINLINE()).AI_isDoVictoryStrategy(AI_VICTORY_CULTURE1)))
    {
        return false;        
    }
    
    if (GET_PLAYER(getOwnerINLINE()).AI_isDoVictoryStrategy(AI_VICTORY_CULTURE3))
    {
        //Great Work
        bGreatWork = true;
    }

	int iCultureCitiesNeeded = GC.getGameINLINE().culturalVictoryNumCultureCities();
	FAssertMsg(iCultureCitiesNeeded > 0, "CultureVictory Strategy should not be true");

	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	CvCity* pBestCity;
	SpecialistTypes eBestSpecialist;
	int iLoop, iValue, iBestValue;

	pBestPlot = NULL;
	eBestSpecialist = NO_SPECIALIST;

	pBestCity = NULL;
	
	iBestValue = 0;
	iLoop = 0;
	
	int iTargetCultureRank = iCultureCitiesNeeded;
	while (iTargetCultureRank > 0 && pBestCity == NULL)
	{
		for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
		{
			// BBAI efficiency: check same area
			if ((pLoopCity->area() == area()) && AI_plotValid(pLoopCity->plot()))
			{
				// instead of commerce rate rank should use the culture on tile...
				if (pLoopCity->findCommerceRateRank(COMMERCE_CULTURE) == iTargetCultureRank)
				{
					// if the city is a fledgling, probably building culture, try next higher city
					if (pLoopCity->getCultureLevel() < 2)
					{
						break;
					}
					
					// if we cannot path there, try the next higher culture city
					if (!generatePath(pLoopCity->plot(), 0, true))
					{
						break;
					}

					pBestCity = pLoopCity;
					pBestPlot = pLoopCity->plot();
					if (bGreatWork)
					{
						if (canGreatWork(pBestPlot))
						{
							break;
						}
					}

					for (int iI = 0; iI < GC.getNumSpecialistInfos(); iI++)
					{
						if (canJoin(pBestPlot, ((SpecialistTypes)iI)))
						{
							//iValue = pLoopCity->AI_specialistValue(((SpecialistTypes)iI), pLoopCity->AI_avoidGrowth(), false);
							iValue = pLoopCity->AI_permanentSpecialistValue((SpecialistTypes)iI); // K-Mod

							if (iValue > iBestValue)
							{
								iBestValue = iValue;
								eBestSpecialist = ((SpecialistTypes)iI);
							}
						}
					}

					if (eBestSpecialist == NO_SPECIALIST)
					{
						bJoin = false;
						if (canGreatWork(pBestPlot))
						{
							bGreatWork = true; 
							break;                        
						}
						bGreatWork = false;
					}
					break;
				}
			}
		}
	
		iTargetCultureRank--;
	}


	FAssertMsg(bGreatWork || bJoin, "This wasn't a Great Artist");
	
	if (pBestCity == NULL)
	{
	    //should try to airlift there...
	    return false;
	}


    if (atPlot(pBestPlot))
    {
        if (bGreatWork)
        {
            getGroup()->pushMission(MISSION_GREAT_WORK);
            return true;
        }
        if (bJoin)
        {
            getGroup()->pushMission(MISSION_JOIN, eBestSpecialist);
            return true;
        }
        FAssert(false);
        return false;		    
    }
    else
    {
        FAssert(!atPlot(pBestPlot));
        getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
        return true;
    }
} */

bool CvUnitAI::AI_poach()
{
	CvPlot* pLoopPlot;
	int iX, iY;
	
	int iBestPoachValue = 0;
	CvPlot* pBestPoachPlot = NULL;
	TeamTypes eBestPoachTeam = NO_TEAM;
	
	if (!GC.getGameINLINE().isOption(GAMEOPTION_AGGRESSIVE_AI))
	{
		return false;
	}
	
	if (GET_TEAM(getTeam()).getNumMembers() > 1)
	{
		return false;
	}
	
	int iNoPoachRoll = GET_PLAYER(getOwnerINLINE()).AI_totalUnitAIs(UNITAI_WORKER);
	iNoPoachRoll += GET_PLAYER(getOwnerINLINE()).getNumCities();
	iNoPoachRoll = std::max(0, (iNoPoachRoll - 1) / 2);
	if (GC.getGameINLINE().getSorenRandNum(iNoPoachRoll, "AI Poach") > 0)
	{
		return false;
	}

	if (GET_TEAM(getTeam()).getAnyWarPlanCount(true) > 0)
	{
		return false;
	}
	
	FAssert(canAttack());
	
	
	
	int iRange = 1;
	//Look for a unit which is non-combat
	//and has a capture unit type
	for (iX = -iRange; iX <= iRange; iX++)
	{
		for (iY = -iRange; iY <= iRange; iY++)
		{
			if (iX != 0 && iY != 0)
			{
				pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iX, iY);
				if ((pLoopPlot != NULL) && (pLoopPlot->getTeam() != getTeam()) && pLoopPlot->isVisible(getTeam(), false))
				{
					int iPoachCount = 0;
					int iDefenderCount = 0;
					CvUnit* pPoachUnit = NULL;
					CLLNode<IDInfo>* pUnitNode = pLoopPlot->headUnitNode();
					while (pUnitNode != NULL)
					{
						CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
						pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);
						if ((pLoopUnit->getTeam() != getTeam())
							&& GET_TEAM(getTeam()).canDeclareWar(pLoopUnit->getTeam()))
						{
							if (!pLoopUnit->canDefend())
							{
								if (pLoopUnit->getCaptureUnitType(getCivilizationType()) != NO_UNIT)
								{
									iPoachCount++;
									pPoachUnit = pLoopUnit;						
								}
							}
							else
							{
								iDefenderCount++;
							}
						}
					}
					
					if (pPoachUnit != NULL)
					{
						if (iDefenderCount == 0)
						{
							int iValue = iPoachCount * 100;
							iValue -= iNoPoachRoll * 25;
							if (iValue > iBestPoachValue)
							{
								iBestPoachValue = iValue;
								pBestPoachPlot = pLoopPlot;
								eBestPoachTeam = pPoachUnit->getTeam();
							}
						}
					}
				}
			}
		}
	}
	
	if (pBestPoachPlot != NULL)
	{
		//No war roll.
		if (!GET_TEAM(getTeam()).AI_performNoWarRolls(eBestPoachTeam))
		{
			GET_TEAM(getTeam()).declareWar(eBestPoachTeam, true, WARPLAN_LIMITED);
			
			FAssert(!atPlot(pBestPoachPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPoachPlot->getX_INLINE(), pBestPoachPlot->getY_INLINE(), MOVE_DIRECT_ATTACK);
			return true;
		}
		
	}
	
	return false;
}

// K-Mod. I've rewriten most of this function.
bool CvUnitAI::AI_choke(int iRange, bool bDefensive, int iFlags)
{
	PROFILE_FUNC();

	int iPercentDefensive;
	{
		int iDefCount = 0;
		CLLNode<IDInfo>* pUnitNode = getGroup()->headUnitNode();
		CvUnit* pLoopUnit = NULL;

		while (pUnitNode != NULL)
		{
			pLoopUnit = ::getUnit(pUnitNode->m_data);
			iDefCount += pLoopUnit->noDefensiveBonus() ? 0 : 1;

			pUnitNode = getGroup()->nextUnitNode(pUnitNode);
		}
		iPercentDefensive = 100 * iDefCount / getGroup()->getNumUnits();
	}

	CvPlot* pBestPlot = 0;
	CvPlot* pEndTurnPlot = 0;
	int iBestValue = 0;
	for (int iX = -iRange; iX <= iRange; iX++)
	{
		for (int iY = -iRange; iY <= iRange; iY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iX, iY);
			if (pLoopPlot && isEnemy(pLoopPlot->getTeam()) && !pLoopPlot->isVisibleEnemyUnit(this))
			{
				int iPathTurns;
				if (pLoopPlot->getWorkingCity() && generatePath(pLoopPlot, iFlags, true, &iPathTurns, iRange))
				{
					FAssert(pLoopPlot->getWorkingCity()->getTeam() == pLoopPlot->getTeam());
					//int iValue = (bDefensive ? pLoopPlot->defenseModifier(getTeam(), false) : -15);
					//int iValue = bDefensive ? pLoopPlot->defenseModifier(getTeam(), false) - 15 : 0; // K-Mod
					// MOD - START - RI - Fort Aid AI
					int iValue = bDefensive ? pLoopPlot->defenseModifier(getTeam(), false) + pLoopPlot->AI_improvementAidStrengthEstimate(this) - 15 : 0;
					// MOD - END - RI - Fort Aid AI
					if (pLoopPlot->getBonusType(getTeam()) != NO_BONUS)
					{
						iValue = GET_PLAYER(pLoopPlot->getOwnerINLINE()).AI_bonusVal(pLoopPlot->getBonusType(), 0);
					}
					
					iValue += pLoopPlot->getYield(YIELD_PRODUCTION) * 9; // was 10
					iValue += pLoopPlot->getYield(YIELD_FOOD) * 12; // was 10
					iValue += pLoopPlot->getYield(YIELD_COMMERCE) * 5;

					if (atPlot(pLoopPlot) && canPillage(pLoopPlot))
					{
						iValue += AI_pillageValue(pLoopPlot, 0) / (bDefensive ? 2 : 1);
					}

					if (iValue > 0)
					{
						//iValue *= (bDefensive ? 25 : 50) + iPercentDefensive * pLoopPlot->defenseModifier(getTeam(), false) / 100;
						// MOD - START - RI - Fort Aid AI
						iValue *= (bDefensive ? 25 : 50) + iPercentDefensive * (pLoopPlot->defenseModifier(getTeam(), false) + pLoopPlot->AI_improvementAidStrengthEstimate(this)) / 100;
						// MOD - END - RI - Fort Aid AI

						if (bDefensive)
						{
							// for defensive, we care a lot about path turns
							iValue *= 10;
							iValue /= std::max(1, iPathTurns);
						}
						else
						{
							// otherwise we just want to block as many tiles as possible
							iValue *= 10;
							iValue /= std::max(1, pLoopPlot->getNumDefenders(getOwnerINLINE()) + (pLoopPlot == plot() ? 0 : getGroup()->getNumUnits()));
						}

						if (iValue > iBestValue)
						{
							pBestPlot = pLoopPlot;
							pEndTurnPlot = getPathEndTurnPlot();
							iBestValue = iValue;
						}
					}
				}
			}
		}
	}
	if (pBestPlot)
	{
		FAssert(pBestPlot->getWorkingCity());
		CvPlot* pChokedCityPlot = pBestPlot->getWorkingCity()->plot();
		if (atPlot(pBestPlot))
		{
			FAssert(atPlot(pEndTurnPlot));
			// MOD - START - RI - Prudent Fort Pillage
			AI_scrubAdjacentForts(iFlags);
			//if (canPillage(plot()))
			if (canPillage(plot()) && !AI_isFortWorthHolding(plot()) && !AI_isImprovementWorthSparing(plot(), plot()->getImprovementType())) // MOD - RI - Spare Unique Improvements
			// MOD - END - RI - Prudent Fort Pillage
				getGroup()->pushMission(MISSION_PILLAGE, -1, -1, iFlags, false, false, MISSIONAI_CHOKE, pChokedCityPlot);
			else
				// MOD - START - Ranged Strike AI
				//getGroup()->pushMission(MISSION_SKIP, -1, -1, iFlags, false, false, MISSIONAI_CHOKE, pChokedCityPlot);
				AI_rangeAttackOrSkip(iFlags, false, false, MISSIONAI_CHOKE, pChokedCityPlot);
				// MOD - END - Ranged Strike AI

			return true;
		}
		else
		{
			FAssert(!atPlot(pEndTurnPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pEndTurnPlot->getX(), pEndTurnPlot->getY(), iFlags, false, false, MISSIONAI_CHOKE, pChokedCityPlot);
			return true;
		}
	}
	
	return false;
}

bool CvUnitAI::AI_solveBlockageProblem(CvPlot* pDestPlot, bool bDeclareWar)
{
	PROFILE_FUNC();

	FAssert(pDestPlot != NULL);
	

	if (pDestPlot != NULL)
	{
		FAStarNode* pStepNode;
		
		CvPlot* pSourcePlot = plot();

		if (gDLL->getFAStarIFace()->GeneratePath(&GC.getStepFinder(), pSourcePlot->getX_INLINE(), pSourcePlot->getY_INLINE(), pDestPlot->getX_INLINE(), pDestPlot->getY_INLINE(), false, 0, true))
		{
			pStepNode = gDLL->getFAStarIFace()->GetLastNode(&GC.getStepFinder());

			while (pStepNode != NULL)
			{
				CvPlot* pStepPlot = GC.getMapINLINE().plotSorenINLINE(pStepNode->m_iX, pStepNode->m_iY);
				if (canMoveOrAttackInto(pStepPlot) && generatePath(pStepPlot, 0, true))
				{
					if (bDeclareWar && pStepNode->m_pPrev != NULL)
					{
						CvPlot* pPlot = GC.getMapINLINE().plotSorenINLINE(pStepNode->m_pPrev->m_iX, pStepNode->m_pPrev->m_iY);
						if (pPlot->getTeam() != NO_TEAM)
						{
							if (!canMoveInto(pPlot, true, true))
							{
								if (!isPotentialEnemy(pPlot->getTeam(), pPlot))
								{									
									CvTeamAI& kTeam = GET_TEAM(getTeam());
									if (kTeam.canDeclareWar(pPlot->getTeam()))
									{
										WarPlanTypes eWarPlan = WARPLAN_LIMITED;
										WarPlanTypes eExistingWarPlan = kTeam.AI_getWarPlan(pDestPlot->getTeam());
										if (eExistingWarPlan != NO_WARPLAN)
										{
											if ((eExistingWarPlan == WARPLAN_TOTAL) || (eExistingWarPlan == WARPLAN_PREPARING_TOTAL))
											{
												eWarPlan = WARPLAN_TOTAL;
											}

											if (!kTeam.isAtWar(pDestPlot->getTeam()))
											{
												kTeam.AI_setWarPlan(pDestPlot->getTeam(), NO_WARPLAN);
											}
										}
										kTeam.AI_setWarPlan(pPlot->getTeam(), eWarPlan, true);
										//return (AI_targetCity());
										return AI_goToTargetCity(MOVE_AVOID_ENEMY_WEIGHT_2 | MOVE_DECLARE_WAR); // K-Mod / BBAI
									}
								}
							}
						}
					}
					// MOD - START - RI - Fort Assault Restraint
					//if (pStepPlot->isVisibleEnemyUnit(this))
					if (pStepPlot->isVisibleEnemyUnit(this) && AI_mayAssaultFortWithGroup(pStepPlot))
					// MOD - END - RI - Fort Assault Restraint
					{
						FAssert(canAttack());
						CvPlot* pBestPlot = pStepPlot;
						//To prevent puppeteering attempt to barge through
						//if quite close
						if (getPathFinder().GetPathTurns() > 3)
						{
							pBestPlot = getPathEndTurnPlot();
						}

						FAssert(!atPlot(pBestPlot));
						getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_DIRECT_ATTACK);
						return true;						
					}
				}
				pStepNode = pStepNode->m_pParent;
			}
		}
	}

	return false;
}

int CvUnitAI::AI_calculatePlotWorkersNeeded(CvPlot* pPlot, BuildTypes eBuild)
{
	int iBuildTime = pPlot->getBuildTime(eBuild) - pPlot->getBuildProgress(eBuild);
	int iWorkRate = workRate(true);
	
	if (iWorkRate <= 0)
	{
		FAssert(false);
		return 1;
	}
	int iTurns = iBuildTime / iWorkRate;
	
	if (iBuildTime > (iTurns * iWorkRate))
	{
		iTurns++;
	}
	
	int iNeeded = std::max(1, (iTurns + 2) / 3);
	
	/********************************************************************************/
	/* 	BETTER_BTS_AI_MOD						7/31/08				jdog5000	*/
	/* 																			*/
	/* 	Bugfix																	*/
	/********************************************************************************/
	//if (pPlot->getBonusType() != NO_BONUS)
	if (pPlot->getNonObsoleteBonusType(getTeam()) != NO_BONUS)
	{
		iNeeded *= 2;		
	}
	/********************************************************************************/
	/* 	BETTER_BTS_AI_MOD						END								*/
	/********************************************************************************/

	return iNeeded;
	
}

bool CvUnitAI::AI_canGroupWithAIType(UnitAITypes eUnitAI) const
{
	if (eUnitAI != AI_getUnitAIType())
	{
		switch (eUnitAI)
		{
		case (UNITAI_ATTACK_CITY):
			if (plot()->isCity() && (GC.getGame().getGameTurn() - plot()->getPlotCity()->getGameTurnAcquired()) <= 1)
			{
				return false;
			}
			break;
		default:
			break;
		}
	}

	return true;
}



bool CvUnitAI::AI_allowGroup(const CvUnit* pUnit, UnitAITypes eUnitAI) const
{
	CvSelectionGroup* pGroup = pUnit->getGroup();
	CvPlot* pPlot = pUnit->plot();

	if (pUnit == this)
	{
		return false;
	}

	if (!pUnit->isGroupHead())
	{
		return false;
	}

	if (pGroup == getGroup())
	{
		return false;
	}

	if (pUnit->isCargo())
	{
		return false;
	}

	if (pUnit->AI_getUnitAIType() != eUnitAI)
	{
		return false;
	}

	switch (pGroup->AI_getMissionAIType())
	{
	case MISSIONAI_GUARD_CITY:
		// do not join groups that are guarding cities
		// intentional fallthrough
	case MISSIONAI_LOAD_SETTLER:
	case MISSIONAI_LOAD_ASSAULT:
	case MISSIONAI_LOAD_SPECIAL:
		// do not join groups that are loading into transports (we might not fit and get stuck in loop forever)
		return false;
		break;
	default:
		break;
	}

	if (pGroup->getActivityType() == ACTIVITY_HEAL)
	{
		// do not attempt to join groups which are healing this turn
		// (healing is cleared every turn for automated groups, so we know we pushed a heal this turn)
		return false;
	}

	if (!canJoinGroup(pPlot, pGroup))
	{
		return false;
	}

	if (eUnitAI == UNITAI_SETTLE)
	{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      08/20/09                                jdog5000      */
/*                                                                                              */
/* Unit AI, Efficiency                                                                          */
/************************************************************************************************/
		//if (GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(pPlot, 3) > 0)
		if (GET_PLAYER(getOwnerINLINE()).AI_getAnyPlotDanger(pPlot, 3))
		{
			return false;
		}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
	}
	else if (eUnitAI == UNITAI_ASSAULT_SEA)
	{
		if (!pGroup->hasCargo())
		{
			return false;
		}
	}

	if ((getGroup()->getHeadUnitAI() == UNITAI_CITY_DEFENSE))
	{
		if (plot()->isCity() && (plot()->getTeam() == getTeam()) && plot()->getBestDefender(getOwnerINLINE())->getGroup() == getGroup())
		{
			return false;
		}
	}

	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		CvPlot* pTargetPlot = pGroup->AI_getMissionAIPlot();

		if (pTargetPlot != NULL)
		{
			if (pTargetPlot->isOwned())
			{
				if (isPotentialEnemy(pTargetPlot->getTeam(), pTargetPlot))
				{
					//Do not join groups which have debarked on an offensive mission
					return false;
				}
			}
		}
	}

	if (pUnit->getInvisibleType() != NO_INVISIBLE)
	{
		if (getInvisibleType() == NO_INVISIBLE)
		{
			return false;
		}
	}

	return true;
}

void CvUnitAI::read(FDataStreamBase* pStream)
{
	CvUnit::read(pStream);

	uint uiFlag=0;
	pStream->Read(&uiFlag);	// flags for expansion

	pStream->Read(&m_iBirthmark);

	pStream->Read((int*)&m_eUnitAIType);
	pStream->Read(&m_iAutomatedAbortTurn);

	// MOD - START - RI - Trapped Ship
	pStream->Read(&m_iTrappedSinceTurn);
	pStream->Read(&m_iTrappedLastTurn);
	// MOD - END - RI - Trapped Ship
}


void CvUnitAI::write(FDataStreamBase* pStream)
{
	CvUnit::write(pStream);

	uint uiFlag=0;
	pStream->Write(uiFlag);		// flag for expansion

	pStream->Write(m_iBirthmark);

	pStream->Write(m_eUnitAIType);
	pStream->Write(m_iAutomatedAbortTurn);

	// MOD - START - RI - Trapped Ship
	pStream->Write(m_iTrappedSinceTurn);
	pStream->Write(m_iTrappedLastTurn);
	// MOD - END - RI - Trapped Ship
}

// Private Functions...

// Lead From Behind, by UncutDragon, edited for K-Mod
void CvUnitAI::LFBgetBetterAttacker(CvUnit** ppAttacker, const CvPlot* pPlot, bool bPotentialEnemy, int& iAIAttackOdds, int& iAttackerValue)
{
	CvUnit* pDefender = pPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), this, !bPotentialEnemy, bPotentialEnemy);

	int iOdds;
	int iValue = LFBgetAttackerRank(pDefender, iOdds);

	// Combat odds are out of 1000, but the AI routines need odds out of 100, and when called from AI_getBestGroupAttacker
	// we return this value. Note that I'm not entirely sure if/how that return value is actually used ... but just in case I
	// want to make sure I'm returning something consistent with what was there before
	int iAIOdds = (iOdds + 5) / 10;
	iAIOdds += GET_PLAYER(getOwnerINLINE()).AI_getAttackOddsChange();
	iAIOdds = std::max(1, std::min(iAIOdds, 99));

	if (collateralDamage() > 0)
	{
		int iPossibleTargets = std::min((pPlot->getNumVisibleEnemyDefenders(this) - 1), collateralDamageMaxUnits());

		if (iPossibleTargets > 0)
		{
			iValue *= (100 + ((collateralDamage() * iPossibleTargets) / 5));
			iValue /= 100;
		}
	}

	// Nothing to compare against - we're obviously better
	if (!(*ppAttacker))
	{
		(*ppAttacker) = this;
		iAIAttackOdds = iAIOdds;
		iAttackerValue = iValue;
		return;
	}

	// Compare our adjusted value with the current best
	if (iValue > iAttackerValue)
	{
		(*ppAttacker) = this;
		iAIAttackOdds = iAIOdds;
		iAttackerValue = iValue;
	}
}



// MOD - START - Advanced Automations
/************************************************************************************************/
/* Afforess	                  Start		 06/20/10                                               */
/*                                                                                              */
/*                                                                                              */
/************************************************************************************************/

// Note from Ungomma (2012-07-17): I am not sure this is necessary, K-Mod has good hurry logic and this one "avoids using great people" anyway.
// Note from Josh (2012-07-26): I agree

/*
bool CvUnitAI::AI_caravan(bool bAnyCity)
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	CvPlot* pBestPlot;
	CvPlot* pBestHurryPlot;
	bool bHurry;
	int iTurnsLeft;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iLoop;
	int iNumCities = GET_PLAYER(getOwnerINLINE()).getNumCities();

	iBestValue = 0;
	pBestPlot = NULL;
	pBestHurryPlot = NULL;

	//Avoid using Great People
	if (getUnitInfo().getProductionCost() < 0)
	{
		return false;
	}
	
	for (pLoopCity = GET_PLAYER(getOwnerINLINE()).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(getOwnerINLINE()).nextCity(&iLoop))
	{
		if ((pLoopCity->area() == area()) && AI_plotValid(pLoopCity->plot()))
		{
			if ( canHurry(pLoopCity->plot()))
			{
				if (!(pLoopCity->plot()->isVisibleEnemyUnit(this)))
				{
					if (generatePath(pLoopCity->plot(), MOVE_SAFE_TERRITORY, true, &iPathTurns))
					{
						bHurry = false;

						if (!bAnyCity)
						{
							if (pLoopCity->findPopulationRank() >= ((iNumCities * 2) / 3))
							{
								int iPopulation = pLoopCity->getPopulation();
								int iEmpirePop = GET_PLAYER(getOwnerINLINE()).getTotalPopulation();
								int iAvgPop = iEmpirePop / iNumCities;
								if (iPopulation < ((iAvgPop * 2) / 3))
								{
									bHurry = true;
								}
							}
						}

						if (bHurry || bAnyCity)
						{
							iTurnsLeft = pLoopCity->getProductionTurnsLeft();

							iTurnsLeft -= iPathTurns;
							int iMinTurns = 2;
							iMinTurns *= GC.getGameSpeedInfo(GC.getGameINLINE().getGameSpeedType()).getAnarchyPercent();
							iMinTurns /= 100;
							if (iTurnsLeft > iMinTurns)
							{
								iValue = iTurnsLeft;

								if (iValue > iBestValue)
								{
									iBestValue = iValue;
									pBestPlot = getPathEndTurnPlot();
									pBestHurryPlot = pLoopCity->plot();
								}
							}
						}
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestHurryPlot != NULL))
	{
		if (atPlot(pBestHurryPlot))
		{
			getGroup()->pushMission(MISSION_HURRY);
			return true;
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_SAFE_TERRITORY, false, false, MISSIONAI_HURRY, pBestHurryPlot);
			return true;
		}
	}

	return false;
}
*/

// MOD - START - Improved Automations
bool CvUnitAI::AI_AutomatedPillage(int iBonusValueThreshold)
{
	PROFILE_FUNC();
	
	FAssertMsg(isHuman(), "should not be called for AI's");

	int iOddsThreshold = 75; // TODO: Make this depend on personality?

	CvPlot* pBestPlot = NULL;
	CvPlot* pBestPillagePlot = NULL;
	int iBestValue = 0;

	for (int iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (AI_plotValid(pLoopPlot) && canPillage(pLoopPlot))
		{
			if (potentialWarAction(pLoopPlot))
			{
				int iBaseValue = AI_pillageValue(pLoopPlot, iBonusValueThreshold);
				iBaseValue *= 1000;

				// Prefer to pillage enemy players, not barbarians
				if (pLoopPlot->getOwnerINLINE() == BARBARIAN_PLAYER)
				{
					iBaseValue /= 4;
				}

				int iMaxWorthwhileDistance = -1; // The maximum distance this plot can be and still beat the best value

				// Check if there's no way this is better than our current best value
				if (iBestValue > 0)
				{
					iMaxWorthwhileDistance = iBaseValue / iBestValue - 1;
					if (stepDistance(pLoopPlot, plot()) > iMaxWorthwhileDistance)
					{
						// Even as the crow flies this is too far away to be worth it
						continue;
					}
				}

				// Don't go after plots with more units than our group has
				if (pLoopPlot->isVisibleEnemyUnit(this))
				{
					if (pLoopPlot->getNumVisibleEnemyDefenders(this) > getGroup()->getNumUnits())
					{
						continue;
					}
				}

				if (GET_PLAYER(getOwnerINLINE()).AI_plotTargetMissionAIs(pLoopPlot, MISSIONAI_PILLAGE, getGroup(), iMaxWorthwhileDistance) == 0)
				{
					int iPathTurns;
					if (generatePath(pLoopPlot, 0, true, &iPathTurns, iMaxWorthwhileDistance))
					{
						int iValue = iBaseValue / (iPathTurns + 1);
						if (iValue <= iBestValue)
						{
							continue;
						}

						// if not at war with this plot owner, then devalue plot if we already inside this owner's borders
						// (because declaring war will pop us some unknown distance away)
						if (!isEnemy(pLoopPlot->getTeam()) && plot()->getTeam() == pLoopPlot->getTeam())
						{
							iValue /= 10;
							if (iValue <= iBestValue)
							{
								continue;
							}
						}

						if (pLoopPlot->isVisibleEnemyUnit(this))
						{
							int iOdds = AI_getWeightedOdds(pLoopPlot, false);
							if (iOdds < iOddsThreshold)
							{
								continue;
							}

							// Scale the value by our odds of victory (we intentionally do this twice to amplify the effect)
							iValue *= iOdds;
							iValue /= 100;
							iValue *= iOdds;
							iValue /= 100;

							if (iValue <= iBestValue)
							{
								continue;
							}
						}

						iBestValue = iValue;
						pBestPlot = getPathEndTurnPlot();
						pBestPillagePlot = pLoopPlot;
					}
				}
			}
		}
	}

	if ((pBestPlot != NULL) && (pBestPillagePlot != NULL))
	{
		if (atPlot(pBestPillagePlot) && !isEnemy(pBestPillagePlot->getTeam()))
		{
			return false;
		}
		
		if (atPlot(pBestPillagePlot))
		{
			if (isEnemy(pBestPillagePlot->getTeam()))
			{
				getGroup()->pushMission(MISSION_PILLAGE, -1, -1, 0, false, false, MISSIONAI_PILLAGE, pBestPillagePlot);
				return true;
			}
		}
		else
		{
			FAssert(!atPlot(pBestPlot));
			getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), 0, false, false, MISSIONAI_PILLAGE, pBestPillagePlot);
			return true;
		}
	}

	return false;
}
// MOD - END - Improved Automations

void CvUnitAI::AI_searchAndDestroyMove()
{
	PROFILE_FUNC();

	if (AI_goody(4))
	{
		return;
	}
	
	if (AI_heal())
	{
		return;
	}
	
	if (AI_huntRange(1, 20, false, 10))
	{
		return;
	}
	
	if (AI_huntRange(2, 40, false, 15))
	{
		return;
	}
	
	if (AI_exploreRange(2))
	{
		return;
	}
	
	if (AI_huntRange(3, 60, false, 10))
	{
		return;
	}

	if (AI_exploreRange(3))
	{
		return;
	}

	if (AI_patrol())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}

bool CvUnitAI::AI_huntRange(int iRange, int iOddsThreshold, bool bStayInBorders, int iMinValue)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	int iSearchRange;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iDX, iDY;

	iSearchRange = iRange;

	iBestValue = iMinValue;
	pBestPlot = NULL;


	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (AI_plotValid(pLoopPlot))
				{
					if (!bStayInBorders || (pLoopPlot->getOwnerINLINE() == getOwnerINLINE()))
					{
						// MOD - START - RI - Fort Assault Restraint
						//if (pLoopPlot->isVisibleEnemyUnit(this))
						if (pLoopPlot->isVisibleEnemyUnit(this) && AI_mayAssaultFortWithGroup(pLoopPlot))
						// MOD - END - RI - Fort Assault Restraint
						{
							// TODO: Simply pass iRange in as a max path to generatePath?
							if (!atPlot(pLoopPlot) && getGroup()->canMoveInto(pLoopPlot, true) && generatePath(pLoopPlot, 0, true, &iPathTurns) && (iPathTurns <= iRange))
							{
								if (pLoopPlot->getNumVisibleEnemyDefenders(this) <= getGroup()->getNumUnits())
								{
									if (pLoopPlot->getNumVisibleAdjacentEnemyDefenders(this) <= ((getGroup()->getNumUnits() * 3) / 2))
									{
										//iValue = getGroup()->AI_attackOdds(pLoopPlot, true);
										iValue = AI_getWeightedOdds(pLoopPlot, false); // K-Mod

										if (iValue >= iOddsThreshold)
										{
											if (iValue > iBestValue)
											{
												iBestValue = iValue;
												pBestPlot = getPathEndTurnPlot();
												FAssert(!atPlot(pBestPlot));
											}
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_DIRECT_ATTACK, false, false);
		return true;
	}

	return false;
}

void CvUnitAI::AI_cityDefense()
{

	if (AI_returnToBorders())
	{
		return;
	}

	if (AI_rangeAttack())
	{
		return;
	}

	if (AI_guardCityBestDefender())
	{
		return;
	}
	
	if (AI_guardCityMinDefender(false))
	{
		return;
	}
	
	if (AI_leaveAttack(2, 50, 100))
	{
		return;
	}
	
	if (AI_leaveAttack(3, 55, 130))
	{
		return;
	}
	
	if (AI_guardCity())
	{
		return;
	}
	
	if (AI_heal())
	{
		return;
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}

void CvUnitAI::AI_borderPatrol()
{
	PROFILE_FUNC();
	
	bool bStayInBorders = GET_PLAYER(getOwnerINLINE()).isHumanOption(PLAYEROPTION_BORDER_STAY_IN_BORDERS); // MOD - RI - Autoplay Ignores Player Options

	if (AI_returnToBorders())
	{
		return;
	}
	
	if (AI_heal())
	{
		return;
	}
	
	if (AI_huntRange(1, 35, bStayInBorders))
	{
		return;
	}
	
	if (AI_huntRange(2, 40, true))
	{
		return;
	}
	
	if (AI_huntRange(2, 50, bStayInBorders))
	{
		return;
	}
	
	if (AI_huntRange(4, 50, true))
	{
		return;
	}
	
	if (AI_huntRange(6, 60, true))
	{
		return;
	}
	
	if (AI_patrolBorders())
	{
		return;
	}

	if (AI_huntRange(10, 60, true))
	{
		return;
	}
	
	if (!bStayInBorders)
	{
		if (AI_patrol())
		{
			return;
		}
	}

	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}

bool CvUnitAI::AI_returnToBorders()
{
	PROFILE_FUNC();
	
	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	int iPathTurns;
	int iValue;
	int iBestValue;

	iBestValue = 0;
	pBestPlot = NULL;
	
	//Allows the unit to be a maximum of 2 tiles from our borders before ordering him back
	if (plot()->getOwnerINLINE() == getOwnerINLINE())
	{
		return false;
	}
	CvPlot* pAdjacentPlot;
	for (int iI = 0; iI < NUM_DIRECTION_TYPES; iI++)
	{
		pAdjacentPlot = plotDirection(getX_INLINE(), getY_INLINE(), ((DirectionTypes)iI));
		if (pAdjacentPlot != NULL)
		{
			if (pAdjacentPlot->getOwnerINLINE() == getOwnerINLINE())
			{
				return false;
			}
			CvPlot* pAdjacentPlot2;
			for (int iJ = 0; iJ < NUM_DIRECTION_TYPES; iJ++)
			{
				pAdjacentPlot2 = plotDirection(pAdjacentPlot->getX_INLINE(), pAdjacentPlot->getY_INLINE(), ((DirectionTypes)iJ));
				if (pAdjacentPlot2 != NULL)
				{
					if (pAdjacentPlot2->getOwnerINLINE() == getOwnerINLINE())
					{
						return false;
					}
				}
			}
		}
	}

	for (int iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);
		if (AI_plotValid(pLoopPlot))
		{
			if (pLoopPlot->getOwnerINLINE() == getOwnerINLINE())
			{
				if (!pLoopPlot->isVisibleEnemyUnit(this))
				{
					if (generatePath(pLoopPlot, 0, true, &iPathTurns))
					{
						iValue = 1000;
						iValue /= (iPathTurns + 1);

						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestPlot = getPathEndTurnPlot();
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}

//AI_patrolBorders relys heavily on the units current facing direction to determine where the next
//move should be. For example, units facing north should not turn around south, or any southerly
//direction (southwest, southeast) to patrol, since that would cause them to move back and forth 
//in a nonsensical manner. Instead, they should appear to be intelligent, and move around 
//the players borders in a circuit, without turning back or leaving the boundries of 
//the cultural borders. This is not in fact the most optimal method of patroling, but it 
//produces results that make sense to the average human, which is the actual goal, since 
//the AI actually never use this function, only automated human units do.
bool CvUnitAI::AI_patrolBorders()
{
	PROFILE_FUNC();
	
	CvPlot* pBestPlot;
	int iValue;
	int iBestValue;

	iBestValue = 0;
	pBestPlot = NULL;
	
	int iDX, iDY;

	int iSearchRange = baseMoves();

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				//if (getGroup()->canMoveInto(pLoopPlot, false, false, true))
				if (getGroup()->canMoveOrAttackInto(pLoopPlot, false, false, true))
				{
					DirectionTypes eNewDirection = estimateDirection(plot(), pLoopPlot);
					iValue = GC.getGameINLINE().getSorenRandNum(10000, "AI Border Patrol");
					if (pLoopPlot->isBorder(true))
					{
						iValue += GC.getGameINLINE().getSorenRandNum(10000, "AI Border Patrol");
					}
					else if (pLoopPlot->isBorder(false))
					{
						iValue += GC.getGameINLINE().getSorenRandNum(5000, "AI Border Patrol");
					}
					//Avoid heading backwards, we want to circuit our borders, if possible.
					if (eNewDirection == getOppositeDirection(getFacingDirection(false)))
					{
						iValue /= 25;
					}
					else if (isAdjacentDirection(getOppositeDirection(getFacingDirection(false)), eNewDirection))
					{
						iValue /= 10;
					}
					if (pLoopPlot->getOwnerINLINE() != getOwnerINLINE())
					{
						if (GET_PLAYER(getOwnerINLINE()).isHumanOption(PLAYEROPTION_BORDER_STAY_IN_BORDERS)) // MOD - RI - Autoplay Ignores Player Options
						{
							iValue = -1;
						}
						else if (pLoopPlot->getTeam() == getTeam())
						{
							iValue /= 5;
						}
						else
						{
							iValue /= 10;
						}
					}
					if ((getDomainType() == DOMAIN_LAND && pLoopPlot->isWater()) || (getDomainType() == DOMAIN_SEA && !pLoopPlot->isWater()))
					{
						iValue /= 10;
					}
					if (iValue > iBestValue)
					{
						iBestValue = iValue;
						pBestPlot = pLoopPlot;
					}
				}
			}
		}
	}
	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}
	
	return false;
}

void CvUnitAI::AI_automatedPillageMove()
{
	PROFILE_FUNC();

	if (AI_heal(30, 1))
	{
		return;
	}

	if (plot()->isOwned() && plot()->getTeam() != getTeam())
	{
		if (AI_AutomatedPillage(40))
		{
			return;
		}
	}

	if (AI_pillageRange(3, 11))
	{
		return;
	}

	if (AI_pillageRange(1))
	{
		return;
	}

	if (AI_heal(50, 3))
	{
		return;
	}

	if (!isEnemy(plot()->getTeam()))
	{
		if (AI_heal())
		{
			return;
		}
	}

	if (AI_AutomatedPillage(20))
	{
		return;
	}
	
	if ((area()->getAreaAIType(getTeam()) == AREAAI_OFFENSIVE) || isEnemy(plot()->getTeam()))
	{
		if (AI_pillage(20))
		{
			return;
		}
	}

	if (AI_heal())
	{
		return;
	}

	if (AI_AutomatedPillage(0))
	{
		return;
	}
	
	if (AI_retreatToCity())
	{
		return;
	}

	if (AI_safety())
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}


void CvUnitAI::AI_autoAirStrike()
{
	PROFILE_FUNC();

	CvCity* pCity = plot()->getPlotCity();
	CvPlayerAI& kPlayer = GET_PLAYER(getOwnerINLINE());
	CvArea* pArea = area();
	
	//Heal
	if( getDamage() > 0 )
	{
		if (((100*currHitPoints()) / maxHitPoints()) < 50)
		{
			getGroup()->pushMission(MISSION_SKIP);
			return;
		}
	}

	// Attack the invaders!
	if (AI_defendBaseAirStrike())
	{
		return;
	}
	
	// MOD - START - K-Mod Combined Air Combat AI (Ungomma)
	/*
	//Attack enemies in range
	if (AI_defensiveAirStrike())
	{
		return;
	}
	*/
	// MOD - END - K-Mod Combined Air Combat AI (Ungomma)

	//Attack anyone
	if (AI_airStrike())
	{
		return;
	}

	{
		// If no targets, no sense staying in risky place
		if (AI_airOffensiveCity())
		{
			return;
		}

		if( canAirDefend() )
		{
			if (AI_airDefensiveCity())
			{
				return;
			}
		}

		if( healTurns(plot()) > 1 )
		{
			// If very damaged, no sense staying in risky place
			if (AI_airOffensiveCity())
			{
				return;
			}

			if( canAirDefend() )
			{
				if (AI_airDefensiveCity())
				{
					return;
				}
			}
		}
	}

	{
		int iAttackValue = kPlayer.AI_unitValue(getUnitType(), UNITAI_ATTACK_AIR, pArea);
		int iDefenseValue = kPlayer.AI_unitValue(getUnitType(), UNITAI_DEFENSE_AIR, pArea);
		if (iDefenseValue > iAttackValue)
		{
			if (kPlayer.AI_bestAreaUnitAIValue(UNITAI_ATTACK_AIR, pArea) > iAttackValue)
			{
				AI_setUnitAIType(UNITAI_DEFENSE_AIR);
				getGroup()->pushMission(MISSION_SKIP);
				return;	
			}
		}
	}
	
	
	bool bDefensive = false;
	if( pArea != NULL )
	{
		bDefensive = pArea->getAreaAIType(getTeam()) == AREAAI_DEFENSIVE;
	}

	// MOD - START - K-Mod Combined Air Combat AI (Ungomma)
	/*
	{
		if (GC.getGameINLINE().getSorenRandNum(bDefensive ? 3 : 6, "AI Air Attack Move") == 0)
		{
			if( AI_defensiveAirStrike() )
			{
				return;
			}
		}
	}
	*/
	// MOD - END - K-Mod Combined Air Combat AI (Ungomma)

	{
		if (GC.getGameINLINE().getSorenRandNum(4, "AI Air Attack Move") == 0)
		{
			// only moves unit in a fort
			if (AI_travelToUpgradeCity())
			{
				return;
			}
		}
	}

	// MOD - START - K-Mod Combined Air Combat AI (Ungomma)
	/*
	// Support ground attacks
	if (canAirBomb(NULL))
	{
		if (AI_airBombDefenses())
		{
			return;
		}

		if (AI_airBombPlots())
		{
			return;
		}
	}
	*/
	// MOD - END - K-Mod Combined Air Combat AI (Ungomma)

	if (AI_airStrike())
	{
		return;
	}

	// MOD - START - K-Mod Combined Air Combat AI (Ungomma)
	// Note from Ungomma (2012-07-17): Should this be merged into AI_airStrike?
	/*
	if (AI_airBombCities())
	{
		return;
	}
	*/
	// MOD - END - K-Mod Combined Air Combat AI (Ungomma)

	if (canAirDefend())
	{
		if( bDefensive || GC.getGameINLINE().getSorenRandNum(2, "AI Air Attack Move") == 0 )
		{
			getGroup()->pushMission(MISSION_AIRPATROL);
			return;
		}
	}
	
	if (canRecon(plot()))
	{
		if (AI_exploreAir())
		{
			return;
		}
	}

	getGroup()->pushMission(MISSION_SKIP);
	return;
}

// MOD - START - K-Mod Combined Air Combat AI (Ungomma)
// Note from Ungomma (2012-07-17): AI_airStike handles attacking cities, is this necessary?
// Note from Josh (2012-07-26): Based on Karadoc's notes I don't think it is
/*
// Returns true if a mission was pushed...
bool CvUnitAI::AI_airBombCities()
{
	//PROFILE_FUNC();

	CvUnit* pDefender;
	CvUnit* pInterceptor;
	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	int iSearchRange;
	int iDamage;
	int iPotentialAttackers;
	int iInterceptProb;
	int iValue;
	int iBestValue;
	int iDX, iDY;

	iSearchRange = airRange();

	iBestValue = (isSuicide() && m_pUnitInfo->getProductionCost() > 0) ? (5 * m_pUnitInfo->getProductionCost()) / 6 : 0;
	pBestPlot = NULL;

	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (getGroup()->canMoveInto(pLoopPlot, true))
				{
					iValue = 0;
					iPotentialAttackers = pLoopPlot->getNumVisibleEnemyDefenders(this);

					if (iPotentialAttackers > 0)
					{
						pDefender = pLoopPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), this, true);

						FAssert(pDefender != NULL);
						FAssert(pDefender->canDefend());

						// XXX factor in air defenses...

						iDamage = airCombatDamage(pDefender);

						iValue = std::max(0, (std::min((pDefender->getDamage() + iDamage), airCombatLimit()) - pDefender->getDamage()));

						iValue += ((((iDamage * collateralDamage()) / 100) * std::min((pLoopPlot->getNumVisibleEnemyDefenders(this) - 1), collateralDamageMaxUnits())) / 2);

						iValue *= (3 + iPotentialAttackers);
						iValue /= 4;

						pInterceptor = bestInterceptor(pLoopPlot);

						if (pInterceptor != NULL)
						{
							iInterceptProb = isSuicide() ? 100 : pInterceptor->currInterceptionProbability();

							iInterceptProb *= std::max(0, (100 - evasionProbability()));
							iInterceptProb /= 100;

							iValue *= std::max(0, 100 - iInterceptProb / 2);
							iValue /= 100;
						}
						
						if (pLoopPlot->isWater())
						{
							iValue *= 2;
						}
						if (pLoopPlot->isCity())
						{
							iValue *= 2;
						}

						if (iValue > iBestValue)
						{
							iBestValue = iValue;
							pBestPlot = pLoopPlot;
							FAssert(!atPlot(pBestPlot));
						}
					}
				}
			}
		}
	}

	if (pBestPlot != NULL)
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}

	return false;
}
*/
// MOD - END - K-Mod Combined Air Combat AI (Ungomma)


void CvUnitAI::AI_shadowMove()
{
	PROFILE_FUNC();

	CvUnit* pTarget = getShadowUnit();

	if (pTarget == NULL)
	{
		getGroup()->setAutomateType(NO_AUTOMATE);
		getGroup()->clearMissionQueue();
		getGroup()->setActivityType(ACTIVITY_AWAKE);
		return;
	}

	if (AI_protectTarget(pTarget))
	{
		return;
	}

	if (AI_moveToTarget(pTarget, true))
	{
		return;
	}

	getGroup()->pushMission(MISSION_SKIP);
}

bool CvUnitAI::AI_moveToTarget(CvUnit* pTarget, bool bForce)
{
	PROFILE_FUNC();
	
	int iPathTurns;
	
	if (atPlot(pTarget->plot()))
	{
		return false;
	}

	int iDX, iDY;

	int iSearchRange = baseMoves();

	if (!bForce)
	{
		for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
		{
			for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
			{
				CvPlot* pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

				if (pLoopPlot == pTarget->plot())
				{
					return false;
				}
			}
		}
	}
	
	if (generatePath(pTarget->plot(), 0, true, &iPathTurns))
	{
		getGroup()->pushMission(MISSION_MOVE_TO, getPathEndTurnPlot()->getX_INLINE(), getPathEndTurnPlot()->getY_INLINE());
		return true;
	}
	
	return false;
}

bool CvUnitAI::AI_protectTarget(CvUnit* pTarget)
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	int iSearchRange;
	int iPathTurns;
	int iValue;
	int iBestValue;
	int iDX, iDY;

	iSearchRange = baseMoves();

	iBestValue = 0;
	pBestPlot = NULL;
	
	int iDanger = GET_PLAYER(getOwnerINLINE()).AI_getPlotDanger(pTarget->plot(), 1, false);
	
	//No Danger
	if (iDanger == 0)
	{
		return false;
	}
	
	//Lots of Danger, Move Ontop of Target to protect it
	else if (iDanger > getGroup()->getNumUnits())
	{
		if (generatePath(pTarget->plot(), 0, true, &iPathTurns))
		{
			getGroup()->pushMission(MISSION_MOVE_TO, getPathEndTurnPlot()->getX_INLINE(), getPathEndTurnPlot()->getY_INLINE());
			return true;
		}
	}

	//Only minimal enemy targets, move to kill them if possible
	else
	{
		for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
		{
			for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
			{
				pLoopPlot = plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);

				if (pLoopPlot != NULL)
				{
					if (AI_plotValid(pLoopPlot))
					{
						{
							// MOD - START - RI - Fort Assault Restraint
							//if (pLoopPlot->isVisibleEnemyUnit(this))
							if (pLoopPlot->isVisibleEnemyUnit(this) && AI_mayAssaultFortWithGroup(pLoopPlot))
							// MOD - END - RI - Fort Assault Restraint
							{
								if (!atPlot(pLoopPlot) && getGroup()->canMoveInto(pLoopPlot, true) && generatePath(pLoopPlot, 0, true, &iPathTurns) && (iPathTurns <= iSearchRange))
								{
									if (pLoopPlot->getNumVisibleEnemyDefenders(this) <= getGroup()->getNumUnits())
									{
										if (pLoopPlot->getNumVisibleAdjacentEnemyDefenders(this) <= ((getGroup()->getNumUnits() * 3) / 2))
										{
											//iValue = getGroup()->AI_attackOdds(pLoopPlot, true);
											iValue = AI_getWeightedOdds(pLoopPlot, false); // K-Mod

											//if (iValue >= AI_finalOddsThreshold(pLoopPlot, 65))
											if (iValue >= 65)
											{
												if (iValue > iBestValue)
												{
													iBestValue = iValue;
													pBestPlot = getPathEndTurnPlot();
													FAssert(!atPlot(pBestPlot));
												}
											}
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}
	
	//Not possible to kill enemies, retreat to target
	if (pBestPlot == NULL)
	{
		if (atPlot(pTarget->plot()))
		{
			getGroup()->pushMission(MISSION_SKIP);
			return true;
		}
		else if (generatePath(pTarget->plot(), 0, true, &iPathTurns))
		{
			getGroup()->pushMission(MISSION_MOVE_TO, getPathEndTurnPlot()->getX_INLINE(), getPathEndTurnPlot()->getY_INLINE());
			return true;
		}
	}
	else
	{
		FAssert(!atPlot(pBestPlot));
		getGroup()->pushMission(MISSION_MOVE_TO, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE(), MOVE_DIRECT_ATTACK, false, false);
		return true;
	}

	return false;
}
/************************************************************************************************/
/* Afforess	                     END                                                            */
/************************************************************************************************/
// MOD - END - Advanced Automations
// Dale - FE: Fighters START
bool CvUnitAI::AI_fighterEngage()
{
	PROFILE_FUNC();
	CvPlot* pLoopPlot;
	CvPlot* pBestPlot;
	CvUnit* pDefender;
	CvUnit* pLoopUnit;
	int iSearchRange;
	int iPotentialAttackers;
	int iValue;
	int iDamage;
	int iBestValue;
	int iDX, iDY;
	CLLNode<IDInfo>* pUnitNode;
	int iCount;

	if (!canFEngage(plot()))
	{
		return false;
	}
	if (currFirepower(NULL, NULL) <= 0)
	{
		return false;
	}
	if (GC.getGameINLINE().getSorenRandNum(10, "Randomness") < 5)
	{
		return false;
	}

	iSearchRange = airRange();
	iBestValue = 0;
	pBestPlot = NULL;
	for (iDX = -(iSearchRange); iDX <= iSearchRange; iDX++)
	{
		for (iDY = -(iSearchRange); iDY <= iSearchRange; iDY++)
		{
			pLoopPlot	= plotXY(getX_INLINE(), getY_INLINE(), iDX, iDY);
			if (pLoopPlot != NULL)
			{
				if (canFEngageAt(plot(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE()))
				{
					iValue = 0;
					iCount = 0;
					pUnitNode = pLoopPlot->headUnitNode();
					while (pUnitNode != NULL)
					{
						pDefender = ::getUnit(pUnitNode->m_data);
						pUnitNode = pLoopPlot->nextUnitNode(pUnitNode);
						pLoopUnit = ::getUnit(pUnitNode->m_data);
						if (pLoopUnit->getGroup()->getActivityType() == ACTIVITY_INTERCEPT)
						{
							if (pDefender->getDomainType() == DOMAIN_AIR)
							{
								iCount++;
							}
						}
					}
					iPotentialAttackers = iCount;
					iValue += iCount;
					if (iPotentialAttackers > 0 || pLoopPlot->isAdjacentTeam(getTeam()))
					{
						pDefender = pLoopPlot->getBestDefender(NO_PLAYER, getOwnerINLINE(), this, true);
						iDamage = std::max(1, ((GC.getCOMBAT_DAMAGE() * (currFirepower(NULL, NULL) + ((currFirepower(NULL, NULL) + pDefender->currFirepower(NULL, NULL) + 1) / 2))) / (pDefender->currFirepower(pLoopPlot, this) + ((currFirepower(NULL, NULL) + pDefender->currFirepower(NULL, NULL) + 1) / 2))));
						iValue += (iDamage * pLoopPlot->getNumVisibleEnemyDefenders(this));
					}
					iValue *= GC.getGameINLINE().getSorenRandNum(5, "AI FEngage");
					if (iValue > iBestValue)
					{
//							for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; ++iPlayer)
//							{
//								gDLL->getInterfaceIFace()->addMessage((PlayerTypes)iPlayer, true, GC.getDefineINT("EVENT_MESSAGE_TIME"), "Got here!", "AS2D_BOMB_FAILS", MESSAGE_TYPE_INFO, GC.getUnitInfo(getUnitType()).getButton(), (ColorTypes)GC.getInfoTypeForString("COLOR_RED"), plot()->getX_INLINE(), plot()->getY_INLINE());
//							}
						iBestValue = iValue;
						pBestPlot = pLoopPlot;
						FAssert(!atPlot(pBestPlot));
					}
				}
			}
		}
	}
	if (pBestPlot != NULL)
	{
		getGroup()->pushMission(MISSION_FENGAGE, pBestPlot->getX_INLINE(), pBestPlot->getY_INLINE());
		return true;
	}
	return false;
}
// Dale - FE: Fighters START