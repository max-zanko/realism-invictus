#CvModName.py

# modName also names the user data folder (My Games\Beyond the Sword\<modName>),
# so changing it moves every user's Settings. displayName is a label only.
modName = "Realism"
displayName = "Realism Invictus"
# Release name (e.g. "3.9"): set ONLY in a full release package hosted on SourceForge.
# Leave empty on SVN, where the version is the SVN revision (see getVersion).
modVersion = ""

civName = "BtS"
civVersion = "3.19"

def getName():
	return modName

def getDisplayName():
	return displayName

def getVersion():
	"""Release name for a full release, otherwise "SVN r<revision>"."""
	if modVersion:
		return modVersion
	if getRevisionInt() >= 0:
		return "SVN r" + svnRevision
	return "unknown version"

def getNameAndVersion():
	return modName + " " + getVersion()

def getDisplayNameAndVersion():
	return displayName + " " + getVersion()


def getCivName():
	return civName

def getCivVersion():
	return civVersion

def getCivNameAndVersion():
	return civName + " " + civVersion


# --- SVN revision tracking ---
# svnrev_stamp.py is rewritten by the Start-Commit hook (Tools/stamp_next_rev.py) to the
# revision THIS commit will become, then committed with it, so testers receive the right
# number on 'svn update'. It is versioned (travels over the wire); absent on non-SVN
# installs, where getRevision() -> "unknown".
try:
	import svnrev_stamp
	svnRevision = str(svnrev_stamp.REV)
except:
	svnRevision = "unknown"

def getRevision():
	return svnRevision

def getRevisionInt():
	try:
		return int(svnRevision)
	except:
		return -1
