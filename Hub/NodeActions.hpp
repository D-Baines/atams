/**
  ******************************************************************************
  * @file    NodeActions.hpp
  *
  * @author  D. Baines
  *
  * @brief   Multi-step process handlers for Hub-side Node configuration and management.
  *
  * @details Defines the NodeActions class, which encapsulates state machines for
  *          performing multi-step operations on Atams Node devices from a Hub.
  *          Supported processes include entering and exiting the configuration state,
  *          setting the Node ID, comms bitrate, watchdog period, and bus IDs,
  *          as well as triggering NVM storage and node reset operations. Each process
  *          is driven incrementally by calling the corresponding update function once
  *          per Hub update cycle until completion or an error is reported.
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

/* Define to prevent recursive inclusion --------------------------------------------*/
#pragma once

/*************************************************************************************/
/* INCLUDES                                                                          */
/*************************************************************************************/

#include <stdint.h>
#include <optional>

#include "../Shared/AtamsTypedefs.hpp"
#include "Node.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace Atams {

/*************************************************************************************/
/* PROTOTYPES/CLASS DEFINITIONS                                                      */
/*************************************************************************************/

class NodeActions
{
  public:

  /*-- Public Function Declarations -------------------------------------------------*/

  /* Default Constructor */
  NodeActions(void) = default;

  /* Default Destructor */
  ~NodeActions(void) = default;

  /* Copy Constructor */
  NodeActions(const NodeActions &other) = delete;

  /* Copy Assignment Operator */
  NodeActions & operator=(const NodeActions &other) = delete;

  /* Move Constructor */
  NodeActions(NodeActions &&other) = delete;

  /* Move Assignment Operator */
  NodeActions & operator=(NodeActions &&other) = delete;

  void beginConfigStateEntry(Node &node);

  void beginConfigStateExit(Node &node, bool applyChangesOnExit, std::optional<uint8_t> newNodeID);

  void beginSetNodeID(Node &node, const uint8_t nodeID);

  void beginSetBitrate(Node &node, const Atams::BitrateOption_t bitrateOption);

  void beginSetWatchdogPeriod(Node &node, const uint32_t watchdogPeriod);

  void beginSetNodeConfig(Node &node, const Atams::NodeConfig_t &userConfig);

  void beginStorageProcess(Node &node);

  void beginResetNode(Node &node);

  void beginClearWatchdogFault(Node &node);

  void beginValidateAtamsVersion(Node &node);

  void beginValidateBusIDs(Node &node, const Atams::BusIDs_t busIDs);

  void beginReadUniversalBlock(Node &node);

  void beginReadMultiVarsOrdered(Node &node, Atams::VarID_t firstVarID, Atams::VarID_t lastVarID);

  void beginSetBusIDs(Node &node, const Atams::BusIDs_t busIDs);

  void abort(const Atams::Error_t error);

  Atams::ProcessState_t updateConfigStateEntry(Atams::Error_t &error);

  Atams::ProcessState_t updateConfigStateExit(Atams::Error_t &error);

  Atams::ProcessState_t updateSetNodeID(Atams::Error_t &error);

  Atams::ProcessState_t updateSetBitrate(Atams::Error_t &error);

  Atams::ProcessState_t updateSetWatchdogPeriod(Atams::Error_t &error);

  Atams::ProcessState_t updateSetNodeConfig(Atams::Error_t &error);

  Atams::ProcessState_t updateStoreAll(Atams::Error_t &error);

  Atams::ProcessState_t updateRestoreAll(Atams::Error_t &error);

  Atams::ProcessState_t updateRestoreUserBlocks(Atams::Error_t &error);

  Atams::ProcessState_t updateResetNode(Atams::Error_t &error);

  Atams::ProcessState_t updateClearWatchdogFault(Atams::Error_t &error);

  Atams::ProcessState_t updateValidateAtamsVersion(Atams::Error_t &error, bool &versionIsCompatible);

  Atams::ProcessState_t updateValidateBusIDs(Atams::Error_t &error, bool &busIDsAreValid);

  Atams::ProcessState_t updateReadUniversalBlock(Atams::Error_t &error);

  Atams::ProcessState_t updateReadMultiVarsOrdered(Atams::Error_t &error);

  Atams::ProcessState_t updateSetBusIDs(Atams::Error_t &error);

  private:

  /*-- Private Static Constants -----------------------------------------------------*/

  static constexpr uint32_t STORAGE_TIMEOUT     {5000U};
  static constexpr uint16_t MAX_READ_GROUP_VARS {32U}; /* Caps each read group so a large read leaves request packet space for other requests */

  /*-- Private Typedefs -------------------------------------------------------------*/

  enum class ConfigEntryState : uint8_t
  {
    START               = 0U,
    COLLECT_STATUS_PRE  = 1U,
    CHECK_STATUS_PRE    = 2U,
    CLEAR_PASSCODE      = 3U,
    CHECK_CLEAR_ACK     = 4U,
    WRITE_PASSCODE      = 5U,
    COLLECT_STATUS_POST = 6U,
    CHECK_STATUS_POST   = 7U,
    COMPLETE            = 8U,
    ERROR               = 9U
  };

  enum class ConfigExitState : uint8_t
  {
    START               = 0U,
    COLLECT_STATUS_PRE  = 1U,
    CHECK_STATUS_PRE    = 2U,
    WRITE_PASSCODE      = 3U,
    COLLECT_STATUS_POST = 4U,
    CHECK_STATUS_POST   = 5U,
    COMPLETE            = 6U,
    ERROR               = 7U
  };

  enum class SetConfigVarState : uint8_t
  {
    START              = 0U,
    ENTER_CONFIG       = 1U,
    WRITE              = 2U,
    CHECK_ACK          = 3U,
    CANCEL_CONFIG      = 4U,
    BEGIN_APPLY_CONFIG = 5U,
    APPLY_CONFIG       = 6U,
    READ               = 7U,
    CHECK_VALUE        = 8U,
    COMPLETE           = 9U,
    ERROR              = 10U
  };

  enum class StorageProcessState : uint8_t
  {
    START              = 0U,
    ENTER_CONFIG       = 1U,
    PROGRESS_CLEAR     = 2U,
    PROGRESS_READ_PRE  = 3U,
    PROGRESS_CHECK_PRE = 4U,
    CLEAR_PASSCODE     = 5U,
    WRITE_PASSCODE     = 6U,
    STATUS_STREAM      = 7U,
    STATUS_CHECK_POST  = 8U,
    CANCEL_CONFIG      = 9U,
    BEGIN_EXIT_CONFIG  = 10U,
    EXIT_CONFIG        = 11U,
    COMPLETE           = 12U,
    ERROR              = 13U
  };

  enum class ResetNodeState : uint8_t
  {
    START          = 0U,
    ENTER_CONFIG   = 1U,
    WRITE_PASSCODE = 2U,
    CHECK_ACK      = 3U,
    CANCEL_CONFIG  = 4U,
    COMPLETE       = 5U,
    ERROR          = 6U
  };

  enum class ClearWatchdogFaultState : uint8_t
  {
    START          = 0U,
    WRITE_PASSCODE = 1U,
    CHECK_ACK      = 2U,
    COMPLETE       = 3U,
    ERROR          = 4U
  };

  enum class ReadMultiVarsState : uint8_t
  {
    START                  = 0U,
    CHECK_AND_STREAM_GROUP = 1U,
    COMPLETE               = 2U,
    ERROR                  = 3U
  };

  enum class ValidateMultiConfigState : uint8_t
  {
    START    = 0U,
    COLLECT  = 1U,
    VALIDATE = 2U,
    COMPLETE = 3U,
    ERROR    = 4U
  };

  enum class GetMultiConfigState : uint8_t
  {
    START            = 0U,
    COLLECT          = 1U,
    CHECK_DATA_READY = 2U,
    COMPLETE         = 3U,
    ERROR            = 4U
  };

  enum class SetMultiConfigState : uint8_t
  {
    START              = 0U,
    ENTER_CONFIG       = 1U,
    WRITE              = 2U,
    CHECK_ACK          = 3U,
    CANCEL_CONFIG      = 4U,
    BEGIN_APPLY_CONFIG = 5U,
    APPLY_CONFIG       = 6U,
    READ               = 7U,
    CHECK_VALUE        = 8U,
    COMPLETE           = 9U,
    ERROR              = 10U
  };

  typedef Atams::Error_t (&MultiConfigWriteFn_t)    (NodeActions &actionsHandler, Atams::Node &node);
  typedef bool           (&MultiConfigAckFn_t)      (Atams::Node &node);
  typedef Atams::Error_t (&MultiConfigReadFn_t)     (Atams::Node &node);
  typedef Atams::Error_t (&MultiConfigCheckFn_t)    (NodeActions &actionsHandler, Atams::Node &node, bool &checkSuccess);

  struct SetMultiConfigFtns_t
  {
    MultiConfigWriteFn_t writeFunction;
    MultiConfigAckFn_t   ackFunction;
    MultiConfigReadFn_t  readFunction;
    MultiConfigCheckFn_t checkFunction;
  };

  /*-- Private Helper Struct Declarations -------------------------------------------*/

  /* A process that only uses the Universal Block clears every Universal request when it completes or terminates, as the Universal
   * Block is reserved for Node Actions processes and only one process runs on a Node at a time. Config entry and exit also run as
   * sub-processes, so a parent's Universal requests do not survive a sub-process. Other processes stop their own requests. */
  template <typename T>
  struct ProcessHandler
  {
    explicit ProcessHandler(const bool clearUniversalOnExitIn) : clearUniversalOnExit(clearUniversalOnExitIn) {};

    ProcessHandler(void)                                    = delete;
    ~ProcessHandler(void)                                   = default;
    ProcessHandler(const ProcessHandler &other)             = delete;
    ProcessHandler & operator=(const ProcessHandler &other) = delete;
    ProcessHandler(ProcessHandler &&other)                  = delete;
    ProcessHandler & operator=(ProcessHandler &&other)      = delete;

    const bool     clearUniversalOnExit;
    Node          *nodePtr       {nullptr};
    T              specificState {T::START}; /* All specific state enums must include START, ERROR, COMPLETE */
    Atams::Error_t cancelError   {Atams::ERROR_NONE};
    uint32_t       prevEventTime {0U};

    const Atams::ProcessState_t & getProcessState(void) const;
    Atams::Error_t                getError(void) const;

    void resetAndAssignNode(Node &node);
    void terminate(Atams::Error_t error);
    void setProcessComplete(void);
    bool nullptrCheck(Atams::Error_t &errorReturn);
    void clearUniversalRequests(void);

    private:

    /* Only written by the helpers above, so the error is only set while the process is in the ERROR state */
    Atams::ProcessState_t processState_ {Atams::PROCESS_COMPLETE};
    Atams::Error_t        error_        {Atams::ERROR_NONE};
  };

  struct ReadMultiVarsContext
  {
    explicit ReadMultiVarsContext(const bool clearUniversalOnExit) : process(clearUniversalOnExit) {};

    ProcessHandler<ReadMultiVarsState> process;
    uint16_t groupStart {0U};
    uint16_t groupEnd   {0U};
    uint16_t lastID     {0U};
  };

  /*-- Private Objects --------------------------------------------------------------*/

  ProcessHandler<ConfigEntryState>         configEntryProcess_        {true};
  ProcessHandler<ConfigExitState>          configExitProcess_         {true};
  ProcessHandler<SetConfigVarState>        setConfigVarProcess_       {true};
  ProcessHandler<StorageProcessState>      storageProcess_            {true};
  ProcessHandler<ResetNodeState>           resetNodeProcess_          {true};
  ProcessHandler<ClearWatchdogFaultState>  clearWatchdogFaultProcess_ {true};
  ProcessHandler<SetMultiConfigState>      setMultiConfigProcess_     {true};
  ReadMultiVarsContext                     busReadMultiVars_          {true};  /* Only reads Universal vars */
  ReadMultiVarsContext                     userReadMultiVars_         {false}; /* Reads a user-chosen range, so stops only its own reads */

  /*-- Private Variables ------------------------------------------------------------*/

  bool                   applyChanges_            {false};
  uint8_t                nodeIDToSet_             {0U};
  std::optional<uint8_t> configExitNodeID_        {std::nullopt};
  Atams::BitrateOption_t bitrateOptionToSet_      {Atams::BitrateOption_t::BITRATE_OPTION_0};
  uint32_t               watchdogPeriodToSet_     {0U};
  Atams::NodeConfig_t    nodeConfigToSet_;
  BusIDs_t               busIDsToSet_;

  SetMultiConfigFtns_t setUserConfigFunctions_ {setUserConfigWrite, setUserConfigGetAck, setUserConfigRead, setUserConfigCheck};
  SetMultiConfigFtns_t setBusIDsFunctions_     {setBusIDsWrite,     setBusIDsGetAck,     setBusIDsRead,     setBusIDsCheck};

  /*-- Private Function Declarations ------------------------------------------------*/

  void beginReadMultiVarsOrderedImpl(ReadMultiVarsContext &context, Node &node, Atams::VarID_t firstVarID, Atams::VarID_t lastVarID);

  Atams::ProcessState_t updateReadMultiVarsOrderedImpl(ReadMultiVarsContext &context, Atams::Error_t &error);

  static void streamReadGroup(ReadMultiVarsContext &context);

  static void checkReadGroup(ReadMultiVarsContext &context);

  static void stopReadGroup(ReadMultiVarsContext &context);

  static void abortReadMultiVars(ReadMultiVarsContext &context, const Atams::Error_t error);

  template<typename T>
  static void abortProcess(ProcessHandler<T> &process, const Atams::Error_t error);

  template<typename T>
  void cancelConfigProcess(ProcessHandler<T> &process, Atams::Error_t error);

  template<typename T>
  void updateCancelConfigState(ProcessHandler<T> &process);

  template<typename T>
  Atams::ProcessState_t updateSetConfigVar(Atams::Error_t &error, const Atams::VarID_t varID, const T value);

  Atams::ProcessState_t updateStorageProcess(Atams::Error_t &error, const Atams::VarID_t varID, uint32_t passcode);

  Atams::ProcessState_t updateSetMultipleConfig(Atams::Error_t &error, SetMultiConfigFtns_t &specificFunctions);
  
  static Atams::Error_t setUserConfigWrite(NodeActions &processHandler, Atams::Node &node);

  static bool setUserConfigGetAck(Atams::Node &node);

  static Atams::Error_t setUserConfigRead(Atams::Node &node);

  static Atams::Error_t setUserConfigCheck(NodeActions &processHandler, Atams::Node &node, bool &userConfigIsValid);

  static Atams::Error_t setBusIDsWrite(NodeActions &processHandler, Atams::Node &node);

  static bool setBusIDsGetAck(Atams::Node &node);

  static Atams::Error_t setBusIDsRead(Atams::Node &node);

  static Atams::Error_t setBusIDsCheck(NodeActions &processHandler, Atams::Node &node, bool &allIDsValid);

  static Atams::Error_t getMissingDataError(Atams::Node *nodePtr, const Atams::Error_t error);
};

} /* End Namespace - Atams */


  /**
    * @}End of File
  */


