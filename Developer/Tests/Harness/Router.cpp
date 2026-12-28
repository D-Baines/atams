/**
  ******************************************************************************
  * @file    Router.cpp
  *
  * @author  D. Baines
  *
  * @brief   Simulated shared bus connecting the harness Hub and Node Platforms.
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

#include "Router.hpp"

#include <stdio.h>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <iterator>
#include <utility>

#include "HarnessUtilities.hpp"
#include "Atams/Shared/AtamsTypedefs.hpp"
#include "Atams/Shared/Utilities/COBS.hpp"
#include "Atams/Shared/Utilities/AtamsUtilities.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTestHarness {

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

/* Bit flipped in the first CRC byte by FAULT_CORRUPT_CRC */
static constexpr uint8_t CRC_CORRUPTION_MASK {0x01U};

/* Subtracted from the sync count by FAULT_SYNC_COUNT, giving the previous cycle's count.
 * A Node replies with the count it received, so faults on a request and its reply add
 * up; the offset must not return the count to its original value when doubled. */
static constexpr uint8_t SYNC_COUNT_FAULT_OFFSET {1U};

/* Data bytes per COBS block; each full block adds one byte when encoded */
static constexpr uint16_t COBS_BLOCK_LENGTH {254U};

/* Bytes COBS adds to every frame: the overhead byte and the EOL */
static constexpr uint16_t COBS_FRAMING_BYTES {2U};

/* The largest COBS code byte, used by FAULT_CORRUPT_COBS */
static constexpr uint16_t COBS_MAX_CODE_VALUE {255U};

/* Fault chance is a percentage */
static constexpr uint32_t PERCENT_RANGE {100U};

/* Byte appended by FAULT_STRAY_BYTE */
static constexpr uint8_t STRAY_BYTE_VALUE {0x00U};

/* Datagram command used by FAULT_BAD_COMMAND: neither an Atams::Access_t nor an Atams::AccessResponse_t value */
static constexpr uint8_t UNUSED_DATAGRAM_COMMAND {3U};

/* SYNC Node ID given by FAULT_SYNC_NODE_ID */
static constexpr uint8_t SYNC_FAULT_NODE_ID {Atams::NODE_ID_UNCONFIGURED};

static_assert(SYNC_FAULT_NODE_ID != Atams::NODE_ID_HUB, "SYNC_FAULT_NODE_ID must differ from the SYNC Node ID");

/*************************************************************************************/
/* PRIVATE VARIABLES                                                                 */
/*************************************************************************************/

static const char * const s_messageTypeNames[Atams::NUMBER_OF_MESSAGE_TYPES] =
{
  /* [Atams::MESSAGE_UNKNOWN              ] = */ "UNKNOWN",
  /* [Atams::MESSAGE_REQUEST              ] = */ "REQUEST",
  /* [Atams::MESSAGE_REQUEST_SYNCED       ] = */ "REQUEST_SYNCED",
  /* [Atams::MESSAGE_RESPONSE             ] = */ "RESPONSE",
  /* [Atams::MESSAGE_ABORT_RESPONSE       ] = */ "ABORT_RESPONSE",
  /* [Atams::MESSAGE_SYNC                 ] = */ "SYNC",
};

static const char * const s_faultNames[NUMBER_OF_FAULTS] =
{
  /* [FAULT_NONE             ] = */ "none",
  /* [FAULT_DROP             ] = */ "dropped",
  /* [FAULT_CORRUPT_CRC      ] = */ "corrupt CRC",
  /* [FAULT_SYNC_COUNT       ] = */ "previous sync count",
  /* [FAULT_CORRUPT_COBS     ] = */ "corrupt COBS",
  /* [FAULT_TOO_SHORT        ] = */ "too short",
  /* [FAULT_DUPLICATE        ] = */ "duplicate",
  /* [FAULT_STRAY_BYTE       ] = */ "stray byte",
  /* [FAULT_BAD_VAR_ID       ] = */ "bad var ID",
  /* [FAULT_BAD_ACCESS       ] = */ "bad access",
  /* [FAULT_BAD_COMMAND      ] = */ "bad command",
  /* [FAULT_RESPONSE_TOO_LONG] = */ "response too long",
  /* [FAULT_BAD_ERROR_CODE   ] = */ "bad error code",
  /* [FAULT_SYNC_NODE_ID     ] = */ "SYNC Node ID",
};

static const char * const INVALID_FAULT_NAME {"invalid fault"};

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief  Whether a fault can be injected into a packet of this message type.
 *
 * @param  fault       The fault.
 * @param  messageType Atams::MessageType_t value from the packet header, or
 *                     Atams::MESSAGE_UNKNOWN if the header could not be read.
 *
 * @return true for FAULT_DROP, FAULT_CORRUPT_CRC, FAULT_SYNC_COUNT, FAULT_CORRUPT_COBS,
 *         FAULT_TOO_SHORT, FAULT_DUPLICATE and FAULT_STRAY_BYTE on any packet. FAULT_BAD_VAR_ID, FAULT_BAD_ACCESS and FAULT_BAD_COMMAND on
 *         requests (REQUEST and REQUEST_SYNCED) and RESPONSE. FAULT_RESPONSE_TOO_LONG on
 *         requests. FAULT_BAD_ERROR_CODE on ABORT_RESPONSE. FAULT_SYNC_NODE_ID on SYNC.
 *         false otherwise, and for FAULT_NONE and values outside Fault_t.
 */
bool isFaultApplicable(const Fault_t fault, const uint8_t messageType)
{
  bool applicable {false};

  const bool request  {(messageType == Atams::MESSAGE_REQUEST) || (messageType == Atams::MESSAGE_REQUEST_SYNCED)};
  const bool response {messageType == Atams::MESSAGE_RESPONSE};

  switch (fault)
  {
    case FAULT_DROP:         /* Fall-through */
    case FAULT_CORRUPT_CRC:  /* Fall-through */
    case FAULT_SYNC_COUNT:   /* Fall-through */
    case FAULT_CORRUPT_COBS: /* Fall-through */
    case FAULT_TOO_SHORT:    /* Fall-through */
    case FAULT_DUPLICATE:    /* Fall-through */
    case FAULT_STRAY_BYTE:
      applicable = true;
      break;
    case FAULT_BAD_VAR_ID:   /* Fall-through */
    case FAULT_BAD_ACCESS:   /* Fall-through */
    case FAULT_BAD_COMMAND:
      applicable = (request || response);
      break;
    case FAULT_RESPONSE_TOO_LONG:
      applicable = request;
      break;
    case FAULT_BAD_ERROR_CODE:
      applicable = (messageType == Atams::MESSAGE_ABORT_RESPONSE);
      break;
    case FAULT_SYNC_NODE_ID:
      applicable = (messageType == Atams::MESSAGE_SYNC);
      break;
    default:
      /* Do Nothing */
      break;
  }

  return (applicable);
}

/**
 * @return true if the fault changes what a packet holds, keeping its CRC valid. See
 *         Fault_t.
 */
bool isContentFault(const Fault_t fault)
{
  return ((fault >= FAULT_STRAY_BYTE) && (fault < NUMBER_OF_FAULTS));
}

/**
 * @return The fault's name for printing, e.g. "corrupt CRC". "none" for FAULT_NONE.
 */
const char * getFaultName(const Fault_t fault)
{
  return ((fault < NUMBER_OF_FAULTS) ? s_faultNames[fault] : INVALID_FAULT_NAME);
}

/**
 * @brief  Add a device to the bus. New devices are connected and not receiving, with
 *         no callback handler.
 *
 * @param  name Name shown in the traffic log. Must outlive the router.
 *
 * @return The new device's ID, or ROUTER_DEVICE_ID_NONE if ROUTER_MAX_DEVICES have
 *         already been added.
 */
DeviceID_t Router::addDevice(const char *name)
{
  std::lock_guard<std::mutex> lock(stateMutex_);

  if (deviceCount_ >= ROUTER_MAX_DEVICES) return (ROUTER_DEVICE_ID_NONE); /* Early Return */

  const DeviceID_t device {deviceCount_};

  devices_[device].name = (name != nullptr) ? name : "?";

  deviceCount_++;

  return (device);
}

/**
 * @brief  Set the object that receives a device's events: received bytes and transmit
 *         completion.
 *
 * @param  device     The device.
 * @param  handlerPtr The handler, or nullptr for none. Must stay valid until replaced or
 *                    cleared. A device with no handler receives nothing.
 *
 * @return false if the device ID is invalid.
 *
 * @note   Waits for any update() in progress to finish its callbacks, so the previous
 *         handler is never called after this function returns. Must not be called
 *         from a handler callback.
 */
bool Router::setCallbackHandler(const DeviceID_t device, RouterCallbackHandler *handlerPtr)
{
  std::lock_guard<std::mutex> deliveryLock(deliveryMutex_);
  std::lock_guard<std::mutex> lock(stateMutex_);

  if (!isValidDevice(device)) return (false); /* Early Return */

  devices_[device].handlerPtr = handlerPtr;

  return (true);
}

/**
 * @brief  Start or stop a device receiving. A device that is not receiving misses the
 *         bytes put on the bus, but its transmissions still complete.
 *
 * @param  device    The device.
 * @param  receiving true to receive.
 *
 * @return false if the device ID is invalid.
 *
 * @note   Waits for any update() in progress to finish its callbacks, so the device
 *         receives nothing after stopping. Must not be called from a handler callback.
 */
bool Router::setReceiving(const DeviceID_t device, const bool receiving)
{
  std::lock_guard<std::mutex> deliveryLock(deliveryMutex_);
  std::lock_guard<std::mutex> lock(stateMutex_);

  if (!isValidDevice(device)) return (false); /* Early Return */

  devices_[device].receiving = receiving;

  return (true);
}

/**
 * @brief  Connect a device to, or disconnect it from, the bus.
 *
 * @details A disconnected device misses the bytes put on the bus, as unplugging a cable
 *          part way through a packet would, and its transmissions reach no one but still
 *          complete.
 *
 * @return false if the device ID is invalid.
 *
 * @note   Waits for any update() in progress to finish its callbacks, so a disconnected
 *         device receives nothing after this function returns. Must not be called from
 *         a handler callback.
 */
bool Router::setConnected(const DeviceID_t device, const bool connected)
{
  std::lock_guard<std::mutex> deliveryLock(deliveryMutex_);
  std::lock_guard<std::mutex> lock(stateMutex_);

  if (!isValidDevice(device)) return (false); /* Early Return */

  devices_[device].connected = connected;

  return (true);
}

/**
 * @return true if the device is connected. false if it is disconnected or the device ID
 *         is invalid.
 */
bool Router::isConnected(const DeviceID_t device) const
{
  std::lock_guard<std::mutex> lock(stateMutex_);

  return (isValidDevice(device) && devices_[device].connected);
}

/**
 * @brief  Turn chunked sending on or off.
 *
 * @details While on, each update() puts one piece of the oldest transmission on the bus,
 *          with a random length from 1 to maxChunkLength. While off, each update() puts
 *          every queued transmission on the bus whole. Turning chunking off part way
 *          through a transmission puts the rest of it on the bus at the next update().
 *
 * @param  enabled        true to chunk sending.
 * @param  seed           Seeds the piece lengths, so a run can be repeated exactly.
 * @param  maxChunkLength Longest piece delivered. Ignored when disabled.
 *
 * @return false, with the setting unchanged, if enabled with a maxChunkLength of 0.
 */
bool Router::setChunking(const bool enabled, const uint32_t seed, const uint16_t maxChunkLength)
{
  if (enabled && (maxChunkLength == 0U)) return (false); /* Early Return */

  std::lock_guard<std::mutex> lock(stateMutex_);

  chunkingEnabled_ = enabled;

  if (enabled)
  {
    maxChunkLength_ = maxChunkLength;
    random_.seed(seed);
  }

  return (true);
}

/**
 * @brief  Turn fault injection on or off. See the file description in Router.hpp.
 *
 * @param  enabled            true to inject random faults.
 * @param  faultChancePercent Chance of a fault per transmission, 0 to 100. Ignored when
 *                            disabled.
 *
 * @return false, with the setting unchanged, if enabled with a chance over 100.
 */
bool Router::setFaultInjection(const bool enabled, const uint8_t faultChancePercent)
{
  if (enabled && (faultChancePercent > PERCENT_RANGE)) return (false); /* Early Return */

  std::lock_guard<std::mutex> lock(stateMutex_);

  faultInjectionEnabled_ = enabled;

  if (enabled) faultChancePercent_ = faultChancePercent;

  return (true);
}

/**
 * @brief  Give the router the Memory Map and packet limits it builds content faults
 *         from. Content faults are only picked while info.vars is not empty.
 *
 * @param  info Copied. Empty vars turn content faults off.
 *
 * @return false, with the info unchanged, if vars is not empty and either the Hub
 *         packet limit is 0 or the first var ID past the map is not a valid var ID.
 *
 * @note   A content fault is not applied to a packet it would make longer than the
 *         packet limit between the Hub and the receiving Node, or every Node for a SYNC.
 */
bool Router::setContentFaultInfo(const ContentFaultInfo &info)
{
  const bool invalidInfo {(info.hubPacketLimit == 0U) || (info.vars.size() > Atams::VAR_ID_NULL)};

  if (!info.vars.empty() && invalidInfo)
  {
    return (false); /* Early Return */
  }

  std::lock_guard<std::mutex> lock(stateMutex_);

  contentFaultInfo_ = info;

  return (true);
}

/**
 * @brief  Give every packet of one message type the same fault, in place of a random
 *         fault. Packets of other message types are left as sent.
 *
 * @param  fault       The fault. FAULT_NONE turns the forced fault off.
 * @param  messageType Atams::MessageType_t value of the packets to fault. Ignored for
 *                     FAULT_NONE.
 *
 * @return false, with the setting unchanged, if fault is not a Fault_t value, the fault
 *         does not apply to messageType, or it is a content fault and
 *         setContentFaultInfo() has been given no vars.
 */
bool Router::setForcedFault(const Fault_t fault, const uint8_t messageType)
{
  std::lock_guard<std::mutex> lock(stateMutex_);

  if (fault != FAULT_NONE)
  {
    if (!isFaultApplicable(fault, messageType))                  return (false); /* Early Return */
    if (isContentFault(fault) && contentFaultInfo_.vars.empty()) return (false); /* Early Return */
  }

  forcedFault_            = fault;
  forcedFaultMessageType_ = messageType;

  return (true);
}

/**
 * @brief  Empty the list returned by getInjectedFaults().
 */
void Router::clearInjectedFaults(void)
{
  std::lock_guard<std::mutex> lock(stateMutex_);

  injectedFaults_.clear();
}

/**
 * @return The faults injected since the last clearInjectedFaults(), oldest first.
 */
std::vector<InjectedFault_t> Router::getInjectedFaults(void) const
{
  std::lock_guard<std::mutex> lock(stateMutex_);

  return (injectedFaults_);
}

/**
 * @brief  From now on, replace a var's value in every RESPONSE read datagram the device
 *         sends, as if its Node held that value. Replaces any earlier override of the same
 *         var on the same device.
 *
 * @param  device    The Node's device. Other devices' responses are left unchanged.
 * @param  varID     Must be one of the vars given to setContentFaultInfo(), which the
 *                   router needs to find each datagram in a response.
 * @param  valueBits The value's bytes in the first bytes of a uint32_t, as std::memcpy()
 *                   of the var's type into a zeroed uint32_t gives them. Only the var's
 *                   length is used.
 *
 * @return false, with no override set, if the device ID is invalid or varID is not in the
 *         content fault info vars.
 */
bool Router::setReadValueOverride(const DeviceID_t device, const uint16_t varID, const uint32_t valueBits)
{
  std::lock_guard<std::mutex> lock(stateMutex_);

  if (!isValidDevice(device))                 return (false); /* Early Return */
  if (varID >= contentFaultInfo_.vars.size()) return (false); /* Early Return */

  readValueOverrides_[ReadValueOverrideKey{device, varID}] = valueBits;

  return (true);
}

/**
 * @brief  Remove every read value override.
 */
void Router::clearReadValueOverrides(void)
{
  std::lock_guard<std::mutex> lock(stateMutex_);

  readValueOverrides_.clear();
}

/**
 * @brief  Queue bytes for delivery by the next update(), and log them.
 *
 * @param  sender   The transmitting device.
 * @param  bytesPtr Bytes to send. Copied before returning.
 * @param  length   Number of bytes to send.
 *
 * @return false, with nothing queued or logged, if the device ID is invalid, bytesPtr
 *         is nullptr or length is 0. A disconnected sender still returns true.
 */
bool Router::transmit(const DeviceID_t sender, const uint8_t *bytesPtr, const uint16_t length)
{
  if ((bytesPtr == nullptr) || (length == 0U)) return (false); /* Early Return */

  TrafficLogEntry entry;

  entry.timeMs = getMillis();
  entry.sender = sender;

  {
    std::lock_guard<std::mutex> lock(stateMutex_);

    if (!isValidDevice(sender)) return (false); /* Early Return */

    Transmission transmission;

    transmission.sequence        = nextSequence_++;
    transmission.sender          = sender;
    transmission.senderConnected = devices_[sender].connected;
    transmission.bytes.assign(bytesPtr, bytesPtr + length);

    applyReadValueOverrides(sender, transmission.bytes);

    uint16_t faultVarID {ROUTER_VAR_ID_NONE};

    /* Decoded before the fault, which may change the bytes or leave them undecodable */
    const std::vector<PacketInfo_t> originalPackets {decodePackets(transmission.bytes)};

    /* Atams sends one packet per transmission */
    const PacketInfo_t firstPacket   {originalPackets.empty() ? PacketInfo_t{} : originalPackets.front()};
    const uint8_t      messageType   {firstPacket.decoded ? firstPacket.messageType : static_cast<uint8_t>(Atams::MESSAGE_UNKNOWN)};
    const Fault_t      faultToInject {getFaultToInject(messageType)};

    entry.fault           = applyFault(transmission, faultToInject, faultVarID);
    entry.sequence        = transmission.sequence;
    entry.senderConnected = transmission.senderConnected;
    entry.bytes           = transmission.bytes;
    entry.packets         = decodePackets(entry.bytes);

    if (entry.fault != FAULT_NONE)
    {
      InjectedFault_t injectedFault;

      injectedFault.fault             = entry.fault;
      injectedFault.varID             = faultVarID;
      injectedFault.messageType       = messageType;
      injectedFault.nodeID            = firstPacket.nodeID;
      injectedFault.transmittedLength = static_cast<uint16_t>(transmission.bytes.size());

      injectedFaults_.push_back(injectedFault);
    }

    transmitQueue_.push_back(std::move(transmission));

    if (trafficLog_.size() >= ROUTER_TRAFFIC_LOG_CAPACITY) trafficLog_.pop_front();

    trafficLog_.push_back(std::move(entry));
  }

  trafficSignal_.notify_all();

  return (true);
}

/**
 * @brief  Stop a device's transmissions, as a reset of its peripheral would.
 *
 * @details Drops every queued transmission from the sender, including one part way onto
 *          the bus with chunking on, whose receivers keep only the pieces already sent.
 *          No transmit complete callback is called for them, and their traffic log
 *          entries are marked cancelled.
 *
 * @return false if the device ID is invalid.
 *
 * @note   Waits for any update() in progress to finish its callbacks. Must not be called
 *         from a handler callback.
 */
bool Router::cancelTransmissions(const DeviceID_t sender)
{
  std::lock_guard<std::mutex> deliveryLock(deliveryMutex_);
  std::lock_guard<std::mutex> lock(stateMutex_);

  if (!isValidDevice(sender)) return (false); /* Early Return */

  cancelSenderTransmissions(transmitQueue_, sender);

  return (true);
}

/**
 * @brief Put queued transmissions on the bus.
 *
 * @details With chunking off, puts every queued transmission on the bus whole, in
 *          transmit order. With chunking on, puts one piece of the oldest transmission
 *          on the bus. Each piece goes to every connected, receiving device with a
 *          callback handler, the sender included. Once all of a transmission is on the
 *          bus, the sender's onRouterTransmitComplete() is called. Receive callbacks are
 *          called before transmit complete callbacks, as echoed bytes arrive before a
 *          transmission ends on real hardware.
 *
 *          Callbacks are called with deliveryMutex_ held but not stateMutex_, so they
 *          may call transmit().
 */
void Router::update(void)
{
  std::lock_guard<std::mutex> deliveryLock(deliveryMutex_);

  std::vector<Delivery>              deliveries;
  std::vector<RouterCallbackHandler *> transmitCompletes;

  {
    std::lock_guard<std::mutex> lock(stateMutex_);

    bool busFree {true};

    /* Chunked sending puts one piece on the bus per update, so the loop ends after one pass */
    while (busFree && !transmitQueue_.empty())
    {
      Transmission  &transmission {transmitQueue_.front()};
      const uint16_t maxLength    {chunkingEnabled_ ? getRandomChunkLength() : static_cast<uint16_t>(transmission.bytes.size())};

      if (putOnBus(transmission, maxLength, deliveries))
      {
        RouterCallbackHandler *senderHandlerPtr {devices_[transmission.sender].handlerPtr};

        if (senderHandlerPtr != nullptr) transmitCompletes.push_back(senderHandlerPtr);

        transmitQueue_.pop_front();
      }

      busFree = !chunkingEnabled_;
    }
  }

  for (const Delivery &delivery : deliveries)
  {
    if (delivery.handlerPtr == nullptr) continue;

    delivery.handlerPtr->onRouterReceive(delivery.bytes.data(), static_cast<uint16_t>(delivery.bytes.size()));
  }

  for (RouterCallbackHandler *handlerPtr : transmitCompletes)
  {
    if (handlerPtr == nullptr) continue;

    handlerPtr->onRouterTransmitComplete();
  }
}

/**
 * @brief  Wait until there is something for update() to deliver.
 *
 * @param  timeoutMs Longest time to wait. 0 checks without waiting.
 *
 * @return true if a transmission is queued or part way onto the bus. Returns as soon as
 *         one is, including straight away.
 */
bool Router::waitForTraffic(const uint32_t timeoutMs)
{
  const std::chrono::steady_clock::time_point deadline {std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs)};

  std::unique_lock<std::mutex> lock(stateMutex_);

  /* Loops because a condition variable can wake without being notified */
  while (!hasPendingTraffic())
  {
    if (trafficSignal_.wait_until(lock, deadline) == std::cv_status::timeout) return (hasPendingTraffic()); /* Early Return */
  }

  return (true);
}

/**
 * @return A copy of the traffic log, oldest first. Holds the last
 *         ROUTER_TRAFFIC_LOG_CAPACITY transmissions.
 */
std::vector<TrafficLogEntry> Router::getTrafficLog(void) const
{
  std::lock_guard<std::mutex> lock(stateMutex_);

  return (std::vector<TrafficLogEntry>(trafficLog_.begin(), trafficLog_.end()));
}

/**
 * @return The number of transmit() calls the router has accepted since it was constructed,
 *         including those sent while the sender was disconnected or later cancelled.
 */
uint32_t Router::getTransmissionCount(void) const
{
  std::lock_guard<std::mutex> lock(stateMutex_);

  return (nextSequence_);
}

/**
 * @brief Print the most recent traffic log entries, oldest first, one line per packet
 *        followed by the raw bytes.
 *
 * @param streamPtr   Where to print, such as stdout or an open log file. Nothing is
 *                    printed if nullptr.
 * @param lastEntries Number of entries to print. Clamped to the log size.
 */
void Router::printTrafficLog(FILE *streamPtr, const uint16_t lastEntries) const
{
  if (streamPtr == nullptr) return; /* Early Return */

  std::lock_guard<std::mutex> lock(stateMutex_);

  const uint16_t logSize    {static_cast<uint16_t>(trafficLog_.size())};
  const uint16_t firstEntry {(logSize > lastEntries) ? static_cast<uint16_t>(logSize - lastEntries) : static_cast<uint16_t>(0U)};

  for (uint16_t entryIndex = firstEntry; entryIndex < logSize; entryIndex++)
  {
    const TrafficLogEntry &entry {trafficLog_[entryIndex]};

    const bool faulted {entry.fault != FAULT_NONE};

    fprintf(streamPtr,
            "#%-6u %8u ms  %-10s %3u bytes%s%s%s%s%s\n",
            static_cast<unsigned>(entry.sequence),
            static_cast<unsigned>(entry.timeMs),
            devices_[entry.sender].name,
            static_cast<unsigned>(entry.bytes.size()),
            entry.senderConnected ? "" : "  (sender disconnected)",
            entry.cancelled       ? "  (cancelled)"          : "",
            faulted               ? "  (fault: "             : "",
            faulted               ? getFaultName(entry.fault) : "",
            faulted               ? ")"                      : "");

    for (const PacketInfo_t &packet : entry.packets)
    {
      if (!packet.decoded)
      {
        fprintf(streamPtr, "    undecoded frame\n");

        continue;
      }

      const char *typeName {(packet.messageType < Atams::NUMBER_OF_MESSAGE_TYPES) ? s_messageTypeNames[packet.messageType] : "INVALID"};

      fprintf(streamPtr,
              "    %-21s node %3u  sync %3u  payload %3u\n",
              typeName,
              static_cast<unsigned>(packet.nodeID),
              static_cast<unsigned>(packet.syncCount),
              static_cast<unsigned>(packet.payloadLength));
    }

    fprintf(streamPtr, "   ");

    for (const uint8_t byte : entry.bytes) fprintf(streamPtr, " %02X", static_cast<unsigned>(byte));

    fprintf(streamPtr, "\n");
  }

  static_cast<void>(fflush(streamPtr));
}

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

/**
 * @note Caller must hold stateMutex_.
 */
bool Router::isValidDevice(const DeviceID_t device) const
{
  return (device < deviceCount_);
}

/**
 * @return true if the device currently takes delivery of bytes on the bus.
 *
 * @note   Caller must hold stateMutex_.
 */
bool Router::isReceiver(const Device &device) const
{
  return (device.connected && device.receiving && (device.handlerPtr != nullptr));
}

/**
 * @note Caller must hold stateMutex_.
 */
bool Router::hasPendingTraffic(void) const
{
  return (!transmitQueue_.empty());
}

/**
 * @brief  Put up to maxLength more bytes of a transmission on the bus, adding a delivery
 *         of them for every receiver. A disconnected sender's bytes reach no one.
 *
 * @return true once all of the transmission is on the bus.
 *
 * @note   Caller must hold stateMutex_.
 */
bool Router::putOnBus(Transmission &transmission, const uint16_t maxLength, std::vector<Delivery> &deliveries)
{
  const uint16_t remainingLength {static_cast<uint16_t>(transmission.bytes.size() - transmission.sentLength)};
  const uint16_t pieceLength     {(maxLength < remainingLength) ? maxLength : remainingLength};

  const std::vector<uint8_t>::const_iterator pieceStart {transmission.bytes.begin() + transmission.sentLength};
  const std::vector<uint8_t>::const_iterator pieceEnd   {pieceStart + pieceLength};

  if (transmission.senderConnected && !transmission.dropped)
  {
    for (uint8_t device = 0U; device < deviceCount_; device++)
    {
      const Device &receiver {devices_[device]};

      if (isReceiver(receiver)) deliveries.push_back(Delivery{receiver.handlerPtr, std::vector<uint8_t>(pieceStart, pieceEnd)});
    }
  }

  transmission.sentLength = static_cast<uint16_t>(transmission.sentLength + pieceLength);

  return (transmission.sentLength == transmission.bytes.size());
}

/**
 * @brief  Mark a transmission's traffic log entry as cancelled, if it is still in the log.
 *
 * @note   Caller must hold stateMutex_.
 */
void Router::markCancelledInLog(const uint32_t sequence)
{
  for (TrafficLogEntry &entry : trafficLog_)
  {
    if (entry.sequence == sequence) entry.cancelled = true;
  }
}

/**
 * @brief  Remove the sender's transmissions from a list, marking each cancelled in the
 *         traffic log.
 *
 * @note   Caller must hold stateMutex_.
 */
void Router::cancelSenderTransmissions(std::deque<Transmission> &transmissions, const DeviceID_t sender)
{
  std::deque<Transmission>::iterator transmissionIt {transmissions.begin()};

  while (transmissionIt != transmissions.end())
  {
    if (transmissionIt->sender == sender)
    {
      markCancelledInLog(transmissionIt->sequence);
      transmissionIt = transmissions.erase(transmissionIt);
    }
    else
    {
      transmissionIt++;
    }
  }
}

/**
 * @brief  Get a piece length from 1 to maxChunkLength_. Uses the raw std::mt19937
 *         output, which the standard fully specifies, so a seed gives the same pieces on
 *         every standard library (std::uniform_int_distribution does not).
 *
 * @note   Caller must hold stateMutex_.
 */
uint16_t Router::getRandomChunkLength(void)
{
  return (static_cast<uint16_t>(1U + (random_() % maxChunkLength_)));
}

/**
 * @brief  The fault to inject into a transmission, from the fault settings: the forced
 *         fault from setForcedFault() if the packet is of its message type, otherwise a
 *         fault from pickRandomFault() while setFaultInjection() has it enabled.
 *
 * @param  messageType Atams::MessageType_t value of the transmission's packet, or
 *                     Atams::MESSAGE_UNKNOWN if its header could not be read.
 *
 * @note   Caller must hold stateMutex_.
 */
Fault_t Router::getFaultToInject(const uint8_t messageType)
{
  const bool forcedFaultApplies {(forcedFault_ != FAULT_NONE) && (messageType == forcedFaultMessageType_)};

  return (forcedFaultApplies ? forcedFault_ : pickRandomFault(messageType));
}

/**
 * @brief  While fault injection is enabled, pick no fault, or with a faultChancePercent_
 *         chance, one random fault from those that apply to the transmission's packet.
 *         Content faults are only picked while setContentFaultInfo() has given vars.
 *
 * @param  messageType Atams::MessageType_t value of the transmission's packet, or
 *                     Atams::MESSAGE_UNKNOWN if its header could not be read.
 *
 * @note   Uses the raw std::mt19937 output, as getRandomChunkLength() does. Caller must
 *         hold stateMutex_.
 */
Fault_t Router::pickRandomFault(const uint8_t messageType)
{
  if (!faultInjectionEnabled_)
  {
    return (FAULT_NONE); /* Early Return */
  }

  if ((faultRandom_() % PERCENT_RANGE) >= faultChancePercent_) 
  {
    return (FAULT_NONE); /* Early Return */
  }

  Fault_t  applicableFaults[NUMBER_OF_FAULTS] {};
  uint32_t applicableFaultCount               {0U};

  const bool contentFaultsEnabled {!contentFaultInfo_.vars.empty()};

  for (uint8_t faultValue {FAULT_NONE + 1U}; faultValue < NUMBER_OF_FAULTS; faultValue++)
  {
    const Fault_t fault     {static_cast<Fault_t>(faultValue)};
    const bool    available {contentFaultsEnabled || !isContentFault(fault)};

    if (available && isFaultApplicable(fault, messageType)) applicableFaults[applicableFaultCount++] = fault;
  }

  /* FAULT_DROP applies to every packet, so the list is never empty */
  return (applicableFaults[faultRandom_() % applicableFaultCount]);
}

/**
 * @brief  Replace the value of every var read in a RESPONSE that has an override for its
 *         sender, and re-encode it with a valid CRC.
 *
 * @param  sender The transmitting device.
 * @param  bytes  One COBS frame ending in Atams::EOL_BYTE. Left unchanged if it is not a
 *                valid RESPONSE, names a var the content fault info does not hold, or
 *                holds no var overridden for the sender.
 *
 * @note   Caller must hold stateMutex_.
 */
void Router::applyReadValueOverrides(const DeviceID_t sender, std::vector<uint8_t> &bytes) const
{
  std::vector<uint8_t> packet;
  bool                 changed       {false};
  uint16_t             datagramIndex {Atams::HEADER_INDEX_FIRST_DATAGRAM};

  if (readValueOverrides_.empty())                                    return; /* Early Return */
  if (!decodeFrame(bytes, packet))                                    return; /* Early Return */
  if (packet[Atams::HEADER_INDEX_MSG_TYPE] != Atams::MESSAGE_RESPONSE) return; /* Early Return */

  while ((datagramIndex + Atams::DATAGRAM_SIZE_HEADER) <= packet.size())
  {
    Atams::DatagramHeader_t datagramHeader;

    Atams::bufferToDatagramHeader(&packet[datagramIndex], datagramHeader);

    const uint16_t valueIndex {static_cast<uint16_t>(datagramIndex + Atams::DATAGRAM_SIZE_HEADER)};

    if (datagramHeader.command != Atams::RESPONSE_ACK_READ)
    {
      datagramIndex = valueIndex;
    }
    else
    {
      if (datagramHeader.varID >= contentFaultInfo_.vars.size()) return; /* Early Return */

      const uint8_t valueLength {contentFaultInfo_.vars[datagramHeader.varID].length};

      if ((valueIndex + valueLength) > packet.size()) return; /* Early Return */
      if (valueLength > sizeof(uint32_t))             return; /* Early Return */

      const ReadValueOverrides::const_iterator valueOverride {readValueOverrides_.find(ReadValueOverrideKey{sender, datagramHeader.varID})};

      if (valueOverride != readValueOverrides_.end())
      {
        std::memcpy(&packet[valueIndex], &valueOverride->second, valueLength);
        changed = true;
      }

      datagramIndex = static_cast<uint16_t>(valueIndex + valueLength);
    }
  }

  if (changed) static_cast<void>(encodeFrame(packet, bytes));
}

/**
 * @brief  Apply a fault to a transmission.
 *
 * @param  varID Set to the var a content fault's added datagram names. Left unchanged
 *               for other faults, and when no fault is applied.
 *
 * @return The fault applied. FAULT_NONE if it could not be applied to these bytes.
 *
 * @note   Caller must hold stateMutex_.
 */
Fault_t Router::applyFault(Transmission &transmission, const Fault_t fault, uint16_t &varID)
{
  if (fault >= NUMBER_OF_FAULTS) return (FAULT_NONE); /* Early Return */

  Fault_t appliedFault {fault};

  switch (fault)
  {
    case FAULT_NONE:
      break;
    case FAULT_DROP:
      transmission.dropped = true;
      break;
    case FAULT_CORRUPT_CRC:
      if (!corruptCRC(transmission.bytes)) appliedFault = FAULT_NONE;
      break;
    case FAULT_SYNC_COUNT:
      if (!reduceSyncCount(transmission.bytes)) appliedFault = FAULT_NONE;
      break;
    case FAULT_CORRUPT_COBS:
      if (!corruptCOBS(transmission.bytes)) appliedFault = FAULT_NONE;
      break;
    case FAULT_TOO_SHORT:
      if (!cutBelowHeaderLength(transmission.bytes)) appliedFault = FAULT_NONE;
      break;
    case FAULT_DUPLICATE:
    {
      const std::vector<uint8_t> originalBytes {transmission.bytes};

      transmission.bytes.insert(transmission.bytes.end(), originalBytes.begin(), originalBytes.end());
      break;
    }
    default:
      if (!applyContentFault(transmission.bytes, fault, varID)) appliedFault = FAULT_NONE;
      break;
  }

  return (appliedFault);
}

/**
 * @brief  Apply a content fault: decode the packet, change it, and re-encode it with a
 *         valid CRC.
 *
 * @param  bytes One COBS frame ending in Atams::EOL_BYTE. Replaced with the changed frame.
 * @param  varID Set to the var the added datagram names, if the fault adds one.
 *
 * @return false, with bytes and varID unchanged, if the bytes are not one valid packet
 *         the fault applies to, the fault cannot be built from contentFaultInfo_, or the
 *         changed packet is longer than its packet limit.
 *
 * @note   Caller must hold stateMutex_.
 */
bool Router::applyContentFault(std::vector<uint8_t> &bytes, const Fault_t fault, uint16_t &varID) const
{
  std::vector<uint8_t> packet;
  uint16_t             addedVarID {varID};

  if (!decodeFrame(bytes, packet)) return (false); /* Early Return */

  const uint8_t messageType {packet[Atams::HEADER_INDEX_MSG_TYPE]};
  const uint8_t nodeID      {packet[Atams::HEADER_INDEX_NODE_ID]};

  if (!isFaultApplicable(fault, messageType)) return (false); /* Early Return */

  if (!changeContent(packet, fault, addedVarID)) return (false); /* Early Return */

  if (packet.size() > getPacketLimit(messageType, nodeID)) return (false); /* Early Return */

  if (!encodeFrame(packet, bytes)) return (false); /* Early Return */

  varID = addedVarID;

  return (true);
}

/**
 * @brief  Make a content fault's change to a decoded packet. See Fault_t for each change.
 *
 * @param  packet The decoded packet, header included. Must hold at least a packet header,
 *                and be a message type the fault applies to.
 * @param  varID  Set to the var the added datagram names, if the fault adds one.
 *
 * @return false if the fault cannot be built from contentFaultInfo_ for this packet.
 */
bool Router::changeContent(std::vector<uint8_t> &packet, const Fault_t fault, uint16_t &varID) const
{
  const uint8_t  messageType   {packet[Atams::HEADER_INDEX_MSG_TYPE]};
  const bool     request       {(messageType == Atams::MESSAGE_REQUEST) || (messageType == Atams::MESSAGE_REQUEST_SYNCED)};
  const uint16_t invalidVarID  {static_cast<uint16_t>(contentFaultInfo_.vars.size())};
  const uint16_t readOnlyVarID {findReadOnlyVar()};
  bool           changed       {true};

  switch (fault)
  {
    case FAULT_STRAY_BYTE:
      packet.push_back(STRAY_BYTE_VALUE);
      break;

    case FAULT_BAD_VAR_ID:
      appendDatagramHeader(packet, request ? Atams::ACCESS_READ : Atams::RESPONSE_ACK_WRITE, invalidVarID);
      varID = invalidVarID;
      break;

    case FAULT_BAD_ACCESS:
      changed = (readOnlyVarID != ROUTER_VAR_ID_NONE);

      if (changed)
      {
        appendDatagramHeader(packet, request ? Atams::ACCESS_WRITE : Atams::RESPONSE_ACK_WRITE, readOnlyVarID);

        if (request) packet.resize(packet.size() + contentFaultInfo_.vars[readOnlyVarID].length, 0U);

        varID = readOnlyVarID;
      }
      break;

    case FAULT_BAD_COMMAND:
      changed = (readOnlyVarID != ROUTER_VAR_ID_NONE);

      if (changed)
      {
        appendDatagramHeader(packet, UNUSED_DATAGRAM_COMMAND, readOnlyVarID);
        varID = readOnlyVarID;
      }
      break;

    case FAULT_RESPONSE_TOO_LONG:
      changed = replaceWithReadsUntilResponseTooLong(packet, getNodePacketLimit(packet[Atams::HEADER_INDEX_NODE_ID]), varID);
      break;

    case FAULT_BAD_ERROR_CODE:
      changed = (packet.size() == Atams::ABORT_PACKET_SIZE);

      if (changed) packet[Atams::ABORT_INDEX_ERROR] = Atams::NUMBER_OF_ATAMS_ERRORS;
      break;

    case FAULT_SYNC_NODE_ID:
      packet[Atams::HEADER_INDEX_NODE_ID] = SYNC_FAULT_NODE_ID;
      break;

    default:
      changed = false;
      break;
  }

  return (changed);
}

/**
 * @brief  Replace a request's datagrams with reads of the longest readable var, just
 *         enough that the Node's response would be longer than packetLimit.
 *
 * @param  packet      The decoded request, header included.
 * @param  packetLimit The Node's own packet limit, which its response buffer is sized to.
 *                     A response within it but over the Hub's limit would be sent and
 *                     lost, not aborted.
 * @param  varID       Set to the var the reads name.
 *
 * @return false, with packet and varID unchanged, if no var is readable or packetLimit
 *         is 0.
 */
bool Router::replaceWithReadsUntilResponseTooLong(std::vector<uint8_t> &packet, const uint16_t packetLimit, uint16_t &varID) const
{
  const uint16_t readVarID {findLongestReadableVar()};

  if ((readVarID == ROUTER_VAR_ID_NONE) || (packetLimit == 0U)) return (false); /* Early Return */

  const uint16_t readResponseLength {static_cast<uint16_t>(Atams::DATAGRAM_SIZE_HEADER + contentFaultInfo_.vars[readVarID].length)};
  uint16_t       responseLength     {Atams::PACKET_HEADER_SIZE};

  packet.resize(Atams::PACKET_HEADER_SIZE);

  while (responseLength <= packetLimit)
  {
    appendDatagramHeader(packet, Atams::ACCESS_READ, readVarID);
    responseLength = static_cast<uint16_t>(responseLength + readResponseLength);
  }

  varID = readVarID;

  return (true);
}

/**
 * @brief  The longest a packet can be, before framing, for every device it is meant for
 *         to receive it.
 *
 * @return The smaller of the Hub's limit and the Node's limit for a packet to or from
 *         one Node, or the smallest limit of the Hub and every Node for a SYNC. 0 if
 *         contentFaultInfo_ has no limit for the Node, or no Node limits for a SYNC.
 */
uint16_t Router::getPacketLimit(const uint8_t messageType, const uint8_t nodeID) const
{
  uint16_t packetLimit {contentFaultInfo_.hubPacketLimit};
  bool     nodeFound   {false};

  for (const NodePacketLimit_t &nodePacketLimit : contentFaultInfo_.nodePacketLimits)
  {
    if ((messageType == Atams::MESSAGE_SYNC) || (nodePacketLimit.nodeID == nodeID))
    {
      packetLimit = std::min(packetLimit, nodePacketLimit.packetLimit);
      nodeFound   = true;
    }
  }

  return (nodeFound ? packetLimit : 0U);
}

/**
 * @return The Node's own packet limit from contentFaultInfo_, or 0 if it has none.
 */
uint16_t Router::getNodePacketLimit(const uint8_t nodeID) const
{
  uint16_t packetLimit {0U};

  for (const NodePacketLimit_t &nodePacketLimit : contentFaultInfo_.nodePacketLimits)
  {
    if (nodePacketLimit.nodeID == nodeID) packetLimit = nodePacketLimit.packetLimit;
  }

  return (packetLimit);
}

/**
 * @return The lowest var ID with read-only external access, or ROUTER_VAR_ID_NONE.
 */
uint16_t Router::findReadOnlyVar(void) const
{
  for (uint16_t varID {0U}; varID < contentFaultInfo_.vars.size(); varID++)
  {
    if (contentFaultInfo_.vars[varID].externalAccess == Atams::ACCESS_READ) return (varID); /* Early Return */
  }

  return (ROUTER_VAR_ID_NONE);
}

/**
 * @return The lowest var ID of the longest var with read access, or ROUTER_VAR_ID_NONE.
 */
uint16_t Router::findLongestReadableVar(void) const
{
  uint16_t longestVarID {ROUTER_VAR_ID_NONE};
  uint8_t  longestLength {0U};

  for (uint16_t varID {0U}; varID < contentFaultInfo_.vars.size(); varID++)
  {
    const ContentFaultVar_t &var {contentFaultInfo_.vars[varID]};

    if ((var.externalAccess >= Atams::ACCESS_READ) && (var.length > longestLength))
    {
      longestVarID  = varID;
      longestLength = var.length;
    }
  }

  return (longestVarID);
}

void Router::appendDatagramHeader(std::vector<uint8_t> &packet, const uint8_t command, const uint16_t varID)
{
  Atams::DatagramHeader_t datagramHeader;
  uint8_t                 headerBytes[Atams::DATAGRAM_SIZE_HEADER] {};

  datagramHeader.command = command;
  datagramHeader.varID   = static_cast<Atams::VarID_t>(varID);

  Atams::datagramHeaderToBuffer(datagramHeader, headerBytes);

  packet.insert(packet.end(), std::begin(headerBytes), std::end(headerBytes));
}

/**
 * @brief  Flip one bit of the packet CRC, then re-frame the packet, so receivers decode
 *         it and fail the CRC check.
 *
 * @param  bytes One COBS frame ending in Atams::EOL_BYTE. Replaced with the corrupted
 *               frame.
 *
 * @return false, with the bytes unchanged, if they are not one frame holding at least
 *         a packet header.
 */
bool Router::corruptCRC(std::vector<uint8_t> &bytes)
{
  const uint16_t length {static_cast<uint16_t>(bytes.size())};

  if ((length == 0U) || (bytes.back() != Atams::EOL_BYTE)) 
  {
    return (false); /* Early Return */
  }

  std::vector<uint8_t> decoded(length);

  const Atams::COBS::Result_t decodeResult {Atams::COBS::decode(bytes.data(), length, decoded.data(), length)};

  /* Decode also fails if there is an EOL before the end, so more than one frame */
  if ((decodeResult.status       != Atams::COBS::ERROR_NONE  ) || 
      (decodeResult.outputLength <  Atams::PACKET_HEADER_SIZE) ) 
  {
    return (false); /* Early Return */
  }

  decoded[Atams::HEADER_INDEX_CRC] ^= CRC_CORRUPTION_MASK;

  /* COBS adds one byte per full block plus the overhead byte and the EOL */
  std::vector<uint8_t> encoded(decodeResult.outputLength + (decodeResult.outputLength / COBS_BLOCK_LENGTH) + COBS_FRAMING_BYTES);

  const Atams::COBS::Result_t encodeResult {Atams::COBS::encode(decoded.data(), 
                                                                decodeResult.outputLength, 
                                                                encoded.data(), 
                                                                static_cast<uint16_t>(encoded.size()))};

  if (encodeResult.status != Atams::COBS::ERROR_NONE) 
  {
    return (false); /* Early Return */
  }
  
  encoded.resize(encodeResult.outputLength);
  bytes = std::move(encoded);

  return (true);
}

/**
 * @brief  Reduce the packet's sync count by SYNC_COUNT_FAULT_OFFSET, then recalculate
 *         its CRC and re-frame it, so receivers accept the packet and see only the
 *         previous cycle's count.
 *
 * @param  bytes One COBS frame ending in Atams::EOL_BYTE. Replaced with the changed
 *               frame.
 *
 * @return false, with the bytes unchanged, if they are not one valid packet.
 */
bool Router::reduceSyncCount(std::vector<uint8_t> &bytes)
{
  std::vector<uint8_t> packet;

  if (!decodeFrame(bytes, packet)) return (false); /* Early Return */

  packet[Atams::HEADER_INDEX_SYNC] = static_cast<uint8_t>(packet[Atams::HEADER_INDEX_SYNC] - SYNC_COUNT_FAULT_OFFSET);

  return (encodeFrame(packet, bytes));
}

/**
 * @brief  Set the frame's first COBS code byte to the frame's length, so its block runs
 *         past the EOL and the frame fails COBS decode. A valid frame's first code always
 *         ends its block before the EOL, so the byte always changes.
 *
 * @param  bytes One COBS frame ending in Atams::EOL_BYTE. Changed in place.
 *
 * @return false, with the bytes unchanged, if they are not one valid packet, or the frame
 *         is longer than the largest COBS code.
 */
bool Router::corruptCOBS(std::vector<uint8_t> &bytes)
{
  std::vector<uint8_t> packet;

  if (!decodeFrame(bytes, packet))         return (false); /* Early Return */
  if (bytes.size() > COBS_MAX_CODE_VALUE)  return (false); /* Early Return */

  bytes.front() = static_cast<uint8_t>(bytes.size());

  return (true);
}

/**
 * @brief  Cut the packet to one byte shorter than a packet header and re-frame it with
 *         valid COBS, so receivers decode it but reject it as too short to hold a header.
 *
 * @param  bytes One COBS frame ending in Atams::EOL_BYTE. Replaced with the cut frame.
 *
 * @return false, with the bytes unchanged, if they are not one valid packet.
 */
bool Router::cutBelowHeaderLength(std::vector<uint8_t> &bytes)
{
  std::vector<uint8_t> packet;

  if (!decodeFrame(bytes, packet)) return (false); /* Early Return */

  packet.resize(Atams::PACKET_HEADER_SIZE - 1U);

  const uint16_t       packetLength {static_cast<uint16_t>(packet.size())};
  std::vector<uint8_t> encoded(packetLength + COBS_FRAMING_BYTES);

  const Atams::COBS::Result_t encodeResult {Atams::COBS::encode(packet.data(),
                                                                packetLength,
                                                                encoded.data(),
                                                                static_cast<uint16_t>(encoded.size()))};

  if (encodeResult.status != Atams::COBS::ERROR_NONE) return (false); /* Early Return */

  encoded.resize(encodeResult.outputLength);
  bytes = std::move(encoded);

  return (true);
}

/**
 * @brief  Decode one frame and check its CRC.
 *
 * @param  bytes  One COBS frame ending in Atams::EOL_BYTE.
 * @param  packet Set to the decoded packet, header included.
 *
 * @return false if the bytes are not one valid packet holding at least a packet header.
 */
bool Router::decodeFrame(const std::vector<uint8_t> &bytes, std::vector<uint8_t> &packet)
{
  const uint16_t length       {static_cast<uint16_t>(bytes.size())};
  uint16_t       packetLength {0U};

  packet.assign(length, 0U);

  if (Atams::decodeBusPacket(bytes.data(), length, packet.data(), length, packetLength) != Atams::ERROR_NONE)
  {
    return (false); /* Early Return */
  }

  packet.resize(packetLength);

  return (packetLength >= Atams::PACKET_HEADER_SIZE);
}

/**
 * @brief  Calculate a packet's CRC and frame it.
 *
 * @param  packet The packet, header included. Its CRC field is filled in.
 * @param  bytes  Replaced with the frame, ending in Atams::EOL_BYTE.
 *
 * @return false, with bytes unchanged, if the packet could not be encoded.
 */
bool Router::encodeFrame(std::vector<uint8_t> &packet, std::vector<uint8_t> &bytes)
{
  const uint16_t packetLength {static_cast<uint16_t>(packet.size())};

  /* COBS adds one byte per full block plus the overhead byte and the EOL */
  std::vector<uint8_t> encoded(packetLength + (packetLength / COBS_BLOCK_LENGTH) + COBS_FRAMING_BYTES);
  uint16_t             encodedLength {0U};

  if (Atams::encodeBusPacket(packet.data(), packetLength, encoded.data(), static_cast<uint16_t>(encoded.size()), encodedLength) != Atams::ERROR_NONE)
  {
    return (false); /* Early Return */
  }

  encoded.resize(encodedLength);
  bytes = std::move(encoded);

  return (true);
}

/**
 * @brief  Split a transmission into COBS frames and read each packet header.
 */
std::vector<PacketInfo_t> Router::decodePackets(const std::vector<uint8_t> &bytes)
{
  const uint16_t            length {static_cast<uint16_t>(bytes.size())};
  std::vector<PacketInfo_t> packets;
  std::vector<uint8_t>      decoded(length);
  uint16_t                  frameStart {0U};

  for (uint16_t index = 0U; index < length; index++)
  {
    if (bytes[index] != Atams::EOL_BYTE) continue;

    const uint16_t              frameLength {static_cast<uint16_t>(index + 1U - frameStart)};
    const Atams::COBS::Result_t result      {Atams::COBS::decode(&bytes[frameStart], frameLength, decoded.data(), length)};

    PacketInfo_t packet;

    if ((result.status == Atams::COBS::ERROR_NONE) && (result.outputLength >= Atams::PACKET_HEADER_SIZE))
    {
      packet.decoded       = true;
      packet.messageType   = decoded[Atams::HEADER_INDEX_MSG_TYPE];
      packet.syncCount     = decoded[Atams::HEADER_INDEX_SYNC];
      packet.nodeID        = decoded[Atams::HEADER_INDEX_NODE_ID];
      packet.payloadLength = static_cast<uint16_t>(result.outputLength - Atams::PACKET_HEADER_SIZE);
    }

    packets.push_back(packet);

    frameStart = static_cast<uint16_t>(index + 1U);
  }

  /* Trailing bytes with no frame terminator */
  if (frameStart < length) packets.push_back(PacketInfo_t{});

  return (packets);
}

} /* End Namespace - AtamsTestHarness */

/**
  * @}End of File
  */
