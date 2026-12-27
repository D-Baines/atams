import tempfile
import unittest
from   pathlib       import Path
from   Map.MapFile   import buildMapText, readMapFile, writeFileText
from   Map.MemoryMap import DataBlock, MemoryMap, Variable, VariableOption

class MapFileTests(unittest.TestCase):

  def testSavedMapIsUnchanged(self) -> None:
    """Saving and opening a map that uses every field gives the same map."""
    fullVariable  = Variable(name        = "Mode",
                             dataType    = "float",
                             access      = "RW",
                             units       = "Off",
                             minLimit    = -1.5,
                             maxLimit    = 2e+20,
                             default     = 1e-07,
                             isNvm       = True,
                             description = 'Yes: "quoted" # text, 100 µm\\n\nsecond line ' + ("long " * 60),
                             widget      = "Dropdown",
                             options     = (VariableOption(0, "Off"), VariableOption(-1.5, "No"), VariableOption(1, "123")),
                             optionMask  = 0x6F)
    textLikeNames = [Variable(text, "uint8_t", "RO", units=text) for text in ["Off", "null", "true", "1.5", "~", "- a"]]
    memoryMap     = MemoryMap("No", "../Releases/On", (DataBlock("Yes", (fullVariable, *textLikeNames)),
                                                       DataBlock("Empty"),
                                                       DataBlock("", (Variable(),))))

    with tempfile.TemporaryDirectory() as temporaryFolder:
      filePath = Path(temporaryFolder) / "Map.yaml"
      writeFileText(filePath, buildMapText(memoryMap))
      self.assertEqual(readMapFile(filePath), memoryMap)
