## BugInit
##
## Initializes the BUG core and loads all of the mods.
##
## Called by BugEventManager during "OnLoad" and "PreGameStart" events.
##
## Copyright (c) 2008 The BUG Mod.
##
## Author: EmperorFool

from CvPythonExtensions import *
import BugConfig
import BugCore
import BugPath
import BugUtil

g_initRunning = False
g_initDone = False

g_initQueue = []

def init():
	"""Performs the one-time initialization of the BUG core and all mods."""
	global g_initDone
	if g_initDone:
		BugUtil.debug("BugInit - init() already complete")
		return
	if not CyGame().isFinalInitialized():
		BugUtil.debug("BugInit - game not fully initialized")
		return
	# K-Mod. Don't use any BUG features if this is a PitBoss server.
	if CyGame().isPitbossHost():
		BugUtil.debug("BugInit - BUG disabled for PitBoss host")
		return
	# K-Mod end
	global g_initRunning
	if g_initRunning:
		BugUtil.warn("BugInit - init() already running")
		return
	g_initRunning = True

	# Detect a live Python reload vs. the first init of the process. `sys` survives the
	# engine's module reloads (g_initDone, a module global, does not), so a flag stashed
	# there tells us this init is re-running because a .py was edited mid-game. On a
	# reload we (1) park the cyclic collector - it faults (Objects/listobject.c:243)
	# when it fires during the reload's churn - and (2) raise the log level so the heavy
	# per-unit/-tech DEBUG dumps in components like UnitUtil short-circuit; their
	# Boost.Python arguments are otherwise evaluated even when the line is never written,
	# which alone can stall a reload for 10+ seconds. Both are scoped to reload only -
	# a normal game start/load runs this with bReload False and is untouched. Restored
	# in finally.
	import sys
	bReload = getattr(sys, "_bugHasInitedOnce", False)
	sys._bugHasInitedOnce = True
	savedLogLevel = BugUtil.minimumLogLevel
	if bReload:
		import gc
		gc.disable()
		if BugUtil.minimumLogLevel < BugUtil.WARN:
			BugUtil.minimumLogLevel = BugUtil.WARN
	try:
		BugUtil.debug("BugInit - initializing...")
		timer = BugUtil.Timer("BUG init")

		BugPath.init()
		timer.log("init paths").start()

		loadMod("init")
		BugCore.initDone()
		timer.log("read configs").start()

		callInits()
		timer.log("call inits/events")

		timer.logTotal()

		g_initDone = True
	finally:
		g_initRunning = False
		BugUtil.minimumLogLevel = savedLogLevel
		if bReload:
			try:
				import gc
				gc.collect()
			except:
				pass
	return True

def loadMod(name):
	"""Load the given mod from its XML file using a custom parser."""
	path = BugPath.findAssetFile(name + ".xml", "Config")
	if path:
		BugUtil.debug("BugInit - loading mod %s...", name)
		parser = BugConfig.ConfigParser()
		timer = BugUtil.Timer("load mod")
		try:
			parser.parse(path)
		finally:
			timer.log(name)
	else:
		BugUtil.error("BugInit - cannot find XML file for mod %s", name)

def addInit(name, function):
	"""
	Calls function after all mods are loaded.
	
	If all mods have been loaded, the function is called immediately.
	Modules should use this function to setup a one-time initialization function
	that requires an initialized CyGlobalContext.
	
	name - short descriptive string used in debug messages, typically the module's name
	function - the function to call
	
	Use BugUtil.getFunction() to pass arguments to your function.
	"""
	g_initQueue.append((name, function))
	if g_initDone:
		callInits()

def callInits():
	"""Calls all of the stored init functions in the order they were added."""
	BugUtil.debug("BugInit - calling init functions...")
	while g_initQueue:
		name, func = g_initQueue.pop(0)
		try:
			func()
		except:
			BugUtil.trace("BugInit - init '%s' failed" % name)
