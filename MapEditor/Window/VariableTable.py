from collections.abc       import Callable
from dataclasses           import replace
from PySide6.QtCore        import (QAbstractTableModel, QEvent, QItemSelection, QItemSelectionModel, QModelIndex, QObject,
                                   QPersistentModelIndex, Qt, QTimer, Signal)
from PySide6.QtGui         import QAction, QGuiApplication, QKeySequence
from PySide6.QtWidgets     import QAbstractItemView, QDialog, QTableView
from Map.MapValidation     import MapProblem
from Map.MemoryMap         import DataBlock, Variable, VariableField, copyWithField, getFieldValue
from Window.CellEditors    import (COLUMNS, DROPDOWN_CHOICES, NUMBER_FIELDS, TEXT_BOX_FIELDS, CellDelegate, CellTextDialog,
                                   CellTextError, CheckboxDelegate, DropdownDelegate, createDropdownMenu, findColumnIndex,
                                   formatCellText, parseCellText)
from Window.MapDocument    import NO_BLOCK, MapDocument
from Window.MessageBox     import showMessageBox
from Window.ProblemList    import findWorstSeverity
from Window.TableClipboard import (CellPosition, PasteRefused, buildClipboardText, clearCells, isGridSelection,
                                   isWholeRowSelection, pasteText)
from Window.Theme          import getSeverityColour

ModelIndex = QModelIndex | QPersistentModelIndex

ROW_HEIGHT     = 26
HEADER_LINES   = 2  # Lines of text in the column titles
HEADER_PADDING = 9  # Pixels above and below the column titles, including the line under them

class VariableTableModel(QAbstractTableModel):
  """Gives Qt the cells of one block, and sends edits to the document."""

  editRefused = Signal(str)

  def __init__(self, document: MapDocument, parent: QObject) -> None:
    super().__init__(parent)
    self.document       = document
    self.blockIndex     = NO_BLOCK
    self.variables:      tuple[Variable, ...]                                = ()
    self.problemsByCell: dict[tuple[int, VariableField], list[MapProblem]] = {}

  def showBlock(self, blockIndex: int) -> None:
    """Shows a block, or nothing for NO_BLOCK. The selection is kept if the rows still match."""
    variables   = self.document.memoryMap.blocks[blockIndex].variables if (blockIndex != NO_BLOCK) else ()
    isSameTable = (blockIndex == self.blockIndex) and (len(variables) == len(self.variables))

    if not isSameTable:
      self.beginResetModel()

    self.blockIndex     = blockIndex
    self.variables      = variables
    self.problemsByCell = {}
    for problem in self.document.problems:
      if (problem.blockIndex == blockIndex) and (problem.field is not None):
        self.problemsByCell.setdefault((problem.variableIndex, problem.field), []).append(problem)

    if not isSameTable:
      self.endResetModel()
    elif len(variables) > 0:
      self.dataChanged.emit(self.index(0, 0), self.index(len(variables) - 1, len(COLUMNS) - 1))

  def rowCount(self, parent: ModelIndex = QModelIndex()) -> int:
    """Called by Qt to find the number of rows."""
    return 0 if parent.isValid() else len(self.variables)

  def columnCount(self, parent: ModelIndex = QModelIndex()) -> int:
    """Called by Qt to find the number of columns."""
    return 0 if parent.isValid() else len(COLUMNS)

  def headerData(self, section: int, orientation: Qt.Orientation, role: int = Qt.ItemDataRole.DisplayRole) -> object:
    """Called by Qt to get the column headings and row numbers."""
    if role != Qt.ItemDataRole.DisplayRole:
      return None
    return COLUMNS[section].heading if (orientation == Qt.Orientation.Horizontal) else str(section + 1)

  def flags(self, index: ModelIndex) -> Qt.ItemFlag:
    """Called by Qt to find how a cell can be used."""
    cellFlags = Qt.ItemFlag.ItemIsEnabled | Qt.ItemFlag.ItemIsSelectable
    if self.document.isReadOnly():
      return cellFlags
    if COLUMNS[index.column()].field == VariableField.IS_NVM:
      return cellFlags | Qt.ItemFlag.ItemIsUserCheckable
    return cellFlags | Qt.ItemFlag.ItemIsEditable

  def data(self, index: ModelIndex, role: int = Qt.ItemDataRole.DisplayRole) -> object:
    """Called by Qt to get a cell's text, checkbox, colours or tooltip."""
    field    = COLUMNS[index.column()].field
    value    = getFieldValue(self.variables[index.row()], field)
    problems = self.problemsByCell.get((index.row(), field), [])

    match role:
      case Qt.ItemDataRole.EditRole:
        return formatCellText(field, value)
      case Qt.ItemDataRole.DisplayRole if (field != VariableField.IS_NVM):
        return formatCellText(field, value).replace("\n", ",  " if (field == VariableField.OPTIONS) else " ")
      case Qt.ItemDataRole.CheckStateRole if (field == VariableField.IS_NVM):
        return Qt.CheckState.Checked if value else Qt.CheckState.Unchecked
      case Qt.ItemDataRole.TextAlignmentRole if (field in NUMBER_FIELDS):
        return Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignVCenter
      case Qt.ItemDataRole.BackgroundRole if (len(problems) > 0):
        return getSeverityColour(findWorstSeverity(problems))
      case Qt.ItemDataRole.ToolTipRole:
        return "\n".join(problem.message for problem in problems) or formatCellText(field, value)
    return None

  def setData(self, index: ModelIndex, value: object, role: int = Qt.ItemDataRole.EditRole) -> bool:
    """Called by Qt when a cell has been edited. Refuses text that the cell can't hold, and any edit to a release."""
    if self.document.isReadOnly():
      return False
    row   = index.row()
    field = COLUMNS[index.column()].field

    if role == Qt.ItemDataRole.CheckStateRole:
      newValue = (Qt.CheckState(value) == Qt.CheckState.Checked)
    elif role == Qt.ItemDataRole.EditRole:
      try:
        newValue = parseCellText(field, str(value))
      except CellTextError as error:
        self.editRefused.emit(f"{COLUMNS[index.column()].heading} not changed: {error}")
        return False
    else:
      return False

    variables      = list(self.variables)
    variables[row] = copyWithField(variables[row], field, newValue)
    self.document.changeBlock(self.blockIndex, replace(self.getBlock(), variables=tuple(variables)))
    return True

  def getBlock(self) -> DataBlock:
    """Returns the block being shown."""
    return self.document.memoryMap.blocks[self.blockIndex]

class VariableTable(QTableView):
  """The table for one block. The main window shows its button actions as buttons."""

  editRefused = Signal(str)

  def __init__(self, document: MapDocument) -> None:
    super().__init__()
    self.document   = document
    self.tableModel = VariableTableModel(document, self)
    self.setModel(self.tableModel)
    self.tableModel.editRefused.connect(self.editRefused)
    self.clicked.connect(self.openClickedDropdown)

    self.setEditTriggers(QAbstractItemView.EditTrigger.DoubleClicked  |
                         QAbstractItemView.EditTrigger.EditKeyPressed |
                         QAbstractItemView.EditTrigger.AnyKeyPressed)
    self.setWordWrap(False)
    self.setItemDelegate(CellDelegate(self))
    self.setItemDelegateForColumn(findColumnIndex(VariableField.IS_NVM), CheckboxDelegate(self))
    self.verticalHeader().setDefaultSectionSize(ROW_HEIGHT)
    # Column titles wrap onto a second line, so short columns such as RO/RW can be narrow
    columnHeader = self.horizontalHeader()
    columnHeader.setDefaultAlignment(Qt.AlignmentFlag.AlignCenter | Qt.TextFlag.TextWordWrap)
    columnHeader.setFixedHeight((HEADER_LINES * columnHeader.fontMetrics().lineSpacing()) + HEADER_PADDING)
    for columnIndex, column in enumerate(COLUMNS):
      self.setColumnWidth(columnIndex, column.width)
      if column.field in DROPDOWN_CHOICES:
        self.setItemDelegateForColumn(columnIndex, DropdownDelegate(self))

    self.buttonActions: list[QAction] = [
      self.createAction("Add Row",     [], self.addRows),
      self.createAction("Insert Row",  [], self.insertRows),
      self.createAction("Delete Row",  [], self.deleteRows),
    ]
    self.createAction("Move Up",   [QKeySequence("Alt+Up")],   self.moveRowsUp)
    self.createAction("Move Down", [QKeySequence("Alt+Down")], self.moveRowsDown)
    self.copyAction = self.createAction("Copy", [QKeySequence(QKeySequence.StandardKey.Copy)], self.copyCells)
    self.createAction("Cut",   [QKeySequence(QKeySequence.StandardKey.Cut)],                   self.cutCells)
    self.createAction("Paste", [QKeySequence(QKeySequence.StandardKey.Paste)],                 self.pasteCells)
    self.createAction("Clear", [QKeySequence(Qt.Key.Key_Delete), QKeySequence(Qt.Key.Key_Backspace)], self.clearSelectedCells)
    self.setContextMenuPolicy(Qt.ContextMenuPolicy.ActionsContextMenu)
    self.showBlock(NO_BLOCK)

  def createAction(self, name: str, shortcuts: list[QKeySequence], handler: Callable[[], object]) -> QAction:
    """Adds an action to the right-click menu, with shortcuts that only work while the table has focus."""
    action = QAction(name, self)
    action.setShortcuts(shortcuts)
    action.setShortcutContext(Qt.ShortcutContext.WidgetShortcut)
    action.triggered.connect(lambda: handler())
    self.addAction(action)
    return action

  def showBlock(self, blockIndex: int) -> None:
    """Shows a block, or an empty table for NO_BLOCK. Only Copy works in a release."""
    self.tableModel.showBlock(blockIndex)
    isBlockShown = (blockIndex != NO_BLOCK)
    for action in self.actions():
      isAllowed = (action == self.copyAction) or not self.document.isReadOnly()
      action.setEnabled(isBlockShown and isAllowed)

  def finishEditing(self) -> None:
    """Saves the cell being edited, if there is one. Taking the focus makes Qt close its editor."""
    self.setFocus()

  def findSelectedCells(self) -> list[CellPosition]:
    """Returns the position of every selected cell."""
    return [(index.row(), index.column()) for index in self.selectionModel().selectedIndexes()]

  def findSelectedRows(self) -> list[int]:
    """Returns every row with a selected cell, in order."""
    return sorted({row for row, column in self.findSelectedCells()})

  def selectCells(self, cells: list[CellPosition]) -> None:
    """Selects cells and scrolls to the first one."""
    if len(cells) == 0:
      return
    selection = QItemSelection()
    for row, column in cells:
      cellIndex = self.tableModel.index(row, column)
      selection.select(cellIndex, cellIndex)
    firstIndex = self.tableModel.index(*min(cells))
    self.selectionModel().setCurrentIndex(firstIndex, QItemSelectionModel.SelectionFlag.NoUpdate)
    self.selectionModel().select(selection, QItemSelectionModel.SelectionFlag.ClearAndSelect)
    self.scrollTo(firstIndex)

  def selectRows(self, rows: list[int]) -> None:
    """Selects whole rows."""
    self.selectCells([(row, column) for row in rows for column in range(len(COLUMNS))])

  def selectCell(self, row: int, field: VariableField) -> None:
    """Selects one cell, if its row exists."""
    if row < self.tableModel.rowCount():
      self.selectCells([(row, findColumnIndex(field))])

  def changeVariables(self, variables: list[Variable]) -> None:
    """Replaces the block's variables, as one undo step."""
    newBlock = replace(self.tableModel.getBlock(), variables=tuple(variables))
    self.document.changeBlock(self.tableModel.blockIndex, newBlock)

  def addRows(self) -> None:
    """Adds empty rows at the end, as many as there are selected rows."""
    self.insertEmptyRows(len(self.tableModel.variables))

  def insertRows(self) -> None:
    """Inserts empty rows above the selection, as many as there are selected rows."""
    self.insertEmptyRows(min(self.findSelectedRows(), default=len(self.tableModel.variables)))

  def insertEmptyRows(self, firstNewRow: int) -> None:
    """Inserts one empty row for each selected row, or one if nothing is selected."""
    numberOfRows = max(len(self.findSelectedRows()), 1)
    variables    = list(self.tableModel.variables)
    self.changeVariables(variables[:firstNewRow] + ([Variable()] * numberOfRows) + variables[firstNewRow:])
    self.selectCell(firstNewRow, VariableField.NAME)

  def deleteRows(self) -> None:
    """Deletes every selected row."""
    rows = self.findSelectedRows()
    if len(rows) == 0:
      return
    self.changeVariables([variable for row, variable in enumerate(self.tableModel.variables) if (row not in rows)])
    self.selectCell(min(rows[0], self.tableModel.rowCount() - 1), VariableField.NAME)

  def moveRowsUp(self) -> None:
    """Moves the selected rows one place up, unless one is already at the top."""
    rows      = self.findSelectedRows()
    variables = list(self.tableModel.variables)
    if (len(rows) == 0) or (rows[0] == 0):
      return
    for row in rows:
      variables[row - 1], variables[row] = variables[row], variables[row - 1]
    self.changeVariables(variables)
    self.selectRows([row - 1 for row in rows])

  def moveRowsDown(self) -> None:
    """Moves the selected rows one place down, unless one is already at the bottom."""
    rows      = self.findSelectedRows()
    variables = list(self.tableModel.variables)
    if (len(rows) == 0) or (rows[-1] == len(variables) - 1):
      return
    for row in reversed(rows):
      variables[row], variables[row + 1] = variables[row + 1], variables[row]
    self.changeVariables(variables)
    self.selectRows([row + 1 for row in rows])

  def copyCells(self) -> bool:
    """Copies the selected cells. Returns whether they could be copied."""
    cells = self.findSelectedCells()
    if not isGridSelection(cells):
      self.editRefused.emit("Nothing copied: select the same columns in every row")
      return False
    QGuiApplication.clipboard().setText(buildClipboardText(self.tableModel.getBlock(), cells))
    return True

  def cutCells(self) -> None:
    """Copies the selected cells, then deletes them if they are whole rows, or clears them if not."""
    if not self.copyCells():
      return
    if isWholeRowSelection(self.findSelectedCells()):
      self.deleteRows()
    else:
      self.clearSelectedCells()

  def pasteCells(self) -> None:
    """Pastes the copied cells. If any of them is invalid, nothing changes and the problems are listed."""
    try:
      newBlock, pastedCells = pasteText(self.tableModel.getBlock(),
                                        QGuiApplication.clipboard().text(),
                                        self.findSelectedCells())
    except PasteRefused as error:
      showMessageBox(self, "Paste Refused", "Nothing was pasted.", str(error))
      return
    self.document.changeBlock(self.tableModel.blockIndex, newBlock)
    self.selectCells(pastedCells)

  def clearSelectedCells(self) -> None:
    """Unsets every selected cell."""
    newBlock = clearCells(self.tableModel.getBlock(), self.findSelectedCells())
    self.document.changeBlock(self.tableModel.blockIndex, newBlock)

  def edit(self, index: ModelIndex, trigger: QAbstractItemView.EditTrigger, event: QEvent) -> bool:
    """Called by Qt when a cell might be edited. Dropdowns and text boxes open on top of the table, not in the cell."""
    field = COLUMNS[index.column()].field if index.isValid() else None
    if (field not in DROPDOWN_CHOICES) and (field not in TEXT_BOX_FIELDS):
      return super().edit(index, trigger, event)
    if not (trigger & self.editTriggers()):
      return False

    # In a release, long text can still be read in the text box, but nothing else opens
    if self.document.isReadOnly():
      if (field in TEXT_BOX_FIELDS) and (trigger != QAbstractItemView.EditTrigger.AnyKeyPressed):
        startText = index.data(Qt.ItemDataRole.EditRole)
        QTimer.singleShot(0, self, lambda: self.openTextBox(startText))
      return False

    if field in DROPDOWN_CHOICES:
      QTimer.singleShot(0, self, self.openDropdown)
    else:
      # Typing over a cell replaces its text, as it does in the other cells
      isTyping  = (trigger == QAbstractItemView.EditTrigger.AnyKeyPressed)
      startText = event.text() if isTyping else index.data(Qt.ItemDataRole.EditRole)
      QTimer.singleShot(0, self, lambda: self.openTextBox(startText))
    return False

  def openClickedDropdown(self, index: ModelIndex) -> None:
    """Opens a dropdown cell's list on a single click, unless the click was used to select several cells."""
    if self.document.isReadOnly():
      return
    isOnlyCellSelected = (len(self.findSelectedCells()) == 1)
    if isOnlyCellSelected and (COLUMNS[index.column()].field in DROPDOWN_CHOICES):
      self.openDropdown()

  def openDropdown(self) -> None:
    """Shows the current cell's dropdown list below it, and waits for a choice."""
    index    = self.currentIndex()
    cellRect = self.visualRect(index)
    menu     = createDropdownMenu(COLUMNS[index.column()].field, index.data(Qt.ItemDataRole.EditRole), self)
    menu.setMinimumWidth(cellRect.width())
    chosenAction = menu.exec(self.viewport().mapToGlobal(cellRect.bottomLeft()))
    menu.deleteLater()
    if chosenAction is not None:
      self.tableModel.setData(index, chosenAction.data())

  def openTextBox(self, startText: str) -> None:
    """Edits the current cell in a separate text box."""
    index  = self.currentIndex()
    dialog = CellTextDialog(COLUMNS[index.column()].field, self.tableModel.variables[index.row()].name, startText,
                            self.document.isReadOnly(), self)
    if (dialog.exec() == QDialog.DialogCode.Accepted) and not self.document.isReadOnly():
      self.tableModel.setData(index, dialog.textBox.toPlainText())
