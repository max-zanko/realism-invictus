// teamAI.cpp

#include "CvGameCoreDLL.h"
#include "CvTeamAI.h"
#include "CvPlayerAI.h"
#include "CvRandom.h"
#include "CvGlobals.h"
#include "CvGameCoreUtils.h"
#include "CvMap.h"
#include "CvPlot.h"
#include "CvDLLInterfaceIFaceBase.h"
#include "CvGameAI.h"
#include "CvInfos.h"
#include "FProfiler.h"
#include "CyArgsList.h"
#include "CvDLLPythonIFaceBase.h"

#include "BetterBTSAI.h" // bbai
#include "CvDLLFAStarIFaceBase.h" // K-Mod (currently used in AI_isLandTarget)
#include <numeric> // K-Mod. used in AI_warSpoilsValue


// statics

CvTeamAI* CvTeamAI::m_aTeams = NULL;

void CvTeamAI::initStatics()
{
	m_aTeams = new CvTeamAI[MAX_TEAMS];
	for (int iI = 0; iI < MAX_PLAYERS; iI++)
	{
		m_aTeams[iI].m_eID = ((TeamTypes)iI);
	}
}

void CvTeamAI::freeStatics()
{
	SAFE_DELETE_ARRAY(m_aTeams);
}

// inlined for performance reasons
DllExport CvTeamAI& CvTeamAI::getTeamNonInl(TeamTypes eTeam)
{
	return getTeam(eTeam);
}


// Public Functions...

CvTeamAI::CvTeamAI()
{
	m_aiWarPlanStateCounter = new int[MAX_TEAMS];
	m_aiAtWarCounter = new int[MAX_TEAMS];
	m_aiAtPeaceCounter = new int[MAX_TEAMS];
	m_aiHasMetCounter = new int[MAX_TEAMS];
	m_aiOpenBordersCounter = new int[MAX_TEAMS];
	m_aiDefensivePactCounter = new int[MAX_TEAMS];
	m_aiShareWarCounter = new int[MAX_TEAMS];
	m_aiWarSuccess = new int[MAX_TEAMS];
	m_aiWarSuccessFromBattles = new int[MAX_TEAMS];
	m_aiWarSuccessFromCities = new int[MAX_TEAMS];
	m_aiEnemyPeacetimeTradeValue = new int[MAX_TEAMS];
	m_aiEnemyPeacetimeGrantValue = new int[MAX_TEAMS];
	m_aeWarPlan = new WarPlanTypes[MAX_TEAMS];
	// MOD - START - Border Statistics Cache
	m_aiAdjacentLandPlotsCache = new int[MAX_TEAMS];
	// MOD - END - Border Statistics Cache
	// MOD - START - RI - Human Reputation
	m_aiHumanReputation = new int[MAX_TEAMS];
	// MOD - END - RI - Human Reputation
	// MOD - START - RI - War fatigue
	m_aiRecentWarSuccess = new int[MAX_TEAMS];
	m_aiStalemateTurns = new int[MAX_TEAMS];
	// MOD - END - RI - War fatigue

	AI_reset(true);
}


CvTeamAI::~CvTeamAI()
{
	AI_uninit();

	SAFE_DELETE_ARRAY(m_aiWarPlanStateCounter);
	SAFE_DELETE_ARRAY(m_aiAtWarCounter);
	SAFE_DELETE_ARRAY(m_aiAtPeaceCounter);
	SAFE_DELETE_ARRAY(m_aiHasMetCounter);
	SAFE_DELETE_ARRAY(m_aiOpenBordersCounter);
	SAFE_DELETE_ARRAY(m_aiDefensivePactCounter);
	SAFE_DELETE_ARRAY(m_aiShareWarCounter);
	SAFE_DELETE_ARRAY(m_aiWarSuccess);
	SAFE_DELETE_ARRAY(m_aiWarSuccessFromBattles);
	SAFE_DELETE_ARRAY(m_aiWarSuccessFromCities);
	SAFE_DELETE_ARRAY(m_aiEnemyPeacetimeTradeValue);
	SAFE_DELETE_ARRAY(m_aiEnemyPeacetimeGrantValue);
	// MOD - START - Border Statistics Cache
	SAFE_DELETE_ARRAY(m_aiAdjacentLandPlotsCache);
	// MOD - END - Border Statistics Cache
	// MOD - START - RI - Human Reputation
	SAFE_DELETE_ARRAY(m_aiHumanReputation);
	// MOD - END - RI - Human Reputation
	// MOD - START - RI - War fatigue
	SAFE_DELETE_ARRAY(m_aiRecentWarSuccess);
	SAFE_DELETE_ARRAY(m_aiStalemateTurns);
	// MOD - END - RI - War fatigue
	SAFE_DELETE_ARRAY(m_aeWarPlan);
}


void CvTeamAI::AI_init()
{
	AI_reset(false);

	//--------------------------------
	// Init other game data

}

// K-Mod
void CvTeamAI::AI_initMemory()
{
	// Note. this needs to be done after the map is set. unfortunately, AI_init is called before that happens.
	FAssert(GC.getMapINLINE().numPlotsINLINE() > 0);
	m_aiStrengthMemory.clear();
	m_aiStrengthMemory.resize(GC.getMapINLINE().numPlotsINLINE(), 0);
}
// K-Mod end


void CvTeamAI::AI_uninit()
{
	//m_aiStrengthMemory.clear(); // K-Mod. Clearing the memory will cause problems if the game is still in progress.
}


void CvTeamAI::AI_reset(bool bConstructor)
{
	AI_uninit();

	m_eWorstEnemy = NO_TEAM;

	for (int iI = 0; iI < MAX_TEAMS; iI++)
	{
		m_aiWarPlanStateCounter[iI] = 0;
		m_aiAtWarCounter[iI] = 0;
		m_aiAtPeaceCounter[iI] = 0;
		m_aiHasMetCounter[iI] = 0;
		m_aiOpenBordersCounter[iI] = 0;
		m_aiDefensivePactCounter[iI] = 0;
		m_aiShareWarCounter[iI] = 0;
		m_aiWarSuccess[iI] = 0;
		m_aiWarSuccessFromBattles[iI] = 0;
		m_aiWarSuccessFromCities[iI] = 0;
		m_aiEnemyPeacetimeTradeValue[iI] = 0;
		m_aiEnemyPeacetimeGrantValue[iI] = 0;
		// MOD - START - Border Statistics Cache
		m_aiAdjacentLandPlotsCache[iI] = 0;
		// MOD - END - Border Statistics Cache
		// MOD - START - RI - Human Reputation
		m_aiHumanReputation[iI] = 0;
		// MOD - END - RI - Human Reputation
		// MOD - START - RI - War fatigue
		m_aiRecentWarSuccess[iI] = 0;
		m_aiStalemateTurns[iI] = 0;
		// MOD - END - RI - War fatigue
		m_aeWarPlan[iI] = NO_WARPLAN;

		if (!bConstructor && getID() != NO_TEAM)
		{
			TeamTypes eLoopTeam = (TeamTypes) iI;
			CvTeamAI& kLoopTeam = GET_TEAM(eLoopTeam);
			kLoopTeam.m_aiWarPlanStateCounter[getID()] = 0;
			kLoopTeam.m_aiAtWarCounter[getID()] = 0;
			kLoopTeam.m_aiAtPeaceCounter[getID()] = 0;
			kLoopTeam.m_aiHasMetCounter[getID()] = 0;
			kLoopTeam.m_aiOpenBordersCounter[getID()] = 0;
			kLoopTeam.m_aiDefensivePactCounter[getID()] = 0;
			kLoopTeam.m_aiShareWarCounter[getID()] = 0;
			kLoopTeam.m_aiWarSuccess[getID()] = 0;
			kLoopTeam.m_aiWarSuccessFromBattles[getID()] = 0;
			kLoopTeam.m_aiWarSuccessFromCities[getID()] = 0;
			kLoopTeam.m_aiEnemyPeacetimeTradeValue[getID()] = 0;
			kLoopTeam.m_aiEnemyPeacetimeGrantValue[getID()] = 0;
			// MOD - START - Border Statistics Cache
			kLoopTeam.m_aiAdjacentLandPlotsCache[getID()] = 0;
			// MOD - END - Border Statistics Cache
			// MOD - START - RI - Human Reputation
			kLoopTeam.m_aiHumanReputation[getID()] = 0;
			// MOD - END - RI - Human Reputation
			// MOD - START - RI - War fatigue
			kLoopTeam.m_aiRecentWarSuccess[getID()] = 0;
			kLoopTeam.m_aiStalemateTurns[getID()] = 0;
			// MOD - END - RI - War fatigue
			kLoopTeam.m_aeWarPlan[getID()] = NO_WARPLAN;
		}
	}
}


void CvTeamAI::AI_doTurnPre()
{
	AI_doCounter();

	if (isHuman())
	{
		return;
	}

	if (isBarbarian())
	{
		return;
	}

	if (isMinorCiv())
	{
		return;
	}
}


void CvTeamAI::AI_doTurnPost()
{
	// K-Mod
	AI_updateStrengthMemory();

	// MOD - START - Border Statistics Cache
	AI_updateBorderStatistics();
	// MOD - END - Border Statistics Cache

	// update the attitude cache for all team members.
	// (Note: attitude use to be updated near the start of CvGame::doTurn. I've moved it here for various reasons.)
	// MOD - START - Cached Team Members
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		CvPlayerAI& kLoopPlayer = GET_PLAYER(*it);

		kLoopPlayer.AI_updateCloseBorderAttitudeCache();
		kLoopPlayer.AI_updateAttitudeCache();
	}
	// MOD - END - Cached Team Members
	// K-Mod end

	AI_updateWorstEnemy();

	AI_updateAreaStragies(false);

	/* if (isHuman())
	{
		return;
	}

	if (isBarbarian())
	{
		return;
	}

	if (isMinorCiv())
	{
		return;
	} */ // disabled by K-Mod. There are some basic things inside AI_doWar which are important for all players.

	AI_doWar();
}


void CvTeamAI::AI_makeAssignWorkDirty()
{
	// MOD - START - Cached Team Members (poyuzhe)
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		GET_PLAYER(*it).AI_makeAssignWorkDirty();
	}
	// MOD - END - Cached Team Members (poyuzhe)
}

void CvTeamAI::AI_updateAreaStragies(bool bTargets)
{
	PROFILE_FUNC();

	CvArea* pLoopArea;
	int iLoop;

	if (!(GC.getGameINLINE().isFinalInitialized()))
	{
		return;
	}

	for(pLoopArea = GC.getMapINLINE().firstArea(&iLoop); pLoopArea != NULL; pLoopArea = GC.getMapINLINE().nextArea(&iLoop))
	{
		pLoopArea->setAreaAIType(getID(), AI_calculateAreaAIType(pLoopArea));
	}

	if (bTargets)
	{
		AI_updateAreaTargets();
	}
}


void CvTeamAI::AI_updateAreaTargets()
{
	// MOD - START - Cached Team Members (poyuzhe)
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		CvPlayerAI& kLoopPlayer = GET_PLAYER(*it); // K-Mod
		if (kLoopPlayer.AI_getCityTargetTimer() == 0) // K-Mod added timer check.
		{
			kLoopPlayer.AI_updateAreaTargets();
		}
	}
	// MOD - END - Cached Team Members (poyuzhe)
}


int CvTeamAI::AI_countFinancialTrouble() const
{
	// MOD - START - Cached Team Members (poyuzhe)
	int iCount = 0;
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		if (GET_PLAYER(*it).AI_isFinancialTrouble())
		{
			iCount++;
		}
	}
	// MOD - END - Cached Team Members (poyuzhe)

	return iCount;
}


int CvTeamAI::AI_countMilitaryWeight(CvArea* pArea) const
{
	// MOD - START - Cached Team Members (poyuzhe)
	int iCount = 0;
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		iCount += GET_PLAYER(*it).AI_militaryWeight(pArea);
	}
	// MOD - END - Cached Team Members (poyuzhe)

	return iCount;
}

// K-Mod. return the total yield of the team, estimated by averaging over the last few turns of the yield's history graph.
int CvTeamAI::AI_estimateTotalYieldRate(YieldTypes eYield) const
{
	PROFILE_FUNC();
	const int iSampleSize = 5;
	// number of turns to use in weighted average.
	// Ignore turns with 0 production, because they are probably a revolt. Bias towards most recent turns.
	const int iTurn = GC.getGameINLINE().getGameTurn();

	int iTotal = 0;

	// MOD - START - Cached Team Members
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		const CvPlayerAI& kLoopPlayer = GET_PLAYER(*it);
	// MOD - END - Cached Team Members
		int iSubTotal = 0;
		int iBase = 0;
		for (int i = 0; i < iSampleSize; i++)
		{
			int p = 0;
			switch (eYield)
			{
			case YIELD_PRODUCTION:
				p = kLoopPlayer.getIndustryHistory(iTurn - (i+1));
				break;
			case YIELD_COMMERCE:
				p = kLoopPlayer.getEconomyHistory(iTurn - (i+1));
				break;
			case YIELD_FOOD:
				p = kLoopPlayer.getAgricultureHistory(iTurn - (i+1));
				break;
			default:
				FAssertMsg(false, "invalid yield type in AI_estimateTotalYieldRate");
				break;
			}
			if (p > 0)
			{
				iSubTotal += (iSampleSize - i) * p;
				iBase += iSampleSize - i;
			}
		}
		iTotal += iSubTotal / std::max(1, iBase);
	}
	return iTotal;
}
// K-Mod end

// K-Mod. return true if is fair enough for the AI to know there is a city here
bool CvTeamAI::AI_deduceCitySite(const CvCity* pCity) const
{
	PROFILE_FUNC();

	if (pCity->isRevealed(getID(), false))
		return true;

	// The rule is this:
	// if we can see more than n plots of the nth culture ring, we can deduce where the city is.

	int iPoints = 0;
	int iLevel = pCity->getCultureLevel();

	for (int iDX = -iLevel; iDX <= iLevel; iDX++)
	{
		for (int iDY = -iLevel; iDY <= iLevel; iDY++)
		{
			int iDist = pCity->cultureDistance(iDX, iDY);
			if (iDist > iLevel)
				continue;

			CvPlot* pLoopPlot = plotXY(pCity->getX_INLINE(), pCity->getY_INLINE(), iDX, iDY);

			if (pLoopPlot && pLoopPlot->getRevealedOwner(getID(), false) == pCity->getOwnerINLINE())
			{
				// if multiple cities have their plot in their range, then that will make it harder to deduce the precise city location.
				iPoints += 1 + std::max(0, iLevel - iDist - pLoopPlot->getNumCultureRangeCities(pCity->getOwnerINLINE())+1);

				if (iPoints > iLevel)
					return true;
			}
		}
	}
	return false;
}
// K-Mod end

bool CvTeamAI::AI_isAnyCapitalAreaAlone() const
{
	// MOD - START - Cached Team Members (poyuzhe)
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		if (GET_PLAYER(*it).AI_isCapitalAreaAlone())
		{
			return true;
		}
	}
	// MOD - END - Cached Team Members (poyuzhe)

	return false;
}


bool CvTeamAI::AI_isPrimaryArea(CvArea* pArea) const
{
	// MOD - START - Cached Team Members (poyuzhe)
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		if (GET_PLAYER(*it).AI_isPrimaryArea(pArea))
		{
			return true;
		}
	}
	// MOD - END - Cached Team Members (poyuzhe)

	return false;
}


bool CvTeamAI::AI_hasCitiesInPrimaryArea(TeamTypes eTeam) const
{
	CvArea* pLoopArea;
	int iLoop;

	FAssertMsg(eTeam != getID(), "shouldn't call this function on ourselves");

	for(pLoopArea = GC.getMapINLINE().firstArea(&iLoop); pLoopArea != NULL; pLoopArea = GC.getMapINLINE().nextArea(&iLoop))
	{
		if (AI_isPrimaryArea(pLoopArea))
		{
			if (GET_TEAM(eTeam).countNumCitiesByArea(pLoopArea))
			{
				return true;
			}
		}
	}

	return false;
}

// K-Mod. Return true if this team and eTeam have at least one primary area in common.
bool CvTeamAI::AI_hasSharedPrimaryArea(TeamTypes eTeam) const
{
	FAssert(eTeam != getID());

	const CvTeamAI& kTeam = GET_TEAM(eTeam);

	int iLoop;
	for(CvArea* pLoopArea = GC.getMapINLINE().firstArea(&iLoop); pLoopArea != NULL; pLoopArea = GC.getMapINLINE().nextArea(&iLoop))
	{
		if (AI_isPrimaryArea(pLoopArea) && kTeam.AI_isPrimaryArea(pLoopArea))
			return true;
	}
	return false;
}
// K-Mod end

AreaAITypes CvTeamAI::AI_calculateAreaAIType(CvArea* pArea, bool bPreparingTotal) const
{
	PROFILE_FUNC();

	// K-Mod. This function originally had "!isWater()" wrapping all of the code.
	// I've changed it to be more readable.
	if (pArea->isWater())
	{
		return AREAAI_NEUTRAL;
	}

	if (isBarbarian())
	{
		if ((pArea->getNumCities() - pArea->getCitiesPerPlayer(BARBARIAN_PLAYER)) == 0)
		{
			return AREAAI_ASSAULT;
		}

		if ((countNumAIUnitsByArea(pArea, UNITAI_ATTACK) + countNumAIUnitsByArea(pArea, UNITAI_ATTACK_CITY) + countNumAIUnitsByArea(pArea, UNITAI_PILLAGE) + countNumAIUnitsByArea(pArea, UNITAI_ATTACK_AIR)) > (((AI_countMilitaryWeight(pArea) * 20) / 100) + 1))
		{
			return AREAAI_OFFENSIVE; // XXX does this ever happen?
		}

		return AREAAI_MASSING;
	}

	bool bRecentAttack = false;
	bool bTargets = false;
	bool bChosenTargets = false;
	bool bDeclaredTargets = false;

	bool bAssault = false;
	bool bPreparingAssault = false;

	// int iOffensiveThreshold = (bPreparingTotal ? 25 : 20); // K-Mod, I don't use this.
	int iAreaCities = countNumCitiesByArea(pArea);
	int iWarSuccessRating = AI_getWarSuccessRating(); // K-Mod

	for (int iI = 0; iI < MAX_CIV_TEAMS; iI++)
	{
		if (GET_TEAM((TeamTypes)iI).isAlive())
		{
			if (AI_getWarPlan((TeamTypes)iI) != NO_WARPLAN)
			{
				FAssert(((TeamTypes)iI) != getID());
				FAssert(isHasMet((TeamTypes)iI) || GC.getGameINLINE().isOption(GAMEOPTION_ALWAYS_WAR));

				if (AI_getWarPlan((TeamTypes)iI) == WARPLAN_ATTACKED_RECENT)
				{
					FAssert(isAtWar((TeamTypes)iI));
					bRecentAttack = true;
				}

				if ((GET_TEAM((TeamTypes)iI).countNumCitiesByArea(pArea) > 0) || (GET_TEAM((TeamTypes)iI).countNumUnitsByArea(pArea) > 4))
				{
					bTargets = true;

					if (AI_isChosenWar((TeamTypes)iI))
					{
						bChosenTargets = true;

						if ((isAtWar((TeamTypes)iI)) ? (AI_getAtWarCounter((TeamTypes)iI) < 10) : AI_isSneakAttackReady((TeamTypes)iI))
						{
							bDeclaredTargets = true;
						}
					}
				}
				else
				{
                    bAssault = true;
                    if (AI_isSneakAttackPreparing((TeamTypes)iI))
                    {
                        bPreparingAssault = true;
                    }
				}
			}
		}
	}

	// MOD - START - RI - Island Foothold AI
	// A barbarian continent can never set bAssault above: that loop only walks civ teams we hold a war
	// plan against, and nobody ever declares war on the barbarians. So no area could enter an ASSAULT
	// posture on account of one - and because attack-city units only board assault transports while
	// their own area is in that posture (see AI_attackCityMove), an invasion force could never assemble
	// at all. That is why barbarian continents went uninvaded no matter how the barbarian gates in
	// AI_assaultSeaMove were loosened: the troops never got on the boats.
	//
	// So: if a member is committed to colonization and there is a barbarian landmass it wants with a
	// coastal city still to take, treat that as an assault target from our home area, exactly as an
	// overseas civ enemy would be.
	//
	// The trigger is AI_isBarbLandmassInvasionTarget and NOT AI_isFootholdConquestOnly: the latter
	// lapses as soon as any civ lands, which had the first AI ashore disarm every rival's invasion the
	// moment it took a single city - they then sat at home for centuries while it swallowed the
	// continent. The reason to invade lasts as long as the barbarians still hold coastal cities there.
	// Never while THIS area has barbarian cities of its own to deal with. An ASSAULT posture tells the
	// troops standing here to board ships for somewhere else (AI_attackCityMove / AI_cityDefenseMove load
	// onto assault transports whenever their area is assaulting), and it returns below before the
	// barbarian-neighbour rule at the end of this function can ever put the area into MASSING. So once a
	// civ had colonised an island, wanting some *other* barbarian landmass would set its island to ASSAULT
	// and its garrison would embark - repeatedly, right next to a barbarian city it should simply have
	// taken, loading and unloading while a rival eventually walked in and captured it. Clear your own
	// doorstep first; the other landmass will still be there.
	
	if (!bAssault && !bTargets && AI_isPrimaryArea(pArea) && !AI_isBarbNeighbourArea(pArea))
	{
		for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end() && !bAssault; ++it)
		{
			CvPlayerAI& kMember = GET_PLAYER(*it);
			if (!kMember.AI_isDoStrategy(AI_STRATEGY_COLONIAL))
			{
				continue;
			}

			int iAreaLoop;
			for (CvArea* pLoopArea = GC.getMapINLINE().firstArea(&iAreaLoop); pLoopArea != NULL; pLoopArea = GC.getMapINLINE().nextArea(&iAreaLoop))
			{
				if (pLoopArea->isWater() || pLoopArea == pArea)
				{
					continue;
				}

				if (kMember.AI_isBarbLandmassInvasionTarget(pLoopArea))
				{
					bAssault = true;
					break;
				}
			}
		}
	}
	// MOD - END - RI - Island Foothold AI

	// K-Mod - based on idea from BBAI
	if( bTargets )
	{
		if(iAreaCities > 0 && getAtWarCount(true) > 0) 
		{
			int iPower = countPowerByArea(pArea);
			int iEnemyPower = countEnemyPowerByArea(pArea);
			
			iPower *= 100 + iWarSuccessRating + (bChosenTargets ? 100 : 50);
			iEnemyPower *= 100;
			// it would be nice to put some personality modifiers into this. But this is a Team function. :(
			if (iPower < iEnemyPower)
			{
				return AREAAI_DEFENSIVE;
			}
		}
	}
	// K-Mod end

	if (bDeclaredTargets)
	{
		return AREAAI_OFFENSIVE;
	}

	if (bTargets)
	{
		/* BBAI code. -- This code has two major problems.
		* Firstly, it makes offense more likely when we are in more wars.
		* Secondly, it chooses offense based on how many offense units we have -- but offense units are built for offense areas!
		*
		// AI_countMilitaryWeight is based on this team's pop and cities ... if this team is the biggest, it will over estimate needed units
		int iMilitaryWeight = AI_countMilitaryWeight(pArea);
		int iCount = 1;

		for( int iJ = 0; iJ < MAX_CIV_TEAMS; iJ++ )
		{
			if( iJ != getID() && GET_TEAM((TeamTypes)iJ).isAlive() )
			{
				if( !(GET_TEAM((TeamTypes)iJ).isBarbarian() || GET_TEAM((TeamTypes)iJ).isMinorCiv()) )
				{
					if( AI_getWarPlan((TeamTypes)iJ) != NO_WARPLAN )
					{
						iMilitaryWeight += GET_TEAM((TeamTypes)iJ).AI_countMilitaryWeight(pArea);
						iCount++;

						if( GET_TEAM((TeamTypes)iJ).isAVassal() )
						{
							for( int iK = 0; iK < MAX_CIV_TEAMS; iK++ )
							{
								if( iK != getID() && GET_TEAM((TeamTypes)iK).isAlive() )
								{
									if( GET_TEAM((TeamTypes)iJ).isVassal((TeamTypes)iK) )
									{
										iMilitaryWeight += GET_TEAM((TeamTypes)iK).AI_countMilitaryWeight(pArea);
									}
								}
							}
						}
					}
				}
			}
		}

		iMilitaryWeight /= iCount;
		if ((countNumAIUnitsByArea(pArea, UNITAI_ATTACK) + countNumAIUnitsByArea(pArea, UNITAI_ATTACK_CITY) + countNumAIUnitsByArea(pArea, UNITAI_PILLAGE) + countNumAIUnitsByArea(pArea, UNITAI_ATTACK_AIR)) > (((iMilitaryWeight * iOffensiveThreshold) / 100) + 1))
		{
			return AREAAI_OFFENSIVE;
		}
		*/
		// K-Mod. I'm not sure how best to do this yet. Let me just try a rough idea for now.
		// I'm using AI_countMilitaryWeight; but what I really want is "border terriory which needs defending"
		int iOurRelativeStrength = 100 * countPowerByArea(pArea) / (AI_countMilitaryWeight(pArea) + 20);
		iOurRelativeStrength *= 100 + (bDeclaredTargets ? 30 : 0) + (bPreparingTotal ? -20 : 0) + iWarSuccessRating/2;
		iOurRelativeStrength /= 100;
		int iEnemyRelativeStrength = 0;
		bool bEnemyCities = false;

		for (int iJ = 0; iJ < MAX_CIV_TEAMS; iJ++)
		{
			const CvTeamAI& kLoopTeam = GET_TEAM((TeamTypes)iJ);
			if (iJ != getID() && kLoopTeam.isAlive() && AI_getWarPlan((TeamTypes)iJ) != NO_WARPLAN)
			{
				int iPower = 100 * kLoopTeam.countPowerByArea(pArea);
				int iCommitment = (bPreparingTotal ? 30 : 20) + kLoopTeam.AI_countMilitaryWeight(pArea) * ((isAtWar((TeamTypes)iJ) ? 1 : 2) + kLoopTeam.getAtWarCount(true, true)) / 2;
				iPower /= iCommitment;
				iEnemyRelativeStrength += iPower;
				if (kLoopTeam.countNumCitiesByArea(pArea) > 0)
					bEnemyCities = true;
			}
		}
		if (bEnemyCities && iOurRelativeStrength > iEnemyRelativeStrength)
			return AREAAI_OFFENSIVE;
		// K-Mod end
	}

	if (bTargets)
	{
		// MOD - START - Cached Team Members (poyuzhe)
		for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
		{
			CvPlayerAI& kPlayer = GET_PLAYER(*it);
		// MOD - END - Cached Team Members (poyuzhe)
			if (kPlayer.AI_isDoStrategy(AI_STRATEGY_DAGGER) || kPlayer.AI_isDoStrategy(AI_STRATEGY_FINAL_WAR))
			{
				if (pArea->getCitiesPerPlayer(*it) > 0)
				{
					return AREAAI_MASSING;
				}
			}
		}
		if (bRecentAttack)
		{
			int iPower = countPowerByArea(pArea);
			int iEnemyPower = countEnemyPowerByArea(pArea);
			if (iPower > iEnemyPower)
			{
				return AREAAI_MASSING;
			}
			return AREAAI_DEFENSIVE;
		}
	}

	if (iAreaCities > 0)
	{
		if (countEnemyDangerByArea(pArea) > iAreaCities)
		{
			return AREAAI_DEFENSIVE;
		}
	}

	if (bChosenTargets)
	{
		return AREAAI_MASSING;
	}

	if (bTargets)
	{
		if (iAreaCities > (getNumMembers() * 3))
		{
			if (GC.getGameINLINE().isOption(GAMEOPTION_AGGRESSIVE_AI) || GC.getGameINLINE().isOption(GAMEOPTION_ALWAYS_WAR) || (countPowerByArea(pArea) > ((countEnemyPowerByArea(pArea) * 3) / 2)))
			{
				return AREAAI_MASSING;
			}
		}
		return AREAAI_DEFENSIVE;
	}
	else
	{
		if (bAssault)
		{
			if (AI_isPrimaryArea(pArea))
			{
                if (bPreparingAssault)
				{
					return AREAAI_ASSAULT_MASSING;
				}
			}
			else if (countNumCitiesByArea(pArea) > 0)
			{
				return AREAAI_ASSAULT_ASSIST;
			}

			return AREAAI_ASSAULT;
		}
	}

	// MOD - START - RI - Island Foothold AI
	// Barbarian cities sharing a landmass with us. Like the assault case above, they register nowhere in
	// any of the tests before this: every one of them walks civ teams we hold a war plan against, and
	// nobody declares war on the barbarians. So an area with barbarian cities on it simply falls through
	// to NEUTRAL - no attack-city production, no massing, no stacks - and the AI leaves them sitting on
	// its border for the whole game, at home just as much as on a colonised continent. They are targets;
	// treat them as such once we are locally strong enough to take them.
	//
	// Only barbarians who actually border us, though. An area is a whole landmass, so "any barbarian city
	// on this continent" would have Finland raise an army over a barbarian city in Korea. It must be a
	// barbarian city sitting near one of our own on this landmass. (Continent-wide power was rejected as
	// the gate for the same reason - and worse: on a barbarian continent where we hold one colony, the
	// barbarians' landmass-wide power would veto the very offensive this exists to start. Feasibility is
	// already judged where it belongs, per stack and per target: AI_attackCityMove drops barbarian cities
	// it cannot beat, so massing never becomes a suicide attack.)
	
	if (!bTargets && AI_isBarbNeighbourArea(pArea))
	{
		return AREAAI_MASSING;
	}
	// MOD - END - RI - Island Foothold AI

	return AREAAI_NEUTRAL;
}

// MOD - START - RI - Island Foothold AI
// True when a barbarian city on this landmass sits within AI_BARB_CITY_BORDER_RANGE of one of ours on
// the same landmass - i.e. barbarians are on our doorstep here and we should be dealing with them
// rather than with anything overseas. Shared by the barbarian-neighbour MASSING rule and by the
// colonial assault trigger, which must stand down while this is true.

// MOD - START - RI - Colonial Prey
bool CvTeamAI::AI_isColonialPreyTeam(TeamTypes eTeam) const
{
	if (eTeam == NO_TEAM || eTeam == getID() || !GET_TEAM(eTeam).isAlive())
	{
		return false;
	}

	// Judged from our leader's point of view. Prey-ness cannot vary between members of our team (it turns
	// on the TARGET's leader trait, not on ours), so one perspective is enough.
	const CvPlayerAI& kOurLeader = GET_PLAYER(getLeaderID());

	bool bAnyMember = false;
	for (int iI = 0; iI < MAX_CIV_PLAYERS; iI++)
	{
		const CvPlayer& kLoopPlayer = GET_PLAYER((PlayerTypes)iI);
		if (!kLoopPlayer.isAlive() || kLoopPlayer.getTeam() != eTeam)
		{
			continue;
		}

		if (!kOurLeader.AI_isColonialPrey((PlayerTypes)iI))
		{
			return false; // one real civ on the team is enough to disqualify it
		}
		bAnyMember = true;
	}
	return bAnyMember;
}

// Do we have standing to make war on these natives? The precondition is that we have already SETTLED an
// overseas landmass they hold cities on. Colonise first, then fight from what you hold.
//
// Overseas only, exactly as everywhere else in this feature: natives sharing our home landmass are a
// matter for the ordinary war logic, which handles them perfectly well and which we must not perturb.

bool CvTeamAI::AI_isColonialPreyTarget(TeamTypes eTeam) const
{
	return AI_colonialPreyRoute(eTeam) != COLONIAL_PREY_ROUTE_NONE;
}

// Is a colony of ours planted beside any native civ at all? This is the switch between the two routes,
// and it is deliberately a GLOBAL question rather than a per-target one: while we have a foothold next to
// somebody, the settle-first route is available and is the one we should be using - against that
// neighbour, not against a native civ on the far side of the world. Only when we neighbour nobody does the
// seaborne fallback open.

bool CvTeamAI::AI_hasAnyColonialStaging() const
{
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		CvPlayerAI& kMember = GET_PLAYER(*it);
		if (!kMember.AI_isDoStrategy(AI_STRATEGY_COLONIAL))
		{
			continue;
		}

		int iLoop;
		for (CvArea* pLoopArea = GC.getMapINLINE().firstArea(&iLoop); pLoopArea != NULL; pLoopArea = GC.getMapINLINE().nextArea(&iLoop))
		{
			if (!kMember.AI_isColonialFrontierArea(pLoopArea))
			{
				continue;
			}

			if (countNumCitiesByArea(pLoopArea) > 0
				&& kMember.AI_countPreyCitiesInArea(pLoopArea) > pLoopArea->getCitiesPerPlayer(BARBARIAN_PLAYER))
			{
				return true; // a colony of ours shares a landmass with a native civ
			}
		}
	}
	return false;
}

CvTeamAI::ColonialPreyRoute CvTeamAI::AI_colonialPreyRoute(TeamTypes eTeam) const
{
	if (!AI_isColonialPreyTeam(eTeam))
	{
		return COLONIAL_PREY_ROUTE_NONE;
	}

	// STAGING - the preferred route. We already hold a city on a landmass they have cities on, so the war
	// is a short overland march from a port we own: troops arrive quickly, missions go active almost at
	// once, and the war plan is never at risk of being abandoned for inactivity while a fleet is still
	// being built. Colonise first, then fight from what you hold.
	
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		CvPlayerAI& kMember = GET_PLAYER(*it);
		if (!kMember.AI_isDoStrategy(AI_STRATEGY_COLONIAL))
		{
			continue;
		}

		int iLoop;
		for (CvArea* pLoopArea = GC.getMapINLINE().firstArea(&iLoop); pLoopArea != NULL; pLoopArea = GC.getMapINLINE().nextArea(&iLoop))
		{
			if (!kMember.AI_isColonialFrontierArea(pLoopArea))
			{
				continue;
			}

			// Our TEAM's colonies count, not just this member's: an ally's port on their coast is just as
			// good a place to muster from, and we would be fighting the war together in any case.
			if (countNumCitiesByArea(pLoopArea) > 0
				&& GET_TEAM(eTeam).countNumCitiesByArea(pLoopArea) > 0)
			{
				return COLONIAL_PREY_ROUTE_STAGING;
			}
		}
	}

	// NAVAL - the fallback, and only when we neighbour no native anywhere. A native continent is not always
	// obliging enough to leave a gap for a staging city: where the tribes hold all of it, waiting for a
	// foothold that can never be founded means never going at all. So mount the invasion from home the old
	// fashioned way, which is the same seaborne machinery BtS uses for any overseas war - a war plan against
	// a team with no cities in our home area puts that area into ASSAULT_MASSING, troops board, and
	// AI_considerDOW declares when the landing goes in.
	//
	// Gated on having no staging option ANYWHERE, so this never pre-empts the better route: as long as one
	// colony of ours sits beside some native civ, that neighbour is the war we should be fighting.
	//
	// That gate governs CHOOSING a target and must not govern KEEPING one. Once a war or a war plan is
	// running against these natives the route stays open regardless, because the condition is global: a
	// settler founding an unrelated colony beside some other tribe, on the far side of the world, would
	// otherwise flip it mid-campaign and quietly undo everything that depends on it - peace and surrender
	// would become signable again, the war plan would lose its protection from the idle timer, and the
	// spoils multiplier would switch off, all while a fleet was at sea. A war already begun is finished on
	// its own terms.
	
	if (AI_hasAnyColonialStaging()
		&& !isAtWar(eTeam) && AI_getWarPlan(eTeam) == NO_WARPLAN)
	{
		return COLONIAL_PREY_ROUTE_NONE;
	}

	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		CvPlayerAI& kMember = GET_PLAYER(*it);
		if (!kMember.AI_isDoStrategy(AI_STRATEGY_COLONIAL))
		{
			continue;
		}

		int iLoop;
		for (CvArea* pLoopArea = GC.getMapINLINE().firstArea(&iLoop); pLoopArea != NULL; pLoopArea = GC.getMapINLINE().nextArea(&iLoop))
		{
			if (!kMember.AI_isColonialFrontierArea(pLoopArea)
				|| GET_TEAM(eTeam).countNumCitiesByArea(pLoopArea) == 0)
			{
				continue;
			}

			// COASTAL city required. A naval assault can only put troops ashore on coastal land, and with
			// no colony on the landmass there is no other way in - so an inland-only native civ is not a
			// target we could actually reach, and treating it as one would tie up a war plan and an army
			// for a landing that can never happen.
			
			int iCityLoop;
			for (int iI = 0; iI < MAX_CIV_PLAYERS; iI++)
			{
				const CvPlayer& kPrey = GET_PLAYER((PlayerTypes)iI);
				if (!kPrey.isAlive() || kPrey.getTeam() != eTeam)
				{
					continue;
				}

				for (CvCity* pLoopCity = kPrey.firstCity(&iCityLoop); pLoopCity != NULL; pLoopCity = kPrey.nextCity(&iCityLoop))
				{
					if (pLoopCity->area() == pLoopArea && pLoopCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
					{
						return COLONIAL_PREY_ROUTE_NAVAL;
					}
				}
			}
		}
	}
	return COLONIAL_PREY_ROUTE_NONE;
}

// Which of them to fight. Several native civs commonly share a continent, so "there is a valid target on
// this landmass" is not enough to pick one - and picking wrong means declaring on a civ whose land we do
// not need while the one actually squeezing our colony stays at peace with us.
//
// Border pressure decides it, measured with the border-statistics cache (AI_getStolenCityRadiusPlots =
// how many plots inside our own city radii that civ's culture holds). That is exactly the grievance a
// colonial war is meant to settle: the natives whose borders are strangling the port we just founded are
// the ones whose cities we want, and taking them is what frees the land our colony cannot work.
//
// Pressure dominates the score but does not solely determine it: a valid target with no pressure at all
// still scores above nothing, so a colony hemmed in by no one still eventually moves on the neighbour
// holding the most of its landmass, rather than sitting forever because nobody has crowded it.

int CvTeamAI::AI_colonialPreyPriority(TeamTypes eTeam) const
{
	ColonialPreyRoute eRoute = AI_colonialPreyRoute(eTeam);
	if (eRoute == COLONIAL_PREY_ROUTE_NONE)
	{
		return -1;
	}

	// On the NAVAL route border pressure is zero by definition - we have no colony for anyone to press
	// against - so the pressure ranking below cannot separate the candidates and they would all tie at the
	// floor, handing the choice to whichever team happens to sit lowest in the player array. Rank them by
	// the size of the prize instead: how many cities they hold on landmasses we could sail to. A seaborne
	// invasion is expensive enough that it should be aimed at the most worthwhile target available.
	
	if (eRoute == COLONIAL_PREY_ROUTE_NAVAL)
	{
		int iReachableCities = 0;
		int iLoop;
		for (CvArea* pLoopArea = GC.getMapINLINE().firstArea(&iLoop); pLoopArea != NULL; pLoopArea = GC.getMapINLINE().nextArea(&iLoop))
		{
			if (!GET_PLAYER(getLeaderID()).AI_isColonialFrontierArea(pLoopArea))
			{
				continue;
			}
			iReachableCities += GET_TEAM(eTeam).countNumCitiesByArea(pLoopArea);
		}
		return 1 + iReachableCities;
	}

	int iPressure = 0;
	int iTheirSharedCities = 0;

	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		CvPlayerAI& kMember = GET_PLAYER(*it);
		if (!kMember.AI_isDoStrategy(AI_STRATEGY_COLONIAL))
		{
			continue;
		}

		for (int iI = 0; iI < MAX_CIV_PLAYERS; iI++)
		{
			const CvPlayer& kPrey = GET_PLAYER((PlayerTypes)iI);
			if (!kPrey.isAlive() || kPrey.getTeam() != eTeam)
			{
				continue;
			}

			iPressure += kMember.AI_getStolenCityRadiusPlots((PlayerTypes)iI);
		}
	}

	// Tiebreak: on the landmasses we have actually colonised, who holds more of it. A civ with six cities
	// beside our colony is a bigger prize, and a bigger problem, than one with a single distant village.
	
	int iLoop;
	for (CvArea* pLoopArea = GC.getMapINLINE().firstArea(&iLoop); pLoopArea != NULL; pLoopArea = GC.getMapINLINE().nextArea(&iLoop))
	{
		if (pLoopArea->isWater() || countNumCitiesByArea(pLoopArea) == 0)
		{
			continue;
		}
		iTheirSharedCities += GET_TEAM(eTeam).countNumCitiesByArea(pLoopArea);
	}

	return 1 + (iPressure * 10) + iTheirSharedCities;
}
// MOD - END - RI - Colonial Prey

bool CvTeamAI::AI_isBarbNeighbourArea(CvArea* pArea) const
{
	if (pArea->isWater() || pArea->getCitiesPerPlayer(BARBARIAN_PLAYER) == 0 || countNumCitiesByArea(pArea) == 0)
	{
		return false;
	}

	int iRange = AI_BARB_CITY_BORDER_RANGE;
	int iBarbLoop;
	for (CvCity* pBarbCity = GET_PLAYER(BARBARIAN_PLAYER).firstCity(&iBarbLoop); pBarbCity != NULL; pBarbCity = GET_PLAYER(BARBARIAN_PLAYER).nextCity(&iBarbLoop))
	{
		if (pBarbCity->area() != pArea)
		{
			continue;
		}

		for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
		{
			CvPlayerAI& kMember = GET_PLAYER(*it);
			int iCityLoop;
			for (CvCity* pOurCity = kMember.firstCity(&iCityLoop); pOurCity != NULL; pOurCity = kMember.nextCity(&iCityLoop))
			{
				if (pOurCity->area() == pArea
					&& plotDistance(pBarbCity->getX_INLINE(), pBarbCity->getY_INLINE(), pOurCity->getX_INLINE(), pOurCity->getY_INLINE()) <= iRange)
				{
					return true;
				}
			}
		}
	}
	return false;
}
// MOD - END - RI - Island Foothold AI

// MOD - START - RI - Barbarian Prey First
// Barbarian cities on our doorstep: within AI_BARB_CITY_BORDER_RANGE of one of our cities on the same
// landmass - the same test that puts that landmass into barbarian MASSING (AI_isBarbNeighbourArea).
// Reports how many there are, the smallest garrison among them as a percent of our land power on its
// landmass (-1 when there are none), whether that city holds a fort, and whether any of them is easy
// prey: assaultable under the fort rule and garrisoned by at most BARB_PREY_WAR_HOLD_PERCENT of our power
// there. Garrison and army are both summed from CvUnit::getPower, the figure CvArea keeps its power in, so
// the two compare directly. Defence modifiers (walls, hills) are not weighed.
void CvTeamAI::AI_getBarbNeighbourPrey(int& iNearby, int& iBestRatio, bool& bBestFort, bool& bEasy, const CvArea* pOnlyArea) const
{
	iNearby = 0;
	iBestRatio = -1;
	bBestFort = false;
	bEasy = false;

	const int iHoldPercent = GC.getCachedINT(GD_BARB_PREY_WAR_HOLD_PERCENT);
	const int iRange = AI_BARB_CITY_BORDER_RANGE;
	const CvPlayerAI& kLeader = GET_PLAYER(getLeaderID());

	int iBarbLoop;
	for (CvCity* pBarbCity = GET_PLAYER(BARBARIAN_PLAYER).firstCity(&iBarbLoop); pBarbCity != NULL; pBarbCity = GET_PLAYER(BARBARIAN_PLAYER).nextCity(&iBarbLoop))
	{
		CvArea* pArea = pBarbCity->area();
		// MOD - START - RI - War Muster
		if (pOnlyArea != NULL && pArea != pOnlyArea)
		{
			continue;
		}
		// MOD - END - RI - War Muster
		if (pArea->isWater() || countNumCitiesByArea(pArea) == 0)
		{
			continue;
		}

		bool bNear = false;
		for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end() && !bNear; ++it)
		{
			CvPlayerAI& kMember = GET_PLAYER(*it);
			int iCityLoop;
			for (CvCity* pOurCity = kMember.firstCity(&iCityLoop); pOurCity != NULL; pOurCity = kMember.nextCity(&iCityLoop))
			{
				if (pOurCity->area() == pArea
					&& plotDistance(pBarbCity->getX_INLINE(), pBarbCity->getY_INLINE(), pOurCity->getX_INLINE(), pOurCity->getY_INLINE()) <= iRange)
				{
					bNear = true;
					break;
				}
			}
		}
		if (!bNear)
		{
			continue;
		}

		iNearby++;

		CvPlot* pPlot = pBarbCity->plot();
		int iGarrison = 0;
		CLLNode<IDInfo>* pUnitNode = pPlot->headUnitNode();
		while (pUnitNode != NULL)
		{
			CvUnit* pLoopUnit = ::getUnit(pUnitNode->m_data);
			pUnitNode = pPlot->nextUnitNode(pUnitNode);
			if (pLoopUnit != NULL && pLoopUnit->getOwnerINLINE() == BARBARIAN_PLAYER)
			{
				iGarrison += pLoopUnit->getPower();
			}
		}

		const int iOurPower = countPowerByArea(pArea);
		const int iRatio = (100 * iGarrison) / std::max(1, iOurPower);
		const bool bFort = kLeader.AI_isFortDefendedPlot(pPlot);
		if (iBestRatio < 0 || iRatio < iBestRatio)
		{
			iBestRatio = iRatio;
			bBestFort = bFort;
		}

		if (iHoldPercent > 0 && iGarrison * 100 <= iOurPower * iHoldPercent && kLeader.AI_mayAssaultFortPlot(pPlot, true)
			&& kLeader.AI_deduceCitySite(pBarbCity) // a city we cannot target must not hold us back
			&& AI_hasLandRouteToPrey(pBarbCity)) // nor one we cannot walk to
		{
			bEasy = true;
		}
	}
}

// Can our land units walk to this barbarian city from a city near it, given whose borders are open to us?
bool CvTeamAI::AI_hasLandRouteToPrey(const CvCity* pBarbCity) const
{
	std::vector<TeamTypes> teamVec;
	teamVec.push_back(getID());
	teamVec.push_back(BARBARIAN_TEAM);

	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		CvPlayerAI& kMember = GET_PLAYER(*it);
		int iCityLoop;
		for (CvCity* pOurCity = kMember.firstCity(&iCityLoop); pOurCity != NULL; pOurCity = kMember.nextCity(&iCityLoop))
		{
			if (pOurCity->area() != pBarbCity->area()
				|| plotDistance(pBarbCity->getX_INLINE(), pBarbCity->getY_INLINE(), pOurCity->getX_INLINE(), pOurCity->getY_INLINE()) > AI_BARB_CITY_BORDER_RANGE)
			{
				continue;
			}

			FAStar* pTeamStepFinder = gDLL->getFAStarIFace()->create();
			gDLL->getFAStarIFace()->Initialize(pTeamStepFinder, GC.getMapINLINE().getGridWidthINLINE(), GC.getMapINLINE().getGridHeightINLINE(), GC.getMapINLINE().isWrapXINLINE(), GC.getMapINLINE().isWrapYINLINE(), stepDestValid, stepHeuristic, stepCost, teamStepValid, stepAdd, NULL, NULL);
			gDLL->getFAStarIFace()->SetData(pTeamStepFinder, &teamVec);
			const bool bRoute = gDLL->getFAStarIFace()->GeneratePath(pTeamStepFinder, pOurCity->getX_INLINE(), pOurCity->getY_INLINE(), pBarbCity->getX_INLINE(), pBarbCity->getY_INLINE(), false, 0, true) != 0;
			gDLL->getFAStarIFace()->destroy(pTeamStepFinder);

			if (bRoute)
			{
				return true;
			}
		}
	}
	return false;
}

// MOD - END - RI - Barbarian Prey First

// MOD - START - Border Statistics Cache
void CvTeamAI::AI_updateBorderStatistics()
{
	PROFILE_FUNC();

	const TeamTypes eOurTeam = getID();

	// Clear the cache
	for (TeamTypes i = (TeamTypes)0; i < MAX_TEAMS; i=(TeamTypes)(i+1))
	{
		AI_setAdjacentLandPlots(i, 0);
	}

	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		CvPlayerAI& kPlayer = GET_PLAYER(*it);

		for (PlayerTypes i = (PlayerTypes)0; i < MAX_PLAYERS; i=(PlayerTypes)(i+1))
		{
			kPlayer.AI_setStolenCityRadiusPlots(i, 0);
		}
	}

	// Pass over the entire map to collect statistics for the team as a whole and for its members
	for (int iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		PlayerTypes ePlotOwner = pLoopPlot->getOwnerINLINE();
		if (ePlotOwner != NO_PLAYER)
		{
			TeamTypes ePlotTeam = GET_PLAYER(ePlotOwner).getTeam();

			if (ePlotTeam != eOurTeam)
			{
				if (!pLoopPlot->isWater())
				{
					if (pLoopPlot->isAdjacentTeam(eOurTeam, true))
					{
						AI_changeAdjacentLandPlots(ePlotTeam, 1);
					}
				}

				for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
				{
					if (pLoopPlot->isPlayerCityRadius(*it))
					{
						GET_PLAYER(*it).AI_changeStolenCityRadiusPlots(ePlotOwner, 1);
					}
				}
			}
		}
	}
}
// MOD - END - Border Statistics Cache

int CvTeamAI::AI_calculateAdjacentLandPlots(TeamTypes eTeam) const
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	int iCount;
	int iI;

	FAssertMsg(eTeam != getID(), "shouldn't call this function on ourselves");

	iCount = 0;

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (!(pLoopPlot->isWater()))
		{
			if ((pLoopPlot->getTeam() == eTeam) && pLoopPlot->isAdjacentTeam(getID(), true))
			{
				iCount++;
			}
		}
	}

	return iCount;
}


int CvTeamAI::AI_calculatePlotWarValue(TeamTypes eTeam) const
{
	FAssert(eTeam != getID());

	int iValue = 0;

	for (int iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (pLoopPlot->getTeam() == eTeam)
		{
			if (!pLoopPlot->isWater() && pLoopPlot->isAdjacentTeam(getID(), true))
			{
				iValue += 4;
			}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      06/17/08                                jdog5000      */
/*                                                                                              */
/* Notes                                                                                        */
/************************************************************************************************/
			// This section of code does nothing without XML modding as AIObjective is 0 for all bonuses
			// Left alone for mods to use
			// Resource driven war in BBAI is done with CvTeamAI::AI_calculateBonusWarValue
			// without using the XML variable AIObjective
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
			BonusTypes eBonus = pLoopPlot->getBonusType(getID());
			if (NO_BONUS != eBonus)
			{
				iValue += 40 * GC.getBonusInfo(eBonus).getAIObjective();
			}
		}
	}

	return iValue;
}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      07/21/08                                jdog5000      */
/*                                                                                              */
/* War Strategy AI                                                                              */
/************************************************************************************************/
int CvTeamAI::AI_calculateBonusWarValue(TeamTypes eTeam) const
{
	FAssert(eTeam != getID());

	int iValue = 0;

	for (int iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (pLoopPlot->getTeam() == eTeam)
		{
			BonusTypes eNonObsoleteBonus = pLoopPlot->getNonObsoleteBonusType(getID());
			if (NO_BONUS != eNonObsoleteBonus)
			{
				int iThisValue = 0;
				for( int iJ = 0; iJ < MAX_CIV_PLAYERS; iJ++ )
				{
					if( getID() == GET_PLAYER((PlayerTypes)iJ).getTeam() && GET_PLAYER((PlayerTypes)iJ).isAlive() )
					{
						// 10 seems like a typical value for a health/happiness resource the AI doesn't have
						// Values for strategic resources can be 60 or higher
						iThisValue += GET_PLAYER((PlayerTypes)iJ).AI_bonusVal(eNonObsoleteBonus, 1, true);
					}
				}
				iThisValue /= getAliveCount();

				if (!pLoopPlot->isWater())
				{
					if( pLoopPlot->isAdjacentTeam(getID(), true))
					{
						iThisValue *= 3;
					}
					else
					{
						CvCity* pWorkingCity = pLoopPlot->getWorkingCity();
						if( pWorkingCity != NULL )
						{
							for( int iJ = 0; iJ < MAX_CIV_PLAYERS; iJ++ )
							{
								if( getID() == GET_PLAYER((PlayerTypes)iJ).getTeam() && GET_PLAYER((PlayerTypes)iJ).isAlive() )
								{
									if( pWorkingCity->AI_playerCloseness((PlayerTypes)iJ ) > 0 )
									{
										iThisValue *= 2;
										break;
									}
								}
							}
						}
					}
				}

				iThisValue = std::max(0, iThisValue - 4);
				iThisValue /= 5;

				iValue += iThisValue;
			}
		}
	}

	return iValue;
}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

int CvTeamAI::AI_calculateCapitalProximity(TeamTypes eTeam) const
{
	CvCity* pOurCapitalCity;
	CvCity* pTheirCapitalCity;
	int iTotalDistance;
	int iCount;
	int iJ;

	FAssertMsg(eTeam != getID(), "shouldn't call this function on ourselves");

	iTotalDistance = 0;
	iCount = 0;
	
	int iMinDistance = MAX_INT;
	int iMaxDistance = 0;

	// MOD - START - Cached Team Members (poyuzhe)
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		pOurCapitalCity = GET_PLAYER(*it).getCapitalCity();
	// MOD - END - Cached Team Members (poyuzhe)
		if (pOurCapitalCity != NULL)
		{
			for (iJ = 0; iJ < MAX_PLAYERS; iJ++)
			{
				if (GET_PLAYER((PlayerTypes)iJ).isAlive())
				{
					if (GET_PLAYER((PlayerTypes)iJ).getTeam() != getID())
					{
						pTheirCapitalCity = GET_PLAYER((PlayerTypes)iJ).getCapitalCity();

						if (pTheirCapitalCity != NULL)
						{
							int iDistance = (plotDistance(pOurCapitalCity->getX_INLINE(), pOurCapitalCity->getY_INLINE(), pTheirCapitalCity->getX_INLINE(), pTheirCapitalCity->getY_INLINE()) * (pOurCapitalCity->area() != pTheirCapitalCity->area() ? 3 : 2));
							if (GET_PLAYER((PlayerTypes)iJ).getTeam() == eTeam)
							{
								iTotalDistance += iDistance;
								iCount++;
							}
							iMinDistance = std::min(iDistance, iMinDistance);
							iMaxDistance = std::max(iDistance, iMaxDistance);
						}
					}
				}
			}
		}

	}
	
	if (iCount > 0)
	{
		FAssert(iMaxDistance > 0);
		return ((GC.getMapINLINE().maxPlotDistance() * (iMaxDistance - ((iTotalDistance / iCount) - iMinDistance))) / iMaxDistance);
	}

	return 0;
}

// K-Mod. Return true if we can deduce the location of at least 'iMiniumum' cities belonging to eTeam.
bool CvTeamAI::AI_haveSeenCities(TeamTypes eTeam, bool bPrimaryAreaOnly, int iMinimum) const
{
	int iCount = 0;

	// MOD - START - Cached Team Members
	CvTeam& kTheirTeam = GET_TEAM(eTeam);
	for (int iTheirMember = 0; iTheirMember < kTheirTeam.getNumLivingTeamMembers(); iTheirMember++)
	{
		const CvPlayerAI& kLoopPlayer = GET_PLAYER(kTheirTeam.getLivingTeamMember(iTheirMember));
	// MOD - END - Cached Team Members
		int iLoop;
		for (CvCity* pLoopCity = kLoopPlayer.firstCity(&iLoop); pLoopCity; pLoopCity = kLoopPlayer.nextCity(&iLoop))
		{
			if (AI_deduceCitySite(pLoopCity))
			{
				if (!bPrimaryAreaOnly || AI_isPrimaryArea(pLoopCity->area()))
				{
					if (++iCount >= iMinimum)
						return true;
				}
			}
		}
	}
	return false;
}
// K-Mod end

bool CvTeamAI::AI_isWarPossible() const
{
	if (getAtWarCount(false) > 0)
	{
		return true;
	}

	if (GC.getGameINLINE().isOption(GAMEOPTION_ALWAYS_WAR))
	{
		return true;
	}

	if (!(GC.getGameINLINE().isOption(GAMEOPTION_ALWAYS_PEACE)) && !(GC.getGameINLINE().isOption(GAMEOPTION_NO_CHANGING_WAR_PEACE)))
	{
		return true;
	}

	return false;
}

// This function has been completely rewritten for K-Mod. The original BtS code, and the BBAI code have been deleted.
bool CvTeamAI::AI_isLandTarget(TeamTypes eTeam) const
{
	PROFILE_FUNC();
	const CvTeamAI& kOtherTeam = GET_TEAM(eTeam);

	int iLoop;
	for(CvArea* pLoopArea = GC.getMapINLINE().firstArea(&iLoop); pLoopArea != NULL; pLoopArea = GC.getMapINLINE().nextArea(&iLoop))
	{
		if (AI_isPrimaryArea(pLoopArea) && kOtherTeam.AI_isPrimaryArea(pLoopArea))
			return true;
	}

	// MOD - START - Cached Team Members
	for (int iOurMember = 0; iOurMember < getNumLivingTeamMembers(); iOurMember++)
	{
		const CvPlayerAI& kOurPlayer = GET_PLAYER(getLivingTeamMember(iOurMember));
	// MOD - END - Cached Team Members

		int iL1;
		for (CvCity* pOurCity = kOurPlayer.firstCity(&iL1); pOurCity; pOurCity = kOurPlayer.nextCity(&iL1))
		{
			if (!kOurPlayer.AI_isPrimaryArea(pOurCity->area()))
				continue;
			// city in a primary area.
			// MOD - START - Cached Team Members
			for (int iTheirMember = 0; iTheirMember < kOtherTeam.getNumLivingTeamMembers(); iTheirMember++)
			{
				const CvPlayerAI& kTheirPlayer = GET_PLAYER(kOtherTeam.getLivingTeamMember(iTheirMember));
				if (!kTheirPlayer.AI_isPrimaryArea(pOurCity->area()))
					continue;
			// MOD - END - Cached Team Members

				std::vector<TeamTypes> teamVec;
				teamVec.push_back(getID());
				teamVec.push_back(eTeam);
				FAStar* pTeamStepFinder = gDLL->getFAStarIFace()->create();
				gDLL->getFAStarIFace()->Initialize(pTeamStepFinder, GC.getMapINLINE().getGridWidthINLINE(), GC.getMapINLINE().getGridHeightINLINE(), GC.getMapINLINE().isWrapXINLINE(), GC.getMapINLINE().isWrapYINLINE(), stepDestValid, stepHeuristic, stepCost, teamStepValid, stepAdd, NULL, NULL);
				gDLL->getFAStarIFace()->SetData(pTeamStepFinder, &teamVec);

				int iL2;
				for (CvCity* pTheirCity = kTheirPlayer.firstCity(&iL2); pTheirCity; pTheirCity = kTheirPlayer.nextCity(&iL2))
				{
					if (pTheirCity->area() != pOurCity->area())
						continue;


					if (gDLL->getFAStarIFace()->GeneratePath(pTeamStepFinder, pOurCity->getX_INLINE(), pOurCity->getY_INLINE(), pTheirCity->getX_INLINE(), pTheirCity->getY_INLINE(), false, 0, true))
					{
						// good.
						gDLL->getFAStarIFace()->destroy(pTeamStepFinder);
						return true;
					}
				}
				gDLL->getFAStarIFace()->destroy(pTeamStepFinder);
			}
		}
	}

	return false;
}

// MOD - START - RI - War Plan Land Route
// Can our land units actually walk to eTeam, given whose borders are open to us? AI_isLandTarget accepts a shared primary
// area without looking at the territory in between.
bool CvTeamAI::AI_hasLandRouteTo(TeamTypes eTeam) const
{
	PROFILE_FUNC();
	const CvTeamAI& kOtherTeam = GET_TEAM(eTeam);

	std::vector<TeamTypes> teamVec;
	teamVec.push_back(getID());
	teamVec.push_back(eTeam);

	for (int iOurMember = 0; iOurMember < getNumLivingTeamMembers(); iOurMember++)
	{
		const CvPlayerAI& kOurPlayer = GET_PLAYER(getLivingTeamMember(iOurMember));

		int iL1;
		for (CvCity* pOurCity = kOurPlayer.firstCity(&iL1); pOurCity != NULL; pOurCity = kOurPlayer.nextCity(&iL1))
		{
			if (kOtherTeam.countNumCitiesByArea(pOurCity->area()) == 0)
			{
				continue;
			}

			FAStar* pTeamStepFinder = gDLL->getFAStarIFace()->create();
			gDLL->getFAStarIFace()->Initialize(pTeamStepFinder, GC.getMapINLINE().getGridWidthINLINE(), GC.getMapINLINE().getGridHeightINLINE(), GC.getMapINLINE().isWrapXINLINE(), GC.getMapINLINE().isWrapYINLINE(), stepDestValid, stepHeuristic, stepCost, teamStepValid, stepAdd, NULL, NULL);
			gDLL->getFAStarIFace()->SetData(pTeamStepFinder, &teamVec);

			for (int iTheirMember = 0; iTheirMember < kOtherTeam.getNumLivingTeamMembers(); iTheirMember++)
			{
				const CvPlayerAI& kTheirPlayer = GET_PLAYER(kOtherTeam.getLivingTeamMember(iTheirMember));

				int iL2;
				for (CvCity* pTheirCity = kTheirPlayer.firstCity(&iL2); pTheirCity != NULL; pTheirCity = kTheirPlayer.nextCity(&iL2))
				{
					if (pTheirCity->area() == pOurCity->area()
						&& gDLL->getFAStarIFace()->GeneratePath(pTeamStepFinder, pOurCity->getX_INLINE(), pOurCity->getY_INLINE(), pTheirCity->getX_INLINE(), pTheirCity->getY_INLINE(), false, 0, true))
					{
						gDLL->getFAStarIFace()->destroy(pTeamStepFinder);
						return true;
					}
				}
			}
			gDLL->getFAStarIFace()->destroy(pTeamStepFinder);
		}
	}
	return false;
}
// MOD - END - RI - War Plan Land Route

// this determines if eTeam or any of its allies are land targets of us
bool CvTeamAI::AI_isAllyLandTarget(TeamTypes eTeam) const
{
	for (int iTeam = 0; iTeam < MAX_CIV_TEAMS; iTeam++)
	{
		CvTeam& kLoopTeam = GET_TEAM((TeamTypes)iTeam);
		if (iTeam != getID())
		{
			if (iTeam == eTeam || kLoopTeam.isVassal(eTeam) || GET_TEAM(eTeam).isVassal((TeamTypes)iTeam) || kLoopTeam.isDefensivePact(eTeam))
			{
				if (AI_isLandTarget((TeamTypes)iTeam))
				{
					return true;
				}
			}
		}
	}

	return false;
}


bool CvTeamAI::AI_shareWar(TeamTypes eTeam) const
{
	int iI;

	for (iI = 0; iI < MAX_CIV_TEAMS; iI++)
	{
		if (GET_TEAM((TeamTypes)iI).isAlive() && !GET_TEAM((TeamTypes)iI).isMinorCiv())
		{
			if ((iI != getID()) && (iI != eTeam))
			{
				if (isAtWar((TeamTypes)iI) && GET_TEAM(eTeam).isAtWar((TeamTypes)iI))
				{
					return true;
				}
			}
		}
	}

	return false;
}


AttitudeTypes CvTeamAI::AI_getAttitude(TeamTypes eTeam, bool bForced) const
{
	int iAttitude;
	int iCount;

	//FAssertMsg(eTeam != getID(), "shouldn't call this function on ourselves");
	// K-Mod
	if (eTeam == getID())
		return ATTITUDE_FRIENDLY;
	// K-Mod end

	iAttitude = 0;
	iCount = 0;

	// TODO: Just use AI_getAttitudeVal instead of duplicating the code here? What would that mean for the default attitude?

	// MOD - START - Cached Team Members
	const CvTeamAI& kOtherTeam = GET_TEAM(eTeam);
	for (int iOurMember = 0; iOurMember < getNumLivingTeamMembers(); iOurMember++)
	{
		const CvPlayerAI& kOurPlayer = GET_PLAYER(getLivingTeamMember(iOurMember));

		for (int iTheirMember = 0; iTheirMember < kOtherTeam.getNumLivingTeamMembers(); iTheirMember++)
		{
			PlayerTypes eTheirPlayer = kOtherTeam.getLivingTeamMember(iTheirMember);

			// K-Mod. Removed attitude averaging between vassals and masters
			iAttitude += kOurPlayer.AI_getAttitudeVal(eTheirPlayer, bForced); // bbai. Average values rather than attitudes directly.
			iCount++;
		}
	}
	// MOD - END - Cached Team Members

	if (iCount > 0)
	{
		// return ((AttitudeTypes)(iAttitude / iCount));
		return CvPlayerAI::AI_getAttitudeFromValue(iAttitude/iCount); // bbai / K-Mod
	}

	return ATTITUDE_CAUTIOUS;
}


int CvTeamAI::AI_getAttitudeVal(TeamTypes eTeam, bool bForced) const
{
	int iAttitudeVal;
	int iCount;

	FAssertMsg(eTeam != getID(), "shouldn't call this function on ourselves");

	iAttitudeVal = 0;
	iCount = 0;

	// MOD - START - Cached Team Members (poyuzhe)
	const CvTeamAI& kOtherTeam = GET_TEAM(eTeam);
	for (int iOurMember = 0; iOurMember < getNumLivingTeamMembers(); iOurMember++)
	{
		const CvPlayerAI& kOurPlayer = GET_PLAYER(getLivingTeamMember(iOurMember));

		for (int iTheirMember = 0; iTheirMember < kOtherTeam.getNumLivingTeamMembers(); iTheirMember++)
		{
			PlayerTypes eTheirPlayer = kOtherTeam.getLivingTeamMember(iTheirMember);

			iAttitudeVal += kOurPlayer.AI_getAttitudeVal(eTheirPlayer, bForced);
			iCount++;
		}
	}
	// MOD - END - Cached Team Members (poyuzhe)

	if (iCount > 0)
	{
		return (iAttitudeVal / iCount);
	}

	return 0;
}


int CvTeamAI::AI_getMemoryCount(TeamTypes eTeam, MemoryTypes eMemory) const
{
	int iMemoryCount;
	int iCount;
	//int iI, iJ;

	FAssertMsg(eTeam != getID(), "shouldn't call this function on ourselves");

	iMemoryCount = 0;
	iCount = 0;

	// MOD - START - Cached Team Members (poyuzhe)
	const CvTeamAI& kOtherTeam = GET_TEAM(eTeam);
	for (int iOurMember = 0; iOurMember < getNumLivingTeamMembers(); iOurMember++)
	{
		const CvPlayerAI& kOurPlayer = GET_PLAYER(getLivingTeamMember(iOurMember));

		for (int iTheirMember = 0; iTheirMember < kOtherTeam.getNumLivingTeamMembers(); iTheirMember++)
		{
			PlayerTypes eTheirPlayer = kOtherTeam.getLivingTeamMember(iTheirMember);

			iMemoryCount += kOurPlayer.AI_getMemoryCount(eTheirPlayer, eMemory);
			iCount++;
		}
	}
	// MOD - END - Cached Team Members (poyuzhe)

	if (iCount > 0)
	{
		return (iMemoryCount / iCount);
	}

	return 0;
}


int CvTeamAI::AI_chooseElection(const VoteSelectionData& kVoteSelectionData) const
{
	VoteSourceTypes eVoteSource = kVoteSelectionData.eVoteSource;

	FAssert(!isHuman());
	FAssert(GC.getGameINLINE().getSecretaryGeneral(eVoteSource) == getID());

	int iBestVote = -1;
	int iBestValue = 0;

	for (int iI = 0; iI < (int)kVoteSelectionData.aVoteOptions.size(); ++iI)
	{
		VoteTypes eVote = kVoteSelectionData.aVoteOptions[iI].eVote;
		CvVoteInfo& kVoteInfo = GC.getVoteInfo(eVote);

		FAssert(kVoteInfo.isVoteSourceType(eVoteSource));

		FAssert(GC.getGameINLINE().isChooseElection(eVote));
		bool bValid = true;

		if (!GC.getGameINLINE().isTeamVote(eVote))
		{
			// MOD - START - Cached Team Members
			for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
			{
				PlayerVoteTypes eVote = GET_PLAYER(*it).AI_diploVote(kVoteSelectionData.aVoteOptions[iI], eVoteSource, true);

				if (eVote != PLAYER_VOTE_YES || eVote == GC.getGameINLINE().getVoteOutcome((VoteTypes)iI))
				{
					bValid = false;
					break;
				}
			}
			// MOD - END - Cached Team Members
		}

		if (bValid)
		{
			int iValue = (1 + GC.getGameINLINE().getSorenRandNum(10000, "AI Choose Vote"));

			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				iBestVote = iI;
			}
		}
	}

	return iBestVote;
}

// K-Mod. New war evaluation functions. WIP
// Very rough estimate of what would be gained by conquering the target - in units of Gold/turn (kind of).
// MOD - START - RI - War economy
// Our team's break-even gold slider (percent, unbounded - above 100 we lose gold even at a full gold slider).
// Every captured city adds maintenance, and no war pays for itself in the short run, so this is how much room
// we have to absorb a conquest. A war we already have a plan against is judged with an allowance, so that the
// unit upkeep of mobilising for it does not talk us out of it; strength is judged separately (commitment cost),
// and a target that has outgrown us still drops the plan.
int CvTeamAI::AI_warEconomyBreakEven(TeamTypes eTarget) const
{
	int iBreakEven = 0;
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
		iBreakEven += GET_PLAYER(*it).AI_estimateBreakEvenGoldPercent(false);
	iBreakEven /= std::max(1, getAliveCount());

	if (eTarget != NO_TEAM && AI_getWarPlan(eTarget) != NO_WARPLAN)
		iBreakEven -= GC.getCachedINT(GD_WAR_ECONOMY_COMMITTED_ALLOWANCE);

	return iBreakEven;
}

// Percentage of the spoils of a war we would declare that we can actually use at a given break-even:
// 100 up to KNEE-30, easing to 80 at KNEE, then falling steeply to 0 at 100 - declaring a war on an
// economy that cannot break even is suicidal however well the war goes.
int CvTeamAI::AI_warEconomySpoilsPercent(int iBreakEven)
{
	const int iKnee = range(GC.getCachedINT(GD_WAR_ECONOMY_KNEE), 31, 99);
	const int iSoft = iKnee - 30;

	if (iBreakEven <= iSoft)
		return 100;
	if (iBreakEven <= iKnee)
		return 100 - 20 * (iBreakEven - iSoft) / 30;
	return std::max(0, 80 - 80 * (iBreakEven - iKnee) / (100 - iKnee));
}

int CvTeamAI::AI_warSpoilsValue(TeamTypes eTarget, WarPlanTypes eWarPlan) const
{
	return AI_warSpoilsValue(eTarget, eWarPlan, AI_warEconomyBreakEven(eTarget));
}
// MOD - END - RI - War economy

int CvTeamAI::AI_warSpoilsValue(TeamTypes eTarget, WarPlanTypes eWarPlan, int iWarEconomyBreakEven) const // MOD - RI - War economy: iWarEconomyBreakEven
{
	PROFILE_FUNC();

	FAssert(eTarget != getID());
	const CvTeamAI& kTargetTeam = GET_TEAM(eTarget);
	bool bAggresive = GC.getGameINLINE().isOption(GAMEOPTION_AGGRESSIVE_AI);

	// Deny factor: the percieved value of denying the enemy team of its resources (generally)
	int iDenyFactor = bAggresive
		? 40 - AI_getAttitudeWeight(eTarget)/3
		: 20 - AI_getAttitudeWeight(eTarget)/2;

	iDenyFactor += AI_getWorstEnemy() == eTarget ? 20 : 0; // (in addition to attitude pentalities)

	if (kTargetTeam.AI_isAnyMemberDoVictoryStrategyLevel3())
	{
		if (kTargetTeam.AI_isAnyMemberDoVictoryStrategyLevel4())
		{
			iDenyFactor += AI_isAnyMemberDoVictoryStrategyLevel4() ? 50 : 30;
		}

		if (bAggresive || AI_isAnyMemberDoVictoryStrategy(AI_VICTORY_CONQUEST3))
		{
			iDenyFactor += 20;
		}

		if (GC.getGameINLINE().getTeamRank(eTarget) < GC.getGameINLINE().getTeamRank(getID()))
		{
			iDenyFactor += 10;
		}
	}
	if (AI_isAnyMemberDoVictoryStrategy(AI_VICTORY_CONQUEST4 | AI_VICTORY_DOMINATION4))
	{
		iDenyFactor += 20;
	}

	int iRankDelta = GC.getGameINLINE().getTeamRank(getID()) - GC.getGameINLINE().getTeamRank(eTarget);
	if (iRankDelta > 0)
	{
		int iRankHate = 0;
		for (PlayerTypes eLoopPlayer = (PlayerTypes)0; eLoopPlayer < MAX_CIV_PLAYERS; eLoopPlayer=(PlayerTypes)(eLoopPlayer+1))
		{
			const CvPlayerAI& kLoopPlayer = GET_PLAYER(eLoopPlayer);
			if (kLoopPlayer.getTeam() == getID() && kLoopPlayer.isAlive())
				iRankHate += GC.getLeaderHeadInfo(kLoopPlayer.getLeaderType()).getWorseRankDifferenceAttitudeChange(); // generally around 0-3
		}

		if (iRankHate > 0)
		{
			int iTotalTeams = GC.getGameINLINE().countCivTeamsEverAlive();
			iDenyFactor += (100 - AI_getAttitudeWeight(eTarget)) * (iRankHate * iRankDelta + (iTotalTeams+1)/2) / std::max(1, 8*(iTotalTeams + 1)*getAliveCount());
			// that's a max of around 200 * 3 / 8. ~ 75
		}
	}

	bool bImminentVictory = kTargetTeam.AI_getLowestVictoryCountdown() >= 0;

	bool bTotalWar = eWarPlan == WARPLAN_TOTAL || eWarPlan == WARPLAN_PREPARING_TOTAL;
	bool bOverseasWar = !AI_hasSharedPrimaryArea(eTarget);

	int iGainedValue = 0;
	int iDeniedValue = 0;

	// Cities & Land
	int iPopCap = 2 + getTotalPopulation(false) / std::max(1, getNumCities()); // max number of plots to consider the value of.
	int iYieldMultiplier = 0; // multiplier for the value of plot yields.
	// MOD - START - Cached Team Members
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		const CvPlayerAI& kLoopPlayer = GET_PLAYER(*it);
	// MOD - END - Cached Team Members
		int iFoodMulti = kLoopPlayer.AI_averageYieldMultiplier(YIELD_FOOD);
		iYieldMultiplier += kLoopPlayer.AI_averageYieldMultiplier(YIELD_PRODUCTION) * iFoodMulti / 100;
		iYieldMultiplier += kLoopPlayer.AI_averageYieldMultiplier(YIELD_COMMERCE) * iFoodMulti / 100;
	}
	iYieldMultiplier /= std::max(1, 2 * getAliveCount());
	// now.. here's a bit of ad-hoccery.
	// the actual yield multiplayer is not the only thing that goes up as the game progresses.
	// the raw produce of land also tends to increase, as improvements become more powerful. Therefore...:
	iYieldMultiplier = iYieldMultiplier * (1 + GET_PLAYER(getLeaderID()).getCurrentEra() + GC.getNumEraInfos()) / std::max(1, GC.getNumEraInfos());
	//

	std::set<int> nearby_cities; // Ungomma: set of city IDs located in the same plot groups (thus, connected) to close cities (AI_highestTeamCloseness > 0).

	// MOD - START - Cached Team Members
	for (int iTargetMember = 0; iTargetMember < kTargetTeam.getNumLivingTeamMembers(); iTargetMember++)
	{
		PlayerTypes eLoopPlayer = kTargetTeam.getLivingTeamMember(iTargetMember);
		const CvPlayerAI& kLoopPlayer = GET_PLAYER(eLoopPlayer);
	// MOD - END - Cached Team Members

		int iLoop;
		for (CvCity* pLoopCity = kLoopPlayer.firstCity(&iLoop); pLoopCity; pLoopCity = kLoopPlayer.nextCity(&iLoop))
		{
			if (!AI_deduceCitySite(pLoopCity))
				continue;

			int iCityValue = pLoopCity->getPopulation();

			bool bCoastal = pLoopCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN());
			iCityValue += bCoastal ? 2 : 0;

			// plots
			std::vector<int> plot_values;
			for (int i = 1; i < NUM_CITY_PLOTS; i++) // don't count city plot
			{
				CvPlot* pLoopPlot = pLoopCity->getCityIndexPlot(i);
				if (!pLoopPlot || !pLoopPlot->isRevealed(getID(), false) || pLoopPlot->getWorkingCity() != pLoopCity)
					continue;

				if (pLoopPlot->isWater() && !(bCoastal && pLoopPlot->calculateNatureYield(YIELD_FOOD, getID()) >= GC.getFOOD_CONSUMPTION_PER_POPULATION()))
					continue;

				// This is a very rough estimate of the value of the plot. It's a bit ad-hoc. I'm sorry about that, but I want it to be fast.
				//BonusTypes eBonus = pLoopPlot->getBonusType(getID());
				int iPlotValue = 0;
				iPlotValue += 3 * pLoopPlot->calculateBestNatureYield(YIELD_FOOD, getID()); // don't ignore floodplains
				iPlotValue += 2 * pLoopPlot->calculateNatureYield(YIELD_PRODUCTION, getID(), true); // ignore forest
				iPlotValue += GC.getTerrainInfo(pLoopPlot->getTerrainType()).getYield(YIELD_FOOD) >= GC.getFOOD_CONSUMPTION_PER_POPULATION() ? 1 : 0; // bonus for grassland
				iPlotValue += pLoopPlot->isRiver() ? 1 : 0;
				if (pLoopPlot->getBonusType(getID()) != NO_BONUS)
					iPlotValue = iPlotValue * 3/2;
				iPlotValue += pLoopPlot->getYield(YIELD_COMMERCE) / 2; // include some value for existing towns.

				plot_values.push_back(iPlotValue);
			}
			std::partial_sort(plot_values.begin(), plot_values.begin() + std::min(iPopCap, (int)plot_values.size()), plot_values.end(), std::greater<int>());
			iCityValue = std::accumulate(plot_values.begin(), plot_values.begin() + std::min(iPopCap, (int)plot_values.size()), iCityValue);
			iCityValue = iCityValue * iYieldMultiplier / 100;

			// holy city value
			for (ReligionTypes i = (ReligionTypes)0; i < GC.getNumReligionInfos(); i=(ReligionTypes)(i+1))
			{
				if (pLoopCity->isHolyCity(i))
					iCityValue += std::max(0, GC.getGameINLINE().countReligionLevels(i) / (pLoopCity->hasShrine(i) ? 1 : 2) - 4);
				// note: the -4 at the end is mostly there to offset the 'wonder' value that will be added later.
				// I don't want to double-count the value of the shrine, and the religion without the shrine isn't worth much anyway.
			}

			// corp HQ value
			for (CorporationTypes i = (CorporationTypes)0; i < GC.getNumCorporationInfos(); i=(CorporationTypes)(i+1))
			{
				if (pLoopCity->isHeadquarters(i))
					iCityValue += std::max(0, 2 * GC.getGameINLINE().countCorporationLevels(i) - 4);
			}

			// wonders
			iCityValue += 4 * pLoopCity->getNumActiveWorldWonders();

			// denied
			iDeniedValue += iCityValue * iDenyFactor / 100;
			if (2*pLoopCity->getCulture(eLoopPlayer) > pLoopCity->getCultureThreshold(GC.getGameINLINE().culturalVictoryCultureLevel()))
			{
				iDeniedValue += (kLoopPlayer.AI_isDoVictoryStrategy(AI_VICTORY_CULTURE4) ? 100 : 30) * iDenyFactor / 100;
			}
			if (bImminentVictory && pLoopCity->isCapital())
			{
				iDeniedValue += 200 * iDenyFactor / 100;
			}

			// gained
			int iGainFactor = 0;
			if (bTotalWar)
			{
				if (AI_isPrimaryArea(pLoopCity->area()))
					iGainFactor = 55;
				else
				{
					if (bOverseasWar && GET_PLAYER(pLoopCity->getOwnerINLINE()).AI_isPrimaryArea(pLoopCity->area()))
						iGainFactor = 40;
					else
						iGainFactor = 30;

					iGainFactor += AI_isAnyMemberDoVictoryStrategy(AI_VICTORY_CONQUEST3 | AI_VICTORY_DOMINATION2) ? 10 : 0;
				}
			}
			else
			{
				if (AI_isPrimaryArea(pLoopCity->area()))
					iGainFactor = 35;
				else
					iGainFactor = 20;
			}
		
			// Ungomma: prefer close cities and nearby: closer than 22 plots (close enough) in the same area
			bool bIsClose = pLoopCity->AI_highestTeamCloseness(getID()) > 0;
			bool bIsNearby = false;
			if (!bIsClose && AI_isPrimaryArea(pLoopCity->area()))
			{
				const CvCity* pOurClosestCity = GC.getMap().findCity(pLoopCity->plot()->getX(), pLoopCity->plot()->getY(), NO_PLAYER, getID());
				int iDistance = plotDistance(pOurClosestCity->getX_INLINE(), pOurClosestCity->getY_INLINE(), pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE());
				if (iDistance < 10) // Ungomma: closeness is determined by _path_ length if we are in the same area; path might be long while we are separated by a few plots of water
					bIsClose = true;
				else if (iDistance < 25) // Ungomma: world size should probably be taken into account, but on giant maps I still don't want this value to exceed a distance of 10-20 turns
					bIsNearby = true;

			}
			if (bIsClose || bIsNearby)
			{
				nearby_cities.insert(pLoopCity->getID());
			}
	
			if (pLoopCity->AI_highestTeamCloseness(getID()) > 0)
			{
				iGainFactor += 45;
			} else if (bIsNearby)
			{
				iGainFactor += 15;
			}

			// MOD - START - RI - War economy
			// A remote city is a maintenance burden (distance, and overseas also colony maintenance). How much
			// of it we can use depends on how much slack our economy has to carry it.
			if (!bIsClose && !bIsNearby)
			{
				const int iRemoteBreakEven = range(iWarEconomyBreakEven, 0, 100);
				const int iEconPenalty = AI_isPrimaryArea(pLoopCity->area()) ? iRemoteBreakEven / 2 : iRemoteBreakEven * 2 / 3;
				iGainFactor = iGainFactor * (100 - iEconPenalty) / 100;
			}
			// MOD - END - RI - War economy

			iGainedValue += iCityValue * iGainFactor / 100;
		}
	}

	// Resources
	std::vector<int> bonuses(GC.getNumBonusInfos(), 0); // percentage points
	for (int i = 0; i < GC.getMapINLINE().numPlotsINLINE(); i++)
	{
		CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(i);

		if (pLoopPlot->getTeam() == eTarget)
		{
			// note: There are ways of knowning that the team has resources even if the plot cannot be seen; so my handling of isRevealed is a bit ad-hoc.
			BonusTypes eBonus = pLoopPlot->getNonObsoleteBonusType(getID());
			if (eBonus != NO_BONUS)
			{
				// Ungomma: value close bonuses which are already in our plotGroups

				bool close = false;
				if (pLoopPlot->isRevealed(getID(), false))
				{
					for (int iOurPlayer = 0; iOurPlayer < getNumLivingTeamMembers(); iOurPlayer++)
					{
						PlayerTypes eLoopPlayer = getLivingTeamMember(iOurPlayer);
						CvPlotGroup* pPlotGroup = pLoopPlot->getPlotGroup(eLoopPlayer);
						if (pPlotGroup!=NULL)
						{
							close = true;
							break;
						}
					}
				}	
				if (AI_isPrimaryArea(pLoopPlot->area())) 
					bonuses[eBonus] += (bTotalWar ? 30 : 15) * (close ? 2 : 1);
				else
					bonuses[eBonus] += (bTotalWar ? 15 : 0) * (close ? 2 : 1); // MOD - RI - War economy: was 5/2 (integer division, i.e. already 2)
			}
		}
	}
	for (BonusTypes i = (BonusTypes)0; i < GC.getNumBonusInfos(); i=(BonusTypes)(i+1))
	{
		if (bonuses[i] > 0)
		{
			int iBonusValue = 0;
			int iMissing = 0;

			// MOD - START - Cached Team Members
			for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
			{
				const CvPlayerAI& kLoopPlayer = GET_PLAYER(*it);
			// MOD - END - Cached Team Members
				iBonusValue += kLoopPlayer.AI_bonusVal(i, 0, true);
				if (kLoopPlayer.getNumAvailableBonuses(i) == 0)
					iMissing++;
			}
			iBonusValue += GC.getBonusInfo(i).getAIObjective(); // (support for mods.)
			iBonusValue = iBonusValue * getNumCities() * (std::min(100*iMissing, bonuses[i]) + std::max(0, bonuses[i] - 100*iMissing)/8) / std::max(1, 400 * getAliveCount());
			//
			iGainedValue += iBonusValue;
			// ignore denied value.
		}
	}

	// magnify the gained value based on how many of the target's cities are nearby
	int iNearbyCities = nearby_cities.size();

	iGainedValue *= 75 + 50 * iNearbyCities / std::max(1, kTargetTeam.getNumCities());
	iGainedValue /= 100;

	// amplify the gained value if we are aiming for a conquest or domination victory
	if (AI_isAnyMemberDoVictoryStrategy(AI_VICTORY_CONQUEST2 | AI_VICTORY_DOMINATION2))
		iGainedValue = iGainedValue * 4/3;

	// reduce the gained value based on how many other teams are at war with the target
	// similar to the way the target's strength estimate is reduced.
	iGainedValue *= 2;
	 
	iGainedValue /= (isAtWar(eTarget) ? 1 : 2) + kTargetTeam.getAtWarCount(true, true);
	
	if (kTargetTeam.AI_isAnyMemberScary())
	{
		for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; iPlayer++ )
		{
			if ( GET_PLAYER((PlayerTypes)iPlayer).getTeam() == getID() && (GET_PLAYER((PlayerTypes)iPlayer).getCurrentEra() < 3))
			{
				iGainedValue = 0;
				iDeniedValue = 0;
			}
			if ( GET_PLAYER((PlayerTypes)iPlayer).getTeam() == getID() && (GET_PLAYER((PlayerTypes)iPlayer).getCurrentEra() > 2))
			{
				iGainedValue *= 100;
			}
		}
	}
	// let us absolutely not target civs that have tribal forts before Renaissance

	return iGainedValue + iDeniedValue;
}

int CvTeamAI::AI_warCommitmentCost(TeamTypes eTarget, WarPlanTypes eWarPlan) const
{
	PROFILE_FUNC();
	// Things to consider:
	//
	// risk of losing cities
	// relative unit strength
	// relative current power
	// productivity
	// war weariness
	// diplomacy
	// opportunity cost (need for expansion, research, etc.)

	// For most parts of the calculation, it is actually more important to consider the master of the target rather than the target itself.
	// (this is important for defensive pacts; and it also affects relative power, relative productivity, and so on.)
	TeamTypes eTargetMaster = GET_TEAM(eTarget).getMasterTeam();
	FAssert(eTargetMaster == eTarget || GET_TEAM(eTarget).isAVassal());

	const CvTeamAI& kTargetMasterTeam = GET_TEAM(eTargetMaster);

	bool bTotalWar = eWarPlan == WARPLAN_TOTAL || eWarPlan == WARPLAN_PREPARING_TOTAL;
	bool bAttackWar = bTotalWar || (eWarPlan == WARPLAN_DOGPILE && kTargetMasterTeam.getAtWarCount(true) + (isAtWar(eTarget) ? 0 : 1) > 1);
	bool bPendingDoW = !isAtWar(eTarget) && eWarPlan != WARPLAN_ATTACKED && eWarPlan != WARPLAN_ATTACKED_RECENT;
	// MOD - START - RI - War horizon
	// Overextension - the enemies we are already fighting, and the enemy-power penalty steps - matters less the
	// closer the game's turn limit: when pricing a new war, weight both by the turns left (100 without a limit).
	const int iWarHorizonPercent = !bPendingDoW ? 100 : std::max(GC.getCachedINT(GD_AI_WAR_HORIZON_MIN_PERCENT),
		GC.getGameINLINE().AI_horizonPercent(GC.getCachedINT(GD_AI_WAR_HORIZON_TURNS)));
	const int iEnemyPowerPercent = AI_getEnemyPowerPercent() * iWarHorizonPercent / 100;
	// MOD - END - RI - War horizon

	int iTotalCost = 0;

	// Estimate of military production costs
	{
		// Base commitment for a war of this type.
		int iCommitmentPerMil = bTotalWar ? 540 : 250;
		const int iBaseline = -25; // this value will be added to iCommitmentPerMil at the end of the calculation.

		// scale based on our current strength relative to our enemies.
		// cf. with code in AI_calculateAreaAIType
		{
			int iWarSuccessRating = isAtWar(eTarget) ? AI_getWarSuccessRating() : 0;
			int iOurRelativeStrength = 100 * getPower(true) / (AI_countMilitaryWeight(0) + 20); // whether to include vassals is a tricky issue...
			// MOD - START - RI - Offensive-alliance symmetric war valuation
			// The enemy sum below counts the target's defensive-pact allies (they defend it). RI pacts
			// are offensive (BBAI_DEFENSIVE_PACT_BEHAVIOR=2), so OUR pact allies join our attack too -
			// count their strength on our side, mirroring the line above. Otherwise a lone civ prices
			// every war on an allied bloc as unaffordable, AI_startWarVal returns <=0, and the
			// PREPARING_LIMITED maturation re-check (AI_doWar) bins the plan before it can declare.
			if (bPendingDoW && GC.getBBAI_DEFENSIVE_PACT_BEHAVIOR() > 1)
			{
				for (TeamTypes iAlly = (TeamTypes)0; iAlly < MAX_CIV_TEAMS; iAlly = (TeamTypes)(iAlly + 1))
				{
					const CvTeamAI& kAllyTeam = GET_TEAM(iAlly);
					if (!kAllyTeam.isAlive() || iAlly == getID() || iAlly == eTarget)
						continue;
					if (isDefensivePact(iAlly)) // a pact partner that would join our declared war
						iOurRelativeStrength += 100 * kAllyTeam.getPower(true) / (kAllyTeam.AI_countMilitaryWeight(0) + 20);
				}
			}
			// MOD - END - RI - Offensive-alliance symmetric war valuation
			// Sum the relative strength for all enemies, including existing wars and wars with civs attached to the target team.
			int iEnemyRelativeStrength = 0;
			int iFreePowerBonus = GC.getUnitInfo(GC.getGameINLINE().getBestLandUnit()).getPowerValue() * 2;
			for (TeamTypes i = (TeamTypes)0; i < MAX_CIV_TEAMS; i=(TeamTypes)(i+1))
			{
				const CvTeamAI& kLoopTeam = GET_TEAM(i);
				if (!kLoopTeam.isAlive() || i == getID() || kLoopTeam.isVassal(getID()))
					continue;

				// note: this still doesn't count vassal siblings. (ie. if the target is a vassal, this will not count the master's other vassals.)
				// also, the vassals of defensive pact civs are currently not counted either.
				if (isAtWar(i) || i == eTargetMaster || kLoopTeam.isVassal(eTargetMaster) || (bPendingDoW && kLoopTeam.isDefensivePact(eTargetMaster)))
				{
					// the + power is meant to account for the fact that the target may get stronger while we are planning for war - especially early in the game.
					// use a slightly reduced value if we're actually not intending to attack this target. (full weight to all enemies in defensive wars)
					int iWeight = !bAttackWar || isAtWar(i) || i == eTarget ? 100 : 80;
					// MOD - START - RI - War horizon: wars we are already fighting, other than with the target's own bloc
					if (isAtWar(i) && i != eTargetMaster && !kLoopTeam.isVassal(eTargetMaster))
						iWeight = iWeight * iWarHorizonPercent / 100;
					// MOD - END - RI - War horizon
					iEnemyRelativeStrength += iWeight * ((isAtWar(i) ? 0 : iFreePowerBonus) + kLoopTeam.getPower(false)) / (((isAtWar(i) ? 1 : 2) + kLoopTeam.getAtWarCount(true, true))*kLoopTeam.AI_countMilitaryWeight(0)/2 + 20);
				}
			}
			//

			//iCommitmentPerMil = iCommitmentPerMil * (100 * iEnemyRelativeStrength) / std::max(1, iOurRelativeStrength * (100+iWarSuccessRating/2));
			iCommitmentPerMil = iCommitmentPerMil * iEnemyRelativeStrength / std::max(1, iOurRelativeStrength);
		}

		// scale based on the relative size of our civilizations.
		int iOurProduction = AI_estimateTotalYieldRate(YIELD_PRODUCTION); // (note: this is separate from our total production, because I use it again a bit later.)
		{
			int iOurTotalProduction = iOurProduction * 100;
			int iEnemyTotalProduction = 0;
			const int iVassalFactor = 60; // only count some reduced percentage of vassal production.
			// Note: I've chosen not to count the production of the target's other enemies.

			for (TeamTypes i = (TeamTypes)0; i < MAX_CIV_TEAMS; i=(TeamTypes)(i+1))
			{
				const CvTeamAI& kLoopTeam = GET_TEAM(i);
				if (!kLoopTeam.isAlive() || i == getID()) // our team is already counted.
					continue;

				if (kLoopTeam.isVassal(getID()))
					iOurTotalProduction += kLoopTeam.AI_estimateTotalYieldRate(YIELD_PRODUCTION) * iVassalFactor;
				// MOD - RI - Offensive-alliance symmetric war valuation: our own pact allies join our
				// attack (BBAI_DEFENSIVE_PACT_BEHAVIOR=2), so their production supports the war too -
				// mirror the enemy-bloc production counted below, or this ratio prices a bloc-backed war
				// as if we fought it alone (the second half of why commit stayed huge even at bloc parity).
				else if (bPendingDoW && GC.getBBAI_DEFENSIVE_PACT_BEHAVIOR() > 1 && isDefensivePact(i))
					iOurTotalProduction += kLoopTeam.AI_estimateTotalYieldRate(YIELD_PRODUCTION) * 100;
				else if (i == eTargetMaster)
					iEnemyTotalProduction += kLoopTeam.AI_estimateTotalYieldRate(YIELD_PRODUCTION) * 100;
				else if (kLoopTeam.isVassal(eTargetMaster))
					iEnemyTotalProduction += kLoopTeam.AI_estimateTotalYieldRate(YIELD_PRODUCTION) * iVassalFactor;
				else if (isAtWar(i) || (bPendingDoW && kLoopTeam.isDefensivePact(eTargetMaster)))
					iEnemyTotalProduction += kLoopTeam.AI_estimateTotalYieldRate(YIELD_PRODUCTION) * 100;
			}

			iCommitmentPerMil *= 6 * iEnemyTotalProduction + iOurTotalProduction;
			iCommitmentPerMil /= std::max(1, iEnemyTotalProduction + 6 * iOurTotalProduction);
		}

		// scale based on the relative strengths of our units
		{
			int iEnemyUnit = std::max(30, kTargetMasterTeam.getTypicalUnitValue(NO_UNITAI, DOMAIN_LAND));

			int iOurAttackUnit = std::max(30, getTypicalUnitValue(UNITAI_ATTACK, DOMAIN_LAND));
			int iOurCityAttackUnit = std::max(30, getTypicalUnitValue(UNITAI_ATTACK_CITY, DOMAIN_LAND));
			int iOurDefenceUnit = std::max(30, getTypicalUnitValue(UNITAI_CITY_DEFENSE, DOMAIN_LAND));
			int iHighScale = 30 + 70 * std::max(std::max(iOurAttackUnit, iOurCityAttackUnit), iOurDefenceUnit) / iEnemyUnit;
			int iLowScale = 10 + 90 * std::min(std::min(iOurAttackUnit, iOurCityAttackUnit), iOurDefenceUnit) / iEnemyUnit;

			iCommitmentPerMil = std::min(iCommitmentPerMil, 300) * 100 / iHighScale + std::max(0, iCommitmentPerMil - 300) * 100 / iLowScale;

			// Adjust for overseas wars
			if (!AI_hasSharedPrimaryArea(eTarget))
			{
				int iOurNavy = getTypicalUnitValue(NO_UNITAI, DOMAIN_SEA);
				int iEnemyNavy = std::max(1, kTargetMasterTeam.getTypicalUnitValue(NO_UNITAI, DOMAIN_SEA)); // (using max here to avoid div-by-zero later on)

				// rescale (unused)
				/* {
					int x = std::max(2, iOurNavy + iEnemyNavy) / 2;
					iOurNavy = iOurNavy * 100 / x;
					iEnemyNavy = iEnemyNavy * 100 / x;
				} */

				// Note: Commitment cost is currently meant to take into account risk as well as resource requirements.
				//       But with overseas wars, the relative strength of navy units effects these things differently.
				//       If our navy is much stronger than theirs, then our risk is low but we still need to commit a
				//       just as much resources to win the land-war for an invasion.
				//       If their navy is stronger than ours, our risk is high and our resources will be higher too.
				//
				//       The current calculations are too simplistic to explicitly specify all that stuff.
				if (bTotalWar)
				{
					//iCommitmentPerMil = iCommitmentPerMil * (4*iOurNavy + 5*iEnemyNavy) / (8*iOurNavy + 1*iEnemyNavy);
					//iCommitmentPerMil = iCommitmentPerMil * 200 / std::min(200, iLowScale + iHighScale);
					//
					iCommitmentPerMil = iCommitmentPerMil * 200 / std::min(240, (iLowScale + iHighScale) * (9*iOurNavy + 1*iEnemyNavy) / (6*iOurNavy + 4*iEnemyNavy));
				}
				else
					iCommitmentPerMil = iCommitmentPerMil * (1*iOurNavy + 4*iEnemyNavy) / (4*iOurNavy + 1*iEnemyNavy);
			}
		}

		// increase the cost for distant targets...
		if (AI_teamCloseness(eTarget) == 0)
		{
			// ... in the early game.
			if (getNumCities() < GC.getWorldInfo(GC.getMapINLINE().getWorldSize()).getTargetNumCities() * getAliveCount())
				iCommitmentPerMil = iCommitmentPerMil * 3/2;
			/* else
				iCommitmentPerMil = iCommitmentPerMil * 5/4; */

			// ... and for total war
			if (bTotalWar)
				iCommitmentPerMil = iCommitmentPerMil * 5/4;
		}

		iCommitmentPerMil += iBaseline; // The baseline should be a negative value which represents some amount of "free" commitment.

		if (iCommitmentPerMil > 0)
		{
			// iCommitmentPerMil will be multiplied by a rough estimate of the total resources this team could devote to war.
			int iCommitmentPool = iOurProduction * 3 + AI_estimateTotalYieldRate(YIELD_COMMERCE); // cf. AI_yieldWeight
			// Note: it would probably be good to take into account the expected increase in unit spending - but that's a bit tricky.

			// sometimes are resources are more in demand than other times...
			int iPoolMultiplier = 0;

			// MOD - START - Cached Team Members
			for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
			{
				const CvPlayerAI& kLoopPlayer = GET_PLAYER(*it);
			// MOD - END - Cached Team Members
				iPoolMultiplier += 100;
				// increase value if we are still trying to expand peacefully. Now, the minimum site value is pretty arbitrary...
				int iSites = kLoopPlayer.AI_getNumPrimaryAreaCitySites(kLoopPlayer.AI_getMinFoundValue()*2); // note, there's a small cap on the number of sites, around 3.
				if (iSites > 0)
				{
					iPoolMultiplier += (50 + 50 * range(GC.getWorldInfo(GC.getMapINLINE().getWorldSize()).getTargetNumCities() - kLoopPlayer.getNumCities(), 0, iSites))/(bTotalWar ? 2 : 1);
				}
			}
			iPoolMultiplier /= std::max(1, getAliveCount());
			iCommitmentPool = iCommitmentPool * iPoolMultiplier / 100;

			// Don't pick a fight if we're expecting to beat them to a peaceful victory.
			if (!AI_isAnyMemberDoVictoryStrategy(AI_VICTORY_DOMINATION4 | AI_VICTORY_CONQUEST4))
			{
				if (AI_isAnyMemberDoVictoryStrategy(AI_VICTORY_CULTURE4) ||
					(AI_isAnyMemberDoVictoryStrategy(AI_VICTORY_SPACE4) && !GET_TEAM(eTarget).AI_isAnyMemberDoVictoryStrategy(AI_VICTORY_CULTURE4 | AI_VICTORY_SPACE4)) ||
					(AI_getLowestVictoryCountdown() > 0 && (GET_TEAM(eTarget).AI_getLowestVictoryCountdown() < 0 || AI_getLowestVictoryCountdown() < GET_TEAM(eTarget).AI_getLowestVictoryCountdown())))
				{
					iCommitmentPool *= 2;
				}
			}

			iTotalCost += iCommitmentPerMil * iCommitmentPool / 1000;
		}
	}

	// MOD - START - RI - War horizon: the steps read the horizon-weighted enemy power percent
	if (iEnemyPowerPercent < 50)
	{
		iTotalCost /= 2;
	}	
	// The "let's not be suicidal even if the war spoils are very tempting" block
	if  (AI_maxWarNearbyPowerRatio() < iEnemyPowerPercent)
	{
		iTotalCost *= 2;
	}
	if (iEnemyPowerPercent > 125)
	{
		iTotalCost *= 2;
	}
	if (iEnemyPowerPercent > 150)
	{
		iTotalCost *= 2;
	}	
	if (iEnemyPowerPercent > 200)
	{
		iTotalCost *= 2;
	}	
	// MOD - END - RI - War horizon

	// war weariness
	int iTotalWw = 0;
	for (TeamTypes i = (TeamTypes)0; i < MAX_CIV_TEAMS; i=(TeamTypes)(i+1))
	{
		const CvTeamAI& kLoopTeam = GET_TEAM(i);
		if (kLoopTeam.isAlive() && (i == eTargetMaster || kLoopTeam.isVassal(eTargetMaster)  || (bPendingDoW && kLoopTeam.isDefensivePact(eTargetMaster))))
			iTotalWw += getWarWeariness(i, true)/100;
	}
	// note: getWarWeariness has units of anger per 100,000 population, and it is customary to divide it by 100 immediately
	if (iTotalWw > 50)
	{
		int iS = isAtWar(eTarget) ? -1 : 1;
		int iWwCost = 0;
		for (PlayerTypes eLoopPlayer = (PlayerTypes)0; eLoopPlayer < MAX_CIV_PLAYERS; eLoopPlayer=(PlayerTypes)(eLoopPlayer+1))
		{
			const CvPlayerAI& kLoopPlayer = GET_PLAYER(eLoopPlayer);
			if (kLoopPlayer.getTeam() == getID() && kLoopPlayer.isAlive())
			{
				int iEstimatedPercentAnger = kLoopPlayer.getModifiedWarWearinessPercentAnger(iTotalWw) / 10; // (ugly, I know. But that's just how it's done.)
				// note. Unfortunately, we haven't taken the effect of jails into account.
				iWwCost += iS * kLoopPlayer.getNumCities() * kLoopPlayer.AI_getHappinessWeight(iS * iEstimatedPercentAnger * (100 + kLoopPlayer.getWarWearinessModifier())/100, 0, true) / 20;
			}
		}
		iTotalCost += iWwCost;
	}

	// Note: diplomacy cost is handled elsewhere

	return iTotalCost;
}

// diplomatic costs for declaring war (somewhat arbitrary - to encourage the AI to attack its enemies, and the enemies of its friends.)
int CvTeamAI::AI_warDiplomacyCost(TeamTypes eTarget) const
{
	if (isAtWar(eTarget))
	{
		//FAssertMsg(false, "AI_warDiplomacyCost called when already at war."); // sometimes we call this function for debug purposes.
		return 0;
	}

	if (AI_isAnyMemberDoVictoryStrategy(AI_VICTORY_CONQUEST4))
		return 0;

	const CvTeamAI& kTargetTeam = GET_TEAM(eTarget);

	// first, the cost of upsetting the team we are declaring war on.
	int iDiploPopulation = kTargetTeam.getTotalPopulation(false);
	int iDiploCost = 3 * iDiploPopulation * (100 + AI_getAttitudeWeight(eTarget)) / 200;

	// cost of upsetting their friends
	for (TeamTypes i = (TeamTypes)0; i < MAX_CIV_TEAMS; i=(TeamTypes)(i+1))
	{
		const CvTeamAI& kLoopTeam = GET_TEAM(i);

		if (!kLoopTeam.isAlive() || i == getID() || i == eTarget)
			continue;

		if (isHasMet(i) && kTargetTeam.isHasMet(i) && !kLoopTeam.isCapitulated())
		{
			int iPop = kLoopTeam.getTotalPopulation(false);
			iDiploPopulation += iPop;
			if (kLoopTeam.AI_getAttitude(eTarget) >= ATTITUDE_PLEASED && AI_getAttitude(i) >= ATTITUDE_PLEASED)
			{
				iDiploCost += iPop * (100 + AI_getAttitudeWeight(i)) / 200;
			}
			else if (kLoopTeam.isAtWar(eTarget))
			{
				iDiploCost -= iPop * (100 + AI_getAttitudeWeight(i)) / 400;
			}
		}
	}

	// scale the diplo cost based the personality of the team.
	{
		int iPeaceWeight = 0;
		for (PlayerTypes eLoopPlayer = (PlayerTypes)0; eLoopPlayer < MAX_CIV_PLAYERS; eLoopPlayer=(PlayerTypes)(eLoopPlayer+1))
		{
			const CvPlayerAI& kLoopPlayer = GET_PLAYER(eLoopPlayer);
			if (kLoopPlayer.getTeam() == getID() && kLoopPlayer.isAlive())
			{
				iPeaceWeight += kLoopPlayer.AI_getPeaceWeight(); // usually between 0-10.
			}
		}

		int iDiploWeight = 40;
		iDiploWeight += 10 * iPeaceWeight / getAliveCount();
		// This puts iDiploWeight somewhere around 50 - 250.
		if (GC.getGameINLINE().isOption(GAMEOPTION_AGGRESSIVE_AI))
			iDiploWeight /= 2;
		if (AI_isAnyMemberDoVictoryStrategy(AI_VICTORY_DIPLOMACY3))
			iDiploWeight += 50;
		if (AI_isAnyMemberDoVictoryStrategy(AI_VICTORY_DIPLOMACY4))
			iDiploWeight += 50;
		if (AI_isAnyMemberDoVictoryStrategy(AI_VICTORY_CONQUEST3)) // note: conquest4 ignores diplo completely.
			iDiploWeight /= 2;

		iDiploCost *= iDiploWeight;
		iDiploCost /= 100;
	}

	// Finally, reduce the value for large maps;
	// so that this diplomacy stuff doesn't become huge relative to other parts of the war evaluation.
	iDiploCost *= 3;
	iDiploCost /= std::max(5, GC.getWorldInfo((WorldSizeTypes)GC.getMapINLINE().getWorldSize()).getDefaultPlayers());

	return iDiploCost;
}
// K-Mod end.

/// \brief Relative value of starting a war against eTeam.
///
/// This function computes the value of starting a war against eTeam.
/// The returned value should be compared against other possible targets
/// to pick the best target.

// K-Mod. Complete remake of the function.
// MOD - START - RI - bloc/runaway total-war target test
// Is a war on eTarget "total-worthy" for alliance reasons? Two cases (offensive-alliance regime only):
//  (1) BLOC  - the target itself carries a defensive-pact bloc, so a "limited" war on it becomes a bloc
//              war regardless (the whole bloc joins); plan it as the total war it will actually be.
//  (2) RUNAWAY - WE carry a bloc and the target is a lone civ stronger than any single one of our
//              members, so no member can take it alone and the alliance must gang up.
// Used both to route such wars to TOTAL and to let them mature on value alone (their enemyPowerPercent
// is high precisely because of the bloc we chose to fight, so the ordinary "don't overextend while
// surrounded" total-maturation gate would otherwise hold them forever).
bool CvTeamAI::AI_isBlocWarTarget(TeamTypes eTarget) const
{
	if (eTarget == NO_TEAM || eTarget == getID() || GC.getBBAI_DEFENSIVE_PACT_BEHAVIOR() <= 1)
		return false;

	// (1) target carries a defensive-pact bloc
	if (GET_TEAM(eTarget).getDefensivePower(getID()) > GET_TEAM(eTarget).getPower(true))
		return true;

	// (2) we carry a bloc, and the target is a runaway no single member of ours can take alone
	if (getDefensivePower(NO_TEAM) > getPower(true))
	{
		int iStrongestMember = getPower(true);
		for (int iMbr = 0; iMbr < MAX_CIV_TEAMS; iMbr++)
		{
			if (iMbr != getID() && GET_TEAM((TeamTypes)iMbr).isAlive() && isDefensivePact((TeamTypes)iMbr))
				iStrongestMember = std::max(iStrongestMember, GET_TEAM((TeamTypes)iMbr).getPower(true));
		}
		if (GET_TEAM(eTarget).getPower(true) > iStrongestMember)
			return true;
	}

	return false;
}
// MOD - END - RI - bloc/runaway total-war target test

// MOD - START - RI - War Launch Ownership
// Is our own power enough to attack eTarget? We don't start a war on someone stronger than us, allies or not. A ready
// plan against an overseas target may slip to 80%: a prepared naval invasion is worth some risk.
// Only AI_doWar and plan creation ask this. A ready plan IS the permission to declare, so units never re-check it.
bool CvTeamAI::AI_isStrongEnoughToLaunch(TeamTypes eTarget, bool bPlanReady) const
{
	const int iOurPower = getPower(false);
	const int iTheirPower = GET_TEAM(eTarget).getPower(false);
	if (iOurPower >= iTheirPower)
	{
		return true;
	}
	return bPlanReady && iOurPower >= iTheirPower * 80 / 100 && !AI_isLandTarget(eTarget);
}

// Has any member raised the army for a planned war on eTarget, on a primary landmass we share? Never true overseas.
bool CvTeamAI::AI_isWarMusterMet(TeamTypes eTarget) const
{
	int iLoop;
	for (CvArea* pLoopArea = GC.getMapINLINE().firstArea(&iLoop); pLoopArea != NULL; pLoopArea = GC.getMapINLINE().nextArea(&iLoop))
	{
		if (!AI_isPrimaryArea(pLoopArea) || GET_TEAM(eTarget).countNumCitiesByArea(pLoopArea) <= 0)
		{
			continue;
		}
		for (PlayerIterator itM = m_aeLivingTeamMembers.begin(); itM != m_aeLivingTeamMembers.end(); ++itM)
		{
			if (pLoopArea->getCitiesPerPlayer(*itM) > 0 && GET_PLAYER(*itM).AI_isWarMusterMet(pLoopArea, eTarget))
			{
				return true;
			}
		}
	}
	return false;
}
// MOD - END - RI - War Launch Ownership

int CvTeamAI::AI_startWarVal(TeamTypes eTarget, WarPlanTypes eWarPlan) const
{
	TeamTypes eTargetMaster = GET_TEAM(eTarget).getMasterTeam(); // we need this for checking defensive pacts.
	bool bPendingDoW = !isAtWar(eTarget) && eWarPlan != WARPLAN_ATTACKED && eWarPlan != WARPLAN_ATTACKED_RECENT;

	// MOD - START - RI - Colonial Prey
	// A colonial power overvalues a native war, on purpose. Priced honestly, taking a few small tribal
	// cities across an ocean is a poor deal: the spoils are modest by the measures this function uses
	// (population, land, buildings, a rival cut down), while the commitment is a whole expeditionary army
	// and the diplomatic cost is paid in full. That accounting is what leaves the New World untouched, and
	// it is wrong here for a reason the function cannot see - the value is not in the cities themselves but
	// in owning the continent they stand on, which is a payoff that arrives over the following few hundred
	// turns and appears nowhere in the sum. So the spoils are inflated by a flat multiplier while the costs
	// are left honest, which biases the decision without blinding the AI to a war it would actually lose.
	//
	// Applied to the spoils rather than the total deliberately: multiplying a negative total would make an
	// unattractive war look worse, which is precisely backwards.
	
	const int iWarEconomyBreakEven = AI_warEconomyBreakEven(eTarget); // MOD - RI - War economy (once: it costs a Python call per member)
	int iSpoils = AI_warSpoilsValue(eTarget, eWarPlan, iWarEconomyBreakEven); // MOD - RI - War economy: iWarEconomyBreakEven
	if (iSpoils > 0 && AI_isColonialPreyTarget(eTarget))
	{
		iSpoils *= std::max(100, AI_COLONIAL_PREY_WAR_VALUE_PERCENT);
		iSpoils /= 100;
	}

	// MOD - START - RI - War Tension
	// Global tension also makes an offensive war look more worth having. Scale the SPOILS (like Colonial Prey
	// above), never the total: multiplying spoils can't rescue a genuinely losing war - a large commitment cost
	// stays dominant - so the AI grows bolder about marginal wars without hurling itself at hopeless ones, and a
	// flat scale leaves target selection intact. Restricted to pending offensive declarations via bPendingDoW;
	// the tension>0 early-out keeps this hot function free of define lookups once a war has reset tension.
	int iTension = GC.getGameINLINE().getWarTension();
	if (iSpoils > 0 && bPendingDoW && iTension > 0)
	{
		int iPct = 100 + (iTension * GC.getCachedINT(GD_WAR_TENSION_SPOILS_PERCENT)) / std::max(1, GC.getCachedINT(GD_WAR_TENSION_MAX));
		iSpoils *= iPct;
		iSpoils /= 100;
	}
	// MOD - END - RI - War Tension

	// MOD - START - RI - War economy
	// No war, however successful, pays for itself in the short run, so a war we would declare is only worth
	// what our economy can absorb. Scales the spoils (like the two blocks above): at 0 the total is purely
	// commitment and diplomacy cost, so the war is never started, while the strength side of the judgement
	// (commitment cost) is left untouched.
	if (iSpoils > 0 && bPendingDoW)
	{
		iSpoils *= AI_warEconomySpoilsPercent(iWarEconomyBreakEven);
		iSpoils /= 100;
	}
	// MOD - END - RI - War economy

	int iTotalValue = iSpoils - AI_warCommitmentCost(eTarget, eWarPlan) - (bPendingDoW ? AI_warDiplomacyCost(eTarget) : 0);
	// MOD - END - RI - Colonial Prey

	// Call AI_warSpoilsValue for each additional enemy team involved in this war.
	// NOTE: a single call to AI_warCommitmentCost should include the cost of fighting all of these enemies.
	for (TeamTypes i = (TeamTypes)0; i < MAX_CIV_TEAMS; i=(TeamTypes)(i+1))
	{
		if (i == getID() || i == eTarget)
			continue;

		const CvTeam& kLoopTeam = GET_TEAM(i);

		if (!kLoopTeam.isAlive() || kLoopTeam.isVassal(getID()) || isAtWar(i))
			continue;

		if (kLoopTeam.isVassal(eTarget) || GET_TEAM(eTarget).isVassal(i))
		{
			// MOD - START - RI - War economy: same economy gate as the main target's spoils
			int iExtraSpoils = AI_warSpoilsValue(i, WARPLAN_DOGPILE, iWarEconomyBreakEven);
			if (iExtraSpoils > 0 && bPendingDoW)
				iExtraSpoils = iExtraSpoils * AI_warEconomySpoilsPercent(iWarEconomyBreakEven) / 100;
			iTotalValue += iExtraSpoils - (bPendingDoW ? AI_warDiplomacyCost(i) : 0);
			// MOD - END - RI - War economy
		}
		else if (bPendingDoW && kLoopTeam.isDefensivePact(eTargetMaster))
		{
			FAssert(!isAtWar(eTarget));
			// MOD - START - RI - War economy: same economy gate as the main target's spoils
			int iExtraSpoils = AI_warSpoilsValue(i, WARPLAN_ATTACKED, iWarEconomyBreakEven);
			if (iExtraSpoils > 0)
				iExtraSpoils = iExtraSpoils * AI_warEconomySpoilsPercent(iWarEconomyBreakEven) / 100;
			iTotalValue += iExtraSpoils; // note: no diplo cost for this b/c it isn't us declaring war.
			// MOD - END - RI - War economy
		}
	}
	return iTotalValue;
}
// K-Mod end

// XXX this should consider area power...
// MOD - START - RI - War fatigue
// In a war neither side is winning, the side that wants peace less is pulled toward the other's
// end-war value as the stalemate drags on, so the existing peace deals and routes can conclude it.
int CvTeamAI::AI_endWarVal(TeamTypes eTeam) const
{
	int iValue = AI_endWarValRaw(eTeam);
	if (!isHuman())
	{
		const int iFatigue = AI_warFatiguePercent(eTeam);
		if (iFatigue > 0)
		{
			const int iTheirValue = GET_TEAM(eTeam).AI_endWarValRaw(getID());
			if (iTheirValue > iValue)
			{
				iValue += (iTheirValue - iValue) * iFatigue / 100;
				iValue -= iValue % GC.getCachedINT(GD_DIPLOMACY_VALUE_REMAINDER);
			}
		}
	}
	return iValue;
}

// Former AI_endWarVal body.
// MOD - END - RI - War fatigue
int CvTeamAI::AI_endWarValRaw(TeamTypes eTeam) const
{
	FAssertMsg(eTeam != getID(), "shouldn't call this function on ourselves");
	FAssertMsg(isAtWar(eTeam), "Current AI Team instance is expected to be at war with eTeam");

	const CvTeam& kWarTeam = GET_TEAM(eTeam); // K-Mod

	int iValue = 100;
	
	iValue += (getNumCities() * 3);
	iValue += (kWarTeam.getNumCities() * 3);

	iValue += getTotalPopulation();
	iValue += kWarTeam.getTotalPopulation();

	iValue += (kWarTeam.AI_getWarSuccess(getID()) * 20);

	int iOurPower = std::max(1, getPower(true));
	int iTheirPower = std::max(1, kWarTeam.getDefensivePower(getID()));


	{	// f1rpo (based on Kek-Mod): The multiplication can overflow
		long long lValue = iValue;
		lValue *= iTheirPower + 10;
		lValue /= iOurPower + iTheirPower + 10;
		iValue = static_cast<int>(lValue); // f1rpo
	}

	WarPlanTypes eWarPlan = AI_getWarPlan(eTeam);

	// if we are not human, do we want to continue war for strategic reasons?
	// only check if our power is at least 120% of theirs
	if (!isHuman() && iOurPower > 120 * iTheirPower / 100)
	{
		bool bDagger = false;

		bool bAnyFinancialTrouble = false;
		// MOD - START - Cached Team Members (poyuzhe)
		for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
		{
			const CvPlayerAI& kLoopPlayer = GET_PLAYER(*it);

			if (kLoopPlayer.AI_isDoStrategy(AI_STRATEGY_DAGGER))
			{
				bDagger = true;
			}
			
			if (kLoopPlayer.AI_isFinancialTrouble())
			{
				bAnyFinancialTrouble = true;
			}
		}
		// MOD - END - Cached Team Members (poyuzhe)
		
		// if dagger, value peace at 90% * power ratio
		if (bDagger)
		{
			iValue *= 9 * iTheirPower;
			iValue /= 10 * iOurPower;
		}
		
	    // for now, we will always do the land mass check for domination
		// if we have more than half the land, then value peace at 90% * land ratio 
		int iLandRatio = getTotalLand(true) * 100 / std::max(1, kWarTeam.getTotalLand(true));
	    if (iLandRatio > 120)
	    {
			iValue *= 9 * 100;
			iValue /= 10 * iLandRatio;
	    }

		// if in financial trouble, warmongers will continue the fight to make more money
		if (bAnyFinancialTrouble)
		{
			switch (eWarPlan)
			{
				case WARPLAN_TOTAL:
					// if we total warmonger, value peace at 70% * power ratio factor
					if (bDagger || AI_maxWarRand() < 100)
					{
						iValue *= 7 * (5 * iTheirPower);
						iValue /= 10 * (iOurPower + (4 * iTheirPower));
					}
					break;

				case WARPLAN_LIMITED:
					// if we limited warmonger, value peace at 70% * power ratio factor
					if (AI_limitedWarRand() < 100)
					{
						iValue *= 7 * (5 * iTheirPower);
						iValue /= 10 * (iOurPower + (4 * iTheirPower));
					}
					break;

				case WARPLAN_DOGPILE:
					// if we dogpile warmonger, value peace at 70% * power ratio factor
					if (AI_dogpileWarRand() < 100)
					{
						iValue *= 7 * (5 * iTheirPower);
						iValue /= 10 * (iOurPower + (4 * iTheirPower));
					}
					break;

			}
		}
	}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      05/19/10                                jdog5000      */
/*                                                                                              */
/* War strategy AI, Victory Strategy AI                                                         */
/************************************************************************************************/
	/* original BBAI code
	if( AI_isAnyMemberDoVictoryStrategy(AI_VICTORY_CULTURE4) )
	{
		iValue *= 4;
	}
	else if( AI_isAnyMemberDoVictoryStrategy(AI_VICTORY_CULTURE3) || AI_isAnyMemberDoVictoryStrategy(AI_VICTORY_SPACE4) )
	{
		iValue *= 2;
	} */
	// K-Mod
	if (AI_isAnyMemberDoVictoryStrategy(AI_VICTORY_CULTURE4))
	{
		iValue *= 3;
	}
	else if (AI_isAnyMemberDoVictoryStrategy(AI_VICTORY_SPACE4))
	{
		iValue *= 2;
	}
	else if (AI_isAnyMemberDoVictoryStrategy(AI_VICTORY_CULTURE3 | AI_VICTORY_SPACE3))
	{
		iValue *= 4;
		iValue /= 3;
	}
	// K-Mod end

	if ((!isHuman() && eWarPlan == WARPLAN_TOTAL) ||
		(!kWarTeam.isHuman() && kWarTeam.AI_getWarPlan(getID()) == WARPLAN_TOTAL))
	{
		iValue *= 2;
	}
	else if ((!isHuman() && eWarPlan == WARPLAN_DOGPILE && kWarTeam.getAtWarCount(true) > 1) ||
		     (!kWarTeam.isHuman() && kWarTeam.AI_getWarPlan(getID()) == WARPLAN_DOGPILE && getAtWarCount(true) > 1))
	{
		iValue *= 3;
		iValue /= 2;
	}

	// Do we have a big stack en route?
	int iOurAttackers = 0;
	for( int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; iPlayer++ )
	{
		if( GET_PLAYER((PlayerTypes)iPlayer).getTeam() == getID() )
		{
			iOurAttackers += GET_PLAYER((PlayerTypes)iPlayer).AI_enemyTargetMissions(eTeam);
		}
	}
	int iTheirAttackers = 0;
	CvArea* pLoopArea = NULL;
	int iLoop;
	for(pLoopArea = GC.getMapINLINE().firstArea(&iLoop); pLoopArea != NULL; pLoopArea = GC.getMapINLINE().nextArea(&iLoop))
	{
		iTheirAttackers += countEnemyDangerByArea(pLoopArea, eTeam);
	}

	int iAttackerRatio = (100 * iOurAttackers) / std::max(1 + GC.getGameINLINE().getCurrentEra(), iTheirAttackers);

	if( GC.getGameINLINE().isOption(GAMEOPTION_AGGRESSIVE_AI) )
	{
		iValue *= 150;
		iValue /= range(iAttackerRatio, 150, 900);
	}
	else
	{
		iValue *= 200;
		iValue /= range(iAttackerRatio, 200, 600);
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

	iValue -= (iValue % GC.getCachedINT(GD_DIPLOMACY_VALUE_REMAINDER));

	if (isHuman())
	{
		return std::max(iValue, GC.getCachedINT(GD_DIPLOMACY_VALUE_REMAINDER));
	}
	else
	{
		return iValue;
	}
}

// K-Mod. This is the tech value modifier for devaluing techs that are known by other civs
// It's based on the original bts code from AI_techTradVal
int CvTeamAI::AI_knownTechValModifier(TechTypes eTech) const
{
	int iTechCivs = 0;
	int iCivsMet = 0;

	for (TeamTypes i = (TeamTypes)0; i < MAX_CIV_TEAMS; i=(TeamTypes)(i+1))
	{
		const CvTeam& kLoopTeam = GET_TEAM(i);
		if (i != getID() && kLoopTeam.isAlive() && isHasMet(i))
		{
			if (kLoopTeam.isHasTech(eTech))
				iTechCivs++;

			iCivsMet++;
		}
	}

	return 50 * (iCivsMet - iTechCivs) / std::max(1, iCivsMet);
}
// K-Mod end

int CvTeamAI::AI_techTradeVal(TechTypes eTech, TeamTypes eTeam) const
{
	FAssert(eTeam != getID());
	/* original bts code
	int iKnownCount;
	int iPossibleKnownCount;
	int iCost;
	int iValue;
	int iI;

	iCost = std::max(0, (getResearchCost(eTech) - getResearchProgress(eTech)));

	iValue = ((iCost * 3) / 2);

	iKnownCount = 0;
	iPossibleKnownCount = 0;

	for (iI = 0; iI < MAX_CIV_TEAMS; iI++)
	{
		if (GET_TEAM((TeamTypes)iI).isAlive())
		{
			if (iI != getID())
			{
				if (isHasMet((TeamTypes)iI))
				{
					if (GET_TEAM((TeamTypes)iI).isHasTech(eTech))
					{
						iKnownCount++;
					}

					iPossibleKnownCount++;
				}
			}
		}
	}

	iValue += (((iCost / 2) * (iPossibleKnownCount - iKnownCount)) / iPossibleKnownCount);
	*/
	// K-Mod. Standardized the modifier for # of teams with the tech; and removed the effect of team size.
	int iValue = (150 + AI_knownTechValModifier(eTech)) * std::max(0, (getResearchCost(eTech, true, false) - getResearchProgress(eTech))) / 100;
	// K-Mod end

	iValue *= std::max(0, (GC.getTechInfo(eTech).getAITradeModifier() + 100));
	iValue /= 100;

	iValue -= (iValue % GC.getCachedINT(GD_DIPLOMACY_VALUE_REMAINDER));

	if (isHuman())
	{
		return std::max(iValue, GC.getCachedINT(GD_DIPLOMACY_VALUE_REMAINDER));
	}
	else
	{
		return iValue;
	}
}


DenialTypes CvTeamAI::AI_techTrade(TechTypes eTech, TeamTypes eTeam) const
{
	PROFILE_FUNC();

	FAssertMsg(eTeam != getID(), "shouldn't call this function on ourselves");

	if (GC.getGameINLINE().isOption(GAMEOPTION_NO_TECH_BROKERING))
	{
		CvTeam& kTeam = GET_TEAM(eTeam);

		if (!kTeam.isHasTech(eTech))
		{
			if (!kTeam.isHuman())
			{
				if (2 * kTeam.getResearchProgress(eTech) > kTeam.getResearchCost(eTech))
				{
					return DENIAL_NO_GAIN;
				}
			}
		}
	}

	if (isHuman())
	{
		return NO_DENIAL;
	}

	if (isVassal(eTeam))
	{
		return NO_DENIAL;
	}

	if (isAtWar(eTeam))
	{
		return NO_DENIAL;
	}

	if (AI_getWorstEnemy() == eTeam)
	{
		return DENIAL_WORST_ENEMY;
	}

	AttitudeTypes eAttitude = AI_getAttitude(eTeam);

	// MOD - START - Cached Team Members (poyuzhe)
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		if (eAttitude <= GC.getLeaderHeadInfo(GET_PLAYER(*it).getPersonalityType()).getTechRefuseAttitudeThreshold())
		{
			return DENIAL_ATTITUDE;
		}
	}
	// MOD - END - Cached Team Members (poyuzhe)

	if (eAttitude < ATTITUDE_FRIENDLY)
	{
		if ((GC.getGameINLINE().getTeamRank(getID()) < (GC.getGameINLINE().countCivTeamsEverAlive() / 2)) ||
			(GC.getGameINLINE().getTeamRank(eTeam) < (GC.getGameINLINE().countCivTeamsEverAlive() / 2)))
		{
			int iNoTechTradeThreshold = AI_noTechTradeThreshold();

			iNoTechTradeThreshold *= std::max(0, (GC.getHandicapInfo(GET_TEAM(eTeam).getHandicapType()).getNoTechTradeModifier() + 100));
			iNoTechTradeThreshold /= 100;

			if (AI_getMemoryCount(eTeam, MEMORY_RECEIVED_TECH_FROM_ANY) > iNoTechTradeThreshold)
			{
				return DENIAL_TECH_WHORE;
			}
		}
	// K-Mod. Generic tech trade test
	}
	if (eTech == NO_TECH)
		return NO_DENIAL;

	if (eAttitude < ATTITUDE_FRIENDLY)
	{
	// K-Mod end
		int iKnownCount = 0;
		int iPossibleKnownCount = 0;

		for (int iI = 0; iI < MAX_CIV_TEAMS; iI++)
		{
			if (GET_TEAM((TeamTypes)iI).isAlive())
			{
				if ((iI != getID()) && (iI != eTeam))
				{
					if (isHasMet((TeamTypes)iI))
					{
						if (GET_TEAM((TeamTypes)iI).isHasTech(eTech))
						{
							iKnownCount++;
						}

						iPossibleKnownCount++;
					}
				}
			}
		}

		int iTechTradeKnownPercent = AI_techTradeKnownPercent();

		iTechTradeKnownPercent *= std::max(0, (GC.getHandicapInfo(GET_TEAM(eTeam).getHandicapType()).getTechTradeKnownModifier() + 100));
		iTechTradeKnownPercent /= 100;

		iTechTradeKnownPercent *= AI_getTechMonopolyValue(eTech, eTeam);
		iTechTradeKnownPercent /= 100;

		if ((iPossibleKnownCount > 0) ? (((iKnownCount * 100) / iPossibleKnownCount) < iTechTradeKnownPercent) : (iTechTradeKnownPercent > 0))
		{
			return DENIAL_TECH_MONOPOLY;
		}
	}

	for (int iI = 0; iI < GC.getNumUnitInfos(); iI++)
	{
		if (isTechRequiredForUnit(eTech, ((UnitTypes)iI)))
		{
			if (isWorldUnitClass((UnitClassTypes)(GC.getUnitInfo((UnitTypes)iI).getUnitClassType())))
			{
				if (getUnitClassMaking((UnitClassTypes)(GC.getUnitInfo((UnitTypes)iI).getUnitClassType())) > 0)
				{
					return DENIAL_MYSTERY;
				}
			}
		}
	}

	for (int iI = 0; iI < GC.getNumBuildingInfos(); iI++)
	{
		if (isTechRequiredForBuilding(eTech, ((BuildingTypes)iI)))
		{
			if (isWorldWonderClass((BuildingClassTypes)(GC.getBuildingInfo((BuildingTypes)iI).getBuildingClassType())))
			{
				if (getBuildingClassMaking((BuildingClassTypes)(GC.getBuildingInfo((BuildingTypes)iI).getBuildingClassType())) > 0)
				{
					return DENIAL_MYSTERY;
				}
			}
		}
	}

	for (int iI = 0; iI < GC.getNumProjectInfos(); iI++)
	{
		if (GC.getProjectInfo((ProjectTypes)iI).getTechPrereq() == eTech)
		{
			if (isWorldProject((ProjectTypes)iI))
			{
				if (getProjectMaking((ProjectTypes)iI) > 0)
				{
					return DENIAL_MYSTERY;
				}
			}

			for (int iJ = 0; iJ < GC.getNumVictoryInfos(); iJ++)
			{
				if (GC.getGameINLINE().isVictoryValid((VictoryTypes)iJ))
				{
					if (GC.getProjectInfo((ProjectTypes)iI).getVictoryThreshold((VictoryTypes)iJ))
					{
						return DENIAL_VICTORY;
					}
				}
			}
		}
	}

	return NO_DENIAL;
}


int CvTeamAI::AI_mapTradeVal(TeamTypes eTeam) const
{
	CvPlot* pLoopPlot;
	int iValue;
	int iI;

	FAssertMsg(eTeam != getID(), "shouldn't call this function on ourselves");

	iValue = 0;

	for (iI = 0; iI < GC.getMapINLINE().numPlotsINLINE(); iI++)
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (!(pLoopPlot->isRevealed(getID(), false)) && pLoopPlot->isRevealed(eTeam, false))
		{
			if (pLoopPlot->isWater())
			{
				iValue++;
			}
			else
			{
				iValue += 5;
			}
		}
	}

	iValue /= 10;

	if (GET_TEAM(eTeam).isVassal(getID()))
	{
		iValue /= 2;
	}

	iValue -= (iValue % GC.getCachedINT(GD_DIPLOMACY_VALUE_REMAINDER));

	if (isHuman())
	{
		return std::max(iValue, GC.getCachedINT(GD_DIPLOMACY_VALUE_REMAINDER));
	}
	else
	{
		return iValue;
	}
}


DenialTypes CvTeamAI::AI_mapTrade(TeamTypes eTeam) const
{
	PROFILE_FUNC();

	AttitudeTypes eAttitude;

	FAssertMsg(eTeam != getID(), "shouldn't call this function on ourselves");

	if (isHuman())
	{
		return NO_DENIAL;
	}

	if (isVassal(eTeam))
	{
		return NO_DENIAL;
	}

	if (isAtWar(eTeam))
	{
		return NO_DENIAL;
	}

	if (AI_getWorstEnemy() == eTeam)
	{
		return DENIAL_WORST_ENEMY;
	}

	eAttitude = AI_getAttitude(eTeam);

	// MOD - START - Cached Team Members (poyuzhe)
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		if (eAttitude <= GC.getLeaderHeadInfo(GET_PLAYER(*it).getPersonalityType()).getMapRefuseAttitudeThreshold())
		{
			return DENIAL_ATTITUDE;
		}
	}
	// MOD - END - Cached Team Members (poyuzhe)

	return NO_DENIAL;
}


int CvTeamAI::AI_vassalTradeVal(TeamTypes eTeam) const
{
	FAssertMsg(eTeam != getID(), "shouldn't call this function on ourselves");

	return AI_surrenderTradeVal(eTeam);
}


DenialTypes CvTeamAI::AI_vassalTrade(TeamTypes eTeam) const
{
	FAssertMsg(eTeam != getID(), "shouldn't call this function on ourselves");

	CvTeamAI& kMasterTeam = GET_TEAM(eTeam);

	for (int iLoopTeam = 0; iLoopTeam < MAX_TEAMS; iLoopTeam++)
	{
		CvTeam& kLoopTeam = GET_TEAM((TeamTypes)iLoopTeam);
		if (kLoopTeam.isAlive() && iLoopTeam != getID() && iLoopTeam != kMasterTeam.getID())
		{
			if (!kLoopTeam.isAtWar(kMasterTeam.getID()) && kLoopTeam.isAtWar(getID()))
			{
				if (kMasterTeam.isForcePeace((TeamTypes)iLoopTeam) || !kMasterTeam.canChangeWarPeace((TeamTypes)iLoopTeam))
				{
					if (!kLoopTeam.isAVassal())
					{
						return DENIAL_WAR_NOT_POSSIBLE_YOU;
					}
				}

				if (!kMasterTeam.isHuman())
				{
					DenialTypes eWarDenial = kMasterTeam.AI_declareWarTrade((TeamTypes)iLoopTeam, getID(), true);
					if (NO_DENIAL != eWarDenial)
					{
						return DENIAL_WAR_NOT_POSSIBLE_YOU;
					}
				}
			}
			else if (kLoopTeam.isAtWar(kMasterTeam.getID()) && !kLoopTeam.isAtWar(getID()))
			{
				if (!kMasterTeam.canChangeWarPeace((TeamTypes)iLoopTeam))
				{
					if (!kLoopTeam.isAVassal())
					{
						return DENIAL_PEACE_NOT_POSSIBLE_YOU;
					}
				}

				if (!kMasterTeam.isHuman())
				{
					DenialTypes ePeaceDenial = kMasterTeam.AI_makePeaceTrade((TeamTypes)iLoopTeam, getID());
					if (NO_DENIAL != ePeaceDenial)
					{
						return DENIAL_PEACE_NOT_POSSIBLE_YOU;
					}
				}
			}
		}
	}

	// K-Mod. some conditions moved from AI_surrenderTrade. (see the comments there)
	for (TeamTypes i = (TeamTypes)0; i < MAX_CIV_TEAMS; i=(TeamTypes)(i+1))
	{
		const CvTeam& kLoopTeam = GET_TEAM(i);

		if (!kLoopTeam.isAlive() || (i == getID() && i == kMasterTeam.getID()))
			continue;

		if (kMasterTeam.isAtWar(i) && !isAtWar(i))
		{
			if (isForcePeace(i) || !canChangeWarPeace(i))
			{
				if (!kLoopTeam.isAVassal())
				{
					return DENIAL_WAR_NOT_POSSIBLE_US;
				}
			}
		}
		else if (!kMasterTeam.isAtWar(i) && isAtWar(i))
		{
			// K-Mod. (peace-vassal deals cause the new master to declare war)
			if (!kLoopTeam.isAVassal())
			{
				if (kMasterTeam.isForcePeace(i) || !kMasterTeam.canChangeWarPeace(i))
				{
					return DENIAL_WAR_NOT_POSSIBLE_YOU;
				}

				// K-Mod. New rule: AI civs won't accept a vassal if it would mean joining a war they would never otherwise join.
				// Note: the following denials actually come from kMasterTeam, not this team. This is just the only way to do it.
				if (kMasterTeam.AI_refuseWar(i))
					return DENIAL_ATTITUDE_THEM;

				// (if we're concerned about AI_startWarVal, then that should be checked in the trade value part; not the trade denial part.)
			}
			//
		}
	}
	// K-Mod end

	return AI_surrenderTrade(eTeam);
}


int CvTeamAI::AI_surrenderTradeVal(TeamTypes eTeam) const
{
	FAssertMsg(eTeam != getID(), "shouldn't call this function on ourselves");

	return 0;
}


DenialTypes CvTeamAI::AI_surrenderTrade(TeamTypes eTeam, int iPowerMultiplier) const
{
	PROFILE_FUNC();

	FAssertMsg(eTeam != getID(), "shouldn't call this function on ourselves");

	CvTeam& kMasterTeam = GET_TEAM(eTeam);

	// K-Mod. I've disabled the denial for "war not possible"
	// In K-Mod, surrendering overrules existing peace treaties - just like defensive pacts overrule peace treaties.
	// However, for voluntary vassals, the treaties still apply. So I've moved the code to there.
	/* original bts code
	for (int iLoopTeam = 0; iLoopTeam < MAX_TEAMS; iLoopTeam++)
	{
		CvTeam& kLoopTeam = GET_TEAM((TeamTypes)iLoopTeam);
		if (kLoopTeam.isAlive() && iLoopTeam != getID() && iLoopTeam != kMasterTeam.getID())
		{
			if (kLoopTeam.isAtWar(kMasterTeam.getID()) && !kLoopTeam.isAtWar(getID()))
			{
				if (isForcePeace((TeamTypes)iLoopTeam) || !canChangeWarPeace((TeamTypes)iLoopTeam))
				{
					if (!kLoopTeam.isAVassal())
					{
						return DENIAL_WAR_NOT_POSSIBLE_US;
					}
				}
			}
			else if (!kLoopTeam.isAtWar(kMasterTeam.getID()) && kLoopTeam.isAtWar(getID()))
			{
				if (!canChangeWarPeace((TeamTypes)iLoopTeam))
				{
					if (!kLoopTeam.isAVassal())
					{
						return DENIAL_PEACE_NOT_POSSIBLE_US;
					}
				}
			}
		}
	} */
	// K-Mod. However, "peace not possible" should still be checked here --  but only if this is a not a peace-vassal deal!
	if (isAtWar(eTeam))
	{
		for (TeamTypes i = (TeamTypes)0; i < MAX_CIV_TEAMS; i=(TeamTypes)(i+1))
		{
			const CvTeam& kLoopTeam = GET_TEAM(i);
			if (!kLoopTeam.isAlive() || (i == getID() && i == kMasterTeam.getID()))
				continue;

			if (isAtWar(i) && !kMasterTeam.isAtWar(i))
			{
				if (!canChangeWarPeace(i))
				{
					if (!kLoopTeam.isAVassal())
					{
						return DENIAL_PEACE_NOT_POSSIBLE_US;
					}
				}
			}
		}
	}
	// K-Mod end

	if (isHuman() && kMasterTeam.isHuman())
	{
		return NO_DENIAL;
	}

	int iAttitudeModifier = 0;

	if (!GET_TEAM(eTeam).isParent(getID()))
	{
		int iPersonalityModifier = 0;
		int iMembers = 0;
		// MOD - START - Cached Team Members (poyuzhe)
		for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
		{
			iPersonalityModifier += GC.getLeaderHeadInfo(GET_PLAYER(*it).getPersonalityType()).getVassalPowerModifier();
			++iMembers;
		}
		// MOD - END - Cached Team Members (poyuzhe)

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      06/03/09                                jdog5000      */
/*                                                                                              */
/* War Strategy AI                                                                              */
/************************************************************************************************/
/* original BTS code
		int iTotalPower = GC.getGameINLINE().countTotalCivPower();
		int iAveragePower = iTotalPower / std::max(1, GC.getGameINLINE().countCivTeamsAlive());
*/

		int iTotalPower = 0;
		int iNumNonVassals = 0;
		for (int iI = 0; iI < MAX_CIV_TEAMS; iI++)
		{
			CvTeam& kTeam = GET_TEAM((TeamTypes) iI);
			if (kTeam.isAlive() && !(kTeam.isMinorCiv()))
			{
				if (kTeam.isCapitulated())
				{
					// Count capitulated vassals as a fractional add to their master's power
					iTotalPower += (2*kTeam.getPower(false))/5;
				}
				else
				{
					iTotalPower += kTeam.getPower(false);
					iNumNonVassals++;
				}
			}
		}
		int iAveragePower = iTotalPower / std::max(1, iNumNonVassals);
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
		int iMasterPower = kMasterTeam.getPower(false);
		int iOurPower = getPower(true); // K-Mod (this value is used a bunch of times separately)
		int iVassalPower = (iOurPower * (iPowerMultiplier + iPersonalityModifier / std::max(1, iMembers))) / 100;

		// MOD - START - RI - Vassal commitment
		// While a fresh voluntary vassalage is still within its commitment window, damp our
		// perceived own strength so the power-based break-off tests below trip much later. The
		// damping fades linearly as the counter decays, so we ease back to normal behaviour
		// rather than snapping free the moment the window ends. Only applies when we are already
		// a vassal of eTeam (not when weighing an initial offer, where the counter is still 0).
		if (isVassal(eTeam) && getVassalCommitmentCounter() > 0)
		{
			int iInitial = getVassalCommitmentInitial();
			if (iInitial > 0)
			{
				// iFraction is the share of the commitment window remaining, in [0, 100].
				int iFraction = std::min(100, (100 * getVassalCommitmentCounter()) / iInitial);
				int iDamp = (GC.getCachedINT(GD_VASSAL_COMMITMENT_POWER_DAMP) * iFraction) / 100;
				iDamp = std::max(0, std::min(99, iDamp));
				iVassalPower = (iVassalPower * (100 - iDamp)) / 100;
			}
		}
		// MOD - END - RI - Vassal commitment

		if (isAtWar(eTeam))
		{
			int iTheirSuccess = std::max(10, GET_TEAM(eTeam).AI_getWarSuccess(getID()));
			int iOurSuccess = std::max(10, AI_getWarSuccess(eTeam));
			int iOthersBestSuccess = 0;
			for (int iTeam = 0; iTeam < MAX_CIV_TEAMS; ++iTeam)
			{
				if (iTeam != eTeam && iTeam != getID())
				{
					CvTeam& kLoopTeam = GET_TEAM((TeamTypes)iTeam);

					if (kLoopTeam.isAlive() && kLoopTeam.isAtWar(getID()))
					{
						int iSuccess = kLoopTeam.AI_getWarSuccess(getID());
						if (iSuccess > iOthersBestSuccess)
						{
							iOthersBestSuccess = iSuccess;
						}
					}
				}
			}

			// Discourage capitulation to a team that has not done the most damage
			if (iTheirSuccess < iOthersBestSuccess)
			{
				iOurSuccess += iOthersBestSuccess - iTheirSuccess;
			}

			iMasterPower = (2 * iMasterPower * iTheirSuccess) / (iTheirSuccess + iOurSuccess);

			if (AI_getWorstEnemy() == eTeam)
			{
				iMasterPower *= 3;
				iMasterPower /= 4;
			}
		}
		else
		{
			if (!GET_TEAM(eTeam).AI_isLandTarget(getID()))
			{
				iMasterPower /= 2;
			}
		}

		// K-Mod. (condition moved here from lower down; for efficiency.)
		if (3 * iVassalPower > 2 * iMasterPower)
			return DENIAL_POWER_US;
		// K-Mod end

		for (int iLoopTeam = 0; iLoopTeam < MAX_CIV_TEAMS; iLoopTeam++)
		{
			if (iLoopTeam != getID())
			{
				CvTeamAI& kLoopTeam = GET_TEAM((TeamTypes)iLoopTeam);

				if (kLoopTeam.isAlive())
				{
					if (kLoopTeam.AI_isLandTarget(getID()))
					{
						if (iLoopTeam != eTeam)
						{
							int iLoopPower = kLoopTeam.getPower(true); // K-Mod
							if (iLoopPower > iOurPower)
							{
								//if (kLoopTeam.isAtWar(eTeam) && !kLoopTeam.isAtWar(getID()))
								if (kLoopTeam.isAtWar(eTeam) && !kLoopTeam.isAtWar(getID()) && (!isAtWar(eTeam) || iMasterPower < 2 * iLoopPower)) // K-Mod
								{
									return DENIAL_POWER_YOUR_ENEMIES;
								}

								iAveragePower = (2 * iAveragePower * iLoopPower) / std::max(1, iLoopPower + iOurPower);

								//iAttitudeModifier += (3 * kLoopTeam.getPower(true)) / std::max(1, getPower(true)) - 2;
								iAttitudeModifier += (6 * iLoopPower / std::max(1, iOurPower) - 5)/2; // K-Mod. (effectively -2.5 instead of 2)
							}

							if (!kLoopTeam.isAtWar(eTeam) && kLoopTeam.isAtWar(getID()))
							{
								//iAveragePower = (iAveragePower * (getPower(true) + GET_TEAM(eTeam).getPower(false))) / std::max(1, getPower(true));
								iAveragePower = iAveragePower * (iOurPower + iMasterPower) / std::max(1, iOurPower + std::max(iOurPower, iLoopPower)); // K-Mod
							}
						}
					}

					if (!atWar(getID(), eTeam))
					{
						if (kLoopTeam.isAtWar(eTeam) && !kLoopTeam.isAtWar(getID()))
						{
							DenialTypes eDenial = AI_declareWarTrade((TeamTypes)iLoopTeam, eTeam, false);
							if (eDenial != NO_DENIAL)
							{
								return eDenial;
							}
						}
					}
				}
			}
		}

		if (!isVassal(eTeam) && canVassalRevolt(eTeam))
		{
			return DENIAL_POWER_US;
		}

		// if (iVassalPower > iAveragePower || 3 * iVassalPower > 2 * iMasterPower)
		
		if (isAVassal())
		{
			if (iVassalPower > iAveragePower) // If we're already a vassal, we can stay one a while longer.
			{
				return DENIAL_POWER_US;
			}
		}
		else
		{
			if (5*iVassalPower > 4*iAveragePower) // K-Mod. (second condition already checked)
			{
				return DENIAL_POWER_US;
			}			
		}
		
		for (int i = 0; i < GC.getNumVictoryInfos(); i++)
		{
			bool bPopulationThreat = true;
			if (GC.getGameINLINE().getAdjustedPopulationPercent((VictoryTypes)i) > 0)
			{
				bPopulationThreat = false;

				int iThreshold = GC.getGameINLINE().getTotalPopulation() * GC.getGameINLINE().getAdjustedPopulationPercent((VictoryTypes)i);
				if (400 * getTotalPopulation(!isAVassal()) > 3 * iThreshold)
				{
					return DENIAL_VICTORY;
				}

				if (!atWar(getID(), eTeam))
				{
					if (400 * (getTotalPopulation(isAVassal()) + GET_TEAM(eTeam).getTotalPopulation()) > 3 * iThreshold)
					{
						bPopulationThreat = true;
					}
				}
			}

			bool bLandThreat = true;
			if (GC.getGameINLINE().getAdjustedLandPercent((VictoryTypes)i) > 0)
			{
				bLandThreat = false;

				int iThreshold = GC.getMapINLINE().getLandPlots() * GC.getGameINLINE().getAdjustedLandPercent((VictoryTypes)i);
				if (400 * getTotalLand(!isAVassal()) > 3 * iThreshold)
				{
					return DENIAL_VICTORY;
				}

				if (!atWar(getID(), eTeam))
				{
					if (400 * (getTotalLand(isAVassal()) + GET_TEAM(eTeam).getTotalLand()) > 3 * iThreshold)
					{
						bLandThreat = true;
					}
				}
			}

			if (GC.getGameINLINE().getAdjustedPopulationPercent((VictoryTypes)i) > 0 || GC.getGameINLINE().getAdjustedLandPercent((VictoryTypes)i) > 0)
			{
				if (bLandThreat && bPopulationThreat)
				{
					return DENIAL_POWER_YOU;
				}
			}
		}
	}

	if (!isAtWar(eTeam))
	{
		if (!GET_TEAM(eTeam).isParent(getID()))
		{
			if (AI_getWorstEnemy() == eTeam)
			{
				return DENIAL_WORST_ENEMY;
			}

			if (!AI_hasCitiesInPrimaryArea(eTeam) || AI_getAdjacentLandPlots(eTeam) == 0)
			{
				return DENIAL_TOO_FAR;
			}
		}

		AttitudeTypes eAttitude = AI_getAttitude(eTeam, false);

		// Once already a vassal, tolerate a slightly worse attitude before breaking off (hysteresis on the attitude gate).
		int iVassalStayBuffer = isAVassal() ? GC.getCachedINT(GD_VASSAL_STAY_ATTITUDE_BUFFER) : 0;
		// MOD - START - RI - Vassal commitment
		// During the commitment window, add a further attitude tolerance on top of the standing
		// buffer, fading linearly as the counter decays. So a fresh vassal will put up with a
		// much colder master, easing back to the normal buffer as the commitment expires.
		if (isVassal(eTeam) && getVassalCommitmentCounter() > 0)
		{
			int iInitial = getVassalCommitmentInitial();
			if (iInitial > 0)
			{
				int iFraction = std::min(100, (100 * getVassalCommitmentCounter()) / iInitial);
				iVassalStayBuffer += (GC.getCachedINT(GD_VASSAL_COMMITMENT_ATTITUDE_BONUS) * iFraction) / 100;
			}
		}
		// MOD - END - RI - Vassal commitment
		AttitudeTypes eModifiedAttitude = CvPlayerAI::AI_getAttitudeFromValue(AI_getAttitudeVal(eTeam, false) + iAttitudeModifier + iVassalStayBuffer);

		// MOD - START - Cached Team Members (poyuzhe)
		for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
		{
			if (eAttitude <= ATTITUDE_FURIOUS)
			{
				return DENIAL_ATTITUDE;
			}

			if (eModifiedAttitude <= GC.getLeaderHeadInfo(GET_PLAYER(*it).getPersonalityType()).getVassalRefuseAttitudeThreshold())
			{
				return DENIAL_ATTITUDE;
			}
		}
		// MOD - END - Cached Team Members (poyuzhe)
	}
	else
	{
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      12/07/09                                jdog5000      */
/*                                                                                              */
/* Diplomacy AI                                                                                 */
/************************************************************************************************/
/* original BTS code
		if (AI_getWarSuccess(eTeam) + 4 * GC.getCachedINT(GD_WAR_SUCCESS_CITY_CAPTURING) > GET_TEAM(eTeam).AI_getWarSuccess(getID()))
		{
			return DENIAL_JOKING;
		}
*/
		// Scale better for small empires, particularly necessary if WAR_SUCCESS_CITY_CAPTURING > 10
		if (AI_getWarSuccess(eTeam) + std::min(getNumCities(), 4) * GC.getWAR_SUCCESS_CITY_CAPTURING() > GET_TEAM(eTeam).AI_getWarSuccess(getID()))
		{
			return DENIAL_JOKING;
		}

		if( !kMasterTeam.isHuman() )
		{
			if( !(GET_TEAM(kMasterTeam.getID()).AI_acceptSurrender(getID())) )
			{
				return DENIAL_JOKING;
			}
		}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/
	}
	
	return NO_DENIAL;
}

// K-Mod
int CvTeamAI::AI_countMembersWithStrategy(int iStrategy) const
{
	int iCount = 0;
	for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; iPlayer++)
	{
		if (GET_PLAYER((PlayerTypes)iPlayer).getTeam() == getID())
		{
			if (GET_PLAYER((PlayerTypes)iPlayer).isAlive())
			{
				if (GET_PLAYER((PlayerTypes)iPlayer).AI_isDoStrategy(iStrategy))
				{
					iCount++;
				}
			}
		}
	}

	return iCount;
}
// K-Mod end

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      03/20/10                                jdog5000      */
/*                                                                                              */
/* Victory Strategy AI                                                                          */
/************************************************************************************************/
bool CvTeamAI::AI_isAnyMemberScary() const
{
	for( int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; iPlayer++ )
	{
		if( GET_PLAYER((PlayerTypes)iPlayer).getTeam() == getID() )
		{
			if( GET_PLAYER((PlayerTypes)iPlayer).isAlive() )
			{
				if( GC.getLeaderHeadInfo(GET_PLAYER((PlayerTypes)iPlayer).getLeaderType()).isFortOwner() )
				{
					return true;
				}
			}
		}
	}

	return false;
}

bool CvTeamAI::AI_isAnyMemberDoVictoryStrategy( int iVictoryStrategy ) const
{
	for( int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; iPlayer++ )
	{
		if( GET_PLAYER((PlayerTypes)iPlayer).getTeam() == getID() )
		{
			if( GET_PLAYER((PlayerTypes)iPlayer).isAlive() )
			{
				if( GET_PLAYER((PlayerTypes)iPlayer).AI_isDoVictoryStrategy(iVictoryStrategy) )
				{
					return true;
				}
			}
		}
	}

	return false;
}

bool CvTeamAI::AI_isAnyMemberDoVictoryStrategyLevel4() const
{
	for( int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; iPlayer++ )
	{
		if( GET_PLAYER((PlayerTypes)iPlayer).getTeam() == getID() )
		{
			if( GET_PLAYER((PlayerTypes)iPlayer).isAlive() )
			{
				if( GET_PLAYER((PlayerTypes)iPlayer).AI_isDoVictoryStrategyLevel4() )
				{
					return true;
				}
			}
		}
	}

	return false;
}

bool CvTeamAI::AI_isAnyMemberDoVictoryStrategyLevel3() const
{
	for( int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; iPlayer++ )
	{
		if( GET_PLAYER((PlayerTypes)iPlayer).getTeam() == getID() )
		{
			if( GET_PLAYER((PlayerTypes)iPlayer).isAlive() )
			{
				if( GET_PLAYER((PlayerTypes)iPlayer).AI_isDoVictoryStrategyLevel3() )
				{
					return true;
				}
			}
		}
	}

	return false;
}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

// K-Mod. return a rating of our war success between -99 and 99.
// -99 means we losing and have very little hope of surviving. 99 means we are soundly defeating our enemies. Zero is neutral (eg. no wars being fought).
int CvTeamAI::AI_getWarSuccessRating() const
{
	PROFILE_FUNC();
	// (Based on my code for Force Peace diplomacy voting.)

	int iMilitaryUnits = 0;
	for (int iI = 0; iI < MAX_CIV_PLAYERS; iI++)
	{
		const CvPlayer& kLoopPlayer = GET_PLAYER((PlayerTypes)iI);
		if (kLoopPlayer.getTeam() == getID())
		{
			iMilitaryUnits += kLoopPlayer.getNumMilitaryUnits();
		}
	}
	int iSuccessScale = iMilitaryUnits * GC.getCachedINT(GD_WAR_SUCCESS_ATTACKING) / 5;

	int iThisTeamPower = getPower(true);
	int iScore = 0;

	for (int iI = 0; iI < MAX_CIV_TEAMS; iI++)
	{
		const CvTeam& kLoopTeam = GET_TEAM((TeamTypes)iI);
		if (iI != getID() && isAtWar((TeamTypes)iI) && kLoopTeam.isAlive() && !kLoopTeam.isAVassal())
		{
			int iThisTeamSuccess = AI_getWarSuccess((TeamTypes)iI);
			int iOtherTeamSuccess = kLoopTeam.AI_getWarSuccess(getID());

			int iOtherTeamPower = kLoopTeam.getPower(true);

			iScore += (iThisTeamSuccess+iSuccessScale) * iThisTeamPower;
			iScore -= (iOtherTeamSuccess+iSuccessScale) * iOtherTeamPower;
		}
	}
	iScore = range(iScore / std::max(1, iThisTeamPower * iSuccessScale / 20), -99, 99);
	return iScore;
}
// K-Mod end

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      03/20/10                                jdog5000      */
/*                                                                                              */
/* War Strategy AI                                                                              */
/************************************************************************************************/
/// \brief Compute power of enemies as percentage of our power.
///
///
int CvTeamAI::AI_getEnemyPowerPercent( bool bConsiderOthers ) const
{
	int iEnemyPower = 0;

	for( int iI = 0; iI < MAX_CIV_TEAMS; iI++ )
	{
		if( iI != getID() )
		{
			if( GET_TEAM((TeamTypes)iI).isAlive() && isHasMet((TeamTypes)iI) )
			{
				if( isAtWar((TeamTypes)iI) )
				{
					int iTempPower = 220 * GET_TEAM((TeamTypes)iI).getPower(false);
					iTempPower /= (AI_hasCitiesInPrimaryArea((TeamTypes)iI) ? 2 : 3);
					iTempPower /= (GET_TEAM((TeamTypes)iI).isMinorCiv() ? 3 : 1);
					iTempPower /= std::max(1, (bConsiderOthers ? GET_TEAM((TeamTypes)iI).getAtWarCount(true,true) : 1));
					iEnemyPower += iTempPower;
				}
				else if( AI_isChosenWar((TeamTypes)iI) )
				{
					// Haven't declared war yet
					int iTempPower = 240 * GET_TEAM((TeamTypes)iI).getDefensivePower(getID());
					iTempPower /= (AI_hasCitiesInPrimaryArea((TeamTypes)iI) ? 2 : 3);
					iTempPower /= 1 + (bConsiderOthers ? GET_TEAM((TeamTypes)iI).getAtWarCount(true,true) : 0);
					iEnemyPower += iTempPower;
				}
			}
		}
	}
	//return (iEnemyPower/std::max(1, (isAVassal() ? getCurrentMasterPower(true) : getPower(true))));
	// K-Mod - Lets not rely too much on our vassals...
	int iOurPower = getPower(false);
	const CvTeam& kMasterTeam = GET_TEAM(getMasterTeam());
	iOurPower += kMasterTeam.getPower(true);
	iOurPower /= 2;
	return iEnemyPower/std::max(1, iOurPower);
	// K-Mod end
}

// K-Mod
int CvTeamAI::AI_getAirPower() const
{
	int iTotalPower = 0;

	for (int iI = 0; iI < GC.getNumUnitClassInfos(); iI++)
	{
		// Since units of each class are counted per team rather than units of each type, just assume the default unit type.
		UnitTypes eLoopUnit = (UnitTypes)GC.getUnitClassInfo((UnitClassTypes)iI).getDefaultUnitIndex();
		if (eLoopUnit != NO_UNIT)
		{
			const CvUnitInfo& kUnitInfo = GC.getUnitInfo(eLoopUnit);

			if (kUnitInfo.getDomainType() == DOMAIN_AIR && kUnitInfo.getAirCombat() > 0)
			{
				iTotalPower += getUnitClassCount((UnitClassTypes)iI) * kUnitInfo.getPowerValue();
			}
		}
	}

	return iTotalPower;
}

/// \brief Sum up air power of enemies plus average of other civs we've met.
///
// K-Mod: I've rewritten this function to loop over unit classes rather than unit types.
// This is because a loop over unit types will double-count if there are two units in the same class.
int CvTeamAI::AI_getRivalAirPower( ) const
{
	// Count enemy air units, not just those visible to us
	int iRivalAirPower = 0;
	int iEnemyAirPower = 0;
	int iTeamCount = 0;

	for (int iI = 0; iI < GC.getNumUnitClassInfos(); iI++)
	{
		// Since units of each class are counted per team rather than units of each type, just assume the default unit type.
		UnitTypes eLoopUnit = (UnitTypes)GC.getUnitClassInfo((UnitClassTypes)iI).getDefaultUnitIndex();
		if (eLoopUnit != NO_UNIT)
		{
			const CvUnitInfo& kUnitInfo = GC.getUnitInfo(eLoopUnit);

			if (kUnitInfo.getDomainType() == DOMAIN_AIR && kUnitInfo.getAirCombat() > 0)
			{
				for (int iTeam = 0; iTeam < MAX_CIV_TEAMS; iTeam++)
				{
					if (iTeam != getID() && GET_TEAM((TeamTypes)iTeam).isAlive()
						&& isHasMet((TeamTypes)iTeam) && !GET_TEAM((TeamTypes)iTeam).isMinorCiv())
					{
						iTeamCount++;

						int iUnitPower = kUnitInfo.getPowerValue() * GET_TEAM((TeamTypes)iTeam).getUnitClassCount((UnitClassTypes)iI);

						iRivalAirPower += iUnitPower;
						if (AI_getWarPlan((TeamTypes)iTeam) != NO_WARPLAN)
							iEnemyAirPower += iUnitPower;
					}
				}
			}
		}
	}
	return iEnemyAirPower + iRivalAirPower / std::max(1, iTeamCount);
}

// RI: pressured-peace helpers. This one is a simple power check.
bool CvTeamAI::AI_enemyIsMuchStronger(TeamTypes eEnemy) const
{
	return 100 * getPower(true) <= 80 * GET_TEAM(eEnemy).getPower(true);
}

// This one checks if we're actually fighting a more powerful enemy; used to check and try ending other wars
bool CvTeamAI::AI_isFightingStrongerEnemy() const
{
	for (int iI = 0; iI < MAX_CIV_TEAMS; iI++)
	{
		const CvTeam& kEnemy = GET_TEAM((TeamTypes)iI);
		if (iI != getID() && isAtWar((TeamTypes)iI) && kEnemy.isAlive() && !kEnemy.isMinorCiv()
			&& AI_enemyIsMuchStronger((TeamTypes)iI))
		{
			return true;
		}
	}
	return false;
}

// This one understands how MUCH of a threat this more powerful neighbour is, based on our relationship
bool CvTeamAI::AI_isThreateningPower(TeamTypes eTeam) const
{
	int iThresholdPercent; // threat if our power <= iThresholdPercent% of theirs
	if (isAtWar(eTeam))
	{
		iThresholdPercent = 100; // already shooting: equal-or-stronger is a threat
	}
	else
	{
		switch (AI_getAttitude(eTeam))
		{
		case ATTITUDE_FURIOUS:  iThresholdPercent = 100; break;
		case ATTITUDE_ANNOYED:  iThresholdPercent = 80;  break;
		case ATTITUDE_CAUTIOUS: iThresholdPercent = 65;  break;
		default: return false; // pleased / friendly: not a threat
		}
		// MOD - START - RI - Human Reputation
		// A human with a peaceful record must be much stronger before we feel threatened; a warmonger less so.
		iThresholdPercent = std::min(100, iThresholdPercent * AI_humanThreatPercent(eTeam) / 100);
		// MOD - END - RI - Human Reputation
	}
	return 100 * getPower(true) <= iThresholdPercent * GET_TEAM(eTeam).getPower(true);
}

// MOD - START - RI - Human Reputation
// Each AI team keeps a running view of every human team it knows: trust accrues one point per turn (AI_doCounter)
// up to the trust cap; starting a war or seizing someone else's city costs points, down to minus the wary cap.
// The value scales the threat the AI would otherwise compute (city threat, strategy paranoia, defensive-pact fear).
static int humanReputationTurns(int iTurns)
{
	return iTurns * GC.getGameSpeedInfo(GC.getGameINLINE().getGameSpeedType()).getVictoryDelayPercent() / 100;
}

int CvTeamAI::AI_humanReputationTrustCap()
{
	return std::max(1, humanReputationTurns(GC.getCachedINT(GD_HUMAN_REPUTATION_TRUST_CAP)));
}

int CvTeamAI::AI_humanReputationWaryCap()
{
	return std::max(1, humanReputationTurns(GC.getCachedINT(GD_HUMAN_REPUTATION_WARY_CAP)));
}

int CvTeamAI::AI_getHumanReputation(TeamTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_aiHumanReputation[eIndex];
}

int CvTeamAI::AI_humanThreatPercent(TeamTypes eTeam) const
{
	if (eTeam == getID() || eTeam < 0 || eTeam >= MAX_CIV_TEAMS || !GET_TEAM(eTeam).isHuman())
	{
		return 100;
	}
	int iRep = m_aiHumanReputation[eTeam];
	if (iRep > 0)
	{
		return 100 - (100 - GC.getCachedINT(GD_HUMAN_REPUTATION_MIN_THREAT_PERCENT)) * iRep / AI_humanReputationTrustCap();
	}
	if (iRep < 0)
	{
		return 100 + (GC.getCachedINT(GD_HUMAN_REPUTATION_MAX_THREAT_PERCENT) - 100) * -iRep / AI_humanReputationWaryCap();
	}
	return 100;
}

// iPenalty is in unscaled define turns. Only teams that already know the aggressor take note.
void CvTeamAI::AI_witnessHumanAggression(TeamTypes eAggressor, TeamTypes eVictim, int iPenalty, bool bResetTrust, const char* szCause)
{
	if (!GET_TEAM(eAggressor).isHuman())
	{
		return;
	}
	iPenalty = humanReputationTurns(iPenalty);
	const int iWaryCap = AI_humanReputationWaryCap();

	for (int iI = 0; iI < MAX_CIV_TEAMS; iI++)
	{
		CvTeamAI& kObserver = GET_TEAM((TeamTypes)iI);
		if (iI == eAggressor || !kObserver.isAlive() || !kObserver.isHasMet(eAggressor))
		{
			continue;
		}
		int iOld = kObserver.m_aiHumanReputation[eAggressor];
		int iNew = std::max(-iWaryCap, (bResetTrust ? std::min(iOld, 0) : iOld) - iPenalty);
		kObserver.m_aiHumanReputation[eAggressor] = iNew;

		char szMsg[256];
		sprintf(szMsg, "AI_witnessHumanAggression: team %d sees team %d %s (victim team %d): reputation %d -> %d",
			iI, (int)eAggressor, szCause, (int)eVictim, iOld, iNew);
		gDLL->logMsg("HumanReputation.log", szMsg);
	}
}
// MOD - END - RI - Human Reputation

// And here we ultimately decide if we're currently afraid of anyone
bool CvTeamAI::AI_isThreatenedByStrongerPower() const
{
	for (int iI = 0; iI < MAX_CIV_TEAMS; iI++)
	{
		const CvTeam& kThreat = GET_TEAM((TeamTypes)iI);
		if (iI != getID() && kThreat.isAlive() && !kThreat.isMinorCiv()
			&& isHasMet((TeamTypes)iI)
			&& !isVassal((TeamTypes)iI) && !kThreat.isVassal(getID())
			&& AI_isThreateningPower((TeamTypes)iI))
		{
			return true;
		}
	}
	return false;
}

// This is a sanity check so that we don't sign pacts with half the world the moment we're afraid : full (2) at 0 pacts, halved (1) at 1, none (0) at 2+
int CvTeamAI::AI_threatPactRelaxation() const
{
	if (!AI_isThreatenedByStrongerPower())
	{
		return 0;
	}
	switch (getDefensivePactCount())
	{
	case 0: return 2;  // full effect
	case 1: return 1;  // -50%
	default: return 0; // 2+ pacts: no effect
	}
}

// K-Mod
bool CvTeamAI::AI_refusePeace(TeamTypes ePeaceTeam) const
{
	// MOD - START - RI - Colonial Prey
	// A colonial power does not make peace with the natives it crossed an ocean to dispossess. The war is
	// the whole point of the venture: a white peace leaves us holding the one colony we already had, with
	// the army, the shipping and the preparation all spent for nothing. The stock valuation will sign that
	// peace quite happily, because it prices a handful of tribal cities as a thin return and the war as
	// expensive - the same blindness that stops it ever choosing the war (see the spoils multiplier in
	// AI_startWarVal).
	//
	// This lapses on its own and needs no separate release condition. AI_isColonialPreyTarget requires the
	// strategy to still be running AND them to still hold cities on a landmass we have colonised, so peace
	// becomes available the moment the campaign is either won or abandoned.
	
	if (!isHuman() && AI_isColonialPreyTarget(ePeaceTeam))
	{
		return true;
	}
	// MOD - END - RI - Colonial Prey

	// Refuse peace if we need the war for our conquest / domination victory.
	if (!isHuman() &&
		AI_isAnyMemberDoVictoryStrategy(AI_VICTORY_CONQUEST4 | AI_VICTORY_DOMINATION4) &&
		(AI_isChosenWar(ePeaceTeam) || getAtWarCount(true, true) == 1) &&
		AI_getWarSuccessRating() > 0)
	{
		return true;
	}
	return false;
}

bool CvTeamAI::AI_refuseWar(TeamTypes eWarTeam) const
{
	if (isHuman())
		return false;

	AttitudeTypes eAttitude = AI_getAttitude(eWarTeam);

	if (AI_noWarAttitudeProb(eAttitude) >= 100)
	{
		// ok, so we wouldn't independantly choose this war, but could we be bought into it?
		// If any of our team would refuse, then the team refuses. (cf. AI_declareWarTrade)
		// MOD - START - Cached Team Members
		for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
		{
			const CvPlayerAI& kLoopPlayer = GET_PLAYER(*it);
			if (eAttitude > GC.getLeaderHeadInfo(kLoopPlayer.getPersonalityType()).getDeclareWarThemRefuseAttitudeThreshold())
			{
				return true;
			}
		}
		// MOD - END - Cached Team Members
	}

	// otherwise, war is acceptable
	return false;
}
// K-Mod end

// the following is a bbai function which has been edited for K-Mod (most of the K-Mod changes are unmarked)
bool CvTeamAI::AI_acceptSurrender( TeamTypes eSurrenderTeam ) const
{
	PROFILE_FUNC();

	const CvTeamAI& kSurrenderTeam = GET_TEAM(eSurrenderTeam);

	if( isHuman() )
	{
		return true;
	}

	if( !isAtWar(eSurrenderTeam) )
	{
		return true;
	}

	// MOD - START - RI - Colonial Prey
	// Nor will it take their surrender. A capitulation ends the fighting and makes them a vassal, which
	// leaves their cities in their hands - and their cities, and the ground those cities sit on, are the
	// entire object of the campaign. Taking a protectorate here would end the war with the colonial power
	// holding no more land than it started with, having paid for an expedition to achieve it.
	//
	// Placed ABOVE the RI "pressured by a stronger enemy" clause deliberately: that clause exists to let a
	// civ fighting for its life shed a side-war cheaply, and it would otherwise hand a native civ exactly
	// the escape this rule exists to deny, at the moment a distracted colonial power is least able to
	// notice. A colonial war is not the side-war that clause is about - it is fought overseas, against an
	// enemy that threatens nothing at home, so it costs nothing to keep prosecuting while under pressure
	// elsewhere. As with AI_refusePeace, this lapses by itself once the campaign is won or abandoned.
	
	if (AI_isColonialPreyTarget(eSurrenderTeam))
	{
		return false;
	}
	// MOD - END - RI - Colonial Prey

	// RI: when pressured by a much stronger enemy, accept peace/capitulation from non-threat enemies.
	if (AI_isFightingStrongerEnemy() && !AI_enemyIsMuchStronger(eSurrenderTeam))
	{
		return true;
	}

	if (kSurrenderTeam.AI_isAnyMemberDoVictoryStrategy(AI_VICTORY_SPACE3 | AI_VICTORY_CULTURE3))
	{
		// Capturing capital or Apollo city will stop space
		// Capturing top culture cities will stop culture
		return false;
	}

	// Check for whether another team has won enough to cause capitulation
	bool bMightCapToOther = false; // K-Mod
	for( int iI = 0; iI < MAX_CIV_TEAMS; iI++ )
	{
		if (GET_TEAM((TeamTypes)iI).isAlive())
		{
			if (iI != getID() && !(GET_TEAM((TeamTypes)iI).isVassal(getID())) )
			{
				if (kSurrenderTeam.isAtWar((TeamTypes)iI))
				{
					if (kSurrenderTeam.AI_getAtWarCounter((TeamTypes)iI) >= 10)
					{
						if( (kSurrenderTeam.AI_getWarSuccess((TeamTypes)iI) + std::min(kSurrenderTeam.getNumCities(), 4) * GC.getWAR_SUCCESS_CITY_CAPTURING()) < GET_TEAM((TeamTypes)iI).AI_getWarSuccess(eSurrenderTeam))
						{
							//return true;
							// K-Mod: that's not the only capitulation condition. I might revise it later, but in the mean time I'll just relax the effect.
							bMightCapToOther = true;
							break;
							//
						}
					}
				}
			}
		}
	}

	int iValuableCities = 0;
	int iCitiesThreatenedByUs = 0;
	int iValuableCitiesThreatenedByUs = 0;
	int iCitiesThreatenedByOthers = 0;

	// MOD - START - Cached Team Members
	for (int iSurrenderMember = 0; iSurrenderMember < kSurrenderTeam.getNumLivingTeamMembers(); iSurrenderMember++)
	{
		PlayerTypes eLoopPlayer = kSurrenderTeam.getLivingTeamMember(iSurrenderMember);
		const CvPlayerAI& kLoopPlayer = GET_PLAYER(eLoopPlayer);
	// MOD - END - Cached Team Members
		int iLoop;

		for (CvCity* pLoopCity = kLoopPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kLoopPlayer.nextCity(&iLoop))
		{
			bool bValuable = false;

			if( pLoopCity->isHolyCity() )
			{
				bValuable = true;
			}
			else if( pLoopCity->isHeadquarters() )
			{
				bValuable = true;
			}
			else if( pLoopCity->hasActiveWorldWonder() )
			{
				bValuable = true;
			}
			else if( AI_isPrimaryArea(pLoopCity->area()) && (kSurrenderTeam.countNumCitiesByArea(pLoopCity->area()) < 3) )
			{
				bValuable = true;
			}
			else if( pLoopCity->isCapital() && (kSurrenderTeam.getNumCities() > kSurrenderTeam.getNumMembers() || countNumCitiesByArea(pLoopCity->area()) > 0) )
			{
				bValuable = true;
			}
			else
			{
				// Valuable terrain bonuses
				CvPlot* pLoopPlot = NULL;
				for (int iJ = 0; iJ < NUM_CITY_PLOTS; iJ++)
				{
					pLoopPlot = plotCity(pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE(), iJ);

					if (pLoopPlot != NULL)
					{
						BonusTypes eBonus = pLoopPlot->getNonObsoleteBonusType(getID());
						if ( eBonus != NO_BONUS)
						{
							if(GET_PLAYER(getLeaderID()).AI_bonusVal(eBonus, 1) > 15)
							{
								bValuable = true;
								break;
							}
						}
					}
				}
			}

			/*
			int iOwnerPower = GET_PLAYER((PlayerTypes)iI).AI_getOurPlotStrength(pLoopCity->plot(), 2, true, false);
			int iOurPower = AI_getOurPlotStrength(pLoopCity->plot(), 2, false, false, true);
			int iOtherPower = GET_PLAYER((PlayerTypes)iI).AI_getEnemyPlotStrength(pLoopCity->plot(), 2, false, false) - iOurPower; */
			// K-Mod. Note. my new functions are not quite the same as the old.
			// a) this will not count vassals in "our power". b) it will only count forces that can been seen by the player calling the function.
			int iOwnerPower = kLoopPlayer.AI_localDefenceStrength(pLoopCity->plot(), eSurrenderTeam, DOMAIN_LAND, 2, true, false, true);
			int iOurPower = GET_PLAYER(getLeaderID()).AI_localAttackStrength(pLoopCity->plot(), getID());
			int iOtherPower = kLoopPlayer.AI_localAttackStrength(pLoopCity->plot(), NO_TEAM) - iOurPower;
			// K-Mod end

			if( iOtherPower > iOwnerPower )
			{
				iCitiesThreatenedByOthers++;
			}

			if (iOurPower > iOwnerPower)
			{
				iCitiesThreatenedByUs++;
				if( bValuable )
				{
					iValuableCities++;
					iValuableCitiesThreatenedByUs++;
					continue;
				}
			}

			if( bValuable && pLoopCity->getHighestPopulation() < 5 )
			{
				bValuable = false;
			}

			if( bValuable )
			{
				if( AI_isPrimaryArea(pLoopCity->area()) )
				{
					iValuableCities++;
				}
				else
				{
					// MOD - START - Cached Team Members
					for (int iOurMember = 0; iOurMember < getNumLivingTeamMembers(); iOurMember++)
					{
						PlayerTypes eOurPlayer = getLivingTeamMember(iOurMember);

						if( pLoopCity->AI_playerCloseness(eOurPlayer) > 5 )
						{
							iValuableCities++;
							break;
						}
					}
					// MOD - END - Cached Team Members
				}
			}
		}
	}

	int iOurWarSuccessRating = AI_getWarSuccessRating();
	if( iOurWarSuccessRating < -30 )
	{
		// We're doing badly overall, need to be done with this war and gain an ally
		return true;
	}

	if( iValuableCitiesThreatenedByUs > 0 )
	{
		// Press for capture of valuable city
		return false;
	}

	if (iCitiesThreatenedByOthers > (1 + iCitiesThreatenedByUs/2) && (bMightCapToOther || iCitiesThreatenedByOthers >= iValuableCities)) // K-Mod
	{
		// Keep others from capturing spoils, but let it go if surrender civ is too small to care about
		/* original BBAI code
		if( 6*(iValuableCities + kSurrenderTeam.getNumCities()) > getNumCities() )
		{
			return true;
		} */
		// K-Mod
		if (5*iValuableCities + 3*(kSurrenderTeam.getNumCities()-iCitiesThreatenedByUs) > getNumCities())
			return true;
		// K-Mod end
	}

	// If we're low on the totem poll, accept so enemies don't drag anyone else into war with us
	// Top rank is 0, second is 1, etc.
	if ((bMightCapToOther || iOurWarSuccessRating < 60) && GC.getGameINLINE().getTeamRank(getID()) > 1 + GC.getGameINLINE().countCivTeamsAlive()/3)
	{
		return true;
	}

	if (iOurWarSuccessRating < 50)
	{
		// Accept if we have other wars to fight
		for (TeamTypes i = (TeamTypes)0; i < MAX_CIV_TEAMS; i=(TeamTypes)(i+1))
		{
			const CvTeam& kLoopTeam = GET_TEAM(i);
			if (isAtWar(i) && kLoopTeam.isAlive() && !kLoopTeam.isMinorCiv() && i != eSurrenderTeam && !kLoopTeam.isVassal(eSurrenderTeam))
			{
				if (kLoopTeam.AI_getWarSuccess(getID()) > 5*GC.getCachedINT(GD_WAR_SUCCESS_ATTACKING))
				{
					return true;
				}
			}
		}
	}

	// War weariness
	int iWearinessThreshold = (GC.getGameINLINE().isOption(GAMEOPTION_AGGRESSIVE_AI) ? 300 : 240);
	if (!bMightCapToOther)
	{
		iWearinessThreshold += 20*iValuableCities + 30*iCitiesThreatenedByUs;
		iWearinessThreshold += 10*std::max(0, GC.getWorldInfo(GC.getMapINLINE().getWorldSize()).getTargetNumCities() - kSurrenderTeam.getNumCities()); // (to help finish off small civs)
	}

	for (PlayerTypes i = (PlayerTypes)0; i < MAX_CIV_PLAYERS; i=(PlayerTypes)(i+1))
	{
		const CvPlayer& kLoopPlayer = GET_PLAYER(i);

		if (kLoopPlayer.isAlive() && kLoopPlayer.getTeam() == getID())
		{
			if (kLoopPlayer.getWarWearinessPercentAnger() > iWearinessThreshold) // K-Mod note: it isn't really "percent". The API lies.
			{
				int iWwPerMil = kLoopPlayer.getModifiedWarWearinessPercentAnger(getWarWeariness(eSurrenderTeam, true) / 100);

				if (iWwPerMil > iWearinessThreshold/2)
				{
					return true;
				}
			}
		}
	}

	if( (iValuableCities + iCitiesThreatenedByUs) >= (AI_maxWarRand()/100) )
	{
		// Continue conquest
		return false;
	}

	if( kSurrenderTeam.getNumCities() < (getNumCities()/4 - (AI_maxWarRand()/100)) )
	{
		// Too small to bother leaving alive
		return false;
	}
	
	return true;
}

void CvTeamAI::AI_getWarRands( int &iMaxWarRand, int &iLimitedWarRand, int &iDogpileWarRand ) const
{
	iMaxWarRand = AI_maxWarRand();
	iLimitedWarRand = AI_limitedWarRand();
	iDogpileWarRand = AI_dogpileWarRand();

	bool bCult4 = false;
	bool bSpace4 = false;
	bool bCult3 = false;
	bool bFinalWar = false;

	for (int iI = 0; iI < MAX_CIV_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).getTeam() == getID())
		{
			if (GET_PLAYER((PlayerTypes)iI).isAlive())
			{
				if (GET_PLAYER((PlayerTypes)iI).AI_isDoStrategy(AI_STRATEGY_FINAL_WAR))
				{
					bFinalWar = true;
				}

				if( GET_PLAYER((PlayerTypes)iI).AI_isDoVictoryStrategy(AI_VICTORY_CULTURE4))
				{
					bCult4 = true;
				}
				if( GET_PLAYER((PlayerTypes)iI).AI_isDoVictoryStrategy(AI_VICTORY_CULTURE3))
				{
					bCult3 = true;
				}
				if(GET_PLAYER((PlayerTypes)iI).AI_isDoVictoryStrategy(AI_VICTORY_SPACE4))
				{
					bSpace4 = true;
				}
			}
		}
	}

	if( bCult4 )
	{
		iMaxWarRand *= 4;
		iLimitedWarRand *= 3;
		iDogpileWarRand *= 2;
	}
	else if( bSpace4 )
	{
		iMaxWarRand *= 3;

		iLimitedWarRand *= 2;

		iDogpileWarRand *= 3;
		iDogpileWarRand /= 2;
	}
	else if( bCult3 )
	{
		iMaxWarRand *= 2;

		iLimitedWarRand *= 3;
		iLimitedWarRand /= 2;

		iDogpileWarRand *= 3;
		iDogpileWarRand /= 2;
	}

	int iNumMembers = getNumMembers();
	int iNumVassals = getVassalCount();
	
	iMaxWarRand *= (2 + iNumMembers);
	iMaxWarRand /= (2 + iNumMembers + iNumVassals);
	
	if (bFinalWar)
	{
	    iMaxWarRand /= 4;
	}

	iLimitedWarRand *= (2 + iNumMembers);
	iLimitedWarRand /= (2 + iNumMembers + iNumVassals);
	
	iDogpileWarRand *= (2 + iNumMembers);
	iDogpileWarRand /= (2 + iNumMembers + iNumVassals);
}


void CvTeamAI::AI_getWarThresholds( int &iTotalWarThreshold, int &iLimitedWarThreshold, int &iDogpileWarThreshold ) const
{
	iTotalWarThreshold = 0;
	iLimitedWarThreshold = 0;
	iDogpileWarThreshold = 0;

	//int iHighUnitSpendingPercent = 0;
	int iHighUnitSpending = 0; // K-Mod
	bool bConq2 = false;
	bool bDom3 = false;
	bool bAggressive = GC.getGameINLINE().isOption(GAMEOPTION_AGGRESSIVE_AI);
	for (int iI = 0; iI < MAX_CIV_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).getTeam() == getID())
		{
			if (GET_PLAYER((PlayerTypes)iI).isAlive())
			{
				/* int iUnitSpendingPercent = (GET_PLAYER((PlayerTypes)iI).calculateUnitCost() * 100) / std::max(1, GET_PLAYER((PlayerTypes)iI).calculatePreInflatedCosts());
				iHighUnitSpendingPercent += (std::max(0, iUnitSpendingPercent - 7) / 2); */
				int iUnitSpendingPerMil = GET_PLAYER((PlayerTypes)iI).AI_unitCostPerMil(); // K-Mod
				iHighUnitSpending += (std::max(0, iUnitSpendingPerMil - 16) / 6); // K-Mod

				if( GET_PLAYER((PlayerTypes)iI).AI_isDoStrategy(AI_STRATEGY_DAGGER))
				{
					bAggressive = true;
				}
				if( GET_PLAYER((PlayerTypes)iI).AI_isDoVictoryStrategy(AI_VICTORY_CONQUEST4))
				{
					bAggressive = true;
				}
				if( GET_PLAYER((PlayerTypes)iI).AI_isDoVictoryStrategy(AI_VICTORY_DOMINATION4))
				{
					bAggressive = true;
				}
				if( GET_PLAYER((PlayerTypes)iI).AI_isDoVictoryStrategy(AI_VICTORY_CONQUEST2))
				{
					bConq2 = true;
				}
				if(GET_PLAYER((PlayerTypes)iI).AI_isDoVictoryStrategy(AI_VICTORY_DOMINATION3))
				{
					bDom3 = true;
				}
			}
		}
	}

	iHighUnitSpending /= std::max(1, getNumMembers());

	iTotalWarThreshold = iHighUnitSpending * (bAggressive ? 3 : 2);
	if( bDom3 )
	{
		iTotalWarThreshold *= 3;

		iDogpileWarThreshold += 5;
	}
	else if( bConq2 )
	{
		iTotalWarThreshold *= 2;

		iDogpileWarThreshold += 2;
	}
	iTotalWarThreshold /= 3;
	iTotalWarThreshold += bAggressive ? 1 : 0;

	if( bAggressive && GET_PLAYER(getLeaderID()).getCurrentEra() < 3 )
	{
		iLimitedWarThreshold += 2;
	}

	// MOD - START - RI - War Tension
	// Global tension raises willingness to open a war. Added to the thresholds (not the rand) so the effect is
	// automatically personality-proportional: the war roll is getSorenRandNum(iMaxWarRand) <= threshold, so a
	// flat bonus divided by each leader's own iMaxWarRand yields a bigger jump for trigger-happy leaders.
	int iTensionBonus = GC.getGameINLINE().getWarTension() / std::max(1, GC.getCachedINT(GD_WAR_TENSION_DIVISOR));
	iTotalWarThreshold += iTensionBonus;
	iLimitedWarThreshold += iTensionBonus;
	// MOD - END - RI - War Tension
}

// Returns odds of player declaring total war times 100
int CvTeamAI::AI_getTotalWarOddsTimes100( ) const
{
	int iTotalWarRand;
	int iLimitedWarRand;
	int iDogpileWarRand;
	AI_getWarRands( iTotalWarRand, iLimitedWarRand, iDogpileWarRand );

	int iTotalWarThreshold;
	int iLimitedWarThreshold;
	int iDogpileWarThreshold;
	AI_getWarThresholds( iTotalWarThreshold, iLimitedWarThreshold, iDogpileWarThreshold );

	return ((100 * 100 * iTotalWarThreshold) / std::max(1, iTotalWarRand));
}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

int CvTeamAI::AI_makePeaceTradeVal(TeamTypes ePeaceTeam, TeamTypes eTeam) const
{
	int iModifier;
	int iValue;

	FAssertMsg(eTeam != getID(), "shouldn't call this function on ourselves");
	FAssertMsg(ePeaceTeam != getID(), "shouldn't call this function on ourselves");
	FAssertMsg(GET_TEAM(ePeaceTeam).isAlive(), "GET_TEAM(ePeaceTeam).isAlive is expected to be true");
	FAssertMsg(atWar(ePeaceTeam, eTeam), "eTeam should be at war with ePeaceTeam");

	iValue = (50 + GC.getGameINLINE().getGameTurn());
	iValue += ((GET_TEAM(eTeam).getNumCities() + GET_TEAM(ePeaceTeam).getNumCities()) * 8);

	iModifier = 0;

	switch ((GET_TEAM(eTeam).AI_getAttitude(ePeaceTeam) + GET_TEAM(ePeaceTeam).AI_getAttitude(eTeam)) / 2)
	{
	case ATTITUDE_FURIOUS:
		iModifier += 400;
		break;

	case ATTITUDE_ANNOYED:
		iModifier += 200;
		break;

	case ATTITUDE_CAUTIOUS:
		iModifier += 100;
		break;

	case ATTITUDE_PLEASED:
		iModifier += 50;
		break;

	case ATTITUDE_FRIENDLY:
		break;

	default:
		FAssert(false);
		break;
	}

	iValue *= std::max(0, (iModifier + 100));
	iValue /= 100;

	iValue *= 40;
	iValue /= (GET_TEAM(eTeam).AI_getAtWarCounter(ePeaceTeam) + 10);

	iValue -= (iValue % GC.getCachedINT(GD_DIPLOMACY_VALUE_REMAINDER));

	if (isHuman())
	{
		return std::max(iValue, GC.getCachedINT(GD_DIPLOMACY_VALUE_REMAINDER));
	}
	else
	{
		return iValue;
	}
}


DenialTypes CvTeamAI::AI_makePeaceTrade(TeamTypes ePeaceTeam, TeamTypes eTeam) const
{
	FAssertMsg(eTeam != getID(), "shouldn't call this function on ourselves");
	FAssertMsg(ePeaceTeam != getID(), "shouldn't call this function on ourselves");
	FAssertMsg(GET_TEAM(ePeaceTeam).isAlive(), "GET_TEAM(ePeaceTeam).isAlive is expected to be true");
	FAssertMsg(isAtWar(ePeaceTeam), "should be at war with ePeaceTeam");

	if (GET_TEAM(ePeaceTeam).isHuman())
	{
		return DENIAL_CONTACT_THEM;
	}

	if (GET_TEAM(ePeaceTeam).isAVassal())
	{
		return DENIAL_VASSAL;
	}

	if (isHuman())
	{
		return NO_DENIAL;
	}

	if (!canChangeWarPeace(ePeaceTeam))
	{
		return DENIAL_VASSAL;
	}

	// RI: when pressured by a much stronger enemy, don't refuse peace with our other (non-threat) war enemies.
	if (AI_isFightingStrongerEnemy() && !AI_enemyIsMuchStronger(ePeaceTeam))
	{
		return NO_DENIAL;
	}

	if (AI_endWarVal(ePeaceTeam) > (GET_TEAM(ePeaceTeam).AI_endWarVal(getID()) * 2))
	{
		return DENIAL_CONTACT_THEM;
	}

	/* original bts code
    int iLandRatio = ((getTotalLand(true) * 100) / std::max(20, GET_TEAM(eTeam).getTotalLand(true)));
    if (iLandRatio > 250)
    {
		return DENIAL_VICTORY;
	} */
	// K-Mod
	if (AI_refusePeace(ePeaceTeam))
		return DENIAL_VICTORY;

	if (!GET_PLAYER(getLeaderID()).canContactAndTalk(GET_TEAM(ePeaceTeam).getLeaderID()))
	{
		// f1rpo: CONTACT_THEM isn't helpful if they're not willing to talk
		return DENIAL_RECENT_CANCEL;
	}
	if (GET_TEAM(ePeaceTeam).AI_refusePeace(getID()))
		return DENIAL_CONTACT_THEM;
	// K-Mod end

	return NO_DENIAL;
}


int CvTeamAI::AI_declareWarTradeVal(TeamTypes eWarTeam, TeamTypes eTeam) const
{
	PROFILE_FUNC();

	int iModifier;
	int iValue;

	FAssertMsg(eTeam != getID(), "shouldn't call this function on ourselves");
	FAssertMsg(eWarTeam != getID(), "shouldn't call this function on ourselves");
	FAssertMsg(GET_TEAM(eWarTeam).isAlive(), "GET_TEAM(eWarTeam).isAlive is expected to be true");
	FAssertMsg(!atWar(eWarTeam, eTeam), "eTeam should be at peace with eWarTeam");

	iValue = 0;
	iValue += (GET_TEAM(eWarTeam).getNumCities() * 10);
	iValue += (GET_TEAM(eWarTeam).getTotalPopulation(true) * 2);

	iModifier = 0;

	switch (GET_TEAM(eTeam).AI_getAttitude(eWarTeam))
	{
	case ATTITUDE_FURIOUS:
		break;

	case ATTITUDE_ANNOYED:
		iModifier += 25;
		break;

	case ATTITUDE_CAUTIOUS:
		iModifier += 50;
		break;

	case ATTITUDE_PLEASED:
		iModifier += 150;
		break;

	case ATTITUDE_FRIENDLY:
		iModifier += 400;
		break;

	default:
		FAssert(false);
		break;
	}

	iValue *= std::max(0, (iModifier + 100));
	iValue /= 100;

	int iTheirPower = GET_TEAM(eTeam).getPower(true);
	int iWarTeamPower = GET_TEAM(eWarTeam).getPower(true);

	iValue *= 50 + ((100 * iWarTeamPower) / (iTheirPower + iWarTeamPower + 1));
	iValue /= 100;

	if (!(GET_TEAM(eTeam).AI_isAllyLandTarget(eWarTeam)))
	{
		iValue *= 2;
	}

	if (!isAtWar(eWarTeam))
	{
		iValue *= 3;
	}
	else
	{
		iValue *= 150;
		iValue /= 100 + ((50 * std::min(100, (100 * AI_getWarSuccess(eWarTeam)) / (8 + getTotalPopulation(false)))) / 100);
	}
	
	iValue += (GET_TEAM(eTeam).getNumCities() * 20);
	iValue += (GET_TEAM(eTeam).getTotalPopulation(true) * 15);
	
	if (isAtWar(eWarTeam))
	{
		switch (GET_TEAM(eTeam).AI_getAttitude(getID()))
		{
		case ATTITUDE_FURIOUS:
		case ATTITUDE_ANNOYED:
		case ATTITUDE_CAUTIOUS:
			iValue *= 100;
			break;

		case ATTITUDE_PLEASED:
			iValue *= std::max(75, 100 - getAtWarCount(true) * 10);
			break;

		case ATTITUDE_FRIENDLY:
			iValue *= std::max(50, 100 - getAtWarCount(true) * 20);
			break;

		default:
			FAssert(false);
			break;
		}
		iValue /= 100;
	}
	
	iValue += GET_TEAM(eWarTeam).getNumNukeUnits() * 250;//Don't want to get nuked
	iValue += GET_TEAM(eTeam).getNumNukeUnits() * 150;//Don't want to use nukes on another's behalf

	if (GET_TEAM(eWarTeam).getAtWarCount(false) == 0)
	{
		iValue *= 2;
	
		for (int iI = 0; iI < MAX_CIV_TEAMS; iI++)
		{
			if (GET_TEAM((TeamTypes)iI).isAlive())
			{
				if (iI != getID() && iI != eWarTeam && iI != eTeam)
				{
					if (GET_TEAM(eWarTeam).isDefensivePact((TeamTypes)iI))
					{
						iValue += (GET_TEAM((TeamTypes)iI).getNumCities() * 30);
						iValue += (GET_TEAM((TeamTypes)iI).getTotalPopulation(true) * 20);
					}
				}
			}
		}
	}

	iValue *= 60 + (140 * GC.getGameINLINE().getGameTurn()) / std::max(1, GC.getGameINLINE().getEstimateEndTurn());
	iValue /= 100;

	iValue -= (iValue % GC.getCachedINT(GD_DIPLOMACY_VALUE_REMAINDER));

	if (isHuman())
	{
		return std::max(iValue, GC.getCachedINT(GD_DIPLOMACY_VALUE_REMAINDER));
	}
	else
	{
		return iValue;
	}
}


DenialTypes CvTeamAI::AI_declareWarTrade(TeamTypes eWarTeam, TeamTypes eTeam, bool bConsiderPower) const
{
	PROFILE_FUNC();

	AttitudeTypes eAttitude;
	AttitudeTypes eAttitudeThem;
	bool bLandTarget;

	FAssertMsg(eTeam != getID(), "shouldn't call this function on ourselves");
	FAssertMsg(eWarTeam != getID(), "shouldn't call this function on ourselves");
	FAssertMsg(GET_TEAM(eWarTeam).isAlive(), "GET_TEAM(eWarTeam).isAlive is expected to be true");
	FAssertMsg(!isAtWar(eWarTeam), "should be at peace with eWarTeam");

	if (GET_TEAM(eWarTeam).isVassal(eTeam) || GET_TEAM(eWarTeam).isDefensivePact(eTeam))
	{
		return DENIAL_JOKING;
	}

	if (isHuman())
	{
		return NO_DENIAL;
	}

	if (!canDeclareWar(eWarTeam))
	{
		return DENIAL_VASSAL;
	}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      12/06/09                                jdog5000      */
/*                                                                                              */
/* Diplomacy                                                                                    */
/************************************************************************************************/
/* original BTS code
	if (getAnyWarPlanCount(true) > 0)
	{
		return DENIAL_TOO_MANY_WARS;
	}
*/
	// Hide WHEOOHRN revealing war plans
	if( getAtWarCount(true) > 0 )
	{
		return DENIAL_TOO_MANY_WARS;
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

	if (bConsiderPower)
	{
		bLandTarget = AI_isAllyLandTarget(eWarTeam);

		if ((GET_TEAM(eWarTeam).getDefensivePower(getID()) / ((bLandTarget) ? 2 : 1)) >
			(getPower(true) + ((atWar(eWarTeam, eTeam)) ? GET_TEAM(eTeam).getPower(true) : 0)))
		{
			if (bLandTarget)
			{
				return DENIAL_POWER_THEM;
			}
			else
			{
				return DENIAL_NO_GAIN;
			}
		}

		// MOD - START - RI - Hired War Power
		// The stock test counts the hirer's whole army on our side and halves a land target's defence, so a minor
		// civ hired by a giant accepted wars on enemies 3-7x its size, fielded nothing and signed out or was crushed.
		// Judged on our own strength alone, a hire must not send us against far more than we can fight.
		if (getPower(true) * 100 < GET_TEAM(eWarTeam).getDefensivePower(getID()) * GC.getCachedINT(GD_HIRED_WAR_MIN_POWER_PERCENT))
		{
			return DENIAL_POWER_THEM;
		}
		// MOD - END - RI - Hired War Power
	}

	eAttitude = AI_getAttitude(eTeam);

	// MOD - START - Cached Team Members (poyuzhe)
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		if (eAttitude <= GC.getLeaderHeadInfo(GET_PLAYER(*it).getPersonalityType()).getDeclareWarRefuseAttitudeThreshold())
		{
			return DENIAL_ATTITUDE;
		}
	}
	// MOD - END - Cached Team Members (poyuzhe)

	eAttitudeThem = AI_getAttitude(eWarTeam);

	// MOD - START - Cached Team Members (poyuzhe)
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		if (eAttitudeThem > GC.getLeaderHeadInfo(GET_PLAYER(*it).getPersonalityType()).getDeclareWarThemRefuseAttitudeThreshold())
		{
			return DENIAL_ATTITUDE_THEM;
		}
	}
	// MOD - END - Cached Team Members (poyuzhe)
	
	if (!atWar(eWarTeam, eTeam))
	{
		if (GET_TEAM(eWarTeam).getNumNukeUnits() > 0)
		{
			return DENIAL_JOKING;
		}
	}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      12/06/09                                jdog5000      */
/*                                                                                              */
/* Diplomacy                                                                                    */
/************************************************************************************************/
	if (getAnyWarPlanCount(true) > 0)
	{
		return DENIAL_TOO_MANY_WARS;
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

	// MOD - START - RI - War economy
	// Being paid to fight does not make a war affordable: an economy that cannot break even is not taking on
	// a war at all (the same point at which AI_startWarVal stops us declaring our own). Checked last, as the
	// break-even estimate costs a Python call.
	{
		const int iBreakEven = AI_warEconomyBreakEven(eWarTeam);
		if (AI_warEconomySpoilsPercent(iBreakEven) == 0)
		{
			return DENIAL_NO_GAIN;
		}
	}
	// MOD - END - RI - War economy

	return NO_DENIAL;
}

// This function returns a value estimating positive effects of open borders
// It is mostly designed for normal one-civ teams
float CvTeamAI::AI_openBordersPositive(TeamTypes eTeam) const
{
	bool bAlreadyOpen = isOpenBorders(eTeam);
	float iValue = 0.35f;
	const CvPlayerAI& team_leader = GET_PLAYER(getLeaderID());

	int leader_missing_techs = 0;

	// A civ that's slightly behind may have no new tech for us,
	// or we may have several new techs for it and it several for us
	if (!GC.getGameINLINE().isOption(GAMEOPTION_NO_TECH_TRANSFER) && isCouldEverTechTransfer(eTeam))
	{
		for (int iI = 0; iI < GC.getNumTechInfos(); iI++)
		{
			if (team_leader.canEverResearch((TechTypes)iI) &&
				!isHasTech((TechTypes)iI)                  &&
				team_leader.AI_teamCouldBoostTech(eTeam, iI)  )
			{
				if( gTeamLogLevel >= 3 )
				{
					logBBAI("      Team %d (%S) is missing tech %S that team %d (%S) has", getID(), GET_PLAYER(getLeaderID()).getCivilizationDescription(0), GC.getTechInfo((TechTypes)iI).getDescription(), eTeam, GET_PLAYER(GET_TEAM(eTeam).getLeaderID()).getCivilizationDescription(0));
				}
				leader_missing_techs++;
			}
		}
	}

	iValue += std::min(6, leader_missing_techs) * 0.25f + std::min(2, leader_missing_techs) * 0.25f;

	// open borders improve attitude, so for weak nations they are a form of non-aggression pact
	// This only works, however, if relations are not too poor to begin with
	if (AI_teamCloseness(eTeam) > 0 &&
		AI_getAttitude(eTeam) != ATTITUDE_FURIOUS)
	{
		int iOurPower = getPower(false);
		int iTheirPower = GET_TEAM(eTeam).getPower(false);

		if (iOurPower < iTheirPower * 3 / 4 )
			iValue += 0.4f;
	}

	// Open borders are also valuable if they give us more foreign trade routes
	// We assume that the trade networks are connected, as if they are not already, it's likely only temporary.

	// First, check that foreign trade routes are possible with this team
	bool canTradeWithTeam = true;
	for (int iLoopPlayer = 0; iLoopPlayer < MAX_PLAYERS; iLoopPlayer++)
	{
		if (GET_PLAYER((PlayerTypes)iLoopPlayer).isNoForeignTrade())
		{
			// A player on our team or on their team has protectionnism
			if (GET_PLAYER((PlayerTypes)iLoopPlayer).getTeam() == eTeam ||
				GET_PLAYER((PlayerTypes)iLoopPlayer).getTeam() == (TeamTypes)getID())
			{
				canTradeWithTeam = false;
				break;
			}
		}
	}

	// Foreign trade routes are possible, so check how much trade routes we get from other agreements
	// and compare with how much foreign trade routes we need.
	// TODO: account for intercontinental trade bonuses
	if (canTradeWithTeam)
	{
		int iTotalTradeRoutes = 0;
		int iLoop;
		for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
		{
			int currPlayerTradeRoutes = 0;
			for (CvCity* pLoopCity = GET_PLAYER(*it).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER(*it).nextCity(&iLoop))
			{
				currPlayerTradeRoutes += pLoopCity->getTradeRoutes();
			}
			iTotalTradeRoutes = std::max(iTotalTradeRoutes, currPlayerTradeRoutes); // The limit of 1 trade route per foreign city is per-civ, not per-team
		}

		int iTotalForeignTradeCities = 0;

		// Note: If a team has multiple members, trade between them counts as domestic trade
		for (int iLoopPlayer = 0; iLoopPlayer < MAX_PLAYERS; iLoopPlayer++)
		{
			if (!GET_PLAYER((PlayerTypes)iLoopPlayer).isNoForeignTrade() &&
				GET_PLAYER((PlayerTypes)iLoopPlayer).getTeam() != eTeam &&
				GET_PLAYER((PlayerTypes)iLoopPlayer).getTeam() != (TeamTypes)getID() &&
				isOpenBorders(GET_PLAYER((PlayerTypes)iLoopPlayer).getTeam()))
			{
				iTotalForeignTradeCities += GET_PLAYER((PlayerTypes)iLoopPlayer).getNumCities();
			}
		}

		float trade_ratio = (float)iTotalForeignTradeCities / (float)iTotalTradeRoutes;

		// If our trade routes are already saturated from other open border agreements, the value is much lower,
		// but keep some margin to be more resilient to the potential cancellation of another agreement.
		// We deliberately don't valuate based on the number of foreign cities,
		// because several agreements with smaller states are no worse than one agreement with a big state
		if (trade_ratio < 2.5f)
			iValue += (2.5f - trade_ratio) * 0.4f;

		if( gTeamLogLevel >= 3 )
		{
			logBBAI("      Team %d (%S) has %i trade routes and has %i foreign cities available to trade with (except for team %d (%S) cities), for a ratio of %f", getID(), GET_PLAYER(getLeaderID()).getCivilizationDescription(0), iTotalTradeRoutes, iTotalForeignTradeCities, eTeam, GET_PLAYER(GET_TEAM(eTeam).getLeaderID()).getCivilizationDescription(0), trade_ratio);
		}
	} // if canTradeWithTeam

	if (bAlreadyOpen)
		iValue += 0.4f; // Reduce flip-flopping
	
	// MOD - START - RI - Personality Option Polarity
	//if (!GC.getGameINLINE().isOption(GAMEOPTION_AI_PERSONALITY_MATTERS_MORE))
	if (GC.getGameINLINE().isOption(GAMEOPTION_AI_PERSONALITY_MATTERS_MORE))
	// MOD - END - RI - Personality Option Polarity
	{
		int iThreshold = GC.getLeaderHeadInfo(GET_PLAYER(getLeaderID()).getPersonalityType()).getOpenBordersRefuseAttitudeThreshold();
		// Leaders will be more or less enthusiastic overall on the positives of open borders if their vanilla open border threshold is abover or below ATTITUDE_CAUTIOUS; old mostly pragmatic behaviour under "AI plays to win"
		if (iThreshold < ATTITUDE_CAUTIOUS)
			iValue *= 2;
		else if (iThreshold > ATTITUDE_CAUTIOUS)
			iValue /= 2;
	}	
	
	iValue /= 2;

	return iValue;
} // AI_openBordersPositive

// This function returns a value estimating negative effects of open borders
float CvTeamAI::AI_openBordersNegative(TeamTypes eTeam) const
{
	float iValue = 0.4f;

	int iOurTechScore = getBestKnownTechScorePercent();
	int iTheirTechScore = GET_TEAM(eTeam).getBestKnownTechScorePercent();

	if (!GC.getGameINLINE().isOption(GAMEOPTION_NO_TECH_TRANSFER) && isCouldEverTechTransfer(eTeam))
	{
		if (iTheirTechScore < iOurTechScore)
			iValue += 0.4f;
		if (iTheirTechScore < iOurTechScore * 95 / 100)
			iValue += 0.35f;
		if (iTheirTechScore < iOurTechScore * 90 / 100)
			iValue += 0.3f;
		if (iTheirTechScore < iOurTechScore * 85 / 100)
			iValue += 0.25f;
		if (iTheirTechScore < iOurTechScore * 80 / 100)
			iValue += 0.2f;
	}

	// We don't want to help a rival civilization
	if (AI_teamCloseness(eTeam) > 0 &&
		AI_getAttitude(eTeam) != ATTITUDE_FRIENDLY)
	{
		int iOurPower = getPower(false);
		int iTheirPower = GET_TEAM(eTeam).getPower(false);

		if (iOurPower > iTheirPower * 5 / 6 && iOurPower < iTheirPower)
		{
			iValue *= 1.5f;
		}
	}

	// If a civilization is weak and not next to our borders,
	// there is less risk in giving it open borders, as the weak civ
	// is not going to threaten us but could potentially be an ally
	// in the future or at least a thorn in the side of a rival civ.
	else if (AI_teamCloseness(eTeam) == 0 &&
		AI_getAttitude(eTeam) != ATTITUDE_FURIOUS)
	{
		int iOurPower = getPower(false);
		int iTheirPower = GET_TEAM(eTeam).getPower(false);

		if (iTheirPower < iOurPower * 2 / 3 )
			iValue *= 0.65f;
	}

	// MOD - START - RI - Personality Option Polarity
	//if (!GC.getGameINLINE().isOption(GAMEOPTION_AI_PERSONALITY_MATTERS_MORE))
	if (GC.getGameINLINE().isOption(GAMEOPTION_AI_PERSONALITY_MATTERS_MORE))
	// MOD - END - RI - Personality Option Polarity
	{
		int iThreshold = GC.getLeaderHeadInfo(GET_PLAYER(getLeaderID()).getPersonalityType()).getOpenBordersRefuseAttitudeThreshold();
		// Leaders will be more or less dismissive overall on the negatives of open borders if their vanilla open border threshold is abover or below ATTITUDE_CAUTIOUS; old mostly pragmatic behaviour under "AI plays to win"
		if (iThreshold > ATTITUDE_CAUTIOUS)
			iValue *= 2;
		else if (iThreshold < ATTITUDE_CAUTIOUS)
			iValue /= 2;
	}

	return iValue;
} // AI_openBordersNegative

// MOD - START - RI - Access Parity
// A neutral that lets one side of a war through should let the other through as well. True when eTeam and we border
// both ends of such an arrangement, so ordinary open-borders cost-benefit should not decide it.
bool CvTeamAI::AI_isAccessParityOwed(TeamTypes eTeam) const
{
	if (AI_getWorstEnemy() == eTeam || AI_getWarPlan(eTeam) != NO_WARPLAN || AI_getAttitude(eTeam) == ATTITUDE_FURIOUS)
	{
		return false;
	}

	const CvTeamAI& kOtherTeam = GET_TEAM(eTeam);
	for (int iI = 0; iI < MAX_CIV_TEAMS; iI++)
	{
		const TeamTypes eThird = (TeamTypes)iI;
		if (eThird == getID() || eThird == eTeam || !GET_TEAM(eThird).isAlive())
		{
			continue;
		}

		// We are the neutral: we let eTeam's enemy through us.
		if (isOpenBorders(eThird) && kOtherTeam.isAtWar(eThird) && !isDefensivePact(eThird)
			&& AI_getAdjacentLandPlots(eTeam) > 0 && AI_getAdjacentLandPlots(eThird) > 0)
		{
			return true;
		}

		// eTeam is the neutral: it lets our enemy through it, and an AI-to-AI deal needs our consent as well.
		if (kOtherTeam.isOpenBorders(eThird) && isAtWar(eThird)
			&& kOtherTeam.AI_getAdjacentLandPlots(getID()) > 0 && kOtherTeam.AI_getAdjacentLandPlots(eThird) > 0)
		{
			return true;
		}
	}
	return false;
}
// MOD - END - RI - Access Parity

DenialTypes CvTeamAI::AI_openBordersTrade(TeamTypes eTeam) const
{
	PROFILE_FUNC();

	AttitudeTypes eAttitude;

	FAssertMsg(eTeam != getID(), "shouldn't call this function on ourselves");

	if (isHuman())
	{
		return NO_DENIAL;
	}

	if (isVassal(eTeam))
	{
		return NO_DENIAL;
	}

	TeamTypes eMasterTeam = getMasterTeam();
	if (eMasterTeam != getID()) 
	{
		if (GET_TEAM(eMasterTeam).isOpenBorders(eTeam))
		{
			return NO_DENIAL; // I am a vassal and I have no free will
		}
		else
		{
			return DENIAL_NO_GAIN; // I just do what my master does
		}
	}

	// TODO - have some denials during wars
	// Otherwise, a civilization that's safe from fighting could declare a fake war
	// just to get an open border deal that would otherwise never be accepted.
	if (AI_shareWar(eTeam))
	{
		return NO_DENIAL;
	}
	
	// MOD - START - RI - Access Parity
	if (AI_isAccessParityOwed(eTeam))
	{
		return NO_DENIAL;
	}
	// MOD - END - RI - Access Parity

	if (AI_getMemoryCount(eTeam, MEMORY_CANCELLED_OPEN_BORDERS) > 0)
	{
		return DENIAL_RECENT_CANCEL;
	}

	if (AI_getWorstEnemy() == eTeam)
	{
		return DENIAL_WORST_ENEMY;
	}

	float positive = AI_openBordersPositive(eTeam);
	float negative = AI_openBordersNegative(eTeam);

	eAttitude = AI_getAttitude(eTeam);

	// MOD - START - Cached Team Members (poyuzhe)
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		// Typical values are 0 for leaders that like open borders, 2 for leaders that dislike them, and 1 for most others.
		// A higher value increases rejection of open borders.
		int personality_threshold = GC.getLeaderHeadInfo(GET_PLAYER(*it).getPersonalityType()).getOpenBordersRefuseAttitudeThreshold();

		// Be more open to open borders with team with which we have a good relationship
		int net_attitude = (int)eAttitude - personality_threshold;

		float base_evaluation = positive - negative; // Used to pick the denial reason

		if (net_attitude > 0)
		{
			positive = positive * (1.0f + (float)net_attitude / 10);
			negative = negative * (1.0f - (float)net_attitude / 10);
		}
		if (net_attitude < 0)
		{
			negative = negative * (1.0f - (float)net_attitude / 10); // net_attitude is negative so the factor is > 1
		}

		float final_evaluation = positive - negative;
			
		if (gTeamLogLevel >= 3) 
		{
			logBBAI("     Team %d (%S) has a base evaluation of %f and a final evaluation of %f (positive: %f, negative: %f) for open borders with team %d (%S)",
				getID(), GET_PLAYER(getLeaderID()).getCivilizationDescription(0), base_evaluation, final_evaluation, positive, negative, eTeam, GET_PLAYER(GET_TEAM(eTeam).getLeaderID()).getCivilizationDescription(0));
		}

		if (final_evaluation < 0.0f)
		{
			if (base_evaluation > 0.0f)
				return DENIAL_ATTITUDE;
			else
				return DENIAL_NO_GAIN;
		}
	}
	// MOD - END - Cached Team Members (poyuzhe)

	return NO_DENIAL;
}


int CvTeamAI::AI_defensivePactTradeVal(TeamTypes eTeam) const
{
	return ((getNumCities() + GET_TEAM(eTeam).getNumCities()) * 3);
}


DenialTypes CvTeamAI::AI_defensivePactTrade(TeamTypes eTeam) const
{
	PROFILE_FUNC();

	AttitudeTypes eAttitude;

	FAssertMsg(eTeam != getID(), "shouldn't call this function on ourselves");

	if (isHuman())
	{
		return NO_DENIAL;
	}

	if (GC.getGameINLINE().countCivTeamsAlive() == 2)
	{
		return DENIAL_NO_GAIN;
	}

	if (AI_getWorstEnemy() == eTeam)
	{
		return DENIAL_WORST_ENEMY;
	}

	// RI: if feeling threatened and not having any pacts, go shopping for some. If we already have some, relax and don't feel threatened.
	int iThreatRelax = AI_isThreateningPower(eTeam) ? 0 : AI_threatPactRelaxation();

	eAttitude = AI_getAttitude(eTeam);

	// MOD - START - Cached Team Members (poyuzhe)
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		if ((int)eAttitude <= (int)GC.getLeaderHeadInfo(GET_PLAYER(*it).getPersonalityType()).getDefensivePactRefuseAttitudeThreshold() - iThreatRelax)
		{
			return DENIAL_ATTITUDE;
		}
	}
	// MOD - END - Cached Team Members (poyuzhe)

	return NO_DENIAL;
}


DenialTypes CvTeamAI::AI_permanentAllianceTrade(TeamTypes eTeam) const
{
	PROFILE_FUNC();

	AttitudeTypes eAttitude;

	FAssertMsg(eTeam != getID(), "shouldn't call this function on ourselves");

	if (isHuman())
	{
		return NO_DENIAL;
	}

	if (AI_getWorstEnemy() == eTeam)
	{
		return DENIAL_WORST_ENEMY;
	}

	if ((getPower(true) + GET_TEAM(eTeam).getPower(true)) > (GC.getGameINLINE().countTotalCivPower() / 2))
	{
		if (getPower(true) > GET_TEAM(eTeam).getPower(true))
		{
			return DENIAL_POWER_US;
		}
		else
		{
			return DENIAL_POWER_YOU;
		}
	}

	if ((AI_getDefensivePactCounter(eTeam) + AI_getShareWarCounter(eTeam)) < 40)
	{
		return DENIAL_NOT_ALLIED;
	}

	eAttitude = AI_getAttitude(eTeam);

	// MOD - START - Cached Team Members (poyuzhe)
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		if (eAttitude <= GC.getLeaderHeadInfo(GET_PLAYER(*it).getPersonalityType()).getPermanentAllianceRefuseAttitudeThreshold())
		{
			return DENIAL_ATTITUDE;
		}
	}
	// MOD - END - Cached Team Members (poyuzhe)

	return NO_DENIAL;
}


TeamTypes CvTeamAI::AI_getWorstEnemy() const
{
	return m_eWorstEnemy;
}


void CvTeamAI::AI_updateWorstEnemy()
{
	PROFILE_FUNC();

	TeamTypes eBestTeam = NO_TEAM;
	int iBestValue = MAX_INT;

	for (int iI = 0; iI < MAX_CIV_TEAMS; iI++)
	{
		TeamTypes eLoopTeam = (TeamTypes) iI;
		CvTeam& kLoopTeam = GET_TEAM(eLoopTeam);
		if (kLoopTeam.isAlive())
		{
			if (iI != getID() && !kLoopTeam.isVassal(getID()))
			{
				if (isHasMet(eLoopTeam))
				{
					if (AI_getAttitude(eLoopTeam) < ATTITUDE_CAUTIOUS)
					{
						int iValue = AI_getAttitudeVal(eLoopTeam);
						if (iValue < iBestValue)
						{
							iBestValue = iValue;
							eBestTeam = eLoopTeam;
						}
					}
				}
			}
		}
	}

	m_eWorstEnemy = eBestTeam;
}


int CvTeamAI::AI_getWarPlanStateCounter(TeamTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_aiWarPlanStateCounter[eIndex];
}


void CvTeamAI::AI_setWarPlanStateCounter(TeamTypes eIndex, int iNewValue)
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	m_aiWarPlanStateCounter[eIndex] = iNewValue;
	FAssert(AI_getWarPlanStateCounter(eIndex) >= 0);
}


void CvTeamAI::AI_changeWarPlanStateCounter(TeamTypes eIndex, int iChange)
{
	AI_setWarPlanStateCounter(eIndex, (AI_getWarPlanStateCounter(eIndex) + iChange));
}


int CvTeamAI::AI_getAtWarCounter(TeamTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_aiAtWarCounter[eIndex];
}


void CvTeamAI::AI_setAtWarCounter(TeamTypes eIndex, int iNewValue)
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	m_aiAtWarCounter[eIndex] = iNewValue;
	FAssert(AI_getAtWarCounter(eIndex) >= 0);
}


void CvTeamAI::AI_changeAtWarCounter(TeamTypes eIndex, int iChange)
{
	AI_setAtWarCounter(eIndex, (AI_getAtWarCounter(eIndex) + iChange));
}


int CvTeamAI::AI_getAtPeaceCounter(TeamTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_aiAtPeaceCounter[eIndex];
}


void CvTeamAI::AI_setAtPeaceCounter(TeamTypes eIndex, int iNewValue)
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	m_aiAtPeaceCounter[eIndex] = iNewValue;
	FAssert(AI_getAtPeaceCounter(eIndex) >= 0);
}


void CvTeamAI::AI_changeAtPeaceCounter(TeamTypes eIndex, int iChange)
{
	AI_setAtPeaceCounter(eIndex, (AI_getAtPeaceCounter(eIndex) + iChange));
}


int CvTeamAI::AI_getHasMetCounter(TeamTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_aiHasMetCounter[eIndex];
}


void CvTeamAI::AI_setHasMetCounter(TeamTypes eIndex, int iNewValue)
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	m_aiHasMetCounter[eIndex] = iNewValue;
	FAssert(AI_getHasMetCounter(eIndex) >= 0);
}


void CvTeamAI::AI_changeHasMetCounter(TeamTypes eIndex, int iChange)
{
	AI_setHasMetCounter(eIndex, (AI_getHasMetCounter(eIndex) + iChange));
}


int CvTeamAI::AI_getOpenBordersCounter(TeamTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_aiOpenBordersCounter[eIndex];
}


void CvTeamAI::AI_setOpenBordersCounter(TeamTypes eIndex, int iNewValue)
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	m_aiOpenBordersCounter[eIndex] = iNewValue;
	FAssert(AI_getOpenBordersCounter(eIndex) >= 0);
}


void CvTeamAI::AI_changeOpenBordersCounter(TeamTypes eIndex, int iChange)
{
	AI_setOpenBordersCounter(eIndex, (AI_getOpenBordersCounter(eIndex) + iChange));
}


int CvTeamAI::AI_getDefensivePactCounter(TeamTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_aiDefensivePactCounter[eIndex];
}


void CvTeamAI::AI_setDefensivePactCounter(TeamTypes eIndex, int iNewValue)
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	m_aiDefensivePactCounter[eIndex] = iNewValue;
	FAssert(AI_getDefensivePactCounter(eIndex) >= 0);
}


void CvTeamAI::AI_changeDefensivePactCounter(TeamTypes eIndex, int iChange)
{
	AI_setDefensivePactCounter(eIndex, (AI_getDefensivePactCounter(eIndex) + iChange));
}


int CvTeamAI::AI_getShareWarCounter(TeamTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_aiShareWarCounter[eIndex];
}


void CvTeamAI::AI_setShareWarCounter(TeamTypes eIndex, int iNewValue)
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	m_aiShareWarCounter[eIndex] = iNewValue;
	FAssert(AI_getShareWarCounter(eIndex) >= 0);
}


void CvTeamAI::AI_changeShareWarCounter(TeamTypes eIndex, int iChange)
{
	AI_setShareWarCounter(eIndex, (AI_getShareWarCounter(eIndex) + iChange));
}


int CvTeamAI::AI_getWarSuccess(TeamTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_aiWarSuccess[eIndex];
}


void CvTeamAI::AI_setWarSuccess(TeamTypes eIndex, int iNewValue)
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	m_aiWarSuccess[eIndex] = iNewValue;
	if (iNewValue == 0)
	{
		m_aiWarSuccessFromBattles[eIndex] = 0;
		m_aiWarSuccessFromCities[eIndex] = 0;
		// MOD - START - RI - War fatigue
		m_aiRecentWarSuccess[eIndex] = 0;
		m_aiStalemateTurns[eIndex] = 0;
		// MOD - END - RI - War fatigue
	}
	FAssert(AI_getWarSuccess(eIndex) >= 0);
}


void CvTeamAI::AI_changeWarSuccess(TeamTypes eIndex, int iChange)
{
	AI_setWarSuccess(eIndex, (AI_getWarSuccess(eIndex) + iChange));
	// MOD - START - RI - War fatigue
	if (iChange > 0)
	{
		m_aiRecentWarSuccess[eIndex] += iChange * 100;
	}
	// MOD - END - RI - War fatigue
}

// MOD - START - RI - War fatigue
int CvTeamAI::AI_getRecentWarSuccess(TeamTypes eIndex) const
{
	return m_aiRecentWarSuccess[eIndex];
}

int CvTeamAI::AI_getStalemateTurns(TeamTypes eIndex) const
{
	return m_aiStalemateTurns[eIndex];
}

// Called each turn we are at war with eTeam. Recent success fades by 1/(memory turns) per turn; the war
// counts as won by a side whose recent success reaches AI_WAR_FATIGUE_WIN_SUCCESS and AI_WAR_FATIGUE_WIN_RATIO
// percent of the other side's. Any such turn resets the stalemate, otherwise it grows by one.
void CvTeamAI::AI_doWarFatigue(TeamTypes eTeam)
{
	const int iSpeedPercent = GC.getGameSpeedInfo(GC.getGameINLINE().getGameSpeedType()).getVictoryDelayPercent();
	const int iMemory = std::max(1, GC.getCachedINT(GD_AI_WAR_FATIGUE_MEMORY_TURNS) * iSpeedPercent / 100);
	m_aiRecentWarSuccess[eTeam] -= m_aiRecentWarSuccess[eTeam] / iMemory;

	const int iOurs = m_aiRecentWarSuccess[eTeam];
	const int iTheirs = GET_TEAM(eTeam).AI_getRecentWarSuccess(getID());
	const bool bWeWin = AI_isWinningWar(eTeam);
	const bool bTheyWin = GET_TEAM(eTeam).AI_isWinningWar(getID());
	const int iOldStalemate = m_aiStalemateTurns[eTeam];
	if (bWeWin || bTheyWin)
	{
		m_aiStalemateTurns[eTeam] = 0;
	}
	else
	{
		m_aiStalemateTurns[eTeam]++;
	}
}

// True when our fading recent success against eTeam reaches AI_WAR_FATIGUE_WIN_SUCCESS and AI_WAR_FATIGUE_WIN_RATIO
// percent of theirs: the test that resets the stalemate, also used to stop War Restock once a war is being won.
bool CvTeamAI::AI_isWinningWar(TeamTypes eTeam) const
{
	const int iOurs = m_aiRecentWarSuccess[eTeam];
	const int iTheirs = GET_TEAM(eTeam).AI_getRecentWarSuccess(getID());
	return iOurs >= GC.getCachedINT(GD_AI_WAR_FATIGUE_WIN_SUCCESS) * 100 && 100 * iOurs >= GC.getCachedINT(GD_AI_WAR_FATIGUE_WIN_RATIO) * iTheirs;
}

// 0 for the first AI_WAR_FATIGUE_GRACE_TURNS of stalemate, rising to 100 over AI_WAR_FATIGUE_RAMP_TURNS more
// (both scaled by game speed).
int CvTeamAI::AI_warFatiguePercent(TeamTypes eTeam) const
{
	const int iSpeedPercent = GC.getGameSpeedInfo(GC.getGameINLINE().getGameSpeedType()).getVictoryDelayPercent();
	const int iGrace = GC.getCachedINT(GD_AI_WAR_FATIGUE_GRACE_TURNS) * iSpeedPercent / 100;
	const int iRamp = std::max(1, GC.getCachedINT(GD_AI_WAR_FATIGUE_RAMP_TURNS) * iSpeedPercent / 100);
	return range((m_aiStalemateTurns[eTeam] - iGrace) * 100 / iRamp, 0, 100);
}
// MOD - END - RI - War fatigue


int CvTeamAI::AI_getWarSuccessFromBattles(TeamTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_aiWarSuccessFromBattles[eIndex];
}


void CvTeamAI::AI_changeWarSuccessFromBattles(TeamTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	m_aiWarSuccessFromBattles[eIndex] += iChange;
	FAssert(m_aiWarSuccessFromBattles[eIndex] >= 0);
}


int CvTeamAI::AI_getWarSuccessFromCities(TeamTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_aiWarSuccessFromCities[eIndex];
}


void CvTeamAI::AI_changeWarSuccessFromCities(TeamTypes eIndex, int iChange)
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	m_aiWarSuccessFromCities[eIndex] += iChange;
	FAssert(m_aiWarSuccessFromCities[eIndex] >= 0);
}


int CvTeamAI::AI_getEnemyPeacetimeTradeValue(TeamTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_aiEnemyPeacetimeTradeValue[eIndex];
}


void CvTeamAI::AI_setEnemyPeacetimeTradeValue(TeamTypes eIndex, int iNewValue)
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	m_aiEnemyPeacetimeTradeValue[eIndex] = iNewValue;
	FAssert(AI_getEnemyPeacetimeTradeValue(eIndex) >= 0);
	// K-Mod. update attitude
	for (PlayerTypes i = (PlayerTypes)0; i < MAX_CIV_PLAYERS; i=(PlayerTypes)(i+1))
	{
		CvPlayerAI& kPlayer_i = GET_PLAYER(i);
		if (kPlayer_i.getTeam() == getID())
		{
			for (PlayerTypes j = (PlayerTypes)0; j < MAX_CIV_PLAYERS; j=(PlayerTypes)(j+1))
			{
				if (GET_PLAYER(j).getTeam() == eIndex)
				{
					kPlayer_i.AI_updateAttitudeCache(j);
				}
			}
		}
	}
	// K-Mod end
}


void CvTeamAI::AI_changeEnemyPeacetimeTradeValue(TeamTypes eIndex, int iChange)
{
	AI_setEnemyPeacetimeTradeValue(eIndex, (AI_getEnemyPeacetimeTradeValue(eIndex) + iChange));
}


int CvTeamAI::AI_getEnemyPeacetimeGrantValue(TeamTypes eIndex) const
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_aiEnemyPeacetimeGrantValue[eIndex];
}


void CvTeamAI::AI_setEnemyPeacetimeGrantValue(TeamTypes eIndex, int iNewValue)
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");
	m_aiEnemyPeacetimeGrantValue[eIndex] = iNewValue;
	FAssert(AI_getEnemyPeacetimeGrantValue(eIndex) >= 0);
	// K-Mod. update attitude
	for (PlayerTypes i = (PlayerTypes)0; i < MAX_CIV_PLAYERS; i=(PlayerTypes)(i+1))
	{
		CvPlayerAI& kPlayer_i = GET_PLAYER(i);
		if (kPlayer_i.getTeam() == getID())
		{
			for (PlayerTypes j = (PlayerTypes)0; j < MAX_CIV_PLAYERS; j=(PlayerTypes)(j+1))
			{
				if (GET_PLAYER(j).getTeam() == eIndex)
				{
					kPlayer_i.AI_updateAttitudeCache(j);
				}
			}
		}
	}
	// K-Mod end
}


// MOD - START - Border Statistics Cache
void CvTeamAI::AI_changeAdjacentLandPlots(TeamTypes eIndex, int iChange)
{
	AI_setAdjacentLandPlots(eIndex, (AI_getAdjacentLandPlots(eIndex) + iChange));
}


int CvTeamAI::AI_getAdjacentLandPlots(TeamTypes eIndex) const
{
	FASSERT_BOUNDS(0, MAX_TEAMS, eIndex, "CvTeamAI::AI_getAdjacentLandPlots");
	return m_aiAdjacentLandPlotsCache[eIndex];
}


void CvTeamAI::AI_setAdjacentLandPlots(TeamTypes eIndex, int iNewValue)
{
	FASSERT_BOUNDS(0, MAX_TEAMS, eIndex, "CvTeamAI::AI_setAdjacentLandPlots");
	m_aiAdjacentLandPlotsCache[eIndex] = iNewValue;
	FAssert(AI_getAdjacentLandPlots(eIndex) >= 0);
}
// MOD - END - Border Statistics Cache


void CvTeamAI::AI_changeEnemyPeacetimeGrantValue(TeamTypes eIndex, int iChange)
{
	AI_setEnemyPeacetimeGrantValue(eIndex, (AI_getEnemyPeacetimeGrantValue(eIndex) + iChange));
}


WarPlanTypes CvTeamAI::AI_getWarPlan(TeamTypes eIndex) const
{
	FAssert(eIndex >= 0);
	FAssert(eIndex < MAX_TEAMS);
	FAssert(eIndex != getID() || m_aeWarPlan[eIndex] == NO_WARPLAN);
	return m_aeWarPlan[eIndex];
}


bool CvTeamAI::AI_isChosenWar(TeamTypes eIndex) const
{
	switch (AI_getWarPlan(eIndex))
	{
	case WARPLAN_ATTACKED_RECENT:
	case WARPLAN_ATTACKED:
		return false;
		break;
	case WARPLAN_PREPARING_LIMITED:
	case WARPLAN_PREPARING_TOTAL:
	case WARPLAN_LIMITED:
	case WARPLAN_TOTAL:
	case WARPLAN_DOGPILE:
		return true;
		break;
	}

	return false;
}


bool CvTeamAI::AI_isSneakAttackPreparing(TeamTypes eIndex) const
{
	return ((AI_getWarPlan(eIndex) == WARPLAN_PREPARING_LIMITED) || (AI_getWarPlan(eIndex) == WARPLAN_PREPARING_TOTAL));
}


bool CvTeamAI::AI_isSneakAttackReady(TeamTypes eIndex) const
{
	//return (AI_isChosenWar(eIndex) && !(AI_isSneakAttackPreparing(eIndex)));
	return !isAtWar(eIndex) && AI_isChosenWar(eIndex) && !AI_isSneakAttackPreparing(eIndex); // K-Mod
}

// K-Mod
bool CvTeamAI::AI_isSneakAttackReady() const
{
	for (int i = 0; i < MAX_CIV_TEAMS; i++)
	{
		if (AI_isSneakAttackReady((TeamTypes)i))
			return true;
	}
	return false;
}
// K-Mod end

void CvTeamAI::AI_setWarPlan(TeamTypes eIndex, WarPlanTypes eNewValue, bool bWar)
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < MAX_TEAMS, "eIndex is expected to be within maximum bounds (invalid Index)");

	if (AI_getWarPlan(eIndex) != eNewValue)
	{
		if (bWar || !isAtWar(eIndex))
		{
			m_aeWarPlan[eIndex] = eNewValue;

			AI_setWarPlanStateCounter(eIndex, 0);

			AI_updateAreaStragies();

			// MOD - START - Cached Team Members (poyuzhe)
			for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
			{
				CvPlayerAI& kLoopPlayer = GET_PLAYER(*it);
				if (!kLoopPlayer.isHuman())
				{
					kLoopPlayer.AI_makeProductionDirty();
				}
			}
			// MOD - END - Cached Team Members (poyuzhe)
		}
	}
}

//if this number is over 0 the teams are "close"
//this may be expensive to run, kinda O(N^2)...
int CvTeamAI::AI_teamCloseness(TeamTypes eIndex, int iMaxDistance) const
{
	PROFILE_FUNC();
	
	if (iMaxDistance == -1)
	{
		iMaxDistance = DEFAULT_PLAYER_CLOSENESS;
	}
	
	FAssert(eIndex != getID());
	int iValue = 0;
	// MOD - START - Cached Team Members (poyuzhe)
	const CvTeamAI& kOtherTeam = GET_TEAM(eIndex);
	for (int iOurMember = 0; iOurMember < getNumLivingTeamMembers(); iOurMember++)
	{
		const CvPlayerAI& kOurPlayer = GET_PLAYER(getLivingTeamMember(iOurMember));

		for (int iTheirMember = 0; iTheirMember < kOtherTeam.getNumLivingTeamMembers(); iTheirMember++)
		{
			PlayerTypes eTheirPlayer = kOtherTeam.getLivingTeamMember(iTheirMember);
			iValue += kOurPlayer.AI_playerCloseness(eTheirPlayer, iMaxDistance);
		}
	}
	// MOD - END - Cached Team Members (poyuzhe)
	
	return iValue;	
}


void CvTeamAI::read(FDataStreamBase* pStream)
{
	CvTeam::read(pStream);

	uint uiFlag=0;
	pStream->Read(&uiFlag);	// flags for expansion

	pStream->Read(MAX_TEAMS, m_aiWarPlanStateCounter);
	pStream->Read(MAX_TEAMS, m_aiAtWarCounter);
	pStream->Read(MAX_TEAMS, m_aiAtPeaceCounter);
	pStream->Read(MAX_TEAMS, m_aiHasMetCounter);
	pStream->Read(MAX_TEAMS, m_aiOpenBordersCounter);
	pStream->Read(MAX_TEAMS, m_aiDefensivePactCounter);
	pStream->Read(MAX_TEAMS, m_aiShareWarCounter);
	pStream->Read(MAX_TEAMS, m_aiWarSuccess);
	pStream->Read(MAX_TEAMS, m_aiWarSuccessFromBattles);
	pStream->Read(MAX_TEAMS, m_aiWarSuccessFromCities);
	pStream->Read(MAX_TEAMS, m_aiEnemyPeacetimeTradeValue);
	pStream->Read(MAX_TEAMS, m_aiEnemyPeacetimeGrantValue);

	pStream->Read(MAX_TEAMS, (int*)m_aeWarPlan);
	pStream->Read((int*)&m_eWorstEnemy);

	// K-Mod
	m_aiStrengthMemory.resize(GC.getMapINLINE().numPlotsINLINE(), 0);
	FAssert(m_aiStrengthMemory.size() > 0);
	if (uiFlag >= 1)
	{
		pStream->Read(m_aiStrengthMemory.size(), &m_aiStrengthMemory[0]);
	}
	// K-Mod end

	// MOD - START - RI - Human Reputation
	pStream->Read(MAX_TEAMS, m_aiHumanReputation);
	// MOD - END - RI - Human Reputation
	// MOD - START - RI - War fatigue
	pStream->Read(MAX_TEAMS, m_aiRecentWarSuccess);
	pStream->Read(MAX_TEAMS, m_aiStalemateTurns);
	// MOD - END - RI - War fatigue
}


void CvTeamAI::write(FDataStreamBase* pStream)
{
	CvTeam::write(pStream);

	uint uiFlag=1; //
	pStream->Write(uiFlag);		// flag for expansion

	pStream->Write(MAX_TEAMS, m_aiWarPlanStateCounter);
	pStream->Write(MAX_TEAMS, m_aiAtWarCounter);
	pStream->Write(MAX_TEAMS, m_aiAtPeaceCounter);
	pStream->Write(MAX_TEAMS, m_aiHasMetCounter);
	pStream->Write(MAX_TEAMS, m_aiOpenBordersCounter);
	pStream->Write(MAX_TEAMS, m_aiDefensivePactCounter);
	pStream->Write(MAX_TEAMS, m_aiShareWarCounter);
	pStream->Write(MAX_TEAMS, m_aiWarSuccess);
	pStream->Write(MAX_TEAMS, m_aiWarSuccessFromBattles);
	pStream->Write(MAX_TEAMS, m_aiWarSuccessFromCities);
	pStream->Write(MAX_TEAMS, m_aiEnemyPeacetimeTradeValue);
	pStream->Write(MAX_TEAMS, m_aiEnemyPeacetimeGrantValue);

	pStream->Write(MAX_TEAMS, (int*)m_aeWarPlan);
	pStream->Write(m_eWorstEnemy);

	// K-Mod.
	FAssert(m_aiStrengthMemory.size() == GC.getMapINLINE().numPlotsINLINE());
	m_aiStrengthMemory.resize(GC.getMapINLINE().numPlotsINLINE()); // the consequences of the assert failing are really bad.
	FAssert(m_aiStrengthMemory.size() > 0);
	pStream->Write(m_aiStrengthMemory.size(), &m_aiStrengthMemory[0]); // uiFlag >= 1
	// K-Mod end

	// MOD - START - RI - Human Reputation
	pStream->Write(MAX_TEAMS, m_aiHumanReputation);
	// MOD - END - RI - Human Reputation
	// MOD - START - RI - War fatigue
	pStream->Write(MAX_TEAMS, m_aiRecentWarSuccess);
	pStream->Write(MAX_TEAMS, m_aiStalemateTurns);
	// MOD - END - RI - War fatigue
}

// K-Mod - AI tactical memory.
// The AI uses this to remember how strong the enemy defence is at particular plots.
// NOTE: AI_setStrengthMemory should not be used by human players - because it may cause OOS errors.
int CvTeamAI::AI_getStrengthMemory(int x, int y) const
{
	FAssert(m_aiStrengthMemory.size() == GC.getMapINLINE().numPlotsINLINE());
	return m_aiStrengthMemory[GC.getMapINLINE().plotNumINLINE(x, y)];
}

void CvTeamAI::AI_setStrengthMemory(int x, int y, int value)
{
	FAssert(m_aiStrengthMemory.size() == GC.getMapINLINE().numPlotsINLINE());
	m_aiStrengthMemory[GC.getMapINLINE().plotNumINLINE(x, y)] = value;
}

void CvTeamAI::AI_updateStrengthMemory()
{
	PROFILE_FUNC();

	if (!isAlive() || isHuman() || isMinorCiv() || isBarbarian())
		return;

	FAssert(m_aiStrengthMemory.size() == GC.getMapINLINE().numPlotsINLINE());
	for (int i = 0; i < GC.getMapINLINE().numPlotsINLINE(); i++)
	{
		if (m_aiStrengthMemory[i] == 0)
			continue;

		CvPlot* kLoopPlot = GC.getMapINLINE().plotByIndexINLINE(i);
		if (kLoopPlot->isVisible(getID(), false) && !kLoopPlot->isVisibleEnemyUnit(getLeaderID()))
			m_aiStrengthMemory[i] = 0;
		else
			m_aiStrengthMemory[i] = 96 * m_aiStrengthMemory[i] / 100; // reduce by 4%, rounding down. (arbitrary number)
	}
}
// K-Mod end

// Protected Functions...

int CvTeamAI::AI_noTechTradeThreshold() const
{
	int iRand;
	int iCount;

	iRand = 0;
	iCount = 0;

	// MOD - START - Cached Team Members (poyuzhe)
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		iRand += GC.getLeaderHeadInfo(GET_PLAYER(*it).getPersonalityType()).getNoTechTradeThreshold();
		iCount++;
	}
	// MOD - END - Cached Team Members (poyuzhe)

	if (iCount > 0)
	{
		iRand /= iCount;
	}

	return iRand;
}


int CvTeamAI::AI_techTradeKnownPercent() const
{
	int iRand;
	int iCount;

	iRand = 0;
	iCount = 0;

	// MOD - START - Cached Team Members (poyuzhe)
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		iRand += GC.getLeaderHeadInfo(GET_PLAYER(*it).getPersonalityType()).getTechTradeKnownPercent();
		iCount++;
	}
	// MOD - END - Cached Team Members (poyuzhe)

	if (iCount > 0)
	{
		iRand /= iCount;
	}

	return iRand;
}


int CvTeamAI::AI_maxWarRand() const
{
	int iRand;
	int iCount;

	iRand = 0;
	iCount = 0;

	// MOD - START - Cached Team Members (poyuzhe)
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		iRand += GC.getLeaderHeadInfo(GET_PLAYER(*it).getPersonalityType()).getMaxWarRand();
		iCount++;
	}
	// MOD - END - Cached Team Members (poyuzhe)

	if (iCount > 0)
	{
		iRand /= iCount;
	}

	return iRand;
}


// MOD - START - RI - War Tension
// Past the start point, tension makes the AI accept stronger targets. A higher ratio is the bolder one: the gates
// test targetPower < ourPower * ratio / 100. Multiplicative, so personalities keep their spread.
static int applyTensionToPowerRatio(int iRatio)
{
	const int iTension = GC.getGameINLINE().getWarTension();
	if (iTension <= 0)
		return iRatio;

	const int iMax = GC.getCachedINT(GD_WAR_TENSION_MAX);
	const int iStart = iMax * GC.getCachedINT(GD_WAR_TENSION_POWER_RATIO_START_PERCENT) / 100;
	if (iTension <= iStart || iMax <= iStart)
		return iRatio;

	return iRatio * (100 + GC.getCachedINT(GD_WAR_TENSION_POWER_RATIO_PERCENT) * (iTension - iStart) / (iMax - iStart)) / 100;
}
// MOD - END - RI - War Tension

int CvTeamAI::AI_maxWarNearbyPowerRatio() const
{
	int iRand;
	int iCount;

	iRand = 0;
	iCount = 0;

	// MOD - START - Cached Team Members (poyuzhe)
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		iRand += GC.getLeaderHeadInfo(GET_PLAYER(*it).getPersonalityType()).getMaxWarNearbyPowerRatio();
		iCount++;
	}
	// MOD - END - Cached Team Members (poyuzhe)

	if (iCount > 1)
	{
		iRand /= iCount;
	}

	return applyTensionToPowerRatio(iRand); // MOD - RI - War Tension
}


int CvTeamAI::AI_maxWarDistantPowerRatio() const
{
	int iRand;
	int iCount;

	iRand = 0;
	iCount = 0;

	// MOD - START - Cached Team Members (poyuzhe)
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		iRand += GC.getLeaderHeadInfo(GET_PLAYER(*it).getPersonalityType()).getMaxWarDistantPowerRatio();
		iCount++;
	}
	// MOD - END - Cached Team Members (poyuzhe)

	if (iCount > 1)
	{
		iRand /= iCount;
	}

	return applyTensionToPowerRatio(iRand); // MOD - RI - War Tension
}


int CvTeamAI::AI_maxWarMinAdjacentLandPercent() const
{
	int iRand;
	int iCount;

	iRand = 0;
	iCount = 0;

	// MOD - START - Cached Team Members (poyuzhe)
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		iRand += GC.getLeaderHeadInfo(GET_PLAYER(*it).getPersonalityType()).getMaxWarMinAdjacentLandPercent();
		iCount++;
	}
	// MOD - END - Cached Team Members (poyuzhe)

	if (iCount > 0)
	{
		iRand /= iCount;
	}

	return iRand;
}


int CvTeamAI::AI_limitedWarRand() const
{
	int iRand;
	int iCount;
	//int iI;

	iRand = 0;
	iCount = 0;

	// MOD - START - Cached Team Members (poyuzhe)
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		iRand += GC.getLeaderHeadInfo(GET_PLAYER(*it).getPersonalityType()).getLimitedWarRand();
		iCount++;
	}
	// MOD - END - Cached Team Members (poyuzhe)

	if (iCount > 0)
	{
		iRand /= iCount;
	}

	return iRand;
}


int CvTeamAI::AI_limitedWarPowerRatio() const
{
	int iRand;
	int iCount;
	//int iI;

	iRand = 0;
	iCount = 0;

	// MOD - START - Cached Team Members (poyuzhe)
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		iRand += GC.getLeaderHeadInfo(GET_PLAYER(*it).getPersonalityType()).getLimitedWarPowerRatio();
		iCount++;
	}
	// MOD - END - Cached Team Members (poyuzhe)

	if (iCount > 0)
	{
		iRand /= iCount;
	}

	return applyTensionToPowerRatio(iRand); // MOD - RI - War Tension
}


int CvTeamAI::AI_dogpileWarRand() const
{
	int iRand;
	int iCount;
	//int iI;

	iRand = 0;
	iCount = 0;

	// MOD - START - Cached Team Members (poyuzhe)
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		iRand += GC.getLeaderHeadInfo(GET_PLAYER(*it).getPersonalityType()).getDogpileWarRand();
		iCount++;
	}
	// MOD - END - Cached Team Members (poyuzhe)

	if (iCount > 0)
	{
		iRand /= iCount;
	}

	return iRand;
}


int CvTeamAI::AI_makePeaceRand() const
{
	int iRand;
	int iCount;
	//int iI;

	iRand = 0;
	iCount = 0;

	// MOD - START - Cached Team Members (poyuzhe)
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		iRand += GC.getLeaderHeadInfo(GET_PLAYER(*it).getPersonalityType()).getMakePeaceRand();
		iCount++;
	}
	// MOD - END - Cached Team Members (poyuzhe)

	if (iCount > 0)
	{
		iRand /= iCount;
	}

	return iRand;
}


int CvTeamAI::AI_noWarAttitudeProb(AttitudeTypes eAttitude) const
{
	int iProb;
	int iCount;

	iProb = 0;
	iCount = 0;

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      03/20/10                                jdog5000      */
/*                                                                                              */
/* War Strategy AI                                                                              */
/************************************************************************************************/
	int iVictoryStrategyAdjust = 0;

	// MOD - START - Cached Team Members
	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		const CvPlayerAI& kLoopPlayer = GET_PLAYER(*it);
	// MOD - END - Cached Team Members
		iProb += GC.getLeaderHeadInfo(kLoopPlayer.getPersonalityType()).getNoWarAttitudeProb(eAttitude);
		iCount++;

		// In final stages of miltaristic victory, AI may turn on its friends!
		if( kLoopPlayer.AI_isDoVictoryStrategy(AI_VICTORY_CONQUEST4) )
		{
			iVictoryStrategyAdjust += 30;
		}
		else if( kLoopPlayer.AI_isDoVictoryStrategy(AI_VICTORY_DOMINATION4) )
		{
			iVictoryStrategyAdjust += 20;
		}
	}

	if (iCount > 1)
	{
		iProb /= iCount;
		iVictoryStrategyAdjust /= iCount;
	}

	iProb = std::max( 0, iProb - iVictoryStrategyAdjust );
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/

	return iProb;
}


void CvTeamAI::AI_doCounter()
{
	int iI;

	for (iI = 0; iI < MAX_TEAMS; iI++)
	{
		if (GET_TEAM((TeamTypes)iI).isAlive())
		{
			if (iI != getID())
			{
				AI_changeWarPlanStateCounter(((TeamTypes)iI), 1);

				if (isAtWar((TeamTypes)iI))
				{
					AI_changeAtWarCounter(((TeamTypes)iI), 1);
					// MOD - START - RI - War fatigue
					AI_doWarFatigue((TeamTypes)iI);
					// MOD - END - RI - War fatigue
				}
				else
				{
					AI_changeAtPeaceCounter(((TeamTypes)iI), 1);
				}

				if (isHasMet((TeamTypes)iI))
				{
					AI_changeHasMetCounter(((TeamTypes)iI), 1);

					// MOD - START - RI - Human Reputation
					// Every turn a known human goes without starting a war or seizing a city earns a little trust
					// (aggression is subtracted as it happens, in AI_witnessHumanAggression).
					if (GET_TEAM((TeamTypes)iI).isHuman())
					{
						m_aiHumanReputation[iI] = std::min(AI_humanReputationTrustCap(), m_aiHumanReputation[iI] + 1);
					}
					// MOD - END - RI - Human Reputation
				}

				if (isOpenBorders((TeamTypes)iI))
				{
					AI_changeOpenBordersCounter(((TeamTypes)iI), 1);
				}

				if (isDefensivePact((TeamTypes)iI))
				{
					AI_changeDefensivePactCounter(((TeamTypes)iI), 1);
				}
				else
				{
					if (AI_getDefensivePactCounter((TeamTypes)iI) > 0)
					{
						AI_changeDefensivePactCounter(((TeamTypes)iI), -1);
					}
				}

				if (isHasMet((TeamTypes)iI))
				{
					if (AI_shareWar((TeamTypes)iI))
					{
						AI_changeShareWarCounter(((TeamTypes)iI), 1);
					}
				}
			}
		}
	}
}

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      03/26/10                                jdog5000      */
/*                                                                                              */
/* War Strategy AI                                                                              */
/************************************************************************************************/
// Block AI from declaring war on a distant vassal if it shares an area with the master
bool CvTeamAI::AI_isOkayVassalTarget( TeamTypes eTeam ) const
{
	/* if( GET_TEAM(eTeam).isAVassal() )
	{
		if( !(AI_hasCitiesInPrimaryArea(eTeam)) || AI_getAdjacentLandPlots(eTeam) == 0 )
		{
			for( int iI = 0; iI < MAX_CIV_TEAMS; iI++ )
			{
				if( GET_TEAM(eTeam).isVassal((TeamTypes)iI) )
				{
					if( AI_hasCitiesInPrimaryArea((TeamTypes)iI) && AI_getAdjacentLandPlots((TeamTypes)iI) > 0)
					{
						return false;
					}
				}
			}
		}
	}

	return true; */
	// K-Mod version. Same functionality (but without support for multiple masters)
	TeamTypes eMasterTeam = GET_TEAM(eTeam).getMasterTeam();
	if (eMasterTeam == eTeam)
		return true; // not a vassal.

	if ((!AI_hasCitiesInPrimaryArea(eTeam) || AI_getAdjacentLandPlots(eTeam) == 0) &&
		(AI_hasCitiesInPrimaryArea(eMasterTeam) && AI_getAdjacentLandPlots(eMasterTeam) > 0))
		return false;

	return true;
	// K-Mod end
}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/


/// \brief Make war decisions, mainly for starting or switching war plans.
///
///
// This function has been tweaked throughout by BBAI and K-Mod, some changes marked others not.
// (K-Mod has made several structural changes.)
void CvTeamAI::AI_doWar()
{
	PROFILE_FUNC();

	CvGame& kGame = GC.getGameINLINE(); // K-Mod

	/* FAssert(!isHuman());
	FAssert(!isBarbarian());
	FAssert(!isMinorCiv());

	if (isAVassal())
	{
		return;
	} */ // disabled by K-Mod. All civs still need to do some basic updates.

	// allow python to handle it
	if (GC.getUSE_AI_DO_WAR_CALLBACK()) // K-Mod. block unused python callbacks
	{
		CyArgsList argsList;
		argsList.add(getID());
		long lResult=0;
		gDLL->getPythonIFace()->callFunction(PYGameModule, "AI_doWar", argsList.makeFunctionArgs(), &lResult);
		if (lResult == 1)
		{
			return;
		}
	}

	int iEnemyPowerPercent = AI_getEnemyPowerPercent();


	// K-Mod note: This first section also used for vassals, and for human players.
	for (TeamTypes eLoopTeam = (TeamTypes)0; eLoopTeam < MAX_CIV_TEAMS; eLoopTeam=(TeamTypes)(eLoopTeam+1))
	{
		if (!GET_TEAM(eLoopTeam).isAlive())
			continue;
		if (!isHasMet(eLoopTeam))
			continue;
		if (AI_getWarPlan(eLoopTeam) == NO_WARPLAN)
			continue;

		int iTimeModifier = 100; // preperation time modifier
		int iAbandonTimeModifier = 100; // deadline for attack modifier
		iAbandonTimeModifier *= 50 + GC.getGameSpeedInfo(kGame.getGameSpeedType()).getTrainPercent();
		iAbandonTimeModifier /= 150;
		// (more adjustments to the time modifiers will come later)

		if (AI_getWarPlan(eLoopTeam) == WARPLAN_ATTACKED_RECENT)
		{
			FAssert(isAtWar(eLoopTeam));

			if (AI_getAtWarCounter(eLoopTeam) > ((GET_TEAM(eLoopTeam).AI_isLandTarget(getID())) ? 9 : 3))
			{
				if( gTeamLogLevel >= 1 )
				{
					logBBAI("      Team %d (%S) switching WARPLANS against team %d (%S) from ATTACKED_RECENT to ATTACKED with enemy power percent %d", getID(), GET_PLAYER(getLeaderID()).getCivilizationDescription(0), eLoopTeam, GET_PLAYER(GET_TEAM(eLoopTeam).getLeaderID()).getCivilizationDescription(0), iEnemyPowerPercent );
				}
				AI_setWarPlan(eLoopTeam, WARPLAN_ATTACKED);
			}
		}

		// K-Mod
		if (isHuman() || isAVassal())
		{
			CvTeamAI& kOurMaster = GET_TEAM(getMasterTeam());
			if (!isAtWar(eLoopTeam))
			{
				// MOD - START - RI - Autoplay War Plan Handover
				// No war plan type assert: after AI autoplay hands control back, the human team keeps whatever plans the AI
				// drew up (deliberately - the AI resumes them in the next autoplay run), not just the two K-Mod expects here
				// MOD - END - RI - Autoplay War Plan Handover
				if (isHuman() || kOurMaster.isHuman())
				{
					if (AI_getWarPlanStateCounter(eLoopTeam) > 20 * iAbandonTimeModifier / 100)
					{
						if (gTeamLogLevel >= 1)
						{
							logBBAI("      Team %d (%S) abandoning WARPLANS against team %d (%S) due to human / vassal timeout", getID(), GET_PLAYER(getLeaderID()).getCivilizationDescription(0), eLoopTeam, GET_PLAYER(GET_TEAM(eLoopTeam).getLeaderID()).getCivilizationDescription(0));
						}
						AI_setWarPlan(eLoopTeam, NO_WARPLAN);
					}
				}
				else
				{
					if (kOurMaster.AI_getWarPlan(eLoopTeam) == NO_WARPLAN)
					{
						if (gTeamLogLevel >= 1)
						{
							logBBAI("      Team %d (%S) abandoning WARPLANS against team %d (%S) due to AI master's warplan cancelation", getID(), GET_PLAYER(getLeaderID()).getCivilizationDescription(0), eLoopTeam, GET_PLAYER(GET_TEAM(eLoopTeam).getLeaderID()).getCivilizationDescription(0));
						}
						AI_setWarPlan(eLoopTeam, NO_WARPLAN);
					}
				}
			}

			continue; // Nothing else required for vassals and human players
		}
		// K-Mod

		if (!isAtWar(eLoopTeam)) // K-Mod. time / abandon modifiers are only relevant for war preparations. We don't need them if we are already at war.
		{
			int iThreshold = (80*AI_maxWarNearbyPowerRatio())/100;

			if( iEnemyPowerPercent < iThreshold )
			{
				iTimeModifier *= iEnemyPowerPercent;
				iTimeModifier /= iThreshold;
			}
			// K-Mod
			// intercontinental wars need more prep time
			if (!AI_hasCitiesInPrimaryArea(eLoopTeam))
			{
				iTimeModifier *= 5;
				iTimeModifier /= 4;
				iAbandonTimeModifier *= 5;
				iAbandonTimeModifier /= 4;
				// maybe in the future I'll count the number of local cities and the number of overseas cities
				// and use it to make a more appropriate modifier... but not now.
			}
			else
			{
				//with crush strategy, use just 2/3 of the prep time.
				int iCrushMembers = AI_countMembersWithStrategy(AI_STRATEGY_CRUSH);
				iTimeModifier *= 3 * (getNumMembers()-iCrushMembers) + 2 * iCrushMembers;
				iTimeModifier /= 3;
			}
			// K-Mod end

			iTimeModifier *= 50 + GC.getGameSpeedInfo(kGame.getGameSpeedType()).getTrainPercent();
			iTimeModifier /= 150;

			FAssert(iTimeModifier >= 0);

			// MOD - START - RI - War Launch Ownership
			// If they have outgrown us, a ready plan goes back to preparing, so posture, targeting and pathfinding all stop
			// treating the war as launchable at once. A total plan keeps its preparation time and can be ready again next
			// turn. A dogpile has no preparing stage and is dropped.
			if (AI_isSneakAttackReady(eLoopTeam) && !AI_isStrongEnoughToLaunch(eLoopTeam, true))
			{
				switch (AI_getWarPlan(eLoopTeam))
				{
				case WARPLAN_TOTAL:
					AI_setWarPlan(eLoopTeam, WARPLAN_PREPARING_TOTAL);
					AI_setWarPlanStateCounter(eLoopTeam, 10 * iTimeModifier / 100);
					break;
				case WARPLAN_LIMITED:
					AI_setWarPlan(eLoopTeam, WARPLAN_PREPARING_LIMITED);
					break;
				default:
					AI_setWarPlan(eLoopTeam, NO_WARPLAN);
					break;
				}
				continue;
			}
			// MOD - END - RI - War Launch Ownership
		}

		bool bEnemyVictoryLevel4 = GET_TEAM(eLoopTeam).AI_isAnyMemberDoVictoryStrategyLevel4();


		if (AI_getWarPlan(eLoopTeam) == WARPLAN_PREPARING_LIMITED)
		{
			FAssert(canEventuallyDeclareWar(eLoopTeam));

			if (AI_getWarPlanStateCounter(eLoopTeam) > ((5 * iTimeModifier) / (bEnemyVictoryLevel4 ? 400 : 100)))
			{
				// MOD - START - RI - Colonial Prey
				// A colonial war of conquest against natives we have already settled beside is not re-judged
				// by AI_startWarVal. That function prices a war against a rival - spoils against commitment
				// and diplomatic fallout - and it is the same valuation that never picks these civs to begin
				// with, so letting it re-decide here would routinely bin a plan the colonial strategy has
				// deliberately adopted, silently, after the preparation was already paid for. The decision
				// belongs to AI_isColonialPreyTarget, and its precondition (a colony of ours on their
				// landmass) is a far better test of whether this war makes sense than a value comparison
				// calibrated for continental rivals.
				
				bool bColonialPrey = AI_isColonialPreyTarget(eLoopTeam);
				int iStartWarVal = AI_startWarVal(eLoopTeam, WARPLAN_LIMITED);


				// MOD - START - RI - War Launch Ownership
				const bool bStrongEnough = AI_isStrongEnoughToLaunch(eLoopTeam, false);
				if (bStrongEnough && (iStartWarVal > 0 || bColonialPrey)) // K-Mod. Last chance to change our mind if circumstances have changed
				// MOD - END - RI - War Launch Ownership
				// MOD - END - RI - Colonial Prey
				{
					if( gTeamLogLevel >= 1 )
					{
						logBBAI("      Team %d (%S) switching WARPLANS against team %d (%S) from PREPARING_LIMITED to LIMITED after %d turns with enemy power percent %d", getID(), GET_PLAYER(getLeaderID()).getCivilizationDescription(0), eLoopTeam, GET_PLAYER(GET_TEAM(eLoopTeam).getLeaderID()).getCivilizationDescription(0), AI_getWarPlanStateCounter(eLoopTeam), iEnemyPowerPercent );
					}
					AI_setWarPlan(eLoopTeam, WARPLAN_LIMITED);
				}
				// K-Mod
				else if (!bColonialPrey) // MOD - RI - War Launch Ownership: a colonial plan we are too weak for stays in preparation
				{
					if (gTeamLogLevel >= 1)
					{
						logBBAI("      Team %d (%S) abandoning WARPLAN_LIMITED against team %d (%S) after %d turns with enemy power percent %d", getID(), GET_PLAYER(getLeaderID()).getCivilizationDescription(0), eLoopTeam, GET_PLAYER(GET_TEAM(eLoopTeam).getLeaderID()).getCivilizationDescription(0), AI_getWarPlanStateCounter(eLoopTeam), iEnemyPowerPercent );
					}
					AI_setWarPlan(eLoopTeam, NO_WARPLAN);
				}
				// K-Mod end
			}
		}
		else if (AI_getWarPlan(eLoopTeam) == WARPLAN_LIMITED || AI_getWarPlan(eLoopTeam) == WARPLAN_DOGPILE)
		{
			if( !isAtWar(eLoopTeam) )
			{
				FAssert(canEventuallyDeclareWar(eLoopTeam));

				bool bActive = false;
				for( int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; iPlayer++ )
				{
					if( GET_PLAYER((PlayerTypes)iPlayer).getTeam() == getID() )
					{
						if( GET_PLAYER((PlayerTypes)iPlayer).AI_enemyTargetMissions(eLoopTeam) > 0 )
						{
							bActive = true;
							break;
						}
					}
				}

				if( !bActive )
				{
					if (AI_getWarPlanStateCounter(eLoopTeam) > ((15 * iAbandonTimeModifier) / (100)))
					{
						// MOD - START - RI - Colonial Prey
						// A colonial war against natives is not abandoned for inactivity. This timer exists
						// to stop an AI holding a war plan it has plainly lost interest in, and it measures
						// interest by whether units currently have missions against the target. A colonial
						// campaign fails that test for entirely innocent reasons - troops still being raised,
						// or aboard ship - and the plan being binned mid-build is silent, so the expedition
						// would simply never sail and nothing would say why. Deliberately unbounded: a
						// dormant plan against a tribe we cannot reach costs nothing (it never becomes a war,
						// which needs AI_considerDOW and a stack that actually arrives), and holding plans
						// against several tribes is what lets a fleet declare on whichever one it reaches.
						if (!AI_isColonialPreyTarget(eLoopTeam))
						{
						// MOD - END - RI - Colonial Prey
						if( gTeamLogLevel >= 1 )
						{
							logBBAI("      Team %d (%S) abandoning WARPLAN_LIMITED or WARPLAN_DOGPILE against team %d (%S) after %d turns with enemy power percent %d", getID(), GET_PLAYER(getLeaderID()).getCivilizationDescription(0), eLoopTeam, GET_PLAYER(GET_TEAM(eLoopTeam).getLeaderID()).getCivilizationDescription(0), AI_getWarPlanStateCounter(eLoopTeam), iEnemyPowerPercent );
						}
						AI_setWarPlan(eLoopTeam, NO_WARPLAN);
						// MOD - RI - Colonial Prey
						}
					}
				}

				if( AI_getWarPlan(eLoopTeam) == WARPLAN_DOGPILE )
				{
					if( GET_TEAM(eLoopTeam).getAtWarCount(true) == 0 )
					{
						if( gTeamLogLevel >= 1 )
						{
							logBBAI("      Team %d (%S) abandoning WARPLAN_DOGPILE against team %d (%S) after %d turns because enemy has no war with enemy power percent %d", getID(), GET_PLAYER(getLeaderID()).getCivilizationDescription(0), eLoopTeam, GET_PLAYER(GET_TEAM(eLoopTeam).getLeaderID()).getCivilizationDescription(0), AI_getWarPlanStateCounter(eLoopTeam), iEnemyPowerPercent );
						}
						AI_setWarPlan(eLoopTeam, NO_WARPLAN);
					}
				}
			}
		}
		else if (AI_getWarPlan(eLoopTeam) == WARPLAN_PREPARING_TOTAL)
		{
			FAssert(canEventuallyDeclareWar(eLoopTeam));

			if (AI_getWarPlanStateCounter(eLoopTeam) > ((10 * iTimeModifier) / (bEnemyVictoryLevel4 ? 400 : 100)))
			{
				bool bAreaValid = false;
				bool bShareValid = false;
				// MOD - START - RI - Scaled War Muster
				bool bAnyDefensive = false;
				const bool bMusterReady = AI_isWarMusterMet(eLoopTeam); // MOD - RI - War Launch Ownership
				// MOD - END - RI - Scaled War Muster

				int iLoop;
				for(CvArea* pLoopArea = GC.getMapINLINE().firstArea(&iLoop); pLoopArea != NULL; pLoopArea = GC.getMapINLINE().nextArea(&iLoop))
				{
					if (AI_isPrimaryArea(pLoopArea))
					{
						if (GET_TEAM(eLoopTeam).countNumCitiesByArea(pLoopArea) > 0)
						{
							bShareValid = true;

							AreaAITypes eAreaAI = AI_calculateAreaAIType(pLoopArea, true);

							/* BBAI code
							if ( eAreaAI == AREAAI_DEFENSIVE)
							{
								bAreaValid = false;
							}
							else if( eAreaAI == AREAAI_OFFENSIVE )
							{
								bAreaValid = true;
							} */
							// K-Mod. Doing it that way means the order the areas are checked is somehow important...
							if (eAreaAI == AREAAI_OFFENSIVE)
							{
								bAreaValid = true; // require at least one offense area
							}
							else if (eAreaAI == AREAAI_DEFENSIVE)
							{
								bAreaValid = false;
								bAnyDefensive = true; // MOD - RI - Scaled War Muster
								break; // false if there are _any_ defence areas
							}
							// K-Mod end
						}
					}
				}


				// MOD - RI - bloc/runaway total wars mature on value alone. The area/enemyPowerPercent gate is
				// unsatisfiable in a militarised late game (enemyPowerPercent measured 400-530 >> 135, shared
				// areas read DEFENSIVE), so it held every bloc total-war forever (633 HOLD / 2 MATURE). For a
				// war we deliberately routed to total against a bloc/runaway, AI_startWarVal(TOTAL)>0 - which
				// already weighs our whole bloc via the symmetric commitment fix - is the real check; the
				// "surroundings" are just the bloc we chose to fight. Ordinary total wars keep the full gate.
				// MOD - START - RI - War economy: value kept in a variable for logging (still only computed past the gate)
				// MOD - START - RI - Scaled War Muster
				// A met muster stands in for the OFFENSIVE area posture. AI_calculateAreaAIType(bPreparingTotal)
				// docks our strength 20% while preparing, so a shared area tends to read MASSING even at 3-4x
				// power: Run 13 cancelled 17 of 22 prepared total wars here, 9 of them with the muster already
				// built (America 38/38 attackers at 3.7x power). Having counted the target's defenders and built
				// the stack is the stronger readiness test. Never while any primary area is DEFENSIVE, and the
				// enemy power ceiling and AI_startWarVal > 0 still apply.
				const bool bMusterGate = bMusterReady && !bAnyDefensive && iEnemyPowerPercent < 135;
				bool bMatureGate = (AI_isBlocWarTarget(eLoopTeam) || (bAreaValid && iEnemyPowerPercent < 135) || bMusterGate || (!bShareValid && iEnemyPowerPercent < 110) || GET_TEAM(eLoopTeam).AI_getLowestVictoryCountdown() >= 0);
				// MOD - END - RI - Scaled War Muster
				// MOD - START - RI - War Launch Ownership
				// The wait for the army belongs here, while everything still treats the war as being prepared; it used to be
				// refused at the border by AI_considerDOW after the plan was already ready. It ends when the muster is met or
				// at the plan's own deadline, where we go with what we have or call it off. Overseas wars and races against an
				// enemy victory don't wait.
				const bool bDeadline = AI_getWarPlanStateCounter(eLoopTeam) > ((20 * iAbandonTimeModifier) / 100);
				const bool bUrgent = bEnemyVictoryLevel4 || GET_TEAM(eLoopTeam).AI_getLowestVictoryCountdown() >= 0;
				const bool bAwaitMuster = bShareValid && !bMusterReady && !bDeadline && !bUrgent;
				bMatureGate = bMatureGate && !bAwaitMuster && AI_isStrongEnoughToLaunch(eLoopTeam, false);
				// MOD - END - RI - War Launch Ownership
				int iStartWarVal = bMatureGate ? AI_startWarVal(eLoopTeam, WARPLAN_TOTAL) : 0;
				if (bMatureGate && iStartWarVal > 0) // K-Mod. Last chance to change our mind if circumstances have changed
				// MOD - END - RI - War economy
				{
					if( gTeamLogLevel >= 1 )
					{
						logBBAI("      Team %d (%S) switching WARPLANS against team %d (%S) from PREPARING_TOTAL to TOTAL after %d turns with enemy power percent %d", getID(), GET_PLAYER(getLeaderID()).getCivilizationDescription(0), eLoopTeam, GET_PLAYER(GET_TEAM(eLoopTeam).getLeaderID()).getCivilizationDescription(0), AI_getWarPlanStateCounter(eLoopTeam), iEnemyPowerPercent );
					}
					AI_setWarPlan(eLoopTeam, WARPLAN_TOTAL);
				}
				else if (bDeadline) // MOD - RI - War Launch Ownership
				{
					if( gTeamLogLevel >= 1 )
					{
						logBBAI("      Team %d (%S) abandoning WARPLAN_TOTAL_PREPARING against team %d (%S) after %d turns with enemy power percent %d", getID(), GET_PLAYER(getLeaderID()).getCivilizationDescription(0), eLoopTeam, GET_PLAYER(GET_TEAM(eLoopTeam).getLeaderID()).getCivilizationDescription(0), AI_getWarPlanStateCounter(eLoopTeam), iEnemyPowerPercent );
					}
					AI_setWarPlan(eLoopTeam, NO_WARPLAN);
				}
			}
		}
		else if (AI_getWarPlan(eLoopTeam) == WARPLAN_TOTAL)
		{
			if( !isAtWar(eLoopTeam) )
			{
				FAssert(canEventuallyDeclareWar(eLoopTeam));

				bool bActive = false;
				for( int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; iPlayer++ )
				{
					if( GET_PLAYER((PlayerTypes)iPlayer).getTeam() == getID() )
					{
						if( GET_PLAYER((PlayerTypes)iPlayer).AI_enemyTargetMissions(eLoopTeam) > 0 )
						{
							bActive = true;
							break;
						}
					}
				}

				if( !bActive )
				{
					if (AI_getWarPlanStateCounter(eLoopTeam) > ((25 * iAbandonTimeModifier) / (100)))
					{
						if( gTeamLogLevel >= 1 )
						{
							logBBAI("      Team %d (%S) abandoning WARPLAN_TOTAL against team %d (%S) after %d turns with enemy power percent %d", getID(), GET_PLAYER(getLeaderID()).getCivilizationDescription(0), eLoopTeam, GET_PLAYER(GET_TEAM(eLoopTeam).getLeaderID()).getCivilizationDescription(0), AI_getWarPlanStateCounter(eLoopTeam), iEnemyPowerPercent );
						}
						AI_setWarPlan(eLoopTeam, NO_WARPLAN);
					}
				}
			}
		}
	}

	// K-Mod. This is the end of the basics updates.
	// The rest of the stuff is related to making peace deals, and planning future wars.
	if (isHuman() || isBarbarian() || isMinorCiv() || isAVassal())
		return;
	// K-Mod end

	for (PlayerTypes i = (PlayerTypes)0; i < MAX_CIV_PLAYERS; i=(PlayerTypes)(i+1))
	{
		CvPlayerAI& kLoopPlayer = GET_PLAYER(i);

		if (kLoopPlayer.isAlive())
		{
			if (kLoopPlayer.getTeam() == getID())
			{
				kLoopPlayer.AI_doPeace();
			}
		}
	}
	
	int iNumMembers = getNumMembers();
	/* original bts code
	int iHighUnitSpendingPercent = 0;
	int iLowUnitSpendingPercent = 0;
	
	for (iI = 0; iI < MAX_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).isAlive())
		{
			if (GET_PLAYER((PlayerTypes)iI).getTeam() == getID())
			{
				int iUnitSpendingPercent = (GET_PLAYER((PlayerTypes)iI).calculateUnitCost() * 100) / std::max(1, GET_PLAYER((PlayerTypes)iI).calculatePreInflatedCosts());
				iHighUnitSpendingPercent += (std::max(0, iUnitSpendingPercent - 7) / 2);
				iLowUnitSpendingPercent += iUnitSpendingPercent;
			}
		}
	}
	
	iHighUnitSpendingPercent /= iNumMembers;
	iLowUnitSpendingPercent /= iNumMembers; */ // K-Mod, this simply wasn't being used anywhere.

	// K-Mod. Gather some data...
	bool bAtWar = false;
	bool bTotalWarPlan = false;
	bool bAnyWarPlan = false;
	bool bLocalWarPlan = false;
	for (TeamTypes eLoopTeam = (TeamTypes)0; eLoopTeam < MAX_CIV_TEAMS; eLoopTeam=(TeamTypes)(eLoopTeam+1))
	{
		if (GET_TEAM(eLoopTeam).isAlive() && !GET_TEAM(eLoopTeam).isMinorCiv())
		{
			bAtWar = bAtWar || isAtWar(eLoopTeam);

			switch (AI_getWarPlan(eLoopTeam))
			{
			case NO_WARPLAN:
				break;
			case WARPLAN_PREPARING_TOTAL:
			case WARPLAN_TOTAL:
				bTotalWarPlan = true;
			default: // all other warplans
				bLocalWarPlan = bLocalWarPlan || AI_isLandTarget(eLoopTeam);
				bAnyWarPlan = true;
				break;
			}
		}
	}
	// K-Mod end

	// if at war, check for making peace
	// Note: this section relates to automatic peace deals for inactive wars.
	if (bAtWar && kGame.getSorenRandNum(AI_makePeaceRand(), "AI Make Peace") == 0)
	{
		for (TeamTypes eLoopTeam = (TeamTypes)0; eLoopTeam < MAX_CIV_TEAMS; eLoopTeam=(TeamTypes)(eLoopTeam+1))
		{
			if (!GET_TEAM(eLoopTeam).isAlive())
				continue;
			if (eLoopTeam == getID())
				continue;
			if (GET_TEAM(eLoopTeam).isHuman())
				continue;

			if (!isAtWar(eLoopTeam))
				continue;
			if (!AI_isChosenWar(eLoopTeam))
				continue;
			if (!canContact(eLoopTeam, true))
				continue;

			FAssert(!(GET_TEAM(eLoopTeam).isMinorCiv()));

			if( AI_getAtWarCounter(eLoopTeam) > std::max(10, (14 * GC.getGameSpeedInfo(kGame.getGameSpeedType()).getVictoryDelayPercent())/100) )
			{
				// If nothing is happening in war
				if( AI_getWarSuccess(eLoopTeam) + GET_TEAM(eLoopTeam).AI_getWarSuccess(getID()) < 2*GC.getCachedINT(GD_WAR_SUCCESS_ATTACKING) )
				{
					if( (kGame.getSorenRandNum(8, "AI Make Peace 1") == 0) )
					{
						bool bValid = true;

						for (PlayerTypes i = (PlayerTypes)0; i < MAX_CIV_PLAYERS; i=(PlayerTypes)(i+1))
						{
							CvPlayerAI& kLoopPlayer = GET_PLAYER(i);
							if (kLoopPlayer.getTeam() == getID())
							{
								if( kLoopPlayer.AI_enemyTargetMissions(eLoopTeam) > 0 )
								{
									bValid = false;
									break;
								}
							}

							if (kLoopPlayer.getTeam() == eLoopTeam)
							{
								//MissionAITypes eMissionAI = MISSIONAI_ASSAULT;
								if (kLoopPlayer.AI_enemyTargetMissions(getID()) > 0)
								{
									bValid = false;
									break;
								}
							}
						}

						if( bValid )
						{
							makePeace(eLoopTeam);

							if( gTeamLogLevel >= 1 )
							{
								logBBAI("  Team %d (%S) making peace due to time and no fighting", getID(), GET_PLAYER(getLeaderID()).getCivilizationDescription(0) );
							}

							continue;
						}
					}
				}

				// Fought to a long draw
				if (AI_getAtWarCounter(eLoopTeam) > ((((AI_getWarPlan(eLoopTeam) == WARPLAN_TOTAL) ? 40 : 30) * GC.getGameSpeedInfo(kGame.getGameSpeedType()).getVictoryDelayPercent())/100) )
				{
					int iOurValue = AI_endWarVal(eLoopTeam);
					int iTheirValue = GET_TEAM(eLoopTeam).AI_endWarVal(getID());
					if ((iOurValue > (iTheirValue / 2)) && (iTheirValue > (iOurValue / 2)))
					{
						if( gTeamLogLevel >= 1 )
						{
							logBBAI("  Team %d (%S) making peace due to time and endWarVal %d vs their %d", getID(), GET_PLAYER(getLeaderID()).getCivilizationDescription(0) , iOurValue, iTheirValue );
						}
						makePeace(eLoopTeam);
						continue;
					}
				}

				// All alone in what we thought was a dogpile
				if (AI_getWarPlan(eLoopTeam) == WARPLAN_DOGPILE)
				{
					if (GET_TEAM(eLoopTeam).getAtWarCount(true) == 1)
					{
						int iOurValue = AI_endWarVal(eLoopTeam);
						int iTheirValue = GET_TEAM(eLoopTeam).AI_endWarVal(getID());
						if ((iTheirValue > (iOurValue / 2)))
						{
							if( gTeamLogLevel >= 1 )
							{
								logBBAI("  Team %d (%S) making peace due to being only dog-piler left", getID(), GET_PLAYER(getLeaderID()).getCivilizationDescription(0) );
							}
							makePeace(eLoopTeam);
							continue;
						}
					}
				}
			}
		}
	}

	// if no war plans, consider starting one!

	//if (getAnyWarPlanCount(true) == 0 || iEnemyPowerPercent < 45)
	// K-Mod. Some more nuance to the conditions for considering war
	// First condition: only consider a new war if there are no current wars that need more attention. (local total war, or a war we aren't winning)
	bool bAggressive = kGame.isOption(GAMEOPTION_AGGRESSIVE_AI);	
	bool bConsiderWar = !bAnyWarPlan || (iEnemyPowerPercent < 45 && !(bLocalWarPlan && bTotalWarPlan) && AI_getWarSuccessRating() > (bTotalWarPlan ? 40 : 15));
	// Second condition: don't consider war very early in the game. It would be unfair on human players to rush them with our extra starting units and techs!
	bConsiderWar = bConsiderWar &&
		(bAggressive ||
		 kGame.getElapsedGameTurns() >= GC.getGameSpeedInfo(kGame.getGameSpeedType()).getBarbPercent() * 30 / 100 ||
		 kGame.getNumCivCities() > GC.getWorldInfo(GC.getMapINLINE().getWorldSize()).getTargetNumCities() * kGame.countCivPlayersAlive()/2);
	// (Perhaps the no-war turn threshold should depend on the game difficulty level; but I don't think it would make much difference.)

	// MOD - START - RI - Island Foothold AI
	// A team pivoting to colonization does not open new fronts. The whole point of the strategy is to
	// spend a closing window on claiming unclaimed land, and a fresh war would eat exactly the shipping,
	// settlers and troops that the colonial push depends on. This withholds only NEW war plans and the
	// preparation for them - wars already under way are handled further up and run their course
	// untouched, and the strategy cannot be adopted while at war in the first place.
	
	if (bConsiderWar)
	{
		for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
		{
			if (GET_PLAYER(*it).AI_isDoStrategy(AI_STRATEGY_COLONIAL))
			{
				if (gTeamLogLevel >= 1)
				{
					logBBAI("      Team %d (%S) not considering new wars: colonial push under way", getID(), GET_PLAYER(getLeaderID()).getCivilizationDescription(0));
				}
				bConsiderWar = false;
				break;
			}
		}
	}
	// MOD - END - RI - Island Foothold AI

	// MOD - START - RI - Barbarian Prey First
	// Barbarian cities on our doorstep that we can simply walk in and take come before any new war on a
	// civ. They cost no diplomacy and risk no counter-attack, and a civ war on this landmass would bury
	// them: the war's posture replaces barbarian MASSING, and once it turns OFFENSIVE or DEFENSIVE
	// AI_attackCityMove stops hunting barbarians altogether. So while there is easy barbarian prey, no new
	// war plan is rolled. Wars under way, wars on us and the colonial-prey plans below are untouched.
	int iBarbPreyNearby = 0;
	int iBarbPreyRatio = -1;
	bool bBarbPreyFort = false;
	bool bBarbPreyEasy = false;
	if (bConsiderWar)
	{
		AI_getBarbNeighbourPrey(iBarbPreyNearby, iBarbPreyRatio, bBarbPreyFort, bBarbPreyEasy);
		if (bBarbPreyEasy)
		{
			bConsiderWar = false;
		}
	}
	// MOD - END - RI - Barbarian Prey First


	// MOD - START - RI - Colonial Prey
	// The one war a colonial power SHOULD be starting, and the reason the suppression above can stay as
	// blunt as it is. Deliberately NOT routed through the war lottery below: that machinery weighs
	// proximity, attitude, relative power and diplomatic fallout to decide whether a war is worth having,
	// and by those measures a scattering of tiny, distant, harmless native civs never wins - which is
	// precisely why the New World sat untouched. Here the reasoning runs the other way about. The landmass
	// is the prize and the natives merely hold it; the decision to go and take it has already been made by
	// the colonial strategy. So this is deterministic rather than a roll.
	//
	// Preparations, not a declaration: we have a colony on their shore and now we start building the army
	// that will march on them. The stock preparation timer then converts this into a real war (see the
	// PREPARING_LIMITED handling earlier in this function), which is also where the actual declaration
	// becomes possible - AI_considerDOW tests AI_isSneakAttackReady, and that is false while preparing.
	//
	// One new plan per turn. That PACES adoption without capping how many are held, so a colonial civ
	// gradually ends up planning war on most tribes it has met.
	
	int iPreyCommitments = 0;
	for (int iT = 0; iT < MAX_CIV_TEAMS; iT++)
	{
		TeamTypes ePreyLoop = (TeamTypes)iT;
		if (ePreyLoop == getID() || !GET_TEAM(ePreyLoop).isAlive() || !AI_isColonialPreyTeam(ePreyLoop))
		{
			continue;
		}

		if (isAtWar(ePreyLoop) || AI_getWarPlan(ePreyLoop) != NO_WARPLAN)
		{
			iPreyCommitments++;
		}
	}

	for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
	{
		if (!GET_PLAYER(*it).AI_isDoStrategy(AI_STRATEGY_COLONIAL))
		{
			continue;
		}

		TeamTypes eBestPrey = NO_TEAM;
		int iBestPriority = 0;

		for (int iT = 0; iT < MAX_CIV_TEAMS; iT++)
		{
			TeamTypes eLoopTeam = (TeamTypes)iT;
			if (eLoopTeam == getID() || !GET_TEAM(eLoopTeam).isAlive())
			{
				continue;
			}

			bool bPreyTeam = AI_isColonialPreyTeam(eLoopTeam);
			if (!bPreyTeam)
			{
				continue;
			}

			bool bAlreadyEngaged = (isAtWar(eLoopTeam) || AI_getWarPlan(eLoopTeam) != NO_WARPLAN);
			bool bMet = isHasMet(eLoopTeam);
			bool bCanDeclare = canDeclareWar(eLoopTeam);
			ColonialPreyRoute eRoute = AI_colonialPreyRoute(eLoopTeam);
			int iPriority = (!bAlreadyEngaged && bMet && bCanDeclare) ? AI_colonialPreyPriority(eLoopTeam) : -1;


			if (iPriority > iBestPriority)
			{
				iBestPriority = iPriority;
				eBestPrey = eLoopTeam;
			}
		}

		if (eBestPrey != NO_TEAM)
		{
			AI_setWarPlan(eBestPrey, WARPLAN_PREPARING_LIMITED);


			break;
		}
	}
	// MOD - END - RI - Colonial Prey

	if (bConsiderWar)
	// K-mod end
	{
		int iFinancialTroubleCount = 0;
		int iDaggerCount = 0;
		int iGetBetterUnitsCount = 0;
		// MOD - START - Cached Team Members
		for (PlayerIterator it = m_aeLivingTeamMembers.begin(); it != m_aeLivingTeamMembers.end(); ++it)
		{
			const CvPlayerAI& kLoopPlayer = GET_PLAYER(*it);
		// MOD - END - Cached Team Members
			if ( kLoopPlayer.AI_isDoStrategy(AI_STRATEGY_DAGGER)
				|| kLoopPlayer.AI_isDoVictoryStrategy(AI_VICTORY_CONQUEST3)
				|| kLoopPlayer.AI_isDoVictoryStrategy(AI_VICTORY_DOMINATION4) )
			{
				iDaggerCount++;
				bAggressive = true;
			}

			if (kLoopPlayer.AI_isDoStrategy(AI_STRATEGY_GET_BETTER_UNITS))
			{
				iGetBetterUnitsCount++;
			}
					
			if (kLoopPlayer.AI_isFinancialTrouble())
			{
				iFinancialTroubleCount++;
			}
		}

	    // if random in this range is 0, we go to war of this type (so lower numbers are higher probablity)
		// average of everyone on our team
		int iTotalWarRand;
	    int iLimitedWarRand;
	    int iDogpileWarRand;
		AI_getWarRands( iTotalWarRand, iLimitedWarRand, iDogpileWarRand );

		int iTotalWarThreshold;
		int iLimitedWarThreshold;
		int iDogpileWarThreshold;
		AI_getWarThresholds( iTotalWarThreshold, iLimitedWarThreshold, iDogpileWarThreshold );
				
		// we oppose war if half the non-dagger teammates in financial trouble
		bool bFinancesOpposeWar = false;
		if ((iFinancialTroubleCount - iDaggerCount) >= std::max(1, getNumMembers() / 2 ))
		{
			// this can be overridden by by the pro-war booleans
			bFinancesOpposeWar = true;
		}

		// if agressive, we may start a war to get money
		bool bFinancesProTotalWar = false;
		bool bFinancesProLimitedWar = false;
		bool bFinancesProDogpileWar = false;
		// MOD - START - RI - War economy
		// Removed: no war, however successful, is profitable in the short run, so financial trouble is a reason
		// to avoid war (bFinancesOpposeWar above, and the economy gate in AI_startWarVal), never to seek one.
		// The flags stay false, so financial trouble no longer overrides bFinancesOpposeWar or raises the war rolls.
		/*
		if (iFinancialTroubleCount > 0)
		{
			// do we like all out wars?
			if (iDaggerCount > 0 || iTotalWarRand < 100)
			{
				bFinancesProTotalWar = true;
			}

			// do we like limited wars?
			if (iLimitedWarRand < 100)
			{
				bFinancesProLimitedWar = true;
			}
			
			// do we like dogpile wars?
			if (iDogpileWarRand < 100)
			{
				bFinancesProDogpileWar = true;
			}
		}
		*/
		// MOD - END - RI - War economy
		bool bFinancialProWar = (bFinancesProTotalWar || bFinancesProLimitedWar || bFinancesProDogpileWar);
		
		// overall war check (quite frequently true)
		bool bMakeWarChecks = false;
		if ((iGetBetterUnitsCount - iDaggerCount) * 3 < iNumMembers * 2)
		{
			if (bFinancialProWar || !bFinancesOpposeWar)
			{
				// random overall war chance (at noble+ difficulties this is 100%)
				if (kGame.getSorenRandNum(100, "AI Declare War 1") < GC.getHandicapInfo(kGame.getHandicapType()).getAIDeclareWarProb())
				{
					bMakeWarChecks = true;
				}
			}
		}
		
		if (bMakeWarChecks)
		{
			int iOurPower = getPower(true);

			// MOD - START - RI - Offensive-alliance symmetric power gate
			// RI runs BBAI_DEFENSIVE_PACT_BEHAVIOR=2, which turns defensive pacts into
			// alliances: our pact partners join our declared wars (CvTeam::declareWar,
			// the "For alliance option" branch). Every power gate below weighs the
			// target's power bloc-wide via getDefensivePower(), so weigh our own alliance
			// bloc against it too - otherwise a lone team can never clear the gate against
			// any allied defender, and a map webbed with pacts ossifies into permanent
			// peace. Scoped to the go/no-go gate only; AI_startWarVal spoils pricing is
			// left solo-vs-bloc so this stays a one-variable test. NO_TEAM excludes nobody
			// (a war candidate is never our own pact partner, so nothing to exclude).
			if (GC.getBBAI_DEFENSIVE_PACT_BEHAVIOR() > 1)
			{
				iOurPower = std::max(iOurPower, getDefensivePower(NO_TEAM));
			}
			// MOD - END - RI - Offensive-alliance symmetric power gate

			if (bAggressive && (getAnyWarPlanCount(true) == 0))
			{
				iOurPower *= 4;
				iOurPower /= 3;
			}

			iOurPower *= (100 - iEnemyPowerPercent);
			iOurPower /= 100;

			if ((bFinancesProTotalWar || !bFinancesOpposeWar) &&
				(kGame.getSorenRandNum(iTotalWarRand, "AI Maximum War") <= iTotalWarThreshold))
			{
				int iNoWarRoll = kGame.getSorenRandNum(100, "AI No War");
				iNoWarRoll = range(iNoWarRoll + (bAggressive ? 10 : 0) + (bFinancesProTotalWar ? 10 : 0) - (20*iGetBetterUnitsCount)/iNumMembers, 0, 99);

				int iBestValue = 10; // K-Mod. I've set the starting value above zero just as a buffer against close-calls which end up being negative value in the near future.
				TeamTypes eBestTeam = NO_TEAM;

				for (int iPass = 0; iPass < 3; iPass++)
				{
					for (int iI = 0; iI < MAX_CIV_TEAMS; iI++)
					{
//						if (canEventuallyDeclareWar((TeamTypes)iI) && AI_haveSeenCities((TeamTypes)iI))
						if (canDeclareWar((TeamTypes)iI) && AI_haveSeenCities((TeamTypes)iI))
						{
							TeamTypes eLoopMasterTeam = GET_TEAM((TeamTypes)iI).getMasterTeam(); // K-Mod (plus all changes which refer to this variable).
							bool bVassal = eLoopMasterTeam != iI;

							if (bVassal && !AI_isOkayVassalTarget((TeamTypes)iI))
								continue;

							if (iNoWarRoll >= AI_noWarAttitudeProb(AI_getAttitude((TeamTypes)iI)) && (!bVassal || iNoWarRoll >= AI_noWarAttitudeProb(AI_getAttitude(eLoopMasterTeam))))
							{
								int iDefensivePower = (GET_TEAM((TeamTypes)iI).getDefensivePower(getID()) * 2) / 3;

								if (iDefensivePower < ((iOurPower * ((iPass > 1) ? AI_maxWarDistantPowerRatio() : AI_maxWarNearbyPowerRatio())) / 100))
								{
									// XXX make sure they share an area....

									FAssertMsg(!(GET_TEAM((TeamTypes)iI).isBarbarian()), "Expected to not be declaring war on the barb civ");
									FAssertMsg(iI != getID(), "Expected not to be declaring war on self (DOH!)");

									// MOD - START - RI - War Plan Land Route
									// Sharing a landmass does not make a neighbour reachable: closed third-party borders can stand between us.
									if (AI_isLandTarget((TeamTypes)iI) && !AI_hasLandRouteTo((TeamTypes)iI) && !GET_TEAM((TeamTypes)iI).AI_isAnyMemberDoVictoryStrategyLevel4())
									{
										continue;
									}
									// MOD - END - RI - War Plan Land Route
									if ((iPass > 1 && !bLocalWarPlan) || AI_isLandTarget((TeamTypes)iI) || AI_isAnyCapitalAreaAlone() || GET_TEAM((TeamTypes)iI).AI_isAnyMemberDoVictoryStrategyLevel4())
									{
										if ((iPass > 0) || (AI_getAdjacentLandPlots((TeamTypes)iI) >= ((getTotalLand() * AI_maxWarMinAdjacentLandPercent()) / 100)) || GET_TEAM((TeamTypes)iI).AI_isAnyMemberDoVictoryStrategyLevel4())
										{
											int iValue = AI_startWarVal((TeamTypes)iI, WARPLAN_TOTAL);

											if( iValue > 0 && gTeamLogLevel >= 2 )
											{
												logBBAI("      Team %d (%S) considering starting TOTAL warplan with team %d with value %d on pass %d with %d adjacent plots", getID(), GET_PLAYER(getLeaderID()).getCivilizationDescription(0), iI, iValue, iPass, AI_getAdjacentLandPlots((TeamTypes)iI) );
											}

											if (iValue > iBestValue)
											{
												iBestValue = iValue;
												eBestTeam = ((TeamTypes)iI);
											}
										}
									}
								}
							}
						}
					}

					if (eBestTeam != NO_TEAM)
					{
						if( gTeamLogLevel >= 1 )
						{
							logBBAI("    Team %d (%S) starting TOTAL warplan preparations against team %d on pass %d", getID(), GET_PLAYER(getLeaderID()).getCivilizationDescription(0), eBestTeam, iPass );
						}

						// MOD - START - RI - War Launch Ownership
						// A dagger rush skips preparation only if it could be launched now: strong enough and with its army raised.
						// The muster depends on the plan type, so the plan is set to preparing first.
						AI_setWarPlan(eBestTeam, WARPLAN_PREPARING_TOTAL);
						if (iDaggerCount > 0 && AI_isStrongEnoughToLaunch(eBestTeam, false) && AI_isWarMusterMet(eBestTeam))
						{
							AI_setWarPlan(eBestTeam, WARPLAN_TOTAL);
						}
						// MOD - END - RI - War Launch Ownership
						break;
					}
				}
			}
/************************************************************************************************/
/* UNOFFICIAL_PATCH                       01/02/09                                jdog5000      */
/*                                                                                              */
/* Bugfix                                                                                       */
/************************************************************************************************/
			else if ((bFinancesProLimitedWar || !bFinancesOpposeWar) &&
				(kGame.getSorenRandNum(iLimitedWarRand, "AI Limited War") <= iLimitedWarThreshold))
/************************************************************************************************/
/* UNOFFICIAL_PATCH                        END                                                  */
/************************************************************************************************/
			{
				int iNoWarRoll = kGame.getSorenRandNum(100, "AI No War") - 10;
				iNoWarRoll = range(iNoWarRoll + (bAggressive ? 10 : 0) + (bFinancesProLimitedWar ? 10 : 0), 0, 99);

				int iBestValue = 0;
				TeamTypes eBestTeam = NO_TEAM;

				for (int iI = 0; iI < MAX_CIV_TEAMS; iI++)
				{
					if (canEventuallyDeclareWar((TeamTypes)iI) && AI_haveSeenCities((TeamTypes)iI))
					{
						TeamTypes eLoopMasterTeam = GET_TEAM((TeamTypes)iI).getMasterTeam(); // K-Mod (plus all changes which refer to this variable).
						bool bVassal = eLoopMasterTeam != iI;

						if (bVassal && !AI_isOkayVassalTarget((TeamTypes)iI))
							continue;

						if (iNoWarRoll >= AI_noWarAttitudeProb(AI_getAttitude((TeamTypes)iI)) && (!bVassal || iNoWarRoll >= AI_noWarAttitudeProb(AI_getAttitude(eLoopMasterTeam))))
						{
							if (AI_isLandTarget((TeamTypes)iI) || (AI_isAnyCapitalAreaAlone() && GET_TEAM((TeamTypes)iI).AI_isAnyCapitalAreaAlone()))
							{
								if (GET_TEAM((TeamTypes)iI).getDefensivePower(getID()) < ((iOurPower * AI_limitedWarPowerRatio()) / 100))
								{
									// MOD - START - RI - War Plan Land Route
									// Sharing a landmass does not make a neighbour reachable: closed third-party borders can stand between us.
									if (AI_isLandTarget((TeamTypes)iI) && !AI_hasLandRouteTo((TeamTypes)iI) && !GET_TEAM((TeamTypes)iI).AI_isAnyMemberDoVictoryStrategyLevel4())
									{
										continue;
									}
									// MOD - END - RI - War Plan Land Route
									int iValue = AI_startWarVal((TeamTypes)iI, WARPLAN_LIMITED);

									if( iValue > 0 && gTeamLogLevel >= 2 )
									{
										logBBAI("      Team %d (%S) considering starting LIMITED warplan with team %d with value %d", getID(), GET_PLAYER(getLeaderID()).getCivilizationDescription(0), iI, iValue );
									}

									if (iValue > iBestValue)
									{
										//FAssert(!AI_shareWar((TeamTypes)iI)); // disabled by K-Mod. (It isn't always true.)
										iBestValue = iValue;
										eBestTeam = ((TeamTypes)iI);
									}
								}
							}
						}
					}
				}

				if (eBestTeam != NO_TEAM)
				{
					if( gTeamLogLevel >= 1 )
					{
						logBBAI("    Team %d (%S) starting LIMITED warplan preparations against team %d", getID(), GET_PLAYER(getLeaderID()).getCivilizationDescription(0), eBestTeam );
					}

					// MOD - START - RI - Bloc war -> total. A "limited" war on a civ that carries a
					// defensive-pact bloc is a fiction: the whole bloc joins (offensive alliances,
					// BBAI_DEFENSIVE_PACT_BEHAVIOR>1), so a raid-scale limited muster stages forever and never
					// launches (measured: matured limited plans held 300+ turns with 0 declarations). Route
					// bloc targets to TOTAL, which drives an offensive/massing area posture and a
					// stack-of-doom-scale muster that can actually declare and prosecute. The total maturation
					// re-check (AI_startWarVal TOTAL, ~2x commitment) then keeps only the winnable ones -
					// marginal/even blocs correctly drop out instead of bleeding into a stalemate. Scoped to
					// blocs on purpose: the early game has no such web and no peace problem (warlike-leader vs
					// lone evenly-matched rival is a separate, later lever).
					bool bBlocTarget = AI_isBlocWarTarget(eBestTeam);
					const bool bRush = iDaggerCount > 0 && AI_isStrongEnoughToLaunch(eBestTeam, false); // MOD - RI - War Launch Ownership
					WarPlanTypes eBlocPlan = bBlocTarget
						? WARPLAN_PREPARING_TOTAL
						: (bRush ? WARPLAN_LIMITED : WARPLAN_PREPARING_LIMITED);
					AI_setWarPlan(eBestTeam, eBlocPlan);
					// MOD - START - RI - War Launch Ownership
					if (bBlocTarget && bRush && AI_isWarMusterMet(eBestTeam))
					{
						AI_setWarPlan(eBestTeam, WARPLAN_TOTAL);
					}
					// MOD - END - RI - War Launch Ownership
					// MOD - END - RI - Bloc war -> total
				}
			}
			else if ((bFinancesProDogpileWar || !bFinancesOpposeWar) &&
				(kGame.getSorenRandNum(iDogpileWarRand, "AI Dogpile War") <= iDogpileWarThreshold))
			{
				int iNoWarRoll = kGame.getSorenRandNum(100, "AI No War") - 20;
				iNoWarRoll = range(iNoWarRoll + (bAggressive ? 10 : 0) + (bFinancesProDogpileWar ? 10 : 0), 0, 99);

				int iBestValue = 0;
				TeamTypes eBestTeam = NO_TEAM;

				for (int iI = 0; iI < MAX_CIV_TEAMS; iI++)
				{
					if (canDeclareWar((TeamTypes)iI) && AI_haveSeenCities((TeamTypes)iI))
					{
						TeamTypes eLoopMasterTeam = GET_TEAM((TeamTypes)iI).getMasterTeam(); // K-Mod (plus all changes which refer to this variable).
						bool bVassal = eLoopMasterTeam != iI;

						if (bVassal && !AI_isOkayVassalTarget((TeamTypes)iI))
							continue;

						if (iNoWarRoll >= AI_noWarAttitudeProb(AI_getAttitude((TeamTypes)iI)) && (!bVassal || iNoWarRoll >= AI_noWarAttitudeProb(AI_getAttitude(eLoopMasterTeam))))
						{
							if (GET_TEAM((TeamTypes)iI).getAtWarCount(true) > 0)
							{
								if (AI_isLandTarget((TeamTypes)iI) || GET_TEAM((TeamTypes)iI).AI_isAnyMemberDoVictoryStrategyLevel4())
								{
									int iDogpilePower = iOurPower;

									for (int iJ = 0; iJ < MAX_CIV_TEAMS; iJ++)
									{
										if (GET_TEAM((TeamTypes)iJ).isAlive())
										{
											if (iJ != iI)
											{
												if (atWar(((TeamTypes)iJ), ((TeamTypes)iI)))
												{
													iDogpilePower += GET_TEAM((TeamTypes)iJ).getPower(false);
												}
											}
										}
									}

									FAssert(GET_TEAM((TeamTypes)iI).getPower(true) == GET_TEAM((TeamTypes)iI).getDefensivePower(getID()) || GET_TEAM((TeamTypes)iI).isAVassal());

									// MOD - RI - War Launch Ownership: a dogpile is ready at once, so it must be launchable at once
									if (((GET_TEAM((TeamTypes)iI).getDefensivePower(getID()) * 3) / 2) < iDogpilePower
										&& AI_isStrongEnoughToLaunch((TeamTypes)iI, false))
									{
										// MOD - START - RI - War Plan Land Route
										// Sharing a landmass does not make a neighbour reachable: closed third-party borders can stand between us.
										if (AI_isLandTarget((TeamTypes)iI) && !AI_hasLandRouteTo((TeamTypes)iI) && !GET_TEAM((TeamTypes)iI).AI_isAnyMemberDoVictoryStrategyLevel4())
										{
											continue;
										}
										// MOD - END - RI - War Plan Land Route
										int iValue = AI_startWarVal((TeamTypes)iI, WARPLAN_DOGPILE);

										if( iValue > 0 && gTeamLogLevel >= 2 )
										{
											logBBAI("      Team %d (%S) considering starting DOGPILE warplan with team %d with value %d", getID(), GET_PLAYER(getLeaderID()).getCivilizationDescription(0), iI, iValue );
										}

										if (iValue > iBestValue)
										{
											//FAssert(!AI_shareWar((TeamTypes)iI)); // disabled by K-Mod. (why is this even here?)
											iBestValue = iValue;
											eBestTeam = ((TeamTypes)iI);
										}
									}
								}
							}
						}
					}
				}

				if (eBestTeam != NO_TEAM)
				{
					if( gTeamLogLevel >= 1 )
					{
						logBBAI("  Team %d (%S) starting DOGPILE warplan preparations with team %d", getID(), GET_PLAYER(getLeaderID()).getCivilizationDescription(0), eBestTeam );
					}
					AI_setWarPlan(eBestTeam, WARPLAN_DOGPILE);
				}
			}

		}
	}
}


//returns true if war is veto'd by rolls.
bool CvTeamAI::AI_performNoWarRolls(TeamTypes eTeam)
{
	
	if (GC.getGameINLINE().getSorenRandNum(100, "AI Declare War 1") > GC.getHandicapInfo(GC.getGameINLINE().getHandicapType()).getAIDeclareWarProb())
	{
		return true;
	}
	
	if (GC.getGameINLINE().getSorenRandNum(100, "AI No War") <= AI_noWarAttitudeProb(AI_getAttitude(eTeam)))
	{
		return true;		
	}
	
	
	
	return false;	
}

int CvTeamAI::AI_getAttitudeWeight(TeamTypes eTeam) const
{
	int iAttitudeWeight = 0;
	switch (AI_getAttitude(eTeam))
	{
	case ATTITUDE_FURIOUS:
		iAttitudeWeight = -100;
		break;
	case ATTITUDE_ANNOYED:
		iAttitudeWeight = -40;
		break;
	case ATTITUDE_CAUTIOUS:
		iAttitudeWeight = -5;
		break;
	case ATTITUDE_PLEASED:
		iAttitudeWeight = 50;
		break;
	case ATTITUDE_FRIENDLY:
		iAttitudeWeight = 100;			
		break;
	}
	
	return iAttitudeWeight;
}

int CvTeamAI::AI_getLowestVictoryCountdown() const
{
	int iBestVictoryCountdown = MAX_INT;
	for (int iVictory = 0; iVictory < GC.getNumVictoryInfos(); iVictory++)
	{
		 int iCountdown = getVictoryCountdown((VictoryTypes)iVictory);
		 if (iCountdown > 0)
		 {
			iBestVictoryCountdown = std::min(iBestVictoryCountdown, iCountdown);
		 }
	}
	if (MAX_INT == iBestVictoryCountdown)
	{
		iBestVictoryCountdown = -1;
	}
	return iBestVictoryCountdown;	
}

int CvTeamAI::AI_getTechMonopolyValue(TechTypes eTech, TeamTypes eTeam) const
{
	int iValue = 0;
	
	bool bWarPlan = (getAnyWarPlanCount(eTeam) > 0);
	
	// MOD - START - Relation Caching
	// Efficiency improvements are made throughout this section
	const CvTechInfo& kTech = GC.getTechInfo(eTech);

	for (int iRel = 0; iRel < kTech.getNumRelatedUnitClasses(); iRel++)
	{
		UnitClassTypes eLoopUnitClass = (UnitClassTypes)kTech.getRelatedUnitClasses(iRel);
		UnitTypes eLoopUnit = ((UnitTypes)GC.getUnitClassInfo(eLoopUnitClass).getDefaultUnitIndex());

		// MOD - START - Unit Classes Without Default Units
		// TODO: Take really unique units into account
		// MOD - END - Unit Classes Without Default Units

		if (eLoopUnit != NO_UNIT)
		{
			if (isTechRequiredForUnit((eTech), eLoopUnit))
			{
				const CvUnitInfo& kLoopUnit = GC.getUnitInfo(eLoopUnit);

				if (isWorldUnitClass(eLoopUnitClass))
				{
					iValue += 50;
				}
				
				if (kLoopUnit.getPrimaryPrereqTech() == eTech)
				{
					int iNavalValue = 0;
					
					int iCombatRatio = (kLoopUnit.getCombat() * 100) / std::max(1, GC.getGameINLINE().getBestLandUnitCombat());
					if (iCombatRatio > 50)
					{
						iValue += ((bWarPlan ? 100 : 50) * (iCombatRatio - 40)) / 50;
					}

					switch (kLoopUnit.getDefaultUnitAIType())
					{
					case UNITAI_UNKNOWN:
					case UNITAI_ANIMAL:
					case UNITAI_SETTLE:
					case UNITAI_WORKER:
					break;

					case UNITAI_ATTACK:
					case UNITAI_ATTACK_CITY:
					case UNITAI_COLLATERAL:
						iValue += bWarPlan ? 50 : 20;
						break;

					case UNITAI_PILLAGE:
					case UNITAI_RESERVE:
					case UNITAI_COUNTER:
					case UNITAI_PARADROP:
					case UNITAI_CITY_DEFENSE:
					case UNITAI_CITY_COUNTER:
					case UNITAI_CITY_SPECIAL:
					// MOD - START - Fortification Units
					case UNITAI_FORTIFICATION:
					// MOD - END - Fortification Units
						iValue += bWarPlan ? 40 : 15;
						break;


					case UNITAI_EXPLORE:
					case UNITAI_MISSIONARY:
						break;

					case UNITAI_PROPHET:
					case UNITAI_ARTIST:
					case UNITAI_SCIENTIST:
					case UNITAI_GENERAL:
					case UNITAI_MERCHANT:
					case UNITAI_ENGINEER:
					case UNITAI_GREAT_SPY: // K-Mod
						break;

					case UNITAI_SPY:
						break;

					case UNITAI_ICBM:
						iValue += bWarPlan ? 80 : 40;
						break;

					case UNITAI_WORKER_SEA:
						break;

					case UNITAI_ATTACK_SEA:
						iNavalValue += 50;
						break;

					case UNITAI_RESERVE_SEA:
					case UNITAI_ESCORT_SEA:
						iNavalValue += 30;
						break;

					case UNITAI_EXPLORE_SEA:
						iValue += GC.getGame().circumnavigationAvailable() ? 100 : 0;
						break;

					case UNITAI_ASSAULT_SEA:
						iNavalValue += 60;
						break;

					case UNITAI_SETTLER_SEA:
					case UNITAI_MISSIONARY_SEA:
					case UNITAI_SPY_SEA:
						break;

					case UNITAI_CARRIER_SEA:
					case UNITAI_MISSILE_CARRIER_SEA:
						iNavalValue += 40;
						break;

					case UNITAI_PIRATE_SEA:
						iNavalValue += 20;
						break;

					case UNITAI_ATTACK_AIR:
					case UNITAI_DEFENSE_AIR:
						iValue += bWarPlan ? 60 : 30;
						break;

					case UNITAI_CARRIER_AIR:
						iNavalValue += 40;
						break;

					case UNITAI_MISSILE_AIR:
						iValue += bWarPlan ? 40 : 20;
						break;

					default:
						FAssert(false);
						break;
					}
					
					if (iNavalValue > 0)
					{
						if (AI_isAnyCapitalAreaAlone())
						{
							iValue += iNavalValue / 2;
						}
						if (bWarPlan && !AI_isLandTarget(eTeam))
						{
							iValue += iNavalValue / 2;
						}
					}
				}
			}
		}
	}

	for (int iRel = 0; iRel < kTech.getNumRelatedBuildingClasses(); iRel++)
	{
		BuildingClassTypes eLoopBuildingClass = (BuildingClassTypes)kTech.getRelatedBuildingClasses(iRel);
		BuildingTypes eLoopBuilding = (BuildingTypes)GC.getBuildingClassInfo(eLoopBuildingClass).getDefaultBuildingIndex();

		if (eLoopBuilding != NO_BUILDING)
		{
			if (isTechRequiredForBuilding(eTech, eLoopBuilding))
			{
				CvBuildingInfo& kLoopBuilding = GC.getBuildingInfo(eLoopBuilding);
				if (kLoopBuilding.getReligionType() == NO_RELIGION)
				{
					iValue += 30;
				}
				if (isWorldWonderClass(eLoopBuildingClass))
				{
					if (!GC.getGameINLINE().isBuildingClassMaxedOut(eLoopBuildingClass))
					{
						iValue += 50;
					}
				}
			}
		}
	}

	for (int iI = 0; iI < GC.getNumProjectInfos(); iI++)
	{
		if (GC.getProjectInfo((ProjectTypes)iI).getTechPrereq() == eTech)
		{
			if (isWorldProject((ProjectTypes)iI))
			{
				if (!(GC.getGameINLINE().isProjectMaxedOut((ProjectTypes)iI)))
				{
					iValue += 100;
				}
			}
			else
			{
				iValue += 50;
			}
		}
	}
	// MOD - END - Relation Caching
	
	return iValue;
	
	
}

bool CvTeamAI::AI_isWaterAreaRelevant(CvArea* pArea)
{
	int iTeamCities = 0;
	int iOtherTeamCities = 0;
	
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      01/15/09                                jdog5000      */
/*                                                                                              */
/* City AI                                                                                      */
/************************************************************************************************/
	CvArea* pBiggestArea = GC.getMap().findBiggestArea(true);
	if (pBiggestArea == pArea)
	{
		return true;
	}
	
	// An area is deemed relevant if it has at least 2 cities of our and different teams.
	// Also count lakes which are connected to ocean by a bridge city
	for (int iPlayer = 0; iPlayer < MAX_CIV_PLAYERS; iPlayer++)
	{
		CvPlayerAI& kPlayer = GET_PLAYER((PlayerTypes)iPlayer);
		
		if ((iTeamCities < 2 && kPlayer.getTeam() == getID()) || (iOtherTeamCities < 2 && kPlayer.getTeam() != getID()))
		{
			int iLoop;
			CvCity* pLoopCity;
			
			for (pLoopCity = kPlayer.firstCity(&iLoop); pLoopCity != NULL; pLoopCity = kPlayer.nextCity(&iLoop))
			{
				if (pLoopCity->plot()->isAdjacentToArea(pArea->getID()))
				{
					if (kPlayer.getTeam() == getID())
					{
						iTeamCities++;
						
						if( pLoopCity->waterArea() == pBiggestArea )
						{
							return true;
						}
					}
					else
					{
						iOtherTeamCities++;
					}
				}
			}
		}
		if (iTeamCities >= 2 && iOtherTeamCities >= 2)
		{
			return true;
		}
	}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/	

	return false;
}

// Private Functions...
