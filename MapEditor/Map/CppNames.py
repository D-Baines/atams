import re
from   Map.AtamsCRC32 import CRC32

CRC_CALCULATOR = CRC32()

# Must match the Atams::BlockUniversal namespace (Shared/Maps/BlockUniversal.hpp)
UNIVERSAL_BLOCK_NAME = "Universal"

# Must match the VAR_ names in Shared/Maps/BlockUniversal.hpp, in the same order
UNIVERSAL_VARIABLE_NAMES = ["ATAMS_VERSION_MAJOR",
                            "ATAMS_VERSION_MINOR",
                            "ATAMS_VERSION_PATCH",
                            "MAP_GEN_DAY",
                            "MAP_GEN_MONTH",
                            "MAP_GEN_YEAR",
                            "MAP_GEN_HOUR",
                            "MAP_GEN_MINUTE",
                            "MAP_GEN_SECOND",
                            "MAP_CHECKSUM",
                            "MAP_NUMBER_OF_VARS",
                            "MAX_BUS_PACKET_SIZE",
                            "CONFIGURATION_PASSKEY",
                            "CONFIGURATION_STATUS",
                            "NODE_ID",
                            "BITRATE",
                            "WATCHDOG_PERIOD",
                            "STORE_ALL",
                            "RESTORE_USER_BLOCKS",
                            "RESTORE_ALL",
                            "RESET_NODE",
                            "STORAGE_STATUS",
                            "STORAGE_PROCESS_COMPLETE",
                            "WATCHDOG_FAULT_ACTIVE",
                            "WATCHDOG_RESET",
                            "CRC_ERROR_COUNT",
                            "COBS_ERROR_COUNT",
                            "RX_OVERFLOW_COUNT"]

def isValidName(name: str) -> bool:
  """Returns whether a map, block or variable name can be converted to a C++ name."""
  return re.fullmatch(r"[A-Za-z][A-Za-z0-9 _]*", name) is not None

def convertToPascalName(name: str) -> str:
  """Converts a map or block name to its C++ form, such as "Speed control" to "SpeedControl"."""
  words = re.findall(r"[A-Za-z0-9]+", name)
  return "".join(word[0].upper() + word[1:] for word in words)

def convertToVariableName(name: str) -> str:
  """Converts a variable name to its C++ form without the VAR_ prefix, such as "TARGET_SPEED"."""
  return name.replace(" ", "_").upper()

def buildNvmName(blockName: str, variableName: str) -> str:
  """Returns the text hashed to identify a variable in NVM, such as "SPEEDCONTROL_TARGET_SPEED"."""
  return convertToPascalName(blockName).upper() + "_" + convertToVariableName(variableName)

def calculateNvmHash(nvmName: str) -> int:
  """Returns the hash that identifies a variable in NVM, from the text given by buildNvmName."""
  return CRC_CALCULATOR.calculateCrc(nvmName.encode())
