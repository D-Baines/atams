from collections.abc      import Callable
from dataclasses          import replace
from PySide6.QtCore       import QSignalBlocker, Qt, Signal
from PySide6.QtGui        import QAction, QKeySequence
from PySide6.QtWidgets    import (QHBoxLayout, QInputDialog, QLabel, QListWidget, QListWidgetItem, QToolButton, QVBoxLayout,
                                  QWidget)
from Map.MemoryMap        import DataBlock, copyWithBlock
from Window.MapDocument   import NO_BLOCK, MapDocument
from Window.ProblemList   import findWorstSeverity
from Window.Theme         import getSeverityColour

class BlockList(QWidget):
  """Lists the map's blocks with their problem counts, and adds, renames, deletes and moves them."""

  blockSelected = Signal()

  def __init__(self, document: MapDocument) -> None:
    super().__init__()
    self.document       = document
    self.listWidget     = QListWidget()
    self.addButton      = QToolButton(text="Add Block")
    self.deleteButton   = QToolButton(text="Delete Block")
    self.renameAction   = self.createMenuAction("Rename",    "F2",       self.renameBlock)
    self.moveUpAction   = self.createMenuAction("Move Up",   "Alt+Up",   self.moveBlockUp)
    self.moveDownAction = self.createMenuAction("Move Down", "Alt+Down", self.moveBlockDown)
    self.listWidget.setContextMenuPolicy(Qt.ContextMenuPolicy.ActionsContextMenu)

    headingLabel = QLabel("Blocks")
    headingLabel.setObjectName("heading")

    buttonLayout = QHBoxLayout()
    for button in [self.addButton, self.deleteButton]:
      buttonLayout.addWidget(button)
    buttonLayout.addStretch()

    layout = QVBoxLayout(self)
    layout.setContentsMargins(0, 0, 0, 0)
    layout.addWidget(headingLabel)
    layout.addWidget(self.listWidget)
    layout.addLayout(buttonLayout)

    self.listWidget.currentRowChanged.connect(self.blockSelected)
    self.listWidget.itemDoubleClicked.connect(self.renameBlock)
    self.addButton.clicked.connect(self.addBlock)
    self.deleteButton.clicked.connect(self.deleteBlock)

  def createMenuAction(self, name: str, shortcut: str, handler: Callable[[], None]) -> QAction:
    """Adds an action to the list's right-click menu, with a shortcut that works while the list has focus."""
    action = QAction(name, self.listWidget)
    action.setShortcut(QKeySequence(shortcut))
    action.setShortcutContext(Qt.ShortcutContext.WidgetShortcut)
    action.triggered.connect(lambda: handler())
    self.listWidget.addAction(action)
    return action

  def getSelectedBlock(self) -> int:
    """Returns the index of the selected block, or NO_BLOCK."""
    return self.listWidget.currentRow()

  def selectBlock(self, blockIndex: int) -> None:
    """Selects a block, or the last one if the index is past the end."""
    self.listWidget.setCurrentRow(min(blockIndex, self.listWidget.count() - 1))

  def refresh(self) -> None:
    """Shows the document's blocks, and keeps the same position selected."""
    blocks        = self.document.memoryMap.blocks
    selectedBlock = max(self.getSelectedBlock(), 0)

    # The window refreshes the variable table itself after this, so blockSelected isn't needed
    signalBlocker = QSignalBlocker(self.listWidget)
    self.listWidget.clear()
    for blockIndex, block in enumerate(blocks):
      problems = [problem for problem in self.document.problems if (problem.blockIndex == blockIndex)]
      item     = QListWidgetItem(block.name)
      if len(problems) > 0:
        item.setText(f"{block.name}   ({len(problems)}!)")
        item.setForeground(getSeverityColour(findWorstSeverity(problems)))
      self.listWidget.addItem(item)
    self.selectBlock(selectedBlock)
    signalBlocker.unblock()

    # Blocks in a release can't be changed
    isEditable      = self.document.isOpen() and not self.document.isReadOnly()
    isBlockSelected = (self.getSelectedBlock() != NO_BLOCK)
    self.addButton.setEnabled(isEditable)
    self.renameAction.setEnabled(isEditable and isBlockSelected)
    self.deleteButton.setEnabled(isEditable and isBlockSelected)
    self.moveUpAction.setEnabled(isEditable and isBlockSelected)
    self.moveDownAction.setEnabled(isEditable and isBlockSelected)

  def askForBlockName(self, title: str, currentName: str) -> str:
    """Asks for a block name. Returns "" if the user cancels."""
    name, isAccepted = QInputDialog.getText(self, title, "Block name:", text=currentName)
    return name.strip() if isAccepted else ""

  def addBlock(self) -> None:
    """Adds an empty block at the end of the map."""
    blockName = self.askForBlockName("Add Block", "")
    if blockName != "":
      memoryMap = self.document.memoryMap
      self.document.changeMap(replace(memoryMap, blocks=(*memoryMap.blocks, DataBlock(blockName))))
      self.selectBlock(len(memoryMap.blocks))

  def renameBlock(self) -> None:
    """Renames the selected block. A double click calls this even in a release, so it is checked here."""
    if self.document.isReadOnly():
      return
    memoryMap  = self.document.memoryMap
    blockIndex = self.getSelectedBlock()
    block      = memoryMap.blocks[blockIndex]
    blockName  = self.askForBlockName("Rename Block", block.name)
    if blockName != "":
      self.document.changeMap(copyWithBlock(memoryMap, blockIndex, replace(block, name=blockName)))

  def deleteBlock(self) -> None:
    """Deletes the selected block and its variables. This can be undone."""
    blocks = list(self.document.memoryMap.blocks)
    del blocks[self.getSelectedBlock()]
    self.document.changeMap(replace(self.document.memoryMap, blocks=tuple(blocks)))

  def moveBlockUp(self) -> None:
    """Moves the selected block one place up."""
    self.moveBlock(-1)

  def moveBlockDown(self) -> None:
    """Moves the selected block one place down."""
    self.moveBlock(1)

  def moveBlock(self, distance: int) -> None:
    """Moves the selected block up (negative) or down (positive), unless it is already at that end."""
    blocks   = list(self.document.memoryMap.blocks)
    oldIndex = self.getSelectedBlock()
    newIndex = oldIndex + distance
    if not (0 <= newIndex < len(blocks)):
      return
    blocks.insert(newIndex, blocks.pop(oldIndex))
    self.document.changeMap(replace(self.document.memoryMap, blocks=tuple(blocks)))
    self.selectBlock(newIndex)
