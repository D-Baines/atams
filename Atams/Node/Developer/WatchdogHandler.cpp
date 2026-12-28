/**
  ******************************************************************************
  * @file    WatchdogHandler.cpp
  *
  * @author  D. Baines
  *
  * @brief   Implementation of the Atams Node software watchdog handler.
  *
  * @details Implements the WatchdogHandler class. feed() records the time of each
  *          valid request. When the time since the last one exceeds
  *          the watchdog period, update() flags a fault internally and in the
  *          Universal Data Block. The watchdog fault is cleared when
  *          BlockUniversal::VAR_WATCHDOG_RESET changes to
  *          Atams::WATCHDOG_RESET_PASSCODE.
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

#include "WatchdogHandler.hpp"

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

void WatchdogHandler::setWatchdogPeriod(uint32_t period)
{
  m_watchdogPeriod = period;
}

uint32_t WatchdogHandler::getWatchdogPeriod(void)
{
  return (m_watchdogPeriod);
}

void WatchdogHandler::feed(void)
{
  m_lastFeedTime = NodePlatform::getMillis();
}

void WatchdogHandler::update(void)
{
  const uint32_t currentTime    {NodePlatform::getMillis()};
  const uint32_t previousStatus {m_watchdogStatus};
  uint32_t       watchdogReset  {0U};

  static_cast<void>(Atams::getVar(BlockUniversal::VAR_WATCHDOG_RESET, watchdogReset));

  const bool clearRequested {(watchdogReset       == Atams::WATCHDOG_RESET_PASSCODE) &&
                             (m_prevWatchdogReset != Atams::WATCHDOG_RESET_PASSCODE) };

  const bool periodExceeded {(m_watchdogPeriod > 0U) && ((currentTime - m_lastFeedTime) > m_watchdogPeriod)};

  m_prevWatchdogReset = watchdogReset;

  switch (m_watchdogStatus)
  {
    case WATCHDOG_FAULT_INACTIVE: if (periodExceeded) m_watchdogStatus = WATCHDOG_FAULT_ACTIVE;   break;
    case WATCHDOG_FAULT_ACTIVE:   if (clearRequested) m_watchdogStatus = WATCHDOG_FAULT_INACTIVE; break;
    default:                      m_watchdogStatus = WATCHDOG_FAULT_ACTIVE;                       break;
  }

  if (m_watchdogStatus != previousStatus)
  {
    static_cast<void>(Atams::setVar(BlockUniversal::VAR_WATCHDOG_FAULT_ACTIVE, static_cast<uint8_t>(m_watchdogStatus)));
  }
}

uint32_t WatchdogHandler::getWatchdogFault(void)
{
  return (m_watchdogStatus == WATCHDOG_FAULT_ACTIVE);
}

void WatchdogHandler::reset(void)
{
  m_lastFeedTime      = NodePlatform::getMillis();
  m_prevWatchdogReset = Atams::WATCHDOG_RESET_PASSCODE;
  m_watchdogPeriod    = 0U;
  m_watchdogStatus    = WATCHDOG_FAULT_INACTIVE;
}


} /* End Namespace - Atams */

#endif /* ATAMS_NODE_APP_CORE */


/**
  * @}End of File
  */
