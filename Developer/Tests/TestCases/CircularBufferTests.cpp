/**
  ******************************************************************************
  * @file    CircularBufferTests.cpp
  *
  * @author  D. Baines
  *
  * @brief   Tests of the shared CircularBufferBase on a small buffer.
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

#include <stdint.h>
#include <vector>

#include "Harness/Assertions.hpp"
#include "Harness/StepLoop.hpp"
#include "Atams/Shared/Utilities/CircularBuffer.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTests {

/*************************************************************************************/
/* PRIVATE CLASSES                                                                   */
/*************************************************************************************/

/* The tests run on one thread, so the lock does nothing */
class TestLockPolicy
{
  public:

  using ArgumentType_t = uint8_t;

  void setArgument(ArgumentType_t) {}

  void acquireLock(void) {}
  void releaseLock(void) {}
};

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

static constexpr uint16_t TEST_BUFFER_SIZE {16U}; /* Holds up to 15 bytes */
static constexpr uint16_t MAX_PACKET_SIZE  {6U};  /* Including the end-of-line byte */
static constexpr uint8_t  EOL              {Atams::CircularBufferBase<TEST_BUFFER_SIZE, TestLockPolicy>::DEFAULT_EOL_CHAR};

/*************************************************************************************/
/* PRIVATE TYPEDEFS                                                                  */
/*************************************************************************************/

using TestBuffer = Atams::CircularBufferBase<TEST_BUFFER_SIZE, TestLockPolicy>;

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

static void pushBytes(TestBuffer &buffer, const std::vector<uint8_t> &bytes, const TestBuffer::Error_t expectedError)
{
  HARNESS_CHECK_EQ(buffer.pushHead(bytes.data(), static_cast<uint16_t>(bytes.size())), expectedError);
}

static void checkPacket(TestBuffer &buffer, const std::vector<uint8_t> &expectedPacket)
{
  uint8_t  packet[MAX_PACKET_SIZE] {};
  uint16_t packetLength            {0U};

  HARNESS_REQUIRE_EQ(buffer.getPacket(packet, MAX_PACKET_SIZE, packetLength), TestBuffer::ERROR_NONE);
  HARNESS_CHECK(std::vector<uint8_t>(packet, packet + packetLength) == expectedPacket);
}

static void checkNoPacket(TestBuffer &buffer, const TestBuffer::Error_t expectedError)
{
  uint8_t  packet[MAX_PACKET_SIZE] {};
  uint16_t packetLength            {0U};

  HARNESS_CHECK_EQ(buffer.getPacket(packet, MAX_PACKET_SIZE, packetLength), expectedError);
}

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief Packets come out whole and in order, however the bytes were pushed, and a
 *        packet of exactly maxOutputLength is kept.
 */
void testCircularBufferPackets(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  TestBuffer buffer;

  checkNoPacket(buffer, TestBuffer::ERROR_NO_NEW_DATA);

  pushBytes(buffer, {1U, EOL, 2U, 3U}, TestBuffer::ERROR_NONE);
  checkPacket(buffer, {1U, EOL});
  checkNoPacket(buffer, TestBuffer::ERROR_NO_EOL_FOUND);

  pushBytes(buffer, {EOL}, TestBuffer::ERROR_NONE);
  checkPacket(buffer, {2U, 3U, EOL});

  pushBytes(buffer, {4U, 5U, 6U, 7U, 8U, EOL}, TestBuffer::ERROR_NONE);
  checkPacket(buffer, {4U, 5U, 6U, 7U, 8U, EOL});
  checkNoPacket(buffer, TestBuffer::ERROR_NO_NEW_DATA);
}

/**
 * @brief A too-long packet is dropped whether or not its end-of-line byte has arrived,
 *        including across pushes and across the buffer's wrap point, and the next packet
 *        comes out intact.
 */
void testCircularBufferTooLong(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  TestBuffer buffer;

  /* Complete too-long packet in one push */
  pushBytes(buffer, {1U, 1U, 1U, 1U, 1U, 1U, EOL, 2U, EOL}, TestBuffer::ERROR_NONE);
  checkNoPacket(buffer, TestBuffer::ERROR_PACKET_TOO_LONG);
  checkPacket(buffer, {2U, EOL});

  /* Move the indices to 11 so the next packet wraps */
  pushBytes(buffer, {3U, EOL}, TestBuffer::ERROR_NONE);
  checkPacket(buffer, {3U, EOL});

  /* Still arriving: dropped once MAX_PACKET_SIZE bytes have no end-of-line, the rest skipped */
  pushBytes(buffer, {4U, 4U, 4U, 4U}, TestBuffer::ERROR_NONE);
  checkNoPacket(buffer, TestBuffer::ERROR_NO_EOL_FOUND);
  pushBytes(buffer, {4U, 4U, 4U, 4U}, TestBuffer::ERROR_NONE);
  checkNoPacket(buffer, TestBuffer::ERROR_PACKET_TOO_LONG);
  pushBytes(buffer, {4U, 4U}, TestBuffer::ERROR_NONE);
  checkNoPacket(buffer, TestBuffer::ERROR_NO_EOL_FOUND);
  pushBytes(buffer, {4U, EOL, 5U, 5U, EOL}, TestBuffer::ERROR_NONE);
  checkPacket(buffer, {5U, 5U, EOL});

  /* Skipping has ended */
  pushBytes(buffer, {6U, EOL}, TestBuffer::ERROR_NONE);
  checkPacket(buffer, {6U, EOL});
  checkNoPacket(buffer, TestBuffer::ERROR_NO_NEW_DATA);
}

/**
 * @brief Input that does not fit empties the buffer and is counted; the next packet
 *        comes out intact. discardContents() keeps the count, reset() zeroes it.
 */
void testCircularBufferOverflow(const AtamsTestHarness::Mode_t mode)
{
  static_cast<void>(mode);

  TestBuffer                 buffer;
  const uint8_t              byte {1U};
  const std::vector<uint8_t> moreThanBufferSize(TEST_BUFFER_SIZE + 1U, 1U);

  HARNESS_CHECK_EQ(buffer.pushHead(nullptr, 1U), TestBuffer::ERROR_NULLPTR);
  HARNESS_CHECK_EQ(buffer.pushHead(&byte, 0U), TestBuffer::ERROR_EMPTY_INPUT);
  HARNESS_CHECK_EQ(buffer.getOverflowCount(), 0U);

  /* 3 + 13 bytes leaves no room */
  pushBytes(buffer, {1U, 1U, EOL}, TestBuffer::ERROR_NONE);
  pushBytes(buffer, std::vector<uint8_t>(13U, 2U), TestBuffer::ERROR_FULL);
  HARNESS_CHECK_EQ(buffer.getOverflowCount(), 1U);
  checkNoPacket(buffer, TestBuffer::ERROR_NO_NEW_DATA);

  pushBytes(buffer, {3U, EOL}, TestBuffer::ERROR_NONE);
  checkPacket(buffer, {3U, EOL});

  pushBytes(buffer, moreThanBufferSize, TestBuffer::ERROR_FULL);
  HARNESS_CHECK_EQ(buffer.getOverflowCount(), 2U);

  pushBytes(buffer, {4U, EOL}, TestBuffer::ERROR_NONE);
  buffer.discardContents();
  checkNoPacket(buffer, TestBuffer::ERROR_NO_NEW_DATA);
  HARNESS_CHECK_EQ(buffer.getOverflowCount(), 2U);

  buffer.reset();
  HARNESS_CHECK_EQ(buffer.getOverflowCount(), 0U);
}

} /* End Namespace - AtamsTests */

/**
  * @}End of File
  */
