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
#include <iterator>
#include <random>
#include <type_traits>
#include <vector>

#include "Harness/Assertions.hpp"
#include "Harness/Router.hpp"
#include "Harness/StepLoop.hpp"
#include "Harness/TestUtilities.hpp"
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

/** @brief Faults injected over the run, by fault, then message type */
typedef uint32_t FaultCounts_t[AtamsTestHarness::NUMBER_OF_FAULTS][Atams::NUMBER_OF_MESSAGE_TYPES];

/** @brief Where the test is, for failure messages */
struct CycleContext_t
{
  const AtamsTestHarness::Router *routerPtr;
  uint32_t                        cycle;             /* The last completed cycle, 0 before the first */
  const char                     *cycleFunctionName; /* The last completed cycle's run function */
  uint16_t                        nodeIndex;
};

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

static constexpr uint32_t RANDOM_SEED        {0x41544D53U};
static constexpr uint32_t CHUNKING_SEED      {0x43484E4BU};
static constexpr uint16_t MAX_CHUNK_LENGTH   {16U};
static constexpr uint32_t UPDATE_CYCLE_COUNT {5000U};

static constexpr uint32_t FAULT_CYCLE_COUNT {300U};
static constexpr uint32_t TOTAL_CYCLE_COUNT {UPDATE_CYCLE_COUNT + FAULT_CYCLE_COUNT};

/* High enough that every fault type hits every packet type within FAULT_CYCLE_COUNT,
 * including the abort responses that only follow a faulted synced request */
static constexpr uint8_t FAULT_CHANCE_PERCENT {30U};

/* Fewest faults of each type each packet type must get, for the faults to count as covered */
static constexpr uint32_t MIN_FAULTS_PER_PACKET_TYPE {3U};

static constexpr uint16_t TRAFFIC_LOG_ENTRIES_ON_FAILURE {20U};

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
 *        the end of the traffic log. The variable is left out of the message when
 *        @p varID is @c Atams::VAR_ID_NULL.
 */
static void failInCycle(const CycleContext_t &context, const Atams::VarID_t varID, const char *failure)
{
  char message[256];

  if (varID == Atams::VAR_ID_NULL)
  {
    static_cast<void>(std::snprintf(message,
                                    sizeof(message),
                                    "After cycle %u (%s), Node index %u: %s",
                                    static_cast<unsigned int>(context.cycle),
                                    context.cycleFunctionName,
                                    static_cast<unsigned int>(context.nodeIndex),
                                    failure));
  }
  else
  {
    static_cast<void>(std::snprintf(message,
                                    sizeof(message),
                                    "After cycle %u (%s), Node index %u, var %u: %s",
                                    static_cast<unsigned int>(context.cycle),
                                    context.cycleFunctionName,
                                    static_cast<unsigned int>(context.nodeIndex),
                                    static_cast<unsigned int>(varID),
                                    failure));
  }

  context.routerPtr->printTrafficLog(TRAFFIC_LOG_ENTRIES_ON_FAILURE);

  HARNESS_FAIL(message);
}

static void requireInCycle(const bool           condition,
                           const CycleContext_t &context,
                           const Atams::VarID_t  varID,
                           const char           *failure)
{
  if (condition == false) failInCycle(context, varID, failure);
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
 * @brief Work out each Node's expected bus error from the faults injected in a cycle,
 *        and count the corrupt CRC packets among them.
 *
 * @details A faulted request in an Async cycle, or a faulted response or abort response,
 *          means the Hub never receives a valid response from that Node during the cycle:
 *          ERROR_RESPONSE_TIMEOUT. A Node replies with the sync count of the packet that
 *          triggered it, so a request given the previous cycle's count gets a reply the
 *          Hub rejects as late. A faulted request in a Sync cycle means the Node hears
 *          the SYNC packet with a sync count it doesn't have, and sends an abort response:
 *          ERROR_ABORTED_RESPONSE, unless that abort response is also faulted. A faulted
 *          SYNC packet means no Node sends a reply the Hub accepts: ERROR_RESPONSE_TIMEOUT
 *          on every Node.
 *
 * @param expectedBusErrors  Set to each Node's expected bus error, by Node index.
 * @param corruptPacketCount Increased by the number of corrupt CRC packets.
 */
static void getExpectedBusErrors(const std::vector<AtamsTestHarness::InjectedFault_t> &injectedFaults,
                                 const CycleContext_t                                 &context,
                                 std::vector<Atams::Error_t>                          &expectedBusErrors,
                                 uint32_t                                             &corruptPacketCount)
{
  bool syncPacketFaulted {false};

  expectedBusErrors.assign(NUMBER_OF_TEST_NODES, Atams::ERROR_NONE);

  for (const AtamsTestHarness::InjectedFault_t &injectedFault : injectedFaults)
  {
    if (injectedFault.fault == AtamsTestHarness::FAULT_CORRUPT_CRC) corruptPacketCount++;

    const uint16_t nodeIndex {static_cast<uint16_t>(injectedFault.nodeID - FIRST_TEST_NODE_ID)};

    const bool validNodeIndex {(injectedFault.nodeID >= FIRST_TEST_NODE_ID) &&
                               (nodeIndex            <  NUMBER_OF_TEST_NODES) };

    switch (injectedFault.messageType)
    {
      case Atams::MESSAGE_SYNC:
        syncPacketFaulted = true;
        break;
      case Atams::MESSAGE_REQUEST_SYNCED:
        requireInCycle(validNodeIndex, context, Atams::VAR_ID_NULL, "Faulted packet has an unknown Node ID");

        /* A faulted abort response from the same Node makes this a timeout instead */
        if (expectedBusErrors[nodeIndex] == Atams::ERROR_NONE) expectedBusErrors[nodeIndex] = Atams::ERROR_ABORTED_RESPONSE;
        break;
      case Atams::MESSAGE_REQUEST:        /* Fall-through */
      case Atams::MESSAGE_RESPONSE:       /* Fall-through */
      case Atams::MESSAGE_ABORT_RESPONSE:
        requireInCycle(validNodeIndex, context, Atams::VAR_ID_NULL, "Faulted packet has an unknown Node ID");

        expectedBusErrors[nodeIndex] = Atams::ERROR_RESPONSE_TIMEOUT;
        break;
      default:
        failInCycle(context, Atams::VAR_ID_NULL, "Fault injected into an unexpected message type");
        break;
    }
  }

  if (syncPacketFaulted) expectedBusErrors.assign(NUMBER_OF_TEST_NODES, Atams::ERROR_RESPONSE_TIMEOUT);
}

/**
 * @return The first expected bus error in Node order, which is the error
 *         Bus::processResponseBuffers() returns.
 */
static Atams::Error_t getFirstExpectedBusError(const std::vector<Atams::Error_t> &expectedBusErrors)
{
  Atams::Error_t firstError {Atams::ERROR_NONE};

  for (const Atams::Error_t expectedBusError : expectedBusErrors)
  {
    if (firstError == Atams::ERROR_NONE) firstError = expectedBusError;
  }

  return (firstError);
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
 *        times, printing each that didn't. Fails if the random faults stop reaching a
 *        packet type, e.g. after a new fault or packet type is added or the cycle count
 *        or fault chance changes.
 */
static void checkFaultCoverage(const FaultCounts_t &faultCounts)
{
  bool allCovered {true};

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
        std::printf("Fault coverage: fault %u hit %s packets %u times, fewer than %u\n",
                    static_cast<unsigned int>(fault),
                    Atams::getMessageTypeString(static_cast<Atams::MessageType_t>(messageType)),
                    static_cast<unsigned int>(faultCount),
                    static_cast<unsigned int>(MIN_FAULTS_PER_PACKET_TYPE));

        allCovered = false;
      }
    }
  }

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
static void updateTestNode(Atams::Node          &hubNode,
                           TestNodeState_t      &nodeState,
                           const Atams::Error_t  expectedBusError,
                           std::mt19937         &random,
                           const CycleContext_t &context)
{
  requireErrorInCycle(hubNode.getBusError(), expectedBusError, context, "Hub Node bus error");

  if (expectedBusError == Atams::ERROR_NONE)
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

  CycleContext_t              context            {&router, 0U, "none", 0U};
  std::vector<Atams::Error_t> expectedBusErrors  (NUMBER_OF_TEST_NODES, Atams::ERROR_NONE);
  uint32_t                    corruptPacketCount {0U};
  FaultCounts_t               faultCounts        {};

  for (uint32_t cycle {1U}; cycle <= (TOTAL_CYCLE_COUNT + 1U); cycle++)
  {
    for (uint16_t nodeIndex {0U}; nodeIndex < NUMBER_OF_TEST_NODES; nodeIndex++)
    {
      context.nodeIndex = nodeIndex;

      updateTestNode(hubNodes[nodeIndex], nodeStates[nodeIndex], expectedBusErrors[nodeIndex], random, context);
    }

    /* The last pass only checks the final cycle's results */
    if (cycle > TOTAL_CYCLE_COUNT) break;

    /* Fault free cycles first, then faulted cycles */
    if (cycle == (UPDATE_CYCLE_COUNT + 1U)) HARNESS_REQUIRE(router.setFaultInjection(true, FAULT_CHANCE_PERCENT));

    const UpdateCycleFunction_t cycleFunction {cycleFunctions[(cycle - 1U) % cycleFunctionCount]};

    context.cycle             = cycle;
    context.cycleFunctionName = getUpdateCycleFunctionName(cycleFunction);
    context.nodeIndex         = 0U;

    router.clearInjectedFaults();

    const Atams::ProcessState_t state {runUpdateCycle(bus, loop, hubNodes[0U], cycleFunction, error)};

    /* Injected faults fail single Nodes, never the whole cycle */
    requireInCycle(state == Atams::PROCESS_COMPLETE, context, Atams::VAR_ID_NULL, "Cycle did not complete");
    requireErrorInCycle(error, Atams::ERROR_NONE, context, "Cycle error");

    const Atams::Error_t processError {bus.processResponseBuffers()};

    const std::vector<AtamsTestHarness::InjectedFault_t> injectedFaults {router.getInjectedFaults()};

    getExpectedBusErrors(injectedFaults, context, expectedBusErrors, corruptPacketCount);
    countInjectedFaults(injectedFaults, faultCounts);

    requireErrorInCycle(processError, getFirstExpectedBusError(expectedBusErrors), context, "processResponseBuffers()");
  }

  loop.stop();

  /* Every fault type hit every packet type, so the run tested each error path */
  checkFaultCoverage(faultCounts);

  for (uint16_t nodeIndex {0U}; nodeIndex < NUMBER_OF_TEST_NODES; nodeIndex++)
  {
    const TestNodeInterface_t &testNode {*getTestNodes()[nodeIndex]};
    uint32_t                   crcErrorCount  {UINT32_MAX};
    uint32_t                   cobsErrorCount {UINT32_MAX};
    uint32_t                   overflowCount  {UINT32_MAX};

    HARNESS_CHECK_EQ(testNode.getVarUint32(Atams::BlockUniversal::VAR_CRC_ERROR_COUNT,   crcErrorCount),  Atams::ERROR_NONE);
    HARNESS_CHECK_EQ(testNode.getVarUint32(Atams::BlockUniversal::VAR_COBS_ERROR_COUNT,  cobsErrorCount), Atams::ERROR_NONE);
    HARNESS_CHECK_EQ(testNode.getVarUint32(Atams::BlockUniversal::VAR_RX_OVERFLOW_COUNT, overflowCount),  Atams::ERROR_NONE);

    /* Every Node hears every packet, so counts every corrupt packet whoever it was for, its own included */
    HARNESS_CHECK_EQ(crcErrorCount,  nodeStates[nodeIndex].expectedCrcErrorCount + corruptPacketCount);
    HARNESS_CHECK_EQ(cobsErrorCount, nodeStates[nodeIndex].expectedCobsErrorCount);
    HARNESS_CHECK_EQ(overflowCount,  0U);
    HARNESS_CHECK_EQ(hubNodes[nodeIndex].getFatalErrorCount(), 0U);
  }
}

} /* End Namespace - AtamsTests */


/**
  * @}End of File
  */
