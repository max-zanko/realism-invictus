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
# Requires svn:keywords = Revision to be set on THIS file (TortoiseSVN -> Properties).
# Unexpanded in a fresh edit ("$Rev$"); SVN expands it to "$Rev$" on commit/update.
# The DLL reads getRevisionInt() once per session (CvGame::cacheCurrentRevision).
svnRevisionRaw = "$Rev$"

def _parseSvnKeyword(s):
	s = s.replace("$", "").strip()        # "Rev: 12345"  or  "Rev"
	if ":" in s:
		return s.split(":", 1)[1].strip() # "12345"
	return "unknown"

svnRevision = _parseSvnKeyword(svnRevisionRaw)

def getRevision():
	return svnRevision

def getRevisionInt():
	try:
		return int(svnRevision)
	except:
		return -1
