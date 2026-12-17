from pathlib        import Path
from PySide6.QtCore import QSettings

NODE_FOLDER_KEY = "NodeMapsFolder"
HUB_FOLDER_KEY  = "HubMapsFolder"

def openSettings() -> QSettings:
  """Opens this user's settings, which are kept in an ini file."""
  return QSettings(QSettings.Format.IniFormat, QSettings.Scope.UserScope, "Atams", "MapEditor")

def buildMapGroupName(mapFilePath: Path) -> str:
  """Returns the settings group for one map file. Slashes are replaced because QSettings uses them for nesting."""
  return mapFilePath.resolve().as_posix().replace("/", "|")

def loadMapsFolders(mapFilePath: Path) -> tuple[str, str]:
  """Returns the Node and Hub maps folders last used with a map file, or "" for a folder that was never set."""
  settings = openSettings()
  settings.beginGroup(buildMapGroupName(mapFilePath))
  return (str(settings.value(NODE_FOLDER_KEY, "")), str(settings.value(HUB_FOLDER_KEY, "")))

def saveMapsFolders(mapFilePath: Path, nodeMapsFolder: str, hubMapsFolder: str) -> None:
  """Remembers the Node and Hub maps folders for a map file."""
  settings = openSettings()
  settings.beginGroup(buildMapGroupName(mapFilePath))
  settings.setValue(NODE_FOLDER_KEY, nodeMapsFolder)
  settings.setValue(HUB_FOLDER_KEY, hubMapsFolder)
  settings.endGroup()
  settings.sync()
