from Map.AtamsCRC32      import CRC32
from Map.CppNames        import buildNvmName, calculateNvmHash
from Map.MemoryMap       import MemoryMap
from Map.VariableOptions import ACCESS_READ_WRITE, DATA_TYPES

# Must match Atams::AccessLevel_t (Shared/AtamsTypedefs.hpp)
ACCESS_READ_VALUE  = 1
ACCESS_WRITE_VALUE = 2

# Must match Atams::NVM_HEADER_SIZE, NVM_FOOTER_SIZE and NVM_VAR_ENTRY_HEADER_SIZE (Shared/AtamsTypedefs.hpp).
# The generated Node files check them with a static_assert.
NVM_HEADER_SIZE           = 9
NVM_FOOTER_SIZE           = 8
NVM_VAR_ENTRY_HEADER_SIZE = 5
NVM_HASH_SIZE             = 4

# NVM space used by the Universal Block's stored variables: NODE_ID and BITRATE (1 byte each) and
# WATCHDOG_PERIOD (4 bytes), each with an entry header
UNIVERSAL_BLOCK_NVM_SIZE = (3 * NVM_VAR_ENTRY_HEADER_SIZE) + 1 + 1 + 4

def calculateMapChecksum(memoryMap: MemoryMap) -> int:
  """Returns the checksum of every variable's type, access and NVM setting. The Hub and Node compare it to detect different maps.

  Must match validateMapChecksum (Shared/Utilities/AtamsUtilities.hpp).
  """
  crcCalculator = CRC32()
  crcCalculator.beginRollingCrc()
  for block in memoryMap.blocks:
    for variable in block.variables:
      isWritable = (variable.access == ACCESS_READ_WRITE)
      crcCalculator.updateRollingCrc(DATA_TYPES[variable.dataType].atamsValue)
      crcCalculator.updateRollingCrc(ACCESS_WRITE_VALUE if isWritable else ACCESS_READ_VALUE)
      crcCalculator.updateRollingCrc(1 if variable.isNvm else 0)
  return crcCalculator.getRollingCrc()

def calculateNvmChecksum(memoryMap: MemoryMap) -> int:
  """Returns the checksum of every variable's NVM setting and hash.

  Must match validateGenNvmChecksum (Node/Developer/NodeUtilities.cpp).
  """
  crcCalculator = CRC32()
  crcCalculator.beginRollingCrc()
  for block in memoryMap.blocks:
    for variable in block.variables:
      nvmHash = calculateNvmHash(buildNvmName(block.name, variable.name))
      crcCalculator.updateRollingCrc(1 if variable.isNvm else 0)
      for hashByte in nvmHash.to_bytes(NVM_HASH_SIZE, "little"):
        crcCalculator.updateRollingCrc(hashByte)
  return crcCalculator.getRollingCrc()

def calculateNvmSize(memoryMap: MemoryMap) -> int:
  """Returns the bytes of NVM a map needs. Variables without a valid type are not counted."""
  nvmSize = NVM_HEADER_SIZE + UNIVERSAL_BLOCK_NVM_SIZE + NVM_FOOTER_SIZE
  for block in memoryMap.blocks:
    for variable in block.variables:
      if variable.isNvm and (variable.dataType in DATA_TYPES):
        nvmSize += NVM_VAR_ENTRY_HEADER_SIZE + DATA_TYPES[variable.dataType].sizeInBytes
  return nvmSize
