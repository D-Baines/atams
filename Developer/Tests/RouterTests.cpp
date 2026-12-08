/**
  ******************************************************************************
  * @file    RouterTests.cpp
  *
  * @author  D. Baines
  *
  * @brief   Checks of the harness router's delivery rules, run directly against
  *          AtamsTestHarness::Router with no Atams libraries attached. A router bug
  *          would otherwise show up as a library bug in every other test.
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

#include <chrono>
#include <functional>
#include <thread>
#include <vector>

#include "Harness/Assertions.hpp"
#include "Harness/Router.hpp"
#include "Harness/RouterCallbackHandler.hpp"
#include "Harness/StepLoop.hpp"
#include "Harness/TestUtilities.hpp"
#include "Shared/AtamsTypedefs.hpp"
#include "Shared/Utilities/AtamsUtilities.hpp"
#include "Shared/Utilities/COBS.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTests {

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

/* Upper bound on update() calls needed to drain the router in these tests */
static constexpr uint16_t MAX_DRAIN_UPDATES {1000U};

/* Maximum chunk length used when chunking is enabled in these tests */
static constexpr uint16_t CHUNK_MAX_LENGTH {5U};

/* Seed for the router's random chunk lengths, fixed so every run splits the bytes the same way */
static constexpr uint32_t CHUNK_SEED {12345U};

/* Header and payload of the packet sent by testRouterFaults; any valid values work */
static constexpr uint8_t FAULT_TEST_SYNC_COUNT     {7U};
static constexpr uint8_t FAULT_TEST_NODE_ID        {3U};
static constexpr uint8_t FAULT_TEST_PAYLOAD_LENGTH {4U};

/* Fault chance that makes every transmission faulted */
static constexpr uint8_t FAULT_CHANCE_ALWAYS {100U};

/* Over 100%, so refused */
static constexpr uint8_t FAULT_CHANCE_INVALID {101U};

/* Upper bound on transmissions needed for a random fault to have picked every fault type,
 * and the number of requests sent to check no fault that doesn't apply to them is picked */
static constexpr uint16_t MAX_FAULTED_TRANSMISSIONS {100U};

/* COBS adds an overhead byte and an EOL to a packet of under 254 bytes */
static constexpr uint8_t COBS_MAX_OVERHEAD_SHORT_PACKET {2U};

/*************************************************************************************/
/* PRIVATE CLASS DEFINITIONS                                                         */
/*************************************************************************************/

/**
 * @brief Router device that records everything the router gives it.
 */
class RecordingDevice :
public AtamsTestHarness::RouterCallbackHandler
{
  public:

  /*-- Public Function Declarations -------------------------------------------------*/

  /* Default Constructor */
  RecordingDevice(void) = default;

  /* Default Destructor */
  ~RecordingDevice(void) = default;

  /* Copy Constructor */
  RecordingDevice(const RecordingDevice &other) = delete;

  /* Copy Assignment Operator */
  RecordingDevice & operator=(const RecordingDevice &other) = delete;

  /* Move Constructor */
  RecordingDevice(RecordingDevice &&other) = delete;

  /* Move Assignment Operator */
  RecordingDevice & operator=(RecordingDevice &&other) = delete;

  const std::vector<uint8_t> & getReceivedBytes(void) const;

  const std::vector<uint16_t> & getChunkLengths(void) const;

  uint32_t getTransmitCompleteCount(void) const;

  void clear(void);

  private:

  /*-- Private Function Declarations ------------------------------------------------*/

  virtual void onRouterReceive(const uint8_t *bytesPtr, const uint16_t length) override final;

  virtual void onRouterTransmitComplete(void) override final;

  /*-- Private Variables ------------------------------------------------------------*/

  std::vector<uint8_t>  receivedBytes_;              /* All received bytes, in order */
  std::vector<uint16_t> chunkLengths_;               /* Length of each receive callback */
  uint32_t              transmitCompleteCount_ {0U};
};

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

const std::vector<uint8_t> & RecordingDevice::getReceivedBytes(void) const
{
  return (receivedBytes_);
}

const std::vector<uint16_t> & RecordingDevice::getChunkLengths(void) const
{
  return (chunkLengths_);
}

uint32_t RecordingDevice::getTransmitCompleteCount(void) const
{
  return (transmitCompleteCount_);
}

void RecordingDevice::clear(void)
{
  receivedBytes_.clear();
  chunkLengths_.clear();
  transmitCompleteCount_ = 0U;
}

void RecordingDevice::onRouterReceive(const uint8_t *bytesPtr, const uint16_t length)
{
  if (bytesPtr == nullptr) return; /* Early Return */

  receivedBytes_.insert(receivedBytes_.end(), bytesPtr, bytesPtr + length);
  chunkLengths_.push_back(length);
}

void RecordingDevice::onRouterTransmitComplete(void)
{
  transmitCompleteCount_++;
}

/**
 * @brief Add a device to the router with recorder as its callback handler, receiving.
 */
static AtamsTestHarness::DeviceID_t addRecordingDevice(AtamsTestHarness::Router &router, const char *name, RecordingDevice &recorder)
{
  const AtamsTestHarness::DeviceID_t device {router.addDevice(name)};

  HARNESS_REQUIRE(device != AtamsTestHarness::ROUTER_DEVICE_ID_NONE);
  HARNESS_REQUIRE(router.setCallbackHandler(device, &recorder));
  HARNESS_REQUIRE(router.setReceiving(device, true));

  return (device);
}

/**
 * @brief Thread function for testRouterWaitForTraffic: sleep 10 ms, then transmit two
 *        fixed test bytes from sender.
 */
static void transmitTestBytesAfter10Ms(AtamsTestHarness::Router &router, const AtamsTestHarness::DeviceID_t sender)
{
  const uint8_t bytes[] {0x01U, 0x00U};

  std::this_thread::sleep_for(std::chrono::milliseconds(10));
  static_cast<void>(router.transmit(sender, bytes, sizeof(bytes)));
}

/**
 * @brief Call router.update() until nothing is left to deliver.
 */
static void drain(AtamsTestHarness::Router &router)
{
  uint16_t updates {0U};

  while (router.waitForTraffic(0U))
  {
    HARNESS_REQUIRE(updates < MAX_DRAIN_UPDATES);

    router.update();
    updates++;
  }
}

/**
 * @brief Send the transmissions from one device with chunking on, and record what
 *        arrives at two receivers.
 *
 * @note  The first transmission must be longer than CHUNK_MAX_LENGTH.
 */
static void runChunkedTransfer(const uint32_t                           seed,
                               const std::vector<std::vector<uint8_t>> &transmissions,
                               RecordingDevice                         &firstReceiver,
                               RecordingDevice                         &secondReceiver)
{
  AtamsTestHarness::Router router;
  RecordingDevice          sender;

  const AtamsTestHarness::DeviceID_t senderDevice {addRecordingDevice(router, "Sender", sender)};
  static_cast<void>(addRecordingDevice(router, "Receiver1", firstReceiver));
  static_cast<void>(addRecordingDevice(router, "Receiver2", secondReceiver));

  HARNESS_REQUIRE(router.setChunking(true, seed, CHUNK_MAX_LENGTH));

  for (const std::vector<uint8_t> &transmission : transmissions)
  {
    HARNESS_REQUIRE(router.transmit(senderDevice, transmission.data(), static_cast<uint16_t>(transmission.size())));
  }

  router.update();

  /* Check one piece went on the bus, and the first transmission has not completed */
  HARNESS_CHECK_EQ(firstReceiver.getChunkLengths().size(), 1U);
  HARNESS_CHECK_EQ(sender.getTransmitCompleteCount(), 0U);

  drain(router);

  /* Check every transmission completes */
  HARNESS_CHECK_EQ(sender.getTransmitCompleteCount(), static_cast<uint32_t>(transmissions.size()));
}

/**
 * @brief Encode a packet for testRouterFaults to send, with a zero payload so COBS has
 *        zeros to encode.
 */
static std::vector<uint8_t> encodeTestPacket(const Atams::MessageType_t messageType)
{
  /* The CRC is filled in by encodeBusPacket */
  uint8_t testPacket[Atams::PACKET_HEADER_SIZE + FAULT_TEST_PAYLOAD_LENGTH] {};

  testPacket[Atams::HEADER_INDEX_MSG_TYPE] = messageType;
  testPacket[Atams::HEADER_INDEX_SYNC]     = FAULT_TEST_SYNC_COUNT;
  testPacket[Atams::HEADER_INDEX_NODE_ID]  = FAULT_TEST_NODE_ID;

  uint8_t  encodedPacket[sizeof(testPacket) + COBS_MAX_OVERHEAD_SHORT_PACKET] {};
  uint16_t encodedPacketLength {0U};

  HARNESS_REQUIRE_EQ(Atams::encodeBusPacket(testPacket, sizeof(testPacket), encodedPacket, sizeof(encodedPacket), encodedPacketLength),
                     Atams::ERROR_NONE);

  return (std::vector<uint8_t>(encodedPacket, encodedPacket + encodedPacketLength));
}

/**
 * @brief Transmit packetBytes once, deliver them, and check the fault the traffic log
 *        records applies to the packet, and the injected fault list, what the receiver
 *        got and the sender's transmit completion match that fault.
 *
 * @return The fault the router applied.
 */
static AtamsTestHarness::Fault_t transmitAndCheckFault(AtamsTestHarness::Router           &router,
                                                       const AtamsTestHarness::DeviceID_t  sender,
                                                       const std::vector<uint8_t>         &packetBytes,
                                                       RecordingDevice                    &senderRecorder,
                                                       RecordingDevice                    &receiverRecorder)
{
  senderRecorder.clear();
  receiverRecorder.clear();
  router.clearInjectedFaults();

  HARNESS_REQUIRE(router.transmit(sender, packetBytes.data(), static_cast<uint16_t>(packetBytes.size())));
  router.update();

  const AtamsTestHarness::TrafficLogEntry              logEntry       {router.getTrafficLog().back()};
  const std::vector<AtamsTestHarness::InjectedFault_t> injectedFaults {router.getInjectedFaults()};
  const std::vector<uint8_t>                          &receivedBytes  {receiverRecorder.getReceivedBytes()};

  HARNESS_REQUIRE(!logEntry.packets.empty());

  const uint8_t messageType {logEntry.packets.front().messageType};

  /* Check the injected fault list holds the logged fault and the packet it hit */
  if (logEntry.fault == AtamsTestHarness::FAULT_NONE)
  {
    HARNESS_CHECK(injectedFaults.empty());
  }
  else
  {
    HARNESS_CHECK(AtamsTestHarness::isFaultApplicable(logEntry.fault, messageType));
    HARNESS_REQUIRE_EQ(injectedFaults.size(), 1U);
    HARNESS_CHECK_EQ(injectedFaults[0U].fault,       logEntry.fault);
    HARNESS_CHECK_EQ(injectedFaults[0U].messageType, messageType);
    HARNESS_CHECK_EQ(injectedFaults[0U].nodeID,      FAULT_TEST_NODE_ID);
  }

  /* Check the receiver got what the fault describes, and the sender's transmission completes */
  switch (logEntry.fault)
  {
    case AtamsTestHarness::FAULT_NONE:
      HARNESS_CHECK(receivedBytes == packetBytes);
      HARNESS_CHECK_EQ(senderRecorder.getTransmitCompleteCount(), 1U);
      break;
    case AtamsTestHarness::FAULT_DROP:
      HARNESS_CHECK(receivedBytes.empty());
      HARNESS_CHECK(logEntry.bytes == packetBytes);
      HARNESS_CHECK_EQ(senderRecorder.getTransmitCompleteCount(), 1U);
      break;
    case AtamsTestHarness::FAULT_CORRUPT_CRC:
    {
      std::vector<uint8_t> decodedPacket(receivedBytes.size());
      uint16_t             decodedPacketLength {0U};

      HARNESS_CHECK(receivedBytes == logEntry.bytes);
      HARNESS_CHECK_EQ(Atams::decodeBusPacket(receivedBytes.data(),
                                              static_cast<uint16_t>(receivedBytes.size()),
                                              decodedPacket.data(),
                                              static_cast<uint16_t>(decodedPacket.size()),
                                              decodedPacketLength),
                       Atams::ERROR_DECODE_CHECKSUM);
      HARNESS_CHECK_EQ(senderRecorder.getTransmitCompleteCount(), 1U);
      break;
    }
    case AtamsTestHarness::FAULT_SYNC_COUNT:
    {
      std::vector<uint8_t> decodedPacket(receivedBytes.size());
      uint16_t             decodedPacketLength {0U};

      /* Check the packet still decodes, with only the sync count one lower */
      HARNESS_CHECK(receivedBytes == logEntry.bytes);
      HARNESS_REQUIRE_EQ(Atams::decodeBusPacket(receivedBytes.data(),
                                                static_cast<uint16_t>(receivedBytes.size()),
                                                decodedPacket.data(),
                                                static_cast<uint16_t>(decodedPacket.size()),
                                                decodedPacketLength),
                         Atams::ERROR_NONE);
      HARNESS_CHECK_EQ(decodedPacket[Atams::HEADER_INDEX_SYNC],     FAULT_TEST_SYNC_COUNT - 1U);
      HARNESS_CHECK_EQ(decodedPacket[Atams::HEADER_INDEX_MSG_TYPE], messageType);
      HARNESS_CHECK_EQ(decodedPacket[Atams::HEADER_INDEX_NODE_ID],  FAULT_TEST_NODE_ID);
      HARNESS_CHECK_EQ(senderRecorder.getTransmitCompleteCount(), 1U);
      break;
    }
    default:
      HARNESS_FAIL("Fault not covered by transmitAndCheckFault");
      break;
  }

  return (logEntry.fault);
}

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief Every device, the sender included, hears every transmission, only after
 *        update(), and transmit completion fires once per transmission.
 */
void testRouterBroadcast(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;
  RecordingDevice          hubRecorder;
  RecordingDevice          node1Recorder;
  RecordingDevice          node2Recorder;

  const AtamsTestHarness::DeviceID_t hub      {addRecordingDevice(router, "Hub",   hubRecorder)};
  const AtamsTestHarness::DeviceID_t node1    {addRecordingDevice(router, "Node1", node1Recorder)};
  static_cast<void>(addRecordingDevice(router, "Node2", node2Recorder));
  const AtamsTestHarness::DeviceID_t injector {router.addDevice("Injector")}; /* No callback handler */

  HARNESS_REQUIRE(injector != AtamsTestHarness::ROUTER_DEVICE_ID_NONE);

  const std::vector<uint8_t> hubBytes      {0x01U, 0x02U, 0x03U};
  const std::vector<uint8_t> node1Bytes    {0x04U, 0x05U};
  const std::vector<uint8_t> injectorBytes {0x06U, 0x07U};

  /* Nothing moves until update() */
  HARNESS_CHECK(!router.waitForTraffic(0U));
  HARNESS_REQUIRE(router.transmit(hub, hubBytes.data(), static_cast<uint16_t>(hubBytes.size())));
  HARNESS_CHECK(router.waitForTraffic(0U));
  HARNESS_CHECK(node1Recorder.getReceivedBytes().empty());
  HARNESS_CHECK_EQ(hubRecorder.getTransmitCompleteCount(), 0U);

  router.update();

  /* Check update() drained the queue */
  HARNESS_CHECK(!router.waitForTraffic(0U));

  /* Check every device heard the transmission */
  HARNESS_CHECK(hubRecorder.getReceivedBytes()   == hubBytes); /* Echo */
  HARNESS_CHECK(node1Recorder.getReceivedBytes() == hubBytes);
  HARNESS_CHECK(node2Recorder.getReceivedBytes() == hubBytes);

  /* Check delivery arrived in one piece with chunking off */
  HARNESS_CHECK_EQ(node1Recorder.getChunkLengths().size(), 1U);

  /* Check only the sender's transmission completes */
  HARNESS_CHECK_EQ(hubRecorder.getTransmitCompleteCount(),   1U);
  HARNESS_CHECK_EQ(node1Recorder.getTransmitCompleteCount(), 0U);

  /* A second sender */
  HARNESS_REQUIRE(router.transmit(node1, node1Bytes.data(), static_cast<uint16_t>(node1Bytes.size())));
  router.update();

  /* Check every device, the sender included, received it after the earlier bytes */
  HARNESS_CHECK(node1Recorder.getReceivedBytes() == (std::vector<uint8_t>{0x01U, 0x02U, 0x03U, 0x04U, 0x05U}));
  HARNESS_CHECK(node2Recorder.getReceivedBytes() == (std::vector<uint8_t>{0x01U, 0x02U, 0x03U, 0x04U, 0x05U}));
  HARNESS_CHECK(hubRecorder.getReceivedBytes()   == (std::vector<uint8_t>{0x01U, 0x02U, 0x03U, 0x04U, 0x05U}));

  /* Only the sender's transmission completes */
  HARNESS_CHECK_EQ(node1Recorder.getTransmitCompleteCount(), 1U);
  HARNESS_CHECK_EQ(hubRecorder.getTransmitCompleteCount(),   1U); /* Unchanged from its own transmission */
  HARNESS_CHECK_EQ(node2Recorder.getTransmitCompleteCount(), 0U);

  /* A test can inject raw bytes from a device with no handler */
  HARNESS_REQUIRE(router.transmit(injector, injectorBytes.data(), static_cast<uint16_t>(injectorBytes.size())));
  router.update();

  /* Check injected bytes are delivered */
  HARNESS_CHECK(node1Recorder.getReceivedBytes() == (std::vector<uint8_t>{0x01U, 0x02U, 0x03U, 0x04U, 0x05U, 0x06U, 0x07U}));

  /* Invalid arguments */
  HARNESS_CHECK(!router.transmit(hub, nullptr, 1U));
  HARNESS_CHECK(!router.transmit(hub, hubBytes.data(), 0U));
  HARNESS_CHECK(!router.transmit(AtamsTestHarness::ROUTER_DEVICE_ID_NONE, hubBytes.data(), 1U));
  HARNESS_CHECK(!router.setCallbackHandler(AtamsTestHarness::ROUTER_DEVICE_ID_NONE, &hubRecorder));
  HARNESS_CHECK(!router.setReceiving(AtamsTestHarness::ROUTER_DEVICE_ID_NONE, true));
  HARNESS_CHECK(!router.waitForTraffic(0U));
}

/**
 * @brief Chunked sending puts one piece on the bus per update, every receiver gets the
 *        same pieces intact and in order, no piece is longer than the maximum, a
 *        transmission completes only after its last piece, and the same seed gives the
 *        same pieces.
 */
void testRouterChunking(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  const std::vector<std::vector<uint8_t>> transmissions
  {
    {0x10U, 0x11U, 0x12U, 0x13U, 0x14U, 0x15U, 0x16U, 0x17U, 0x18U, 0x19U, 0x1AU, 0x00U},
    {0x20U},
    {0x30U, 0x31U, 0x32U, 0x33U, 0x34U, 0x35U, 0x36U, 0x00U},
  };

  std::vector<uint8_t> expected;

  for (const std::vector<uint8_t> &transmission : transmissions)
  {
    expected.insert(expected.end(), transmission.begin(), transmission.end());
  }

  RecordingDevice firstRunReceiver1;
  RecordingDevice firstRunReceiver2;
  RecordingDevice secondRunReceiver1;
  RecordingDevice secondRunReceiver2;

  runChunkedTransfer(CHUNK_SEED, transmissions, firstRunReceiver1,  firstRunReceiver2);
  runChunkedTransfer(CHUNK_SEED, transmissions, secondRunReceiver1, secondRunReceiver2);

  /* Check bytes arrive intact and in order */
  HARNESS_CHECK(firstRunReceiver1.getReceivedBytes() == expected);

  /* Check every receiver gets the same pieces */
  HARNESS_CHECK(firstRunReceiver2.getReceivedBytes() == expected);
  HARNESS_CHECK(firstRunReceiver2.getChunkLengths()  == firstRunReceiver1.getChunkLengths());

  /* Check transmissions were split into multiple pieces */
  HARNESS_CHECK(firstRunReceiver1.getChunkLengths().size() > transmissions.size());

  /* Check every piece is within the maximum chunk length */
  for (const uint16_t chunkLength : firstRunReceiver1.getChunkLengths())
  {
    HARNESS_CHECK((chunkLength >= 1U) && (chunkLength <= CHUNK_MAX_LENGTH));
  }

  /* Check same seed gives the same pieces */
  HARNESS_CHECK(secondRunReceiver1.getChunkLengths() == firstRunReceiver1.getChunkLengths());
}

/**
 * @brief Disconnected devices neither send nor receive but their transmissions still
 *        complete, and a device disconnected or not receiving misses the pieces put on
 *        the bus meanwhile.
 */
void testRouterConnection(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;
  RecordingDevice          hubRecorder;
  RecordingDevice          node1Recorder;
  RecordingDevice          node2Recorder;

  const AtamsTestHarness::DeviceID_t hub   {addRecordingDevice(router, "Hub",   hubRecorder)};
  const AtamsTestHarness::DeviceID_t node1 {addRecordingDevice(router, "Node1", node1Recorder)};
  static_cast<void>(addRecordingDevice(router, "Node2", node2Recorder));

  const std::vector<uint8_t> bytes {0x01U, 0x02U, 0x03U, 0x04U, 0x05U, 0x06U, 0x07U, 0x08U,
                                    0x09U, 0x0AU, 0x0BU, 0x0CU, 0x0DU, 0x0EU, 0x0FU, 0x00U};

  /* Disconnected receiver */
  HARNESS_CHECK(router.isConnected(node1));
  HARNESS_REQUIRE(router.setConnected(node1, false));
  HARNESS_CHECK(!router.isConnected(node1));
  HARNESS_REQUIRE(router.transmit(hub, bytes.data(), static_cast<uint16_t>(bytes.size())));
  router.update();
  HARNESS_CHECK(node1Recorder.getReceivedBytes().empty());
  HARNESS_CHECK(node2Recorder.getReceivedBytes() == bytes);

  /* Disconnected sender reaches no one, itself included, but its transmission completes */
  hubRecorder.clear();
  node2Recorder.clear();
  HARNESS_REQUIRE(router.transmit(node1, bytes.data(), static_cast<uint16_t>(bytes.size())));
  router.update();
  HARNESS_CHECK(hubRecorder.getReceivedBytes().empty());
  HARNESS_CHECK(node1Recorder.getReceivedBytes().empty());
  HARNESS_CHECK(node2Recorder.getReceivedBytes().empty());
  HARNESS_CHECK_EQ(node1Recorder.getTransmitCompleteCount(), 1U);
  HARNESS_CHECK(!router.getTrafficLog().back().senderConnected);

  /* Reconnected */
  HARNESS_REQUIRE(router.setConnected(node1, true));
  HARNESS_REQUIRE(router.transmit(hub, bytes.data(), static_cast<uint16_t>(bytes.size())));
  router.update();
  HARNESS_CHECK(node1Recorder.getReceivedBytes() == bytes);

  /* Disconnected for one piece of a chunked transmission: that piece is missed */
  node1Recorder.clear();
  node2Recorder.clear();
  HARNESS_REQUIRE(router.setChunking(true, CHUNK_SEED, CHUNK_MAX_LENGTH));
  HARNESS_REQUIRE(router.transmit(hub, bytes.data(), static_cast<uint16_t>(bytes.size())));
  router.update();
  HARNESS_REQUIRE(router.setConnected(node1, false));
  router.update();
  HARNESS_REQUIRE(router.setConnected(node1, true));
  drain(router);
  HARNESS_CHECK(node2Recorder.getReceivedBytes() == bytes);
  HARNESS_REQUIRE_EQ(node2Recorder.getChunkLengths().size(), node1Recorder.getChunkLengths().size() + 1U);
  HARNESS_CHECK_EQ(node1Recorder.getReceivedBytes().size(), bytes.size() - node2Recorder.getChunkLengths()[1U]);

  /* Not receiving for one piece of a chunked transmission: that piece is missed */
  node1Recorder.clear();
  node2Recorder.clear();
  HARNESS_REQUIRE(router.transmit(hub, bytes.data(), static_cast<uint16_t>(bytes.size())));
  router.update();
  HARNESS_REQUIRE(router.setReceiving(node1, false));
  router.update();
  HARNESS_REQUIRE(router.setReceiving(node1, true));
  drain(router);
  HARNESS_REQUIRE_EQ(node2Recorder.getChunkLengths().size(), node1Recorder.getChunkLengths().size() + 1U);
  HARNESS_CHECK_EQ(node1Recorder.getReceivedBytes().size(), bytes.size() - node2Recorder.getChunkLengths()[1U]);

  /* Invalid arguments */
  HARNESS_CHECK(!router.setChunking(true, 0U, 0U));
  HARNESS_CHECK(!router.setConnected(AtamsTestHarness::ROUTER_DEVICE_ID_NONE, false));
  HARNESS_CHECK(!router.isConnected(AtamsTestHarness::ROUTER_DEVICE_ID_NONE));
}

/**
 * @brief cancelTransmissions() stops a device's transmission part way onto the bus and
 *        drops its queued ones, with no transmit completion, marks them cancelled in the
 *        traffic log, and leaves other devices' transmissions alone.
 */
void testRouterCancelTransmissions(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;
  RecordingDevice          hubRecorder;
  RecordingDevice          nodeRecorder;

  const AtamsTestHarness::DeviceID_t hub  {addRecordingDevice(router, "Hub",  hubRecorder)};
  const AtamsTestHarness::DeviceID_t node {addRecordingDevice(router, "Node", nodeRecorder)};

  /* Longer than CHUNK_MAX_LENGTH, so the first update cannot send all of it */
  const std::vector<uint8_t> nodeBytes {0x01U, 0x02U, 0x03U, 0x04U, 0x05U, 0x06U, 0x07U, 0x08U, 0x00U};
  const std::vector<uint8_t> hubBytes  {0x11U, 0x12U, 0x00U};

  HARNESS_REQUIRE(router.setChunking(true, CHUNK_SEED, CHUNK_MAX_LENGTH));

  HARNESS_REQUIRE(router.transmit(node, nodeBytes.data(), static_cast<uint16_t>(nodeBytes.size())));
  HARNESS_REQUIRE(router.transmit(node, nodeBytes.data(), static_cast<uint16_t>(nodeBytes.size())));
  HARNESS_REQUIRE(router.transmit(hub,  hubBytes.data(),  static_cast<uint16_t>(hubBytes.size())));

  router.update();

  const std::vector<uint8_t> firstPiece {hubRecorder.getReceivedBytes()};

  HARNESS_REQUIRE(router.cancelTransmissions(node));

  drain(router);

  /* Check only the first piece of the Node's packets reached the bus, followed by the Hub's packet */
  std::vector<uint8_t> expected {firstPiece};
  expected.insert(expected.end(), hubBytes.begin(), hubBytes.end());

  HARNESS_CHECK(hubRecorder.getReceivedBytes() == expected);
  HARNESS_CHECK(nodeRecorder.getReceivedBytes() == expected);

  /* Check the cancelled transmissions never complete, and the Hub's does */
  HARNESS_CHECK_EQ(nodeRecorder.getTransmitCompleteCount(), 0U);
  HARNESS_CHECK_EQ(hubRecorder.getTransmitCompleteCount(),  1U);

  /* Check the traffic log marks only the cancelled transmissions */
  const std::vector<AtamsTestHarness::TrafficLogEntry> log {router.getTrafficLog()};

  HARNESS_REQUIRE_EQ(log.size(), 3U);
  HARNESS_CHECK(log[0U].cancelled);
  HARNESS_CHECK(log[1U].cancelled);
  HARNESS_CHECK(!log[2U].cancelled);

  /* Invalid argument */
  HARNESS_CHECK(!router.cancelTransmissions(AtamsTestHarness::ROUTER_DEVICE_ID_NONE));
}

/**
 * @brief The traffic log records every transmission with its sender and bytes,
 *        decodes packet headers, and keeps only the newest entries.
 */
void testRouterTrafficLog(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;

  const AtamsTestHarness::DeviceID_t hub  {router.addDevice("Hub")};
  const AtamsTestHarness::DeviceID_t node {router.addDevice("Node")};

  /* A response from Node ID 3, with a zero in the payload so COBS has work to do */
  const uint8_t packet[Atams::PACKET_HEADER_SIZE + 4U]
  {
    Atams::MESSAGE_RESPONSE, 7U, 0xAAU, 0xBBU, 0xCCU, 0xDDU, 3U,
    0x11U, 0x00U, 0x22U, 0x33U
  };
  uint8_t encoded[sizeof(packet) + 8U] {};

  const Atams::COBS::Result_t encodeResult {Atams::COBS::encode(packet, sizeof(packet), encoded, sizeof(encoded))};

  HARNESS_REQUIRE(encodeResult.status == Atams::COBS::ERROR_NONE);

  HARNESS_REQUIRE(router.transmit(node, encoded, encodeResult.outputLength));

  std::vector<AtamsTestHarness::TrafficLogEntry> log {router.getTrafficLog()};

  /* Check transmission is logged immediately */
  HARNESS_REQUIRE_EQ(log.size(), 1U);

  /* Check entry records sequence, sender and raw bytes */
  HARNESS_CHECK_EQ(log[0U].sequence, 0U);
  HARNESS_CHECK_EQ(log[0U].sender, node);
  HARNESS_CHECK(log[0U].senderConnected);
  HARNESS_CHECK(log[0U].bytes == std::vector<uint8_t>(encoded, encoded + encodeResult.outputLength));

  /* Check packet header is decoded */
  HARNESS_REQUIRE_EQ(log[0U].packets.size(), 1U);
  HARNESS_CHECK(log[0U].packets[0U].decoded);
  HARNESS_CHECK_EQ(log[0U].packets[0U].messageType, static_cast<uint8_t>(Atams::MESSAGE_RESPONSE));
  HARNESS_CHECK_EQ(log[0U].packets[0U].syncCount, 7U);
  HARNESS_CHECK_EQ(log[0U].packets[0U].nodeID, 3U);
  HARNESS_CHECK_EQ(log[0U].packets[0U].payloadLength, 4U);

  /* Logging is independent of delivery: nothing has been delivered yet */
  HARNESS_CHECK(router.waitForTraffic(0U));
  router.update();

  /* Only the newest entries are kept */
  const uint32_t extra {5U};

  for (uint32_t index = 0U; index < (AtamsTestHarness::ROUTER_TRAFFIC_LOG_CAPACITY + extra); index++)
  {
    HARNESS_REQUIRE(router.transmit(hub, encoded, encodeResult.outputLength));
  }

  log = router.getTrafficLog();

  /* Check log is capped and the oldest entries were dropped */
  HARNESS_CHECK_EQ(log.size(), static_cast<size_t>(AtamsTestHarness::ROUTER_TRAFFIC_LOG_CAPACITY));
  HARNESS_CHECK_EQ(log.front().sequence, 1U + extra);
  HARNESS_CHECK_EQ(log.back().sequence, extra + AtamsTestHarness::ROUTER_TRAFFIC_LOG_CAPACITY);
  HARNESS_CHECK_EQ(log.back().sender, hub);
}

/**
 * @brief No faults while fault injection is off. At a 100% chance every transmission
 *        gets a fault that applies to its packet, every fault type is picked for a
 *        response, and each fault is logged and gives receivers and the sender what it
 *        describes. A request also gets only faults that apply to it. A chance over
 *        100% is refused.
 */
void testRouterFaults(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;
  RecordingDevice          senderRecorder;
  RecordingDevice          receiverRecorder;

  const AtamsTestHarness::DeviceID_t sender {addRecordingDevice(router, "Sender", senderRecorder)};

  static_cast<void>(addRecordingDevice(router, "Receiver", receiverRecorder));

  const std::vector<uint8_t> testPacket    {encodeTestPacket(Atams::MESSAGE_RESPONSE)};
  const std::vector<uint8_t> requestPacket {encodeTestPacket(Atams::MESSAGE_REQUEST)};

  /* Check fault injection is off by default */
  HARNESS_CHECK_EQ(transmitAndCheckFault(router, sender, testPacket, senderRecorder, receiverRecorder), AtamsTestHarness::FAULT_NONE);

  /* Check every transmission is faulted, until every fault type has been seen */
  bool     faultSeen[AtamsTestHarness::NUMBER_OF_FAULTS] {};
  uint16_t faultTypesSeen {0U};

  HARNESS_REQUIRE(router.setFaultInjection(true, FAULT_CHANCE_ALWAYS));

  for (uint16_t transmission {0U}; (transmission < MAX_FAULTED_TRANSMISSIONS) && (faultTypesSeen < (AtamsTestHarness::NUMBER_OF_FAULTS - 1U)); transmission++)
  {
    const AtamsTestHarness::Fault_t fault {transmitAndCheckFault(router, sender, testPacket, senderRecorder, receiverRecorder)};

    HARNESS_REQUIRE((fault != AtamsTestHarness::FAULT_NONE      ) &&
                    (fault <  AtamsTestHarness::NUMBER_OF_FAULTS) );

    if (!faultSeen[fault])
    {
      faultSeen[fault] = true;
      faultTypesSeen++;
    }
  }

  HARNESS_CHECK_EQ(faultTypesSeen, AtamsTestHarness::NUMBER_OF_FAULTS - 1U);

  /* Check a request only gets faults that apply to it (transmitAndCheckFault checks each one) */
  for (uint16_t transmission {0U}; transmission < MAX_FAULTED_TRANSMISSIONS; transmission++)
  {
    HARNESS_CHECK(transmitAndCheckFault(router, sender, requestPacket, senderRecorder, receiverRecorder) != AtamsTestHarness::FAULT_NONE);
  }

  /* Check turning fault injection off stops the faults */
  HARNESS_REQUIRE(router.setFaultInjection(false, 0U));
  HARNESS_CHECK_EQ(transmitAndCheckFault(router, sender, testPacket, senderRecorder, receiverRecorder), AtamsTestHarness::FAULT_NONE);

  /* Invalid argument */
  HARNESS_CHECK(!router.setFaultInjection(true, FAULT_CHANCE_INVALID));
}

/**
 * @brief waitForTraffic() times out when nothing is sent, and wakes promptly when
 *        another thread transmits.
 */
void testRouterWaitForTraffic(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  AtamsTestHarness::Router router;

  const AtamsTestHarness::DeviceID_t hub {router.addDevice("Hub")};

  uint32_t startTime {AtamsTestHarness::getMillis()};

  /* Check wait times out after the full timeout with no traffic */
  HARNESS_CHECK(!router.waitForTraffic(20U));
  HARNESS_CHECK((AtamsTestHarness::getMillis() - startTime) >= 20U);

  /* Transmit from another thread while waiting */
  std::thread transmitter(&transmitTestBytesAfter10Ms, std::ref(router), hub);

  startTime = AtamsTestHarness::getMillis();

  const bool     woken   {router.waitForTraffic(2000U)};
  const uint32_t elapsed {AtamsTestHarness::getMillis() - startTime};

  transmitter.join();

  /* Check wait woke on the transmission, well before the timeout */
  HARNESS_CHECK(woken);
  HARNESS_CHECK(elapsed < 1000U);
}

} /* End Namespace - AtamsTests */

/**
  * @}End of File
  */
