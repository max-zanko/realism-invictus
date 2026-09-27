#pragma once
#ifndef RI_MEM_DIAG_H
#define RI_MEM_DIAG_H

// MOD - START - RI - Memory diagnostics
/*	Address-space / heap / D3D-resource logging to RI_Memory.log, for chasing the
	32-bit memory-allocation-failure crashes on large maps. Gated by the GlobalDefine
	RI_MEMORY_DIAG (0 = off, 1 = address-space + heap snapshots, 2 = also D3D9
	resource-creation accounting via device-vtable hooks in SelfMod.cpp). Output
	also needs LoggingEnabled = 1 like every other gDLL->logMsg log.

	All sizes in the log are MB. "largest" (largest free address-space block) is
	the number that predicts an allocation failure; totals alone do not, because
	fragmentation can leave plenty free with no single block big enough. */
namespace RIMemDiag
{
	bool isEnabled();
	// XML post-load (startup): logs EXE/OS/heap header, first snapshot.
	void init();
	// One snapshot line tagged szWhere. iTurn < 0 = no game (skips paging info).
	void sample(const char* szWhere, int iTurn = -1);
	// Once per turn (CvGame::doTurn): sizes of the DLL containers that can grow turn by
	// turn (replay/player messages) and live object counts (units, cities, groups...).
	void logGameState(int iTurn);
	// Every CvGame::update: emits deferred after-save / after-load snapshots, a timed
	// snapshot every RI_MEMORY_DIAG_INTERVAL_SEC seconds (0 = off), and retries the
	// D3D hook install until the device exists. Cheap when idle.
	void onUpdate(int iTurn);
	// CvGame::read begin. Defers a second snapshot to the first update after load.
	void noteLoad();
	// CvGame::init begin (new game / scenario start): same as noteLoad. Installing
	// the D3D hooks here catches textures created while the new map's art loads.
	void noteGameInit();
	// CvGame::write begin. Outside an autosave bracket, defers a snapshot to the
	// next update so the EXE's post-write save work (compression, file I/O) is covered.
	void noteSaveWrite(int iTurn);
	// Bracket the end-of-turn AutoSave call in CvGame::doTurn.
	void autoSaveBegin(int iTurn);
	void autoSaveEnd(int iTurn);
}
// MOD - END - RI - Memory diagnostics

#endif
