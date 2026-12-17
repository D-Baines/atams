import re
from   dataclasses       import dataclass
from   pathlib           import Path
from   Map.CppNames      import buildNvmName, calculateNvmHash, convertToPascalName
from   Map.MapFile       import (MAP_FILE_EXTENSION, MapFileError, ReleaseInfo, buildReleaseText, isReleaseUnchanged,
                                 parseReleaseText, readFileText)
from   Map.MapValidation import MapProblem, Severity
from   Map.MemoryMap     import MemoryMap, VariableField

VERSION_RULE = "A version must start with a letter or number, and only use letters, numbers, dots, dashes and underscores."

class ReleaseError(Exception):
  """A release can't be saved. The message says why."""

@dataclass(frozen=True)
class StoredVariable:
  """A variable with nvm: true, and its position in its map."""
  nvmName:       str   # The text its NVM hash is made from, such as "SPEEDCONTROL_TARGET_SPEED"
  blockName:     str
  variableName:  str
  dataType:      str
  units:         str
  blockIndex:    int
  variableIndex: int

@dataclass(frozen=True)
class Release:
  """One release, with its stored variables listed by NVM hash."""
  info:            ReleaseInfo
  storedVariables: dict[int, StoredVariable]

@dataclass(frozen=True)
class ReleaseHistory:
  """Every release of a map, oldest first, and any problems found while reading them."""
  releases:     tuple[Release, ...]    = ()
  readProblems: tuple[MapProblem, ...] = ()

def findReleaseFolder(memoryMap: MemoryMap, mapFilePath: Path) -> Path | None:
  """Returns the full path of a map's release folder, or None if it isn't set."""
  if memoryMap.releaseFolder == "":
    return None
  return mapFilePath.parent / memoryMap.releaseFolder

def readReleaseHistory(memoryMap: MemoryMap, mapFilePath: Path) -> ReleaseHistory:
  """Reads every release in a map's release folder."""
  releaseFolder = findReleaseFolder(memoryMap, mapFilePath)
  if releaseFolder is None:
    message = "no release folder is set, so NVM names can't be checked against earlier releases"
    return ReleaseHistory((), (MapProblem(Severity.WARNING, message),))
  if not releaseFolder.is_dir():
    message = f"the release folder '{memoryMap.releaseFolder}' doesn't exist"
    return ReleaseHistory((), (MapProblem(Severity.ERROR, message),))

  releases:     list[Release]    = []
  readProblems: list[MapProblem] = []
  for releasePath in sorted(releaseFolder.glob("*" + MAP_FILE_EXTENSION)):
    try:
      releaseText = readFileText(releasePath)
      if not isReleaseUnchanged(releaseText):
        readProblems.append(MapProblem(Severity.ERROR, buildChangedReleaseMessage(releasePath)))
        continue
      releaseInfo, releasedMap = parseReleaseText(releaseText)
      releases.append(Release(releaseInfo, findStoredVariables(releasedMap)))
    except MapFileError as error:
      readProblems.append(MapProblem(Severity.ERROR, f"the release '{releasePath.name}' can't be read: {error}"))

  releases.sort(key=lambda release: release.info.savedAt)
  return ReleaseHistory(tuple(releases), tuple(readProblems))

def buildChangedReleaseMessage(releasePath: Path) -> str:
  """Returns the error for a release whose text no longer matches its fileHash."""
  return (f"the release '{releasePath.name}' has been changed since it was saved, so it can't be trusted. "
          f"Releases should never be edited. Restore it from version control, or delete it if this map no longer "
          f"needs to be compatible with that release.")

def findStoredVariables(memoryMap: MemoryMap) -> dict[int, StoredVariable]:
  """Returns every variable with nvm: true, listed by NVM hash."""
  storedVariables: dict[int, StoredVariable] = {}
  for blockIndex, block in enumerate(memoryMap.blocks):
    for variableIndex, variable in enumerate(block.variables):
      if variable.isNvm:
        nvmName = buildNvmName(block.name, variable.name)
        storedVariables[calculateNvmHash(nvmName)] = StoredVariable(nvmName       = nvmName,
                                                                    blockName     = block.name,
                                                                    variableName  = variable.name,
                                                                    dataType      = variable.dataType,
                                                                    units         = variable.units,
                                                                    blockIndex    = blockIndex,
                                                                    variableIndex = variableIndex)
  return storedVariables

def findReleaseProblems(memoryMap: MemoryMap, releaseHistory: ReleaseHistory) -> list[MapProblem]:
  """Returns every error and warning found by comparing a map with its releases."""
  problems        = list(releaseHistory.readProblems)
  releases        = releaseHistory.releases
  storedVariables = findStoredVariables(memoryMap)

  for nvmHash, variable in storedVariables.items():
    problems += findHashUsedByAnotherName(nvmHash, variable, releases)
    problems += findReusedName(nvmHash, variable, releases)

  if len(releases) > 0:
    latestRelease = releases[-1]
    problems += findChangedUnits(storedVariables, latestRelease)
    problems += findResetVariables(memoryMap, storedVariables, latestRelease)

  return problems

def findHashUsedByAnotherName(nvmHash: int, variable: StoredVariable, releases: tuple[Release, ...]) -> list[MapProblem]:
  """Finds a released variable with a different name but the same NVM hash, so its stored value would be used."""
  for release in releases:
    releasedVariable = release.storedVariables.get(nvmHash)
    if (releasedVariable is not None) and (releasedVariable.nvmName != variable.nvmName):
      message = (f"has the same NVM hash as {releasedVariable.nvmName} in release {release.info.version}, "
                 f"so it must be renamed")
      return [MapProblem(Severity.ERROR, message, variable.blockIndex, variable.variableIndex, VariableField.NAME)]
  return []

def isStoredInRelease(nvmHash: int, variable: StoredVariable, release: Release) -> bool:
  """Returns whether a release stores a variable with the same name and type."""
  releasedVariable = release.storedVariables.get(nvmHash)
  return ((releasedVariable is not None)                   and
          (releasedVariable.nvmName  == variable.nvmName)  and
          (releasedVariable.dataType == variable.dataType))

def findReusedName(nvmHash: int, variable: StoredVariable, releases: tuple[Release, ...]) -> list[MapProblem]:
  """Finds a name and type that was stored in one release, then not in a later one, and is now back.

  A Node that skipped the later release would restore the old value.
  """
  lastStoredVersion = ""
  for release in releases:
    if isStoredInRelease(nvmHash, variable, release):
      lastStoredVersion = release.info.version
    elif lastStoredVersion != "":
      message = (f"was stored as {variable.dataType} in release {lastStoredVersion} but not in release "
                 f"{release.info.version}, so a Node could restore an old value. It must be renamed")
      return [MapProblem(Severity.ERROR, message, variable.blockIndex, variable.variableIndex, VariableField.NAME)]
  return []

def findChangedUnits(storedVariables: dict[int, StoredVariable], latestRelease: Release) -> list[MapProblem]:
  """Finds variables that keep their stored value, but now have different units."""
  problems: list[MapProblem] = []
  for nvmHash, variable in storedVariables.items():
    if not isStoredInRelease(nvmHash, variable, latestRelease):
      continue
    releasedUnits = latestRelease.storedVariables[nvmHash].units
    if releasedUnits != variable.units:
      message = (f"the units changed from '{releasedUnits}' to '{variable.units}' since release "
                 f"{latestRelease.info.version}, but stored values will be kept as they are")
      problems.append(MapProblem(Severity.WARNING, message, variable.blockIndex, variable.variableIndex, VariableField.UNITS))
  return problems

def findResetVariables(memoryMap:       MemoryMap,
                       storedVariables: dict[int, StoredVariable],
                       latestRelease:   Release) -> list[MapProblem]:
  """Finds released variables whose stored values will be lost. Returns one warning per released block."""
  resetNamesByBlock: dict[str, list[str]] = {}
  for nvmHash, releasedVariable in latestRelease.storedVariables.items():
    currentVariable = storedVariables.get(nvmHash)
    isStillStored   = (currentVariable is not None) and (currentVariable.dataType == releasedVariable.dataType)
    if not isStillStored:
      resetNamesByBlock.setdefault(releasedVariable.blockName, []).append(releasedVariable.variableName)

  blockIndexByName = {convertToPascalName(block.name).upper(): index for index, block in enumerate(memoryMap.blocks)}
  problems: list[MapProblem] = []
  for blockName, variableNames in resetNamesByBlock.items():
    countText = "1 stored variable" if (len(variableNames) == 1) else f"{len(variableNames)} stored variables"
    message   = (f"{countText} from '{blockName}' in release {latestRelease.info.version} will reset to default, "
                 f"because of a rename, removal or type change")
    problems.append(MapProblem(Severity.WARNING,
                               message,
                               blockIndexByName.get(convertToPascalName(blockName).upper()),
                               details="\n".join(variableNames)))
  return problems

def checkNewVersion(version: str, memoryMap: MemoryMap, mapFilePath: Path) -> None:
  """Raises a ReleaseError if a release can't be saved with this version."""
  releaseFolder = findReleaseFolder(memoryMap, mapFilePath)
  if releaseFolder is None:
    raise ReleaseError("Set a release folder in Map Settings before saving a release.")
  if re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._-]*", version) is None:
    raise ReleaseError(VERSION_RULE)

  releases      = readReleaseHistory(memoryMap, mapFilePath).releases
  versionExists = any(release.info.version.lower() == version.lower() for release in releases)
  if versionExists or buildReleasePath(version, memoryMap, releaseFolder).exists():
    raise ReleaseError(f"Version {version} already exists. Releases can't be changed, so choose a new version.")

def buildReleasePath(version: str, memoryMap: MemoryMap, releaseFolder: Path) -> Path:
  """Returns the path of a release file, such as Releases/MotorController_1.2.0.yaml."""
  return releaseFolder / f"{convertToPascalName(memoryMap.name)}_{version}{MAP_FILE_EXTENSION}"

def saveRelease(memoryMap: MemoryMap, mapFilePath: Path, releaseInfo: ReleaseInfo) -> Path:
  """Saves a copy of a map as a new release and returns its path. An existing file is never overwritten."""
  checkNewVersion(releaseInfo.version, memoryMap, mapFilePath)
  releasePath = buildReleasePath(releaseInfo.version, memoryMap, mapFilePath.parent / memoryMap.releaseFolder)
  fileBytes   = buildReleaseText(memoryMap, releaseInfo).encode("utf-8")

  try:
    releaseFile = open(releasePath, "xb")
  except OSError as error:
    raise ReleaseError(f"{releasePath} can't be created: {error.strerror}")

  try:
    with releaseFile:
      releaseFile.write(fileBytes)
  except OSError as error:
    releasePath.unlink(missing_ok=True)
    raise ReleaseError(f"{releasePath} can't be written: {error.strerror}")
  return releasePath
