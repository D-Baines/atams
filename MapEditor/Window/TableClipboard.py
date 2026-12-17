import csv
import io
from   dataclasses        import replace
from   Map.MemoryMap      import DataBlock, Variable, copyWithField, getFieldValue
from   Window.CellEditors import COLUMNS, CellTextError, formatCellText, parseCellText

# A row and column in the variable table
CellPosition = tuple[int, int]

class PasteRefused(Exception):
  """Text can't be pasted. Nothing is changed, and the message lists every problem."""

def isWholeRowSelection(cells: list[CellPosition]) -> bool:
  """Returns whether the selected cells are complete rows."""
  rows = {row for row, column in cells}
  return (len(rows) > 0) and (len(set(cells)) == len(rows) * len(COLUMNS))

def isGridSelection(cells: list[CellPosition]) -> bool:
  """Returns whether the same columns are selected in every selected row, so the cells can be copied as a grid."""
  rows    = {row for row, column in cells}
  columns = {column for row, column in cells}
  return (len(cells) > 0) and (len(set(cells)) == len(rows) * len(columns))

def buildClipboardText(block: DataBlock, cells: list[CellPosition]) -> str:
  """Returns the selected cells as tab-separated text, in the same form as Excel."""
  rows       = sorted({row for row, column in cells})
  columns    = sorted({column for row, column in cells})
  textStream = io.StringIO()
  textWriter = csv.writer(textStream, delimiter="\t", lineterminator="\n")
  for row in rows:
    fields = [COLUMNS[column].field for column in columns]
    textWriter.writerow([formatCellText(field, getFieldValue(block.variables[row], field)) for field in fields])
  return textStream.getvalue()

def parseClipboardText(clipboardText: str) -> list[list[str]]:
  """Splits tab-separated text into rows of cells."""
  textRows = [(textRow or [""]) for textRow in csv.reader(io.StringIO(clipboardText, newline=""), delimiter="\t")]
  if any(len(textRow) != len(textRows[0]) for textRow in textRows):
    raise PasteRefused("The copied rows don't all have the same number of cells.")
  return textRows

def pasteText(block:         DataBlock,
              clipboardText: str,
              selectedCells: list[CellPosition]) -> tuple[DataBlock, list[CellPosition]]:
  """Pastes tab-separated text into a block. Returns the new block and the cells that were pasted.

  Whole rows are inserted below the selection, a single cell fills the selection, and any other group of cells
  replaces the cells from the top left of the selection onwards. With no selection, everything goes in new rows at
  the end. Raises PasteRefused if any cell is invalid.
  """
  textRows = parseClipboardText(clipboardText)
  if len(textRows) == 0:
    return (block, [])

  if len(textRows[0]) == len(COLUMNS):
    return insertPastedRows(block, textRows, selectedCells)

  isSingleCell = (len(textRows) == 1) and (len(textRows[0]) == 1)
  if isSingleCell and (len(selectedCells) > 0):
    return replaceCells(block, {cell: textRows[0][0] for cell in selectedCells})

  startRow    = min((row for row, column in selectedCells), default=len(block.variables))
  startColumn = min((column for row, column in selectedCells), default=0)
  if startColumn + len(textRows[0]) > len(COLUMNS):
    raise PasteRefused("The copied cells don't fit in the columns to the right of the selected cell.")

  textByCell: dict[CellPosition, str] = {}
  for rowOffset, textRow in enumerate(textRows):
    for columnOffset, cellText in enumerate(textRow):
      textByCell[(startRow + rowOffset, startColumn + columnOffset)] = cellText
  return replaceCells(block, textByCell)

def insertPastedRows(block:         DataBlock,
                     textRows:      list[list[str]],
                     selectedCells: list[CellPosition]) -> tuple[DataBlock, list[CellPosition]]:
  """Inserts whole rows below the last selected row, or at the end if nothing is selected."""
  firstNewRow = max((row for row, column in selectedCells), default=len(block.variables) - 1) + 1
  emptyRows   = (Variable(),) * len(textRows)
  newBlock    = replace(block, variables=block.variables[:firstNewRow] + emptyRows + block.variables[firstNewRow:])

  textByCell: dict[CellPosition, str] = {}
  for rowOffset, textRow in enumerate(textRows):
    for column, cellText in enumerate(textRow):
      textByCell[(firstNewRow + rowOffset, column)] = cellText
  return replaceCells(newBlock, textByCell)

def replaceCells(block: DataBlock, textByCell: dict[CellPosition, str]) -> tuple[DataBlock, list[CellPosition]]:
  """Puts text in cells, adding rows at the end if they are needed. Returns the new block and the changed cells."""
  variables = list(block.variables)
  lastRow   = max(row for row, column in textByCell)
  while len(variables) <= lastRow:
    variables.append(Variable())

  problems: list[str] = []
  for (row, column), cellText in textByCell.items():
    field = COLUMNS[column].field
    try:
      variables[row] = copyWithField(variables[row], field, parseCellText(field, cellText))
    except CellTextError as error:
      problems.append(f"Row {row + 1}, {COLUMNS[column].heading}: {error}")

  if len(problems) > 0:
    raise PasteRefused("\n".join(problems))
  return (replace(block, variables=tuple(variables)), list(textByCell))

def clearCells(block: DataBlock, cells: list[CellPosition]) -> DataBlock:
  """Returns a copy of a block with the given cells unset."""
  variables = list(block.variables)
  for row, column in cells:
    field          = COLUMNS[column].field
    variables[row] = copyWithField(variables[row], field, getFieldValue(Variable(), field))
  return replace(block, variables=tuple(variables))
