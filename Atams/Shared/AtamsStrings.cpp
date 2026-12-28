/**
  ******************************************************************************
  * @file    AtamsStrings.cpp
  *
  * @author  D. Baines
  *
  * @brief   Implementation of the string functions declared in AtamsTypedefs.hpp.
  *
  * @details Holds the error and message type strings in a source file, so that an
  *          application contains one copy at most, rather than one for each file
  *          that includes AtamsTypedefs.hpp.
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


/*************************************************************************************/
/* INCLUDES                                                                          */
/*************************************************************************************/

#include "AtamsTypedefs.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace Atams {

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

static constexpr const char *ERROR_STRINGS[NUMBER_OF_ATAMS_ERRORS]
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

static constexpr const char *MESSAGE_TYPE_STRINGS[NUMBER_OF_MESSAGE_TYPES]
{
  /* [MESSAGE_UNKNOWN              ] = */ "Unknown",
  /* [MESSAGE_REQUEST              ] = */ "Request",
  /* [MESSAGE_REQUEST_SYNCED       ] = */ "Request Synced",
  /* [MESSAGE_RESPONSE             ] = */ "Response",
  /* [MESSAGE_ABORT_RESPONSE       ] = */ "Abort Response",
  /* [MESSAGE_SYNC                 ] = */ "Sync"
};

static constexpr const char *ERROR_INDEX_OUT_OF_BOUNDS_STRING {"Invalid Atams Error Type"};

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

const char *getErrorString(const Atams::Error_t error)
{
  if (error < Atams::NUMBER_OF_ATAMS_ERRORS)
  {
    return (ERROR_STRINGS[static_cast<uint8_t>(error)]);
  }

  return (ERROR_INDEX_OUT_OF_BOUNDS_STRING);
}

const char *getMessageTypeString(const Atams::MessageType_t messageType)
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
