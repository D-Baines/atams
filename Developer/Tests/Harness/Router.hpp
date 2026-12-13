/**
  ******************************************************************************
  * @file    Router.hpp
  *
  * @author  D. Baines
  *
  * @brief   Simulated shared bus connecting the harness Hub and Node Platforms.
  *
  * @details Every device on the router hears every transmission, including its own
  *          (echo), as on a real shared bus. Delivery is
  *          queued: transmit() only records the bytes, and update() puts them on the
  *          bus, delivering them to the receivers, then reports transmit completion to
  *          the sender, as an interrupt or DMA driven peripheral would.
  *
  *          Each device's events go to the RouterCallbackHandler object registered
  *          for it with setCallbackHandler(), normally the harness Platform object
  *          for that device.
  *
  *          Optional seeded chunking makes sending take time, as on a real bus: each
  *          update() puts the next random-length piece of the oldest transmission on
  *          the bus, every receiver gets that same piece, and the sender's transmit
  *          completion comes after the last piece. Later transmissions wait until the
  *          bus is free. Receivers see packets arrive in pieces, and
  *          cancelTransmissions() can stop a transmission part way, as a reset would.
  *          The router never reassembles packets.
  *
  *          Optional fault injection: once enabled with setFaultInjection(), each
  *          transmission has the given percentage chance of one random fault from
  *          Fault_t. The faults come from a generator with a fixed seed, so a run with
  *          the same traffic gets the same faults. The traffic log records each
  *          transmission's fault, so a test knows which error to expect. A fault is
  *          only picked for a packet whose message type it applies to, as
  *          isFaultApplicable() decides. FAULT_SYNC_COUNT gives a packet the previous
  *          cycle's sync count, so it looks like a packet that arrived a cycle late.
  *          Content faults change what a packet holds and keep its CRC valid, so the
  *          receiver's own checks must catch them; they need setContentFaultInfo().
  *          getInjectedFaults() lists the faults injected since clearInjectedFaults(),
  *          so a test can clear before an update cycle and read after it. A fault is
  *          listed when the packet is transmitted.
  *
  *          Every transmission is kept in a capped traffic log. Packet headers are
  *          decoded where possible for display only; decoding never affects delivery.
  *
  *          Uses only harness types in its interface, so it can be shared by Node
  *          library copies built under a different namespace.
  *
  *          Thread safe. Once setCallbackHandler(), setReceiving() or setConnected()
  *          returns, no delivery collected before the call is still running or
  *          waiting to run, as a peripheral's interrupt would be disabled on real
  *          hardware. Handlers may call transmit() from their callbacks, but must not
  *          call those three functions, which wait for the callbacks to finish.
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
#include <array>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <random>
#include <vector>

#include "RouterCallbackHandler.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTestHarness {

/*************************************************************************************/
/* PUBLIC TYPEDEFS                                                                   */
/*************************************************************************************/

/** @brief Identifies a device added to a Router */
typedef uint8_t DeviceID_t;

/** @brief InjectedFault_t var ID for a fault that names no var. Not a valid Atams var ID */
constexpr uint16_t ROUTER_VAR_ID_NONE {0xFFFFU};

/** @brief Faults the router can inject into a transmission */
enum Fault_t: uint8_t
{
  FAULT_NONE         = 0U,
  FAULT_DROP         = 1U, /* Reaches no one, but the sender's transmission still completes */
  FAULT_CORRUPT_CRC  = 2U, /* One bit of the packet CRC flipped, framing left valid */
  FAULT_SYNC_COUNT   = 3U, /* Sync count reduced by one, as a packet from the previous cycle would have, with a valid CRC */
  FAULT_CORRUPT_COBS = 4U, /* First COBS code byte set to point past the frame's end, so the frame fails COBS decode */
  FAULT_TOO_SHORT    = 5U, /* Packet cut to one byte shorter than a packet header, in a valid COBS frame */

  /* Content faults: the packet is changed and re-encoded with a valid CRC. Only picked once setContentFaultInfo() is given vars */
  FAULT_STRAY_BYTE         = 6U,  /* One byte appended */
  FAULT_BAD_VAR_ID         = 7U,  /* Request: read of the first var ID past the map appended. Response: write ack of it appended */
  FAULT_BAD_ACCESS         = 8U,  /* Request: write to a read-only var appended. Response: write ack of a read-only var appended */
  FAULT_BAD_COMMAND        = 9U,  /* A datagram for a read-only var with a command no access or access response uses appended */
  FAULT_RESPONSE_TOO_LONG  = 10U, /* Datagrams replaced with reads, just enough that the response would not fit the Node's own packet limit */
  FAULT_BAD_ERROR_CODE     = 11U, /* Abort response error set to the first value past the Atams errors */
  FAULT_SYNC_NODE_ID       = 12U, /* SYNC Node ID changed from NODE_ID_NULL */
  NUMBER_OF_FAULTS
};

/** @brief The length and access of one Memory Map var, for building content faults */
struct ContentFaultVar_t
{
  uint8_t length         {0U}; /* Bytes */
  uint8_t externalAccess {0U}; /* Atams::Access_t value */
};

/** @brief The packet limit between the Hub and one Node */
struct NodePacketLimit_t
{
  uint8_t  nodeID      {0U};
  uint16_t packetLimit {0U}; /* The Node's MAX_BUS_PACKET_SIZE_PRE_FRAMING */
};

/** @brief What the router needs to know to build content faults */
struct ContentFaultInfo
{
  std::vector<ContentFaultVar_t> vars;                 /* Indexed by var ID; the Hub and every Node share the map */
  uint16_t                       hubPacketLimit {0U};  /* The Hub's MAX_BUS_PACKET_SIZE_PRE_FRAMING */
  std::vector<NodePacketLimit_t> nodePacketLimits;
};

/** @brief Header fields of one packet found in a logged transmission */
struct PacketInfo_t
{
  bool     decoded       {false}; /* false if the frame failed COBS decode or is shorter than a packet header */
  uint8_t  messageType   {0U};
  uint8_t  syncCount     {0U};
  uint8_t  nodeID        {0U};
  uint16_t payloadLength {0U};
};

/** @brief A fault the router injected, and the packet it was injected into */
struct InjectedFault_t
{
  Fault_t  fault       {FAULT_NONE};
  uint8_t  messageType {0U};                 /* Atams::MESSAGE_UNKNOWN if the packet header could not be read */
  uint8_t  nodeID      {0U};
  uint16_t varID       {ROUTER_VAR_ID_NONE}; /* The var a content fault's added datagram names */
};

/** @brief One transmission in the traffic log */
struct TrafficLogEntry
{
  uint32_t                  sequence        {0U};    /* Counts every transmission since the router was constructed */
  uint32_t                  timeMs          {0U};    /* AtamsTestHarness::getMillis() when transmit() was called */
  DeviceID_t                sender          {0U};
  bool                      senderConnected {false}; /* false if the transmission was sent while disconnected and reached no one */
  bool                      cancelled       {false}; /* true if cancelTransmissions() dropped it before all of it was on the bus */
  Fault_t                   fault           {FAULT_NONE};
  std::vector<uint8_t>      bytes;                   /* As put on the bus, after any fault (as sent for FAULT_DROP) */
  std::vector<PacketInfo_t> packets;                 /* One entry per frame; bytes after the last terminator form a final undecoded entry */
};

/*************************************************************************************/
/* PUBLIC CONSTANTS                                                                  */
/*************************************************************************************/

constexpr uint8_t  ROUTER_MAX_DEVICES           {16U};
constexpr uint8_t  ROUTER_DEVICE_ID_NONE        {0xFFU};
constexpr uint16_t ROUTER_TRAFFIC_LOG_CAPACITY  {1000U};

/*************************************************************************************/
/* PUBLIC FUNCTION DECLARATIONS                                                      */
/*************************************************************************************/

bool isFaultApplicable(const Fault_t fault, const uint8_t messageType);

bool isContentFault(const Fault_t fault);

const char * getFaultName(const Fault_t fault);

/*************************************************************************************/
/* CLASS DEFINITIONS                                                                 */
/*************************************************************************************/

/**
 * @brief Simulated shared bus. See the file description for the delivery rules.
 */
class Router
{
  public:

  /*-- Public Function Declarations -------------------------------------------------*/

  /* Default Constructor - no devices, chunking and fault injection off */
  Router(void) = default;

  /* Default Destructor */
  ~Router(void) = default;

  /* Copy Constructor */
  Router(const Router &other) = delete;

  /* Copy Assignment Operator */
  Router & operator=(const Router &other) = delete;

  /* Move Constructor */
  Router(Router &&other) = delete;

  /* Move Assignment Operator */
  Router & operator=(Router &&other) = delete;

  DeviceID_t addDevice(const char *name);

  bool setCallbackHandler(const DeviceID_t device, RouterCallbackHandler *handlerPtr);

  bool setReceiving(const DeviceID_t device, const bool receiving);

  bool setConnected(const DeviceID_t device, const bool connected);

  bool isConnected(const DeviceID_t device) const;

  bool setChunking(const bool enabled, const uint32_t seed, const uint16_t maxChunkLength);

  bool setFaultInjection(const bool enabled, const uint8_t faultChancePercent);

  bool setContentFaultInfo(const ContentFaultInfo &info);

  void clearInjectedFaults(void);

  std::vector<InjectedFault_t> getInjectedFaults(void) const;

  bool transmit(const DeviceID_t sender, const uint8_t *bytesPtr, const uint16_t length);

  bool cancelTransmissions(const DeviceID_t sender);

  void update(void);

  bool waitForTraffic(const uint32_t timeoutMs);

  std::vector<TrafficLogEntry> getTrafficLog(void) const;

  void printTrafficLog(const uint16_t lastEntries) const;

  private:

  /*-- Private Typedefs -------------------------------------------------------------*/

  struct Device
  {
    const char            *name       {nullptr};
    bool                   connected  {true};
    bool                   receiving  {false};
    RouterCallbackHandler *handlerPtr {nullptr};
  };

  struct Transmission
  {
    uint32_t             sequence        {0U};    /* Matches its traffic log entry */
    DeviceID_t           sender          {0U};
    bool                 senderConnected {false};
    bool                 dropped         {false}; /* FAULT_DROP: reaches no one, still completes */
    std::vector<uint8_t> bytes;
    uint16_t             sentLength      {0U};    /* Bytes already put on the bus */
  };

  struct Delivery
  {
    RouterCallbackHandler *handlerPtr {nullptr};
    std::vector<uint8_t>   bytes;
  };

  /*-- Private Function Declarations ------------------------------------------------*/

  bool isValidDevice(const DeviceID_t device) const;

  bool isReceiver(const Device &device) const;

  bool hasPendingTraffic(void) const;

  bool putOnBus(Transmission &transmission, const uint16_t maxLength, std::vector<Delivery> &deliveries);

  void markCancelledInLog(const uint32_t sequence);

  void cancelSenderTransmissions(std::deque<Transmission> &transmissions, const DeviceID_t sender);

  uint16_t getRandomChunkLength(void);

  Fault_t pickRandomFault(const std::vector<PacketInfo_t> &packets);

  Fault_t applyFault(Transmission &transmission, const Fault_t fault, uint16_t &varID);

  bool applyContentFault(std::vector<uint8_t> &bytes, const Fault_t fault, uint16_t &varID) const;

  bool changeContent(std::vector<uint8_t> &packet, const Fault_t fault, uint16_t &varID) const;

  bool replaceWithReadsUntilResponseTooLong(std::vector<uint8_t> &packet, const uint16_t packetLimit, uint16_t &varID) const;

  uint16_t getPacketLimit(const uint8_t messageType, const uint8_t nodeID) const;

  uint16_t getNodePacketLimit(const uint8_t nodeID) const;

  uint16_t findReadOnlyVar(void) const;

  uint16_t findLongestReadableVar(void) const;

  static void appendDatagramHeader(std::vector<uint8_t> &packet, const uint8_t command, const uint16_t varID);

  static bool corruptCRC(std::vector<uint8_t> &bytes);

  static bool reduceSyncCount(std::vector<uint8_t> &bytes);

  static bool corruptCOBS(std::vector<uint8_t> &bytes);

  static bool cutBelowHeaderLength(std::vector<uint8_t> &bytes);

  static bool decodeFrame(const std::vector<uint8_t> &bytes, std::vector<uint8_t> &packet);

  static bool encodeFrame(std::vector<uint8_t> &packet, std::vector<uint8_t> &bytes);

  static std::vector<PacketInfo_t> decodePackets(const std::vector<uint8_t> &bytes);

  /*-- Private Variables ------------------------------------------------------------*/

  std::mutex                                deliveryMutex_;                      /* Held by update() while collecting and calling callbacks; always taken before stateMutex_ */
  mutable std::mutex                        stateMutex_;                         /* Guards all other state; never held while calling callbacks */
  std::condition_variable                   trafficSignal_;
  std::array<Device, ROUTER_MAX_DEVICES>    devices_;
  uint8_t                                   deviceCount_           {0U};
  std::deque<Transmission>                  transmitQueue_;
  bool                                      chunkingEnabled_       {false};
  uint16_t                                  maxChunkLength_        {1U};
  std::mt19937                              random_;                             /* Seeded by setChunking() */
  bool                                      faultInjectionEnabled_ {false};
  uint8_t                                   faultChancePercent_    {0U};         /* Chance of a fault per transmission while enabled */
  uint32_t                                  faultSeed_             {24680U};     /* Fixed, so the same traffic gets the same faults on every run */
  std::mt19937                              faultRandom_           {faultSeed_}; /* Must be declared after faultSeed_ */
  std::vector<InjectedFault_t>              injectedFaults_;                     /* Since the last clearInjectedFaults() */
  ContentFaultInfo                          contentFaultInfo_;                   /* No vars until setContentFaultInfo(), so no content faults */
  std::deque<TrafficLogEntry>               trafficLog_;
  uint32_t                                  nextSequence_          {0U};
};

} /* End Namespace - AtamsTestHarness */


/**
  * @}End of File
  */
