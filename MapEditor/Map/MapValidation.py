from dataclasses         import dataclass
from enum                import Enum
from Map.CppNames        import (UNIVERSAL_BLOCK_NAME, UNIVERSAL_VARIABLE_NAMES, buildNvmName, calculateNvmHash,
                                 convertToPascalName, convertToVariableName, isValidName)
from Map.MemoryMap       import MemoryMap, Number, Variable, VariableField
from Map.VariableOptions import (ACCESS_LEVELS, ACCESS_READ_ONLY, DATA_TYPES, FLOAT_TYPE_NAME, OPTION_WIDGETS, WIDGETS,
                                 WRITABLE_WIDGETS, DataType, fitsDataType)

NAME_RULE = "must start with a letter and only use letters, numbers, spaces and underscores"

class Severity(Enum):
  ERROR   = "Error"
  WARNING = "Warning"

@dataclass(frozen=True)
class MapProblem:
  """One error or warning, and the part of the map it belongs to."""
  severity:      Severity
  message:       str
  blockIndex:    int | None           = None  # None for a problem with the whole map
  variableIndex: int | None           = None  # None for a problem with the whole block
  field:         VariableField | None = None
  details:       str                  = ""    # Extra text, shown as a tooltip

# A problem with one variable, before its position in the map is added
VariableProblem = tuple[Severity, VariableField, str]

def findMapProblems(memoryMap: MemoryMap) -> list[MapProblem]:
  """Returns every error and warning in a map, without checking it against its releases."""
  problems: list[MapProblem] = []

  if not isValidName(memoryMap.name):
    problems.append(MapProblem(Severity.ERROR, f"the map name '{memoryMap.name}' {NAME_RULE}"))

  problems += findBlockNameProblems(memoryMap)

  for blockIndex, block in enumerate(memoryMap.blocks):
    for variableIndex, variable in enumerate(block.variables):
      for severity, field, message in findVariableProblems(variable):
        problems.append(MapProblem(severity, message, blockIndex, variableIndex, field))
    problems += findRepeatedVariableNames(memoryMap, blockIndex)

  problems += findRepeatedNvmHashes(memoryMap)
  return problems

def hasErrors(problems: list[MapProblem]) -> bool:
  """Returns whether any of the problems is an error."""
  return countProblems(problems, Severity.ERROR) > 0

def countProblems(problems: list[MapProblem], severity: Severity) -> int:
  """Returns the number of problems with the given severity."""
  return sum(1 for problem in problems if (problem.severity == severity))

def describeProblem(problem: MapProblem, memoryMap: MemoryMap) -> str:
  """Returns a problem as one line of text, such as "Speed / Target Speed: default 4000 is above max 3000"."""
  if problem.blockIndex is None:
    return f"Map: {problem.message}"

  block    = memoryMap.blocks[problem.blockIndex]
  location = block.name or f"Block {problem.blockIndex + 1}"

  if problem.variableIndex is not None:
    variableName = block.variables[problem.variableIndex].name or f"Row {problem.variableIndex + 1}"
    location     = f"{location} / {variableName}"

  return f"{location}: {problem.message}"

def findBlockNameProblems(memoryMap: MemoryMap) -> list[MapProblem]:
  """Finds invalid and repeated block names."""
  problems:   list[MapProblem] = []
  namesFound: dict[str, str]   = {}

  for blockIndex, block in enumerate(memoryMap.blocks):
    if not isValidName(block.name):
      problems.append(MapProblem(Severity.ERROR, f"the block name {NAME_RULE}", blockIndex))
      continue

    # Compared without case, because Windows and macOS can't hold two header files that only differ by case
    cppName = convertToPascalName(block.name).upper()
    if cppName == UNIVERSAL_BLOCK_NAME.upper():
      problems.append(MapProblem(Severity.ERROR, "this block name is used by the Atams Universal Block", blockIndex))
    elif cppName in namesFound:
      problems.append(MapProblem(Severity.ERROR, f"has the same C++ name as the block '{namesFound[cppName]}'", blockIndex))
    else:
      namesFound[cppName] = block.name

  return problems

def findRepeatedVariableNames(memoryMap: MemoryMap, blockIndex: int) -> list[MapProblem]:
  """Finds variables with the same C++ name as an earlier variable in their block."""
  problems:   list[MapProblem] = []
  namesFound: dict[str, str]   = {}

  for variableIndex, variable in enumerate(memoryMap.blocks[blockIndex].variables):
    if not isValidName(variable.name):
      continue
    cppName = convertToVariableName(variable.name)
    if cppName in namesFound:
      message = f"has the same C++ name as '{namesFound[cppName]}' in this block"
      problems.append(MapProblem(Severity.ERROR, message, blockIndex, variableIndex, VariableField.NAME))
    else:
      namesFound[cppName] = variable.name

  return problems

def findRepeatedNvmHashes(memoryMap: MemoryMap) -> list[MapProblem]:
  """Finds variables with different names but the same NVM hash, including the Universal Block's variables."""
  problems:      list[MapProblem] = []
  nvmNameByHash: dict[int, str]   = {}

  for universalName in UNIVERSAL_VARIABLE_NAMES:
    nvmName = buildNvmName(UNIVERSAL_BLOCK_NAME, universalName)
    nvmNameByHash[calculateNvmHash(nvmName)] = nvmName

  for blockIndex, block in enumerate(memoryMap.blocks):
    for variableIndex, variable in enumerate(block.variables):
      if (not isValidName(block.name)) or (not isValidName(variable.name)):
        continue
      nvmName      = buildNvmName(block.name, variable.name)
      nvmHash      = calculateNvmHash(nvmName)
      existingName = nvmNameByHash.setdefault(nvmHash, nvmName)
      # The same name twice is already reported by the repeated block and variable name checks
      if existingName != nvmName:
        message = f"has the same NVM hash as {existingName}, so one of them must be renamed"
        problems.append(MapProblem(Severity.ERROR, message, blockIndex, variableIndex, VariableField.NAME))

  return problems

def findVariableProblems(variable: Variable) -> list[VariableProblem]:
  """Finds the problems that only depend on the variable itself."""
  problems: list[VariableProblem] = []

  if variable.name == "":
    problems.append((Severity.ERROR, VariableField.NAME, "the name is missing"))
  elif not isValidName(variable.name):
    problems.append((Severity.ERROR, VariableField.NAME, f"the name {NAME_RULE}"))

  if variable.access == "":
    problems.append((Severity.ERROR, VariableField.ACCESS, "the external access is missing"))
  elif variable.access not in ACCESS_LEVELS:
    problems.append((Severity.ERROR, VariableField.ACCESS, f"'{variable.access}' is not an external access level"))

  problems += findWidgetProblems(variable)

  if variable.dataType == "":
    problems.append((Severity.ERROR, VariableField.DATA_TYPE, "the data type is missing"))
  elif variable.dataType not in DATA_TYPES:
    problems.append((Severity.ERROR, VariableField.DATA_TYPE, f"'{variable.dataType}' is not an Atams data type"))
  else:
    problems += findValueProblems(variable, DATA_TYPES[variable.dataType])
    problems += findOptionMaskProblems(variable, DATA_TYPES[variable.dataType])

  return problems

def findWidgetProblems(variable: Variable) -> list[VariableProblem]:
  """Finds a widget that doesn't exist or doesn't suit the variable."""
  if variable.widget == "":
    return []
  if variable.widget not in WIDGETS:
    return [(Severity.ERROR, VariableField.WIDGET, f"'{variable.widget}' is not a widget")]

  problems: list[VariableProblem] = []
  if (variable.widget in WRITABLE_WIDGETS) and (variable.access == ACCESS_READ_ONLY):
    problems.append((Severity.ERROR, VariableField.WIDGET, f"the widget {variable.widget} needs RW access"))
  if (variable.widget in OPTION_WIDGETS) and (len(variable.options) == 0):
    problems.append((Severity.ERROR, VariableField.OPTIONS, f"the widget {variable.widget} needs options"))
  return problems

def findValueProblems(variable: Variable, dataType: DataType) -> list[VariableProblem]:
  """Finds limits, defaults and options that don't fit the data type or each other."""
  problems:     list[VariableProblem] = []
  minLimit      = variable.minLimit
  maxLimit      = variable.maxLimit
  optionValues  = [option.value for option in variable.options]

  namedValues: list[tuple[VariableField, str, Number | None]] = [
    (VariableField.MIN_LIMIT, "min",     minLimit),
    (VariableField.MAX_LIMIT, "max",     maxLimit),
    (VariableField.DEFAULT,   "default", variable.default),
  ]
  namedValues += [(VariableField.OPTIONS, "option", value) for value in optionValues]

  for field, valueName, value in namedValues:
    if (value is not None) and (not fitsDataType(value, dataType)):
      problems.append((Severity.ERROR, field, f"{valueName} {value} doesn't fit in {dataType.typeName}"))

  if (minLimit is not None) and (maxLimit is not None) and (minLimit > maxLimit):
    problems.append((Severity.ERROR, VariableField.MIN_LIMIT, f"min {minLimit} is above max {maxLimit}"))

  if variable.default is not None:
    limitMessage = describeLimitBroken(variable.default, minLimit, maxLimit)
    if limitMessage != "":
      problems.append((Severity.ERROR, VariableField.DEFAULT, f"default {variable.default} {limitMessage}"))
  else:
    limitMessage = describeLimitBroken(0, minLimit, maxLimit)
    if limitMessage != "":
      message = f"a default is needed, because the variable would start at 0, which {limitMessage}"
      problems.append((Severity.ERROR, VariableField.DEFAULT, message))

  for value in optionValues:
    limitMessage = describeLimitBroken(value, minLimit, maxLimit)
    if limitMessage != "":
      problems.append((Severity.ERROR, VariableField.OPTIONS, f"option {value} {limitMessage}"))

  if (len(optionValues) > 0) and (variable.default is not None) and (variable.default not in optionValues):
    problems.append((Severity.WARNING, VariableField.DEFAULT, f"default {variable.default} isn't one of the options"))

  return problems

def findOptionMaskProblems(variable: Variable, dataType: DataType) -> list[VariableProblem]:
  """Finds an option mask that doesn't suit the variable, and options that could never match a masked value."""
  if variable.optionMask is None:
    return []
  if dataType.typeName == FLOAT_TYPE_NAME:
    return [(Severity.ERROR, VariableField.OPTION_MASK, "a float can't have an option mask")]
  if (variable.optionMask <= 0) or (not fitsDataType(variable.optionMask, dataType)):
    message = f"the option mask must be a whole number above 0 that fits in {dataType.typeName}"
    return [(Severity.ERROR, VariableField.OPTION_MASK, message)]
  if len(variable.options) == 0:
    return [(Severity.ERROR, VariableField.OPTION_MASK, "the option mask needs options")]

  problems:   list[VariableProblem] = []
  optionMask: int                   = int(variable.optionMask)
  for option in variable.options:
    # An option that isn't a whole number is already reported as not fitting the data type
    if float(option.value).is_integer() and ((int(option.value) & optionMask) != option.value):
      message = f"option {option.value} uses bits outside the option mask 0x{optionMask:02X}"
      problems.append((Severity.ERROR, VariableField.OPTIONS, message))
  return problems

def describeLimitBroken(value: Number, minLimit: Number | None, maxLimit: Number | None) -> str:
  """Returns which limit a value breaks, such as "is above max 3000", or "" if it is within both."""
  if (minLimit is not None) and (value < minLimit):
    return f"is below min {minLimit}"
  if (maxLimit is not None) and (value > maxLimit):
    return f"is above max {maxLimit}"
  return ""
