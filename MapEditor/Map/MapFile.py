import hashlib
import io
import os
import re
from   dataclasses              import dataclass
from   datetime                 import datetime
from   pathlib                  import Path
from   ruamel.yaml              import YAML
from   ruamel.yaml.comments     import CommentedMap, CommentedSeq
from   ruamel.yaml.error        import MarkedYAMLError, YAMLError
from   ruamel.yaml.scalarstring import DoubleQuotedScalarString
from   Map.MemoryMap            import DataBlock, MemoryMap, Number, Variable, VariableOption

# Raised only when the layout of the file changes
FORMAT_VERSION = 1

MAP_FILE_EXTENSION = ".yaml"
LONGEST_LINE       = 1000000  # Stops long text being split over several lines

MAP_FIELDS      = ["formatVersion", "name", "releaseFolder", "release", "blocks"]
RELEASE_FIELDS  = ["version", "savedAt", "mapChecksum", "nvmChecksum", "fileHash"]

# The line in a release that holds the SHA-256 of the rest of its text
FILE_HASH_LINE = re.compile(r'^  fileHash: "([0-9a-f]{64})"\n', re.MULTILINE)
BLOCK_FIELDS    = ["name", "variables"]
VARIABLE_FIELDS = ["name", "type", "access", "units", "min", "max", "default", "nvm", "description", "widget", "options",
                   "optionMask"]

class MapFileError(Exception):
  """A map file can't be read. The message says why."""

@dataclass(frozen=True)
class ReleaseInfo:
  """The release section of a released map file. The checksums are the same as in the generated C++."""
  version:     str
  savedAt:     datetime
  mapChecksum: int
  nvmChecksum: int

def readFileText(filePath: Path) -> str:
  """Returns the text of a map file."""
  try:
    return filePath.read_bytes().decode("utf-8")
  except FileNotFoundError:
    raise MapFileError(f"{filePath} doesn't exist")
  except OSError as error:
    raise MapFileError(f"{filePath} can't be read: {error.strerror}")
  except UnicodeDecodeError:
    raise MapFileError(f"{filePath} isn't a text file")

def writeFileText(filePath: Path, fileText: str) -> None:
  """Replaces a map file. If this fails, the existing file is left as it was."""
  targetPath    = filePath.resolve()
  temporaryPath = targetPath.with_name(targetPath.name + ".tmp")
  try:
    with open(temporaryPath, "wb") as temporaryFile:
      temporaryFile.write(fileText.encode("utf-8"))
      temporaryFile.flush()
      os.fsync(temporaryFile.fileno())
    os.replace(temporaryPath, targetPath)
  finally:
    temporaryPath.unlink(missing_ok=True)

def readMapFile(filePath: Path) -> MemoryMap:
  """Reads a map that can be edited. Releases are refused, because they must never change."""
  return parseMapText(readFileText(filePath))

def parseMapText(fileText: str) -> MemoryMap:
  """Converts the text of a map file to a map. Releases are refused, because they must never change."""
  fileData = parseYaml(fileText)
  if "release" in fileData:
    raise MapFileError("This is a release, so it can't be edited. To go back to it, copy the file and delete "
                       "the release section from the copy.")
  return readMemoryMap(fileData)

def isReleaseText(fileText: str) -> bool:
  """Returns whether the text of a map file is a release."""
  return "release" in parseYaml(fileText)

def parseReleaseText(fileText: str) -> tuple[ReleaseInfo, MemoryMap]:
  """Converts the text of a release to its release section and its map."""
  fileData = parseYaml(fileText)
  if "release" not in fileData:
    raise MapFileError("it has no release section")
  return (readReleaseInfo(fileData), readMemoryMap(fileData))

def buildReleaseText(memoryMap: MemoryMap, releaseInfo: ReleaseInfo) -> str:
  """Converts a map to the text of a release, ending its release section with the hash of the rest of the text."""
  fileHash = calculateFileHash(buildMapText(memoryMap, releaseInfo))
  return buildMapText(memoryMap, releaseInfo, fileHash)

def calculateFileHash(textWithoutHashLine: str) -> str:
  """Returns the SHA-256 of a release's text without its fileHash line. Line endings are ignored, as Git can change them."""
  return hashlib.sha256(textWithoutHashLine.replace("\r\n", "\n").encode("utf-8")).hexdigest()

def isReleaseUnchanged(fileText: str) -> bool:
  """Returns whether a release's text still matches the fileHash it was saved with."""
  normalisedText                 = fileText.replace("\r\n", "\n")
  textWithoutHashLine, lineCount = FILE_HASH_LINE.subn("", normalisedText)
  if lineCount != 1:
    return False
  storedHash = FILE_HASH_LINE.search(normalisedText).group(1)
  return calculateFileHash(textWithoutHashLine) == storedHash

def buildMapText(memoryMap: MemoryMap, releaseInfo: ReleaseInfo | None = None, fileHash: str = "") -> str:
  """Converts a map to the text of its file. The release section is only added to releases."""
  fileData: dict[str, object] = {}
  fileData["formatVersion"]   = FORMAT_VERSION
  fileData["name"]            = quoteText(memoryMap.name)

  if memoryMap.releaseFolder != "":
    fileData["releaseFolder"] = quoteText(memoryMap.releaseFolder)

  if releaseInfo is not None:
    fileData["release"] = {
      "version":     quoteText(releaseInfo.version),
      "savedAt":     quoteText(releaseInfo.savedAt.isoformat(sep=" ", timespec="seconds")),
      "mapChecksum": releaseInfo.mapChecksum,
      "nvmChecksum": releaseInfo.nvmChecksum,
    }
    if fileHash != "":
      fileData["release"]["fileHash"] = quoteText(fileHash)

  fileData["blocks"] = [buildBlockData(block) for block in memoryMap.blocks]

  yamlWriter       = YAML()
  yamlWriter.width = LONGEST_LINE
  yamlWriter.indent(mapping=2, sequence=4, offset=2)
  textStream = io.StringIO()
  yamlWriter.dump(fileData, textStream)
  return textStream.getvalue()

def buildBlockData(block: DataBlock) -> dict[str, object]:
  """Returns a block as it is laid out in the file."""
  return {
    "name":      quoteText(block.name),
    "variables": [buildVariableData(variable) for variable in block.variables],
  }

def buildVariableData(variable: Variable) -> dict[str, object]:
  """Returns a variable as it is laid out in the file, without its unset fields."""
  allFields: dict[str, object] = {
    "name":        quoteText(variable.name),
    "type":        variable.dataType,
    "access":      variable.access,
    "units":       quoteText(variable.units),
    "min":         variable.minLimit,
    "max":         variable.maxLimit,
    "default":     variable.default,
    "nvm":         variable.isNvm,
    "description": quoteText(variable.description),
    "widget":      variable.widget,
    "options":     {option.value: quoteText(option.label) for option in variable.options},
    "optionMask":  variable.optionMask,
  }

  variableData: dict[str, object] = {}
  for fieldName, value in allFields.items():
    isUnset = (value is None) or (value is False) or (value == "") or (value == {})
    if not isUnset:
      variableData[fieldName] = value
  return variableData

def quoteText(text: str) -> DoubleQuotedScalarString:
  """Marks text to be written in quotes, so that text such as Off is never read as another type."""
  return DoubleQuotedScalarString(text)

def parseYaml(fileText: str) -> CommentedMap:
  """Reads YAML text and checks that it is a map file this version of the app can open."""
  try:
    fileData = YAML().load(fileText)
  except MarkedYAMLError as error:
    lineText = f"line {error.problem_mark.line + 1}: " if (error.problem_mark is not None) else ""
    problem  = (error.problem or "invalid YAML").splitlines()[0]
    raise MapFileError(f"{lineText}{problem}")
  except (YAMLError, ValueError) as error:
    raise MapFileError(f"the YAML is invalid: {error}")

  if (not isinstance(fileData, CommentedMap)) or ("formatVersion" not in fileData):
    raise MapFileError("this isn't an Atams map file, because it has no formatVersion")

  formatVersion = readWholeNumber(fileData, "formatVersion")
  if formatVersion > FORMAT_VERSION:
    raise MapFileError(f"this map has format version {formatVersion}, but this app only supports up to "
                       f"version {FORMAT_VERSION}. Update the app to open it.")
  if formatVersion < 1:
    raise MapFileError(f"{formatVersion} isn't a valid format version")

  checkFieldNames(fileData, MAP_FIELDS)
  return fileData

def readReleaseInfo(fileData: CommentedMap) -> ReleaseInfo:
  """Reads the release section of a release."""
  releaseData = fileData["release"]
  if not isinstance(releaseData, CommentedMap):
    raise MapFileError("the release section is invalid")
  checkFieldNames(releaseData, RELEASE_FIELDS)

  version = readText(releaseData, "version")
  if version == "":
    raise MapFileError("the release section has no version")

  try:
    savedAt = datetime.fromisoformat(readText(releaseData, "savedAt"))
  except ValueError:
    raise MapFileError("savedAt in the release section isn't a date and time")
  if savedAt.tzinfo is None:
    raise MapFileError("savedAt in the release section has no UTC offset, such as +00:00")

  return ReleaseInfo(version     = version,
                     savedAt     = savedAt,
                     mapChecksum = readWholeNumber(releaseData, "mapChecksum"),
                     nvmChecksum = readWholeNumber(releaseData, "nvmChecksum"))

def readMemoryMap(fileData: CommentedMap) -> MemoryMap:
  """Reads everything except the format version and release section."""
  blocks = [readBlock(blockData) for blockData in readList(fileData, "blocks")]
  return MemoryMap(name          = readText(fileData, "name"),
                   releaseFolder = readText(fileData, "releaseFolder"),
                   blocks        = tuple(blocks))

def readBlock(blockData: CommentedMap) -> DataBlock:
  """Reads one block and its variables."""
  checkFieldNames(blockData, BLOCK_FIELDS)
  variables = [readVariable(variableData) for variableData in readList(blockData, "variables")]
  return DataBlock(readText(blockData, "name"), tuple(variables))

def readVariable(variableData: CommentedMap) -> Variable:
  """Reads one variable. Missing fields are left unset."""
  checkFieldNames(variableData, VARIABLE_FIELDS)
  return Variable(name        = readText(variableData,    "name"),
                  dataType    = readText(variableData,    "type"),
                  access      = readText(variableData,    "access"),
                  units       = readText(variableData,    "units"),
                  minLimit    = readNumber(variableData,  "min"),
                  maxLimit    = readNumber(variableData,  "max"),
                  default     = readNumber(variableData,  "default"),
                  isNvm       = readBool(variableData,    "nvm"),
                  description = readText(variableData,    "description"),
                  widget      = readText(variableData,    "widget"),
                  options     = readOptions(variableData, "options"),
                  optionMask  = readNumber(variableData,  "optionMask"))

def checkFieldNames(data: CommentedMap, allowedNames: list[str]) -> None:
  """Refuses unknown fields, because they would be lost when the map is saved."""
  for fieldName in data:
    if fieldName not in allowedNames:
      raise MapFileError(f"line {data.lc.key(fieldName)[0] + 1}: '{fieldName}' isn't a known field")

def buildFieldError(data: CommentedMap, fieldName: str, expected: str) -> MapFileError:
  """Returns the error for a field that holds the wrong kind of value."""
  return MapFileError(f"line {data.lc.key(fieldName)[0] + 1}: {fieldName} must be {expected}")

def readText(data: CommentedMap, fieldName: str) -> str:
  """Returns a text field, or "" if it is missing."""
  value = data.get(fieldName, "")
  if not isinstance(value, str):
    raise buildFieldError(data, fieldName, "text in quotes")
  return str(value)

def isNumber(value: object) -> bool:
  """Returns whether a value is a number. Python treats True and False as numbers, so they are excluded."""
  return isinstance(value, (int, float)) and (not isinstance(value, bool))

def convertToPlainNumber(value: Number) -> Number:
  """Removes the formatting details that the YAML reader attaches to numbers."""
  return int(value) if isinstance(value, int) else float(value)

def readNumber(data: CommentedMap, fieldName: str) -> Number | None:
  """Returns a number field, or None if it is missing."""
  if fieldName not in data:
    return None
  if not isNumber(data[fieldName]):
    raise buildFieldError(data, fieldName, "a number")
  return convertToPlainNumber(data[fieldName])

def readWholeNumber(data: CommentedMap, fieldName: str) -> int:
  """Returns a whole number field that must be present."""
  if fieldName not in data:
    raise MapFileError(f"{fieldName} is missing")
  value = readNumber(data, fieldName)
  if not isinstance(value, int):
    raise buildFieldError(data, fieldName, "a whole number")
  return value

def readBool(data: CommentedMap, fieldName: str) -> bool:
  """Returns a true or false field, or False if it is missing."""
  value = data.get(fieldName, False)
  if not isinstance(value, bool):
    raise buildFieldError(data, fieldName, "true or false")
  return value

def readList(data: CommentedMap, fieldName: str) -> list[CommentedMap]:
  """Returns a list of blocks or variables, which is empty if it is missing."""
  items = data.get(fieldName, [])
  if (not isinstance(items, (CommentedSeq, list))) or (not all(isinstance(item, CommentedMap) for item in items)):
    raise buildFieldError(data, fieldName, "a list")
  return list(items)

def readOptions(data: CommentedMap, fieldName: str) -> tuple[VariableOption, ...]:
  """Returns the options of a variable, in the order they are written."""
  if fieldName not in data:
    return ()
  optionData = data[fieldName]
  if not isinstance(optionData, CommentedMap):
    raise buildFieldError(data, fieldName, 'a list of values and labels, such as 0: "Off"')

  options: list[VariableOption] = []
  for value, label in optionData.items():
    if (not isNumber(value)) or (not isinstance(label, str)):
      raise buildFieldError(optionData, value, 'a number followed by a label in quotes, such as 0: "Off"')
    options.append(VariableOption(convertToPlainNumber(value), str(label)))
  return tuple(options)
