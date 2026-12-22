from dataclasses              import replace
from pathlib                  import Path
from PySide6.QtCore           import Qt
from PySide6.QtGui            import QAction, QCloseEvent, QGuiApplication, QKeySequence
from PySide6.QtWidgets        import (QDialog, QFileDialog, QHBoxLayout, QInputDialog, QLabel, QMainWindow, QSizePolicy,
                                      QSplitter, QToolBar, QToolButton, QVBoxLayout, QWidget)
from Generator.CppFiles       import GenerationInfo
from Generator.MapChecksums   import calculateNvmSize
from Generator.MapGenerator   import MapErrorsFound, findMapFolder, generateMap
from Generator.OutputFolder   import OutputFolderError, checkMapsFolders
from Map.MapFile              import MAP_FILE_EXTENSION, MapFileError, ReleaseInfo
from Map.MapValidation        import MapProblem
from Map.MemoryMap            import VariableField, countVariables
from Map.Releases             import ReleaseError, checkNewVersion, saveRelease
from Window.BlockList         import BlockList
from Window.MapDocument       import NO_BLOCK, ChangePosition, MapDocument
from Window.MapSettingsDialog import MapSettingsDialog
from Window.MessageBox        import askQuestion, showMessageBox
from Window.ProblemList       import ProblemList, formatCount
from Window.UserSettings      import loadMapsFolders, saveMapsFolders
from Window.VariableTable     import VariableTable

APP_NAME        = "Atams Map Editor"
MAP_FILE_FILTER = f"Atams Memory Maps (*{MAP_FILE_EXTENSION})"
MESSAGE_TIME_MS = 8000
PANEL_GAP       = 17  # Pixels between the block list and the table, with a line in the middle

OVERWRITE_BUTTON = "Overwrite"
CANCEL_BUTTON    = "Cancel"
SAVE_BUTTON      = "Save"
DONT_SAVE_BUTTON = "Don't Save"

class MainWindow(QMainWindow):
  """The app's window. Connects the toolbar, block list, variable table and problem list to the open map."""

  def __init__(self) -> None:
    super().__init__()
    self.document      = MapDocument()
    self.blockList     = BlockList(self.document)
    self.variableTable = VariableTable(self.document)
    self.problemList   = ProblemList()
    self.tableHeading  = QLabel()
    self.tableHeading.setObjectName("heading")
    self.statusLabel   = QLabel()

    self.resize(1280, 760)
    self.createToolbar()
    self.createLayout()
    self.statusBar().addWidget(self.statusLabel)

    self.document.mapChanged.connect(self.refresh)
    self.blockList.blockSelected.connect(self.showSelectedBlock)
    self.variableTable.editRefused.connect(self.showMessage)
    self.problemList.problemClicked.connect(self.showProblem)
    QGuiApplication.styleHints().colorSchemeChanged.connect(self.refresh)
    self.refresh()

  def createToolbar(self) -> None:
    """Creates the toolbar at the top of the window."""
    self.newAction      = QAction("New",          self, shortcut=QKeySequence.StandardKey.New,  triggered=self.newMap)
    self.openAction     = QAction("Open",         self, shortcut=QKeySequence.StandardKey.Open, triggered=self.openMap)
    self.saveAction     = QAction("Save",         self, shortcut=QKeySequence.StandardKey.Save, triggered=self.saveMap)
    self.undoAction     = QAction("Undo",         self, shortcut=QKeySequence.StandardKey.Undo, triggered=self.undo)
    self.redoAction     = QAction("Redo",         self, shortcut=QKeySequence.StandardKey.Redo, triggered=self.redo)
    self.settingsAction = QAction("Map Settings", self, triggered=self.editMapSettings)
    self.generateAction = QAction("Generate",     self, triggered=self.generateMap)
    self.releaseAction  = QAction("Save Release", self, triggered=self.saveRelease)

    spacer = QWidget()
    spacer.setSizePolicy(QSizePolicy.Policy.Expanding, QSizePolicy.Policy.Preferred)

    toolbar = QToolBar("Toolbar")
    toolbar.setMovable(False)
    toolbar.addActions([self.newAction, self.openAction, self.saveAction])
    toolbar.addSeparator()
    toolbar.addActions([self.undoAction, self.redoAction])
    toolbar.addSeparator()
    toolbar.addAction(self.settingsAction)
    toolbar.addWidget(spacer)
    toolbar.addActions([self.generateAction, self.releaseAction])
    toolbar.widgetForAction(self.generateAction).setObjectName("mainButton")
    self.addToolBar(toolbar)

  def createLayout(self) -> None:
    """Places the block list on the left, and the table above the problem list."""
    rowButtonLayout = QHBoxLayout()
    for action in self.variableTable.buttonActions:
      button = QToolButton()
      button.setDefaultAction(action)
      rowButtonLayout.addWidget(button)
    rowButtonLayout.addStretch()

    tablePanel  = QWidget()
    tableLayout = QVBoxLayout(tablePanel)
    tableLayout.setContentsMargins(0, 0, 0, 0)
    tableLayout.addWidget(self.tableHeading)
    tableLayout.addWidget(self.variableTable)
    tableLayout.addLayout(rowButtonLayout)

    upperSplitter = QSplitter(Qt.Orientation.Horizontal)
    upperSplitter.setHandleWidth(PANEL_GAP)
    upperSplitter.addWidget(self.blockList)
    upperSplitter.addWidget(tablePanel)
    # Without this, the block buttons stop the block list from being dragged narrower than they are
    self.blockList.setMinimumWidth(1)
    upperSplitter.setStretchFactor(1, 1)
    upperSplitter.setSizes([240, 1040])

    mainSplitter = QSplitter(Qt.Orientation.Vertical)
    # Only the line's width, because Qt adds the theme's margins to this handle but not to the one above
    mainSplitter.setHandleWidth(1)
    mainSplitter.addWidget(upperSplitter)
    mainSplitter.addWidget(self.problemList)
    mainSplitter.setStretchFactor(0, 1)
    mainSplitter.setSizes([560, 160])
    mainSplitter.setContentsMargins(8, 4, 8, 4)
    self.setCentralWidget(mainSplitter)

  def refresh(self) -> None:
    """Shows the current state of the document everywhere in the window."""
    memoryMap = self.document.memoryMap
    isOpen    = self.document.isOpen()

    self.blockList.refresh()
    self.showSelectedBlock()
    self.problemList.showProblems(self.document.problems, memoryMap)

    releaseInfo = self.document.releaseInfo
    for action in [self.saveAction, self.settingsAction, self.generateAction, self.releaseAction]:
      action.setEnabled(isOpen and (releaseInfo is None))
    self.undoAction.setEnabled(len(self.document.undoMaps) > 0)
    self.redoAction.setEnabled(len(self.document.redoMaps) > 0)

    if isOpen:
      statusText = (f"{memoryMap.name} | {formatCount(countVariables(memoryMap), 'variable')} | "
                    f"NVM needed: {calculateNvmSize(memoryMap)} bytes")
      if releaseInfo is None:
        self.setWindowTitle(f"{self.document.filePath.name}[*] - {APP_NAME}")
      else:
        self.setWindowTitle(f"{self.document.filePath.name} (release {releaseInfo.version}, read only) - {APP_NAME}")
        savedAtText = releaseInfo.savedAt.isoformat(sep=" ", timespec="seconds")
        statusText += (f" | Release {releaseInfo.version}, saved {savedAtText} | "
                       f"Map checksum {releaseInfo.mapChecksum} | NVM checksum {releaseInfo.nvmChecksum}")
      self.statusLabel.setText(statusText)
    else:
      self.setWindowTitle(APP_NAME)
      self.statusLabel.setText("Create or open a map to start")
    self.setWindowModified(self.document.hasUnsavedChanges())

  def showSelectedBlock(self) -> None:
    """Shows the block selected in the block list."""
    blockIndex = self.blockList.getSelectedBlock()
    self.variableTable.showBlock(blockIndex)
    blockName = self.document.memoryMap.blocks[blockIndex].name if (blockIndex != NO_BLOCK) else ""
    self.tableHeading.setText(f"Variables in {blockName}" if (blockName != "") else "Variables")

  def showProblem(self, problem: MapProblem) -> None:
    """Jumps to the cell that has a problem."""
    if problem.blockIndex is None:
      return
    self.blockList.selectBlock(problem.blockIndex)
    if problem.variableIndex is not None:
      self.variableTable.selectCell(problem.variableIndex, problem.field)
      self.variableTable.setFocus()

  def showMessage(self, message: str) -> None:
    """Shows a message in the status bar for a few seconds."""
    self.statusBar().showMessage(message, MESSAGE_TIME_MS)

  def showError(self, title: str, message: str) -> None:
    """Shows an error the user must dismiss."""
    showMessageBox(self, title, message)

  def undo(self) -> None:
    """Undoes one step and shows where it changed the map."""
    self.variableTable.finishEditing()
    self.showChange(self.document.undo())

  def redo(self) -> None:
    """Redoes one step and shows where it changed the map."""
    self.variableTable.finishEditing()
    self.showChange(self.document.redo())

  def showChange(self, changePosition: ChangePosition) -> None:
    """Shows the block and row that an undo or redo changed."""
    blockIndex, variableIndex = changePosition
    if blockIndex is not None:
      self.blockList.selectBlock(blockIndex)
    if variableIndex is not None:
      self.variableTable.selectCell(variableIndex, VariableField.NAME)

  def newMap(self) -> None:
    """Asks where to save a new map, then creates and opens it."""
    if not self.confirmUnsavedChanges():
      return
    pathText, _ = QFileDialog.getSaveFileName(self, "New Map", "", MAP_FILE_FILTER,
                                              options=QFileDialog.Option.DontConfirmOverwrite)
    if pathText == "":
      return

    mapName  = removeYamlExtensions(Path(pathText).name)
    filePath = Path(pathText).with_name(mapName + MAP_FILE_EXTENSION)
    if filePath.exists():
      self.showError("New Map", f"{filePath.name} already exists. Choose another name, or use Open to edit it.")
      return

    try:
      self.document.createMap(filePath, mapName)
    except (MapFileError, OSError) as error:
      self.showError("New Map", f"The map couldn't be created: {error}")

  def openMap(self) -> None:
    """Asks for a map file and opens it."""
    if not self.confirmUnsavedChanges():
      return
    pathText, _ = QFileDialog.getOpenFileName(self, "Open Map", "", MAP_FILE_FILTER)
    if pathText == "":
      return
    try:
      self.document.openMap(Path(pathText))
    except MapFileError as error:
      self.showError("Open Map", f"{Path(pathText).name} can't be opened.\n\n{error}")

  def saveMap(self) -> bool:
    """Saves the map. Returns False if it wasn't saved."""
    self.variableTable.finishEditing()
    if self.document.isChangedOnDisk():
      question = "The map file has been changed by another program since it was opened. Overwrite those changes?"
      if not self.askToOverwrite("Save Map", question):
        return False
    try:
      self.document.save()
    except OSError as error:
      self.showError("Save Map", f"The map couldn't be saved, so the file hasn't changed: {error.strerror}")
      return False
    self.showMessage("Map saved")
    return True

  def askToOverwrite(self, title: str, question: str) -> bool:
    """Asks before overwriting something, with Cancel as the main button. Returns whether to continue."""
    return askQuestion(self, title, question, [OVERWRITE_BUTTON, CANCEL_BUTTON]) == OVERWRITE_BUTTON

  def confirmUnsavedChanges(self) -> bool:
    """Asks what to do with unsaved changes. Returns whether the map can be closed."""
    self.variableTable.finishEditing()
    if not self.document.hasUnsavedChanges():
      return True
    question = f"Save the changes to {self.document.filePath.name}?"
    answer   = askQuestion(self, "Unsaved Changes", question, [DONT_SAVE_BUTTON, CANCEL_BUTTON, SAVE_BUTTON])
    if answer == SAVE_BUTTON:
      return self.saveMap()
    return answer == DONT_SAVE_BUTTON

  def closeEvent(self, event: QCloseEvent) -> None:
    """Called by Qt when the window is being closed."""
    if self.confirmUnsavedChanges():
      event.accept()
    else:
      event.ignore()

  def editMapSettings(self) -> None:
    """Edits the map name and folders."""
    self.variableTable.finishEditing()
    memoryMap             = self.document.memoryMap
    filePath              = self.document.filePath
    nodeFolder, hubFolder = loadMapsFolders(filePath)
    dialog                = MapSettingsDialog(memoryMap, filePath, nodeFolder, hubFolder, self)
    if dialog.exec() != QDialog.DialogCode.Accepted:
      return
    saveMapsFolders(filePath, dialog.nodeFolderEdit.getFolder(), dialog.hubFolderEdit.getFolder())
    self.document.changeMap(replace(memoryMap,
                                    name          = dialog.nameEdit.text().strip(),
                                    releaseFolder = dialog.releaseFolderEdit.getFolder()))

  def generateMap(self) -> None:
    """Generates the C++ files."""
    generationInfo = self.runGeneration("Generate")
    if generationInfo is not None:
      self.showMessage(f"Generated at {generationInfo.timeStamp:%H:%M:%S}")

  def saveRelease(self) -> None:
    """Asks for a version, generates the C++ files, then saves a release."""
    self.variableTable.finishEditing()
    title = "Save Release"
    self.document.reloadReleases()
    if self.document.hasErrors():
      self.showError(title, "Fix the errors in the problems list first.")
      return
    version, isAccepted = QInputDialog.getText(self, title, "Version, such as 1.0.0:")
    if not isAccepted:
      return
    version = version.strip()

    try:
      checkNewVersion(version, self.document.memoryMap, self.document.filePath)
      generationInfo = self.runGeneration(title)
      if generationInfo is None:
        return
      releaseInfo = ReleaseInfo(version     = version,
                                savedAt     = generationInfo.timeStamp,
                                mapChecksum = generationInfo.mapChecksum,
                                nvmChecksum = generationInfo.nvmChecksum)
      releasePath = saveRelease(self.document.memoryMap, self.document.filePath, releaseInfo)
    except ReleaseError as error:
      self.showError(title, str(error))
      return

    self.document.reloadReleases()
    self.showMessage(f"Saved release {releasePath.name}")

  def runGeneration(self, title: str) -> GenerationInfo | None:
    """Asks before overwriting, saves the map and generates it. Returns None if nothing was generated."""
    self.variableTable.finishEditing()
    # Releases are read again, so a release edited since the map was opened is found before any question is asked
    self.document.reloadReleases()
    if self.document.hasErrors():
      self.showError(title, "Fix the errors in the problems list first.")
      return None

    nodeFolder, hubFolder = loadMapsFolders(self.document.filePath)
    if (nodeFolder == "") or (hubFolder == ""):
      self.showError(title, "Set the Node and Hub maps folders in Map Settings first.")
      return None

    try:
      checkMapsFolders(Path(nodeFolder), Path(hubFolder))
      if not self.confirmOverwrite(title, Path(nodeFolder), Path(hubFolder)):
        return None
      if not self.saveMap():
        return None
      return generateMap(self.document.memoryMap, self.document.filePath, Path(nodeFolder), Path(hubFolder))
    except MapErrorsFound as error:
      # The release folder has changed since the map was last checked, so the new errors aren't listed yet
      self.document.reloadReleases()
      self.showError(title, f"{error} They are shown in the problems list.")
    except OutputFolderError as error:
      self.showError(title, str(error))
    return None

  def confirmOverwrite(self, title: str, nodeFolder: Path, hubFolder: Path) -> bool:
    """Asks before overwriting existing Map<Name> folders. Returns whether to continue."""
    mapFolders      = [findMapFolder(self.document.memoryMap, folder) for folder in [nodeFolder, hubFolder]]
    existingFolders = [str(folder) for folder in mapFolders if folder.exists()]
    if len(existingFolders) == 0:
      return True
    return self.askToOverwrite(title, "Overwrite the generated files in these folders?\n\n" + "\n".join(existingFolders))

def removeYamlExtensions(fileName: str) -> str:
  """Returns a file name without .yaml or .yml. Both are removed from a name such as Motor.yml.yaml, because the file
  dialog can add .yaml to a name typed with .yml."""
  while fileName.lower().endswith((".yaml", ".yml")):
    fileName = fileName.rpartition(".")[0]
  return fileName
