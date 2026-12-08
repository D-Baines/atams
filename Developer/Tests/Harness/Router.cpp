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
#include <chrono>
#include <utility>

#include "TestUtilities.hpp"
#include "Shared/AtamsTypedefs.hpp"
#include "Shared/Utilities/COBS.hpp"
#include "Shared/Utilities/AtamsUtilities.hpp"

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

/* Fault chance is a percentage */
static constexpr uint32_t PERCENT_RANGE {100U};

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

/* Traffic log suffix for each fault */
static const char * const s_faultNames[NUMBER_OF_FAULTS] =
{
  /* [FAULT_NONE       ] = */ "",
  /* [FAULT_DROP       ] = */ "  (fault: dropped)",
  /* [FAULT_CORRUPT_CRC] = */ "  (fault: corrupt CRC)",
  /* [FAULT_SYNC_COUNT ] = */ "  (fault: previous sync count)",
};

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
 * @return true for FAULT_DROP, FAULT_CORRUPT_CRC and FAULT_SYNC_COUNT on any packet.
 *         false for FAULT_NONE and values outside Fault_t.
 */
bool isFaultApplicable(const Fault_t fault, const uint8_t messageType)
{
  bool applicable {false};

  static_cast<void>(messageType);

  switch (fault)
  {
    case FAULT_DROP:        /* Fall-through */
    case FAULT_CORRUPT_CRC: /* Fall-through */
    case FAULT_SYNC_COUNT:
      applicable = true;
      break;
    default:
      /* Do Nothing */
      break;
  }

  return (applicable);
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

    /* Decoded before the fault, which may change the bytes, to pick a fault that applies to the packet */
    entry.fault           = applyFault(transmission, pickRandomFault(decodePackets(transmission.bytes)));
    entry.sequence        = transmission.sequence;
    entry.senderConnected = transmission.senderConnected;
    entry.bytes           = transmission.bytes;
    entry.packets         = decodePackets(entry.bytes);

    if (entry.fault != FAULT_NONE)
    {
      InjectedFault_t injectedFault;

      injectedFault.fault = entry.fault;

      /* Atams sends one packet per transmission */
      if (!entry.packets.empty() && entry.packets.front().decoded)
      {
        injectedFault.messageType = entry.packets.front().messageType;
        injectedFault.nodeID      = entry.packets.front().nodeID;
      }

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
 * @brief Print the most recent traffic log entries to stdout, oldest first, one line
 *        per packet followed by the raw bytes.
 *
 * @param lastEntries Number of entries to print. Clamped to the log size.
 */
void Router::printTrafficLog(const uint16_t lastEntries) const
{
  std::lock_guard<std::mutex> lock(stateMutex_);

  const uint16_t logSize    {static_cast<uint16_t>(trafficLog_.size())};
  const uint16_t firstEntry {(logSize > lastEntries) ? static_cast<uint16_t>(logSize - lastEntries) : static_cast<uint16_t>(0U)};

  for (uint16_t entryIndex = firstEntry; entryIndex < logSize; entryIndex++)
  {
    const TrafficLogEntry &entry {trafficLog_[entryIndex]};

    printf("#%-6u %8u ms  %-10s %3u bytes%s%s%s\n",
           static_cast<unsigned>(entry.sequence),
           static_cast<unsigned>(entry.timeMs),
           devices_[entry.sender].name,
           static_cast<unsigned>(entry.bytes.size()),
           entry.senderConnected ? "" : "  (sender disconnected)",
           entry.cancelled       ? "  (cancelled)"          : "",
           s_faultNames[(entry.fault < NUMBER_OF_FAULTS) ? entry.fault : FAULT_NONE]);

    for (const PacketInfo_t &packet : entry.packets)
    {
      if (!packet.decoded)
      {
        printf("    undecoded frame\n");

        continue;
      }

      const char *typeName {(packet.messageType < Atams::NUMBER_OF_MESSAGE_TYPES) ? s_messageTypeNames[packet.messageType] : "INVALID"};

      printf("    %-21s node %3u  sync %3u  payload %3u\n",
             typeName,
             static_cast<unsigned>(packet.nodeID),
             static_cast<unsigned>(packet.syncCount),
             static_cast<unsigned>(packet.payloadLength));
    }

    printf("   ");

    for (const uint8_t byte : entry.bytes) printf(" %02X", static_cast<unsigned>(byte));

    printf("\n");
  }

  static_cast<void>(fflush(stdout));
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
 * @brief  While fault injection is enabled, pick no fault, or with a faultChancePercent_
 *         chance, one random fault from those that apply to the transmission's packet.
 *
 * @param  packets The transmission's packets, as decodePackets() reads them. Atams sends
 *                 one packet per transmission, so only the first is used.
 *
 * @note   Uses the raw std::mt19937 output, as getRandomChunkLength() does. Caller must
 *         hold stateMutex_.
 */
Fault_t Router::pickRandomFault(const std::vector<PacketInfo_t> &packets)
{
  if (!faultInjectionEnabled_) return (FAULT_NONE); /* Early Return */

  if ((faultRandom_() % PERCENT_RANGE) >= faultChancePercent_) return (FAULT_NONE); /* Early Return */

  const uint8_t messageType {(!packets.empty() && packets.front().decoded) ? packets.front().messageType
                                                                           : static_cast<uint8_t>(Atams::MESSAGE_UNKNOWN)};

  Fault_t  applicableFaults[NUMBER_OF_FAULTS] {};
  uint32_t applicableFaultCount {0U};

  for (uint8_t faultValue {FAULT_NONE + 1U}; faultValue < NUMBER_OF_FAULTS; faultValue++)
  {
    const Fault_t fault {static_cast<Fault_t>(faultValue)};

    if (isFaultApplicable(fault, messageType)) applicableFaults[applicableFaultCount++] = fault;
  }

  /* FAULT_DROP applies to every packet, so the list is never empty */
  return (applicableFaults[faultRandom_() % applicableFaultCount]);
}

/**
 * @brief  Apply a fault to a transmission.
 *
 * @return The fault applied. FAULT_NONE if it could not be applied to these bytes.
 *
 * @note   Caller must hold stateMutex_.
 */
Fault_t Router::applyFault(Transmission &transmission, const Fault_t fault)
{
  if (fault >= NUMBER_OF_FAULTS) return (FAULT_NONE); /* Early Return */

  Fault_t appliedFault {fault};

  switch (fault)
  {
    case FAULT_DROP:
      transmission.dropped = true;
      break;
    case FAULT_CORRUPT_CRC:
      if (!corruptCRC(transmission.bytes)) appliedFault = FAULT_NONE;
      break;
    case FAULT_SYNC_COUNT:
      if (!reduceSyncCount(transmission.bytes)) appliedFault = FAULT_NONE;
      break;
    default:
      /* Do Nothing */
      break;
  }

  return (appliedFault);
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
  const uint16_t       length        {static_cast<uint16_t>(bytes.size())};
  std::vector<uint8_t> decoded(length);
  uint16_t             decodedLength {0U};

  if (Atams::decodeBusPacket(bytes.data(), length, decoded.data(), length, decodedLength) != Atams::ERROR_NONE)
  {
    return (false); /* Early Return */
  }

  decoded[Atams::HEADER_INDEX_SYNC] = static_cast<uint8_t>(decoded[Atams::HEADER_INDEX_SYNC] - SYNC_COUNT_FAULT_OFFSET);

  /* COBS adds one byte per full block plus the overhead byte and the EOL */
  std::vector<uint8_t> encoded(decodedLength + (decodedLength / COBS_BLOCK_LENGTH) + COBS_FRAMING_BYTES);
  uint16_t             encodedLength {0U};

  if (Atams::encodeBusPacket(decoded.data(), decodedLength, encoded.data(), static_cast<uint16_t>(encoded.size()), encodedLength) != Atams::ERROR_NONE)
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
