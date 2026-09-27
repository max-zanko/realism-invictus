## RIGraphicalPaging
##
## Pushes the RIRENDER__GraphicalPaging BUG option (Realism Render.xml, RI Graphics
## tab) into the DLL's cached Graphical Paging flag, read by CvGame::updateGraphicalPaging.
##
## The option used to live in the user profile's FROZEN_ANIMATIONS slot. RI must keep
## that slot off, and the EXE's own profile writes stored the off over the paging value,
## so the setting never survived a restart. BUG keeps it in its own INI instead.
##
## Wired in Realism Render.xml: init() via <init>, onChange() via the option's <change>.

from CvPythonExtensions import CyGlobalContext
import BugOptions

def init():
	CyGlobalContext().setGraphicOptionGraphicalPaging(
		BugOptions.getOption("RIRENDER__GraphicalPaging").getValue())

def onChange(option, value):
	CyGlobalContext().setGraphicOptionGraphicalPaging(value)
