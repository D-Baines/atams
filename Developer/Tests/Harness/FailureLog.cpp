/**
  ******************************************************************************
  * @file    FailureLog.cpp
  *
  * @author  D. Baines
  *
  * @brief   Writes a test failure and the end of the router's traffic log to a text
  *          file, then prints a prompt that points a new debugging session at it.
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

#include "FailureLog.hpp"

#include <stdio.h>
#include <ctime>
#include <filesystem>
#include <string>
#include <system_error>

/*************************************************************************************/
/* NAMESPACE                                                                         */
/*************************************************************************************/

namespace AtamsTestHarness {

/*************************************************************************************/
/* PRIVATE CONSTANTS                                                                 */
/*************************************************************************************/

/* Room for "YYYYMMDD_HHMMSS" and its terminator */
static constexpr uint16_t TIMESTAMP_BUFFER_SIZE {16U};

/*************************************************************************************/
/* PRIVATE FUNCTION DEFINITIONS                                                      */
/*************************************************************************************/

static std::string getLocalTimestamp(void)
{
  const std::time_t now       {std::time(nullptr)};
  std::tm           localTime {};

#if defined(_WIN32)
  static_cast<void>(localtime_s(&localTime, &now));
#else
  static_cast<void>(localtime_r(&now, &localTime));
#endif

  char timestamp[TIMESTAMP_BUFFER_SIZE] {};

  static_cast<void>(std::strftime(timestamp, sizeof(timestamp), "%Y%m%d_%H%M%S", &localTime));

  return (std::string(timestamp));
}

/*************************************************************************************/
/* PUBLIC FUNCTION DEFINITIONS                                                       */
/*************************************************************************************/

/**
 * @brief Write a failure to a new file in ATAMS_TEST_LOG_DIR, named
 *        <logName>_<YYYYMMDD_HHMMSS>.txt, holding the failure message and the last
 *        @p trafficEntries traffic log entries. Then print a prompt to stdout naming the
 *        failure and the file, ready to paste into a new debugging session. If the file
 *        cannot be written, the failure and traffic log are printed to stdout instead.
 *
 * @param logName        Names the test in the file name and prompt. Must be usable in a
 *                       file name, so no spaces or brackets.
 * @param testSourcePath The failing test's source file, usually __FILE__, so the prompt
 *                       points at the code that failed.
 * @param failureMessage The message the test fails with.
 * @param router         The router whose traffic log is written.
 * @param trafficEntries Number of traffic log entries to write. Clamped to the log size.
 */
void writeFailureLog(const char     *logName,
                     const char     *testSourcePath,
                     const char     *failureMessage,
                     const Router   &router,
                     const uint16_t  trafficEntries)
{
  const std::filesystem::path logDirectory {ATAMS_TEST_LOG_DIR};
  const std::filesystem::path logPath      {logDirectory / (std::string(logName) + "_" + getLocalTimestamp() + ".txt")};

  std::error_code directoryError {};

  static_cast<void>(std::filesystem::create_directories(logDirectory, directoryError));

  const std::string logPathString {logPath.string()};
  FILE             *logFilePtr    {fopen(logPathString.c_str(), "w")};

  if (logFilePtr == nullptr)
  {
    printf("Could not write the failure log %s: printing it here instead\n", logPathString.c_str());
    printf("%s failed: %s\n", logName, failureMessage);

    router.printTrafficLog(stdout, trafficEntries);

    return; /* Early Return */
  }

  fprintf(logFilePtr, "Test:    %s\n", logName);
  fprintf(logFilePtr, "Source:  %s\n", testSourcePath);
  fprintf(logFilePtr, "Build:   %s\n", ATAMS_TESTS_BUILD_NAME);
  fprintf(logFilePtr, "Failure: %s\n\n", failureMessage);
  fprintf(logFilePtr, "Last %u traffic log entries, oldest first:\n", static_cast<unsigned int>(trafficEntries));

  router.printTrafficLog(logFilePtr, trafficEntries);

  static_cast<void>(fclose(logFilePtr));

  printf("\n---- Paste into a new Claude Code session ----\n");
  printf("The Atams harness test %s (%s build) failed: %s\n", logName, ATAMS_TESTS_BUILD_NAME, failureMessage);
  printf("Test source: %s\n", testSourcePath);
  printf("Failure log with the end of the bus traffic: %s\n", logPathString.c_str());
  printf("Read the test source and the failure log, then diagnose the failure.\n");
  printf("----------------------------------------------\n\n");
  static_cast<void>(fflush(stdout));
}

} /* End Namespace - AtamsTestHarness */

/**
  * @}End of File
  */
