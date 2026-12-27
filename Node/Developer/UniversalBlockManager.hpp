/**
  ******************************************************************************
  * @file    UniversalBlockManager.hpp
  *
  * @author  D. Baines
  *
  * @brief   Manager for the Atams Node Universal Data Block and configuration state.
  *
  * @details Defines the UniversalBlockManager class, which manages the Atams Node
  *          Universal Data Block. Handles configuration state entry and exit,
  *          validates passcodes for processes such as store, restore, and reset, and
  *          applies universal configuration variables (node ID, watchdog period) when
  *          the configuration state is exited with changes applied. A new bitrate is
  *          only used once the Comms Core is next initialised.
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

#include "WatchdogHandler.hpp"

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace Atams {

/*************************************************************************************/
/* CLASS DEFINITIONS                                                                 */
/*************************************************************************************/

class UniversalBlockManager
{

  public:

  /*-- Public Constants -------------------------------------------------------------*/

  /*-- Public Typedefs --------------------------------------------------------------*/

  using PasscodeProtectedFunction_t = Atams::Error_t (&)(void);

  enum ProcessID_t: uint8_t
  {
    PROCESS_ID_STORE_ALL           = 0U,
    PROCESS_ID_RESTORE_USER_BLOCKS = 1U,
    PROCESS_ID_RESTORE_ALL         = 2U,
    PROCESS_ID_RESET_NODE          = 3U,
    NUMBER_OF_PROCESSES,
    PROCESS_ID_UNKNOWN
  };

  /*-- Public Function Declarations -------------------------------------------------*/

  /* Constructor */
  explicit UniversalBlockManager(WatchdogHandler &watchdogHandler);

  /* Default Constructor */
  UniversalBlockManager(void) = delete;

  /* Default Destructor */
  ~UniversalBlockManager(void) = default;

  /* Copy Constructor */
  UniversalBlockManager(const UniversalBlockManager &other) = delete;

  /* Copy Assignment Operator */
  UniversalBlockManager & operator=(const UniversalBlockManager &other) = delete;

  /* Move Constructor */
  UniversalBlockManager(UniversalBlockManager &&other) = delete;

  /* Move Assignment Operator */
  UniversalBlockManager & operator=(UniversalBlockManager &&other) = delete;

  UniversalBlockManager::ProcessID_t update(void);

  Atams::Error_t applyUniversalConfiguration(void);

  void runPendingProcess(void);

  void setUpdateRequired(void);

  bool checkWriteAccess(const Atams::VarID_t varID, const uint8_t * const datagramPayload);

  void processRead(const Atams::VarID_t varID);

  uint8_t getLocalNodeID(void);

  Atams::BitrateOption_t getBitrateOption(void);

  void notifyStorageProcessComplete(const Atams::Error_t processStatus);

  void reset(void);

  private:

  /*-- Private Constants ------------------------------------------------------------*/

  /*-- Private Typedefs -------------------------------------------------------------*/

  struct PasscodeChecker_t
  {
    const Atams::VarID_t        passcodeVarID;
    const uint32_t              requiredPasscode;
    uint32_t                    passcode;
    uint32_t                    prevPasscode;
    PasscodeProtectedFunction_t processFunction;
    bool                        isStorageProcess;

    PasscodeChecker_t(void)                                      = delete;
    PasscodeChecker_t(const PasscodeChecker_t &other)            = delete;
    PasscodeChecker_t& operator=(const PasscodeChecker_t &other) = delete;
  };

  /*-- Private Variables ------------------------------------------------------------*/

  /* reset() must return every non-const variable below to its initial value */
  WatchdogHandler             &watchdogHandler_;
  PasscodeChecker_t            configPasscodeCheckers_[NUMBER_OF_PROCESSES];
  bool                         updateRequired_     {false};
  Atams::ConfigurationStatus_t configurationState_ {Atams::CONFIGURATION_STATUS_INACTIVE};
  ProcessID_t                  pendingProcessID_   {PROCESS_ID_UNKNOWN};
  uint32_t                     prevConfigPasskey_  {0U};

  /* Configuration Parameters */
  uint8_t localNodeID_   {Atams::NODE_ID_UNCONFIGURED};
  uint8_t bitrateOption_ {static_cast<uint8_t>(Atams::BITRATE_OPTION_0)};

  /*-- Private Function Declarations -------------------------------------------------*/

  void checkConfigurationStateEntry(const uint32_t configPasskey);

  void checkConfigurationStateExit(const uint32_t configPasskey);

  void checkConfigurationPasscodes(void);

  void cancelConfigurationValueChange(void);

  static Atams::Error_t resetNodeProcess(void);
};


} /* End Namespace - Atams */


/**
  * @}End of File
  */


