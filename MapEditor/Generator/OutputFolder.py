from pathlib import Path

# Every generated C++ file has this in its header comment
GENERATED_FILE_MARKER = "Auto-generated file"

class OutputFolderError(Exception):
  """The generated files can't be written. The message says why."""

def checkMapsFolders(nodeMapsFolder: Path, hubMapsFolder: Path) -> None:
  """Raises an OutputFolderError unless both maps folders exist and are separate."""
  for folderName, folder in [("Node", nodeMapsFolder), ("Hub", hubMapsFolder)]:
    if not folder.is_dir():
      raise OutputFolderError(f"The {folderName} maps folder doesn't exist: {folder}")

  if isSameOrInside(nodeMapsFolder, hubMapsFolder) or isSameOrInside(hubMapsFolder, nodeMapsFolder):
    raise OutputFolderError("The Node and Hub maps folders must be separate, and neither can be inside the other.")

def isSameOrInside(folder: Path, otherFolder: Path) -> bool:
  """Returns whether a folder is the other folder, or is anywhere inside it."""
  fullPath = folder.resolve()
  return any(parent.samefile(otherFolder) for parent in [fullPath, *fullPath.parents])

def writeGeneratedFiles(mapFolder: Path, files: dict[str, str]) -> None:
  """Writes the generated files to a Map<Name> folder, and removes generated files that are no longer needed."""
  try:
    mapFolder.mkdir(exist_ok=True)
    # Leftovers are removed first. On Windows and macOS, a leftover whose name only differs by case is the same
    # file as its replacement, so removing it afterwards would delete the new file.
    for leftoverFile in findLeftoverFiles(mapFolder, list(files)):
      leftoverFile.unlink()
    for fileName, fileText in files.items():
      (mapFolder / fileName).write_text(fileText, encoding="utf-8")
  except OSError as error:
    raise OutputFolderError(f"The files in {mapFolder} can't be written: {error.strerror}. "
                            f"Generate again once this is fixed, because the folder may be incomplete.")

def findLeftoverFiles(mapFolder: Path, newFileNames: list[str]) -> list[Path]:
  """Returns files from an earlier generation that won't be replaced by this one."""
  return [filePath for filePath in mapFolder.iterdir()
          if (filePath.name not in newFileNames) and isGeneratedFile(filePath)]

def isGeneratedFile(filePath: Path) -> bool:
  """Returns whether a file was written by the generator."""
  if not filePath.is_file():
    return False
  if filePath.name.startswith("Map") and filePath.name.endswith(".widgets.json"):
    return True
  if (not filePath.name.startswith(("Map", "Block"))) or (filePath.suffix not in [".hpp", ".cpp"]):
    return False
  return GENERATED_FILE_MARKER in filePath.read_text(encoding="utf-8", errors="replace")
