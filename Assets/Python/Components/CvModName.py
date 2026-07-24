#CvModName.py

modName = "Realism"
displayName = "Realism"
modVersion = "3.2"

civName = "BtS"
civVersion = "3.19"

def getName():
	return modName

def getDisplayName():
	return displayName

def getVersion():
	return modVersion

def getNameAndVersion():
	return modName + " " + modVersion

def getDisplayNameAndVersion():
	return displayName + " " + modVersion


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
