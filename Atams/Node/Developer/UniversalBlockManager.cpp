/**
  ******************************************************************************
  * @file    UniversalBlockHandler.cpp
  *
  * @author  D. Baines
  *
  * @brief   Implementation of the Atams Node UniversalBlockManager.
  *
  * @details Implements the state management logic for the Atams Node universal block.
  *          Monitors configuration state transitions and passcode-protected processes
  *          each update cycle, applies universal configuration to the platform on
  *          configuration exit, and notifies the Comms Core when storage processes
  *          complete.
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

#include "UniversalBlockManager.hpp"

#include "../CommsCore/CommsCore.hpp"
#include "CommsPlatform.hpp"
#include "../../Shared/Maps/BlockUniversal.hpp"

#ifndef ATAMS_NODE_APP_CORE

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace Atams {

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

UniversalBlockManager::UniversalBlockManager(WatchdogHandler &watchdogHandler) :
watchdogHandler_(watchdogHandler),
configPasscodeCheckers_
{
  /* [PROCESS_ID_STORE_ALL] = */
  {
    /* .passcodeVarID    = */ BlockUniversal::VAR_STORE_ALL,
    /* .requiredPasscode = */ Atams::STORE_ALL_PASSCODE,
    /* .passcode         = */ 0U,
    /* .prevPasscode     = */ 0U,
    /* .processFunction  = */ Atams::storeAll,
    /* .isStorageProcess = */ true
  },
  /* [PROCESS_ID_RESTORE_USER_BLOCKS] = */
  {
    /* .passcodeVarID    = */ BlockUniversal::VAR_RESTORE_USER_BLOCKS,
    /* .requiredPasscode = */ Atams::RESTORE_USER_BLOCKS_PASSCODE,
    /* .passcode         = */ 0U,
    /* .prevPasscode     = */ 0U,
    /* .processFunction  = */ Atams::restoreUser,
    /* .isStorageProcess = */ true
  },
  /* [PROCESS_ID_RESTORE_ALL] = */
  {
    /* .passcodeVarID    = */ BlockUniversal::VAR_RESTORE_ALL,
    /* .requiredPasscode = */ Atams::RESTORE_ALL_PASSCODE,
    /* .passcode         = */ 0U,
    /* .prevPasscode     = */ 0U,
    /* .processFunction  = */ Atams::restoreAll,
    /* .isStorageProcess = */ true
  },
  /* [PROCESS_ID_RESET_NODE] = */
  {
    /* .passcodeVarID    = */ BlockUniversal::VAR_RESET_NODE,
    /* .requiredPasscode = */ Atams::RESET_NODE_PASSCODE,
    /* .passcode         = */ 0U,
    /* .prevPasscode     = */ 0U,
    /* .processFunction  = */ resetNodeProcess,
    /* .isStorageProcess = */ false
  },
}
{
  /* Do Nothing */
}

UniversalBlockManager::ProcessID_t UniversalBlockManager::update(void)
{
  if (updateRequired_ == false)
  {
    return (PROCESS_ID_UNKNOWN); /* Early Return */
  }

  updateRequired_ = false;

  uint32_t configPasskey {0U};

  static_cast<void>(Atams::getVar(BlockUniversal::VAR_CONFIGURATION_PASSKEY, configPasskey));

  switch (configurationState_)
  {
    case CONFIGURATION_STATUS_INACTIVE:
    case CONFIGURATION_STATUS_DENIED:
    case CONFIGURATION_STATUS_APPLIED:
      checkConfigurationStateEntry(configPasskey);
      break;

    case CONFIGURATION_STATUS_ACTIVE:
      checkConfigurationPasscodes();

      /* A pending process must run before the configuration state is exited. The exit is checked again once it has run */
      if (pendingProcessID_ == PROCESS_ID_UNKNOWN) checkConfigurationStateExit(configPasskey);
      break;

    default:
      /* Do Nothing */
      break;
  }

  /* Recorded in every state, so entry only triggers on a change to the access passkey */
  prevConfigPasskey_ = configPasskey;

  static_cast<void>(Atams::setVar(BlockUniversal::VAR_CONFIGURATION_STATUS,
                    static_cast<uint8_t>(configurationState_)));

  return (pendingProcessID_);
}

Atams::Error_t UniversalBlockManager::applyUniversalConfiguration(void)
{
  uint16_t error {Atams::ERROR_NONE};

  uint32_t watchdogPeriod {WatchdogHandler::MINIMUM_VALID_WATCHDOG_PERIOD};

  error |= static_cast<uint16_t>(Atams::getVar(BlockUniversal::VAR_NODE_ID,         localNodeID_));
  error |= static_cast<uint16_t>(Atams::getVar(BlockUniversal::VAR_BITRATE,         bitrateOption_));
  error |= static_cast<uint16_t>(Atams::getVar(BlockUniversal::VAR_WATCHDOG_PERIOD, watchdogPeriod));

  if (localNodeID_ == Atams::NODE_ID_HUB)
  {
    localNodeID_ = Atams::NODE_ID_UNCONFIGURED;
    error |= static_cast<uint16_t>(Atams::setVar(BlockUniversal::VAR_NODE_ID, localNodeID_));
  }

  watchdogHandler_.setWatchdogPeriod(watchdogPeriod);

  return (error == Atams::ERROR_NONE ?
          Atams::ERROR_NONE          :
          Atams::ERROR_MEMORY_MAP    );
}


void UniversalBlockManager::runPendingProcess(void)
{
  if (pendingProcessID_ < NUMBER_OF_PROCESSES)
  {
    PasscodeChecker_t &checker       {configPasscodeCheckers_[pendingProcessID_]};
    Atams::Error_t     processStatus {checker.processFunction()};

    if (checker.isStorageProcess == true)
    {
      notifyStorageProcessComplete(processStatus);
    }

    pendingProcessID_ = PROCESS_ID_UNKNOWN;

    /* The Hub may have requested the configuration state exit while the process was pending */
    updateRequired_ = true;
  }
}

void UniversalBlockManager::setUpdateRequired(void)
{
  updateRequired_ = true;
}

bool UniversalBlockManager::checkWriteAccess(const Atams::VarID_t varID, const uint8_t * const datagramPayload)
{
  /* A Node can never use the Hub's ID. VAR_NODE_ID is a single byte */
  if ((varID               == BlockUniversal::VAR_NODE_ID) &&
      (datagramPayload[0U] == Atams::NODE_ID_HUB         ) )
  {
    return (false); /* Early Return */
  }

  /* VAR_BITRATE is a single byte */
  if ((varID               == BlockUniversal::VAR_BITRATE) &&
      (datagramPayload[0U] >  Atams::BITRATE_OPTION_9    ) )
  {
    return (false); /* Early Return */
  }

  return ((configurationState_ == CONFIGURATION_STATUS_ACTIVE              ) ||
          (varID               == BlockUniversal::VAR_CONFIGURATION_PASSKEY) ||
          (varID               == BlockUniversal::VAR_WATCHDOG_RESET       ) );
}

void UniversalBlockManager::processRead(const Atams::VarID_t varID)
{
  switch (varID)
  {
    case BlockUniversal::VAR_STORAGE_PROCESS_COMPLETE:
      static_cast<void>(Atams::setVar(BlockUniversal::VAR_STORAGE_PROCESS_COMPLETE,
                                      static_cast<uint8_t>(false)));
      break;
    default:
      /* Do Nothing */
      break;
  }
}

uint8_t UniversalBlockManager::getLocalNodeID(void)
{
  return (localNodeID_);
}

Atams::BitrateOption_t UniversalBlockManager::getBitrateOption(void)
{
  return (static_cast<Atams::BitrateOption_t>(bitrateOption_));
}

void UniversalBlockManager::reset(void)
{
  if (configurationState_ == Atams::CONFIGURATION_STATUS_ACTIVE) NodePlatform::exitConfigurationState();

  for (PasscodeChecker_t &checker : configPasscodeCheckers_)
  {
    checker.passcode     = 0U;
    checker.prevPasscode = 0U;
  }

  updateRequired_     = false;
  configurationState_ = Atams::CONFIGURATION_STATUS_INACTIVE;
  pendingProcessID_   = PROCESS_ID_UNKNOWN;
  prevConfigPasskey_  = 0U;

  localNodeID_   = Atams::NODE_ID_UNCONFIGURED;
  bitrateOption_ = static_cast<uint8_t>(Atams::BITRATE_OPTION_0);
}

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

void UniversalBlockManager::checkConfigurationStateEntry(const uint32_t configPasskey)
{
  if (configurationState_ == Atams::CONFIGURATION_STATUS_ACTIVE)
  {
    return; /* Early Return */
  }

  if ((configPasskey      == Atams::CONFIGURATION_PASSKEY_ACCESS) &&
      (prevConfigPasskey_ != Atams::CONFIGURATION_PASSKEY_ACCESS) )
  {
    if (NodePlatform::enterConfigurationState() == true)
    {
      configurationState_ = Atams::CONFIGURATION_STATUS_ACTIVE;
    }
    else
    {
      configurationState_ = Atams::CONFIGURATION_STATUS_DENIED;
    }
  }
}

void UniversalBlockManager::checkConfigurationStateExit(const uint32_t configPasskey)
{
  if (configurationState_ != Atams::CONFIGURATION_STATUS_ACTIVE)
  {
    return; /* Early Return */
  }

  if (configPasskey == Atams::CONFIGURATION_PASSKEY_APPLY)
  {
    static_cast<void>(applyUniversalConfiguration());
    NodePlatform::exitConfigurationState();
    configurationState_ = Atams::CONFIGURATION_STATUS_APPLIED;
  }
  else if (configPasskey != Atams::CONFIGURATION_PASSKEY_ACCESS)
  {
    cancelConfigurationValueChange();
    NodePlatform::exitConfigurationState();
    configurationState_ = Atams::CONFIGURATION_STATUS_INACTIVE;
  }
}

void UniversalBlockManager::checkConfigurationPasscodes(void)
{
  for (uint8_t processIndex {0U}; processIndex < NUMBER_OF_PROCESSES; processIndex++)
  {
    PasscodeChecker_t &checker {configPasscodeCheckers_[processIndex]};

    static_cast<void>(Atams::getVar(checker.passcodeVarID, checker.passcode));

    if ((checker.passcode     == checker.requiredPasscode) &&
        (checker.prevPasscode != checker.requiredPasscode) )
    {
      pendingProcessID_ = static_cast<ProcessID_t>(processIndex);
    }

    checker.prevPasscode = checker.passcode;
  }
}

void UniversalBlockManager::cancelConfigurationValueChange(void)
{
  uint32_t watchdogPeriod {watchdogHandler_.getWatchdogPeriod()};

  static_cast<void>(Atams::setVar(BlockUniversal::VAR_NODE_ID,         localNodeID_));
  static_cast<void>(Atams::setVar(BlockUniversal::VAR_BITRATE,         bitrateOption_));
  static_cast<void>(Atams::setVar(BlockUniversal::VAR_WATCHDOG_PERIOD, watchdogPeriod));
}

void UniversalBlockManager::notifyStorageProcessComplete(const Atams::Error_t processStatus)
{
  static_cast<void>(Atams::setVar(BlockUniversal::VAR_STORAGE_STATUS,           static_cast<uint8_t>(processStatus)));
  static_cast<void>(Atams::setVar(BlockUniversal::VAR_STORAGE_PROCESS_COMPLETE, static_cast<uint8_t>(ATAMS_TRUE)));
}

Atams::Error_t UniversalBlockManager::resetNodeProcess(void)
{
  NodePlatform::resetNode();

  return (Atams::ERROR_PLATFORM);
}


} /* End Namespace - Atams */

#endif /* ATAMS_NODE_APP_CORE */


/**
  * @}End of File
  */
