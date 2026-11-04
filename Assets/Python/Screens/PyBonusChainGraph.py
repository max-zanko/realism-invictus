## Sid Meier's Civilization 4
##
## Resource Chain Graph
##
## MOD - RI - Resource Chain Chart
## Resource -> building -> resource. A building is a node when it produces a resource, either as a
## bonus converter (ProducesBonuses) or through FreeBonus; its inputs are the resources it consumes
## plus its resource prerequisites. Map resources in a chain also get the improvements that connect
## them (bBonusTrade) as extra starting points, one improvement node per resource so that a Mine does
## not tie Copper, Iron and Coal into one knot.
##
## Element ids, all in one graph:
##   resource      eBonus                                         [0, NB)
##   building      NB + eBuilding                                 [NB, NB + NBld)
##   improvement   NB + NBld + eImprovement * NB + eBonus         [NB + NBld, ...)
##
## Layout: every cell is 96px so resources show their art large; building and improvement buttons
## are drawn at 64px in the middle of their cell, and arrows are trimmed to the button edges. Only
## buildings that some playable civ can build are shown (Local Sources and the scenario-only variants
## are not).
##

from CvPythonExtensions import *
from PyPlayerDirectedAcyclicGraph import PyPlayerDirectedAcyclicGraph
from PyDirectedAcyclicGraph import Node

# globals
gc = CyGlobalContext()
ArtFileMgr = CyArtFileMgr()

CELL_SIZE = 96				# resource art (128px) drawn at 96
BUTTON_SIZE = 64			# building and improvement buttons keep their usual size, centred in the cell
BUTTON_INSET = (CELL_SIZE - BUTTON_SIZE) / 2
MIN_SPACING_X = 40
MAX_SPACING_X = 160
SPACING_Y = 12

def getBuildingOutputs(kBuilding):
	outputs = []
	if kBuilding.isBonusConverter():
		for i in range(kBuilding.getNumProducedBonuses()):
			outputs.append(kBuilding.getProducedBonusType(i))
	eFree = kBuilding.getFreeBonus()
	if eFree > -1 and kBuilding.getNumFreeBonuses() > 0 and eFree not in outputs:
		outputs.append(eFree)
	return outputs

def getBuildingInputs(kBuilding):
	inputs = []
	if kBuilding.isBonusConverter():
		for i in range(kBuilding.getNumConsumedBonuses()):
			inputs.append(kBuilding.getConsumedBonusType(i))
	for i in range(kBuilding.getNumPrereqAndBonuses()):
		inputs.append(kBuilding.getPrereqAndBonuses(i))
	for i in range(kBuilding.getNumPrereqOrBonuses()):
		inputs.append(kBuilding.getPrereqOrBonuses(i))
	return inputs

# Info data never changes in a session, so these are built once.
g_playableBuildings = None
g_chainBonuses = None
g_builtImprovements = {}

def isPlayableBuilding(eBuilding):
	"True if some playable civ has eBuilding in its building list"
	global g_playableBuildings
	if g_playableBuildings is None:
		playableBuildings = {}
		for eCiv in range(gc.getNumCivilizationInfos()):
			kCiv = gc.getCivilizationInfo(eCiv)
			if not kCiv.isPlayable():
				continue
			for eBuildingClass in range(gc.getNumBuildingClassInfos()):
				eLoopBuilding = kCiv.getCivilizationBuildings(eBuildingClass)
				if eLoopBuilding > -1:
					playableBuildings[eLoopBuilding] = True
		g_playableBuildings = playableBuildings
	return g_playableBuildings.has_key(eBuilding)

def getBuiltImprovements(eCiv):
	"Improvements that eCiv's builder units create directly (-1: the default unit of each class), in index order"
	# Upgrades are left out on purpose: the improvement a worker builds is the starting point
	# (Viking Fishing Boats, not the Flotilla and Fleet they grow into). Same source as the DLL's
	# Unique Improvements rule, which also counts upgrades.
	if not g_builtImprovements.has_key(eCiv):
		improvements = {}
		for eUnitClass in range(gc.getNumUnitClassInfos()):
			if eCiv > -1:
				eUnit = gc.getCivilizationInfo(eCiv).getCivilizationUnits(eUnitClass)
			else:
				eUnit = gc.getUnitClassInfo(eUnitClass).getDefaultUnitIndex()
			if eUnit < 0:
				continue
			kUnit = gc.getUnitInfo(eUnit)
			for eBuild in range(gc.getNumBuildInfos()):
				if kUnit.getBuilds(eBuild):
					eImprovement = gc.getBuildInfo(eBuild).getImprovement()
					if eImprovement > -1:
						improvements[eImprovement] = True
		builtImprovements = improvements.keys()
		builtImprovements.sort()
		g_builtImprovements[eCiv] = builtImprovements
	return g_builtImprovements[eCiv]

def isBonusInChain(eBonus):
	"True if eBonus is produced by, or feeds, a building that a playable civ can build and that produces a resource"
	global g_chainBonuses
	if g_chainBonuses is None:
		# Group resources that any playable building links together; as in the chart, a group needs
		# at least two resources to count as a chain (a building granting one resource alone does not)
		parent = {}
		def find(eBonus):
			while parent[eBonus] != eBonus:
				parent[eBonus] = parent[parent[eBonus]]
				eBonus = parent[eBonus]
			return eBonus
		for eBuilding in range(gc.getNumBuildingInfos()):
			if not isPlayableBuilding(eBuilding):
				continue
			kBuilding = gc.getBuildingInfo(eBuilding)
			outputs = getBuildingOutputs(kBuilding)
			if len(outputs) == 0:
				continue
			linked = []
			for eLoopBonus in outputs + getBuildingInputs(kBuilding):
				if eLoopBonus > -1 and eLoopBonus not in linked:
					linked.append(eLoopBonus)
					if not parent.has_key(eLoopBonus):
						parent[eLoopBonus] = eLoopBonus
			for eLoopBonus in linked[1:]:
				parent[find(eLoopBonus)] = find(linked[0])
		groupSizes = {}
		for eLoopBonus in parent.keys():
			eRoot = find(eLoopBonus)
			groupSizes[eRoot] = groupSizes.get(eRoot, 0) + 1
		chainBonuses = {}
		for eLoopBonus in parent.keys():
			if groupSizes[find(eLoopBonus)] >= 2:
				chainBonuses[eLoopBonus] = True
		g_chainBonuses = chainBonuses
	return g_chainBonuses.has_key(eBonus)

class PyBonusChainGraph(PyPlayerDirectedAcyclicGraph):
	"Resource Chain Graph"

	def __init__(self, container, szWidget):
		super(PyBonusChainGraph, self).__init__(container, szWidget)
		self.LAYOUT_STARTS = self.CHART_LAYOUT_STARTS	# MOD - RI - Best-of-N Layout

	def calculateLayout(self):
		super(PyBonusChainGraph, self).calculateLayout()

		self.ICON_SIZE = CELL_SIZE
		self.SPACING_Y = SPACING_Y

		# Spread the deepest chain across the panel width
		iDepth = 0
		for mGraph in self.mGraphs:
			iDepth = max(iDepth, mGraph.depth)
		if iDepth > 1:
			iSpacing = (self.GRAPH_W - 2 * self.MARGIN_X - iDepth * self.ICON_SIZE) / (iDepth - 1)
			self.SPACING_X = max(MIN_SPACING_X, min(MAX_SPACING_X, iSpacing))

	def getNumberOfElements(self):
		return gc.getNumBonusInfos() + gc.getNumBuildingClassInfos()

	# ---- element ids ----

	def isBonusElement(self, element):
		return element > -1 and element < gc.getNumBonusInfos()

	def isBuildingElement(self, element):
		return element >= gc.getNumBonusInfos() and element < gc.getNumBonusInfos() + gc.getNumBuildingInfos()

	def isImprovementElement(self, element):
		return element >= gc.getNumBonusInfos() + gc.getNumBuildingInfos()

	def isButtonElement(self, element):
		"Buildings and improvements: 64px buttons inset in their cell"
		return self.isBuildingElement(element) or self.isImprovementElement(element)

	def toBuilding(self, element):
		return element - gc.getNumBonusInfos()

	def improvementElement(self, eImprovement, eBonus):
		return gc.getNumBonusInfos() + gc.getNumBuildingInfos() + eImprovement * gc.getNumBonusInfos() + eBonus

	def toImprovement(self, element):
		return (element - gc.getNumBonusInfos() - gc.getNumBuildingInfos()) / gc.getNumBonusInfos()

	def toImprovementBonus(self, element):
		return (element - gc.getNumBonusInfos() - gc.getNumBuildingInfos()) % gc.getNumBonusInfos()

	# ---- civ context ----

	def getContextCivilization(self):
		"Civilization whose buildings and improvements are shown; -1 for the defaults"
		if self.getPlayer() > -1:
			return gc.getPlayer(self.getPlayer()).getCivilizationType()
		return self.getCivilization()

	def translateBuildingClass(self, eBuildingClass):
		eCiv = self.getContextCivilization()
		if eCiv > -1:
			return gc.getCivilizationInfo(eCiv).getCivilizationBuildings(eBuildingClass)
		# The class default, unless no playable civ builds it (Local Sources: every civ maps it to NONE)
		eBuilding = gc.getBuildingClassInfo(eBuildingClass).getDefaultBuildingIndex()
		if eBuilding > -1 and not isPlayableBuilding(eBuilding):
			return -1
		return eBuilding

	def translateElement(self, k):
		"Performs any translation necessary for the given element id"
		iNumBonuses = gc.getNumBonusInfos()
		if k < iNumBonuses:
			return k
		eBuilding = self.translateBuildingClass(k - iNumBonuses)
		if eBuilding < 0:
			return -1
		return iNumBonuses + eBuilding

	def getElementType(self, element):
		"Returns the type of the element with the specified id"
		if self.isImprovementElement(element):
			return gc.getImprovementInfo(self.toImprovement(element)).getType() + "/" + gc.getBonusInfo(self.toImprovementBonus(element)).getType()
		if self.isBuildingElement(element):
			return gc.getBuildingInfo(self.toBuilding(element)).getType()
		return gc.getBonusInfo(element).getType()

	# ---- graph ----

	def addGraphEdges(self, graph):
		for element in graph.keys():
			if not self.isBuildingElement(element):
				continue
			kBuilding = gc.getBuildingInfo(self.toBuilding(element))
			outputs = getBuildingOutputs(kBuilding)
			if len(outputs) == 0:
				continue	# resource prerequisites alone don't put a building in a chain
			for eBonus in outputs:
				self.addEdge(graph, element, eBonus)
			for eBonus in getBuildingInputs(kBuilding):
				if eBonus > -1 and eBonus not in outputs:
					self.addEdge(graph, eBonus, element)

		self.addImprovementSources(graph)

		# A chain needs at least two resources: drop pieces like Automobile Company -> Cars
		seen = {}
		for start in graph.keys():
			if seen.has_key(start):
				continue
			component = []
			stack = [start]
			seen[start] = True
			while len(stack) > 0:
				element = stack.pop()
				component.append(element)
				node = graph[element]
				for neighbour in node.connectsTo | node.connectsFrom:
					if not seen.has_key(neighbour):
						seen[neighbour] = True
						stack.append(neighbour)
			iResources = 0
			for element in component:
				if self.isBonusElement(element):
					iResources += 1
			if iResources < 2:
				for element in component:
					del graph[element]

	def addImprovementSources(self, graph):
		"Give each resource already linked to a building the improvements that connect it, as start nodes"
		improvements = getBuiltImprovements(self.getContextCivilization())
		for eBonus in graph.keys():
			if not self.isBonusElement(eBonus):
				continue
			node = graph[eBonus]
			if len(node.connectsTo) == 0 and len(node.connectsFrom) == 0:
				continue	# not in any chain
			classesShown = {}
			for eImprovement in improvements:
				kImprovement = gc.getImprovementInfo(eImprovement)
				if not kImprovement.isImprovementBonusTrade(eBonus):
					continue
				# One improvement per class and resource: Farm stands in for the slave, mechanized and national farms
				eClass = kImprovement.getImprovementClassType()
				if eClass > -1:
					if classesShown.has_key(eClass):
						continue
					classesShown[eClass] = True
				element = self.improvementElement(eImprovement, eBonus)
				graph[element] = Node()
				self.addEdge(graph, element, eBonus)

	# ---- drawing ----

	def drawElement(self, screen, element, xPos, yPos):
		szName = self.record(self.GRAPH_BUTTON_ID + str(element))
		if self.isImprovementElement(element):
			eImprovement = self.toImprovement(element)
			screen.setImageButtonAt(szName, self.GRAPH_ID, gc.getImprovementInfo(eImprovement).getButton(), xPos + BUTTON_INSET, yPos + BUTTON_INSET, BUTTON_SIZE, BUTTON_SIZE, WidgetTypes.WIDGET_PEDIA_JUMP_TO_IMPROVEMENT, eImprovement, 1)
		elif self.isBuildingElement(element):
			eBuilding = self.toBuilding(element)
			screen.setImageButtonAt(szName, self.GRAPH_ID, gc.getBuildingInfo(eBuilding).getButton(), xPos + BUTTON_INSET, yPos + BUTTON_INSET, BUTTON_SIZE, BUTTON_SIZE, WidgetTypes.WIDGET_PEDIA_JUMP_TO_BUILDING, eBuilding, 1)
		else:
			screen.setImageButtonAt(szName, self.GRAPH_ID, gc.getBonusInfo(element).getButton(), xPos, yPos, CELL_SIZE, CELL_SIZE, WidgetTypes.WIDGET_PEDIA_JUMP_TO_BONUS, element, 1)

	def drawElementArrows(self, screen, mGraph, offset, element):
		# As the base, but building and improvement buttons are inset in their cell: start their outgoing
		# arrows at the button's right edge and end incoming ones at the left edge. drawArrow adds a full
		# cell to the source x and subtracts 8 from the target x, so shift the cell positions it is given.
		toNode = mGraph.graph[element]
		for fromElement in toNode.connectsFrom:
			fromNode = mGraph.graph[fromElement]
			posFrom = self.getPosition(fromNode.x, fromNode.y, offset)
			posTo = self.getPosition(toNode.x, toNode.y, offset)
			if self.isButtonElement(fromElement):
				posFrom = (posFrom[0] - BUTTON_INSET, posFrom[1])
			if self.isButtonElement(element):
				posTo = (posTo[0] + BUTTON_INSET, posTo[1])
			self.drawArrow(screen, posFrom, posTo, fromElement < 0, element < 0)

	def elementToString(self, element):
		return self.getElementType(element) + ":%d"%(element, )
