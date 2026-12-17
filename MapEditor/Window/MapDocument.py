from pathlib           import Path
from PySide6.QtCore    import QObject, Signal
from Map.MapFile       import MapFileError, buildMapText, parseMapText, readFileText, writeFileText
from Map.MapValidation import MapProblem, findMapProblems, hasErrors
from Map.MemoryMap     import DataBlock, MemoryMap, copyWithBlock
from Map.Releases      import ReleaseHistory, findReleaseProblems, readReleaseHistory

MAX_UNDO_STEPS = 100

# The block index used when no block is selected
NO_BLOCK = -1

# The block and row where two maps first differ. The row is None if the whole block differs, and both are None if
# only the map settings differ.
ChangePosition = tuple[int | None, int | None]

class MapDocument(QObject):
  """The open map. Every edit goes through changeMap, which makes it undoable and checks the map again."""

  mapChanged = Signal()

  def __init__(self) -> None:
    super().__init__()
    self.filePath:       Path | None      = None
    self.memoryMap:      MemoryMap        = MemoryMap()
    self.problems:       list[MapProblem] = []
    self.releaseHistory: ReleaseHistory   = ReleaseHistory()
    self.savedMap:       MemoryMap        = MemoryMap()
    self.savedFileText:  str              = ""
    self.undoMaps:       list[MemoryMap]  = []
    self.redoMaps:       list[MemoryMap]  = []

  def isOpen(self) -> bool:
    """Returns whether a map is open."""
    return self.filePath is not None

  def hasUnsavedChanges(self) -> bool:
    """Returns whether the map differs from the one last opened or saved."""
    return self.memoryMap != self.savedMap

  def hasErrors(self) -> bool:
    """Returns whether the map has any errors, which block generation and releases."""
    return hasErrors(self.problems)

  def createMap(self, filePath: Path, mapName: str) -> None:
    """Creates a new map file and opens it."""
    writeFileText(filePath, buildMapText(MemoryMap(mapName)))
    self.openMap(filePath)

  def openMap(self, filePath: Path) -> None:
    """Opens a map file. If it can't be read, a MapFileError is raised and the current map stays open."""
    fileText  = readFileText(filePath)
    memoryMap = parseMapText(fileText)

    self.filePath      = filePath
    self.savedFileText = fileText
    self.savedMap      = memoryMap
    self.memoryMap     = memoryMap
    self.undoMaps      = []
    self.redoMaps      = []
    self.reloadReleases()

  def isChangedOnDisk(self) -> bool:
    """Returns whether another program has changed the file since it was last opened or saved."""
    if not self.filePath.exists():
      return False
    try:
      return readFileText(self.filePath) != self.savedFileText
    except MapFileError:
      return True

  def save(self) -> None:
    """Saves the map to its file. The undo history is kept."""
    fileText = buildMapText(self.memoryMap)
    writeFileText(self.filePath, fileText)
    self.savedFileText = fileText
    self.savedMap      = self.memoryMap
    self.mapChanged.emit()

  def changeMap(self, newMap: MemoryMap) -> None:
    """Replaces the map with an edited copy, as one undo step."""
    if newMap == self.memoryMap:
      return
    self.undoMaps.append(self.memoryMap)
    self.undoMaps = self.undoMaps[-MAX_UNDO_STEPS:]
    self.redoMaps = []
    self.showMap(newMap)

  def changeBlock(self, blockIndex: int, newBlock: DataBlock) -> None:
    """Replaces one block with an edited copy, as one undo step."""
    self.changeMap(copyWithBlock(self.memoryMap, blockIndex, newBlock))

  def undo(self) -> ChangePosition:
    """Goes back one step. Returns where the map changed."""
    if len(self.undoMaps) == 0:
      return (None, None)
    currentMap = self.memoryMap
    self.redoMaps.append(currentMap)
    self.showMap(self.undoMaps.pop())
    return findFirstChange(currentMap, self.memoryMap)

  def redo(self) -> ChangePosition:
    """Goes forward one step that was undone. Returns where the map changed."""
    if len(self.redoMaps) == 0:
      return (None, None)
    currentMap = self.memoryMap
    self.undoMaps.append(currentMap)
    self.showMap(self.redoMaps.pop())
    return findFirstChange(currentMap, self.memoryMap)

  def showMap(self, newMap: MemoryMap) -> None:
    """Switches to another version of the map, then checks it and refreshes the window."""
    isReleaseFolderChanged = (newMap.releaseFolder != self.memoryMap.releaseFolder)
    self.memoryMap         = newMap
    if isReleaseFolderChanged:
      self.reloadReleases()
    else:
      self.checkMap()

  def reloadReleases(self) -> None:
    """Reads the release folder again, then checks the map and refreshes the window."""
    self.releaseHistory = readReleaseHistory(self.memoryMap, self.filePath)
    self.checkMap()

  def checkMap(self) -> None:
    """Finds every problem in the map, then refreshes the window."""
    self.problems  = findMapProblems(self.memoryMap)
    self.problems += findReleaseProblems(self.memoryMap, self.releaseHistory)
    self.mapChanged.emit()

def findFirstChange(oldMap: MemoryMap, newMap: MemoryMap) -> ChangePosition:
  """Returns the first block and row in the new map that differ from the old map."""
  blockIndex = findFirstDifference(oldMap.blocks, newMap.blocks)
  if blockIndex is None:
    return (None, None)
  if (blockIndex >= len(oldMap.blocks)) or (blockIndex >= len(newMap.blocks)):
    return (blockIndex, None)

  oldBlock = oldMap.blocks[blockIndex]
  newBlock = newMap.blocks[blockIndex]
  if oldBlock.name != newBlock.name:
    return (blockIndex, None)
  return (blockIndex, findFirstDifference(oldBlock.variables, newBlock.variables))

def findFirstDifference(oldItems: tuple[object, ...], newItems: tuple[object, ...]) -> int | None:
  """Returns the index of the first item that differs, or None if the items are the same."""
  for index, (oldItem, newItem) in enumerate(zip(oldItems, newItems)):
    if oldItem != newItem:
      return index
  if len(oldItems) != len(newItems):
    return min(len(oldItems), len(newItems))
  return None
