from dataclasses            import dataclass
from datetime               import datetime
from pathlib                import Path
from Generator.MapChecksums import (NVM_FOOTER_SIZE, NVM_HEADER_SIZE, NVM_VAR_ENTRY_HEADER_SIZE, calculateMapChecksum,
                                    calculateNvmChecksum, calculateNvmSize)
from Map.CppNames           import (UNIVERSAL_VARIABLE_NAMES, buildNvmName, calculateNvmHash, convertToPascalName,
                                    convertToVariableName)
from Map.MemoryMap          import DataBlock, MemoryMap, Number, Variable, countVariables
from Map.VariableOptions    import ACCESS_READ_WRITE, FLOAT_TYPE_NAME, convertToDataType

TEMPLATES_FOLDER = Path(__file__).parent / "Templates"
TEMPLATE_MARKER  = "$$$AUTOGEN$$$"

FRAMEWORK_NAME                = "Atams"
NUMBER_OF_UNIVERSAL_VARIABLES = len(UNIVERSAL_VARIABLE_NAMES)

# Must match Atams::ATAMS_VERSION_MAJOR and ATAMS_VERSION_MINOR. The generated files check them with a static_assert.
ATAMS_VERSION_MAJOR = 0
ATAMS_VERSION_MINOR = 1

# Template sections that are filled with a list, where the newline after the last item must be removed
LIST_SECTIONS = ["VAR_ID_LIST",
                 "DATA_BLOCK_FILE_INCLUDES",
                 "INIT_MAP_GEN_INFO_DEFINITION",
                 "INIT_USER_DEFAULTS_DEFINITION"]

# Unsigned types need a U after their values
UNSIGNED_TYPE_NAMES = ["uint8_t", "uint16_t", "uint32_t"]

# The Universal Block variables set by initGenInfo, and the GenInfo_t field each is set from
GEN_INFO_FIELDS: dict[str, str] = {
  "ATAMS_VERSION_MAJOR": "atamsVersionMajor",
  "ATAMS_VERSION_MINOR": "atamsVersionMinor",
  "MAP_GEN_DAY":         "genDay",
  "MAP_GEN_MONTH":       "genMonth",
  "MAP_GEN_YEAR":        "genYear",
  "MAP_GEN_HOUR":        "genHour",
  "MAP_GEN_MINUTE":      "genMinute",
  "MAP_GEN_SECOND":      "genSecond",
  "MAP_CHECKSUM":        "genChecksum",
  "MAP_NUMBER_OF_VARS":  "noOfVars",
}

@dataclass(frozen=True)
class GenerationInfo:
  """Values that identify one generation. The Hub and Node files of a map must hold the same ones."""
  timeStamp:         datetime
  mapChecksum:       int
  nvmChecksum:       int
  numberOfVariables: int  # Includes the Universal Block's variables

def buildGenerationInfo(memoryMap: MemoryMap, timeStamp: datetime) -> GenerationInfo:
  """Returns the generation values for a map."""
  return GenerationInfo(timeStamp         = timeStamp,
                        mapChecksum       = calculateMapChecksum(memoryMap),
                        nvmChecksum       = calculateNvmChecksum(memoryMap),
                        numberOfVariables = NUMBER_OF_UNIVERSAL_VARIABLES + countVariables(memoryMap))

def buildNodeCppFiles(memoryMap: MemoryMap, generationInfo: GenerationInfo) -> dict[str, str]:
  """Returns the text of every Node C++ file, listed by file name."""
  return buildCppFiles(memoryMap, generationInfo, "MapTemplateHppNode.txt", "MapTemplateCppNode.txt", False)

def buildHubCppFiles(memoryMap: MemoryMap, generationInfo: GenerationInfo) -> dict[str, str]:
  """Returns the text of every Hub C++ file, listed by file name."""
  return buildCppFiles(memoryMap, generationInfo, "MapTemplateHppHub.txt", "MapTemplateCppHub.txt", True)

def buildCppFiles(memoryMap:       MemoryMap,
                  generationInfo:  GenerationInfo,
                  hppTemplateName: str,
                  cppTemplateName: str,
                  isHub:           bool) -> dict[str, str]:
  """Returns the map header, map source and block headers for the Node or the Hub."""
  mapFileName = "Map" + convertToPascalName(memoryMap.name)
  mapSections = buildMapSections(memoryMap, generationInfo, isHub)

  files: dict[str, str] = {}
  files[mapFileName + ".hpp"] = fillTemplate(hppTemplateName, mapSections)
  files[mapFileName + ".cpp"] = fillTemplate(cppTemplateName, mapSections)

  firstVarId = NUMBER_OF_UNIVERSAL_VARIABLES
  for block in memoryMap.blocks:
    blockFileName        = "Block" + convertToPascalName(block.name) + ".hpp"
    files[blockFileName] = fillTemplate("BlockTemplateHpp.txt", buildBlockSections(memoryMap, block, firstVarId))
    firstVarId          += len(block.variables)
  return files

def fillTemplate(templateName: str, sections: dict[str, str]) -> str:
  """Returns a template with each $$$AUTOGEN$$$SECTION_NAME$$$AUTOGEN$$$ replaced by that section's text."""
  templateText = (TEMPLATES_FOLDER / templateName).read_text(encoding="utf-8")

  # Splitting at the markers gives template text and section names in turn, starting with template text
  templateParts = templateText.split(TEMPLATE_MARKER)
  outputText    = ""
  for partIndex, templatePart in enumerate(templateParts):
    isSectionName = (partIndex % 2) == 1
    if not isSectionName:
      outputText += templatePart
      continue
    outputText += sections[templatePart]
    # An empty list removes the newline before it instead, which matches Autogen's output
    if templatePart in LIST_SECTIONS:
      outputText = outputText[:-1]
  return outputText

def buildMapSections(memoryMap: MemoryMap, generationInfo: GenerationInfo, isHub: bool) -> dict[str, str]:
  """Returns the text for each section of the map templates, listed by section name."""
  timeStamp = generationInfo.timeStamp
  return {
    "MAP_NAME_PASCAL":                  convertToPascalName(memoryMap.name),
    "FRAMEWORK_NAME":                   FRAMEWORK_NAME,
    "VAR_INFO_LIST":                    buildVarInfoList(memoryMap, isHub),
    "DATA_BLOCK_FILE_INCLUDES":         buildBlockIncludes(memoryMap),
    "INIT_MAP_GEN_INFO_DEFINITION":     buildGenInfoSetters(),
    "INIT_USER_DEFAULTS_DEFINITION":    buildDefaultSetters(memoryMap),
    "VERSION_MAJOR":                    f"{ATAMS_VERSION_MAJOR}U",
    "VERSION_MINOR":                    f"{ATAMS_VERSION_MINOR}U",
    "GENERATION_DAY":                   f"{timeStamp.day}U",
    "GENERATION_MONTH":                 f"{timeStamp.month}U",
    "GENERATION_YEAR":                  f"{timeStamp.year}U",
    "GENERATION_HOUR":                  f"{timeStamp.hour}U",
    "GENERATION_MINUTE":                f"{timeStamp.minute}U",
    "GENERATION_SECOND":                f"{timeStamp.second}U",
    "GENERATION_CHECKSUM":              f"{generationInfo.mapChecksum}U",
    "GENERATION_NVM_CHECKSUM":          f"{generationInfo.nvmChecksum}U",
    "NUMBER_OF_VARS":                   f"{generationInfo.numberOfVariables}U",
    "REQUIRED_NVM_SIZE":                f"{calculateNvmSize(memoryMap)}U",
    "NVM_HEADER_SIZE_MIRROR":           f"{NVM_HEADER_SIZE}U",
    "NVM_FOOTER_SIZE_MIRROR":           f"{NVM_FOOTER_SIZE}U",
    "NVM_VAR_ENTRY_HEADER_SIZE_MIRROR": f"{NVM_VAR_ENTRY_HEADER_SIZE}U",
  }

def buildBlockSections(memoryMap: MemoryMap, block: DataBlock, firstVarId: int) -> dict[str, str]:
  """Returns the text for each section of the block template, listed by section name."""
  return {
    "MAP_NAME_PASCAL":   convertToPascalName(memoryMap.name),
    "FRAMEWORK_NAME":    FRAMEWORK_NAME,
    "BLOCK_NAME_PASCAL": convertToPascalName(block.name),
    "VAR_ID_LIST":       buildVarIdList(block, firstVarId),
    "NUMBER_OF_VARS":    f"{len(block.variables)}U",
    "DEFAULTS":          buildDefaultList(block),
  }

def buildBlockIncludes(memoryMap: MemoryMap) -> str:
  """Returns an include line for each block."""
  return "".join(f'#include "Block{convertToPascalName(block.name)}.hpp"\n' for block in memoryMap.blocks)

def buildVarInfoList(memoryMap: MemoryMap, isHub: bool) -> str:
  """Returns the VarInfo_t entry of every variable in the map."""
  entries: list[str] = []
  for block in memoryMap.blocks:
    entries += [buildVarInfoEntry(block, variable, isHub) for variable in block.variables]
  entriesText = "".join(entries)

  # The last entry is followed directly by the end of the list, unless the last block is empty
  isLastBlockFilled = (len(memoryMap.blocks) > 0) and (len(memoryMap.blocks[-1].variables) > 0)
  return entriesText.removesuffix(",\n") if isLastBlockFilled else entriesText

def buildVarInfoEntry(block: DataBlock, variable: Variable, isHub: bool) -> str:
  """Returns the VarInfo_t entry of one variable. Only the Node uses the NVM fields."""
  blockName    = convertToPascalName(block.name)
  variableName = convertToVariableName(variable.name)
  accessName   = "WRITE" if (variable.access == ACCESS_READ_WRITE) else "READ"
  nvmStorage   = "ATAMS_TRUE" if variable.isNvm else "ATAMS_FALSE"
  nvmHash      = calculateNvmHash(buildNvmName(block.name, variable.name))

  entry  = f"  /* [Block{blockName}::VAR_{variableName}] = */\n"
  entry +=  "  {\n"
  entry += f"    /* .type           = */ Atams::{buildTypeEnumName(variable.dataType)},\n"
  entry += f"    /* .externalAccess = */ Atams::ACCESS_{accessName},\n"
  if not isHub:
    entry += f"    /* .NVMStorage     = */ Atams::{nvmStorage},\n"
    entry += f"    /* .nvmHash        = */ 0x{nvmHash:08X}U,\n"
  entry +=  "  },\n"
  return entry

def buildTypeEnumName(typeName: str) -> str:
  """Converts a data type to its Atams::VarType_t name, such as uint8_t to TYPE_UINT8."""
  return "TYPE_" + typeName.removesuffix("_t").upper()

def buildGenInfoSetters() -> str:
  """Returns the lines that set the Universal Block's generation variables."""
  return "".join(f"  if (!error) error = Atams::setVar(BlockUniversal::VAR_{variableName}, s_genInfo.{fieldName});\n"
                 for variableName, fieldName in GEN_INFO_FIELDS.items())

def buildDefaultSetters(memoryMap: MemoryMap) -> str:
  """Returns the lines that set every variable that has a default."""
  lines: list[str] = []
  for block in memoryMap.blocks:
    blockName = "Block" + convertToPascalName(block.name)
    for variable in block.variables:
      if variable.default is not None:
        variableName = convertToVariableName(variable.name)
        lines.append(f"  if (!error) error = Atams::setVar({blockName}::VAR_{variableName}, "
                     f"{blockName}::DEFAULT_{variableName});\n")
  return "".join(lines)

def buildVarIdList(block: DataBlock, firstVarId: int) -> str:
  """Returns the VAR_ constant of every variable in a block, with the values lined up."""
  variableNames = [convertToVariableName(variable.name) for variable in block.variables]
  longestName   = findLongestLength(variableNames)
  return "".join(f"inline constexpr VarID_t VAR_{variableName.ljust(longestName)} {{{varId}U}};\n"
                 for varId, variableName in enumerate(variableNames, firstVarId))

def buildDefaultList(block: DataBlock) -> str:
  """Returns the DEFAULT_ constant of every variable in a block that has a default, with the values lined up."""
  variablesWithDefaults = [variable for variable in block.variables if (variable.default is not None)]
  longestType = findLongestLength([variable.dataType for variable in block.variables])
  longestName = findLongestLength([convertToVariableName(variable.name) for variable in variablesWithDefaults])

  lines: list[str] = []
  for variable in variablesWithDefaults:
    typeText     = variable.dataType.ljust(longestType)
    variableName = convertToVariableName(variable.name).ljust(longestName)
    valueText    = buildCppValue(variable.default, variable.dataType)
    lines.append(f"inline constexpr {typeText} DEFAULT_{variableName} {{{valueText}}};\n")
  return "".join(lines)

def findLongestLength(texts: list[str]) -> int:
  """Returns the length of the longest text, or 0 if there are none."""
  return max((len(text) for text in texts), default=0)

def buildCppValue(value: Number, typeName: str) -> str:
  """Returns a value as a C++ constant, such as 100.0F for a float or 100U for an unsigned integer."""
  valueText = str(convertToDataType(value, typeName))
  if typeName in UNSIGNED_TYPE_NAMES:
    return valueText + "U"
  # Very large and small floats are written like 1e-07, which Autogen leaves without an F
  if (typeName == FLOAT_TYPE_NAME) and ("e" not in valueText):
    return valueText + "F"
  return valueText
