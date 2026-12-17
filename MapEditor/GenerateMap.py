import argparse
import sys
from   pathlib                import Path
from   Generator.MapGenerator import MapErrorsFound, findMapFolder, generateMap
from   Generator.OutputFolder import OutputFolderError
from   Map.MapFile            import MapFileError, readMapFile
from   Map.MapValidation      import MapProblem, describeProblem, findMapProblems
from   Map.MemoryMap          import MemoryMap
from   Map.Releases           import findReleaseProblems, readReleaseHistory

EXIT_SUCCESS = 0
EXIT_FAILURE = 1

def printProblems(problems: list[MapProblem], memoryMap: MemoryMap) -> None:
  """Prints each problem on its own line."""
  for problem in problems:
    print(f"{problem.severity.value}: {describeProblem(problem, memoryMap)}")

def main() -> int:
  """Generates the Node and Hub files of a map. An existing Map<Name> folder is overwritten without asking."""
  parser = argparse.ArgumentParser(description="Generates the Atams C++ files for a Memory Map. "
                                               "Existing generated files for the map are replaced.")
  parser.add_argument("mapFile",        type=Path, help="the Memory Map .yaml file")
  parser.add_argument("nodeMapsFolder", type=Path, help="the folder that holds the Node maps")
  parser.add_argument("hubMapsFolder",  type=Path, help="the folder that holds the Hub maps")
  arguments = parser.parse_args()

  try:
    memoryMap = readMapFile(arguments.mapFile)
    problems  = findMapProblems(memoryMap)
    problems += findReleaseProblems(memoryMap, readReleaseHistory(memoryMap, arguments.mapFile))
    printProblems(problems, memoryMap)
    generateMap(memoryMap, arguments.mapFile, arguments.nodeMapsFolder, arguments.hubMapsFolder)
  except (MapFileError, MapErrorsFound, OutputFolderError) as error:
    print(f"Stopped: {error}")
    return EXIT_FAILURE

  print(f"Generated {findMapFolder(memoryMap, arguments.nodeMapsFolder)}")
  print(f"Generated {findMapFolder(memoryMap, arguments.hubMapsFolder)}")
  return EXIT_SUCCESS

if __name__ == "__main__":
  sys.exit(main())
