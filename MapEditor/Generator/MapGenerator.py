from datetime               import datetime
from pathlib                import Path
from Generator.CppFiles     import GenerationInfo, buildGenerationInfo, buildHubCppFiles, buildNodeCppFiles
from Generator.OutputFolder import checkMapsFolders, writeGeneratedFiles
from Generator.WidgetsFile  import buildWidgetsFile
from Map.CppNames           import convertToPascalName
from Map.MapValidation      import findMapProblems, hasErrors
from Map.MemoryMap          import MemoryMap
from Map.Releases           import findReleaseProblems, readReleaseHistory

class MapErrorsFound(Exception):
  """Generation stopped because the map has errors."""

def generateMap(memoryMap:      MemoryMap,
                mapFilePath:    Path,
                nodeMapsFolder: Path,
                hubMapsFolder:  Path) -> GenerationInfo:
  """Checks a map, then writes its Node and Hub files.

  Raises MapErrorsFound if the map has errors, or OutputFolderError if the files can't be written.
  """
  checkMapsFolders(nodeMapsFolder, hubMapsFolder)

  problems  = findMapProblems(memoryMap)
  problems += findReleaseProblems(memoryMap, readReleaseHistory(memoryMap, mapFilePath))
  if hasErrors(problems):
    raise MapErrorsFound("The map has errors, so no files were generated.")

  # Both sides must use the same time stamp, because bus initialisation fails if they differ
  generationInfo = buildGenerationInfo(memoryMap, datetime.now().astimezone())

  nodeFiles = buildNodeCppFiles(memoryMap, generationInfo)
  hubFiles  = buildHubCppFiles(memoryMap, generationInfo) | buildWidgetsFile(memoryMap, generationInfo)

  writeGeneratedFiles(findMapFolder(memoryMap, nodeMapsFolder), nodeFiles)
  writeGeneratedFiles(findMapFolder(memoryMap, hubMapsFolder),  hubFiles)
  return generationInfo

def findMapFolder(memoryMap: MemoryMap, mapsFolder: Path) -> Path:
  """Returns the folder a map's files are generated in, such as Maps/MapMotorController."""
  return mapsFolder / ("Map" + convertToPascalName(memoryMap.name))
