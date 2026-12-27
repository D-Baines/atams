import json
from   Generator.CppFiles  import (ATAMS_VERSION_MAJOR, ATAMS_VERSION_MINOR, NUMBER_OF_UNIVERSAL_VARIABLES, GenerationInfo,
                                   buildTypeEnumName)
from   Map.AtamsCRC32      import CRC32
from   Map.CppNames        import convertToPascalName, convertToVariableName
from   Map.MemoryMap       import DataBlock, MemoryMap, Variable
from   Map.VariableOptions import ACCESS_READ_WRITE, WIDGET_INPUT, WIDGET_VALUE, convertToDataType

def buildWidgetsFile(memoryMap: MemoryMap, generationInfo: GenerationInfo) -> dict[str, str]:
  """Returns the Hub's .widgets.json text, listed by file name. The Atams GUI uses it to describe a map."""
  fileName    = "Map" + convertToPascalName(memoryMap.name) + ".widgets.json"
  fileContent = {
    "genInfo":   buildGenInfo(generationInfo),
    "variables": buildVariableList(memoryMap),
  }
  return {fileName: addFileChecksum(json.dumps(fileContent, indent=2))}

def addFileChecksum(fileText: str) -> str:
  """Adds a first line with the CRC32 of the rest of the text. The Atams GUI refuses a file that doesn't match it.

  The line must match validateFileChecksum in the Atams GUI (AtamsWidgetMap.cpp).
  """
  fileChecksum = CRC32().calculateCrc(fileText.encode("utf-8"))
  return fileText.replace("{\n", f'{{\n  "fileChecksum": {fileChecksum},\n', 1)

def buildGenInfo(generationInfo: GenerationInfo) -> dict[str, int]:
  """Returns the same values as s_genInfo in the generated C++."""
  timeStamp = generationInfo.timeStamp
  return {
    "atamsVersionMajor": ATAMS_VERSION_MAJOR,
    "atamsVersionMinor": ATAMS_VERSION_MINOR,
    "genDay":            timeStamp.day,
    "genMonth":          timeStamp.month,
    "genYear":           timeStamp.year,
    "genHour":           timeStamp.hour,
    "genMinute":         timeStamp.minute,
    "genSecond":         timeStamp.second,
    "genChecksum":       generationInfo.mapChecksum,
    "noOfVars":          generationInfo.numberOfVariables,
  }

def buildVariableList(memoryMap: MemoryMap) -> list[dict[str, object]]:
  """Returns the entry of every variable in the map, in var ID order."""
  entries: list[dict[str, object]] = []
  varId = NUMBER_OF_UNIVERSAL_VARIABLES
  for block in memoryMap.blocks:
    for variable in block.variables:
      entries.append(buildVariableEntry(block, variable, varId))
      varId += 1
  return entries

def buildVariableEntry(block: DataBlock, variable: Variable, varId: int) -> dict[str, object]:
  """Returns the entry of one variable. Fields that aren't set in the map are left out."""
  isWritable    = (variable.access == ACCESS_READ_WRITE)
  defaultWidget = WIDGET_INPUT if isWritable else WIDGET_VALUE

  entry: dict[str, object] = {
    "varID":       varId,
    "name":        "VAR_" + convertToVariableName(variable.name),
    "displayName": variable.name,
    "block":       "Block" + convertToPascalName(block.name),
    "type":        buildTypeEnumName(variable.dataType),
    "access":      "ACCESS_WRITE" if isWritable else "ACCESS_READ",
    "NVMStorage":  variable.isNvm,
    "widget":      variable.widget or defaultWidget,
  }
  if len(variable.options) > 0:
    entry["options"] = [{"value": convertToDataType(option.value, variable.dataType), "label": option.label}
                        for option in variable.options]
  if variable.optionMask is not None:
    entry["optionMask"] = convertToDataType(variable.optionMask, variable.dataType)
  if variable.minLimit is not None:
    entry["minLimit"] = convertToDataType(variable.minLimit, variable.dataType)
  if variable.maxLimit is not None:
    entry["maxLimit"] = convertToDataType(variable.maxLimit, variable.dataType)
  if variable.units != "":
    entry["units"] = variable.units
  if variable.description != "":
    entry["description"] = variable.description
  return entry
