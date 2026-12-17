/**
  ******************************************************************************
  * @file    RunTest.cpp
  *
  * @author  D. Baines
  *
  * @brief   Runs test functions and records their results.
  *
  * @details A [RUN ] line is printed before each test run and a result line after it,
  *          so a run that never finishes (e.g. a deadlock) is the last [RUN ] line
  *          without a result. Unattended runs rely on the CTest TIMEOUT to end a hang.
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

#include "RunTest.hpp"

#include <cinttypes>
#include <cstdio>

#include "Assertions.hpp"
#include "HarnessUtilities.hpp"
#include "TestCases/TestNodeList.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTestHarness {

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

static constexpr int32_t EXIT_CODE_PASS {0};
static constexpr int32_t EXIT_CODE_FAIL {1};

/*************************************************************************************/
/* PRIVATE VARIABLES                                                                 */
/*************************************************************************************/

static uint16_t s_runCount    {0U};
static uint16_t s_passedCount {0U};

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

static const char * getModeName(const Mode_t mode)
{
  return ((mode == MODE_THREADED) ? "threaded" : "polling");
}

/* The Node Platforms keep file-scope state, so return each Node copy's to power-on before
   every test. The Hub Platform's state lives in each test's Atams::Bus objects. */
static void resetNodePlatforms(void)
{
  for (const AtamsTests::TestNodeInterface_t *testNodePtr : AtamsTests::getTestNodes())
  {
    testNodePtr->resetForNextTest();
  }
}

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

void startTests(void)
{
  std::printf("Build: %s\n", ATAMS_TESTS_BUILD_NAME);
  static_cast<void>(std::fflush(stdout));
}

void runTest(const char *name, const TestFunction_t function, const Mode_t mode)
{
  resetFailures();

  resetNodePlatforms();

  std::printf("[RUN ] %s [%s]\n", name, getModeName(mode));
  static_cast<void>(std::fflush(stdout));

  const uint32_t startTime {getMillis()};

  try
  {
    function(mode);
  }
  catch (const TestFailure_t &)
  {
    /* Do Nothing - Failure already recorded by the failing REQUIRE or FAIL */
  }

  const uint32_t elapsedTime {getMillis() - startTime};
  const bool     passed      {(getFailureCount() == 0U) && !hasBackgroundFailure()};

  std::printf("[%s] %s [%s] (%" PRIu32 " ms)\n",
              passed ? "PASS" : "FAIL",
              name,
              getModeName(mode),
              elapsedTime);

  static_cast<void>(std::fflush(stdout));

  s_runCount++;
  
  if (passed) s_passedCount++;
}

int32_t finishTests(void)
{
  const uint16_t failedCount {static_cast<uint16_t>(s_runCount - s_passedCount)};

  std::printf("%" PRIu16 " runs: %" PRIu16 " passed, %" PRIu16 " failed\n",
              s_runCount,
              s_passedCount,
              failedCount);

  return ((failedCount == 0U) ? EXIT_CODE_PASS : EXIT_CODE_FAIL);
}

} /* End Namespace - AtamsTestHarness */

/**
  * @}End of File
  */
