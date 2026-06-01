/**********************************************************************

File:		CvBugOptions.cpp
Author:		EmperorFool
Created:	2009-01-21

		Copyright (c) 2009 The BUG Mod. All rights reserved.

**********************************************************************/

// This file has been edited for K-Mod

#include "CvGameCoreDLL.h"
#include "CyArgsList.h"
#include "CvDLLPythonIFaceBase.h"
#include "FVariableSystem.h"

#include "CvBugOptions.h"

bool getDefineBOOL(const char* xmlKey, bool bDefault)
{
	int iResult = 0;
	if (GC.getDefinesVarSystem()->GetValue(xmlKey, iResult))
	{
		return iResult != 0;
	}
	else
	{
		return bDefault;
	}
}

int getDefineINT(const char* xmlKey, int iDefault)
{
	int iResult = 0;
	if (GC.getDefinesVarSystem()->GetValue(xmlKey, iResult))
	{
		return iResult;
	}
	else
	{
		return iDefault;
	}
}


bool getBugOptionBOOL(const char* id, bool bDefault, const char* xmlKey)
{
	CyArgsList argsList;
	// Pre-seed with the default so a failed Python call (e.g. BUG not yet
	// initialized, as at the front-end Civilopedia) returns bDefault rather
	// than always false.
	long lResult = bDefault ? 1 : 0;

	argsList.add(id);
	argsList.add(bDefault);

	gDLL->getPythonIFace()->callFunction(PYBugOptionsModule, "getOptionBOOL", argsList.makeFunctionArgs(), &lResult);

	return lResult != 0;
}

int getBugOptionINT(const char* id, int iDefault, const char* xmlKey)
{
	CyArgsList argsList;
	// Pre-seed with the default so a failed Python call (e.g. BUG not yet
	// initialized, as at the front-end Civilopedia) returns iDefault rather
	// than always 0. Without this, the Anisotropy option read by
	// loadRenderTuning() came back 0 -> aniso off, on Main-Menu Pedia.
	long lResult = iDefault;

	argsList.add(id);
	argsList.add(iDefault);

	gDLL->getPythonIFace()->callFunction(PYBugOptionsModule, "getOptionINT", argsList.makeFunctionArgs(), &lResult);

	return lResult;
}

CvString getBugOptionSTRING(const char* id, const char* szDefault, const char* xmlKey)
{
	CyArgsList argsList;
	// Pre-seed with the default so a failed Python call (e.g. BUG not yet
	// initialized) still returns szDefault rather than an empty string.
	CvString szResult = szDefault;

	argsList.add(id);
	argsList.add(szDefault);

	gDLL->getPythonIFace()->callFunction(PYBugOptionsModule, "getOptionSTRING", argsList.makeFunctionArgs(), &szResult);

	return szResult;
}
