/**
  ******************************************************************************
  * @file    UpdateCycleRandomTests.cpp
  *
  * @author  D. Baines
  *
  * @brief   Randomised update cycles on every test Node.
  *
  * @details Each Hub Node writes random values to the BlockTypes and BlockTypesNvm
  *          VAR_WRITE_<type> variables, then reads each one back. The Node test app
  *          (TestNodeInterface.hpp) stores every new write as value + 1, so a read
  *          proves the write reached the Node. Each variable goes IDLE -> WRITE -> READ
  *          -> IDLE, one step per update cycle, with a random request pattern for each
  *          write and read. After every cycle the test checks the ack and data ready
  *          flags, the read values, and the request packet, response and write list
  *          lengths the Hub Node reports against lengths worked out from the test's
  *          own state.
  *
  *          The random sequence uses a fixed seed, so a polling run repeats exactly and
  *          can be stepped through in a debugger. The router cuts every transmission
  *          into random pieces, which the libraries must reassemble.
  *
  *          After UPDATE_CYCLE_COUNT fault free cycles, the router injects random faults
  *          (Router.hpp) for FAULT_CYCLE_COUNT more cycles. The test
  *          works out each Node's expected bus error from the faults injected in each
  *          cycle. A Node with an error must leave its requests unchanged, so its
  *          variables stay at the same step and the same requests are sent again next
  *          cycle. At the end, every fault type must have hit every packet type at least
  *          MIN_FAULTS_PER_PACKET_TYPE times, so the run is known to cover each fault.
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
#include <cstring>
#include <iterator>
#include <random>
#include <type_traits>
#include <vector>

#include "Harness/Assertions.hpp"
#include "Harness/FailureLog.hpp"
#include "Harness/Router.hpp"
#include "Harness/StepLoop.hpp"
#include "Harness/HarnessUtilities.hpp"
#include "Hub/Bus.hpp"
#include "Hub/Node.hpp"
#include "Maps/Hub/MapTest/MapTest.hpp"
#include "Shared/Maps/BlockUniversal.hpp"
#include "TestHelpers.hpp"
#include "TestNodeList.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTests {

/* The VAR_WRITE_<type> variables of BlockTypes and BlockTypesNvm */
static constexpr uint16_t NUMBER_OF_TEST_VARS {14U};

/*************************************************************************************/
/* PRIVATE TYPEDEFS                                                                  */
/*************************************************************************************/

/** @brief Which run of the test keeps running faulted cycles until a check fails */
enum EndlessMode_t : uint8_t
{
  ENDLESS_OFF      = 0U, /* Both runs stop after TOTAL_CYCLE_COUNT cycles */
  ENDLESS_POLLING  = 1U, /* The polling run never stops, so the threaded run never starts */
  ENDLESS_THREADED = 2U  /* The polling run stops as normal, then the threaded run never stops */
};

/** @brief A variable the test writes and reads back */
struct TestVarInfo_t
{
  Atams::VarID_t   varID;
  Atams::VarType_t type;
  double           defaultValue; /* Exact for every type the test uses */
};

/** @brief The test's record of one variable on one Node */
struct TestVarState_t
{
  Atams::Access_t         access    {Atams::ACCESS_NONE};      /* The active request */
  Atams::RequestPattern_t pattern   {Atams::REQUEST_INACTIVE}; /* The active request's pattern */
  double                  nodeValue {0.0};                     /* The value the Node holds */
};

/** @brief The test's record of one Node */
struct TestNodeState_t
{
  TestVarState_t vars[NUMBER_OF_TEST_VARS];
  uint16_t requestLength   {Atams::PACKET_HEADER_SIZE};
  uint16_t responseLength  {Atams::PACKET_HEADER_SIZE};
  uint16_t writeListLength {0U};
  uint16_t reservedLength  {Atams::PACKET_HEADER_SIZE}; /* Header + the longest datagram each active variable can need */
  uint32_t expectedCrcErrorCount  {0U};                 /* The Node's VAR_CRC_ERROR_COUNT after setup */
  uint32_t expectedCobsErrorCount {0U};                 /* The Node's VAR_COBS_ERROR_COUNT after setup */
};

/** @brief What one Node's cycle should give, worked out from the faults injected in it */
struct ExpectedNodeResult_t
{
  Atams::Error_t                  busError       {Atams::ERROR_NONE};
  Atams::AbortedResponseDetails_t abortDetails;                       /* Checked when busError is ERROR_ABORTED_RESPONSE */
  bool                            requestApplied {true};              /* false if the faults stopped the Node applying its request */
};

/** @brief One Node's state before a faulted cycle, on the Hub and on the Node */
struct NodeSnapshot
{
  std::vector<uint32_t> nodeVarBits;                      /* The Node's vars, by var ID */
  uint32_t              configurationEntryCount {0U};
  std::vector<uint32_t> hubVarBits;                       /* The Hub Node's vars, by var ID */
  bool                  hubDataReady [NUMBER_OF_TEST_VARS] {};
  bool                  hubWriteAcked[NUMBER_OF_TEST_VARS] {};
};

/** @brief Faults injected over the run, by fault, then message type */
typedef uint32_t FaultCounts_t[AtamsTestHarness::NUMBER_OF_FAULTS][Atams::NUMBER_OF_MESSAGE_TYPES];

/** @brief Where the test is, for failure messages */
struct CycleContext_t
{
  const AtamsTestHarness::Router *routerPtr;
  uint32_t                        cycle;             /* The cycle being run or checked, 0 before the first */
  const char                     *cycleFunctionName; /* That cycle's run function */
  uint16_t                        nodeIndex;
  bool                            endless;           /* An endless run writes its failure to a log file */
  const char                     *logName;           /* Names the log file */
};

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

static constexpr uint32_t RANDOM_SEED        {0x41544D53U};
static constexpr uint32_t CHUNKING_SEED      {0x43484E4BU};
static constexpr uint16_t MAX_CHUNK_LENGTH   {16U};
static constexpr uint32_t UPDATE_CYCLE_COUNT {5000U};

static constexpr uint32_t FAULT_CYCLE_COUNT {500U};
static constexpr uint32_t TOTAL_CYCLE_COUNT {UPDATE_CYCLE_COUNT + FAULT_CYCLE_COUNT};

/* Set to run one mode's faulted cycles until a check fails, to find faults that only some
 * random sequences or thread timings hit. An endless run skips the fault free cycles, which
 * the normal runs cover. The random sequence carries on, so every cycle is new. ENDLESS_OFF
 * for normal test runs. */
static constexpr EndlessMode_t ENDLESS_MODE {ENDLESS_THREADED};

/* How often an endless run prints its progress, so a hang can be seen */
static constexpr uint32_t ENDLESS_PROGRESS_PERIOD_CYCLES {100U};

static constexpr double MS_PER_SECOND      {1000.0};
static constexpr double SECONDS_PER_MINUTE {60.0};

/* High enough that every fault type hits every packet type within FAULT_CYCLE_COUNT,
 * including the abort responses that only follow a faulted synced request */
static constexpr uint8_t FAULT_CHANCE_PERCENT {30U};

/* Fewest faults of each type each packet type must get, for the faults to count as covered */
static constexpr uint32_t MIN_FAULTS_PER_PACKET_TYPE {1U};

static constexpr uint16_t TRAFFIC_LOG_ENTRIES_ON_FAILURE {20U};

/* About 13 cycles of traffic, at around 8 transmissions a cycle */
static constexpr uint16_t ENDLESS_FAILURE_LOG_TRAFFIC_ENTRIES {100U};

/* Longest the test waits for a Node to finish its update calls */
static constexpr uint32_t NODE_UPDATE_TIMEOUT_MS {1000U};

/* The update running when the test starts waiting may have finished its work already, so
 * the one after it is the first sure to have made every change */
static constexpr uint32_t UPDATES_FOR_FRESH_VARS {2U};

/* Written floats are whole numbers below 2^23, so value + 1 is exact */
static constexpr uint32_t FLOAT_VALUE_SHIFT {32U - 23U};

/* Polling mode can't use the blocking run functions, as nothing would update the Nodes.
 * Threaded mode uses both: polling functions with receive callbacks on another thread is
 * how the GUI runs the Hub. */
static constexpr UpdateCycleFunction_t POLLING_CYCLE_FUNCTIONS[]
{
  UPDATE_CYCLE_SYNC,
  UPDATE_CYCLE_ASYNC
};

static constexpr UpdateCycleFunction_t THREADED_CYCLE_FUNCTIONS[]
{
  UPDATE_CYCLE_SYNC,
  UPDATE_CYCLE_SYNC_BLOCKING,
  UPDATE_CYCLE_ASYNC,
  UPDATE_CYCLE_ASYNC_BLOCKING
};

namespace Types    = Atams::MapTest::BlockTypes;
namespace TypesNvm = Atams::MapTest::BlockTypesNvm;

static constexpr TestVarInfo_t TEST_VARS[NUMBER_OF_TEST_VARS]
{
  {Types::VAR_WRITE_UINT8,     Atams::TYPE_UINT8,  Types::DEFAULT_WRITE_UINT8    },
  {Types::VAR_WRITE_INT8,      Atams::TYPE_INT8,   Types::DEFAULT_WRITE_INT8     },
  {Types::VAR_WRITE_UINT16,    Atams::TYPE_UINT16, Types::DEFAULT_WRITE_UINT16   },
  {Types::VAR_WRITE_INT16,     Atams::TYPE_INT16,  Types::DEFAULT_WRITE_INT16    },
  {Types::VAR_WRITE_UINT32,    Atams::TYPE_UINT32, Types::DEFAULT_WRITE_UINT32   },
  {Types::VAR_WRITE_INT32,     Atams::TYPE_INT32,  Types::DEFAULT_WRITE_INT32    },
  {Types::VAR_WRITE_FLOAT,     Atams::TYPE_FLOAT,  Types::DEFAULT_WRITE_FLOAT    },
  {TypesNvm::VAR_WRITE_UINT8,  Atams::TYPE_UINT8,  TypesNvm::DEFAULT_WRITE_UINT8 },
  {TypesNvm::VAR_WRITE_INT8,   Atams::TYPE_INT8,   TypesNvm::DEFAULT_WRITE_INT8  },
  {TypesNvm::VAR_WRITE_UINT16, Atams::TYPE_UINT16, TypesNvm::DEFAULT_WRITE_UINT16},
  {TypesNvm::VAR_WRITE_INT16,  Atams::TYPE_INT16,  TypesNvm::DEFAULT_WRITE_INT16 },
  {TypesNvm::VAR_WRITE_UINT32, Atams::TYPE_UINT32, TypesNvm::DEFAULT_WRITE_UINT32},
  {TypesNvm::VAR_WRITE_INT32,  Atams::TYPE_INT32,  TypesNvm::DEFAULT_WRITE_INT32 },
  {TypesNvm::VAR_WRITE_FLOAT,  Atams::TYPE_FLOAT,  TypesNvm::DEFAULT_WRITE_FLOAT }
};

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

/**
 * @brief Fail the test with the cycle, run function, Node and variable, after printing
 *        the end of the traffic log, or writing it to a failure log file in an endless
 *        run. The variable is left out of the message when @p varID is
 *        @c Atams::VAR_ID_NULL.
 */
static void failInCycle(const CycleContext_t &context, const Atams::VarID_t varID, const char *failure)
{
  char message[256];

  if (varID == Atams::VAR_ID_NULL)
  {
    static_cast<void>(std::snprintf(message,
                                    sizeof(message),
                                    "Cycle %u (%s), Node index %u: %s",
                                    static_cast<unsigned int>(context.cycle),
                                    context.cycleFunctionName,
                                    static_cast<unsigned int>(context.nodeIndex),
                                    failure));
  }
  else
  {
    static_cast<void>(std::snprintf(message,
                                    sizeof(message),
                                    "Cycle %u (%s), Node index %u, var %u: %s",
                                    static_cast<unsigned int>(context.cycle),
                                    context.cycleFunctionName,
                                    static_cast<unsigned int>(context.nodeIndex),
                                    static_cast<unsigned int>(varID),
                                    failure));
  }

  if (context.endless)
  {
    AtamsTestHarness::writeFailureLog(context.logName, __FILE__, message, *context.routerPtr,
                                      ENDLESS_FAILURE_LOG_TRAFFIC_ENTRIES);
  }
  else
  {
    context.routerPtr->printTrafficLog(stdout, TRAFFIC_LOG_ENTRIES_ON_FAILURE);
  }

  HARNESS_FAIL(message);
}

/**
 * @brief Fail the test unless the update cycle completed, naming its final state and
 *        error.
 */
static void requireCycleComplete(const Atams::ProcessState_t  state,
                                 const Atams::Error_t         error,
                                 const CycleContext_t        &context)
{
  if (state == Atams::PROCESS_COMPLETE) return; /* Early Return */

  char failure[64];

  static_cast<void>(std::snprintf(failure,
                                  sizeof(failure),
                                  "Cycle did not complete (state %u, error %u)",
                                  static_cast<unsigned int>(state),
                                  static_cast<unsigned int>(error)));

  failInCycle(context, Atams::VAR_ID_NULL, failure);
}

static void requireInCycle(const bool           condition,
                           const CycleContext_t &context,
                           const Atams::VarID_t  varID,
                           const char           *failure)
{
  if (condition == false) failInCycle(context, varID, failure);
}

/**
 * @brief Fail the test unless a Node's error count is the count the test expects, naming the
 *        count and both values.
 */
static void requireErrorCountInCycle(const uint32_t        actualCount,
                                     const uint32_t        expectedCount,
                                     const CycleContext_t &context,
                                     const char           *countName)
{
  if (actualCount == expectedCount) return; /* Early Return */

  char failure[96];

  static_cast<void>(std::snprintf(failure,
                                  sizeof(failure),
                                  "%s %u, expected %u",
                                  countName,
                                  static_cast<unsigned int>(actualCount),
                                  static_cast<unsigned int>(expectedCount)));

  failInCycle(context, Atams::VAR_ID_NULL, failure);
}

/**
 * @brief Fail the test unless @p actualError is @p expectedError, naming the check and both errors.
 */
static void requireErrorInCycle(const Atams::Error_t  actualError,
                                const Atams::Error_t  expectedError,
                                const CycleContext_t &context,
                                const char           *check)
{
  if (actualError != expectedError)
  {
    char failure[192];

    static_cast<void>(std::snprintf(failure,
                                    sizeof(failure),
                                    "%s: got \"%s\", expected \"%s\"",
                                    check,
                                    Atams::getErrorString(actualError),
                                    Atams::getErrorString(expectedError)));

    failInCycle(context, Atams::VAR_ID_NULL, failure);
  }
}

/**
 * @brief Raw generator output cast to T. Floats are whole numbers, so value + 1 is exact.
 *        Raw output keeps the sequence the same with every standard library.
 */
template <typename T>
static T getRandomValue(std::mt19937 &random)
{
  const uint32_t bits {static_cast<uint32_t>(random())};

  if constexpr (std::is_floating_point_v<T>)
  {
    return (static_cast<T>(bits >> FLOAT_VALUE_SHIFT));
  }
  else
  {
    return (static_cast<T>(bits));
  }
}

/**
 * @brief Set a random value in the Hub Node's storage for the write request to send.
 *        The value always differs from the Node's, as the Node test app only sees a
 *        write that changes its value.
 */
template <typename T>
static void setRandomWriteValue(Atams::Node          &hubNode,
                                const TestVarInfo_t  &var,
                                TestVarState_t       &varState,
                                std::mt19937         &random,
                                const CycleContext_t &context)
{
  T value {getRandomValue<T>(random)};

  while (static_cast<double>(value) == varState.nodeValue) value = getRandomValue<T>(random);

  requireInCycle(hubNode.setVar(var.varID, value) == Atams::ERROR_NONE, context, var.varID, "setVar() failed");

  varState.nodeValue = static_cast<double>(AtamsTestHarness::getIncrementedValue(value));
}

template <typename T>
static void checkReadValue(Atams::Node          &hubNode,
                           const TestVarInfo_t  &var,
                           const TestVarState_t &varState,
                           const CycleContext_t &context)
{
  T value {};

  requireInCycle(hubNode.getVar(var.varID, value) == Atams::ERROR_NONE, context, var.varID, "getVar() failed");

  requireInCycle(static_cast<double>(value) == varState.nodeValue, context, var.varID, "Read value is not the written value + 1");
}

static void setRandomWriteValueOfType(Atams::Node          &hubNode,
                                      const TestVarInfo_t  &var,
                                      TestVarState_t       &varState,
                                      std::mt19937         &random,
                                      const CycleContext_t &context)
{
  switch (var.type)
  {
    case Atams::TYPE_UINT8:  setRandomWriteValue<uint8_t> (hubNode, var, varState, random, context); break;
    case Atams::TYPE_INT8:   setRandomWriteValue<int8_t>  (hubNode, var, varState, random, context); break;
    case Atams::TYPE_UINT16: setRandomWriteValue<uint16_t>(hubNode, var, varState, random, context); break;
    case Atams::TYPE_INT16:  setRandomWriteValue<int16_t> (hubNode, var, varState, random, context); break;
    case Atams::TYPE_UINT32: setRandomWriteValue<uint32_t>(hubNode, var, varState, random, context); break;
    case Atams::TYPE_INT32:  setRandomWriteValue<int32_t> (hubNode, var, varState, random, context); break;
    case Atams::TYPE_FLOAT:  setRandomWriteValue<float>   (hubNode, var, varState, random, context); break;
    default:                 failInCycle(context, var.varID, "Invalid test variable type");
  }
}

static void checkReadValueOfType(Atams::Node          &hubNode,
                                 const TestVarInfo_t  &var,
                                 const TestVarState_t &varState,
                                 const CycleContext_t &context)
{
  switch (var.type)
  {
    case Atams::TYPE_UINT8:  checkReadValue<uint8_t> (hubNode, var, varState, context); break;
    case Atams::TYPE_INT8:   checkReadValue<int8_t>  (hubNode, var, varState, context); break;
    case Atams::TYPE_UINT16: checkReadValue<uint16_t>(hubNode, var, varState, context); break;
    case Atams::TYPE_INT16:  checkReadValue<int16_t> (hubNode, var, varState, context); break;
    case Atams::TYPE_UINT32: checkReadValue<uint32_t>(hubNode, var, varState, context); break;
    case Atams::TYPE_INT32:  checkReadValue<int32_t> (hubNode, var, varState, context); break;
    case Atams::TYPE_FLOAT:  checkReadValue<float>   (hubNode, var, varState, context); break;
    default:                 failInCycle(context, var.varID, "Invalid test variable type");
  }
}

static uint8_t getTestVarLength(Atams::Node &hubNode, const Atams::VarID_t varID, const CycleContext_t &context)
{
  uint8_t varLength {0U};

  requireInCycle(hubNode.getVarLength(varID, varLength) == Atams::ERROR_NONE, context, varID, "getVarLength() failed");

  return (varLength);
}

/**
 * @brief Check the Hub Node's request patterns after a cycle: until-ack requests have
 *        ended, so remove them from the expected lengths; streams are unchanged.
 */
static void checkRequestPatternsAfterCycle(Atams::Node          &hubNode,
                                           TestNodeState_t      &nodeState,
                                           const CycleContext_t &context)
{
  for (uint16_t varIndex {0U}; varIndex < NUMBER_OF_TEST_VARS; varIndex++)
  {
    const Atams::VarID_t     varID     {TEST_VARS[varIndex].varID};
    TestVarState_t          &varState  {nodeState.vars[varIndex]};
    Atams::Access_t          access    {Atams::ACCESS_NONE};
    Atams::RequestPattern_t  pattern   {Atams::REQUEST_INACTIVE};
    const uint8_t            varLength {getTestVarLength(hubNode, varID, context)};

    requireInCycle(hubNode.getRequestPattern(varID, access, pattern) == Atams::ERROR_NONE,
                   context, varID, "getRequestPattern() failed");

    if (varState.pattern == Atams::REQUEST_UNTIL_ACK)
    {
      requireInCycle((access == Atams::ACCESS_NONE) && (pattern == Atams::REQUEST_INACTIVE),
                     context, varID, "Until-ack request not cleared");

      if (varState.access == Atams::ACCESS_WRITE)
      {
        nodeState.requestLength  -= (Atams::DATAGRAM_SIZE_HEADER + varLength);
        nodeState.responseLength -= Atams::DATAGRAM_SIZE_HEADER;
      }
      else
      {
        nodeState.requestLength  -= Atams::DATAGRAM_SIZE_HEADER;
        nodeState.responseLength -= (Atams::DATAGRAM_SIZE_HEADER + varLength);
      }
    }
    else
    {
      requireInCycle((access == varState.access) && (pattern == varState.pattern),
                     context, varID, "Request pattern changed by the cycle");
    }
  }
}

/**
 * @brief Check a failed Node cycle changed none of the Hub Node's request patterns:
 *        until-ack requests are kept, to be sent again next cycle.
 */
static void checkRequestPatternsUnchanged(Atams::Node           &hubNode,
                                          const TestNodeState_t &nodeState,
                                          const CycleContext_t  &context)
{
  for (uint16_t varIndex {0U}; varIndex < NUMBER_OF_TEST_VARS; varIndex++)
  {
    const Atams::VarID_t     varID    {TEST_VARS[varIndex].varID};
    const TestVarState_t    &varState {nodeState.vars[varIndex]};
    Atams::Access_t          access   {Atams::ACCESS_NONE};
    Atams::RequestPattern_t  pattern  {Atams::REQUEST_INACTIVE};

    requireInCycle(hubNode.getRequestPattern(varID, access, pattern) == Atams::ERROR_NONE,
                   context, varID, "getRequestPattern() failed");

    requireInCycle((access  == varState.access ) &&
                   (pattern == varState.pattern) ,
                   context, varID, "Request pattern changed by a failed Node cycle");
  }
}

/**
 * @return The error a Node aborts with for a content fault in its request.
 */
static Atams::Error_t getRequestContentFaultError(const AtamsTestHarness::Fault_t fault, const CycleContext_t &context)
{
  Atams::Error_t error {Atams::ERROR_NONE};

  switch (fault)
  {
    case AtamsTestHarness::FAULT_STRAY_BYTE:        error = Atams::ERROR_REQUEST_BUFFER_LENGTH;  break;
    case AtamsTestHarness::FAULT_BAD_VAR_ID:        error = Atams::ERROR_VAR_ID;                 break;
    case AtamsTestHarness::FAULT_BAD_ACCESS:        error = Atams::ERROR_ACCESS_INVALID;         break;
    case AtamsTestHarness::FAULT_BAD_COMMAND:       error = Atams::ERROR_ACCESS_INVALID;         break;
    case AtamsTestHarness::FAULT_RESPONSE_TOO_LONG: error = Atams::ERROR_RESPONSE_BUFFER_LENGTH; break;
    default: failInCycle(context, Atams::VAR_ID_NULL, "Request content fault with no expected error");
  }

  return (error);
}

/**
 * @return The bus error the Hub reports for a content fault in a Node's response.
 */
static Atams::Error_t getResponseContentFaultError(const AtamsTestHarness::Fault_t fault, const CycleContext_t &context)
{
  Atams::Error_t error {Atams::ERROR_NONE};

  switch (fault)
  {
    case AtamsTestHarness::FAULT_STRAY_BYTE:  error = Atams::ERROR_RESPONSE_BUFFER_LENGTH;  break;
    case AtamsTestHarness::FAULT_BAD_VAR_ID:  error = Atams::ERROR_VAR_ID;                  break;
    case AtamsTestHarness::FAULT_BAD_ACCESS:  error = Atams::ERROR_ACCESS_INVALID;          break;
    case AtamsTestHarness::FAULT_BAD_COMMAND: error = Atams::ERROR_ACCESS_RESPONSE_INVALID; break;
    default: failInCycle(context, Atams::VAR_ID_NULL, "Response content fault with no expected error");
  }

  return (error);
}

/**
 * @return The var ID a Node's abort names for a content fault in its request: the var of
 *         the datagram the fault added, or VAR_ID_NULL for faults about the whole packet.
 */
static Atams::VarID_t getRequestContentFaultAbortVarID(const AtamsTestHarness::InjectedFault_t &injectedFault)
{
  const bool namesVar {(injectedFault.fault == AtamsTestHarness::FAULT_BAD_VAR_ID ) ||
                       (injectedFault.fault == AtamsTestHarness::FAULT_BAD_ACCESS ) ||
                       (injectedFault.fault == AtamsTestHarness::FAULT_BAD_COMMAND) };

  return (namesVar ? static_cast<Atams::VarID_t>(injectedFault.varID) : Atams::VAR_ID_NULL);
}

static void setAbortExpected(ExpectedNodeResult_t &expected, const Atams::Error_t abortError, const Atams::VarID_t abortVarID)
{
  expected.busError     = Atams::ERROR_ABORTED_RESPONSE;
  expected.abortDetails = {abortVarID, abortError};
}

/**
 * @brief Increment the expected error count of each Node whose MAX_BUS_PACKET_SIZE the
 *        corrupt packet fits in.
 *
 * @details Every Node hears every packet, whoever it was for, its own included. A Node
 *          rejects a packet longer than its MAX_BUS_PACKET_SIZE before decoding it, so
 *          does not count it as a CRC or framing error.
 *
 * @param errorCounts Each Node's expected CRC or framing error count, by Node index.
 */
static void incrementErrorCountsIfLengthValid(const AtamsTestHarness::InjectedFault_t &injectedFault,
                                              std::vector<uint32_t>                   &errorCounts)
{
  for (uint16_t nodeIndex {0U}; nodeIndex < NUMBER_OF_TEST_NODES; nodeIndex++)
  {
    if (injectedFault.transmittedLength <= getTestNodes()[nodeIndex]->maxBusPacketSize) errorCounts[nodeIndex]++;
  }
}

/**
 * @brief Work out what each Node's cycle should give from the faults injected in it, and
 *        count the packets among them that each Node counts as a CRC or framing error.
 *
 * @details Goes through the faults the router injected this cycle and decides, for each
 *          Node, the bus error the Hub should report and whether the Node should have
 *          applied its request. A SYNC packet fault affects every Node; any other fault
 *          affects only the Node its packet was for. Faults that stop a packet arriving
 *          give a timeout, content faults give the error of the check that rejects the
 *          packet, and duplicated packets change nothing. The previous cycle's SYNC packet
 *          fault is needed because a request it left unprocessed can still run this cycle.
 *
 * @param previousSyncPacketFaulted True if the previous cycle's SYNC packet was faulted.
 * @param expectedResults           Set to each Node's expected result, by Node index.
 * @param crcErrorPacketCounts      Each Node's expected CRC error count, by Node index, increased by the corrupt
 *                                  CRC packets that fit its MAX_BUS_PACKET_SIZE.
 * @param framingErrorPacketCounts  Each Node's expected COBS error count, by Node index, increased by the corrupt
 *                                  COBS and cut short packets that fit its MAX_BUS_PACKET_SIZE.
 * @param syncPacketFaulted         Set to true if this cycle's SYNC packet was faulted.
 */
static void getExpectedResults(const std::vector<AtamsTestHarness::InjectedFault_t> &injectedFaults,
                               const CycleContext_t                                 &context,
                               const bool                                            previousSyncPacketFaulted,
                               std::vector<ExpectedNodeResult_t>                    &expectedResults,
                               std::vector<uint32_t>                                &crcErrorPacketCounts,
                               std::vector<uint32_t>                                &framingErrorPacketCounts,
                               bool                                                 &syncPacketFaulted)
{
  AtamsTestHarness::Fault_t syncPacketFault                 {AtamsTestHarness::FAULT_NONE};
  std::vector<bool>         timedOut                        (NUMBER_OF_TEST_NODES, false);
  std::vector<bool>         abortFailed                     (NUMBER_OF_TEST_NODES, false);
  std::vector<bool>         requestSyncedGivenPreviousCount (NUMBER_OF_TEST_NODES, false);
  std::vector<bool>         requestSyncedLost               (NUMBER_OF_TEST_NODES, false);

  expectedResults.assign(NUMBER_OF_TEST_NODES, ExpectedNodeResult_t{});

  for (const AtamsTestHarness::InjectedFault_t &injectedFault : injectedFaults)
  {
    if (injectedFault.fault == AtamsTestHarness::FAULT_DUPLICATE) continue;

    const bool framingFault {(injectedFault.fault == AtamsTestHarness::FAULT_CORRUPT_COBS) ||
                             (injectedFault.fault == AtamsTestHarness::FAULT_TOO_SHORT   ) };

    if (injectedFault.fault == AtamsTestHarness::FAULT_CORRUPT_CRC) incrementErrorCountsIfLengthValid(injectedFault, crcErrorPacketCounts);
    if (framingFault)                                               incrementErrorCountsIfLengthValid(injectedFault, framingErrorPacketCounts);

    if (injectedFault.messageType == Atams::MESSAGE_SYNC)
    {
      syncPacketFault = injectedFault.fault;
    }
    else
    {
      const uint16_t nodeIndex {static_cast<uint16_t>(injectedFault.nodeID - FIRST_TEST_NODE_ID)};

      requireInCycle((injectedFault.nodeID >= FIRST_TEST_NODE_ID) && (nodeIndex < NUMBER_OF_TEST_NODES),
                     context, Atams::VAR_ID_NULL, "Faulted packet has an unknown Node ID");

      ExpectedNodeResult_t &expected     {expectedResults[nodeIndex]};
      const bool            contentFault {AtamsTestHarness::isContentFault(injectedFault.fault)};

      switch (injectedFault.messageType)
      {
        case Atams::MESSAGE_REQUEST:
          if (contentFault) setAbortExpected(expected,
                                             getRequestContentFaultError(injectedFault.fault, context),
                                             getRequestContentFaultAbortVarID(injectedFault));
          else              timedOut[nodeIndex] = true;

          expected.requestApplied = (injectedFault.fault == AtamsTestHarness::FAULT_SYNC_COUNT);
          break;

        case Atams::MESSAGE_REQUEST_SYNCED:
          if (contentFault) setAbortExpected(expected,
                                             getRequestContentFaultError(injectedFault.fault, context),
                                             getRequestContentFaultAbortVarID(injectedFault));
          else              setAbortExpected(expected, Atams::ERROR_SYNC_COUNT, Atams::VAR_ID_NULL);

          expected.requestApplied                    = false;
          requestSyncedGivenPreviousCount[nodeIndex] = (injectedFault.fault == AtamsTestHarness::FAULT_SYNC_COUNT);
          requestSyncedLost[nodeIndex]               = (contentFault == false);
          break;

        case Atams::MESSAGE_RESPONSE:
          if (contentFault) expected.busError  = getResponseContentFaultError(injectedFault.fault, context);
          else              timedOut[nodeIndex] = true;
          break;

        case Atams::MESSAGE_ABORT_RESPONSE:
          if (contentFault) abortFailed[nodeIndex] = true;
          else              timedOut[nodeIndex]    = true;
          break;

        default:
          failInCycle(context, Atams::VAR_ID_NULL, "Fault injected into an unexpected message type");
          break;
      }
    }
  }

  syncPacketFaulted = (syncPacketFault != AtamsTestHarness::FAULT_NONE);

  for (uint16_t nodeIndex {0U}; nodeIndex < NUMBER_OF_TEST_NODES; nodeIndex++)
  {
    ExpectedNodeResult_t &expected {expectedResults[nodeIndex]};

    const bool syncCountsMatch       {(syncPacketFault == AtamsTestHarness::FAULT_SYNC_COUNT) &&
                                      requestSyncedGivenPreviousCount[nodeIndex]               };
    const bool leftoverRequestMayRun {previousSyncPacketFaulted                               &&
                                      (syncPacketFault == AtamsTestHarness::FAULT_SYNC_COUNT) &&
                                      requestSyncedLost[nodeIndex]                             };

    if (syncPacketFaulted) expected.requestApplied = (syncCountsMatch || leftoverRequestMayRun);

    if      (syncPacketFaulted || timedOut[nodeIndex]) expected.busError = Atams::ERROR_RESPONSE_TIMEOUT;
    else if (abortFailed[nodeIndex])                   expected.busError = Atams::ERROR_ABORT_FAILURE;
  }
}

/**
 * @return The first expected bus error in Node order, which is the error
 *         Bus::processResponseBuffers() returns.
 */
static Atams::Error_t getFirstExpectedBusError(const std::vector<ExpectedNodeResult_t> &expectedResults)
{
  Atams::Error_t firstError {Atams::ERROR_NONE};

  for (const ExpectedNodeResult_t &expected : expectedResults)
  {
    if (firstError == Atams::ERROR_NONE) firstError = expected.busError;
  }

  return (firstError);
}

/**
 * @brief Raw bits of one Hub Node variable, in the low bytes of a uint32_t.
 */
template <typename T>
static uint32_t getHubVarBits(Atams::Node &hubNode, const Atams::VarID_t varID, const CycleContext_t &context)
{
  T        value   {};
  uint32_t varBits {0U};

  requireInCycle(hubNode.getVar(varID, value) == Atams::ERROR_NONE, context, varID, "Hub getVar() failed");

  std::memcpy(&varBits, &value, sizeof(value));

  return (varBits);
}

static uint32_t getHubVarBitsOfType(Atams::Node &hubNode, const Atams::VarID_t varID, const CycleContext_t &context)
{
  uint32_t varBits {0U};

  switch (Atams::MapTest::hubMemoryMap.sharedMap.varInfoList[varID].type)
  {
    case Atams::TYPE_UINT8:  varBits = getHubVarBits<uint8_t> (hubNode, varID, context); break;
    case Atams::TYPE_INT8:   varBits = getHubVarBits<int8_t>  (hubNode, varID, context); break;
    case Atams::TYPE_UINT16: varBits = getHubVarBits<uint16_t>(hubNode, varID, context); break;
    case Atams::TYPE_INT16:  varBits = getHubVarBits<int16_t> (hubNode, varID, context); break;
    case Atams::TYPE_UINT32: varBits = getHubVarBits<uint32_t>(hubNode, varID, context); break;
    case Atams::TYPE_INT32:  varBits = getHubVarBits<int32_t> (hubNode, varID, context); break;
    case Atams::TYPE_FLOAT:  varBits = getHubVarBits<float>   (hubNode, varID, context); break;
    default:                 failInCycle(context, varID, "Invalid Hub variable type");
  }

  return (varBits);
}

/**
 * @brief Step until the Node has run a whole update call that started after this call
 *        did, so every change from the last cycle, the Node test app's included, has been
 *        made, then get the Node's vars.
 */
static void getFreshNodeVarBits(AtamsTestHarness::StepLoop &loop,
                                const TestNodeInterface_t  &testNode,
                                std::vector<uint32_t>      &varBits,
                                const CycleContext_t       &context)
{
  const uint32_t                   startCount {testNode.getUpdateCount()};
  const AtamsTestHarness::Deadline deadline   (NODE_UPDATE_TIMEOUT_MS);

  while ((testNode.getUpdateCount() - startCount) < UPDATES_FOR_FRESH_VARS)
  {
    requireInCycle(!deadline.expired(), context, Atams::VAR_ID_NULL, "Node update did not finish");

    loop.step();
  }

  requireInCycle(testNode.getAllVarBits(varBits) == Atams::ERROR_NONE,
                 context, Atams::VAR_ID_NULL, "Node getVar() failed reading every var");
}

static void takeNodeSnapshot(Atams::Node                &hubNode,
                             const TestNodeInterface_t  &testNode,
                             AtamsTestHarness::StepLoop &loop,
                             NodeSnapshot               &snapshot,
                             const CycleContext_t       &context)
{
  const uint16_t hubVarCount {Atams::MapTest::hubMemoryMap.sharedMap.varInfoListLength};

  getFreshNodeVarBits(loop, testNode, snapshot.nodeVarBits, context);

  snapshot.configurationEntryCount = testNode.getConfigurationEntryCount();

  snapshot.hubVarBits.assign(hubVarCount, 0U);

  for (uint16_t varIndex {0U}; varIndex < hubVarCount; varIndex++)
  {
    snapshot.hubVarBits[varIndex] = getHubVarBitsOfType(hubNode, static_cast<Atams::VarID_t>(varIndex), context);
  }

  for (uint16_t varIndex {0U}; varIndex < NUMBER_OF_TEST_VARS; varIndex++)
  {
    const Atams::VarID_t varID {TEST_VARS[varIndex].varID};
    bool                 dataReady   {false};
    bool                 writeAcked  {false};

    requireInCycle(hubNode.isDataReady (varID, dataReady ) == Atams::ERROR_NONE, context, varID, "isDataReady() failed");
    requireInCycle(hubNode.isWriteAcked(varID, writeAcked) == Atams::ERROR_NONE, context, varID, "isWriteAcked() failed");

    snapshot.hubDataReady [varIndex] = dataReady;
    snapshot.hubWriteAcked[varIndex] = writeAcked;
  }
}

/**
 * @brief Check a failed Node cycle changed nothing the Hub keeps for the Node, and, when
 *        the faults stopped the Node applying its request, nothing the Node holds.
 *
 * @note  The Node's CRC and COBS error counts are left out: every Node counts the corrupt
 *        packets it hears that fit its packet size, whoever they were for. They are checked
 *        against the Node's totals for the run before each faulted cycle and after the last.
 */
static void checkFailedNodeUnchanged(Atams::Node                &hubNode,
                                     const TestNodeInterface_t  &testNode,
                                     AtamsTestHarness::StepLoop &loop,
                                     const NodeSnapshot         &snapshot,
                                     const ExpectedNodeResult_t &expected,
                                     const CycleContext_t       &context)
{
  if (expected.busError == Atams::ERROR_NONE) return; /* Early Return */

  for (uint16_t varIndex {0U}; varIndex < snapshot.hubVarBits.size(); varIndex++)
  {
    const Atams::VarID_t varID {static_cast<Atams::VarID_t>(varIndex)};

    requireInCycle(getHubVarBitsOfType(hubNode, varID, context) == snapshot.hubVarBits[varIndex],
                   context, varID, "Hub var changed by a failed Node cycle");
  }

  for (uint16_t varIndex {0U}; varIndex < NUMBER_OF_TEST_VARS; varIndex++)
  {
    const Atams::VarID_t varID {TEST_VARS[varIndex].varID};
    bool                 dataReady   {false};
    bool                 writeAcked  {false};

    requireInCycle(hubNode.isDataReady (varID, dataReady ) == Atams::ERROR_NONE, context, varID, "isDataReady() failed");
    requireInCycle(hubNode.isWriteAcked(varID, writeAcked) == Atams::ERROR_NONE, context, varID, "isWriteAcked() failed");

    requireInCycle((dataReady  == snapshot.hubDataReady [varIndex]) &&
                   (writeAcked == snapshot.hubWriteAcked[varIndex]) ,
                   context, varID, "Hub data ready or write ack changed by a failed Node cycle");
  }

  if (expected.requestApplied) return; /* Early Return */

  std::vector<uint32_t> nodeVarBits;

  getFreshNodeVarBits(loop, testNode, nodeVarBits, context);

  requireInCycle(nodeVarBits.size() == snapshot.nodeVarBits.size(), context, Atams::VAR_ID_NULL, "Node var count changed");

  for (uint16_t varIndex {0U}; varIndex < nodeVarBits.size(); varIndex++)
  {
    const Atams::VarID_t varID {static_cast<Atams::VarID_t>(varIndex)};

    const bool errorCount {(varID == Atams::BlockUniversal::VAR_CRC_ERROR_COUNT ) ||
                           (varID == Atams::BlockUniversal::VAR_COBS_ERROR_COUNT) };

    requireInCycle(errorCount || (nodeVarBits[varIndex] == snapshot.nodeVarBits[varIndex]),
                   context, varID, "Node var changed although the Node did not apply its request");
  }
}

/**
 * @brief Check the Node did not enter the configuration state during the cycle: the cycles
 *        run no config process, so an entry means a faulted packet started one.
 */
static void checkNoConfigurationEntry(const TestNodeInterface_t &testNode,
                                      const NodeSnapshot        &snapshot,
                                      const CycleContext_t      &context)
{
  requireInCycle(testNode.getConfigurationEntryCount() == snapshot.configurationEntryCount,
                 context, Atams::VAR_ID_NULL, "Node entered the configuration state during a cycle");
}

/**
 * @brief Add one cycle's injected faults to the run's fault counts.
 */
static void countInjectedFaults(const std::vector<AtamsTestHarness::InjectedFault_t> &injectedFaults,
                                FaultCounts_t                                        &faultCounts)
{
  for (const AtamsTestHarness::InjectedFault_t &injectedFault : injectedFaults)
  {
    if ((injectedFault.fault       < AtamsTestHarness::NUMBER_OF_FAULTS) &&
        (injectedFault.messageType < Atams::NUMBER_OF_MESSAGE_TYPES    ) )
    {
      faultCounts[injectedFault.fault][injectedFault.messageType]++;
    }
  }
}

/**
 * @brief Check every fault type hit every packet type at least MIN_FAULTS_PER_PACKET_TYPE
 *        times, printing each that didn't, then print the lowest count to show the margin.
 *        Fails if the random faults stop reaching a packet type, e.g. after a new fault or
 *        packet type is added or the cycle count or fault chance changes.
 */
static void checkFaultCoverage(const FaultCounts_t &faultCounts)
{
  bool     allCovered        {true};
  uint32_t lowestFaultCount  {UINT32_MAX};
  uint8_t  lowestFault       {AtamsTestHarness::FAULT_NONE};
  uint8_t  lowestMessageType {Atams::MESSAGE_UNKNOWN};

  for (uint8_t fault {AtamsTestHarness::FAULT_NONE + 1U}; fault < AtamsTestHarness::NUMBER_OF_FAULTS; fault++)
  {
    /* The test never sends MESSAGE_UNKNOWN */
    for (uint8_t messageType {Atams::MESSAGE_UNKNOWN + 1U}; messageType < Atams::NUMBER_OF_MESSAGE_TYPES; messageType++)
    {
      const uint32_t faultCount {faultCounts[fault][messageType]};

      /* The router never puts a fault on a packet type it doesn't apply to */
      const bool applicable {AtamsTestHarness::isFaultApplicable(static_cast<AtamsTestHarness::Fault_t>(fault), messageType)};

      if (applicable && (faultCount < MIN_FAULTS_PER_PACKET_TYPE))
      {
        std::printf("Fault coverage: fault \"%s\" hit %s packets %u times, fewer than %u\n",
                    AtamsTestHarness::getFaultName(static_cast<AtamsTestHarness::Fault_t>(fault)),
                    Atams::getMessageTypeString(static_cast<Atams::MessageType_t>(messageType)),
                    static_cast<unsigned int>(faultCount),
                    static_cast<unsigned int>(MIN_FAULTS_PER_PACKET_TYPE));

        allCovered = false;
      }

      if (applicable && (faultCount < lowestFaultCount))
      {
        lowestFaultCount  = faultCount;
        lowestFault       = fault;
        lowestMessageType = messageType;
      }
    }
  }

  std::printf("Fault coverage: lowest %u (fault \"%s\", %s packets), minimum %u\n",
              static_cast<unsigned int>(lowestFaultCount),
              AtamsTestHarness::getFaultName(static_cast<AtamsTestHarness::Fault_t>(lowestFault)),
              Atams::getMessageTypeString(static_cast<Atams::MessageType_t>(lowestMessageType)),
              static_cast<unsigned int>(MIN_FAULTS_PER_PACKET_TYPE));

  HARNESS_CHECK(allCovered);
}

static void checkPacketLengths(Atams::Node          &hubNode,
                               const TestNodeState_t &nodeState,
                               const CycleContext_t &context,
                               const Atams::VarID_t  varID)
{
  requireInCycle(hubNode.getRequestPacketLength() == nodeState.requestLength,
                 context, varID, "Request packet length mismatch");

  requireInCycle(hubNode.getExpectedResponseLength() == nodeState.responseLength,
                 context, varID, "Expected response length mismatch");

  requireInCycle(hubNode.getWriteListLength() == nodeState.writeListLength,
                 context, varID, "Write list length mismatch");
}

/**
 * @brief An idle variable may start a write with a random request pattern, if the write
 *        and the read after it fit the Node's packet limit.
 */
static void startRandomWrite(Atams::Node          &hubNode,
                             TestNodeState_t      &nodeState,
                             const uint16_t        varIndex,
                             std::mt19937         &random,
                             const CycleContext_t &context)
{
  const TestVarInfo_t     &var       {TEST_VARS[varIndex]};
  TestVarState_t          &varState  {nodeState.vars[varIndex]};
  const uint8_t            varLength {getTestVarLength(hubNode, var.varID, context)};
  const uint16_t           reserve   {static_cast<uint16_t>(Atams::DATAGRAM_SIZE_HEADER + varLength)};
  const Atams::RequestPattern_t pattern
  {
    static_cast<Atams::RequestPattern_t>(static_cast<uint32_t>(random()) % Atams::NUMBER_OF_REQUEST_PATTERNS)
  };

  if (pattern == Atams::REQUEST_INACTIVE) return; /* Early Return - Stays idle */

  if ((nodeState.reservedLength + reserve) > hubNode.getEffectivePacketLimit()) return; /* Early Return - No room */

  bool ackReceived {true};

  static_cast<void>(hubNode.isWriteAcked(var.varID, ackReceived));

  requireInCycle(ackReceived == false, context, var.varID, "Write ack not cleared before a new write");

  setRandomWriteValueOfType(hubNode, var, varState, random, context);

  requireInCycle(hubNode.setRequestPattern(var.varID, Atams::ACCESS_WRITE, pattern) == Atams::ERROR_NONE,
                 context, var.varID, "setRequestPattern() write failed");

  nodeState.requestLength  += (Atams::DATAGRAM_SIZE_HEADER + varLength);
  nodeState.responseLength += Atams::DATAGRAM_SIZE_HEADER;
  nodeState.reservedLength += reserve;

  if (pattern == Atams::REQUEST_STREAM) nodeState.writeListLength++;

  varState.access  = Atams::ACCESS_WRITE;
  varState.pattern = pattern;
}

/**
 * @brief A variable written last cycle must be acked; change it to a read of the same
 *        variable with a random request pattern.
 */
static void startRandomRead(Atams::Node          &hubNode,
                            TestNodeState_t      &nodeState,
                            const uint16_t        varIndex,
                            std::mt19937         &random,
                            const CycleContext_t &context)
{
  const TestVarInfo_t &var       {TEST_VARS[varIndex]};
  TestVarState_t      &varState  {nodeState.vars[varIndex]};
  const uint8_t        varLength {getTestVarLength(hubNode, var.varID, context)};
  bool                 ackReceived  {false};
  bool                 newDataReady {true};

  static_cast<void>(hubNode.isWriteAcked(var.varID, ackReceived));

  requireInCycle(ackReceived, context, var.varID, "Write not acked");

  static_cast<void>(hubNode.clearWriteAck(var.varID));

  static_cast<void>(hubNode.isDataReady(var.varID, newDataReady));

  requireInCycle(newDataReady == false, context, var.varID, "Data ready set before the read");

  const Atams::RequestPattern_t pattern
  {
    ((static_cast<uint32_t>(random()) % 2U) == 0U) ? Atams::REQUEST_STREAM : Atams::REQUEST_UNTIL_ACK
  };

  requireInCycle(hubNode.setRequestPattern(var.varID, Atams::ACCESS_READ, pattern) == Atams::ERROR_NONE,
                 context, var.varID, "setRequestPattern() read failed");

  if (varState.pattern == Atams::REQUEST_STREAM)
  {
    /* The write datagram becomes a read datagram in place */
    nodeState.requestLength  -= varLength;
    nodeState.responseLength += varLength;
    nodeState.writeListLength--;
  }
  else
  {
    /* The until-ack write datagram has gone, so a read datagram is added */
    nodeState.requestLength  += Atams::DATAGRAM_SIZE_HEADER;
    nodeState.responseLength += (Atams::DATAGRAM_SIZE_HEADER + varLength);
  }

  varState.access  = Atams::ACCESS_READ;
  varState.pattern = pattern;
}

/**
 * @brief A variable read last cycle must have new data equal to the written value + 1;
 *        stop a read stream and return the variable to idle.
 */
static void finishRead(Atams::Node          &hubNode,
                       TestNodeState_t      &nodeState,
                       const uint16_t        varIndex,
                       const CycleContext_t &context)
{
  const TestVarInfo_t &var          {TEST_VARS[varIndex]};
  TestVarState_t      &varState     {nodeState.vars[varIndex]};
  const uint8_t        varLength    {getTestVarLength(hubNode, var.varID, context)};
  bool                 newDataReady {false};

  static_cast<void>(hubNode.isDataReady(var.varID, newDataReady));

  requireInCycle(newDataReady, context, var.varID, "Read data not ready");

  static_cast<void>(hubNode.clearDataReady(var.varID));

  checkReadValueOfType(hubNode, var, varState, context);

  if (varState.pattern == Atams::REQUEST_STREAM)
  {
    requireInCycle(hubNode.setRequestPattern(var.varID, Atams::ACCESS_NONE, Atams::REQUEST_INACTIVE) == Atams::ERROR_NONE,
                   context, var.varID, "setRequestPattern() stop failed");

    nodeState.requestLength  -= Atams::DATAGRAM_SIZE_HEADER;
    nodeState.responseLength -= (Atams::DATAGRAM_SIZE_HEADER + varLength);
  }

  nodeState.reservedLength -= static_cast<uint16_t>(Atams::DATAGRAM_SIZE_HEADER + varLength);

  varState.access  = Atams::ACCESS_NONE;
  varState.pattern = Atams::REQUEST_INACTIVE;
}

/**
 * @brief Check one Hub Node's results from the last cycle and set up its requests for the
 *        next: each variable moves one step along IDLE -> WRITE -> READ -> IDLE. A Node
 *        whose last cycle failed stays where it is, to send the same requests again.
 */
static void updateTestNode(Atams::Node                &hubNode,
                           TestNodeState_t            &nodeState,
                           const ExpectedNodeResult_t &expected,
                           std::mt19937               &random,
                           const CycleContext_t       &context)
{
  requireErrorInCycle(hubNode.getBusError(), expected.busError, context, "Hub Node bus error");

  if (expected.busError == Atams::ERROR_ABORTED_RESPONSE)
  {
    const Atams::AbortedResponseDetails_t abortDetails {hubNode.getAbortedResponseDetails()};

    requireErrorInCycle(abortDetails.error, expected.abortDetails.error, context, "Aborted response error");
    requireInCycle(abortDetails.varID == expected.abortDetails.varID, context, abortDetails.varID, "Aborted response var ID");
  }

  if (expected.busError == Atams::ERROR_NONE)
  {
    checkRequestPatternsAfterCycle(hubNode, nodeState, context);

    checkPacketLengths(hubNode, nodeState, context, Atams::VAR_ID_NULL);

    for (uint16_t varIndex {0U}; varIndex < NUMBER_OF_TEST_VARS; varIndex++)
    {
      switch (nodeState.vars[varIndex].access)
      {
        case Atams::ACCESS_NONE:  startRandomWrite(hubNode, nodeState, varIndex, random, context); break;
        case Atams::ACCESS_WRITE: startRandomRead (hubNode, nodeState, varIndex, random, context); break;
        case Atams::ACCESS_READ:  finishRead      (hubNode, nodeState, varIndex, context);         break;
        default: failInCycle(context, TEST_VARS[varIndex].varID, "Invalid test access state");
      }

      checkPacketLengths(hubNode, nodeState, context, TEST_VARS[varIndex].varID);
    }
  }
  else
  {
    checkRequestPatternsUnchanged(hubNode, nodeState, context);

    checkPacketLengths(hubNode, nodeState, context, Atams::VAR_ID_NULL);
  }
}

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief Random writes and read-backs on every test Node, across the update cycle run
 *        functions in turn, with random injected faults. Every cycle completes, each
 *        Node reports exactly the bus error its faults cause, failed Nodes retry their
 *        requests, and each Node's CRC error count rises by the corrupt packets only.
 */
void testUpdateCycleRandom(const AtamsTestHarness::Mode_t mode)
{
  AtamsTestHarness::Router     router;
  Atams::Bus                   bus(addHubDevice(router));
  std::vector<Atams::Node>     hubNodes(NUMBER_OF_TEST_NODES);
  AtamsTestHarness::StepLoop   loop(router, mode);
  std::vector<TestNodeState_t> nodeStates(NUMBER_OF_TEST_NODES);
  std::mt19937                 random(RANDOM_SEED);
  Atams::Error_t               error {Atams::ERROR_NONE};

  const bool threaded {mode == AtamsTestHarness::MODE_THREADED};

  const UpdateCycleFunction_t *cycleFunctions     {threaded ? THREADED_CYCLE_FUNCTIONS : POLLING_CYCLE_FUNCTIONS};
  const uint32_t               cycleFunctionCount
  {
    static_cast<uint32_t>(threaded ? std::size(THREADED_CYCLE_FUNCTIONS) : std::size(POLLING_CYCLE_FUNCTIONS))
  };

  HARNESS_REQUIRE(router.setChunking(true, CHUNKING_SEED, MAX_CHUNK_LENGTH));

  const TestNodeDevices_t devices {addTestNodes(router, loop, NUMBER_OF_TEST_NODES)};

  loop.start();

  configureTestNodes(router, loop, bus, devices, hubNodes, Atams::MapTest::hubMemoryMap);

  HARNESS_REQUIRE_EQ(runBusInit(bus, loop, error), Atams::PROCESS_COMPLETE);
  HARNESS_REQUIRE_EQ(error, Atams::ERROR_NONE);

  setRouterContentFaultInfo(router);

  for (uint16_t nodeIndex {0U}; nodeIndex < NUMBER_OF_TEST_NODES; nodeIndex++)
  {
    const TestNodeInterface_t &testNode  {*getTestNodes()[nodeIndex]};
    TestNodeState_t           &nodeState {nodeStates[nodeIndex]};

    for (uint16_t varIndex {0U}; varIndex < NUMBER_OF_TEST_VARS; varIndex++)
    {
      nodeState.vars[varIndex].nodeValue = TEST_VARS[varIndex].defaultValue;
    }

    /* Setup can count errors by design: in threaded mode a Node stops receiving during the
     * config process's NVM store, and may restart part way through a packet */
    HARNESS_REQUIRE_EQ(testNode.getVarUint32(Atams::BlockUniversal::VAR_CRC_ERROR_COUNT,  nodeState.expectedCrcErrorCount),
                       Atams::ERROR_NONE);
    HARNESS_REQUIRE_EQ(testNode.getVarUint32(Atams::BlockUniversal::VAR_COBS_ERROR_COUNT, nodeState.expectedCobsErrorCount),
                       Atams::ERROR_NONE);
  }

  const bool endless {((ENDLESS_MODE == ENDLESS_POLLING ) && !threaded) ||
                      ((ENDLESS_MODE == ENDLESS_THREADED) &&  threaded) };

  const char *logName {threaded ? "UpdateCycleRandomThreaded" : "UpdateCycleRandomPolling"};

  CycleContext_t                    context                   {&router, 0U, "none", 0U, endless, logName};
  std::vector<ExpectedNodeResult_t> expectedResults           (NUMBER_OF_TEST_NODES);
  std::vector<NodeSnapshot>         snapshots                 (NUMBER_OF_TEST_NODES);
  std::vector<uint32_t>             crcErrorPacketCounts      (NUMBER_OF_TEST_NODES, 0U);
  std::vector<uint32_t>             framingErrorPacketCounts  (NUMBER_OF_TEST_NODES, 0U);
  bool                              previousSyncPacketFaulted {false};
  FaultCounts_t                     faultCounts               {};

  const uint32_t firstFaultedCycle {endless ? 1U : (UPDATE_CYCLE_COUNT + 1U)};

  uint64_t injectedFaultCount {0U};

  const uint32_t runStartMs            {AtamsTestHarness::getMillis()};
  uint32_t       progressPeriodStartMs {runStartMs};

  for (uint32_t cycle {1U}; endless || (cycle <= (TOTAL_CYCLE_COUNT + 1U)); cycle++)
  {
    for (uint16_t nodeIndex {0U}; nodeIndex < NUMBER_OF_TEST_NODES; nodeIndex++)
    {
      context.nodeIndex = nodeIndex;

      updateTestNode(hubNodes[nodeIndex], nodeStates[nodeIndex], expectedResults[nodeIndex], random, context);
    }

    if (endless && ((cycle % ENDLESS_PROGRESS_PERIOD_CYCLES) == 0U))
    {
      const uint32_t nowMs                {AtamsTestHarness::getMillis()};
      const double   elapsedSeconds       {static_cast<double>(nowMs - runStartMs) / MS_PER_SECOND};
      const double   periodElapsedSeconds {static_cast<double>(nowMs - progressPeriodStartMs) / MS_PER_SECOND};
      const double   periodCyclesPerSecond
      {
        (periodElapsedSeconds > 0.0) ? (static_cast<double>(ENDLESS_PROGRESS_PERIOD_CYCLES) / periodElapsedSeconds) : 0.0
      };

      progressPeriodStartMs = nowMs;

      std::printf("Endless run: cycle %u, %.1f min, %.0f cycles/s, "
                  "%u bus transmissions, %llu faults injected\n",
                  static_cast<unsigned int>(cycle),
                  elapsedSeconds / SECONDS_PER_MINUTE,
                  periodCyclesPerSecond,
                  static_cast<unsigned int>(router.getTransmissionCount()),
                  static_cast<unsigned long long>(injectedFaultCount));
      static_cast<void>(std::fflush(stdout));
    }

    /* Fault free cycles first, then faulted cycles */
    if (cycle == firstFaultedCycle) HARNESS_REQUIRE(router.setFaultInjection(true, FAULT_CHANCE_PERCENT));

    const bool                  faultedCycle  {cycle >= firstFaultedCycle};
    const UpdateCycleFunction_t cycleFunction {cycleFunctions[(cycle - 1U) % cycleFunctionCount]};

    for (uint16_t nodeIndex {0U}; faultedCycle && (nodeIndex < NUMBER_OF_TEST_NODES); nodeIndex++)
    {
      context.nodeIndex = nodeIndex;

      takeNodeSnapshot(hubNodes[nodeIndex], *getTestNodes()[nodeIndex], loop, snapshots[nodeIndex], context);

      requireErrorCountInCycle(snapshots[nodeIndex].nodeVarBits[Atams::BlockUniversal::VAR_CRC_ERROR_COUNT],
                               nodeStates[nodeIndex].expectedCrcErrorCount + crcErrorPacketCounts[nodeIndex],
                               context, "CRC error count");
      requireErrorCountInCycle(snapshots[nodeIndex].nodeVarBits[Atams::BlockUniversal::VAR_COBS_ERROR_COUNT],
                               nodeStates[nodeIndex].expectedCobsErrorCount + framingErrorPacketCounts[nodeIndex],
                               context, "COBS error count");
      requireErrorCountInCycle(snapshots[nodeIndex].nodeVarBits[Atams::BlockUniversal::VAR_RX_OVERFLOW_COUNT],
                               0U, context, "Node RX overflow count");
      requireErrorCountInCycle(hubNodes[nodeIndex].getFatalErrorCount(), 0U, context, "Hub Node fatal error count");
    }

    /* The last pass only checks the final cycle's results */
    if (!endless && (cycle > TOTAL_CYCLE_COUNT)) break;

    context.cycle             = cycle;
    context.cycleFunctionName = getUpdateCycleFunctionName(cycleFunction);
    context.nodeIndex         = 0U;

    router.clearInjectedFaults();

    const Atams::ProcessState_t state {beginAndFinishUpdateCycle(bus, loop, hubNodes[0U], cycleFunction, error)};

    /* Injected faults fail single Nodes, never the whole cycle */
    requireCycleComplete(state, error, context);
    requireErrorInCycle(error, Atams::ERROR_NONE, context, "Cycle error");

    const Atams::Error_t processError {bus.processResponseBuffers()};

    const std::vector<AtamsTestHarness::InjectedFault_t> injectedFaults {router.getInjectedFaults()};

    bool syncPacketFaulted {false};

    getExpectedResults(injectedFaults, context, previousSyncPacketFaulted, expectedResults,
                       crcErrorPacketCounts, framingErrorPacketCounts, syncPacketFaulted);

    previousSyncPacketFaulted = syncPacketFaulted;
    countInjectedFaults(injectedFaults, faultCounts);
    injectedFaultCount += injectedFaults.size();

    requireErrorInCycle(processError, getFirstExpectedBusError(expectedResults), context, "processResponseBuffers()");
    requireErrorCountInCycle(bus.getRxOverflowCount(), 0U, context, "Hub RX overflow count");

    for (uint16_t nodeIndex {0U}; faultedCycle && (nodeIndex < NUMBER_OF_TEST_NODES); nodeIndex++)
    {
      context.nodeIndex = nodeIndex;

      checkFailedNodeUnchanged(hubNodes[nodeIndex], *getTestNodes()[nodeIndex], loop,
                               snapshots[nodeIndex], expectedResults[nodeIndex], context);

      checkNoConfigurationEntry(*getTestNodes()[nodeIndex], snapshots[nodeIndex], context);
    }
  }

  loop.stop();

  /* Every fault type hit every packet type, so the run tested each error path */
  checkFaultCoverage(faultCounts);
}

} /* End Namespace - AtamsTests */


/**
  * @}End of File
  */
