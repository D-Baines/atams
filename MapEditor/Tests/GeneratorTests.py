import re
import sys
import tempfile
import unittest
from   pathlib                import Path
from   Generator.MapGenerator import generateMap
from   Map.MapFile            import readMapFile

ATAMS_FOLDER     = Path(__file__).resolve().parents[2]
YAML_FOLDER      = Path(__file__).resolve().parent
XLSX_FOLDER      = ATAMS_FOLDER / "Developer" / "Tests"
TEST_MAP_FILES   = ["TestMap", "TestMapMigrated", "TestMapNvmTooLarge"]
TIMESTAMP_VALUES = re.compile(r'(gen(?:Day|Month|Year|Hour|Minute|Second)\W[^0-9]*)[0-9]+')

# The Autogen tool is run to compare with, so this test also needs pandas and openpyxl
sys.path.append(str(ATAMS_FOLDER / "Autogen"))
from Modules.FileAutogen import Error, generateCppFiles

def readGeneratedFiles(folder: Path) -> dict[str, str]:
  """Returns the text of every file in a folder, with the generation time stamps removed."""
  return {str(filePath.relative_to(folder)): TIMESTAMP_VALUES.sub(r"\1", filePath.read_text())
          for filePath in folder.rglob("*") if filePath.is_file()}

class GeneratorTests(unittest.TestCase):

  def testOutputMatchesAutogen(self) -> None:
    """Each test map generates the same files from YAML as Autogen does from xlsx."""
    for fileName in TEST_MAP_FILES:
      with self.subTest(fileName):
        self.compareWithAutogen(YAML_FOLDER / f"{fileName}.yaml", XLSX_FOLDER / f"{fileName}.xlsx")

  def compareWithAutogen(self, yamlPath: Path, xlsxPath: Path) -> None:
    """Generates a map with both tools, and checks that the files are the same."""
    memoryMap = readMapFile(yamlPath)
    with tempfile.TemporaryDirectory() as temporaryFolder:
      autogenFolder   = Path(temporaryFolder) / "Autogen"
      mapEditorFolder = Path(temporaryFolder) / "MapEditor"
      for outputFolder in [autogenFolder, mapEditorFolder]:
        (outputFolder / "Node" / "Maps").mkdir(parents=True)
        (outputFolder / "Hub"  / "Maps").mkdir(parents=True)

      autogenResult = generateCppFiles(memoryMap.name,
                                       str(xlsxPath),
                                       str(autogenFolder / "Node"),
                                       str(autogenFolder / "Hub"))
      self.assertEqual(autogenResult, Error.NONE)
      generateMap(memoryMap, yamlPath, mapEditorFolder / "Node" / "Maps", mapEditorFolder / "Hub" / "Maps")

      autogenFiles   = readGeneratedFiles(autogenFolder)
      mapEditorFiles = readGeneratedFiles(mapEditorFolder)
      self.assertEqual(sorted(mapEditorFiles), sorted(autogenFiles))
      for fileName, autogenText in autogenFiles.items():
        self.assertEqual(mapEditorFiles[fileName], autogenText, fileName)
