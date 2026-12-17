import os
import tempfile
import unittest
from   pathlib              import Path

# Runs without showing a window, and keeps the test away from the real clipboard
os.environ["QT_QPA_PLATFORM"] = "offscreen"

from   PySide6.QtWidgets    import QApplication
from   Map.MapFile          import buildMapText, writeFileText
from   Map.MemoryMap        import DataBlock, MemoryMap, Variable, VariableField, VariableOption
from   Window.CellEditors   import findColumnIndex
from   Window.MapDocument   import MapDocument
from   Window.VariableTable import VariableTable

SPEED  = Variable("Speed",  "float",    "RW", "rpm", 0, 3000, 100, True, "Requested speed")
MODE   = Variable("Mode",   "uint8_t",  "RW", default=1, widget="Dropdown",
                  options=(VariableOption(0, "Off"), VariableOption(1, "On")))
TORQUE = Variable("Torque", "int16_t",  "RO", "Nm")
COUNT  = Variable("Count",  "uint32_t", "RO")

class TableEditTests(unittest.TestCase):

  def setUp(self) -> None:
    """Opens a map with a block of four variables and a block of one."""
    self.app             = QApplication.instance() or QApplication([])
    self.temporaryFolder = tempfile.TemporaryDirectory()
    self.startMap        = MemoryMap("Table", "", (DataBlock("First", (SPEED, MODE, TORQUE, COUNT)), DataBlock("Second", (COUNT,))))
    filePath             = Path(self.temporaryFolder.name) / "Table.yaml"
    writeFileText(filePath, buildMapText(self.startMap))

    self.document = MapDocument()
    self.document.openMap(filePath)
    self.table    = VariableTable(self.document)
    self.document.mapChanged.connect(lambda: self.table.showBlock(self.table.tableModel.blockIndex))
    self.table.showBlock(0)

  def tearDown(self) -> None:
    self.temporaryFolder.cleanup()

  def getVariables(self, blockIndex: int) -> list[Variable]:
    return list(self.document.memoryMap.blocks[blockIndex].variables)

  def checkUndoRestoresMap(self, numberOfSteps: int) -> None:
    """Undoes exactly the given number of steps, and checks that the map is back to how it started."""
    self.assertEqual(len(self.document.undoMaps), numberOfSteps)
    for _ in range(numberOfSteps):
      self.document.undo()
    self.assertEqual(self.document.memoryMap, self.startMap)

  def testPasteRowsIntoAnotherBlock(self) -> None:
    """Whole rows are inserted below the selected row."""
    self.table.selectRows([0, 1])
    self.table.copyCells()
    self.table.showBlock(1)
    self.table.selectCell(0, VariableField.UNITS)
    self.table.pasteCells()
    self.assertEqual(self.getVariables(1), [COUNT, SPEED, MODE])
    self.checkUndoRestoresMap(1)

  def testPasteGroupOfCells(self) -> None:
    """A group of cells replaces cells from the selected cell onwards, and adds rows if needed."""
    nameColumn = findColumnIndex(VariableField.NAME)
    self.table.selectCells([(row, column) for row in [0, 1] for column in [nameColumn, nameColumn + 1]])
    self.table.copyCells()
    self.table.selectCell(3, VariableField.NAME)
    self.table.pasteCells()
    self.assertEqual(self.getVariables(0), [SPEED, MODE, TORQUE, Variable("Speed", "float", "RO"), Variable("Mode", "uint8_t")])
    self.checkUndoRestoresMap(1)

  def testPasteOneCellFillsSelection(self) -> None:
    """One copied cell fills every selected cell."""
    unitsColumn = findColumnIndex(VariableField.UNITS)
    self.table.selectCell(0, VariableField.UNITS)
    self.table.copyCells()
    self.table.selectCells([(1, unitsColumn), (3, unitsColumn)])
    self.table.pasteCells()
    self.assertEqual([variable.units for variable in self.getVariables(0)], ["rpm", "rpm", "Nm", "rpm"])
    self.checkUndoRestoresMap(1)

  def testMoveRows(self) -> None:
    """Moved rows keep their values, and stay selected so they can be moved again."""
    self.table.selectRows([0, 1])
    self.table.moveRowsDown()
    self.assertEqual(self.getVariables(0), [TORQUE, SPEED, MODE, COUNT])
    self.table.moveRowsDown()
    self.assertEqual(self.getVariables(0), [TORQUE, COUNT, SPEED, MODE])
    self.table.moveRowsUp()
    self.assertEqual(self.getVariables(0), [TORQUE, SPEED, MODE, COUNT])
    self.checkUndoRestoresMap(3)
