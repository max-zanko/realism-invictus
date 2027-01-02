//
//	FILE:	 CvMap.cpp
//	AUTHOR:  Soren Johnson
//	PURPOSE: Game map class
//-----------------------------------------------------------------------------
//	Copyright (c) 2004 Firaxis Games, Inc. All rights reserved.
//-----------------------------------------------------------------------------
//


#include "CvGameCoreDLL.h"
#include "CvMap.h"
#include "CvCity.h"
#include "CvPlotGroup.h"
#include "CvGlobals.h"
#include "CvGameAI.h"
#include "CvPlayerAI.h"
#include "CvRandom.h"
#include "CvGameCoreUtils.h"
#include "CvFractal.h"
#include "CvPlot.h"
#include "CvGameCoreUtils.h"
#include "CvMap.h"
#include "CvMapGenerator.h"
#include "FAStarNode.h"
#include "CvInitCore.h"
#include "CvInfos.h"
#include "FProfiler.h"
#include "CyArgsList.h"

#include "CvDLLEngineIFaceBase.h"
#include "CvDLLIniParserIFaceBase.h"
#include "CvDLLFAStarIFaceBase.h"
#include "CvDLLFAStarIFaceBase.h"
#include "CvDLLPythonIFaceBase.h"
#include "CvDLLInterfaceIFaceBase.h" // K-Mod

// Public Functions...

CvMap::CvMap()
{
	CvMapInitData defaultMapData;

	m_paiNumBonus = NULL;
	m_paiNumBonusOnLand = NULL;

	m_pMapPlots = NULL;

	reset(&defaultMapData);
}


CvMap::~CvMap()
{
	uninit();
}

// FUNCTION: init()
// Initializes the map.
// Parameters:
//	pInitInfo					- Optional init structure (used for WB load)
// Returns:
//	nothing.
void CvMap::init(CvMapInitData* pInitInfo/*=NULL*/)
{
	int iX, iY;

	PROFILE("CvMap::init");
	gDLL->logMemState( CvString::format("CvMap::init begin - world size=%s, climate=%s, sealevel=%s, num custom options=%d", 
		GC.getWorldInfo(GC.getInitCore().getWorldSize()).getDescription(), 
		GC.getClimateInfo(GC.getInitCore().getClimate()).getDescription(), 
		GC.getSeaLevelInfo(GC.getInitCore().getSeaLevel()).getDescription(),
		GC.getInitCore().getNumCustomMapOptions()).c_str() );

	gDLL->getPythonIFace()->callFunction(gDLL->getPythonIFace()->getMapScriptModule(), "beforeInit");

	//--------------------------------
	// Init saved data
	reset(pInitInfo);

	//--------------------------------
	// Init containers
	m_areas.init();

	//--------------------------------
	// Init non-saved data
	setup();

	//--------------------------------
	// Init other game data
	gDLL->logMemState("CvMap before init plots");
	m_pMapPlots = new CvPlot[numPlotsINLINE()];
	for (iX = 0; iX < getGridWidthINLINE(); iX++)
	{
		gDLL->callUpdater();
		for (iY = 0; iY < getGridHeightINLINE(); iY++)
		{
			plotSorenINLINE(iX, iY)->init(iX, iY);
		}
	}
	calculateAreas();
	gDLL->logMemState("CvMap after init plots");

	// MOD - START - Fort indexing
	// for forts pre-placed in scenarios
	rebuildFortIndex();
	// MOD - END - Fort indexing

}


void CvMap::uninit()
{
	SAFE_DELETE_ARRAY(m_paiNumBonus);
	SAFE_DELETE_ARRAY(m_paiNumBonusOnLand);

	SAFE_DELETE_ARRAY(m_pMapPlots);

	m_areas.uninit();

	// MOD - START - Fort indexing
	m_forts.clear();
	// MOD - END - Fort indexing
}

// FUNCTION: reset()
// Initializes data members that are serialized.
void CvMap::reset(CvMapInitData* pInitInfo)
{
	int iI;

	//--------------------------------
	// Uninit class
	uninit();

	//
	// set grid size
	// initially set in terrain cell units
	//
	m_iGridWidth = (GC.getInitCore().getWorldSize() != NO_WORLDSIZE) ? GC.getWorldInfo(GC.getInitCore().getWorldSize()).getGridWidth (): 0;	//todotw:tcells wide
	m_iGridHeight = (GC.getInitCore().getWorldSize() != NO_WORLDSIZE) ? GC.getWorldInfo(GC.getInitCore().getWorldSize()).getGridHeight (): 0;

	// allow grid size override
	if (pInitInfo)
	{
		m_iGridWidth	= pInitInfo->m_iGridW;
		m_iGridHeight	= pInitInfo->m_iGridH;
	}
	else
	{
		// check map script for grid size override
		if (GC.getInitCore().getWorldSize() != NO_WORLDSIZE)
		{
			std::vector<int> out;
			CyArgsList argsList;
			argsList.add(GC.getInitCore().getWorldSize());
			bool ok = gDLL->getPythonIFace()->callFunction(gDLL->getPythonIFace()->getMapScriptModule(), "getGridSize", argsList.makeFunctionArgs(), &out);

			if (ok && !gDLL->getPythonIFace()->pythonUsingDefaultImpl() && out.size() == 2)
			{
				m_iGridWidth = out[0];
				m_iGridHeight = out[1];
				FAssertMsg(m_iGridWidth > 0 && m_iGridHeight > 0, "the width and height returned by python getGridSize() must be positive");
			}
		}

		// convert to plot dimensions
		if (GC.getNumLandscapeInfos() > 0)
		{
			m_iGridWidth *= GC.getLandscapeInfo(GC.getActiveLandscapeID()).getPlotsPerCellX();
			m_iGridHeight *= GC.getLandscapeInfo(GC.getActiveLandscapeID()).getPlotsPerCellY();
		}
	}

	m_iLandPlots = 0;
	m_iOwnedPlots = 0;

	if (pInitInfo)
	{
		m_iTopLatitude = pInitInfo->m_iTopLatitude;
		m_iBottomLatitude = pInitInfo->m_iBottomLatitude;
	}
	else
	{
		// Check map script for latitude override (map script beats ini file)

		long resultTop = -1, resultBottom = -1;
		bool okX = gDLL->getPythonIFace()->callFunction(gDLL->getPythonIFace()->getMapScriptModule(), "getTopLatitude", NULL, &resultTop);
		bool overrideX = !gDLL->getPythonIFace()->pythonUsingDefaultImpl();
		bool okY = gDLL->getPythonIFace()->callFunction(gDLL->getPythonIFace()->getMapScriptModule(), "getBottomLatitude", NULL, &resultBottom);
		bool overrideY = !gDLL->getPythonIFace()->pythonUsingDefaultImpl();

		if (okX && okY && overrideX && overrideY && resultTop != -1 && resultBottom != -1)
		{
			m_iTopLatitude = resultTop;
			m_iBottomLatitude = resultBottom;
		}
	}

	m_iTopLatitude = std::min(m_iTopLatitude, 90);
	m_iTopLatitude = std::max(m_iTopLatitude, -90);
	m_iBottomLatitude = std::min(m_iBottomLatitude, 90);
	m_iBottomLatitude = std::max(m_iBottomLatitude, -90);

	m_iNextRiverID = 0;
	m_iNavalReachCacheGen = 0; // MOD - RI - Naval reachability cache generation

	//
	// set wrapping
	//
	m_bWrapX = true;
	m_bWrapY = false;
	if (pInitInfo)
	{
		m_bWrapX = pInitInfo->m_bWrapX;
		m_bWrapY = pInitInfo->m_bWrapY;
	}
	else
	{
		// Check map script for wrap override (map script beats ini file)

		long resultX = -1, resultY = -1;
		bool okX = gDLL->getPythonIFace()->callFunction(gDLL->getPythonIFace()->getMapScriptModule(), "getWrapX", NULL, &resultX);
		bool overrideX = !gDLL->getPythonIFace()->pythonUsingDefaultImpl();
		bool okY = gDLL->getPythonIFace()->callFunction(gDLL->getPythonIFace()->getMapScriptModule(), "getWrapY", NULL, &resultY);
		bool overrideY = !gDLL->getPythonIFace()->pythonUsingDefaultImpl();

		if (okX && okY && overrideX && overrideY && resultX != -1 && resultY != -1)
		{
			m_bWrapX = (resultX != 0);
			m_bWrapY = (resultY != 0);
		}
	}

	if (GC.getNumBonusInfos())
	{
		FAssertMsg((0 < GC.getNumBonusInfos()), "GC.getNumBonusInfos() is not greater than zero but an array is being allocated in CvMap::reset");
		FAssertMsg(m_paiNumBonus==NULL, "mem leak m_paiNumBonus");
		m_paiNumBonus = new int[GC.getNumBonusInfos()];
		FAssertMsg(m_paiNumBonusOnLand==NULL, "mem leak m_paiNumBonusOnLand");
		m_paiNumBonusOnLand = new int[GC.getNumBonusInfos()];
		for (iI = 0; iI < GC.getNumBonusInfos(); iI++)
		{
			m_paiNumBonus[iI] = 0;
			m_paiNumBonusOnLand[iI] = 0;
		}
	}

	m_areas.removeAll();
}


// FUNCTION: setup()
// Initializes all data that is not serialized but needs to be initialized after loading.
void CvMap::setup()
{
	PROFILE("CvMap::setup");

	KmodPathFinder::InitHeuristicWeights(); // K-Mod
	gDLL->getFAStarIFace()->Initialize(&GC.getPathFinder(), getGridWidthINLINE(), getGridHeightINLINE(), isWrapXINLINE(), isWrapYINLINE(), pathDestValid, pathHeuristic, pathCost, pathValid, pathAdd, NULL, NULL);
	gDLL->getFAStarIFace()->Initialize(&GC.getInterfacePathFinder(), getGridWidthINLINE(), getGridHeightINLINE(), isWrapXINLINE(), isWrapYINLINE(), pathDestValid, pathHeuristic, pathCost, pathValid, pathAdd, NULL, NULL);
	gDLL->getFAStarIFace()->Initialize(&GC.getStepFinder(), getGridWidthINLINE(), getGridHeightINLINE(), isWrapXINLINE(), isWrapYINLINE(), stepDestValid, stepHeuristic, stepCost, stepValid, stepAdd, NULL, NULL);
	gDLL->getFAStarIFace()->Initialize(&GC.getRouteFinder(), getGridWidthINLINE(), getGridHeightINLINE(), isWrapXINLINE(), isWrapYINLINE(), NULL, NULL, NULL, routeValid, NULL, NULL, NULL);
	gDLL->getFAStarIFace()->Initialize(&GC.getBorderFinder(), getGridWidthINLINE(), getGridHeightINLINE(), isWrapXINLINE(), isWrapYINLINE(), NULL, NULL, NULL, borderValid, NULL, NULL, NULL);
	gDLL->getFAStarIFace()->Initialize(&GC.getAreaFinder(), getGridWidthINLINE(), getGridHeightINLINE(), isWrapXINLINE(), isWrapYINLINE(), NULL, NULL, NULL, areaValid, NULL, joinArea, NULL);
	gDLL->getFAStarIFace()->Initialize(&GC.getPlotGroupFinder(), getGridWidthINLINE(), getGridHeightINLINE(), isWrapXINLINE(), isWrapYINLINE(), NULL, NULL, NULL, plotGroupValid, NULL, countPlotGroup, NULL);

}


//////////////////////////////////////
// graphical only setup
//////////////////////////////////////
void CvMap::setupGraphical()
{
	if (!GC.IsGraphicsInitialized())
		return;

	if (m_pMapPlots != NULL)
	{
		int iI;
		for (iI = 0; iI < numPlotsINLINE(); iI++)
		{
			gDLL->callUpdater();	// allow windows msgs to update
			plotByIndexINLINE(iI)->setupGraphical();
		}
	}
}


void CvMap::erasePlots()
{
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->erase();
	}
}


void CvMap::setRevealedPlots(TeamTypes eTeam, bool bNewValue, bool bTerrainOnly)
{
	PROFILE_FUNC();

	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->setRevealed(eTeam, bNewValue, bTerrainOnly, NO_TEAM, false);
	}

	GC.getGameINLINE().updatePlotGroups();
}


void CvMap::setAllPlotTypes(PlotTypes ePlotType)
{
	//float startTime = (float) timeGetTime();

	for(int i=0;i<numPlotsINLINE();i++)
	{
		plotByIndexINLINE(i)->setPlotType(ePlotType, false, false);
	}

	recalculateAreas();

	//rebuild landscape
	gDLL->getEngineIFace()->RebuildAllPlots();

	//mark minimap as dirty
	gDLL->getEngineIFace()->SetDirty(MinimapTexture_DIRTY_BIT, true);
	gDLL->getEngineIFace()->SetDirty(GlobeTexture_DIRTY_BIT, true);
	
	//float endTime = (float) timeGetTime();
	//OutputDebugString(CvString::format("[Jason] setAllPlotTypes: %f\n", endTime - startTime).c_str());
}


// XXX generalize these funcs? (macro?)
void CvMap::doTurn()
{
	PROFILE("CvMap::doTurn()")

	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->doTurn();
	}
}

// K-Mod
void CvMap::setFlagsDirty()
{
	for (int i = 0; i < numPlotsINLINE(); i++)
	{
		plotByIndexINLINE(i)->setFlagDirty(true);
	}
}
// K-Mod end

void CvMap::updateFlagSymbols()
{
	PROFILE_FUNC();

	CvPlot* pLoopPlot;
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		pLoopPlot = plotByIndexINLINE(iI);

		if (pLoopPlot->isFlagDirty())
		{
			pLoopPlot->updateFlagSymbol();
			pLoopPlot->setFlagDirty(false);
		}
	}
}


void CvMap::updateFog()
{
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->updateFog();
	}
}


void CvMap::updateVisibility()
{
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->updateVisibility();
	}
}


void CvMap::updateSymbolVisibility()
{
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->updateSymbolVisibility();
	}
}


void CvMap::updateSymbols()
{
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->updateSymbols();
	}
}


void CvMap::updateMinimapColor()
{
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->updateMinimapColor();
	}
}


void CvMap::updateSight(bool bIncrement)
{
	for (int iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->updateSight(bIncrement, false);
	}

	GC.getGameINLINE().updatePlotGroups();
}


void CvMap::updateIrrigated()
{
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->updateIrrigated();
	}
}


// K-Mod. This function is called when the unit selection is changed, or when a selected unit is promoted. (Or when UnitInfo_DIRTY_BIT is set.)
// The purpose is to update which unit is displayed in the center of each plot.

// The original implementation simply updated every plot on the map. This is a bad idea because it scales badly for big maps, and the update function on each plot can be expensive.
// The new functionality attempts to only update plots that are in movement range of the selected group; with a very generous approximation for what might be in range.
void CvMap::updateCenterUnit()
{
	/* original bts code
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->updateCenterUnit();
	} */
	PROFILE_FUNC();
	int iRange = -1;

	CLLNode<IDInfo>* pSelectionNode = gDLL->getInterfaceIFace()->headSelectionListNode();
	while (pSelectionNode)
	{
		const CvUnit* pLoopUnit = ::getUnit(pSelectionNode->m_data);
		pSelectionNode = gDLL->getInterfaceIFace()->nextSelectionListNode(pSelectionNode);

		int iLoopRange;
		if (pLoopUnit->getDomainType() == DOMAIN_AIR)
		{
			iLoopRange = pLoopUnit->airRange();
		}
		else
		{
			int iStepCost = pLoopUnit->getDomainType() == DOMAIN_LAND ? KmodPathFinder::MinimumStepCost(pLoopUnit->baseMoves()) : GC.getMOVE_DENOMINATOR();
			iLoopRange = pLoopUnit->maxMoves() / iStepCost + (pLoopUnit->canParadrop(pLoopUnit->plot()) ? pLoopUnit->getDropRange() : 0);
		}
		iRange = std::max(iRange, iLoopRange);
		// Note: technically we only really need the minimum range; but I'm using the maximum range because I think it will produce more intuitive and useful information for the player.
	}

	if (iRange < 0 || iRange*iRange > numPlotsINLINE() / 2)
	{
		// update the whole map
		for (int i = 0; i < numPlotsINLINE(); i++)
		{
			plotByIndexINLINE(i)->updateCenterUnit();
		}
	}
	else
	{
		// only update within the range
		CvPlot* pCenterPlot = gDLL->getInterfaceIFace()->getHeadSelectedUnit()->plot();
		for (int x = -iRange; x <= iRange; x++)
		{
			for (int y = -iRange; y <= iRange; y++)
			{
				CvPlot* pLoopPlot = plotXY(pCenterPlot, x, y);
				if (pLoopPlot)
					pLoopPlot->updateCenterUnit();
			}
		}
	}
}
// K-Mod end

void CvMap::updateWorkingCity()
{
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->updateWorkingCity();
	}
}


void CvMap::updateMinOriginalStartDist(CvArea* pArea)
{
	PROFILE_FUNC();

	CvPlot* pStartingPlot;
	CvPlot* pLoopPlot;
	int iDist;
	int iI, iJ;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		pLoopPlot = plotByIndexINLINE(iI);

		if (pLoopPlot->area() == pArea)
		{
			pLoopPlot->setMinOriginalStartDist(-1);
		}
	}

	for (iI = 0; iI < MAX_CIV_PLAYERS; iI++)
	{
		pStartingPlot = GET_PLAYER((PlayerTypes)iI).getStartingPlot();

		if (pStartingPlot != NULL)
		{
			if (pStartingPlot->area() == pArea)
			{
				for (iJ = 0; iJ < numPlotsINLINE(); iJ++)
				{
					pLoopPlot = plotByIndexINLINE(iJ);

					//if (pLoopPlot->area() == pArea)
					if (pLoopPlot->area() == pArea && pLoopPlot != pStartingPlot) // K-Mod
					{
						
						//iDist = GC.getMapINLINE().calculatePathDistance(pStartingPlot, pLoopPlot);
						iDist = stepDistance(pStartingPlot->getX_INLINE(), pStartingPlot->getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE());

						if (iDist != -1)
						{
						    //int iCrowDistance = plotDistance(pStartingPlot->getX_INLINE(), pStartingPlot->getY_INLINE(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE());
						    //iDist = std::min(iDist,  iCrowDistance * 2);
							if ((pLoopPlot->getMinOriginalStartDist() == -1) || (iDist < pLoopPlot->getMinOriginalStartDist()))
							{
								pLoopPlot->setMinOriginalStartDist(iDist);
							}
						}
					}
				}
			}
		}
	}
}


void CvMap::updateYield()
{
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->updateYield();
	}
}


void CvMap::verifyUnitValidPlot()
{
	for (int iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->verifyUnitValidPlot();
	}
}


void CvMap::combinePlotGroups(PlayerTypes ePlayer, CvPlotGroup* pPlotGroup1, CvPlotGroup* pPlotGroup2)
{
	CLLNode<XYCoords>* pPlotNode;
	CvPlotGroup* pNewPlotGroup;
	CvPlotGroup* pOldPlotGroup;
	CvPlot* pPlot;

	FAssertMsg(pPlotGroup1 != NULL, "pPlotGroup is not assigned to a valid value");
	FAssertMsg(pPlotGroup2 != NULL, "pPlotGroup is not assigned to a valid value");

	if (pPlotGroup1 == pPlotGroup2)
	{
		return;
	}

	if (pPlotGroup1->getLengthPlots() > pPlotGroup2->getLengthPlots())
	{
		pNewPlotGroup = pPlotGroup1;
		pOldPlotGroup = pPlotGroup2;
	}
	else
	{
		pNewPlotGroup = pPlotGroup2;
		pOldPlotGroup = pPlotGroup1;
	}

	pPlotNode = pOldPlotGroup->headPlotsNode();
	while (pPlotNode != NULL)
	{
		pPlot = plotSorenINLINE(pPlotNode->m_data.iX, pPlotNode->m_data.iY);
		pNewPlotGroup->addPlot(pPlot);
		pPlotNode = pOldPlotGroup->deletePlotsNode(pPlotNode);
	}
}

CvPlot* CvMap::syncRandPlot(int iFlags, int iArea, int iMinUnitDistance, int iTimeout)
{
	CvPlot* pPlot;
	CvPlot* pTestPlot;
	CvPlot* pLoopPlot;
	bool bValid;
	int iCount;
	int iDX, iDY;

	pPlot = NULL;

	iCount = 0;

	while (iCount < iTimeout)
	{
		// openciv4: the order the Win32 build draws in (C++ leaves it to the compiler)
		const int iRandY = GC.getGameINLINE().getSorenRandNum(getGridHeightINLINE(), "Rand Plot Height");
		const int iRandX = GC.getGameINLINE().getSorenRandNum(getGridWidthINLINE(), "Rand Plot Width");
		pTestPlot = plotSorenINLINE(iRandX, iRandY);

		FAssertMsg(pTestPlot != NULL, "TestPlot is not assigned a valid value");

		if ((iArea == -1) || (pTestPlot->getArea() == iArea))
		{
			bValid = true;

			if (bValid)
			{
				if (iMinUnitDistance != -1)
				{
					for (iDX = -(iMinUnitDistance); iDX <= iMinUnitDistance; iDX++)
					{
						for (iDY = -(iMinUnitDistance); iDY <= iMinUnitDistance; iDY++)
						{
							pLoopPlot	= plotXY(pTestPlot->getX_INLINE(), pTestPlot->getY_INLINE(), iDX, iDY);

							if (pLoopPlot != NULL)
							{
								if (pLoopPlot->isUnit())
								{
									bValid = false;
								}
							}
						}
					}
				}
			}

			if (bValid)
			{
				if (iFlags & RANDPLOT_LAND)
				{
					if (pTestPlot->isWater())
					{
						bValid = false;
					}
				}
			}

			if (bValid)
			{
				if (iFlags & RANDPLOT_UNOWNED)
				{
					if (pTestPlot->isOwned())
					{
						bValid = false;
					}
				}
			}

			if (bValid)
			{
				if (iFlags & RANDPLOT_ADJACENT_UNOWNED)
				{
					if (pTestPlot->isAdjacentOwned())
					{
						bValid = false;
					}
				}
			}

			if (bValid)
			{
				if (iFlags & RANDPLOT_ADJACENT_LAND)
				{
					if (!(pTestPlot->isAdjacentToLand()))
					{
						bValid = false;
					}
				}
			}

			if (bValid)
			{
				if (iFlags & RANDPLOT_PASSIBLE)
				{
					if (pTestPlot->isImpassable())
					{
						bValid = false;
					}
				}
			}

			if (bValid)
			{
				if (iFlags & RANDPLOT_NOT_VISIBLE_TO_CIV)
				{
					if (pTestPlot->isVisibleToCivTeam())
					{
						bValid = false;
					}
				}
			}

			if (bValid)
			{
				if (iFlags & RANDPLOT_NOT_CITY)
				{
					if (pTestPlot->isCity())
					{
						bValid = false;
					}
				}
			}

			// MOD - START - RI - No barbarians on ice
			if (bValid)
			{
				if (iFlags & RANDPLOT_NOT_ICE)
				{
					if (pTestPlot->getTerrainType() == (TerrainTypes)GC.getInfoTypeForString("TERRAIN_SNOW"))
					{
						bValid = false;
					}
				}
			}
			// MOD - END - RI - No barbarians on ice

			if (bValid)
			{
				pPlot = pTestPlot;
				break;
			}
		}

		iCount++;
	}

	return pPlot;
}


// MOD - START - RI - advc.004r - Report neutral resources
// advc.004r: Unchanged signature for the EXE; forwards with no observer filter.
CvCity* CvMap::findCity(int iX, int iY, PlayerTypes eOwner, TeamTypes eTeam, bool bSameArea, bool bCoastalOnly, TeamTypes eTeamAtWarWith, DirectionTypes eDirection, CvCity* pSkipCity)
{
	return findCity(iX, iY, eOwner, eTeam, bSameArea, bCoastalOnly, eTeamAtWarWith, eDirection, pSkipCity, NO_TEAM);
}

CvCity* CvMap::findCity(int iX, int iY, PlayerTypes eOwner, TeamTypes eTeam, bool bSameArea, bool bCoastalOnly, TeamTypes eTeamAtWarWith, DirectionTypes eDirection, CvCity* pSkipCity, TeamTypes eObserver) // advc.004r: param added
// MOD - END - RI - advc.004r - Report neutral resources
{
	PROFILE_FUNC();

	CvCity* pLoopCity;
	CvCity* pBestCity;
	int iValue;
	int iBestValue;
	int iLoop;
	int iI;

	// XXX look for barbarian cities???

	iBestValue = MAX_INT;
	pBestCity = NULL;

	for (iI = 0; iI < MAX_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).isAlive())
		{
			if ((eOwner == NO_PLAYER) || (iI == eOwner))
			{
				if ((eTeam == NO_TEAM) || (GET_PLAYER((PlayerTypes)iI).getTeam() == eTeam))
				{
					for (pLoopCity = GET_PLAYER((PlayerTypes)iI).firstCity(&iLoop); pLoopCity != NULL; pLoopCity = GET_PLAYER((PlayerTypes)iI).nextCity(&iLoop))
					{
						// MOD - START - RI - advc.004r - Report neutral resources
						// advc.004r: Don't name a city the observer has never seen
						if (eObserver != NO_TEAM && !pLoopCity->isRevealed(eObserver, false))
						{
							continue;
						}
						// MOD - END - RI - advc.004r - Report neutral resources
						if (!bSameArea || (pLoopCity->area() == plotINLINE(iX, iY)->area()) || (bCoastalOnly && (pLoopCity->waterArea() == plotINLINE(iX, iY)->area())))
						{
							if (!bCoastalOnly || pLoopCity->isCoastal(GC.getMIN_WATER_SIZE_FOR_OCEAN()))
							{
								if ((eTeamAtWarWith == NO_TEAM) || atWar(GET_PLAYER((PlayerTypes)iI).getTeam(), eTeamAtWarWith))
								{
									if ((eDirection == NO_DIRECTION) || (estimateDirection(dxWrap(pLoopCity->getX_INLINE() - iX), dyWrap(pLoopCity->getY_INLINE() - iY)) == eDirection))
									{
										if ((pSkipCity == NULL) || (pLoopCity != pSkipCity))
										{
											iValue = plotDistance(iX, iY, pLoopCity->getX_INLINE(), pLoopCity->getY_INLINE());

											if (iValue < iBestValue)
											{
												iBestValue = iValue;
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
		}
	}

	return pBestCity;
}


CvSelectionGroup* CvMap::findSelectionGroup(int iX, int iY, PlayerTypes eOwner, bool bReadyToSelect, bool bWorkers)
{
	CvSelectionGroup* pLoopSelectionGroup;
	CvSelectionGroup* pBestSelectionGroup;
	int iValue;
	int iBestValue;
	int iLoop;
	int iI;

	// XXX look for barbarian cities???

	iBestValue = MAX_INT;
	pBestSelectionGroup = NULL;

	for (iI = 0; iI < MAX_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes)iI).isAlive())
		{
			if ((eOwner == NO_PLAYER) || (iI == eOwner))
			{
				for(pLoopSelectionGroup = GET_PLAYER((PlayerTypes)iI).firstSelectionGroup(&iLoop); pLoopSelectionGroup != NULL; pLoopSelectionGroup = GET_PLAYER((PlayerTypes)iI).nextSelectionGroup(&iLoop))
				{
					if (!bReadyToSelect || pLoopSelectionGroup->readyToSelect())
					{
						if (!bWorkers || pLoopSelectionGroup->hasWorker())
						{
							iValue = plotDistance(iX, iY, pLoopSelectionGroup->getX(), pLoopSelectionGroup->getY());

							if (iValue < iBestValue)
							{
								iBestValue = iValue;
								pBestSelectionGroup = pLoopSelectionGroup;
							}
						}
					}
				}
			}
		}
	}

	return pBestSelectionGroup;
}


CvArea* CvMap::findBiggestArea(bool bWater)
{
	CvArea* pLoopArea;
	CvArea* pBestArea;
	int iValue;
	int iBestValue;
	int iLoop;

	iBestValue = 0;
	pBestArea = NULL;

	for(pLoopArea = firstArea(&iLoop); pLoopArea != NULL; pLoopArea = nextArea(&iLoop))
	{
		if (pLoopArea->isWater() == bWater)
		{
			iValue = pLoopArea->getNumTiles();

			if (iValue > iBestValue)
			{
				iBestValue = iValue;
				pBestArea = pLoopArea;
			}
		}
	}

	return pBestArea;
}


int CvMap::getMapFractalFlags()
{
	int wrapX = 0;
	if (isWrapXINLINE())
	{
		wrapX = (int)CvFractal::FRAC_WRAP_X;
	}

	int wrapY = 0;
	if (isWrapYINLINE())
	{
		wrapY = (int)CvFractal::FRAC_WRAP_Y;
	}

	return (wrapX | wrapY);
}


//"Check plots for wetlands or seaWater.  Returns true if found"
bool CvMap::findWater(CvPlot* pPlot, int iRange, bool bFreshWater)
{
	PROFILE("CvMap::findWater()");

	CvPlot* pLoopPlot;
	int iDX, iDY;

	for (iDX = -(iRange); iDX <= iRange; iDX++)
	{
		for (iDY = -(iRange); iDY <= iRange; iDY++)
		{
			pLoopPlot	= plotXY(pPlot->getX_INLINE(), pPlot->getY_INLINE(), iDX, iDY);

			if (pLoopPlot != NULL)
			{
				if (bFreshWater)
				{
					if (pLoopPlot->isFreshWater())
					{
						return true;
					}
				}
				else
				{
					if (pLoopPlot->isWater())
					{
						return true;
					}
				}
			}
		}
	}

	return false;
}


bool CvMap::isPlot(int iX, int iY) const
{
	return isPlotINLINE(iX, iY);
}


int CvMap::numPlots() const																											 
{
	return numPlotsINLINE();
}


int CvMap::plotNum(int iX, int iY) const
{
	return plotNumINLINE(iX, iY);
}


int CvMap::plotX(int iIndex) const
{
	return (iIndex % getGridWidthINLINE());
}


int CvMap::plotY(int iIndex) const
{
	return (iIndex / getGridWidthINLINE());
}


int CvMap::pointXToPlotX(float fX)
{
	float fWidth, fHeight;
	gDLL->getEngineIFace()->GetLandscapeGameDimensions(fWidth, fHeight);
	return (int)(((fX + (fWidth/2.0f)) / fWidth) * getGridWidthINLINE());
}


float CvMap::plotXToPointX(int iX)
{
	float fWidth, fHeight;
	gDLL->getEngineIFace()->GetLandscapeGameDimensions(fWidth, fHeight);
	return ((iX * fWidth) / ((float)getGridWidthINLINE())) - (fWidth / 2.0f) + (GC.getPLOT_SIZE() / 2.0f);
}


int CvMap::pointYToPlotY(float fY)
{
	float fWidth, fHeight;
	gDLL->getEngineIFace()->GetLandscapeGameDimensions(fWidth, fHeight);
	return (int)(((fY + (fHeight/2.0f)) / fHeight) * getGridHeightINLINE());
}


float CvMap::plotYToPointY(int iY)
{
	float fWidth, fHeight;
	gDLL->getEngineIFace()->GetLandscapeGameDimensions(fWidth, fHeight);
	return ((iY * fHeight) / ((float)getGridHeightINLINE())) - (fHeight / 2.0f) + (GC.getPLOT_SIZE() / 2.0f);
}


float CvMap::getWidthCoords()																	
{
	return (GC.getPLOT_SIZE() * ((float)getGridWidthINLINE()));
}


float CvMap::getHeightCoords()																	
{
	return (GC.getPLOT_SIZE() * ((float)getGridHeightINLINE()));
}


int CvMap::maxPlotDistance()
{
	return std::max(1, plotDistance(0, 0, ((isWrapXINLINE()) ? (getGridWidthINLINE() / 2) : (getGridWidthINLINE() - 1)), ((isWrapYINLINE()) ? (getGridHeightINLINE() / 2) : (getGridHeightINLINE() - 1))));
}


int CvMap::maxStepDistance()
{
	return std::max(1, stepDistance(0, 0, ((isWrapXINLINE()) ? (getGridWidthINLINE() / 2) : (getGridWidthINLINE() - 1)), ((isWrapYINLINE()) ? (getGridHeightINLINE() / 2) : (getGridHeightINLINE() - 1))));
}


int CvMap::getGridWidth() const
{
	return getGridWidthINLINE();
}


int CvMap::getGridHeight() const
{
	return getGridHeightINLINE();
}


int CvMap::getLandPlots()
{
	return m_iLandPlots;
}


void CvMap::changeLandPlots(int iChange)
{
	m_iLandPlots = (m_iLandPlots + iChange);
	FAssert(getLandPlots() >= 0);
}


int CvMap::getOwnedPlots()
{
	return m_iOwnedPlots;
}


void CvMap::changeOwnedPlots(int iChange)
{
	m_iOwnedPlots = (m_iOwnedPlots + iChange);
	FAssert(getOwnedPlots() >= 0);
}


int CvMap::getTopLatitude()
{
	return m_iTopLatitude;
}


int CvMap::getBottomLatitude()
{
	return m_iBottomLatitude;
}


int CvMap::getNextRiverID()
{
	return m_iNextRiverID;
}


void CvMap::incrementNextRiverID()
{
	m_iNextRiverID++;
}

// MOD - START - RI - Naval reachability cache generation (see CvCityAI::AI_hasUsefulNavalDestination)
int CvMap::getNavalReachGeneration() const
{
	return m_iNavalReachCacheGen;
}

void CvMap::invalidateNavalReachCache()
{
	m_iNavalReachCacheGen++;
}
// MOD - END - RI - Naval reachability cache generation


bool CvMap::isWrapX()
{
	return isWrapXINLINE();
}


bool CvMap::isWrapY()
{
	return isWrapYINLINE();
}

bool CvMap::isWrap()
{
	return isWrapINLINE();
}

WorldSizeTypes CvMap::getWorldSize()
{
	return GC.getInitCore().getWorldSize();
}


ClimateTypes CvMap::getClimate()
{
	return GC.getInitCore().getClimate();
}


SeaLevelTypes CvMap::getSeaLevel()
{
	return GC.getInitCore().getSeaLevel();
}



int CvMap::getNumCustomMapOptions()
{
	return GC.getInitCore().getNumCustomMapOptions();
}


CustomMapOptionTypes CvMap::getCustomMapOption(int iOption)
{
	return GC.getInitCore().getCustomMapOption(iOption);
}


int CvMap::getNumBonuses(BonusTypes eIndex)													
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumBonusInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_paiNumBonus[eIndex];
}


void CvMap::changeNumBonuses(BonusTypes eIndex, int iChange)									
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumBonusInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");
	m_paiNumBonus[eIndex] = (m_paiNumBonus[eIndex] + iChange);
	FAssert(getNumBonuses(eIndex) >= 0);
}


int CvMap::getNumBonusesOnLand(BonusTypes eIndex)													
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumBonusInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");
	return m_paiNumBonusOnLand[eIndex];
}


void CvMap::changeNumBonusesOnLand(BonusTypes eIndex, int iChange)									
{
	FAssertMsg(eIndex >= 0, "eIndex is expected to be non-negative (invalid Index)");
	FAssertMsg(eIndex < GC.getNumBonusInfos(), "eIndex is expected to be within maximum bounds (invalid Index)");
	m_paiNumBonusOnLand[eIndex] = (m_paiNumBonusOnLand[eIndex] + iChange);
	FAssert(getNumBonusesOnLand(eIndex) >= 0);
}


CvPlot* CvMap::plotByIndex(int iIndex) const
{
	return plotByIndexINLINE(iIndex);
}


CvPlot* CvMap::plot(int iX, int iY) const
{
	return plotINLINE(iX, iY);
}


CvPlot* CvMap::pointToPlot(float fX, float fY)													
{
	return plotINLINE(pointXToPlotX(fX), pointYToPlotY(fY));
}


int CvMap::getIndexAfterLastArea()																
{
	return m_areas.getIndexAfterLast();
}


int CvMap::getNumAreas()																		
{
	return m_areas.getCount();
}


int CvMap::getNumLandAreas()
{
	CvArea* pLoopArea;
	int iNumLandAreas;
	int iLoop;

	iNumLandAreas = 0;

	for(pLoopArea = GC.getMap().firstArea(&iLoop); pLoopArea != NULL; pLoopArea = GC.getMap().nextArea(&iLoop))
	{
		if (!(pLoopArea->isWater()))
		{
			iNumLandAreas++;
		}
	}

	return iNumLandAreas;
}


CvArea* CvMap::getArea(int iID)																
{
	return m_areas.getAt(iID);
}


CvArea* CvMap::addArea()
{
	return m_areas.add();
}


void CvMap::deleteArea(int iID)
{
	m_areas.removeAt(iID);
}


CvArea* CvMap::firstArea(int *pIterIdx, bool bRev)
{
	return !bRev ? m_areas.beginIter(pIterIdx) : m_areas.endIter(pIterIdx);
}


CvArea* CvMap::nextArea(int *pIterIdx, bool bRev)
{
	return !bRev ? m_areas.nextIter(pIterIdx) : m_areas.prevIter(pIterIdx);
}


void CvMap::recalculateAreas()
{
	PROFILE("CvMap::recalculateAreas");

	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->setArea(FFreeList::INVALID_INDEX);
	}

	m_areas.removeAll();

	calculateAreas();

	// MOD - START - RI - Barbarian Regional Art Styles
	updateBarbarianRegions();
	// MOD - END - RI - Barbarian Regional Art Styles
}
// MOD - START - RI - Barbarian Regional Art Styles
namespace
{
	enum BarbarianRegionKind
	{
		BARBARIAN_REGION_EURASIAN,
		BARBARIAN_REGION_AFRICAN,
		BARBARIAN_REGION_NEW_WORLD,
		BARBARIAN_REGION_ASIAN
	};

	struct BarbarianRegionArea
	{
		CvArea* pArea;
		int iTiles;
		bool bBig;
		int iAfrican;			// starting plots of civs drawn in the African region style
		int iNewWorld;			// ... in the New World region style
		int iOther;				// ... in any other style (or none)
		int iAsian;				// the part of iOther drawn in a style of BARBARIAN_REGION_ASIAN_CIV_UNIT_ARTSTYLES
		int iKind;
		int iStyle;
		int iMinPlotIndex;
		int iMinX;
		int iMaxX;
		int iMinY;
		int iMaxY;
		int iNearAfricanTiles;	// tiles of a split Eurasian landmass given the African style
		std::vector<CvPlot*> apPlots;

		int getNumStarts() const
		{
			return iAfrican + iNewWorld + iOther;
		}
	};

	struct BarbarianRegionStart
	{
		CvPlot* pPlot;
		int iArea;		// index into the area list
		int iKind;		// the region kind the civ counts towards (BARBARIAN_REGION_EURASIAN for "other", BARBARIAN_REGION_ASIAN for
						// the Asian part of "other")
	};

	// A coin per landmass that comes up the same every time regions are recomputed for the same map, whatever the
	// area IDs (keyed on the landmass's first tile)
	bool isRegionCoinHeads(const BarbarianRegionArea& kArea)
	{
		unsigned int uiHash = ((unsigned int) kArea.iMinPlotIndex + 1) * 2654435761u;
		return ((uiHash >> 15) & 1) != 0;
	}

	// The candidate nearest to any tile of apFrom; ties go to the candidate on the larger area, then the lower area ID
	int findNearestRegionPlot(const std::vector<CvPlot*>& apFrom, const std::vector<CvPlot*>& apCandidates, int& iNearestDistance)
	{
		int iNearest = -1;
		iNearestDistance = MAX_INT;

		for (size_t p = 0; p < apFrom.size(); p++)
		{
			for (size_t q = 0; q < apCandidates.size(); q++)
			{
				int iDistance = plotDistance(apFrom[p]->getX_INLINE(), apFrom[p]->getY_INLINE(), apCandidates[q]->getX_INLINE(), apCandidates[q]->getY_INLINE());
				if (iNearest >= 0)
				{
					if (iDistance > iNearestDistance)
					{
						continue;
					}

					if (iDistance == iNearestDistance)
					{
						const CvArea* pArea = apCandidates[q]->area();
						const CvArea* pNearestArea = apCandidates[iNearest]->area();
						if (pArea->getNumTiles() < pNearestArea->getNumTiles() || (pArea->getNumTiles() == pNearestArea->getNumTiles() && pArea->getID() >= pNearestArea->getID()))
						{
							continue;
						}
					}
				}

				iNearest = (int) q;
				iNearestDistance = iDistance;
			}
		}

		return iNearest;
	}
}

// Gives every land tile the unit art style barbarian units appearing on it are drawn in, judged by who starts where
// (CvPlot::getBarbarianUnitArtStyle adds WorldBuilder overrides and coasts). Among landmasses of at least
// BARBARIAN_REGION_MIN_LANDMASS_TILES tiles:
//  - Eurasia is the one where the most civs of neither the African nor the New World style start;
//  - a landmass where only New World civs start is New World;
//  - African: the landmass other than Eurasia with the most African starts;
//  - any other landmass with starts is Eurasian, but on one with African starts the tiles nearer an African start
//    than any other start are African;
//  - on a Eurasian or African landmass, the tiles nearer the start of a civ drawn in one of the
//    BARBARIAN_REGION_ASIAN_CIV_UNIT_ARTSTYLES than any other start are Asian (these civs count as "other" above);
//  - landmasses without starts, largest first: if no land is African yet (neither a landmass nor split tiles) and
//    there are at least two New World candidates, the largest becomes African; the next BARBARIAN_REGION_GUARANTEED_NEW_WORLD are New World; each
//    one after that is New World on a coin flip, or else copies the nearest tile of a landmass with starts.
// Smaller islands copy the nearest landmass tile. Skipped until starting plots exist, since map scripts
// recalculate areas many times while generating the map.
void CvMap::updateBarbarianRegions()
{
	bool bAnyStart = false;
	for (int iI = 0; iI < MAX_CIV_PLAYERS; iI++)
	{
		if (GET_PLAYER((PlayerTypes) iI).getStartingPlot() != NULL)
		{
			bAnyStart = true;
			break;
		}
	}

	if (!bAnyStart)
	{
		return;
	}

	const int iEurasianStyle = GC.getBarbarianRegionEurasianUnitArtStyle();
	const int iAfricanStyle = GC.getBarbarianRegionAfricanUnitArtStyle();
	const int iNewWorldStyle = GC.getBarbarianRegionNewWorldUnitArtStyle();
	const int iAsianStyle = GC.getBarbarianRegionAsianUnitArtStyle();
	const int iMinTiles = GC.getCachedINT(GD_BARBARIAN_REGION_MIN_LANDMASS_TILES);
	const int iGuaranteedNewWorld = GC.getCachedINT(GD_BARBARIAN_REGION_GUARANTEED_NEW_WORLD);
	const int aiKindStyle[] = {iEurasianStyle, iAfricanStyle, iNewWorldStyle, iAsianStyle};

	std::vector<BarbarianRegionArea> aAreas;
	std::map<int, int> aiAreaIndex;		// area ID -> index into aAreas
	int iLoop;

	for (CvArea* pLoopArea = firstArea(&iLoop); pLoopArea != NULL; pLoopArea = nextArea(&iLoop))
	{
		if (pLoopArea->isWater())
		{
			pLoopArea->setBarbarianUnitArtStyle(FORCED_UNIT_ARTSTYLE_NONE);
			continue;
		}

		BarbarianRegionArea kArea;
		kArea.pArea = pLoopArea;
		kArea.iTiles = pLoopArea->getNumTiles();
		kArea.bBig = (kArea.iTiles >= iMinTiles);
		kArea.iAfrican = 0;
		kArea.iNewWorld = 0;
		kArea.iOther = 0;
		kArea.iAsian = 0;
		kArea.iKind = BARBARIAN_REGION_EURASIAN;
		kArea.iStyle = iEurasianStyle;
		kArea.iMinPlotIndex = MAX_INT;
		kArea.iMinX = MAX_INT;
		kArea.iMaxX = -1;
		kArea.iMinY = MAX_INT;
		kArea.iMaxY = -1;
		kArea.iNearAfricanTiles = 0;

		aiAreaIndex[pLoopArea->getID()] = (int) aAreas.size();
		aAreas.push_back(kArea);
	}

	for (int iI = 0; iI < numPlotsINLINE(); iI++)
	{
		CvPlot* pLoopPlot = plotByIndexINLINE(iI);
		if (pLoopPlot->isWater())
		{
			continue;
		}

		std::map<int, int>::iterator it = aiAreaIndex.find(pLoopPlot->getArea());
		if (it == aiAreaIndex.end())
		{
			continue;
		}

		BarbarianRegionArea& kArea = aAreas[it->second];
		kArea.apPlots.push_back(pLoopPlot);
		kArea.iMinPlotIndex = std::min(kArea.iMinPlotIndex, iI);
		kArea.iMinX = std::min(kArea.iMinX, pLoopPlot->getX_INLINE());
		kArea.iMaxX = std::max(kArea.iMaxX, pLoopPlot->getX_INLINE());
		kArea.iMinY = std::min(kArea.iMinY, pLoopPlot->getY_INLINE());
		kArea.iMaxY = std::max(kArea.iMaxY, pLoopPlot->getY_INLINE());
	}

	// With no landmass of the minimum size (an extreme archipelago), every land area follows the rules itself
	int iNumBig = 0;
	for (size_t i = 0; i < aAreas.size(); i++)
	{
		if (aAreas[i].bBig)
		{
			iNumBig++;
		}
	}

	bool bAllBig = (iNumBig == 0);
	if (bAllBig)
	{
		for (size_t i = 0; i < aAreas.size(); i++)
		{
			aAreas[i].bBig = true;
		}
	}

	// Starting plots
	std::vector<BarbarianRegionStart> aStarts;
	for (int iI = 0; iI < MAX_CIV_PLAYERS; iI++)
	{
		CvPlayer& kPlayer = GET_PLAYER((PlayerTypes) iI);
		CvPlot* pStartingPlot = kPlayer.getStartingPlot();
		if (pStartingPlot == NULL)
		{
			continue;
		}

		std::map<int, int>::iterator it = aiAreaIndex.find(pStartingPlot->getArea());
		if (it == aiAreaIndex.end())
		{
			continue;
		}

		BarbarianRegionArea& kArea = aAreas[it->second];
		BarbarianRegionStart kStart;
		kStart.pPlot = pStartingPlot;
		kStart.iArea = it->second;

		int iCivStyle = GC.getCivilizationInfo(kPlayer.getCivilizationType()).getUnitArtStyleType();
		if (iAfricanStyle >= 0 && iCivStyle == iAfricanStyle)
		{
			kArea.iAfrican++;
			kStart.iKind = BARBARIAN_REGION_AFRICAN;
		}
		else if (iNewWorldStyle >= 0 && iCivStyle == iNewWorldStyle)
		{
			kArea.iNewWorld++;
			kStart.iKind = BARBARIAN_REGION_NEW_WORLD;
		}
		else
		{
			kArea.iOther++;
			kStart.iKind = BARBARIAN_REGION_EURASIAN;

			if (iAsianStyle >= 0 && GC.isBarbarianRegionAsianCivUnitArtStyle(iCivStyle))
			{
				kArea.iAsian++;
				kStart.iKind = BARBARIAN_REGION_ASIAN;
			}
		}

		if (kArea.bBig)
		{
			aStarts.push_back(kStart);
		}
	}

	// Eurasia: the landmass where the most other civs start (ties: more starts in total, then the lower area ID)
	int iEurasia = -1;
	for (int i = 0; i < (int) aAreas.size(); i++)
	{
		const BarbarianRegionArea& k = aAreas[i];
		if (!k.bBig || k.iOther <= 0)
		{
			continue;
		}

		if (iEurasia >= 0)
		{
			const BarbarianRegionArea& b = aAreas[iEurasia];
			if (k.iOther < b.iOther || (k.iOther == b.iOther && (k.getNumStarts() < b.getNumStarts() || (k.getNumStarts() == b.getNumStarts() && k.pArea->getID() > b.pArea->getID()))))
			{
				continue;
			}
		}

		iEurasia = i;
	}

	if (iEurasia >= 0)
	{
	}

	// Landmasses with starts: New World if only New World civs start there
	int iNumNewWorld = 0;
	for (int i = 0; i < (int) aAreas.size(); i++)
	{
		BarbarianRegionArea& k = aAreas[i];
		if (k.bBig && k.getNumStarts() > 0 && k.iAfrican == 0 && k.iOther == 0)
		{
			k.iKind = BARBARIAN_REGION_NEW_WORLD;
			k.iStyle = iNewWorldStyle;
			iNumNewWorld++;
		}
	}

	// African: the landmass other than Eurasia with the most African starts (ties: fewer other starts, lower ID)
	int iAfrica = -1;
	for (int i = 0; i < (int) aAreas.size(); i++)
	{
		const BarbarianRegionArea& k = aAreas[i];
		if (!k.bBig || k.iKind == BARBARIAN_REGION_NEW_WORLD || i == iEurasia || k.iAfrican <= 0)
		{
			continue;
		}

		if (iAfrica >= 0)
		{
			const BarbarianRegionArea& b = aAreas[iAfrica];
			if (k.iAfrican < b.iAfrican || (k.iAfrican == b.iAfrican && (k.iOther > b.iOther || (k.iOther == b.iOther && k.pArea->getID() > b.pArea->getID()))))
			{
				continue;
			}
		}

		iAfrica = i;
	}

	if (iAfrica >= 0)
	{
		aAreas[iAfrica].iKind = BARBARIAN_REGION_AFRICAN;
		aAreas[iAfrica].iStyle = iAfricanStyle;
	}

	// Tiles of landmasses with starts. On a Eurasian one with African starts, tiles nearer an African start than any
	// other start of that landmass are African; on a Eurasian or African one with Asian starts, tiles nearer an Asian
	// start than any other start of that landmass are Asian.
	std::vector<int> aiTileKind(numPlotsINLINE(), -1);
	std::vector<int> aiTileStyle(numPlotsINLINE(), FORCED_UNIT_ARTSTYLE_NONE);
	std::vector<CvPlot*> apStartedCoast;

	for (int i = 0; i < (int) aAreas.size(); i++)
	{
		BarbarianRegionArea& k = aAreas[i];
		if (!k.bBig || k.getNumStarts() <= 0)
		{
			continue;
		}

		bool bSplit = ((k.iKind == BARBARIAN_REGION_EURASIAN && (k.iAfrican > 0 || k.iAsian > 0)) || (k.iKind == BARBARIAN_REGION_AFRICAN && k.iAsian > 0));

		for (size_t p = 0; p < k.apPlots.size(); p++)
		{
			CvPlot* pLoopPlot = k.apPlots[p];
			int iKind = k.iKind;

			if (bSplit)
			{
				int iAfricanDistance = MAX_INT;
				int iAsianDistance = MAX_INT;
				int iOtherDistance = MAX_INT;

				for (size_t s = 0; s < aStarts.size(); s++)
				{
					if (aStarts[s].iArea != i)
					{
						continue;
					}

					int iDistance = plotDistance(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), aStarts[s].pPlot->getX_INLINE(), aStarts[s].pPlot->getY_INLINE());
					if (aStarts[s].iKind == BARBARIAN_REGION_AFRICAN)
					{
						iAfricanDistance = std::min(iAfricanDistance, iDistance);
					}
					else if (aStarts[s].iKind == BARBARIAN_REGION_ASIAN)
					{
						iAsianDistance = std::min(iAsianDistance, iDistance);
					}
					else
					{
						iOtherDistance = std::min(iOtherDistance, iDistance);
					}
				}

				if (k.iKind == BARBARIAN_REGION_EURASIAN && iAfricanDistance < iAsianDistance && iAfricanDistance < iOtherDistance)
				{
					iKind = BARBARIAN_REGION_AFRICAN;
					k.iNearAfricanTiles++;
				}
				else if (iAsianDistance < iAfricanDistance && iAsianDistance < iOtherDistance)
				{
					iKind = BARBARIAN_REGION_ASIAN;
				}
			}

			int iPlotIndex = plotNumINLINE(pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE());
			aiTileKind[iPlotIndex] = iKind;
			aiTileStyle[iPlotIndex] = aiKindStyle[iKind];

			if (pLoopPlot->isCoastalLand(0))
			{
				apStartedCoast.push_back(pLoopPlot);
			}
		}
	}

	// Landmasses without starts, largest first (ties: lower ID)
	std::vector<int> aiEmpty;
	for (int i = 0; i < (int) aAreas.size(); i++)
	{
		const BarbarianRegionArea& k = aAreas[i];
		if (!k.bBig || k.getNumStarts() > 0)
		{
			continue;
		}

		std::vector<int>::iterator it = aiEmpty.begin();
		while (it != aiEmpty.end() && (aAreas[*it].iTiles > k.iTiles || (aAreas[*it].iTiles == k.iTiles && aAreas[*it].pArea->getID() < k.pArea->getID())))
		{
			++it;
		}
		aiEmpty.insert(it, i);
	}

	size_t iNextEmpty = 0;

	// A Eurasian landmass split around African starts already gives Africa a place
	bool bAnyNearAfricanTiles = false;
	for (size_t i = 0; i < aAreas.size(); i++)
	{
		if (aAreas[i].iNearAfricanTiles > 0)
		{
			bAnyNearAfricanTiles = true;
			break;
		}
	}

	if (iAfrica < 0 && !bAnyNearAfricanTiles && !aiEmpty.empty() && iNumNewWorld + (int) aiEmpty.size() >= 2)
	{
		iAfrica = aiEmpty[0];
		aAreas[iAfrica].iKind = BARBARIAN_REGION_AFRICAN;
		aAreas[iAfrica].iStyle = iAfricanStyle;
		iNextEmpty = 1;
	}

	int iNumGuaranteed = 0;
	for (; iNextEmpty < aiEmpty.size(); iNextEmpty++)
	{
		BarbarianRegionArea& k = aAreas[aiEmpty[iNextEmpty]];

		if (iNumGuaranteed < iGuaranteedNewWorld)
		{
			iNumGuaranteed++;
			k.iKind = BARBARIAN_REGION_NEW_WORLD;
			k.iStyle = iNewWorldStyle;
		}
		else if (isRegionCoinHeads(k) || apStartedCoast.empty())
		{
			k.iKind = BARBARIAN_REGION_NEW_WORLD;
			k.iStyle = iNewWorldStyle;
		}
		else
		{
			int iDistance;
			const CvPlot* pNearest = apStartedCoast[findNearestRegionPlot(k.apPlots, apStartedCoast, iDistance)];
			int iNearestIndex = plotNumINLINE(pNearest->getX_INLINE(), pNearest->getY_INLINE());
			k.iKind = aiTileKind[iNearestIndex];
			k.iStyle = aiTileStyle[iNearestIndex];
		}
	}

	for (size_t e = 0; e < aiEmpty.size(); e++)
	{
		const BarbarianRegionArea& k = aAreas[aiEmpty[e]];
		for (size_t p = 0; p < k.apPlots.size(); p++)
		{
			int iPlotIndex = plotNumINLINE(k.apPlots[p]->getX_INLINE(), k.apPlots[p]->getY_INLINE());
			aiTileKind[iPlotIndex] = k.iKind;
			aiTileStyle[iPlotIndex] = k.iStyle;
		}
	}

	// Small islands copy the nearest landmass tile
	if (!bAllBig)
	{
		std::vector<CvPlot*> apLandmassCoast;
		for (size_t i = 0; i < aAreas.size(); i++)
		{
			if (!aAreas[i].bBig)
			{
				continue;
			}

			for (size_t p = 0; p < aAreas[i].apPlots.size(); p++)
			{
				if (aAreas[i].apPlots[p]->isCoastalLand(0))
				{
					apLandmassCoast.push_back(aAreas[i].apPlots[p]);
				}
			}
		}

		for (size_t i = 0; i < aAreas.size(); i++)
		{
			BarbarianRegionArea& k = aAreas[i];
			if (k.bBig || apLandmassCoast.empty())
			{
				continue;
			}

			int iDistance;
			const CvPlot* pNearest = apLandmassCoast[findNearestRegionPlot(k.apPlots, apLandmassCoast, iDistance)];
			int iNearestIndex = plotNumINLINE(pNearest->getX_INLINE(), pNearest->getY_INLINE());
			k.iKind = aiTileKind[iNearestIndex];
			k.iStyle = aiTileStyle[iNearestIndex];

			for (size_t p = 0; p < k.apPlots.size(); p++)
			{
				int iPlotIndex = plotNumINLINE(k.apPlots[p]->getX_INLINE(), k.apPlots[p]->getY_INLINE());
				aiTileKind[iPlotIndex] = k.iKind;
				aiTileStyle[iPlotIndex] = k.iStyle;
			}
		}
	}

	// Store
	for (int iI = 0; iI < numPlotsINLINE(); iI++)
	{
		plotByIndexINLINE(iI)->setBarbarianRegionStyle(aiTileStyle[iI]);
	}

	for (size_t i = 0; i < aAreas.size(); i++)
	{
		const BarbarianRegionArea& k = aAreas[i];
		k.pArea->setBarbarianUnitArtStyle(k.iStyle);
	}
}
// MOD - END - RI - Barbarian Regional Art Styles


void CvMap::resetPathDistance()
{
	gDLL->getFAStarIFace()->ForceReset(&GC.getStepFinder());
}


int CvMap::calculatePathDistance(CvPlot *pSource, CvPlot *pDest)
{
	FAStarNode* pNode;

	if (pSource == NULL || pDest == NULL)
	{
		return -1;
	}

	if (gDLL->getFAStarIFace()->GeneratePath(&GC.getStepFinder(), pSource->getX_INLINE(), pSource->getY_INLINE(), pDest->getX_INLINE(), pDest->getY_INLINE(), false, 0, true))
	{
		pNode = gDLL->getFAStarIFace()->GetLastNode(&GC.getStepFinder());

		if (pNode != NULL)
		{
			return pNode->m_iData1;
		}
	}

	return -1; // no passable path exists
}


// MOD - Fort indexing

void CvMap::insertFort(XYCoords xy)
{
	// MOD - START - RI - Fort Index Order
	// Keep map order, as rebuildFortIndex gives after a load: AI ties between forts go to the first in the list
	//m_forts.insertAtEnd(xy);
	CLLNode<XYCoords>* pNode = m_forts.tail();
	while (pNode != NULL && xy < pNode->m_data)
	{
		pNode = m_forts.prev(pNode);
	}
	if (pNode != NULL)
	{
		m_forts.insertAfter(xy, pNode);
	}
	else
	{
		m_forts.insertAtBeginning(xy);
	}
	// MOD - END - RI - Fort Index Order
}

void CvMap::deleteFort(XYCoords xy)
{
	CLLNode<XYCoords>* pFortsNode = headFortsNode();

	while (pFortsNode != NULL)
	{
		if (pFortsNode->m_data.iX == xy.iX && pFortsNode->m_data.iY == xy.iY)
		{
			deleteFortsNode(pFortsNode);
			return;
		}
		else
		{
			pFortsNode = nextFortsNode(pFortsNode);
		}
	}

	FAssertMsg(false, "Attempted to remove fort plot, but it doesn't exist in the list");
}

CLLNode<XYCoords>* CvMap::deleteFortsNode(CLLNode<XYCoords>* pNode)
{
	CLLNode<XYCoords>* pPlotNode;

	pPlotNode = m_forts.deleteNode(pNode);

	return pPlotNode;
}


CLLNode<XYCoords>* CvMap::nextFortsNode(CLLNode<XYCoords>* pNode) const
{
	return m_forts.next(pNode);
}


int CvMap::getLengthForts() const
{
	return m_forts.getLength();
}


CLLNode<XYCoords>* CvMap::headFortsNode() const
{
	return m_forts.head();
}

void CvMap::rebuildFortIndex() 
{
	m_forts.clear();

	for (int iI = 0; iI < numPlotsINLINE(); iI++)
	{
		CvPlot* pLoopPlot = plotByIndexINLINE(iI);
		
		if (pLoopPlot != NULL)
		{
			ImprovementTypes eImprovement = pLoopPlot->getImprovementType();
			if (eImprovement != NO_IMPROVEMENT)
			{
				if (GC.getImprovementInfo(eImprovement).isActsAsCity())
				{
					XYCoords xy;
					xy.iX = pLoopPlot->getX_INLINE();
					xy.iY = pLoopPlot->getY_INLINE();
					insertFort(xy);
				}
			}
		}
	}
}

// MOD - END - Fort indexing

/************************************************************************************************/
/* BETTER_BTS_AI_MOD                      08/21/09                                jdog5000      */
/*                                                                                              */
/* Efficiency                                                                                   */
/************************************************************************************************/
// Plot danger cache
void CvMap::invalidateActivePlayerSafeRangeCache()
{
	PROFILE_FUNC();

	for (int iI = 0; iI < numPlotsINLINE(); iI++)
	{
		CvPlot* pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if (pLoopPlot)
			pLoopPlot->setActivePlayerSafeRangeCache(-1);
	}
}


void CvMap::invalidateBorderDangerCache(TeamTypes eTeam)
{
	PROFILE_FUNC();

	int iI;
	CvPlot* pLoopPlot;

	for( iI = 0; iI < numPlotsINLINE(); iI++ )
	{
		pLoopPlot = GC.getMapINLINE().plotByIndexINLINE(iI);

		if( pLoopPlot != NULL )
		{
			pLoopPlot->setBorderDangerCache(eTeam, false);
		}
	}
}
/************************************************************************************************/
/* BETTER_BTS_AI_MOD                       END                                                  */
/************************************************************************************************/


//
// read object from a stream
// used during load
//
void CvMap::read(FDataStreamBase* pStream)
{
	CvMapInitData defaultMapData;

	// Init data before load
	reset(&defaultMapData);

	uint uiFlag=0;
	pStream->Read(&uiFlag);	// flags for expansion

	pStream->Read(&m_iGridWidth);
	pStream->Read(&m_iGridHeight);
	pStream->Read(&m_iLandPlots);
	pStream->Read(&m_iOwnedPlots);
	pStream->Read(&m_iTopLatitude);
	pStream->Read(&m_iBottomLatitude);
	pStream->Read(&m_iNextRiverID);

	pStream->Read(&m_bWrapX);
	pStream->Read(&m_bWrapY);

	FAssertMsg((0 < GC.getNumBonusInfos()), "GC.getNumBonusInfos() is not greater than zero but an array is being allocated");
	pStream->Read(GC.getNumBonusInfos(), m_paiNumBonus);
	pStream->Read(GC.getNumBonusInfos(), m_paiNumBonusOnLand);

	if (numPlotsINLINE() > 0)
	{
		m_pMapPlots = new CvPlot[numPlotsINLINE()];
		int iI;
		for (iI = 0; iI < numPlotsINLINE(); iI++)
		{
			m_pMapPlots[iI].read(pStream);
		}
	}

	// call the read of the free list CvArea class allocations
	ReadStreamableFFreeListTrashArray(m_areas, pStream);

	setup();
	// MOD - START - Fort indexing
	rebuildFortIndex();
	// MOD - END - Fort indexing
}

// save object to a stream
// used during save
//
void CvMap::write(FDataStreamBase* pStream)
{
	uint uiFlag=0;
	pStream->Write(uiFlag);		// flag for expansion

	pStream->Write(m_iGridWidth);
	pStream->Write(m_iGridHeight);
	pStream->Write(m_iLandPlots);
	pStream->Write(m_iOwnedPlots);
	pStream->Write(m_iTopLatitude);
	pStream->Write(m_iBottomLatitude);
	pStream->Write(m_iNextRiverID);

	pStream->Write(m_bWrapX);
	pStream->Write(m_bWrapY);

	FAssertMsg((0 < GC.getNumBonusInfos()), "GC.getNumBonusInfos() is not greater than zero but an array is being allocated");
	pStream->Write(GC.getNumBonusInfos(), m_paiNumBonus);
	pStream->Write(GC.getNumBonusInfos(), m_paiNumBonusOnLand);

	int iI;	
	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		m_pMapPlots[iI].write(pStream);
	}

	// call the read of the free list CvArea class allocations
	WriteStreamableFFreeListTrashArray(m_areas, pStream);
}


//
// used for loading WB maps
//
void CvMap::rebuild(int iGridW, int iGridH, int iTopLatitude, int iBottomLatitude, bool bWrapX, bool bWrapY, WorldSizeTypes eWorldSize, ClimateTypes eClimate, SeaLevelTypes eSeaLevel, int iNumCustomMapOptions, CustomMapOptionTypes * aeCustomMapOptions)
{
	CvMapInitData initData(iGridW, iGridH, iTopLatitude, iBottomLatitude, bWrapX, bWrapY);

	// Set init core data
	GC.getInitCore().setWorldSize(eWorldSize);
	GC.getInitCore().setClimate(eClimate);
	GC.getInitCore().setSeaLevel(eSeaLevel);
	GC.getInitCore().setCustomMapOptions(iNumCustomMapOptions, aeCustomMapOptions);

	// Init map
	init(&initData);
}


//////////////////////////////////////////////////////////////////////////
// Protected Functions...
//////////////////////////////////////////////////////////////////////////

void CvMap::calculateAreas()
{
	PROFILE("CvMap::calculateAreas");
	CvPlot* pLoopPlot;
	CvArea* pArea;
	int iArea;
	int iI;

	for (iI = 0; iI < numPlotsINLINE(); iI++)
	{
		pLoopPlot = plotByIndexINLINE(iI);
		gDLL->callUpdater();
		FAssertMsg(pLoopPlot != NULL, "LoopPlot is not assigned a valid value");

		if (pLoopPlot->getArea() == FFreeList::INVALID_INDEX)
		{
			pArea = addArea();
			pArea->init(pArea->getID(), pLoopPlot->isWater());

			iArea = pArea->getID();

			pLoopPlot->setArea(iArea);

			gDLL->getFAStarIFace()->GeneratePath(&GC.getAreaFinder(), pLoopPlot->getX_INLINE(), pLoopPlot->getY_INLINE(), -1, -1, pLoopPlot->isWater(), iArea);
		}
	}
}


// Private Functions...
