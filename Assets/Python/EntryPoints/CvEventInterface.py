# Sid Meier's Civilization 4
# Copyright Firaxis Games 2005
#
# CvEventInterface.py
#
# These functions are App Entry Points from C++
# WARNING: These function names should not be changed
# WARNING: These functions can not be placed into a class
#
# No other modules should import this


# **********************************
# GJD modifications start here
# **********************************

import MessageSpacing  # MOD - RI - Message Bullet Spacing: wraps CyInterface.addMessage
import BugEventManager

eventManager = BugEventManager.BugEventManager()

def getEventManager():
	return eventManager

# **********************************
# GJD modifications end here
# **********************************

def onEvent(argsList):
	"""Called when a game event happens - return 1 if the event was consumed."""
	return getEventManager().handleEvent(argsList)

def applyEvent(argsList):
	context, playerID, netUserData, popupReturn = argsList
	return getEventManager().applyEvent(argsList)

def beginEvent(context, argsList = -1):
	return getEventManager().beginEvent(context, argsList)

def initAfterReload():
	"""
	Initialize BUG and fire the PythonReloaded event after the engine reloads the
	Python modules while the game is still running.

	The first time this module is loaded after the game launches, the global context
	is not yet ready, so BugInit.init() does nothing and we return - the normal
	PreGameStart/OnLoad path initializes BUG. When the modules are reloaded after a
	file change, however, init() runs fully and we rebuild the interface.

	The reload-specific handling (parking the cyclic collector to dodge the
	Objects/listobject.c:243 fault during the reload churn, and quieting verbose DEBUG
	dumps so the reinit stays fast) lives in BugInit.init() itself, so it applies to
	every caller of init() on a reload, not just this one. Here we only rebuild the
	main interface and fire PythonReloaded once init() has run.
	"""
	import BugPath
	if BugPath.isMac():
		return

	# Note: a live reload leaves sys.stdout/stderr as the engine's ASCII-only default
	# (the reset lands after this module finishes re-importing, so restoring it here
	# is clobbered). BugEventManager.handleEvent re-establishes the Redirect* wrappers
	# on subsequent game events instead - see the note there.

	import BugInit
	if not BugInit.init():
		# Initial launch (or PitBoss host): not a live reload.
		return

	try:
		import CvScreensInterface
		# CvScreensInterface imports CvEventInterface, so during a reload it may run us
		# before it has defined reinitMainInterface / rebuilt mainInterface. In that
		# partial-import case its module tail does the rebuild once it finishes.
		if hasattr(CvScreensInterface, "reinitMainInterface"):
			CvScreensInterface.reinitMainInterface()
	except:
		import BugUtil
		BugUtil.error("BugInit - failure rebuilding main interface after reloading Python modules")

	getEventManager().fireEvent("PythonReloaded")

initAfterReload()
