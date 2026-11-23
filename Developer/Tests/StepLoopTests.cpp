/**
  ******************************************************************************
  * @file    StepLoopTests.cpp
  *
  * @author  D. Baines
  *
  * @brief   Self-tests of the harness StepLoop.
  *
  * @details A StepLoop that fails to run a Node's update would look like a library
  *          bug, so its calls are checked with fake Nodes that count them. Misuse
  *          checks (HARNESS_FAIL) are not tested here, as they record a failure.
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
#include <atomic>
#include <chrono>
#include <thread>

#include "Harness/Assertions.hpp"
#include "Harness/HarnessTypedefs.hpp"
#include "Harness/Router.hpp"
#include "Harness/StepLoop.hpp"
#include "Harness/TestUtilities.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTests {

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

static constexpr uint16_t NUMBER_OF_FAKE_NODES {2U};

static constexpr uint32_t POLLING_STEPS {10U};

/* Long enough for every thread to have run, short enough to keep the test fast */
static constexpr uint32_t THREAD_RUN_TIMEOUT_MS {1000U};

/* Time a fake blocking update waits, standing in for the receive semaphore wait */
static constexpr uint32_t FAKE_BLOCKING_WAIT_MS {1U};

/* Time given to a joined thread to show it has stopped calling */
static constexpr uint32_t AFTER_STOP_WAIT_MS {10U};

/*************************************************************************************/
/* PRIVATE VARIABLES                                                                 */
/*************************************************************************************/

static std::atomic<uint32_t> s_pollingCalls[NUMBER_OF_FAKE_NODES]  {};
static std::atomic<uint32_t> s_blockingCalls[NUMBER_OF_FAKE_NODES] {};

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

static void resetCallCounts(void)
{
  for (uint16_t nodeIndex {0U}; nodeIndex < NUMBER_OF_FAKE_NODES; nodeIndex++)
  {
    s_pollingCalls[nodeIndex]  = 0U;
    s_blockingCalls[nodeIndex] = 0U;
  }
}

static void waitForBlockingUpdate(void)
{
  std::this_thread::sleep_for(std::chrono::milliseconds(FAKE_BLOCKING_WAIT_MS));
}

static void pollingUpdateNode0(void)  { s_pollingCalls[0U]++; }
static void pollingUpdateNode1(void)  { s_pollingCalls[1U]++; }
static void blockingUpdateNode0(void) { s_blockingCalls[0U]++; waitForBlockingUpdate(); }
static void blockingUpdateNode1(void) { s_blockingCalls[1U]++; waitForBlockingUpdate(); }

static void addFakeNodes(AtamsTestHarness::StepLoop &loop)
{
  loop.addNode(pollingUpdateNode0, blockingUpdateNode0);
  loop.addNode(pollingUpdateNode1, blockingUpdateNode1);
}

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief In polling mode, each step() runs every Node's polling update once and no
 *        blocking update.
 */
void testStepLoopPolling(const AtamsTestHarness::TestOptions_t &options)
{
  static_cast<void>(options);

  AtamsTestHarness::Router   router;
  AtamsTestHarness::StepLoop loop(router, AtamsTestHarness::MODE_POLLING);

  resetCallCounts();
  addFakeNodes(loop);

  HARNESS_CHECK(!loop.isThreaded());

  loop.start();

  for (uint32_t stepCount {0U}; stepCount < POLLING_STEPS; stepCount++)
  {
    loop.step();
  }

  loop.stop();

  for (uint16_t nodeIndex {0U}; nodeIndex < NUMBER_OF_FAKE_NODES; nodeIndex++)
  {
    HARNESS_CHECK_EQ(s_pollingCalls[nodeIndex].load(),  POLLING_STEPS);
    HARNESS_CHECK_EQ(s_blockingCalls[nodeIndex].load(), 0U);
  }
}

/**
 * @brief In threaded mode, every Node's blocking update runs on its own thread until
 *        stop(), which joins the threads, and no polling update runs.
 */
void testStepLoopThreaded(const AtamsTestHarness::TestOptions_t &options)
{
  static_cast<void>(options);

  AtamsTestHarness::Router   router;
  AtamsTestHarness::StepLoop loop(router, AtamsTestHarness::MODE_THREADED);

  resetCallCounts();
  addFakeNodes(loop);

  HARNESS_CHECK(loop.isThreaded());

  loop.start();

  const AtamsTestHarness::Deadline deadline(THREAD_RUN_TIMEOUT_MS);

  while (((s_blockingCalls[0U] == 0U) || (s_blockingCalls[1U] == 0U)) && (!deadline.expired()))
  {
    loop.step();
  }

  loop.stop();

  uint32_t callsAtStop[NUMBER_OF_FAKE_NODES] {};

  for (uint16_t nodeIndex {0U}; nodeIndex < NUMBER_OF_FAKE_NODES; nodeIndex++)
  {
    callsAtStop[nodeIndex] = s_blockingCalls[nodeIndex].load();
  }

  std::this_thread::sleep_for(std::chrono::milliseconds(AFTER_STOP_WAIT_MS));

  for (uint16_t nodeIndex {0U}; nodeIndex < NUMBER_OF_FAKE_NODES; nodeIndex++)
  {
    HARNESS_CHECK(callsAtStop[nodeIndex] > 0U);
    HARNESS_CHECK_EQ(s_blockingCalls[nodeIndex].load(), callsAtStop[nodeIndex]);
    HARNESS_CHECK_EQ(s_pollingCalls[nodeIndex].load(),  0U);
  }
}

} /* End Namespace - AtamsTests */


/**
  * @}End of File
  */
