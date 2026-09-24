## MessageSpacing
##
## MOD - RI - Message Bullet Spacing
##
## The EXE draws a bullet directly in front of each event message with no gap.
## DLL messages get a leading space in CvDLLInterfaceIFaceBase::addMessage, but
## Python's CyInterface().addMessage is bound in the EXE and never reaches that
## wrapper. This module wraps the Python binding once so every Python caller gets
## the same leading space.
##
## Boost.Python classes accept attribute assignment, so replacing the method on
## the class covers every CyInterface() instance. The original is stored on the
## class, which survives Python module reloads, so a reload never wraps twice.

from CvPythonExtensions import CyInterface

def _addSpace(szString):
	if szString and szString[0] != " ":
		return " " + szString
	return szString

def install():
	if getattr(CyInterface, "_riOrigAddMessage", None) is not None:
		return
	origAddMessage = CyInterface.addMessage
	def addMessage(self, iPlayer, bForce, iLength, szString, *args):
		return origAddMessage(self, iPlayer, bForce, iLength, _addSpace(szString), *args)
	CyInterface._riOrigAddMessage = origAddMessage
	CyInterface.addMessage = addMessage

install()
