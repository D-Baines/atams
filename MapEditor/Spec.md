# Atams Map Editor - Specification

A desktop app for editing Atams Memory Maps, generating their C++ files, and saving releases. Maps are stored as YAML.

This is a trial. The existing `Autogen` tool and its xlsx maps must keep working and must not be changed. If the trial is rejected, `MapEditor` is deleted and the release check moves into `Autogen`.

## Working rules

- Act as the sole maintainer: write for future maintenance. The reviewer knows C++ better than Python.
- The call flow must be easy to trace, and code should read like plain English, with descriptive names like the Atams C++ code.
- Types on every argument and return value.
- Same style as the existing Autogen Python: camelCase, 2-space indents.
- Plain functions by default. Classes only for data and Qt widgets. No clever shortcuts.
- A short docstring on each public function. No comments that only make sense with knowledge of a conversation.
- Only create or change files inside `MapEditor`. Do not commit.
- Python 3.12, PySide6 (QtCore, QtGui and QtWidgets only) and `ruamel.yaml`.

## Map file

```yaml
formatVersion: 1
name: "Motor Controller"
releaseFolder: "Releases/MotorController"
blocks:
  - name: "Speed Control"
    variables:
      - name: "Target Speed"
        type: float
        access: RW
        units: "rpm"
        min: 0
        max: 3000
        default: 100
        nvm: true
        description: "Speed requested by the operator"
      - name: "Mode"
        type: uint8_t
        access: RW
        default: 0
        widget: Dropdown
        options:
          0: "Off"
          1: "On"
```

- Block and variable order sets the var IDs, which start after the Universal Block.
- `type`: `uint8_t`, `int8_t`, `uint16_t`, `int16_t`, `uint32_t`, `int32_t`, `float`.
- `access`: `RO`, `RW`.
- `widget`: `Input`, `Checkbox`, `Dropdown` (writable), `Value`, `BoolState`, `ReadOption` (read-only). If unset, the generator uses `Input` for `RW` and `Value` for `RO`, as Autogen does.
- `optionMask`: the bits of a read value that the Atams GUI's Status card compares with the options. If unset, it compares the whole value. Written after `options`, and shown in hex in the table.
- Required: `name`, `type`, `access`. Other variable fields are left out when unset. A missing `nvm` means false.
- Fields are always written in the order shown, with all free text quoted.
- `releaseFolder` is relative to the map file, and is left out when unset.
- `formatVersion` is an integer, separate from the Atams version, raised only when this layout changes. The app opens its own version and older ones, upgrades on save, and refuses newer ones.
- A file with a duplicated option value won't open. The error gives its line number.
- A failed save must not damage the existing file: write a temporary file, then replace the original.

## Validation

Errors block generation and releases, but the map can still be saved.

**Errors**
- Missing or invalid name, type, access or widget.
- A map, block or variable name that doesn't start with a letter, or contains anything except letters, numbers, spaces and underscores.
- Two blocks, or two variables in one block, with the same C++ name.
- Two variables with the same NVM hash, including the Universal Block's variables.
- A default, limit or option value that doesn't fit the type.
- Min above max.
- A default outside the limits, or no default when 0 is outside the limits.
- An option outside the limits. Duplicated option values are refused when entered, pasted or opened.
- A writable widget on an `RO` variable.
- `Dropdown` or `ReadOption` without options.
- An option mask on a `float`, without options, not above 0, or that doesn't fit the type.
- An option that uses bits outside the option mask, because it could never match.

**Warnings**
- The default isn't one of the options.

## Releases

- **Save Release** asks for a version, generates the C++, then saves a copy of the map to the release folder as `<MapName>_<version>.yaml`.
- The copy also has a `release` section with the version, date and time, map checksum, NVM checksum and file hash. The date and time is in UTC, such as `"2026-12-17 14:32:08+00:00"`.
- `fileHash` is the SHA-256 of the release's text without its `fileHash` line, with Windows line endings treated as `\n` because Git can change them. It is hashed from the text, not the parsed map, so a later format version can't change old releases' hashes.
- A release that doesn't match its `fileHash`, or has none, is an error and is left out of the check. The error says to restore it from version control, or delete it if compatibility with that release isn't needed, and not to recalculate the hash. This catches accidental edits only: anyone can recalculate the hash on purpose.
- Releases can be deleted. Each one is checked on its own, so deleting one never affects the others.
- It is blocked by any error, or if that version already exists. The app never edits or overwrites a release.
- **Open** opens a release read-only. Its cells can be selected and copied, and descriptions and options read in the text window, but nothing can be changed. Save, Map Settings, Generate and Save Release are disabled. The title says it is a release, and the status bar shows its version, date and time, and checksums.
- An open release is only checked on its own errors, plus an error if it doesn't match its `fileHash`. It isn't checked against the release folder, because its `releaseFolder` is relative to the map it came from. `GenerateMap.py` still refuses a release.
- A missing release folder or an unreadable release is an error. No release folder set is a warning.

The check runs after every edit and before generation. It reads every release in the folder, and only compares variables with `nvm: true` in both maps. "Later" means a later recorded date and time.

**Errors**
- A variable has the same NVM hash as a released variable with a different name.
- A variable's name and type were stored in one release, not stored with that name and type in a later release, and are now back. Nodes may skip releases, so one could restore the old value. The fix is to rename the variable; there is no override.

**Warnings, compared with the latest release only**
- A variable's units changed.
- Stored variables will reset to their defaults, because they or their block were renamed, removed or retyped. Show one line per block with a count, and the variable names in its tooltip.

## Generation

- Output must match the current Autogen tool for the same map, apart from timestamps, option masks and `fileChecksum`.
- `fileChecksum` is the first line of the `.widgets.json`, and is the Atams CRC32 of the rest of its text, with Windows line endings treated as `\n`. The Atams GUI refuses a file without it, or that doesn't match it. This catches accidental edits only: anyone can recalculate it on purpose.
- Files go in `Map<Name>` inside the Node maps folder and the Hub maps folder. One run always generates both, with the same timestamp: bus initialisation fails if they differ.
- The maps folders can have any name and location, matching `ATAMS_NODE_MAPS_DIR` and `ATAMS_HUB_MAPS_DIR`. Both must exist, and neither may be the same as, or inside, the other.
- The app saves the map first, and asks before overwriting an existing `Map<Name>` folder, every time.
- All text is built in memory before anything is written, so a map error never leaves partial output.
- Leftover generated files in `Map<Name>` are removed, such as the header of a renamed block. Other files are never touched.
- `GenerateMap.py` generates from the command line using the same checks. It overwrites without asking.

## Editing

- One map is open at a time. **New** asks where to save the map straight away, and names the map after the file. Each Data Block is a table with the Autogen column names.
- Type, access and widget are dropdowns that open with one click, and NVM is a checkbox. Descriptions and options are edited in a separate text window, with one option per line, such as `0 = Off`.
- Text that isn't a number is refused in a number cell. Numbers that break a rule are kept and shown as errors.
- Arrow keys move between cells, Shift+arrows selects, and Alt+Up/Down moves the selected rows or block. Both are also in the right-click menu. No buttons for moving, and no drag and drop.
- Rows can be added, inserted and deleted, several at a time. Blocks can be added, renamed, deleted and moved. A block is renamed with a double click, F2 or the right-click menu.
- There is no sorting, because order sets the var IDs.
- Copy, cut and paste use tab-separated text, and work between blocks:
  - Whole rows are inserted below the selected row.
  - A group of cells replaces cells from the selected cell onwards, adding rows if needed.
  - One copied cell fills every selected cell.
  - A paste with any invalid cell is refused completely, with a list of the problems.
- Pasting from Excel needs no special handling.
- Delete clears the selected cells.
- Every change can be undone, up to 100 steps, with one history for the whole map. Each step is the previous whole map, kept in memory only. A paste or multi-row move is one step. Undo shows the block it affects, and saving doesn't clear the history.
- Closing, or opening another map, with unsaved changes asks first.
- When saving, if the file has changed on disk since it was opened, the app asks before overwriting it.

## Window

```
[New] [Open] [Save]  [Undo] [Redo]  [Map Settings]      [Generate] [Save Release]
+---------------+-----------------------------------------------+
| Blocks        | Var Name     | Data Type | External Access |  |
|  Speed   (2!) | Target Speed | float     | RW              |  |
|  Sensors      | Mode         | uint8_t   | RW              |  |
| [Add] [Delete]| [Add Row] [Insert Row] [Delete Row]           |
+---------------+-----------------------------------------------+
| Problems: 2 errors, 1 warning                                 |
|  Speed / Target Speed: default 4000 is above max 3000         |
+---------------------------------------------------------------+
  MotorController | 42 variables | NVM needed: 196 bytes
```

- The block list shows problem counts. Cells with problems are tinted red or amber with no outline, and clicking a problem jumps to its cell.
- Buttons name what they act on, such as **Delete Block** and **Delete Row**. The block list can be dragged to any width.
- **Map Settings** holds the map name, release folder, and Node and Hub maps folders.
- The maps folders are saved per user and per map file, using `QSettings` with an ini file, not in the YAML.
- The app follows the system light or dark theme. Problem colours must be readable in both.
- The dark theme uses the Atams GUI's colours. The GUI has no light theme, so the light one is the app's own.
- The app should look the same on every platform: it uses Qt's Fusion style and the Inter font, loaded from `Fonts`. Only title bars and file windows are the system's own.
- Messages have no icon, and their text and buttons are centred.

## Modules

Only `Window` uses Qt. It calls the other folders, never the reverse.

```
MapEditor/
  MapEditor.py              Starts the app
  GenerateMap.py            Generates from the command line
  requirements.txt
  Fonts/                    Inter, as used by the Atams GUI, with its licence
  Images/                   Copied from Autogen, only those used
  Map/
    MemoryMap.py            MemoryMap, DataBlock and Variable classes, which can't be altered in place
    VariableOptions.py      Allowed types with ranges and sizes, access levels, widgets
    MapFile.py              Reads and writes the YAML
    CppNames.py             Converts names to C++ names and NVM hashes
    MapValidation.py        Finds errors and warnings in a map
    Releases.py             Saves releases and checks a map against them
    AtamsCRC32.py           Copied from Autogen
  Generator/
    MapGenerator.py         Runs the whole generation, in order
    CppFiles.py             Builds the C++ text from the templates
    WidgetsFile.py          Builds the .widgets.json text
    MapChecksums.py         Map checksum, NVM checksum and NVM size
    OutputFolder.py         Checks folders, writes files, removes leftovers
    Templates/              Copied from Autogen
  Window/
    MainWindow.py           Toolbar, layout and connecting the parts
    MapDocument.py          The open map: edits, undo, saving
    VariableTable.py        The table for one block
    CellEditors.py          Dropdowns, the checkbox and the text window
    TableClipboard.py       Copy, cut and paste
    BlockList.py            The block list
    ProblemList.py          The problems list
    MapSettingsDialog.py    Map name, release folder and maps folders
    MessageBox.py           Messages and questions
    Theme.py                Colours, style and fonts
    UserSettings.py         Remembers folders on this computer
  Tests/
```

**Editing a cell**

```
VariableTable -> MapDocument.changeMap(newMap)
  -> stores the old map for undo
  -> MapValidation.findMapProblems(newMap)
  -> Releases.findReleaseProblems(newMap, releases)
  -> emits mapChanged -> table, block list and problem list refresh
```

Every edit goes through `changeMap`.

**Generating**

```
MainWindow.generateMap -> asks before overwriting -> MapDocument.save
  -> MapGenerator.generateMap
       -> findMapProblems, findReleaseProblems   (stops on any error)
       -> CppFiles and WidgetsFile build all text in memory
       -> OutputFolder writes it and removes leftovers
```

Save Release does the same, then calls `Releases.saveRelease`. `GenerateMap.py` calls the same `MapGenerator.generateMap`.

## Tests

Only three, for silent mistakes the Atams library can't detect:

1. **Releases:** two variables in one map with the same hash, a hash match with a released variable with a different name, a reused name, a type changed and then changed back, and an edited release are all errors. Releases are compared in date order, not file name order. A release with Windows line endings is not.
2. **Map file:** saving and reopening a map that uses every field gives the same map, including text such as `Off`.
3. **Table edits:** pasting and moving rows put the right values in the right variables, and undo restores the original map.

## Checks before handing over

Done once, with no files left behind:

- Convert the other xlsx maps and compare their output with Autogen's as well.
- Build and run the Atams test harness with maps generated from YAML, in a temporary copy.
- Run the app and check screenshots in light and dark themes.
- Report any output difference or unfinished item.

## Not in this version

xlsx export (the next step if the trial succeeds), saving a release as an editable map, generating from a release, find and filtering, a diff viewer, a proper options table, a warning when the map has changed since it was last generated, and the README updates. The README must say that the release check can't cover firmware flashed without saving a release.

## Trial result

The user builds a small map, edits the converted `TestMap`, generates, saves a release, and confirms a reused name is blocked. The trial succeeds if they would choose the app over Excel, after at most one round of fixes.
