/**
  ******************************************************************************
  * @file    CommsCore.cpp
  *
  * @author  D. Baines
  *
  * @brief   Implementation of the Atams Node Communications Core for single 
  *          and dual-core platforms.
  *
  * @details The Atams Node Comms Core is responsible for updating the Node's
  *          communications interface - allowing external Hub devices to access
  *          the Node's variable storage, and trigger Node processes.
  *          On single-core platforms, user application code can use the Comms
  *          Core setter and getter functions to access the Node variable storage.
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

#include "CommsCore.hpp"

#include <string.h>
#include <atomic>

#include "CommsPlatform.hpp"
#include "../../Shared/Utilities/AtamsUtilities.hpp"
#include "../../Shared/Maps/BlockUniversal.hpp"
#include "../Developer/UniversalBlockManager.hpp"
#include "../Developer/FramingConstants.hpp"
#include "../Developer/NodeTypedefs.hpp"
#include "../Developer/NodeUtilities.hpp"
#include "../Developer/CircularBuffer.hpp"
#include "../Developer/WatchdogHandler.hpp"
#include "../Developer/NVMUnitHandler.hpp"

#ifndef ATAMS_NODE_APP_CORE

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace Atams {

/*************************************************************************************/

/*************************************************************************************/
/* PRIVATE TYPEDEFS                                                                  */
/*************************************************************************************/

enum NodeCommsState_t: uint8_t
{
  NODE_STATE_UNINITIALISED   = 0U,
  NODE_STATE_INITIALISED     = 1U,
  NODE_STATE_ACTIVE          = 2U,
  NODE_STATE_PROCESS_PENDING = 3U, 
  NODE_STATE_RESTART_COMMS   = 4U
};

struct ChannelResponse
{
  /* reset() must return every variable below to its initial value */
  uint8_t              buffer[NodePlatform::MAX_BUS_PACKET_SIZE_PRE_FRAMING];
  uint16_t             index            {0U};
  bool                 aborted          {false};
  uint8_t              activeSyncCount  {0U};
  bool                 answered         {false};
  uint8_t              encodedBuffer[NodePlatform::MAX_BUS_PACKET_SIZE];
  uint16_t             encodedLength    {0U};

  void reset(void)
  {
    memset(buffer, 0U, sizeof(buffer));
    index            = 0U;
    aborted          = false;
    activeSyncCount  = 0U;
    answered         = false;
    memset(encodedBuffer, 0U, sizeof(encodedBuffer));
    encodedLength    = 0U;
  }
};

struct ChannelSyncPacket
{
  /* reset() must return every variable below to its initial value */
  uint8_t  buffer[NodePlatform::MAX_BUS_PACKET_SIZE_PRE_FRAMING];
  uint16_t length  {0U};
  bool     pending {false}; /* A request has arrived since the last Sync Packet, so the buffer isn't from an earlier cycle */

  void reset(void)
  {
    memset(buffer, 0U, sizeof(buffer));
    length  = 0U;
    pending = false;
  }
};

/*************************************************************************************/
/* PRIVATE CLASS OBJECTS                                                             */
/*************************************************************************************/

static const MemoryMap_t    *s_memoryMapPtr;
static CircularBuffer        s_circularBuffers[NodePlatform::NUMBER_OF_COMMS_PERIPHERALS];

static WatchdogHandler       s_watchdogHandler;
static UniversalBlockManager s_uniBlockManager(s_watchdogHandler);
static NVMUnitHandler        s_nvmUnitHandler;

/*************************************************************************************/
/* PRIVATE VARIABLES                                                                 */
/*************************************************************************************/

static uint16_t         s_validVarCount         {0U};
static NodeCommsState_t s_nodeCommsState        {NODE_STATE_UNINITIALISED};
static bool             s_appCoreInitRequired   {true};
static bool             s_packetTakenLastUpdate {false}; /* updateCommsBlocking() skips its wait after taking a packet */
static BitrateOption_t  s_activeBitrateOption   {BITRATE_OPTION_0};

static ChannelSyncPacket s_commsChannelSyncPackets[NodePlatform::NUMBER_OF_COMMS_PERIPHERALS];
static ChannelResponse   s_commsChannelResponses[NodePlatform::NUMBER_OF_COMMS_PERIPHERALS];

ATAMS_DUAL_CORE_SHARED_MEMORY_ATTRIBUTE
static SharedData_t s_sharedData;

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

static void resetVars(void)
{
  NodePlatform::acquireVarStorageLock();

  for (VarStorage_t &varStorage : s_sharedData.varStorage)
  {
    memset(varStorage, 0U, sizeof(varStorage));
  }

  NodePlatform::releaseVarStorageLock();
}

static void invalidateMemoryMap(void)
{
  s_validVarCount = 0U;
  s_memoryMapPtr  = nullptr;
  resetVars();
}

static void resetCommsState(void)
{
  s_nodeCommsState        = Atams::NODE_STATE_UNINITIALISED;
  s_packetTakenLastUpdate = false;
  s_activeBitrateOption   = Atams::BITRATE_OPTION_0;

  for (CircularBuffer &circularBuffer : s_circularBuffers)
  {
    circularBuffer.reset();
  }

  s_watchdogHandler.reset();

  s_sharedData.watchdogFault.store(0U, std::memory_order_relaxed);

  s_uniBlockManager.reset();

  for (ChannelSyncPacket &syncPacket : s_commsChannelSyncPackets)
  {
    syncPacket.reset();
  }

  for (ChannelResponse &response : s_commsChannelResponses)
  {
    response.reset();
  }
}

static Atams::Error_t externalTransfer(const Access_t       accessRequest,
                                       const Atams::VarID_t varID,
                                       uint8_t * const      bytesPtr,
                                       const uint8_t        length)
{
  if (varID >= s_validVarCount) return (Atams::ERROR_VAR_ID); /* Early Return */

  const Atams::NodeVarInfo_t &varInfo {s_memoryMapPtr->sharedMap.varInfoList[varID]};

  if (TYPE_LENGTHS[varInfo.type] != length)                 return (Atams::ERROR_VAR_TYPE);       /* Early Return */
  if (bytesPtr                   == nullptr)                return (Atams::ERROR_NULLPTR);        /* Early Return */
  if (accessRequest              >  varInfo.externalAccess) return (Atams::ERROR_ACCESS_INVALID); /* Early Return */

  Atams::VarStorage_t &varStorage {s_sharedData.varStorage[varID]};
  Atams::Error_t      accessError {Atams::ERROR_NONE};

  NodePlatform::acquireVarStorageLock();

  switch (accessRequest)
  {
    case ACCESS_READ:
      memcpy(bytesPtr, varStorage, TYPE_LENGTHS[varInfo.type]);
      break;

    case ACCESS_WRITE:
      memcpy(varStorage, bytesPtr, TYPE_LENGTHS[varInfo.type]);
      break;

    default:
      accessError = Atams::ERROR_ACCESS_INVALID;
      break;
  }

  NodePlatform::releaseVarStorageLock();

  return (accessError);
}

static DataStatusReturn_t<uint8_t> getVarLength(const Atams::VarID_t varID)
{
  DataStatusReturn_t<uint8_t> lengthReturn;

  if (varID >= s_validVarCount)
  {
    lengthReturn.status = Atams::ERROR_VAR_ID;
    return (lengthReturn); /* Early Return */
  }

  const NodeVarInfo_t &varInfo {s_memoryMapPtr->sharedMap.varInfoList[varID]};

  lengthReturn.data   = TYPE_LENGTHS[varInfo.type];
  lengthReturn.status = Atams::ERROR_NONE;

  return (lengthReturn);
}

static void receiveCallback(const NodePlatform::CommsPeripheralID_t commsChannel,
                            const uint8_t * const                   rxBufferPtr,
                            const uint16_t                          rxBufferLength)
{
  if ((commsChannel   < NodePlatform::NUMBER_OF_COMMS_PERIPHERALS) &&
      (rxBufferLength > 0U                                       ) )
  {
    static_cast<void>(s_circularBuffers[commsChannel].pushHead(rxBufferPtr, rxBufferLength));
    NodePlatform::releaseWaitOnReceiveSemaphore();
  }
}

static void resetResponse(ChannelResponse &response, const uint8_t syncCount)
{
  response.activeSyncCount               = syncCount;
  response.aborted                       = false;
  response.buffer[HEADER_INDEX_MSG_TYPE] = MESSAGE_UNKNOWN;
  response.index                         = HEADER_INDEX_FIRST_DATAGRAM;
}

static void abortResponse(ChannelResponse &response, const Atams::Error_t error, const Atams::VarID_t varID)
{
  response.buffer[HEADER_INDEX_NODE_ID]  = s_uniBlockManager.getLocalNodeID();
  response.buffer[HEADER_INDEX_MSG_TYPE] = MESSAGE_ABORT_RESPONSE;
  response.buffer[ABORT_INDEX_ERROR]     = error;
  response.buffer[ABORT_INDEX_VAR_ID_HI] = static_cast<uint8_t>((varID >> ABORT_SHIFT_VAR_ID_HI) & ABORT_MASK_VAR_ID_HI);
  response.buffer[ABORT_INDEX_VAR_ID_LO] = static_cast<uint8_t>((varID >> ABORT_SHIFT_VAR_ID_LO) & ABORT_MASK_VAR_ID_LO);
  response.index                         = ABORT_PACKET_SIZE;
  response.aborted                       = true;
}

static void abortResponseSyncMismatch(ChannelResponse &response, const uint8_t syncCount)
{
  response.activeSyncCount = syncCount;
  abortResponse(response, Atams::ERROR_SYNC_COUNT, Atams::VAR_ID_NULL);
}

static bool isSyncCountAnswered(const ChannelResponse &response, const uint8_t syncCount)
{
  return ((response.answered == true) && (response.activeSyncCount == syncCount));
}

static void sendResponsePacket(const NodePlatform::CommsPeripheralID_t commsChannel,
                               ChannelResponse                        &response,
                               const Atams::MessageType_t              messageType)
{
  response.answered = true;

  /* Atams relies on fast, up-to-date responses, so a response is dropped rather than queued while the
     previous transmission is still in progress. Encoding now would overwrite the bytes being sent. */
  if (NodePlatform::transmitReady(commsChannel) == false)
  {
    return; /* Early Return */
  }

  if (response.aborted == false)
  {
    response.buffer[HEADER_INDEX_MSG_TYPE] = messageType;
  }

  const uint8_t localNodeID {s_uniBlockManager.getLocalNodeID()};

  response.buffer[HEADER_INDEX_NODE_ID] = localNodeID;
  response.buffer[HEADER_INDEX_SYNC]    = response.activeSyncCount;

  if (encodeBusPacket(response.buffer,
                      response.index,
                      response.encodedBuffer,
                      sizeof(response.encodedBuffer),
                      response.encodedLength        ) == Atams::ERROR_NONE)
  {
    static_cast<void>(NodePlatform::transmitBuffer(commsChannel, localNodeID, response.encodedBuffer, response.encodedLength));
  }
}

static void processDatagramRead(ChannelResponse   &response,
                                DatagramHeader_t   datagramHeader,
                                uint16_t          &requestPacketDatagramIndex,
                                const uint8_t      payloadLength)
{
  Atams::Error_t transferStatus {externalTransfer(ACCESS_READ,
                                                  datagramHeader.varID,
                                                  &response.buffer[response.index + DATAGRAM_SIZE_HEADER],
                                                  payloadLength)};

  if (transferStatus != Atams::ERROR_NONE)
  {
    abortResponse(response, transferStatus, datagramHeader.varID);
  }
  else
  {
    if (datagramHeader.varID < BlockUniversal::NUMBER_OF_VARS) s_uniBlockManager.processRead(datagramHeader.varID);
    datagramHeader.command = RESPONSE_ACK_READ;
    datagramHeaderToBuffer(datagramHeader, &response.buffer[response.index]);
    response.index += static_cast<uint16_t>(DATAGRAM_SIZE_HEADER + payloadLength);
    requestPacketDatagramIndex += DATAGRAM_SIZE_HEADER;
  }
}

static void processDatagramWrite(ChannelResponse   &response,
                                 DatagramHeader_t   datagramHeader,
                                 uint16_t          &requestPacketDatagramIndex,
                                 uint8_t * const    datagramPayload,
                                 const uint8_t      payloadLength)
{
  if ((datagramHeader.varID >= BlockUniversal::NUMBER_OF_VARS                           ) ||
      (s_uniBlockManager.checkWriteAccess(datagramHeader.varID, datagramPayload) == true) )
  {
    Atams::Error_t transferStatus {externalTransfer(ACCESS_WRITE,
                                                    datagramHeader.varID,
                                                    datagramPayload,
                                                    payloadLength)};

    if (transferStatus == Atams::ERROR_NONE)
    {
      datagramHeader.command      = RESPONSE_ACK_WRITE;
      datagramHeaderToBuffer(datagramHeader, &response.buffer[response.index]);
      response.index             += DATAGRAM_SIZE_HEADER;
      requestPacketDatagramIndex += static_cast<uint16_t>(DATAGRAM_SIZE_HEADER + payloadLength);
      if (datagramHeader.varID < BlockUniversal::NUMBER_OF_VARS)
      {
        s_uniBlockManager.setUpdateRequired();
      }
    }
    else
    {
      abortResponse(response, transferStatus, datagramHeader.varID);
    }
  }
  else
  {
    datagramHeader.command      = Atams::RESPONSE_NACK;
    datagramHeaderToBuffer(datagramHeader, &response.buffer[response.index]);
    response.index             += Atams::DATAGRAM_SIZE_HEADER;
    requestPacketDatagramIndex += static_cast<uint16_t>(DATAGRAM_SIZE_HEADER + payloadLength);
  }
}

static void validateRequestPacket(ChannelResponse   &response,
                                  uint8_t * const    requestPacket,
                                  const uint16_t     requestPacketLength)
{
  DatagramHeader_t datagramHeader;
  uint16_t         datagramStartIndex     {HEADER_INDEX_FIRST_DATAGRAM};
  uint16_t         requiredResponseLength {PACKET_HEADER_SIZE};

  while ((datagramStartIndex + DATAGRAM_SIZE_HEADER <= requestPacketLength) &&
         (response.aborted                          == false              ) )
  {
    bufferToDatagramHeader(&requestPacket[datagramStartIndex], datagramHeader);

    DataStatusReturn_t<uint8_t> varLength = getVarLength(datagramHeader.varID);

    if (varLength.status != Atams::ERROR_NONE)
    {
      abortResponse(response, varLength.status, datagramHeader.varID);
    }
    else if (datagramHeader.command > s_memoryMapPtr->sharedMap.varInfoList[datagramHeader.varID].externalAccess)
    {
      abortResponse(response, Atams::ERROR_ACCESS_INVALID, datagramHeader.varID);
    }
    else
    {
      switch (static_cast<Access_t>(datagramHeader.command))
      {
        case Atams::ACCESS_READ:
          datagramStartIndex     += DATAGRAM_SIZE_HEADER;
          requiredResponseLength += static_cast<uint16_t>(DATAGRAM_SIZE_HEADER + varLength.data);
          break;

        case Atams::ACCESS_WRITE:
          datagramStartIndex     += static_cast<uint16_t>(DATAGRAM_SIZE_HEADER + varLength.data);
          requiredResponseLength += DATAGRAM_SIZE_HEADER;
          break;

        default:
          abortResponse(response, Atams::ERROR_ACCESS_INVALID, datagramHeader.varID);
          break;
      }
    }
  }

  if (response.aborted == false)
  {
    if (datagramStartIndex     != requestPacketLength    ) abortResponse(response, Atams::ERROR_REQUEST_BUFFER_LENGTH,  Atams::VAR_ID_NULL);
    if (requiredResponseLength  > sizeof(response.buffer)) abortResponse(response, Atams::ERROR_RESPONSE_BUFFER_LENGTH, Atams::VAR_ID_NULL);
  }
}

static void processRequestPacket(ChannelResponse   &response,
                                 uint8_t * const    requestPacket,
                                 const uint16_t     requestPacketLength)
{
  DatagramHeader_t datagramHeader;
  uint16_t         datagramStartIndex {HEADER_INDEX_FIRST_DATAGRAM};

  resetResponse(response, requestPacket[HEADER_INDEX_SYNC]);

  validateRequestPacket(response, requestPacket, requestPacketLength);

  while (((datagramStartIndex + DATAGRAM_SIZE_HEADER) <= requestPacketLength) &&
         (response.aborted                            == false              ) )
  {
    bufferToDatagramHeader(&requestPacket[datagramStartIndex], datagramHeader);

    /* Var ID and Memory Map validity confirmed in validateRequestPacket */
    uint8_t varLength {TYPE_LENGTHS[s_memoryMapPtr->sharedMap.varInfoList[datagramHeader.varID].type]};

    switch (static_cast<Access_t>(datagramHeader.command))
    {
      case ACCESS_READ:
        processDatagramRead(response, datagramHeader, datagramStartIndex, varLength);
        break;

      case ACCESS_WRITE:
        processDatagramWrite(response,
                             datagramHeader,
                             datagramStartIndex,
                             &requestPacket[datagramStartIndex + DATAGRAM_INDEX_PAYLOAD],
                             varLength);
        break;

      default:
        abortResponse(response, Atams::ERROR_ACCESS_INVALID, datagramHeader.varID);
        return;
    }
  }

  if (response.aborted == false)
  {
    s_watchdogHandler.feed();
    s_nodeCommsState = NODE_STATE_ACTIVE;
  }
}

static inline void copyRequestToSyncPacket(ChannelSyncPacket    &syncPacket,
                                           const uint8_t * const requestBuffer,
                                           const uint16_t        requestLength)
{
  memcpy(syncPacket.buffer, requestBuffer, requestLength);
  syncPacket.length  = requestLength;
  syncPacket.pending = true;
}

static void incrementErrorCount(const Atams::VarID_t errorCountVarID)
{
  uint32_t errorCount {0U};

  static_cast<void>(Atams::getVar(errorCountVarID, errorCount));
  if (errorCount < UINT32_MAX) errorCount++;
  static_cast<void>(Atams::setVar(errorCountVarID, errorCount));
}

static void processEncodedMeshPacket(const NodePlatform::CommsPeripheralID_t commsChannel,
                                     const uint8_t * const                   packetBuffer,
                                     const uint16_t                          packetLength)
{
  static uint8_t  s_decodedPacket[NodePlatform::MAX_BUS_PACKET_SIZE_PRE_FRAMING];
  static uint16_t s_decodedLength {0U};

  const Atams::Error_t decodeError {decodeBusPacket(packetBuffer,
                                                    packetLength,
                                                    &s_decodedPacket[0U],
                                                    sizeof(s_decodedPacket),
                                                    s_decodedLength         )};

  if (decodeError == Atams::ERROR_NONE)
  {
    const MessageType_t messageType     {static_cast<MessageType_t>(s_decodedPacket[HEADER_INDEX_MSG_TYPE])};
    const uint8_t       packetNodeID    {s_decodedPacket[HEADER_INDEX_NODE_ID]};
    const uint8_t       localNodeID     {s_uniBlockManager.getLocalNodeID()};
    const uint8_t       packetSyncCount {s_decodedPacket[HEADER_INDEX_SYNC]};

    ChannelSyncPacket &syncPacket {s_commsChannelSyncPackets[commsChannel]};
    ChannelResponse   &response   {s_commsChannelResponses[commsChannel]};

    switch (messageType)
    {
      case MESSAGE_REQUEST:
        if ((packetNodeID == localNodeID) && (isSyncCountAnswered(response, packetSyncCount) == false))
        {
          processRequestPacket(response, s_decodedPacket, s_decodedLength);
          sendResponsePacket(commsChannel, response, Atams::MESSAGE_RESPONSE);
        }
        break;
      case MESSAGE_REQUEST_SYNCED:
        if (packetNodeID == localNodeID) copyRequestToSyncPacket(syncPacket, s_decodedPacket, s_decodedLength);
        break;
      case MESSAGE_SYNC:
        if ((packetNodeID                                   == NODE_ID_HUB       ) &&
            (s_decodedLength                                == PACKET_HEADER_SIZE) &&
            (isSyncCountAnswered(response, packetSyncCount) == false             ) )
        {
          /* Without the pending check, a stored request from 256 cycles ago would match the wrapped sync count and be processed again */
          if ((syncPacket.pending                   == true           ) &&
              (syncPacket.buffer[HEADER_INDEX_SYNC] == packetSyncCount) ) processRequestPacket(response, syncPacket.buffer, syncPacket.length);
          else                                                            abortResponseSyncMismatch(response, packetSyncCount);
          sendResponsePacket(commsChannel, response, Atams::MESSAGE_RESPONSE);
        }
        syncPacket.pending = false;
        break;
      default:
        /* Do Nothing */
        break;
    }
  }
  else if (decodeError == Atams::ERROR_DECODE_CHECKSUM)
  {
    incrementErrorCount(BlockUniversal::VAR_CRC_ERROR_COUNT);
  }
  else if (decodeError == Atams::ERROR_DECODE_FRAMING)
  {
    incrementErrorCount(BlockUniversal::VAR_COBS_ERROR_COUNT);
  }
}

/* Returns true if a packet was taken from any channel's circular buffer, including one discarded as too
 * long, as more packets may already be buffered behind it */
static bool processRawMeshData(void)
{
  static uint8_t  s_requestPacketBuffer[NodePlatform::MAX_BUS_PACKET_SIZE];
  static uint16_t s_requestPacketLength {0U};

  bool     packetTaken   {false};
  uint32_t overflowCount {0U};

  for (uint8_t commsChannel {0U}; commsChannel < NodePlatform::NUMBER_OF_COMMS_PERIPHERALS; commsChannel++)
  {
    const CircularBuffer::Error_t bufferStatus {s_circularBuffers[commsChannel].getPacket(s_requestPacketBuffer,
                                                                                          sizeof(s_requestPacketBuffer),
                                                                                          s_requestPacketLength)};

    if (bufferStatus == CircularBuffer::ERROR_NONE)
    {
      packetTaken = true;

      /* Process the packet that has been copied into the request packet buffer */
      processEncodedMeshPacket(static_cast<NodePlatform::CommsPeripheralID_t>(commsChannel),
                               s_requestPacketBuffer,
                               s_requestPacketLength);
    }
    else if (bufferStatus == CircularBuffer::ERROR_PACKET_TOO_LONG)
    {
      packetTaken = true;
    }

    const uint32_t channelOverflowCount {s_circularBuffers[commsChannel].getOverflowCount()};

    overflowCount = (channelOverflowCount > (UINT32_MAX - overflowCount)) ? 
                    UINT32_MAX                                            : 
                    (overflowCount + channelOverflowCount)                ;
  }

  uint32_t storedOverflowCount {0U};

  static_cast<void>(Atams::getVar(BlockUniversal::VAR_RX_OVERFLOW_COUNT, storedOverflowCount));

  if (overflowCount != storedOverflowCount) 
  {
    static_cast<void>(Atams::setVar(BlockUniversal::VAR_RX_OVERFLOW_COUNT, overflowCount));
  }

  return (packetTaken);
}

static Atams::Error_t getMemoryMapIsValid(void)
{
  if ((s_memoryMapPtr != nullptr) &&
      (s_validVarCount > 0U     ) )
  {
    return (Atams::ERROR_NONE);
  }

  return (Atams::ERROR_MEMORY_MAP);
}

static void waitForAppCoreInit(void)
{
  uint32_t                  previousCoreCheckTime {0U};
  volatile CoreInitStatus_t coreInitStatus        {CORE_INIT_IN_PROGRESS};

  NodePlatform::acquireVarStorageLock();
  s_sharedData.coreInitComplete[CORE_APP] = CORE_INIT_IN_PROGRESS;
  NodePlatform::releaseVarStorageLock();

  while (coreInitStatus == CORE_INIT_IN_PROGRESS)
  {
    uint32_t currentTime {NodePlatform::getMillis()};

    if ((currentTime - previousCoreCheckTime) >= CORE_STATUS_CHECK_PERIOD)
    {
      NodePlatform::acquireVarStorageLock();

      coreInitStatus = s_sharedData.coreInitComplete[CORE_APP];

      NodePlatform::releaseVarStorageLock();

      previousCoreCheckTime = currentTime;
    }
  }
}

static void signalCommsCoreInitComplete(void)
{
  NodePlatform::acquireVarStorageLock();
  s_sharedData.coreInitComplete[CORE_COMMS] = CORE_INIT_COMPLETE;
  NodePlatform::releaseVarStorageLock();
}

static void encodeNVMHeader(uint8_t * const bytesPtr, const NVMHeader_t &header)
{
  Atams::uint32ToBuffer(header.identifier, &bytesPtr[Atams::NVM_HEADER_INDEX_IDENTIFIER]);
  Atams::uint32ToBuffer(header.length,     &bytesPtr[Atams::NVM_HEADER_INDEX_LENGTH]);
  bytesPtr[Atams::NVM_HEADER_INDEX_FORMAT_VERSION] = header.nvmFormatVersion;
}

static NVMHeader_t decodeNVMHeader(const uint8_t * const bytesPtr)
{
  NVMHeader_t header;

  header.identifier       = Atams::bufferToUint32(&bytesPtr[Atams::NVM_HEADER_INDEX_IDENTIFIER]);
  header.length           = Atams::bufferToUint32(&bytesPtr[Atams::NVM_HEADER_INDEX_LENGTH]);
  header.nvmFormatVersion = bytesPtr[Atams::NVM_HEADER_INDEX_FORMAT_VERSION];

  return (header);
}

static void encodeNVMFooter(uint8_t * const bytesPtr, const NVMFooter_t &footer)
{
  Atams::uint32ToBuffer(footer.identifier, &bytesPtr[Atams::NVM_FOOTER_INDEX_IDENTIFIER]);
  Atams::uint32ToBuffer(footer.checksum,   &bytesPtr[Atams::NVM_FOOTER_INDEX_CHECKSUM]);
}

static NVMFooter_t decodeNVMFooter(const uint8_t * const bytesPtr)
{
  NVMFooter_t footer;

  footer.identifier = Atams::bufferToUint32(&bytesPtr[Atams::NVM_FOOTER_INDEX_IDENTIFIER]);
  footer.checksum   = Atams::bufferToUint32(&bytesPtr[Atams::NVM_FOOTER_INDEX_CHECKSUM]);

  return (footer);
}

static Atams::Error_t validateNVMChecksum(const NVMHeader_t &nvmHeader, const NVMFooter_t &nvmFooter)
{
  const uint32_t endOfVarStorage {nvmHeader.length - Atams::NVM_FOOTER_SIZE};

  Atams::Error_t error {Atams::ERROR_NONE};
  uint32_t       rollingCRC;

  Atams::beginRollingCRC(rollingCRC);

  for (uint32_t nvmIndex {0U}; nvmIndex < endOfVarStorage; nvmIndex++)
  {
    uint8_t nvmByte;

    if (s_nvmUnitHandler.readFromNVM(nvmIndex, &nvmByte, 1U) != Atams::ERROR_NONE)
    {
      return (Atams::ERROR_PLATFORM); /* Early Return */
    }

    Atams::updateRollingCRC(rollingCRC, nvmByte);
  }

  const uint32_t nvmChecksum {Atams::getRollingCRC(rollingCRC)};

  if (nvmFooter.checksum != nvmChecksum)
  {
    error = Atams::ERROR_NVM_CHECKSUM;
  }

  return (error);
}

static uint32_t getNVMVarSpaceRequirement(void)
{
  uint32_t requiredVarSpace {0U};

  for (uint16_t varID {0U}; varID < s_memoryMapPtr->sharedMap.genInfo.noOfVars; varID++)
  {
    const NodeVarInfo_t &varInfo {s_memoryMapPtr->sharedMap.varInfoList[varID]};

    if (varInfo.NVMStorage) requiredVarSpace += Atams::NVM_VAR_ENTRY_HEADER_SIZE + Atams::TYPE_LENGTHS[varInfo.type];
  }

  return (requiredVarSpace);
}

/* Returns the NVM space a store writes for the given number of data bytes. The final NVM unit is
   padded to a full NodePlatform::NVM_UNIT_SIZE write, so this is rounded up to whole units. */
static uint32_t getNVMSpaceRequirement(const uint32_t unpaddedNVMSpace)
{
  const uint32_t numberOfUnits {(unpaddedNVMSpace + NodePlatform::NVM_UNIT_SIZE - 1U) / NodePlatform::NVM_UNIT_SIZE};

  return (numberOfUnits * NodePlatform::NVM_UNIT_SIZE);
}

static uint32_t getUnpaddedNVMSpaceRequirement(void)
{
  const uint32_t requiredNVMVarSpace {getNVMVarSpaceRequirement()};

  return (Atams::NVM_HEADER_SIZE + requiredNVMVarSpace + Atams::NVM_FOOTER_SIZE);
}

static Atams::Error_t validateNVMPlatformSize(void)
{
  const uint32_t unpaddedRequiredNVMSpace {getUnpaddedNVMSpaceRequirement()};
  const uint32_t paddedRequiredNVMSpace   {getNVMSpaceRequirement(unpaddedRequiredNVMSpace)};

  return ((paddedRequiredNVMSpace > NodePlatform::NVM_STORAGE_SIZE) ?
          Atams::ERROR_NVM_PLATFORM_SIZE                            :
          Atams::ERROR_NONE                                         );
}

static Atams::Error_t constructAndStoreFooter(const uint32_t nvmSpaceUsed)
{
  NVMFooter_t nvmFooter;

  nvmFooter.identifier = Atams::NVM_HEADER_IDENTIFIER_VALID;
  nvmFooter.checksum   = s_nvmUnitHandler.getNVMChecksum();

  uint8_t footerBuffer[Atams::NVM_FOOTER_SIZE];

  encodeNVMFooter(footerBuffer, nvmFooter);

  return (s_nvmUnitHandler.writeToNVM(nvmSpaceUsed, footerBuffer, Atams::NVM_FOOTER_SIZE));
}

static void encodeNVMVarEntryHeader(uint8_t * const bytesPtr, const uint32_t nvmHash, const Atams::VarType_t type)
{
  Atams::uint32ToBuffer(nvmHash, &bytesPtr[Atams::NVM_VAR_ENTRY_INDEX_NVM_HASH]);
  bytesPtr[Atams::NVM_VAR_ENTRY_INDEX_TYPE] = static_cast<uint8_t>(type);
}

static Atams::Error_t writeVarsToNVM(const uint32_t maxIndex)
{
  uint32_t nvmIndex {Atams::NVM_HEADER_SIZE};

  for (uint16_t varID {0U}; varID < s_memoryMapPtr->sharedMap.genInfo.noOfVars; varID++)
  {
    const NodeVarInfo_t &varInfo {s_memoryMapPtr->sharedMap.varInfoList[varID]};

    if (varInfo.NVMStorage)
    {
      if (varInfo.type >= Atams::NUMBER_OF_VAR_TYPES)
      {
        return (Atams::ERROR_MEMORY_MAP);        /* Early Return */
      }

      const uint8_t  varLength {Atams::TYPE_LENGTHS[varInfo.type]};
      const uint32_t entrySize {Atams::NVM_VAR_ENTRY_HEADER_SIZE + varLength};

      if ((nvmIndex + entrySize) > maxIndex)
      {
        return (Atams::ERROR_NVM_PLATFORM_SIZE); /* Early Return */
      }

      uint8_t entryBuffer[Atams::NVM_VAR_ENTRY_HEADER_SIZE + Atams::MAX_TYPE_SIZE];

      encodeNVMVarEntryHeader(entryBuffer, varInfo.nvmHash, varInfo.type);

      NodePlatform::acquireVarStorageLock();
      memcpy(&entryBuffer[Atams::NVM_VAR_ENTRY_HEADER_SIZE], s_sharedData.varStorage[varID], varLength);
      NodePlatform::releaseVarStorageLock();

      if (s_nvmUnitHandler.writeToNVM(nvmIndex, entryBuffer, entrySize) != Atams::ERROR_NONE)
      {
        return (Atams::ERROR_PLATFORM);          /* Early Return */
      }

      nvmIndex += entrySize;
    }
  }

  return (Atams::ERROR_NONE);
}

static Atams::NVMVarEntryHeader_t decodeNVMVarEntryHeader(const uint8_t * const bytesPtr)
{
  Atams::NVMVarEntryHeader_t entryHeader;

  entryHeader.nvmHash = Atams::bufferToUint32(&bytesPtr[Atams::NVM_VAR_ENTRY_INDEX_NVM_HASH]);
  entryHeader.type    = static_cast<Atams::VarType_t>(bytesPtr[Atams::NVM_VAR_ENTRY_INDEX_TYPE]);

  return (entryHeader);
}

static bool findVarIDByNvmHash(const uint32_t nvmHash, Atams::VarID_t &varID)
{
  for (uint16_t candidateID {0U}; candidateID < s_memoryMapPtr->sharedMap.genInfo.noOfVars; candidateID++)
  {
    const NodeVarInfo_t &varInfo {s_memoryMapPtr->sharedMap.varInfoList[candidateID]};

    if ((varInfo.NVMStorage) && (varInfo.nvmHash == nvmHash))
    {
      varID = static_cast<Atams::VarID_t>(candidateID);

      return (true); /* Early Return */
    }
  }

  return (false);
}

static uint16_t countNVMStorageVars(void)
{
  uint16_t count {0U};

  for (uint16_t varID {0U}; varID < s_memoryMapPtr->sharedMap.genInfo.noOfVars; varID++)
  {
    if (s_memoryMapPtr->sharedMap.varInfoList[varID].NVMStorage) count++;
  }

  return (count);
}

static Atams::Error_t loadNVMVarsFromStream(const uint32_t maxIndex, bool &migrationOccurred)
{
  uint32_t nvmIndex   {Atams::NVM_HEADER_SIZE};
  uint16_t matchCount {0U};

  while (nvmIndex < maxIndex)
  {
    if ((nvmIndex + Atams::NVM_VAR_ENTRY_HEADER_SIZE) > maxIndex)
    {
      return (Atams::ERROR_NVM_ENTRY_CORRUPT); /* Early Return - truncated entry stream */
    }

    uint8_t headerBuffer[Atams::NVM_VAR_ENTRY_HEADER_SIZE];

    if (s_nvmUnitHandler.readFromNVM(nvmIndex, headerBuffer, Atams::NVM_VAR_ENTRY_HEADER_SIZE) != Atams::ERROR_NONE)
    {
      return (Atams::ERROR_PLATFORM);          /* Early Return */
    }

    const Atams::NVMVarEntryHeader_t entryHeader {decodeNVMVarEntryHeader(headerBuffer)};

    nvmIndex += Atams::NVM_VAR_ENTRY_HEADER_SIZE;

    if (entryHeader.type >= Atams::NUMBER_OF_VAR_TYPES)
    {
      return (Atams::ERROR_NVM_ENTRY_CORRUPT); /* Early Return - corrupt entry stream */
    }

    const uint8_t valueLength {Atams::TYPE_LENGTHS[entryHeader.type]};

    if ((nvmIndex + valueLength) > maxIndex)
    {
      return (Atams::ERROR_NVM_ENTRY_CORRUPT); /* Early Return - truncated entry stream */
    }

    Atams::VarID_t varID {Atams::VAR_ID_NULL};

    if (findVarIDByNvmHash(entryHeader.nvmHash, varID))
    {
      const NodeVarInfo_t &varInfo {s_memoryMapPtr->sharedMap.varInfoList[varID]};

      matchCount++;

      if (varInfo.type == entryHeader.type)
      {
        uint8_t valueBuffer[Atams::MAX_TYPE_SIZE];

        if (s_nvmUnitHandler.readFromNVM(nvmIndex, valueBuffer, valueLength) != Atams::ERROR_NONE)
        {
          return (Atams::ERROR_PLATFORM);      /* Early Return */
        }

        NodePlatform::acquireVarStorageLock();
        memcpy(s_sharedData.varStorage[varID], valueBuffer, valueLength);
        NodePlatform::releaseVarStorageLock();
      }
      else
      {
        migrationOccurred = true; /* Type changed since this was stored - can't safely reinterpret. */
      }
    }
    else
    {
      migrationOccurred = true;  /* Removed/renamed since this was stored. */
    }

    nvmIndex += valueLength;
  }

  if (matchCount < countNVMStorageVars())
  {
    migrationOccurred = true;    /* At least one current variable was never seen in the stream. */
  }

  return (Atams::ERROR_NONE);
}

static void initCommsBuffers(void)
{
  for (uint8_t commsChannel {0U}; commsChannel < NodePlatform::NUMBER_OF_COMMS_PERIPHERALS; commsChannel++)
  {
    s_circularBuffers[commsChannel].setEOLChar(Atams::EOL_BYTE);
    s_circularBuffers[commsChannel].setLockArgument(static_cast<NodePlatform::CommsPeripheralID_t>(commsChannel));
  }
}

static Atams::Error_t initUniversalDefaults(void)
{
  Atams::Error_t error {Atams::ERROR_NONE};

  if (!error) error = Atams::setVar(BlockUniversal::VAR_ATAMS_VERSION_PATCH, Atams::ATAMS_VERSION_PATCH);
  if (!error) error = Atams::setVar(BlockUniversal::VAR_MAX_BUS_PACKET_SIZE, static_cast<uint16_t>(NodePlatform::MAX_BUS_PACKET_SIZE_PRE_FRAMING));
  if (!error) error = Atams::setVar(BlockUniversal::VAR_NODE_ID,             BlockUniversal::DEFAULT_NODE_ID);
  if (!error) error = Atams::setVar(BlockUniversal::VAR_BITRATE,             BlockUniversal::DEFAULT_BITRATE);
  if (!error) error = Atams::setVar(BlockUniversal::VAR_WATCHDOG_PERIOD,     BlockUniversal::DEFAULT_WATCHDOG_PERIOD);

  return (error == Atams::ERROR_NONE ?
          Atams::ERROR_NONE          :
          Atams::ERROR_MEMORY_MAP    );
}

static Atams::Error_t initAllDefaults(void)
{
  Atams::Error_t error {getMemoryMapIsValid()};

  if (!error) error = initUniversalDefaults();

  if (!error) error = s_memoryMapPtr->userDefaultsInitFn();

  return (error);
}

static Atams::Error_t storeNVMHeader(const NVMHeader_t &nvmHeader)
{
  uint8_t headerBuffer[Atams::NVM_HEADER_SIZE];

  encodeNVMHeader(headerBuffer, nvmHeader);

  return (s_nvmUnitHandler.writeToNVM(0U, headerBuffer, Atams::NVM_HEADER_SIZE));
}

static Atams::Error_t extractNVMHeader(NVMHeader_t &nvmHeader)
{
  uint8_t headerBuffer[Atams::NVM_HEADER_SIZE];

  Atams::Error_t error {s_nvmUnitHandler.readFromNVM(0U, headerBuffer, Atams::NVM_HEADER_SIZE)};

  if (!error) nvmHeader = decodeNVMHeader(headerBuffer);

  return (error);
}

static Atams::Error_t extractNVMFooter(const NVMHeader_t &nvmHeader, NVMFooter_t &nvmFooter)
{
  const uint32_t nvmFooterIndex {nvmHeader.length - Atams::NVM_FOOTER_SIZE};

  uint8_t footerBuffer[Atams::NVM_FOOTER_SIZE];

  Atams::Error_t error {s_nvmUnitHandler.readFromNVM(nvmFooterIndex, footerBuffer, Atams::NVM_FOOTER_SIZE)};

  if (!error) nvmFooter = decodeNVMFooter(footerBuffer);

  return (error);
}

static Atams::Error_t validateNVMHeaderFooter(NVMHeader_t &nvmHeader, NVMFooter_t &nvmFooter)
{
  if (NodePlatform::NVM_STORAGE_SIZE < Atams::NVM_HEADER_SIZE)              return (Atams::ERROR_NVM_PLATFORM_SIZE);           /* Early Return */

  if (extractNVMHeader(nvmHeader) != Atams::ERROR_NONE)                     return (Atams::ERROR_PLATFORM);                    /* Early Return */

  if (nvmHeader.identifier != Atams::NVM_HEADER_IDENTIFIER_VALID)           return (Atams::ERROR_NVM_HEADER_VALIDITY);         /* Early Return */

  if (nvmHeader.nvmFormatVersion != Atams::NVM_FORMAT_VERSION)              return (Atams::ERROR_NVM_FORMAT_VERSION_MISMATCH); /* Early Return */

  if (NodePlatform::NVM_STORAGE_SIZE < nvmHeader.length)                    return (Atams::ERROR_NVM_HEADER_LENGTH);           /* Early Return */

  if (nvmHeader.length < (Atams::NVM_HEADER_SIZE + Atams::NVM_FOOTER_SIZE)) return (Atams::ERROR_NVM_HEADER_LENGTH);           /* Early Return */

  if (extractNVMFooter(nvmHeader, nvmFooter) != Atams::ERROR_NONE)          return (Atams::ERROR_PLATFORM);                    /* Early Return */

  if (nvmFooter.identifier != Atams::NVM_HEADER_IDENTIFIER_VALID)           return (Atams::ERROR_NVM_HEADER_VALIDITY);         /* Early Return */

  return (validateNVMChecksum(nvmHeader, nvmFooter));
}

static Atams::Error_t initNVM(void)
{
  NVMHeader_t nvmHeader;
  NVMFooter_t nvmFooter;
  bool        migrationOccurred {false};

  Atams::Error_t error {getMemoryMapIsValid()};

  if (!error) error = validateNVMPlatformSize();

  if (!error) error = validateNVMHeaderFooter(nvmHeader, nvmFooter);

  if (!error) error = loadNVMVarsFromStream(nvmHeader.length - Atams::NVM_FOOTER_SIZE, migrationOccurred);

  if ((!error) && (migrationOccurred)) error = Atams::storeAll();

  s_uniBlockManager.notifyStorageProcessComplete(error);

  return (error);
}

static bool allCommsTransmissionsComplete(void)
{
  bool allComplete {true};

  for (uint8_t peripheralID {0U}; peripheralID < NodePlatform::NUMBER_OF_COMMS_PERIPHERALS; peripheralID++)
  {
    if (NodePlatform::transmitReady(static_cast<NodePlatform::CommsPeripheralID_t>(peripheralID)) == false)
    {
      allComplete = false;
    }
  }

  return (allComplete);
}

/**
 * @brief Sets the value of a variable in the Node's variable storage.
 *
 * Writes a value to the specified variable in the Node's variable storage in a type-safe manner.
 * The data type @c T must match the type defined for the variable ID in the initialised Memory Map.
 *
 * @tparam T         The data type of the variable to set. Must match the type stored for the specified variable ID.
 *
 * @param varID      The ID of the variable to set.
 * @param writeValue The value to write to the variable storage.
 *
 * @retval @c ERROR_NONE     Variable successfully set.
 * @retval @c ERROR_VAR_ID   The specified variable ID is out of range for the initialised Memory Map.
 * @retval @c ERROR_VAR_TYPE The data type for the specified variable ID does not match @c T.
 *
 * @note The Memory Map must be initialised before calling this function.
 */
template <typename T>
static Atams::Error_t setVarImpl(const Atams::VarID_t varID, const T writeValue)
{
  if (varID >= s_validVarCount) return (Atams::ERROR_VAR_ID); /* Early Return */

  const Atams::NodeVarInfo_t &varInfo {s_memoryMapPtr->sharedMap.varInfoList[varID]};

  if (getAtamsType<T>() != varInfo.type) return (Atams::ERROR_VAR_TYPE); /* Early Return */

  Atams::VarStorage_t &varStorage = s_sharedData.varStorage[varID];

  NodePlatform::acquireVarStorageLock();

  writeToVarStorage(writeValue, varStorage);

  NodePlatform::releaseVarStorageLock();

  return (Atams::ERROR_NONE);
}

/**
 * @brief Retrieves the value of a variable from the Node's variable storage.
 *
 * Copies the value of the specified variable from the Node's variable storage to the provided
 * output reference in a type-safe manner.
 *
 * The data type @c T must match the type defined for the variable ID in the initialised Memory Map.
 *
 * @tparam T        The data type of the variable to retrieve. Must match the type stored for the specified variable ID.
 *
 * @param varID     The ID of the variable to retrieve.
 * @param outputRef Reference to a variable where the retrieved value will be stored.
 *
 * @retval @c ERROR_NONE     Variable successfully retrieved.
 * @retval @c ERROR_VAR_ID   The specified variable ID is out of range for the initialised Memory Map.
 * @retval @c ERROR_VAR_TYPE The data type for the specified variable ID does not match @c T.
 *
 * @note The Memory Map must be initialised before calling this function.
 */
template <typename T>
Atams::Error_t getVarImpl(const Atams::VarID_t varID, T &outputRef)
{
  if (varID >= s_validVarCount) return (Atams:: ERROR_VAR_ID); /* Early Return */

  const Atams::NodeVarInfo_t &varInfo {s_memoryMapPtr->sharedMap.varInfoList[varID]};

  if (getAtamsType<T>() != varInfo.type) return (Atams::ERROR_VAR_TYPE); /* Early Return */

  Atams::VarStorage_t &var {s_sharedData.varStorage[varID]};

  NodePlatform::acquireVarStorageLock();

  readFromVarStorage(outputRef, var);

  NodePlatform::releaseVarStorageLock();

  return (Atams::ERROR_NONE);
}

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief   Initialise the Node for single core platforms.
 *
 * @details Validates and stores a reference to the provided Memory Map, initialises default variable values,
 *          validates and loads non-volatile memory (NVM) data, and starts the communication peripherals.
 *          The result of the NVM validation and load process is reported via the @p nvmError output parameter.
 *
 * @param      memoryMap Reference to a @c MemoryMap_t structure defining the Node's variable layout and properties.
 * @param[out] nvmError  Reference to an @c Atams::Error_t variable. On return, this will contain the result of the NVM
 *                       validation and load process. If @c ERROR_NONE, NVM data was present, valid, and loaded -
 *                       possibly with some variables migrated to their defaults if they were added, removed, renamed,
 *                       or retyped since the data was last stored (see NVMVarEntryHeader_t). Any other error means no
 *                       NVM data was loaded and all variables are at their defaults - either the stored data was
 *                       corrupt/absent, or @c ERROR_NVM_FORMAT_VERSION_MISMATCH if it was written by an incompatible
 *                       version of the Atams library. Only meaningful when this function returns @c ERROR_NONE.
 *
 * @retval @c ERROR_NONE                   Initialisation successful; Node is ready for operation.
 * @retval @c ERROR_MEMORY_MAP             Memory Map validation failed (Invalid structure, length, universal block, or checksum).
 * @retval @c ERROR_ATAMS_VERSION_MISMATCH Memory Map validation failed (Atams version mismatch).
 * @retval @c ERROR_PLATFORM               Platform fault occurred when attempting to start peripheral reception.
 *
 * @warning It is recommended to check the value of the @p nvmError output parameter after calling this function. 
 *          See param details above.
 *
 * @note    This function must be called before accessing any Node variables.
 *
 * @note    Calling this again re-initialises the Node: all Comms Core state is reset as at power-on.
 *          NVM contents are kept and reloaded.
 */
Atams::Error_t initSingleCore(const MemoryMap_t &memoryMap, Atams::Error_t &nvmError)
{
  s_appCoreInitRequired = false;

  return (initCommsCore(memoryMap, nvmError));
}

/**
 * @brief   Initialise the Node Communications Core for dual-core platforms.
 *
 * @details Validates and stores a reference to the provided Memory Map, initialises default variable values,
 *          validates and loads non-volatile memory (NVM) data, and starts the communication peripherals.
 *          The result of the NVM validation and load process is reported via the @p nvmError output parameter.
 *          This function also synchronises with the Application Core and will block until the Application Core
 *          has successfully completed its initialisation.
 *
 * @param      memoryMap Reference to a @c MemoryMap_t structure defining the Node's variable layout and properties.
 * @param[out] nvmError  Reference to an @c Atams::Error_t variable. On return, this will contain the result of the NVM
 *                       validation and load process. If @c ERROR_NONE, NVM data was present, valid, and loaded -
 *                       possibly with some variables migrated to their defaults if they were added, removed, renamed,
 *                       or retyped since the data was last stored (see NVMVarEntryHeader_t). Any other error means no
 *                       NVM data was loaded and all variables are at their defaults - either the stored data was
 *                       corrupt/absent, or @c ERROR_NVM_FORMAT_VERSION_MISMATCH if it was written by an incompatible
 *                       version of the Atams library. Only meaningful when this function returns @c ERROR_NONE.
 *
 * @retval @c ERROR_NONE                   Initialisation successful; Node is ready for operation.
 * @retval @c ERROR_MEMORY_MAP             Memory Map validation failed (Invalid structure, length, universal block, or checksum).
 * @retval @c ERROR_ATAMS_VERSION_MISMATCH Memory Map validation failed (Atams version mismatch).
 * @retval @c ERROR_PLATFORM               Platform fault occurred when attempting to start peripheral reception.
 *
 * @warning It is recommended to check the value of the @p nvmError output parameter after calling this function. 
 *          See param details above.
 *
 * @note    This function must be called before accessing any Node variables.
 *
 * @note    Calling this again re-initialises the Node: all Comms Core state is reset as at power-on.
 *          NVM contents are kept and reloaded.
 */
Atams::Error_t initCommsCore(const MemoryMap_t &memoryMap, Atams::Error_t &nvmError)
{
  NodePlatform::stopComms();
  
  resetCommsState();

  if (s_appCoreInitRequired) waitForAppCoreInit();

  Atams::Error_t error {NodeUtilities::validateMemoryMap(memoryMap)};

  if (!error)
  {
    s_memoryMapPtr  = &memoryMap;
    s_validVarCount =  memoryMap.sharedMap.genInfo.noOfVars;

    resetVars();
  }

  if (!error) error    = initAllDefaults();
  if (!error) nvmError = initNVM();

  if ((!error) && (nvmError != Atams::ERROR_NONE))
  {
    resetVars();
    s_uniBlockManager.notifyStorageProcessComplete(nvmError);
    error = initAllDefaults();
  }

  if (!error) error = memoryMap.genInfoInitFn();
  if (!error) error = s_uniBlockManager.applyUniversalConfiguration();

  if (!error)
  {
    initCommsBuffers();

    s_activeBitrateOption = s_uniBlockManager.getBitrateOption();

    error = (NodePlatform::startComms(receiveCallback, s_activeBitrateOption) == false) ?
            Atams::ERROR_PLATFORM                                                     :
            Atams::ERROR_NONE                                                         ;
  }

  if (!error)
  {
    signalCommsCoreInitComplete();
    s_nodeCommsState = Atams::NODE_STATE_INITIALISED;
  }
  else
  {
    invalidateMemoryMap();
  }

  return (error);
}

/**
 * @brief Sets the value of a variable in the Node's variable storage.
 *
 * Writes a value to the specified variable in the Node's variable storage in a type-safe manner.
 * The data type @c T must match the type defined for the variable ID in the initialised Memory Map.
 *
 * @tparam T         The data type of the variable to set. Must match the type stored for the specified variable ID.
 *
 * @param varID      The ID of the variable to set.
 * @param writeValue The value to write to the variable storage.
 *
 * @retval @c ERROR_NONE     Variable successfully set.
 * @retval @c ERROR_VAR_ID   The specified variable ID is out of range for the initialised Memory Map.
 * @retval @c ERROR_VAR_TYPE The data type for the specified variable ID does not match @c T.
 *
 * @note The Memory Map must be initialised before calling this function.
 */
template <> Atams::Error_t setVar<uint8_t >(const Atams::VarID_t varID, const uint8_t  writeValue) { return (setVarImpl(varID, writeValue)); }
template <> Atams::Error_t setVar<int8_t  >(const Atams::VarID_t varID, const int8_t   writeValue) { return (setVarImpl(varID, writeValue)); }
template <> Atams::Error_t setVar<uint16_t>(const Atams::VarID_t varID, const uint16_t writeValue) { return (setVarImpl(varID, writeValue)); }
template <> Atams::Error_t setVar<int16_t >(const Atams::VarID_t varID, const int16_t  writeValue) { return (setVarImpl(varID, writeValue)); }
template <> Atams::Error_t setVar<uint32_t>(const Atams::VarID_t varID, const uint32_t writeValue) { return (setVarImpl(varID, writeValue)); }
template <> Atams::Error_t setVar<int32_t >(const Atams::VarID_t varID, const int32_t  writeValue) { return (setVarImpl(varID, writeValue)); }
template <> Atams::Error_t setVar<float   >(const Atams::VarID_t varID, const float    writeValue) { return (setVarImpl(varID, writeValue)); }

/**
 * @brief Retrieves the value of a variable from the Node's variable storage.
 *
 * Copies the value of the specified variable from the Node's variable storage to the provided
 * output reference in a type-safe manner.
 *
 * The data type @c T must match the type defined for the variable ID in the initialised Memory Map.
 *
 * @tparam T        The data type of the variable to retrieve. Must match the type stored for the specified variable ID.
 *
 * @param varID     The ID of the variable to retrieve.
 * @param outputRef Reference to a variable where the retrieved value will be stored.
 *
 * @retval @c ERROR_NONE     Variable successfully retrieved.
 * @retval @c ERROR_VAR_ID   The specified variable ID is out of range for the initialised Memory Map.
 * @retval @c ERROR_VAR_TYPE The data type for the specified variable ID does not match @c T.
 *
 * @note The Memory Map must be initialised before calling this function.
 */
template <> Atams::Error_t getVar<uint8_t >(const Atams::VarID_t varID, uint8_t  &outputRef) { return (getVarImpl(varID, outputRef)); };
template <> Atams::Error_t getVar<int8_t  >(const Atams::VarID_t varID, int8_t   &outputRef) { return (getVarImpl(varID, outputRef)); };
template <> Atams::Error_t getVar<uint16_t>(const Atams::VarID_t varID, uint16_t &outputRef) { return (getVarImpl(varID, outputRef)); };
template <> Atams::Error_t getVar<int16_t >(const Atams::VarID_t varID, int16_t  &outputRef) { return (getVarImpl(varID, outputRef)); };
template <> Atams::Error_t getVar<uint32_t>(const Atams::VarID_t varID, uint32_t &outputRef) { return (getVarImpl(varID, outputRef)); };
template <> Atams::Error_t getVar<int32_t >(const Atams::VarID_t varID, int32_t  &outputRef) { return (getVarImpl(varID, outputRef)); };
template <> Atams::Error_t getVar<float   >(const Atams::VarID_t varID, float    &outputRef) { return (getVarImpl(varID, outputRef)); };

/**
 * @brief   Performs non-blocking polling and update operations for the Node Communications Core.
 *
 * @details Processes incoming and outgoing communication packets, updates the Node's state machine,
 *          and manages watchdog and pending storage processes. This function should be called regularly
 *          from the main application loop to maintain Node communications.
 *
 * @note    The Node should be initialised before calling this function.
 *
 * @note    This function operates in non-blocking mode and returns immediately after processing.
 *          For blocking operation, use @ref updateCommsBlocking. The recommended call period is
 *          equal to or less than @c WatchdogHandler::WATCHDOG_UPDATE_PERIOD (1ms) to maintain correct
 *          operation. More frequent calls improve Node responsiveness and Atams Bus update cycle speed.
 *
 * @warning If a storage process is initiated via Bus communications, this function will block while
 *          the storage process completes. Before this occurs, the application is queried whether it is 
 *          safe to enter configuration state using @ref NodePlatform::enterConfigurationState. Blocking 
 *          processes will only occur if the Node is in the configuration state.
 */
void updateCommsPolling(void)
{
  if (s_nodeCommsState != Atams::NODE_STATE_UNINITIALISED) NodePlatform::update();

  switch (s_nodeCommsState)
  {
    case Atams::NODE_STATE_UNINITIALISED:
      /* Do Nothing - Wait for successful initialization */
      break;

    case Atams::NODE_STATE_INITIALISED:
      static_cast<void>(processRawMeshData());
      break;

    case Atams::NODE_STATE_ACTIVE:
      static_cast<void>(processRawMeshData());
      s_watchdogHandler.update();
      s_sharedData.watchdogFault.store(s_watchdogHandler.getWatchdogFault(), std::memory_order_relaxed);
      break;

    case Atams::NODE_STATE_PROCESS_PENDING:
      if (allCommsTransmissionsComplete() == true)
      {
        NodePlatform::stopComms();
        s_uniBlockManager.runPendingProcess();
        s_nodeCommsState = Atams::NODE_STATE_RESTART_COMMS;
      }
      break;

    case Atams::NODE_STATE_RESTART_COMMS:
      if (NodePlatform::startComms(receiveCallback, s_activeBitrateOption))
      {
        s_watchdogHandler.feed();
        s_nodeCommsState = Atams::NODE_STATE_ACTIVE;
      }
      break;

    default:
      /* Do Nothing */
      break;
  }

  if (s_uniBlockManager.update() < UniversalBlockManager::NUMBER_OF_PROCESSES)
  {
    s_nodeCommsState = Atams::NODE_STATE_PROCESS_PENDING;
  }
}

/**
 * @brief   Performs blocking update operations for the Node Communications Core.
 *
 * @details Processes incoming and outgoing communication packets, updates the Node's state machine,
 *          and manages watchdog and pending storage processes. This function operates in blocking mode, 
            blocking the calling thread while waiting for a communication event or for the watchdog period
 *          (@c WatchdogHandler::WATCHDOG_UPDATE_PERIOD, 1ms) to elapse before returning. 
 *          For non-blocking operation, use @ref updateCommsPolling.
 *
 * @note    The Node should be initialised before calling this function.
 *
 * @warning If a storage process is initiated via Bus communications, this function will block while
 *          the storage process completes. Before this occurs, the application is queried whether it is
 *          safe to enter configuration state using @ref NodePlatform::enterConfigurationState.
 */
void updateCommsBlocking(void)
{
  if (s_nodeCommsState != Atams::NODE_STATE_UNINITIALISED) NodePlatform::update();

  switch (s_nodeCommsState)
  {
    case Atams::NODE_STATE_UNINITIALISED:
      /* Do Nothing - Wait for successful initialization */
      break;

    /* Binary semaphore releases collapse, so after taking a packet another may already be buffered with
     * no release left for it: check for it before waiting */
    case Atams::NODE_STATE_INITIALISED:
      if (s_packetTakenLastUpdate == false) NodePlatform::acquireWaitOnReceiveSempahore(WatchdogHandler::WATCHDOG_UPDATE_PERIOD);
      s_packetTakenLastUpdate = processRawMeshData();
      break;

    case Atams::NODE_STATE_ACTIVE:
      if (s_packetTakenLastUpdate == false) NodePlatform::acquireWaitOnReceiveSempahore(WatchdogHandler::WATCHDOG_UPDATE_PERIOD);
      s_packetTakenLastUpdate = processRawMeshData();
      s_watchdogHandler.update();
      s_sharedData.watchdogFault.store(s_watchdogHandler.getWatchdogFault(), std::memory_order_relaxed);
      break;

    case Atams::NODE_STATE_PROCESS_PENDING:
      if (allCommsTransmissionsComplete() == true)
      {
        NodePlatform::stopComms();
        s_uniBlockManager.runPendingProcess();
        s_nodeCommsState = Atams::NODE_STATE_RESTART_COMMS;
      }
      break;

    case Atams::NODE_STATE_RESTART_COMMS:
      if (NodePlatform::startComms(receiveCallback, s_activeBitrateOption))
      {
        s_watchdogHandler.feed();
        s_nodeCommsState = Atams::NODE_STATE_ACTIVE;
      }
      break;


    default:
      /* Do Nothing */
      break;
  }

  if (s_uniBlockManager.update() < UniversalBlockManager::NUMBER_OF_PROCESSES)
  {
    s_nodeCommsState = Atams::NODE_STATE_PROCESS_PENDING;
  }
}

/**
 * @brief   Restores all Node variables to their default values and saves them to non-volatile memory (NVM).
 *
 * @details This function resets all variables defined in the Node's Memory Map to their default values,
 *          then writes the updated values to NVM.
 *
 * @retval @c ERROR_NONE              All variables successfully restored and saved to NVM.
 * @retval @c ERROR_MEMORY_MAP        Memory Map validation failed or is not initialised.
 * @retval @c ERROR_PLATFORM          Platform-level NVM access failure (erase, write).
 * @retval @c ERROR_NVM_PLATFORM_SIZE Platform NVM size insufficient for header or data.
 *
 * @note    The Node must be initialised and a valid Memory Map must be present before calling this function.
 *          All user and Universal Block variables will be reset to their default values as defined in the Memory Map.
 *
 * @note    This function will be called automatically by @ref Atams::UniversalBlockManager if the Node is in the configuration
 *          state and a restore-all process has been triggered via bus communications.
 */
Atams::Error_t restoreAll(void)
{
  Atams::Error_t error {initAllDefaults()};

  if (!error) error = storeAll();

  return (error);
}

/**
 * @brief   Restores all User Data Block variables to their default values and saves them to non-volatile memory (NVM).
 *
 * @details This function resets all User Data Block variables defined in the Node's Memory Map to their default values,
 *          then writes the updated values to NVM. Universal Block variables are not affected.
 *
 * @retval @c ERROR_NONE              All user variables successfully restored and saved to NVM.
 * @retval @c ERROR_MEMORY_MAP        Memory Map validation failed or is not initialised.
 * @retval @c ERROR_PLATFORM          Platform-level NVM access failure (erase, write).
 * @retval @c ERROR_NVM_PLATFORM_SIZE Platform NVM size insufficient for header or data.
 *
 * @note    The Node must be initialised and a valid Memory Map must be present before calling this function.
 *          Only user Data Block variables will be reset to their default values as defined in the Memory Map.
 *          Universal Block variables remain unchanged.
 *
 * @note    This function may be called automatically by @ref Atams::UniversalBlockManager if the Node is in the configuration
 *          state and a restore-user process has been triggered via bus communications.
 */
Atams::Error_t restoreUser(void)
{
  Atams::Error_t error {getMemoryMapIsValid()};

  if (!error) error = s_memoryMapPtr->userDefaultsInitFn();

  if (!error) error = storeAll();

  return (error);
}

/**
 * @brief   Stores all Node variables to non-volatile memory (NVM).
 *
 * @details This function writes the current values of all variables defined in the Node's Memory Map
 *          to NVM, including both Universal and User Data Block variables. The NVM header and footer
 *          are constructed and written to ensure data integrity and version tracking.
 *
 * @retval @c ERROR_NONE              All variables successfully saved to NVM.
 * @retval @c ERROR_MEMORY_MAP        Memory Map validation failed or is not initialised.
 * @retval @c ERROR_PLATFORM          Platform-level NVM access failure (erase, write, flush).
 * @retval @c ERROR_NVM_PLATFORM_SIZE Platform NVM size insufficient for header or data.
 *
 * @note    The Node must be initialised and a valid Memory Map must be present before calling this function.
 *          All user and universal block variables will be saved to NVM as defined in the Memory Map.
 *
 * @warning This function stops communications while the storage process is in progress.
 */
Atams::Error_t storeAll(void)
{
  NVMHeader_t nvmHeader {};

  if (getMemoryMapIsValid() != Atams::ERROR_NONE) return (Atams::ERROR_MEMORY_MAP); /* Early Return */

  if (validateNVMPlatformSize() != Atams::ERROR_NONE) return (Atams::ERROR_NVM_PLATFORM_SIZE); /* Early Return */

  const uint32_t unpaddedRequiredNVMSpace {getUnpaddedNVMSpaceRequirement()};
  const uint32_t nvmFooterIndex           {unpaddedRequiredNVMSpace - Atams::NVM_FOOTER_SIZE};

  nvmHeader.identifier = Atams::NVM_HEADER_IDENTIFIER_VALID;
  nvmHeader.length     = unpaddedRequiredNVMSpace;

  /* Erase NVM to invalidate */
  Atams::Error_t error {s_nvmUnitHandler.eraseNVM()};

  if (!error) error = storeNVMHeader(nvmHeader);

  if (!error) error = writeVarsToNVM(nvmFooterIndex);

  if (!error) error = constructAndStoreFooter(nvmFooterIndex);

  if (!error) error = s_nvmUnitHandler.flushPendingUnit();

  for (CircularBuffer &circularBuffer : s_circularBuffers)
  {
    circularBuffer.discardContents();
  }

  return (error);
}

/**
 * @brief Get the watchdog fault status.
 *
 * Returns @c true if the time since the last valid message received
 * from an Atams Hub exceeds the configured watchdog period.
 *
 * @retval @c true  Watchdog fault active.
 * @retval @c false Watchdog fault inactive.
 *
 */
bool getWatchdogFault(void)
{
  return (static_cast<bool>(s_sharedData.watchdogFault.load(std::memory_order_relaxed)));
}


} /* End Namespace - Atams */

#endif /* ATAMS_NODE_APP_CORE */

/**
  * @}End of File
  */
