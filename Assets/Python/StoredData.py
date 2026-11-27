# Stored Data for Realism Invictus, implemented by AbsintheRed
# Based on the StoredData mechanics in the RFC-style mods
# We can easily store all kinds of various data here which is preserved between saves/loads of a given game

from CvPythonExtensions import *
import CvUtil
import cPickle as pickle

# globals
gc = CyGlobalContext()

class StoredData:

	def __init__(self):
		self.setup()

	def load(self):
		'Loads and unpickles script data'
		#self.scriptDict = pickle.loads(gc.getGame().getScriptData())
		self.setup()	# RI - City Variety Record: start from defaults so a key the save lacks doesn't keep the previous game's value
		self.scriptDict.update(pickle.loads(gc.getPlayer(0).getScriptData()))
		print ("AR scriptdata on load", self.scriptDict)

	def save(self):
		'Pickles and saves script data'
		#gc.getGame().setScriptData(pickle.dumps(self.scriptDict))
		gc.getPlayer(0).setScriptData(pickle.dumps(self.scriptDict))
		print ("AR scriptdata on save", self.scriptDict)

	def setup(self):
		'Initialise the global script data dictionary for usage'
		self.scriptDict = {
			'lUsedCityNames': [],
			'dCityNameVarieties': {},	# RI - City Variety Record: city name -> variety key ("-1" = none) of the list entry it was picked from
			}

	### All read/write functions go here so that pickling is only done on load & preSave

	# from DynamicCityNaming.py
	def setUsedCityNames( self, lNewList ):
		self.scriptDict['lUsedCityNames'] = lNewList

	def getUsedCityNames( self ):
		return self.scriptDict['lUsedCityNames']

	# RI - City Variety Record
	def setCityNameVariety( self, sName, sVariety ):
		self.scriptDict['dCityNameVarieties'][sName] = sVariety

	def getCityNameVariety( self, sName ):
		return self.scriptDict['dCityNameVarieties'].get(sName)

### All modules import the following single instance, not the class
sd = StoredData()