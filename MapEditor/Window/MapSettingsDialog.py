import os
from   pathlib           import Path
from   PySide6.QtWidgets import (QDialog, QDialogButtonBox, QFileDialog, QFormLayout, QHBoxLayout, QLabel, QLineEdit,
                                 QPushButton, QVBoxLayout, QWidget)
from   Map.MemoryMap     import MemoryMap

class FolderEdit(QWidget):
  """A text box for a folder, with a Browse button."""

  def __init__(self, folderText: str, title: str, mapFolder: Path, isRelativeToMap: bool) -> None:
    super().__init__()
    self.title           = title
    self.mapFolder       = mapFolder
    self.isRelativeToMap = isRelativeToMap
    self.textBox         = QLineEdit(folderText)
    self.browseButton    = QPushButton("Browse")

    layout = QHBoxLayout(self)
    layout.setContentsMargins(0, 0, 0, 0)
    layout.addWidget(self.textBox)
    layout.addWidget(self.browseButton)
    self.browseButton.clicked.connect(self.browse)

  def browse(self) -> None:
    """Asks for a folder, and shows it relative to the map file if needed."""
    startFolder    = self.mapFolder / self.textBox.text()
    selectedFolder = QFileDialog.getExistingDirectory(self, self.title, str(startFolder))
    if selectedFolder == "":
      return
    self.textBox.setText(self.convertToRelative(selectedFolder) if self.isRelativeToMap else selectedFolder)

  def convertToRelative(self, folder: str) -> str:
    """Returns a folder relative to the map file. Windows has no relative path to another drive, so it stays full."""
    try:
      return Path(os.path.relpath(folder, self.mapFolder)).as_posix()
    except ValueError:
      return folder

  def getFolder(self) -> str:
    """Returns the folder in the text box."""
    return self.textBox.text().strip()

class MapSettingsDialog(QDialog):
  """Edits the map name, release folder, and Node and Hub maps folders."""

  def __init__(self, memoryMap: MemoryMap, mapFilePath: Path, nodeFolder: str, hubFolder: str, parent: QWidget) -> None:
    super().__init__(parent)
    self.setWindowTitle("Map Settings")
    self.setMinimumWidth(620)

    mapFolder              = mapFilePath.resolve().parent
    self.nameEdit          = QLineEdit(memoryMap.name)
    self.releaseFolderEdit = FolderEdit(memoryMap.releaseFolder, "Release Folder", mapFolder, True)
    self.nodeFolderEdit    = FolderEdit(nodeFolder, "Node Maps Folder", mapFolder, False)
    self.hubFolderEdit     = FolderEdit(hubFolder, "Hub Maps Folder", mapFolder, False)

    formLayout = QFormLayout()
    formLayout.setFieldGrowthPolicy(QFormLayout.FieldGrowthPolicy.ExpandingFieldsGrow)
    formLayout.addRow("Map name:",         self.nameEdit)
    formLayout.addRow("Release folder:",   self.releaseFolderEdit)
    formLayout.addRow("Node maps folder:", self.nodeFolderEdit)
    formLayout.addRow("Hub maps folder:",  self.hubFolderEdit)

    noteLabel = QLabel("The release folder is relative to the map file. The maps folders are only saved on this computer.")
    noteLabel.setWordWrap(True)
    buttons = QDialogButtonBox(QDialogButtonBox.StandardButton.Ok | QDialogButtonBox.StandardButton.Cancel)
    buttons.accepted.connect(self.accept)
    buttons.rejected.connect(self.reject)

    layout = QVBoxLayout(self)
    layout.addLayout(formLayout)
    layout.addWidget(noteLabel)
    layout.addWidget(buttons)
