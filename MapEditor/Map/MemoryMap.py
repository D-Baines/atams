from dataclasses import dataclass, replace
from enum        import StrEnum

Number = int | float

class VariableField(StrEnum):
  """The fields of a Variable. Each value is the name of the matching Variable attribute."""
  NAME        = "name"
  DATA_TYPE   = "dataType"
  ACCESS      = "access"
  UNITS       = "units"
  MIN_LIMIT   = "minLimit"
  MAX_LIMIT   = "maxLimit"
  DEFAULT     = "default"
  IS_NVM      = "isNvm"
  DESCRIPTION = "description"
  WIDGET      = "widget"
  OPTIONS     = "options"
  OPTION_MASK = "optionMask"

@dataclass(frozen=True)
class VariableOption:
  """One named value of a variable, such as 0 = Off."""
  value: Number
  label: str

# Everything a Variable field can hold
FieldValue = str | Number | bool | None | tuple[VariableOption, ...]

@dataclass(frozen=True)
class Variable:
  """One row of a Data Block. Unset text is "", and an unset number is None."""
  name:        str                        = ""
  dataType:    str                        = ""
  access:      str                        = ""
  units:       str                        = ""
  minLimit:    Number | None              = None
  maxLimit:    Number | None              = None
  default:     Number | None              = None
  isNvm:       bool                       = False
  description: str                        = ""
  widget:      str                        = ""
  options:     tuple[VariableOption, ...] = ()
  optionMask:  Number | None              = None  # The bits of a read value that are compared with the options

@dataclass(frozen=True)
class DataBlock:
  """A named group of variables. Their order sets their var IDs."""
  name:      str                  = ""
  variables: tuple[Variable, ...] = ()

@dataclass(frozen=True)
class MemoryMap:
  """A whole Memory Map. The release folder is relative to the map file."""
  name:          str                   = ""
  releaseFolder: str                   = ""
  blocks:        tuple[DataBlock, ...] = ()

def getFieldValue(variable: Variable, field: VariableField) -> FieldValue:
  """Returns the value of one field of a variable."""
  return getattr(variable, field.value)

def copyWithField(variable: Variable, field: VariableField, value: FieldValue) -> Variable:
  """Returns a copy of a variable with one field changed."""
  return replace(variable, **{field.value: value})

def copyWithBlock(memoryMap: MemoryMap, blockIndex: int, newBlock: DataBlock) -> MemoryMap:
  """Returns a copy of a map with one block replaced."""
  blocks             = list(memoryMap.blocks)
  blocks[blockIndex] = newBlock
  return replace(memoryMap, blocks=tuple(blocks))

def countVariables(memoryMap: MemoryMap) -> int:
  """Returns the number of variables in a map, without the Universal Block's variables."""
  return sum(len(block.variables) for block in memoryMap.blocks)
