/**
  ******************************************************************************
  * @file    TestRunner.cpp
  *
  * @author  D. Baines
  *
  * @brief   main() and the full list of Atams host tests, in run order.
  *
  * @details runTests() calls every test. A test that should run in both modes is
  *          listed twice, once per mode. To add a test, declare its function below
  *          and add a runTest() line to runTests().
  *
  *          An optional argument picks what to run, see USAGE_TEXT.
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
#include <cstdio>
#include <string>

#include "Harness/RunTest.hpp"
#include "Harness/StepLoop.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTests {

/*************************************************************************************/
/* TEST FUNCTION DECLARATIONS                                                        */
/*************************************************************************************/

/* HarnessSelfTests.cpp */
void testHarnessClockDeadline(const AtamsTestHarness::Mode_t mode);

/* RouterTests.cpp */
void testRouterBroadcast(const AtamsTestHarness::Mode_t mode);
void testRouterChunking(const AtamsTestHarness::Mode_t mode);
void testRouterConnection(const AtamsTestHarness::Mode_t mode);
void testRouterCancelTransmissions(const AtamsTestHarness::Mode_t mode);
void testRouterWaitForTraffic(const AtamsTestHarness::Mode_t mode);

/* StepLoopTests.cpp */
void testStepLoop(const AtamsTestHarness::Mode_t mode);

/* CircularBufferTests.cpp */
void testCircularBufferPackets(const AtamsTestHarness::Mode_t mode);
void testCircularBufferTooLong(const AtamsTestHarness::Mode_t mode);
void testCircularBufferOverflow(const AtamsTestHarness::Mode_t mode);

/* HubNodeTests.cpp */
void testHubNodeNoMemoryMap(const AtamsTestHarness::Mode_t mode);
void testHubNodeInit(const AtamsTestHarness::Mode_t mode);
void testHubNodeVarInfo(const AtamsTestHarness::Mode_t mode);
void testHubNodeVarErrors(const AtamsTestHarness::Mode_t mode);
void testHubNodeRequestErrors(const AtamsTestHarness::Mode_t mode);
void testHubNodeRequestRepeat(const AtamsTestHarness::Mode_t mode);
void testHubNodePacketLimits(const AtamsTestHarness::Mode_t mode);
void testHubNodeClearRequests(const AtamsTestHarness::Mode_t mode);
void testHubNodeFlags(const AtamsTestHarness::Mode_t mode);

/* HubBusTests.cpp */
void testHubBusNodeList(const AtamsTestHarness::Mode_t mode);
void testHubBusInitRefused(const AtamsTestHarness::Mode_t mode);
void testHubBusBeforeInit(const AtamsTestHarness::Mode_t mode);
void testHubBusInitInProgress(const AtamsTestHarness::Mode_t mode);
void testHubBusConfigInProgress(const AtamsTestHarness::Mode_t mode);
void testHubBusConfigHubID(const AtamsTestHarness::Mode_t mode);
void testHubNodeActionsHubID(const AtamsTestHarness::Mode_t mode);
void testHubInvalidBitrate(const AtamsTestHarness::Mode_t mode);

/* NodeLibraryTests.cpp */
void testNodeInit(const AtamsTestHarness::Mode_t mode);
void testNodeInitFunctions(const AtamsTestHarness::Mode_t mode);
void testNodeInitPlatform(const AtamsTestHarness::Mode_t mode);
void testNodeVarErrors(const AtamsTestHarness::Mode_t mode);

/* NodeNVMTests.cpp */
void testNVMStoreLoadRestore(const AtamsTestHarness::Mode_t mode);
void testNVMHeaderIdentifierCorrupt(const AtamsTestHarness::Mode_t mode);
void testNVMFormatVersionMismatch(const AtamsTestHarness::Mode_t mode);
void testNVMLengthAboveStorage(const AtamsTestHarness::Mode_t mode);
void testNVMLengthBelowFooter(const AtamsTestHarness::Mode_t mode);
void testNVMLengthBelowHeaderAndFooter(const AtamsTestHarness::Mode_t mode);
void testNVMFooterIdentifierCorrupt(const AtamsTestHarness::Mode_t mode);
void testNVMChecksumMismatch(const AtamsTestHarness::Mode_t mode);
void testNVMEntryTypeInvalid(const AtamsTestHarness::Mode_t mode);
void testNVMEntryHeaderTruncated(const AtamsTestHarness::Mode_t mode);
void testNVMEntryValueTruncated(const AtamsTestHarness::Mode_t mode);
void testNVMMigration(const AtamsTestHarness::Mode_t mode);
void testNVMMigrationStoreFails(const AtamsTestHarness::Mode_t mode);
void testNVMMapTooLarge(const AtamsTestHarness::Mode_t mode);
void testNVMPlatformFaults(const AtamsTestHarness::Mode_t mode);

/* BusInitTests.cpp */
void testBusInitComplete(const AtamsTestHarness::Mode_t mode);
void testBusInitGenInfoMismatch(const AtamsTestHarness::Mode_t mode);
void testBusInitNodePacketSizeTooSmall(const AtamsTestHarness::Mode_t mode);
void testBusInitNoNodeAtID(const AtamsTestHarness::Mode_t mode);
void testBusInitAllTestNodes(const AtamsTestHarness::Mode_t mode);
void testBusInitGenInfoMismatchLastNode(const AtamsTestHarness::Mode_t mode);

/* ConfigTests.cpp */
void testConfigApplied(const AtamsTestHarness::Mode_t mode);
void testConfigStoredInNVM(const AtamsTestHarness::Mode_t mode);
void testConfigWrongCurrentID(const AtamsTestHarness::Mode_t mode);
void testConfigDenied(const AtamsTestHarness::Mode_t mode);
void testConfigVersionMismatch(const AtamsTestHarness::Mode_t mode);
void testConfigNodeResetAfterApply(const AtamsTestHarness::Mode_t mode);
void testConfigNodeResetAfterStore(const AtamsTestHarness::Mode_t mode);
void testConfigWriteOutsideConfigState(const AtamsTestHarness::Mode_t mode);
void testConfigNodeIDLimits(const AtamsTestHarness::Mode_t mode);
void testConfigWriteHubID(const AtamsTestHarness::Mode_t mode);
void testConfigStoredHubID(const AtamsTestHarness::Mode_t mode);
void testConfigBitrateAppliedOnInit(const AtamsTestHarness::Mode_t mode);
void testConfigWriteInvalidBitrate(const AtamsTestHarness::Mode_t mode);
void testConfigCancelRestoresVars(const AtamsTestHarness::Mode_t mode);
void testConfigStoreAndApply(const AtamsTestHarness::Mode_t mode);
void testConfigStoreAndCancel(const AtamsTestHarness::Mode_t mode);
void testConfigIndividualSetters(const AtamsTestHarness::Mode_t mode);
void testConfigIndividualSetterDenied(const AtamsTestHarness::Mode_t mode);

/* WatchdogTests.cpp */
void testWatchdogDisabled(const AtamsTestHarness::Mode_t mode);
void testWatchdogNoFaultWhileFed(const AtamsTestHarness::Mode_t mode);
void testWatchdogFaultAfterPeriod(const AtamsTestHarness::Mode_t mode);
void testWatchdogAbortedRequestsDontFeed(const AtamsTestHarness::Mode_t mode);
void testWatchdogClear(const AtamsTestHarness::Mode_t mode);
void testWatchdogClearWhileInactive(const AtamsTestHarness::Mode_t mode);
void testWatchdogStoreDoesNotTrip(const AtamsTestHarness::Mode_t mode);

/* UpdateCycleTests.cpp */
void testUpdateCycleBeginInProgress(const AtamsTestHarness::Mode_t mode);
void testUpdateCycleNodeNotOnBus(const AtamsTestHarness::Mode_t mode);
void testUpdateCycleStrayRunDuringProcess(const AtamsTestHarness::Mode_t mode);
void testUpdateCycleStrayRunAfterComplete(const AtamsTestHarness::Mode_t mode);
void testUpdateCycleAsyncRunInSyncCycle(const AtamsTestHarness::Mode_t mode);
void testUpdateCycleSyncRunInAsyncCycle(const AtamsTestHarness::Mode_t mode);

/* ResetNodeTests.cpp */
void testResetNodeCompletes(const AtamsTestHarness::Mode_t mode);
void testResetNodeNotReset(const AtamsTestHarness::Mode_t mode);
void testResetNodePasscodeAckLost(const AtamsTestHarness::Mode_t mode);
void testResetNodeHangs(const AtamsTestHarness::Mode_t mode);

/* UpdateCycleRandomTests.cpp */
void testUpdateCycleRandom(const AtamsTestHarness::Mode_t mode);
void testUpdateCycleRandomEndless(const AtamsTestHarness::Mode_t mode);

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

static constexpr int32_t EXIT_CODE_BAD_ARGUMENT {2};

static constexpr const char *USAGE_TEXT
{
  "Usage: AtamsHostTests [run]\n"
  "  all               Every test (default)\n"
  "  quick             Every test except the slow UpdateCycleRandom runs\n"
  "  endless-polling   Only UpdateCycleRandom's faulted cycles, polling, until a check fails\n"
  "  endless-threaded  Only UpdateCycleRandom's faulted cycles, threaded, until a check fails\n"
};

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

static int32_t runEndlessTest(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::startTests();

  AtamsTestHarness::runTest("UpdateCycleRandomEndless", &testUpdateCycleRandomEndless, mode);

  return (AtamsTestHarness::finishTests());
}

static int32_t runTests(const bool quick)
{
  using AtamsTestHarness::runTest;
  using AtamsTestHarness::MODE_POLLING;
  using AtamsTestHarness::MODE_THREADED;

  AtamsTestHarness::startTests();

  /* Platform checks */
  runTest("HarnessClockDeadline", &testHarnessClockDeadline, MODE_POLLING);

  /* Router checks */
  runTest("RouterBroadcast",           &testRouterBroadcast,           MODE_POLLING);
  runTest("RouterChunking",            &testRouterChunking,            MODE_POLLING);
  runTest("RouterConnection",          &testRouterConnection,          MODE_POLLING);
  runTest("RouterCancelTransmissions", &testRouterCancelTransmissions, MODE_POLLING);
  runTest("RouterWaitForTraffic",      &testRouterWaitForTraffic,      MODE_POLLING);

  /* StepLoop checks */
  runTest("StepLoop", &testStepLoop, MODE_POLLING);
  runTest("StepLoop", &testStepLoop, MODE_THREADED);

  /* Shared circular buffer, no bus traffic */
  runTest("CircularBufferPackets",  &testCircularBufferPackets,  MODE_POLLING);
  runTest("CircularBufferTooLong",  &testCircularBufferTooLong,  MODE_POLLING);
  runTest("CircularBufferOverflow", &testCircularBufferOverflow, MODE_POLLING);

  /* Hub Node class, no bus traffic */
  runTest("HubNodeNoMemoryMap",   &testHubNodeNoMemoryMap,   MODE_POLLING);
  runTest("HubNodeInit",          &testHubNodeInit,          MODE_POLLING);
  runTest("HubNodeVarInfo",       &testHubNodeVarInfo,       MODE_POLLING);
  runTest("HubNodeVarErrors",     &testHubNodeVarErrors,     MODE_POLLING);
  runTest("HubNodeRequestErrors", &testHubNodeRequestErrors, MODE_POLLING);
  runTest("HubNodeRequestRepeat", &testHubNodeRequestRepeat, MODE_POLLING);
  runTest("HubNodePacketLimits",  &testHubNodePacketLimits,  MODE_POLLING);
  runTest("HubNodeClearRequests", &testHubNodeClearRequests, MODE_POLLING);
  runTest("HubNodeFlags",         &testHubNodeFlags,         MODE_POLLING);

  /* Hub Bus class, no bus traffic */
  runTest("HubBusNodeList",         &testHubBusNodeList,         MODE_POLLING);
  runTest("HubBusInitRefused",      &testHubBusInitRefused,      MODE_POLLING);
  runTest("HubBusBeforeInit",       &testHubBusBeforeInit,       MODE_POLLING);
  runTest("HubBusInitInProgress",   &testHubBusInitInProgress,   MODE_POLLING);
  runTest("HubBusConfigInProgress", &testHubBusConfigInProgress, MODE_POLLING);
  runTest("HubBusConfigHubID",      &testHubBusConfigHubID,      MODE_POLLING);
  runTest("HubNodeActionsHubID",    &testHubNodeActionsHubID,    MODE_POLLING);
  runTest("HubInvalidBitrate",      &testHubInvalidBitrate,      MODE_POLLING);

  /* Node library, no bus traffic */
  runTest("NodeInit",          &testNodeInit,          MODE_POLLING);
  runTest("NodeInitFunctions", &testNodeInitFunctions, MODE_POLLING);
  runTest("NodeInitPlatform",  &testNodeInitPlatform,  MODE_POLLING);
  runTest("NodeVarErrors",     &testNodeVarErrors,     MODE_POLLING);

  /* Node NVM store, load and migration, no bus traffic */
  runTest("NVMStoreLoadRestore",           &testNVMStoreLoadRestore,           MODE_POLLING);
  runTest("NVMHeaderIdentifierCorrupt",    &testNVMHeaderIdentifierCorrupt,    MODE_POLLING);
  runTest("NVMFormatVersionMismatch",      &testNVMFormatVersionMismatch,      MODE_POLLING);
  runTest("NVMLengthAboveStorage",         &testNVMLengthAboveStorage,         MODE_POLLING);
  runTest("NVMLengthBelowFooter",          &testNVMLengthBelowFooter,          MODE_POLLING);
  runTest("NVMLengthBelowHeaderAndFooter", &testNVMLengthBelowHeaderAndFooter, MODE_POLLING);
  runTest("NVMFooterIdentifierCorrupt",    &testNVMFooterIdentifierCorrupt,    MODE_POLLING);
  runTest("NVMChecksumMismatch",           &testNVMChecksumMismatch,           MODE_POLLING);
  runTest("NVMEntryTypeInvalid",           &testNVMEntryTypeInvalid,           MODE_POLLING);
  runTest("NVMEntryHeaderTruncated",       &testNVMEntryHeaderTruncated,       MODE_POLLING);
  runTest("NVMEntryValueTruncated",        &testNVMEntryValueTruncated,        MODE_POLLING);
  runTest("NVMMigration",                  &testNVMMigration,                  MODE_POLLING);
  runTest("NVMMigrationStoreFails",        &testNVMMigrationStoreFails,        MODE_POLLING);
  runTest("NVMMapTooLarge",                &testNVMMapTooLarge,                MODE_POLLING);
  runTest("NVMPlatformFaults",             &testNVMPlatformFaults,             MODE_POLLING);

  /* Bus init over the router */
  runTest("BusInitComplete",                &testBusInitComplete,               MODE_POLLING);
  runTest("BusInitComplete",                &testBusInitComplete,               MODE_THREADED);
  runTest("BusInitGenInfoMismatch",         &testBusInitGenInfoMismatch,        MODE_POLLING);
  runTest("BusInitNodePacketSizeTooSmall",  &testBusInitNodePacketSizeTooSmall, MODE_POLLING);
  runTest("BusInitNoNodeAtID",              &testBusInitNoNodeAtID,             MODE_POLLING);

  /* Node config process, one Node */
  runTest("ConfigApplied",                 &testConfigApplied,                 MODE_POLLING);
  runTest("ConfigApplied",                 &testConfigApplied,                 MODE_THREADED);
  runTest("ConfigStoredInNVM",             &testConfigStoredInNVM,             MODE_POLLING);
  runTest("ConfigWrongCurrentID",          &testConfigWrongCurrentID,          MODE_POLLING);
  runTest("ConfigDenied",                  &testConfigDenied,                  MODE_POLLING);
  runTest("ConfigVersionMismatch",         &testConfigVersionMismatch,         MODE_POLLING);
  runTest("ConfigNodeResetAfterApply",     &testConfigNodeResetAfterApply,     MODE_POLLING);
  runTest("ConfigNodeResetAfterStore",     &testConfigNodeResetAfterStore,     MODE_POLLING);
  runTest("ConfigWriteOutsideConfigState", &testConfigWriteOutsideConfigState, MODE_POLLING);
  runTest("ConfigNodeIDLimits",            &testConfigNodeIDLimits,            MODE_POLLING);
  runTest("ConfigWriteHubID",              &testConfigWriteHubID,              MODE_POLLING);
  runTest("ConfigStoredHubID",             &testConfigStoredHubID,             MODE_POLLING);
  runTest("ConfigBitrateAppliedOnInit",    &testConfigBitrateAppliedOnInit,    MODE_POLLING);
  runTest("ConfigWriteInvalidBitrate",     &testConfigWriteInvalidBitrate,     MODE_POLLING);
  runTest("ConfigCancelRestoresVars",      &testConfigCancelRestoresVars,      MODE_POLLING);
  runTest("ConfigStoreAndApply",           &testConfigStoreAndApply,           MODE_POLLING);
  runTest("ConfigStoreAndCancel",          &testConfigStoreAndCancel,          MODE_POLLING);
  runTest("ConfigIndividualSetters",       &testConfigIndividualSetters,       MODE_POLLING);
  runTest("ConfigIndividualSetterDenied",  &testConfigIndividualSetterDenied,  MODE_POLLING);

  /* Node watchdog, one Node */
  runTest("WatchdogDisabled",                &testWatchdogDisabled,                MODE_POLLING);
  runTest("WatchdogNoFaultWhileFed",         &testWatchdogNoFaultWhileFed,         MODE_POLLING);
  runTest("WatchdogFaultAfterPeriod",        &testWatchdogFaultAfterPeriod,        MODE_POLLING);
  runTest("WatchdogAbortedRequestsDontFeed", &testWatchdogAbortedRequestsDontFeed, MODE_POLLING);
  runTest("WatchdogClear",                   &testWatchdogClear,                   MODE_POLLING);
  runTest("WatchdogClearWhileInactive",      &testWatchdogClearWhileInactive,      MODE_POLLING);
  runTest("WatchdogStoreDoesNotTrip",        &testWatchdogStoreDoesNotTrip,        MODE_POLLING);

  /* Update cycle guards, one Node */
  runTest("UpdateCycleBeginInProgress",       &testUpdateCycleBeginInProgress,       MODE_POLLING);
  runTest("UpdateCycleNodeNotOnBus",          &testUpdateCycleNodeNotOnBus,          MODE_POLLING);
  runTest("UpdateCycleStrayRunDuringProcess", &testUpdateCycleStrayRunDuringProcess, MODE_POLLING);
  runTest("UpdateCycleStrayRunAfterComplete", &testUpdateCycleStrayRunAfterComplete, MODE_POLLING);
  runTest("UpdateCycleAsyncRunInSyncCycle",   &testUpdateCycleAsyncRunInSyncCycle,   MODE_POLLING);
  runTest("UpdateCycleSyncRunInAsyncCycle",   &testUpdateCycleSyncRunInAsyncCycle,   MODE_POLLING);

  /* NodeActions reset Node process, one Node */
  runTest("ResetNodeCompletes",       &testResetNodeCompletes,       MODE_POLLING);
  runTest("ResetNodeNotReset",        &testResetNodeNotReset,        MODE_POLLING);
  runTest("ResetNodePasscodeAckLost", &testResetNodePasscodeAckLost, MODE_POLLING);
  runTest("ResetNodeHangs",           &testResetNodeHangs,           MODE_POLLING);

  /* Several Nodes, given their IDs with the config process */
  runTest("BusInitAllTestNodes",            &testBusInitAllTestNodes,            MODE_POLLING);
  runTest("BusInitAllTestNodes",            &testBusInitAllTestNodes,            MODE_THREADED);
  runTest("BusInitGenInfoMismatchLastNode", &testBusInitGenInfoMismatchLastNode, MODE_POLLING);

  if (quick)
  {
    std::printf("Quick run: UpdateCycleRandom skipped\n");
  }
  else
  {
    runTest("UpdateCycleRandom", &testUpdateCycleRandom, MODE_POLLING);
    runTest("UpdateCycleRandom", &testUpdateCycleRandom, MODE_THREADED);
  }

  return (AtamsTestHarness::finishTests());
}

static int32_t runFromArguments(const int argumentCount, const char *const arguments[])
{
  /* arguments[0] is the program name */
  const std::string run {(argumentCount > 1) ? arguments[1] : "all"};

  if (argumentCount <= 2)
  {
    if (run == "all")              return (runTests(false));
    if (run == "quick")            return (runTests(true));
    if (run == "endless-polling")  return (runEndlessTest(AtamsTestHarness::MODE_POLLING));
    if (run == "endless-threaded") return (runEndlessTest(AtamsTestHarness::MODE_THREADED));
  }

  static_cast<void>(std::fputs(USAGE_TEXT, stderr));

  return (EXIT_CODE_BAD_ARGUMENT);
}

} /* End Namespace - AtamsTests */

/*************************************************************************************/
/* MAIN                                                                              */
/*************************************************************************************/

/* main() must return int */
int main(int argc, char *argv[])
{
  return (AtamsTests::runFromArguments(argc, argv));
}

/**
  * @}End of File
  */
