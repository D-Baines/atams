from dataclasses   import dataclass
from Map.MemoryMap import Number

LARGEST_FLOAT = 3.4028234663852886e38

@dataclass(frozen=True)
class DataType:
  """A variable type supported by Atams."""
  typeName:    str
  atamsValue:  int     # Must match the Atams::VarType_t value (Shared/AtamsTypedefs.hpp)
  sizeInBytes: int
  minValue:    Number
  maxValue:    Number

FLOAT_TYPE_NAME = "float"

DATA_TYPES: dict[str, DataType] = {
  "uint8_t":       DataType("uint8_t",       1, 1, 0,              255),
  "int8_t":        DataType("int8_t",        2, 1, -128,           127),
  "uint16_t":      DataType("uint16_t",      3, 2, 0,              65535),
  "int16_t":       DataType("int16_t",       4, 2, -32768,         32767),
  "uint32_t":      DataType("uint32_t",      5, 4, 0,              4294967295),
  "int32_t":       DataType("int32_t",       6, 4, -2147483648,    2147483647),
  FLOAT_TYPE_NAME: DataType(FLOAT_TYPE_NAME, 7, 4, -LARGEST_FLOAT, LARGEST_FLOAT),
}

ACCESS_READ_ONLY  = "RO"
ACCESS_READ_WRITE = "RW"
ACCESS_LEVELS     = [ACCESS_READ_ONLY, ACCESS_READ_WRITE]

WIDGET_INPUT       = "Input"
WIDGET_CHECKBOX    = "Checkbox"
WIDGET_DROPDOWN    = "Dropdown"
WIDGET_VALUE       = "Value"
WIDGET_BOOL_STATE  = "BoolState"
WIDGET_READ_OPTION = "ReadOption"

WRITABLE_WIDGETS  = [WIDGET_INPUT, WIDGET_CHECKBOX, WIDGET_DROPDOWN]
READ_ONLY_WIDGETS = [WIDGET_VALUE, WIDGET_BOOL_STATE, WIDGET_READ_OPTION]
WIDGETS           = WRITABLE_WIDGETS + READ_ONLY_WIDGETS
OPTION_WIDGETS    = [WIDGET_DROPDOWN, WIDGET_READ_OPTION]

def fitsDataType(value: Number, dataType: DataType) -> bool:
  """Returns whether a variable of the given type can hold a value."""
  if not (dataType.minValue <= value <= dataType.maxValue):
    return False
  return (dataType.typeName == FLOAT_TYPE_NAME) or float(value).is_integer()

def convertToDataType(value: Number, typeName: str) -> Number:
  """Returns a value as a float for float variables, or as an integer for all other types."""
  return float(value) if (typeName == FLOAT_TYPE_NAME) else int(value)
