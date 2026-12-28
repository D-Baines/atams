/**
  ******************************************************************************
  * @file    AtamsTypedefs.hpp
  *
  * @author  D. Baines
  *
  * @brief   Core type definitions, constants, and data structures for the Atams library.
  *
  * @details Defines all fundamental types, enumerations, constants, and structures
  *          used across the Atams Hub and Node libraries. Includes error codes,
  *          access types, message types, request patterns, variable types, datagram
  *          encoding structures, Memory Map types, configuration status types, and
  *          shared utility functions such as getErrorString(). Shared between Hub
  *          and Node libraries and must not be platform-specific.
  *
  * @version v1.0
  ******************************************************************************
  * @attention
  *
  * Copyright (c) D. Baines
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */

/* Pragma to prevent recursive inclusion --------------------------------------------*/
#pragma once

/*************************************************************************************/
/* INCLUDES                                                                          */
/*************************************************************************************/

#include <stdint.h>
#include <limits>
#include <atomic>

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace Atams {

/*************************************************************************************/
/* PRE-TYPEDEF CONSTANTS                                                             */
/*************************************************************************************/

constexpr uint8_t ATAMS_VERSION_MAJOR {0U};
constexpr uint8_t ATAMS_VERSION_MINOR {1U};
constexpr uint8_t ATAMS_VERSION_PATCH {0U};

constexpr uint8_t  NODE_ID_HUB                                 {0U};   /* The Hub's own ID, used in the Sync Packet. Never a Node */
constexpr uint8_t  NODE_ID_MIN                                 {1U};
constexpr uint8_t  NODE_ID_MAX                                 {254U};
constexpr uint8_t  NODE_ID_UNCONFIGURED                        {255U}; /* Used by a Node until it is given an ID from NODE_ID_MIN to NODE_ID_MAX */
constexpr uint8_t  MAX_NUMBER_OF_NODES_PER_BUS                 {255U};
constexpr uint16_t MAX_NUMBER_OF_VARS                          {8191U};
constexpr uint8_t  MAX_TYPE_SIZE                               {4U};
constexpr uint8_t  EOL_BYTE                                    {0U};
constexpr uint8_t  BITS_IN_A_BYTE                              {8U};
constexpr uint32_t CRC32_POLYNOMIAL                            {0x82F63B78U};
constexpr uint32_t CONFIGURATION_PASSKEY_ACCESS                {0x454E5452U};
constexpr uint32_t CONFIGURATION_PASSKEY_APPLY                 {0x41504C59U};
constexpr uint32_t CONFIGURATION_PASSKEY_CANCEL                {0x00000000U};
constexpr uint32_t STORE_ALL_PASSCODE                          {0x53415645U};
constexpr uint32_t RESTORE_USER_BLOCKS_PASSCODE                {0x55534552U};
constexpr uint32_t RESTORE_ALL_PASSCODE                        {0x52535452U};
constexpr uint32_t RESET_NODE_PASSCODE                         {0x4E525354U};
constexpr uint32_t WATCHDOG_RESET_PASSCODE                     {0x57444F47U};
constexpr uint32_t PASSCODE_CLEARED                            {0x00000000U};
constexpr uint32_t COBS_MAX_DATA_PER_CODE                      {254U};
constexpr uint32_t COBS_TERMINATOR_SIZE                        {1U};
constexpr uint32_t MINIMUM_MAXIMUM_BUS_PACKET_SIZE             {64U};
constexpr uint32_t MINIMUM_COBS_MAX_CODE_BYTES                 {(MINIMUM_MAXIMUM_BUS_PACKET_SIZE + (COBS_MAX_DATA_PER_CODE - 1U)) / COBS_MAX_DATA_PER_CODE};
constexpr uint32_t MINIMUM_COBS_OVERHEAD                       {MINIMUM_COBS_MAX_CODE_BYTES + COBS_TERMINATOR_SIZE};
constexpr uint32_t MINIMUM_MAXIMUM_BUS_PACKET_SIZE_PRE_FRAMING {MINIMUM_MAXIMUM_BUS_PACKET_SIZE - MINIMUM_COBS_OVERHEAD};

constexpr uint8_t THREE_BYTE_SHIFT  {24U};
constexpr uint8_t TWO_BYTE_SHIFT    {16U};
constexpr uint8_t SINGLE_BYTE_SHIFT {8U};
constexpr uint8_t SINGLE_BYTE_MASK  {0xFFU};

constexpr uint8_t THREE_BYTE_INDEX {3U};
constexpr uint8_t TWO_BYTE_INDEX   {2U};
constexpr uint8_t ONE_BYTE_INDEX   {1U};
constexpr uint8_t ZERO_BYTE_INDEX  {0U};

/*************************************************************************************/
/* STATIC ASSERTIONS                                                                 */
/*************************************************************************************/

static_assert(sizeof(float) == Atams::MAX_TYPE_SIZE,      "Platform float size incompatible with Atams");
static_assert(std::numeric_limits<float>::is_iec559,      "Platform float representation incompatible with Atams" );
static_assert(std::atomic<uint32_t>::is_always_lock_free, "Atomic uint32_t access is not lock free on the target platform");

/*************************************************************************************/
/* TYPEDEFS                                                                          */
/*************************************************************************************/

using VarStorage_t = uint8_t[MAX_TYPE_SIZE];

enum VarID_t: uint16_t {};
static_assert(sizeof(Atams::VarID_t) == 2U, "Atams::VarID_t size invalid");

constexpr VarID_t VAR_ID_NULL {8191U};

enum ProcessState_t: uint8_t
{
  PROCESS_ERROR       = 0U,
  PROCESS_IN_PROGRESS = 1U,
  PROCESS_COMPLETE    = 2U
};

enum MessageType_t: uint8_t
{
  MESSAGE_UNKNOWN               = 0U,
  MESSAGE_REQUEST               = 1U,
  MESSAGE_REQUEST_SYNCED        = 2U,
  MESSAGE_RESPONSE              = 3U,
  MESSAGE_ABORT_RESPONSE        = 4U,
  MESSAGE_SYNC                  = 5U,
  NUMBER_OF_MESSAGE_TYPES
};

static_assert(sizeof(Atams::MessageType_t) == 1U, "Atams::MessageType_t size invalid");

enum HeaderSize_t: uint8_t
{
  HEADER_SIZE_MSG_TYPE = sizeof(MessageType_t),
  HEADER_SIZE_SYNC     = sizeof(uint8_t),
  HEADER_SIZE_CRC      = sizeof(uint32_t),
  HEADER_SIZE_NODE_ID  = sizeof(uint8_t),
};

constexpr uint8_t PACKET_HEADER_SIZE {HEADER_SIZE_MSG_TYPE + HEADER_SIZE_SYNC + HEADER_SIZE_CRC + HEADER_SIZE_NODE_ID};

constexpr uint32_t MINIMUM_MAXIMUM_BUS_PAYLOAD_SIZE {MINIMUM_MAXIMUM_BUS_PACKET_SIZE_PRE_FRAMING - PACKET_HEADER_SIZE};

enum HeaderIndex_t: uint8_t
{
  HEADER_INDEX_MSG_TYPE       = 0U,
  HEADER_INDEX_SYNC           = HEADER_INDEX_MSG_TYPE + HEADER_SIZE_MSG_TYPE,
  HEADER_INDEX_CRC            = HEADER_INDEX_SYNC     + HEADER_SIZE_SYNC,
  HEADER_INDEX_NODE_ID        = HEADER_INDEX_CRC      + HEADER_SIZE_CRC,
  HEADER_INDEX_FIRST_DATAGRAM = PACKET_HEADER_SIZE,
};

enum DatagramSize_t: uint8_t
{
  DATAGRAM_SIZE_HEADER = 2U,
};

enum DatagramIndex_t: uint8_t
{
  DATAGRAM_INDEX_HEADER  = 0U,
  DATAGRAM_INDEX_PAYLOAD = DATAGRAM_SIZE_HEADER,
};

enum DatagramHeaderShift_t: uint8_t
{
  DATAGRAM_HEADER_SHIFT_COMMAND   = 5U,
  DATAGRAM_HEADER_SHIFT_VAR_ID_HI = 8U,
  DATAGRAM_HEADER_SHIFT_VAR_ID_LO = 0U
};

enum DatagramHeaderMask_t: uint8_t
{
  DATAGRAM_HEADER_MASK_COMMAND   = 0xE0U,
  DATAGRAM_HEADER_MASK_VAR_ID_HI = 0x1FU,
  DATAGRAM_HEADER_MASK_VAR_ID_LO = 0xFFU,
};

enum AbortSize_t: uint8_t
{
  ABORT_SIZE_ERROR     = sizeof(uint8_t),
  ABORT_SIZE_VAR_ID_HI = sizeof(uint8_t),
  ABORT_SIZE_VAR_ID_LO = sizeof(uint8_t),
};

constexpr uint8_t ABORT_PACKET_SIZE {PACKET_HEADER_SIZE + ABORT_SIZE_ERROR + ABORT_SIZE_VAR_ID_HI + ABORT_SIZE_VAR_ID_LO};

enum AbortIndex_t: uint8_t
{
  ABORT_INDEX_ERROR     = PACKET_HEADER_SIZE,
  ABORT_INDEX_VAR_ID_HI = ABORT_INDEX_ERROR     + ABORT_SIZE_ERROR,
  ABORT_INDEX_VAR_ID_LO = ABORT_INDEX_VAR_ID_HI + ABORT_SIZE_VAR_ID_HI
};

enum AbortShift_t: uint8_t
{
  ABORT_SHIFT_VAR_ID_HI = 8U,
  ABORT_SHIFT_VAR_ID_LO = 0U
};

enum AbortMask_t: uint16_t
{
  ABORT_MASK_VAR_ID_HI = 0xFFU,
  ABORT_MASK_VAR_ID_LO = 0xFFU,
};

enum Error_t: uint8_t
{
  ERROR_NONE                         = 0U,
  ERROR_VAR_ID                       = 1U,
  ERROR_VAR_TYPE                     = 2U,
  ERROR_ACCESS_INVALID               = 3U,
  ERROR_REQUEST_BUFFER_LENGTH        = 4U,  
  ERROR_RESPONSE_BUFFER_LENGTH       = 5U,  
  ERROR_NULLPTR                      = 6U,
  ERROR_REQUEST_PATTERN_INVALID      = 7U, 
  ERROR_MEMORY_MAP                   = 8U,
  ERROR_ATAMS_VERSION_MISMATCH       = 9U,
  ERROR_WRITE_LIST_FULL              = 10U,
  ERROR_ABORTED_RESPONSE             = 11U,
  ERROR_ABORT_FAILURE                = 12U,
  ERROR_ENCODE                       = 13U,
  ERROR_DECODE_FRAMING               = 14U,
  ERROR_DECODE_CHECKSUM              = 15U,
  ERROR_SYNC_COUNT                   = 16U,
  ERROR_ACCESS_RESPONSE_INVALID      = 17U,
  ERROR_PLATFORM                     = 18U,
  ERROR_BUS_FULL                     = 19U,
  ERROR_BUS_EMPTY                    = 20U,
  ERROR_PROCESS_IN_PROGRESS          = 21U,
  ERROR_NEW_DATA_NOT_READY           = 22U,
  ERROR_ACK_NOT_RECEIVED             = 23U,
  ERROR_RESPONSE_TIMEOUT             = 24U,
  ERROR_NO_RESPONSE                  = 25U,
  ERROR_INIT_ORDER                   = 26U,
  ERROR_NVM_CHECKSUM                 = 27U,
  ERROR_MEMORY_MAP_MISMATCH          = 28U,
  ERROR_NVM_HEADER_LENGTH            = 29U,
  ERROR_NVM_HEADER_VALIDITY          = 30U,
  ERROR_NVM_PLATFORM_SIZE            = 31U,
  ERROR_NVM_WRITE_ORDER              = 32U,
  ERROR_INVALID_NACK                 = 33U,
  ERROR_CONFIGURATION_STATE_DENIED   = 34U,
  ERROR_CONFIGURATION_STATE_INACTIVE = 35U,
  ERROR_REQUEST_PACKET_FATAL         = 36U,
  ERROR_INVALID_CASE                 = 37U,
  ERROR_SET_CONFIG_VAR_FAILED        = 38U,
  ERROR_STORAGE_PROCESS_FAILED       = 39U,
  ERROR_PROCESS_TIMEOUT              = 40U,
  ERROR_CONFIGURATION_EXIT           = 41U,
  ERROR_NODE_ALREADY_ON_BUS          = 42U,
  ERROR_NODE_NOT_ON_BUS              = 43U,
  ERROR_CONFIGURATION_CANCEL_FAILED  = 44U,
  ERROR_NVM_FORMAT_VERSION_MISMATCH  = 45U,
  ERROR_NVM_ENTRY_CORRUPT            = 46U,
  ERROR_NODE_PACKET_SIZE             = 47U,
  ERROR_NODE_RESET_FAILED            = 48U,
  ERROR_UPDATE_CYCLE_TYPE            = 49U,
  ERROR_NODE_ID_INVALID              = 50U,
  ERROR_BITRATE_OPTION_INVALID       = 51U,
  ERROR_NACK_RECEIVED                = 52U,

  NUMBER_OF_ATAMS_ERRORS
};

static_assert(sizeof(Atams::Error_t) == 1U, "Atams::Error_t size invalid");

enum Access_t: uint8_t
{
  ACCESS_NONE  = 0U,
  ACCESS_READ  = 1U,
  ACCESS_WRITE = 2U,
};

static_assert(sizeof(Atams::Access_t) == 1U, "Atams::Access_t size invalid");

enum Bool_t: uint8_t
{
  ATAMS_FALSE = 0U,
  ATAMS_TRUE  = 1U
};

static_assert(sizeof(Atams::Bool_t) == 1U, "Atams::Bool_t size invalid");

enum ConfigurationStatus_t: uint8_t
{
  CONFIGURATION_STATUS_INACTIVE = 0U,
  CONFIGURATION_STATUS_ACTIVE   = 1U,
  CONFIGURATION_STATUS_DENIED   = 2U,
  CONFIGURATION_STATUS_APPLIED  = 3U,
};

static_assert(sizeof(Atams::ConfigurationStatus_t) == 1U, "Atams::ConfigurationStatus_t size invalid");

enum AccessResponse_t: uint8_t
{
  RESPONSE_NACK      = 0U,
  RESPONSE_ACK_READ  = 1U,
  RESPONSE_ACK_WRITE = 2U
};

static_assert(sizeof(Atams::AccessResponse_t) == 1U, "Atams::AccessResponse_t size invalid");

enum VarType_t: uint8_t
{
  TYPE_NULL   = 0U,
  TYPE_UINT8  = 1U,
  TYPE_INT8   = 2U,
  TYPE_UINT16 = 3U,
  TYPE_INT16  = 4U,
  TYPE_UINT32 = 5U,
  TYPE_INT32  = 6U,
  TYPE_FLOAT  = 7U,
  NUMBER_OF_VAR_TYPES
};

static_assert(sizeof(Atams::VarType_t) == 1U, "Atams::VarType_t size invalid");

enum RequestPattern_t: uint8_t
{
  REQUEST_INACTIVE           = 0U,
  REQUEST_STREAM             = 1U,
  REQUEST_UNTIL_ACK          = 2U,
  NUMBER_OF_REQUEST_PATTERNS = 3U
};

static_assert(sizeof(Atams::RequestPattern_t) == 1U, "Atams::RequestPattern_t size invalid");

enum BitrateOption_t: uint8_t
{
  BITRATE_OPTION_0 = 0U,
  BITRATE_OPTION_1 = 1U,
  BITRATE_OPTION_2 = 2U,
  BITRATE_OPTION_3 = 3U,
  BITRATE_OPTION_4 = 4U,
  BITRATE_OPTION_5 = 5U,
  BITRATE_OPTION_6 = 6U,
  BITRATE_OPTION_7 = 7U,
  BITRATE_OPTION_8 = 8U,
  BITRATE_OPTION_9 = 9U,
};

static_assert(sizeof(Atams::BitrateOption_t) == 1U, "Atams::BitrateOption_t size invalid");

enum CoreID_t: uint8_t
{
  CORE_APP   = 0U,
  CORE_COMMS = 1U,
  NUMBER_OF_CORES
};

struct VarInfo_t
{
  VarType_t type           {Atams::TYPE_NULL};
  Access_t  externalAccess {Atams::ACCESS_NONE};
  uint8_t   NVMStorage     {Atams::ATAMS_FALSE};
  uint32_t  nvmHash        {0U}; /* CRC32 of the variable's name, generated - see NVMHeader_t/GenInfo_t comment. */

  bool operator==(const VarInfo_t &other)
  {
    return ((type           == other.type          ) &&
            (externalAccess == other.externalAccess) &&
            (NVMStorage     == other.NVMStorage    ) &&
            (nvmHash        == other.nvmHash       ) );
  }

  bool operator!=(const VarInfo_t &other)
  {
    return ((type           != other.type          ) ||
            (externalAccess != other.externalAccess) ||
            (NVMStorage     != other.NVMStorage    ) ||
            (nvmHash        != other.nvmHash       ) );
  }

  static_assert(sizeof(type)           == 1U, "VarInfo_t type size invalid");
  static_assert(sizeof(externalAccess) == 1U, "VarInfo_t accessLevel size invalid");
  static_assert(sizeof(NVMStorage)     == 1U, "VarInfo_t NVMStorage size invalid");
  static_assert(sizeof(nvmHash)        == 4U, "VarInfo_t nvmHash size invalid");
};

struct DatagramHeader_t
{
  uint8_t command {ACCESS_NONE};
  VarID_t varID   {VAR_ID_NULL};
};

/* Used for Bus/Hub-Node compatibility checking (Hub/Node.cpp: Node::validateGenInfo()) - not
 * stored in NVM (see NVM_FORMAT_VERSION for that). Layout changes here, or changes to
 * BlockUniversal's variable set, still require at least a minor ATAMS_VERSION bump, same as any
 * other Bus-visible change - the Hub compares its own compiled GenInfo_t against the Node's, so
 * a BlockUniversal edit that isn't reflected in both sides' compiled version would go undetected
 * without one. NVM_FORMAT_VERSION does NOT need to change for a BlockUniversal edit though: NVM
 * migration matches variables by name hash, never by stored position, so it doesn't care that a
 * BlockUniversal variable count change shifts every user variable's numeric varID underneath it. */
struct GenInfo_t
{
  uint8_t  atamsVersionMajor {ATAMS_VERSION_MAJOR};
  uint8_t  atamsVersionMinor {ATAMS_VERSION_MINOR};
  uint8_t  genDay            {0U};
  uint8_t  genMonth          {0U};
  uint16_t genYear           {0U};
  uint8_t  genHour           {0U};
  uint8_t  genMinute         {0U};
  uint8_t  genSecond         {0U};
  uint32_t genChecksum       {0U};
  uint16_t noOfVars          {0U};

  bool operator==(const GenInfo_t &other) const
  {
    return ((atamsVersionMajor == other.atamsVersionMajor) &&
            (atamsVersionMinor == other.atamsVersionMinor) &&
            (genDay            == other.genDay           ) &&
            (genMonth          == other.genMonth         ) &&
            (genYear           == other.genYear          ) &&
            (genHour           == other.genHour          ) &&
            (genMinute         == other.genMinute        ) &&
            (genSecond         == other.genSecond        ) &&
            (genChecksum       == other.genChecksum      ) &&
            (noOfVars          == other.noOfVars         ) );
  }

  bool operator!=(const GenInfo_t &other) const
  {
    return (!(*this == other));
  }
};

static_assert(std::is_standard_layout_v<GenInfo_t>);
static_assert(std::is_trivially_copyable_v<GenInfo_t>);

template <typename T>
struct DataStatusReturn_t
{
  T              data;
  Atams::Error_t status;
};

struct NodeConfig_t
{
  uint8_t                currentNodeID;
  uint8_t                newNodeID;
  Atams::BitrateOption_t bitrateOption;
  uint32_t               watchdogPeriod;

  bool operator==(const NodeConfig_t &other)
  {
    return ((currentNodeID  == other.currentNodeID ) &&
            (newNodeID      == other.newNodeID     ) &&
            (bitrateOption  == other.bitrateOption ) &&
            (watchdogPeriod == other.watchdogPeriod) );
  }
};

struct AbortedResponseDetails_t
{
  VarID_t        varID {VAR_ID_NULL};
  Atams::Error_t error {Atams::ERROR_NONE};

  bool operator!=(const AbortedResponseDetails_t &other)
  {
    return ((varID != other.varID) || (error != other.error));
  }
};

struct TXMessage_t
{
  uint8_t      *bufferPtr    {nullptr};
  uint16_t      bufferLength {0U};
  MessageType_t messageType  {MESSAGE_UNKNOWN};

  TXMessage_t(void)
  {
    bufferPtr    = nullptr;
    bufferLength = 0U;
    messageType  = MESSAGE_UNKNOWN;
  };

  TXMessage_t(uint8_t      *newBufferPtr,
              uint16_t      newBufferLength,
              MessageType_t newMessageType)
  {
    bufferPtr    = newBufferPtr;
    bufferLength = newBufferLength;
    messageType  = newMessageType;
  };

  TXMessage_t(const TXMessage_t &other)
  {
    bufferPtr    = other.bufferPtr;
    bufferLength = other.bufferLength;
    messageType  = other.messageType;
  };

  TXMessage_t & operator=(const TXMessage_t &other)
  {
    if (this == &other) return (*this);

    bufferPtr    = other.bufferPtr;
    bufferLength = other.bufferLength;
    messageType  = other.messageType;

    return (*this);
  }
};

typedef void (*CommsTransmitCallback_t)(TXMessage_t message);

/* Parameterised on the per-variable metadata type so Hub and Node can each carry only the
 * fields they actually need (see HubVarInfo_t in Hub/Node.hpp) - Node uses
 * SharedMemoryMap_t<VarInfo_t> (see NodeSharedMemoryMap_t), Hub uses
 * SharedMemoryMap_t<HubVarInfo_t> (see HubSharedMemoryMap_t).
 *
 * varInfoListLength is deduced by the compiler from the array passed to the constructor, never
 * supplied by the caller, so validation can check genInfo.noOfVars never indexes past the list.
 * The constructor is constexpr so generated maps can be constant-initialised. */
template<typename VarInfoT>
struct SharedMemoryMap_t
{
  GenInfo_t       genInfo;
  const VarInfoT *varInfoList;
  uint16_t        varInfoListLength;

  template<uint16_t VAR_INFO_LIST_LENGTH>
  constexpr SharedMemoryMap_t(const GenInfo_t initGenInfo,
                              const VarInfoT (&initVarInfoList)[VAR_INFO_LIST_LENGTH]) :
  genInfo(initGenInfo),
  varInfoList(initVarInfoList),
  varInfoListLength(VAR_INFO_LIST_LENGTH){};

  /* Default Constructor */
  SharedMemoryMap_t(void) = delete;

  /* Default Destructor */
  ~SharedMemoryMap_t(void) = default;

  /* Copy Constructor */
  SharedMemoryMap_t(const SharedMemoryMap_t &other) = default;

  /* Copy Assignment Operator */
  SharedMemoryMap_t & operator=(const SharedMemoryMap_t &other) = default;

  /* Move Constructor */
  SharedMemoryMap_t(SharedMemoryMap_t &&other) = default;

  /* Move Assignment Operator */
  SharedMemoryMap_t & operator=(SharedMemoryMap_t &&other) = default;
};

/*************************************************************************************/
/* POST-TYPEDEF CONSTANTS                                                            */
/*************************************************************************************/

constexpr uint8_t MINIMUM_SIZE_WRITE_DATAGRAM {Atams::DATAGRAM_SIZE_HEADER + sizeof(uint8_t)};

constexpr uint8_t TYPE_LENGTHS[Atams::NUMBER_OF_VAR_TYPES]
{
  /* [TYPE_NULL  ] = */ 0U,
  /* [TYPE_UINT8 ] = */ sizeof(uint8_t),
  /* [TYPE_INT8  ] = */ sizeof(int8_t),
  /* [TYPE_UINT16] = */ sizeof(uint16_t),
  /* [TYPE_INT16 ] = */ sizeof(int16_t),
  /* [TYPE_UINT32] = */ sizeof(uint32_t),
  /* [TYPE_INT32 ] = */ sizeof(int32_t),
  /* [TYPE_FLOAT ] = */ sizeof(float),
};

constexpr const char *ERROR_STRINGS[NUMBER_OF_ATAMS_ERRORS]
{
  /* [Atams::ERROR_NONE                        ] = */ "No Error",
  /* [Atams::ERROR_VAR_ID                      ] = */ "Variable ID Invalid",
  /* [Atams::ERROR_VAR_TYPE                    ] = */ "Variable Type Invalid",
  /* [Atams::ERROR_ACCESS_INVALID              ] = */ "Access Type Invalid",
  /* [Atams::ERROR_REQUEST_BUFFER_LENGTH       ] = */ "Request Buffer Length Invalid",
  /* [Atams::ERROR_RESPONSE_BUFFER_LENGTH      ] = */ "Response Buffer Length Invalid",
  /* [Atams::ERROR_NULLPTR                     ] = */ "Null Pointer",
  /* [Atams::ERROR_REQUEST_PATTERN_INVALID     ] = */ "Request Pattern Invalid",
  /* [Atams::ERROR_MEMORY_MAP                  ] = */ "Memory Map Invalid",
  /* [Atams::ERROR_ATAMS_VERSION_MISMATCH      ] = */ "Atams Version Mismatch",
  /* [Atams::ERROR_WRITE_LIST_FULL             ] = */ "Write List Full",
  /* [Atams::ERROR_ABORTED_RESPONSE            ] = */ "Aborted Response Received",
  /* [Atams::ERROR_ABORT_FAILURE               ] = */ "Abort Failed",
  /* [Atams::ERROR_ENCODE                      ] = */ "Message Encode Failed",
  /* [Atams::ERROR_DECODE_FRAMING              ] = */ "Message Framing Failure on Decode",
  /* [Atams::ERROR_DECODE_CHECKSUM             ] = */ "Message Checksum Failure on Decode",
  /* [Atams::ERROR_SYNC_COUNT                  ] = */ "Message Sync Count Invalid",
  /* [Atams::ERROR_ACCESS_RESPONSE_INVALID     ] = */ "Access Response Invalid",
  /* [Atams::ERROR_PLATFORM                    ] = */ "Platform Error",
  /* [Atams::ERROR_BUS_FULL                    ] = */ "Bus Full Error",
  /* [Atams::ERROR_BUS_EMPTY                   ] = */ "Bus Empty Error",
  /* [Atams::ERROR_PROCESS_IN_PROGRESS         ] = */ "Process In Progress",
  /* [Atams::ERROR_NEW_DATA_NOT_READY          ] = */ "New Data Not Ready",
  /* [Atams::ERROR_ACK_NOT_RECEIVED            ] = */ "Acknowledgement Not Received",
  /* [Atams::ERROR_RESPONSE_TIMEOUT            ] = */ "Response Timeout",
  /* [Atams::ERROR_NO_RESPONSE                 ] = */ "No Response Received",
  /* [Atams::ERROR_INIT_ORDER                  ] = */ "Initialisation Order Incorrect",
  /* [Atams::ERROR_NVM_CHECKSUM                ] = */ "NVM Checksum Invalid",
  /* [Atams::ERROR_MEMORY_MAP_MISMATCH         ] = */ "Memory Map Mismatch",
  /* [Atams::ERROR_NVM_HEADER_LENGTH           ] = */ "NVM Header Length Invalid",
  /* [Atams::ERROR_NVM_HEADER_VALIDITY         ] = */ "NVM Header Invalid",
  /* [Atams::ERROR_NVM_PLATFORM_SIZE           ] = */ "NVM Platform Size Mismatch",
  /* [Atams::ERROR_NVM_WRITE_ORDER             ] = */ "NVM Write Order Incorrect",
  /* [Atams::ERROR_INVALID_NACK                ] = */ "Invalid NACK Received",
  /* [Atams::ERROR_CONFIGURATION_STATE_DENIED  ] = */ "Configuration State Denied",
  /* [Atams::ERROR_CONFIGURATION_STATE_INACTIVE] = */ "Configuration State Inactive",
  /* [Atams::ERROR_REQUEST_PACKET_FATAL        ] = */ "Request Packet Fatal Error",
  /* [Atams::ERROR_INVALID_CASE                ] = */ "Invalid Case Reached",
  /* [Atams::ERROR_SET_CONFIG_VAR_FAILED       ] = */ "Set Config Variable Failed",
  /* [Atams::ERROR_STORAGE_PROCESS_FAILED      ] = */ "Storage Process Failed",
  /* [Atams::ERROR_PROCESS_TIMEOUT             ] = */ "Process Timeout",
  /* [Atams::ERROR_CONFIGURATION_EXIT          ] = */ "Configuration Exit",
  /* [Atams::ERROR_NODE_ALREADY_ON_BUS         ] = */ "Node Already On Bus",
  /* [Atams::ERROR_NODE_NOT_ON_BUS             ] = */ "Node Not On Bus",
  /* [Atams::ERROR_CONFIGURATION_CANCEL_FAILED ] = */ "Configuration Cancel Failed - Node May Be Stuck In Configuration Mode",
  /* [Atams::ERROR_NVM_FORMAT_VERSION_MISMATCH ] = */ "NVM Format Version Mismatch",
  /* [Atams::ERROR_NVM_ENTRY_CORRUPT           ] = */ "NVM Entry Corrupt",
  /* [Atams::ERROR_NODE_PACKET_SIZE            ] = */ "Node Packet Size Below Protocol Minimum",
  /* [Atams::ERROR_NODE_RESET_FAILED           ] = */ "Node Reset Failed",
  /* [Atams::ERROR_UPDATE_CYCLE_TYPE           ] = */ "Update Cycle Type Mismatch",
  /* [Atams::ERROR_NODE_ID_INVALID             ] = */ "Node ID Invalid",
  /* [Atams::ERROR_BITRATE_OPTION_INVALID      ] = */ "Bitrate Option Invalid",
  /* [Atams::ERROR_NACK_RECEIVED               ] = */ "Write Refused by Node"
};

constexpr const char *MESSAGE_TYPE_STRINGS[NUMBER_OF_MESSAGE_TYPES]
{
  /* [MESSAGE_UNKNOWN              ] = */ "Unknown",
  /* [MESSAGE_REQUEST              ] = */ "Request",
  /* [MESSAGE_REQUEST_SYNCED       ] = */ "Request Synced",
  /* [MESSAGE_RESPONSE             ] = */ "Response",
  /* [MESSAGE_ABORT_RESPONSE       ] = */ "Abort Response",
  /* [MESSAGE_SYNC                 ] = */ "Sync"
};

constexpr const char* ERROR_INDEX_OUT_OF_BOUNDS_STRING {"Invalid Atams Error Type"};

/*************************************************************************************/
/* INLINE FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

inline const char *getErrorString(const Atams::Error_t error)
{
  if (error < Atams::NUMBER_OF_ATAMS_ERRORS)
  {
    return (ERROR_STRINGS[static_cast<uint8_t>(error)]);
  }

  return (ERROR_INDEX_OUT_OF_BOUNDS_STRING);
}

inline const char *getMessageTypeString(const Atams::MessageType_t messageType)
{
  if (messageType < Atams::NUMBER_OF_MESSAGE_TYPES)
  {
    return (MESSAGE_TYPE_STRINGS[static_cast<uint8_t>(messageType)]);
  }

  return (ERROR_INDEX_OUT_OF_BOUNDS_STRING);
}

} /* End Namespace - Atams */

/**
  * @}End of File
  */

