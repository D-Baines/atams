import tempfile
import unittest
from   datetime          import datetime, timedelta, timezone
from   pathlib           import Path
from   Map.CppNames      import buildNvmName, calculateNvmHash
from   Map.MapFile       import ReleaseInfo
from   Map.MapValidation import Severity
from   Map.MemoryMap     import DataBlock, MemoryMap, Variable
from   Map.Releases      import findReleaseProblems, readReleaseHistory, saveRelease

FIRST_RELEASE_TIME = datetime(2026, 1, 1, tzinfo=timezone.utc)

# Two valid variable names in the block "Motor" that have the same NVM hash
COLLIDING_NAMES = ("Speed GCHZLQQ", "Speed ZKZQMLN")

def buildMap(*variables: Variable) -> MemoryMap:
  """Returns a map with one block, which uses the folder of the map file for its releases."""
  return MemoryMap("Release Test", "Releases", (DataBlock("Motor", tuple(variables)),))

def buildStoredVariable(name: str, dataType: str) -> Variable:
  """Returns a variable that is stored in NVM."""
  return Variable(name, dataType, "RW", isNvm=True)

class ReleaseTests(unittest.TestCase):

  def findErrorsAfterReleases(self, releasedMaps: list[MemoryMap], currentMap: MemoryMap) -> list[str]:
    """Saves each map as a release, one day apart, then returns the errors found in the current map."""
    with tempfile.TemporaryDirectory() as temporaryFolder:
      mapFilePath = Path(temporaryFolder) / "ReleaseTest.yaml"
      (Path(temporaryFolder) / "Releases").mkdir()
      for releaseNumber, releasedMap in enumerate(releasedMaps, 1):
        savedAt = FIRST_RELEASE_TIME + timedelta(days=releaseNumber)
        saveRelease(releasedMap, mapFilePath, ReleaseInfo(str(releaseNumber), savedAt, 0, 0))
      problems = findReleaseProblems(currentMap, readReleaseHistory(currentMap, mapFilePath))
      return [problem.message for problem in problems if (problem.severity == Severity.ERROR)]

  def testSameHashWithDifferentName(self) -> None:
    """A variable can't have the same NVM hash as a released variable with another name."""
    firstName, secondName = COLLIDING_NAMES
    self.assertEqual(calculateNvmHash(buildNvmName("Motor", firstName)), calculateNvmHash(buildNvmName("Motor", secondName)))

    errors = self.findErrorsAfterReleases([buildMap(buildStoredVariable(firstName, "float"))],
                                          buildMap(buildStoredVariable(secondName, "float")))
    self.assertEqual(len(errors), 1)
    self.assertIn("same NVM hash", errors[0])

  def testReusedName(self) -> None:
    """A name can't come back after a release without it."""
    speed  = buildStoredVariable("Speed",  "float")
    torque = buildStoredVariable("Torque", "float")
    errors = self.findErrorsAfterReleases([buildMap(speed), buildMap(torque)], buildMap(speed, torque))
    self.assertEqual(len(errors), 1)
    self.assertIn("in release 1 but not in release 2", errors[0])

  def testTypeChangedBack(self) -> None:
    """A type can't be changed back after a release with another type."""
    speedAsFloat   = buildMap(buildStoredVariable("Speed", "float"))
    speedAsInteger = buildMap(buildStoredVariable("Speed", "uint16_t"))
    errors         = self.findErrorsAfterReleases([speedAsFloat, speedAsInteger], speedAsFloat)
    self.assertEqual(len(errors), 1)
    self.assertIn("in release 1 but not in release 2", errors[0])

  def testUnchangedMap(self) -> None:
    """A map that only adds variables to its releases has no errors."""
    speed  = buildStoredVariable("Speed",  "float")
    torque = buildStoredVariable("Torque", "float")
    self.assertEqual(self.findErrorsAfterReleases([buildMap(speed), buildMap(speed)], buildMap(speed, torque)), [])
