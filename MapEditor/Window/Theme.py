from dataclasses       import dataclass
from pathlib           import Path
from string            import Template
from PySide6.QtCore    import Qt
from PySide6.QtGui     import QColor, QFontDatabase, QGuiApplication, QPalette
from PySide6.QtWidgets import QApplication
from Map.MapValidation import Severity

# Qt's own style, which looks the same on Windows, macOS and Linux
APP_STYLE = "Fusion"

# The same font as the Atams GUI. It is loaded from these files, so it doesn't need to be installed.
FONTS_FOLDER = Path(__file__).parent.parent / "Fonts"
FONT_FILES   = ["Inter-Regular.ttf", "Inter-Bold.ttf"]

@dataclass(frozen=True)
class ThemeColours:
  """Every colour used by the app, as #RRGGBB."""
  window:        str  # Behind everything
  base:          str  # Lists, tables and text boxes
  heading:       str  # Table headings
  line:          str  # Grid lines and separators
  text:          str
  disabledText:  str
  button:        str
  scrollHandle:  str
  selection:     str  # Behind selected cells and list items
  currentCell:   str  # Behind the cell the arrow keys move from, while the table has focus
  checkboxEdge:  str  # Around the NVM checkbox, so it stands out from the selection
  accent:        str  # The main button, ticks and buttons under the mouse
  accentText:    str  # Text on the accent colour
  error:         str
  warning:       str

# The same colours as the Atams GUI (ImGuiCol_ values in Application.cpp and GuiUtils.hpp)
DARK_COLOURS = ThemeColours(window       = "#242424",
                            base         = "#14171A",
                            heading      = "#303033",
                            line         = "#3B3B40",
                            text         = "#FFFFFF",
                            disabledText = "#808080",
                            button       = "#424242",
                            scrollHandle = "#45474D",
                            selection    = "#3A3B40",
                            currentCell  = "#55575E",
                            checkboxEdge = "#808080",
                            accent       = "#70BAFA",
                            accentText   = "#FFFFFF",
                            error        = "#E64D4D",
                            warning      = "#FFA600")

# The Atams GUI has no light theme, so these are light greys with darker versions of its accent colours
LIGHT_COLOURS = ThemeColours(window       = "#F0F0F1",
                             base         = "#FFFFFF",
                             heading      = "#E4E4E7",
                             line         = "#D6D6DB",
                             text         = "#1C1C1E",
                             disabledText = "#9A9A9F",
                             button       = "#DCDCE0",
                             scrollHandle = "#BDBDC4",
                             selection    = "#DDDDE3",
                             currentCell  = "#C4C4CC",
                             checkboxEdge = "#9A9A9F",
                             accent       = "#3F97E0",
                             accentText   = "#FFFFFF",
                             error        = "#D0343A",
                             warning      = "#B86E00")

STYLE_SHEET = Template("""
QWidget                        { font-family: "Inter"; font-size: 13px; }
QToolBar                       { background: $window; border: none; border-bottom: 1px solid $line; padding: 5px; spacing: 5px; }
QToolBar::separator            { background: $line; width: 1px; margin: 4px 5px; }
QToolButton, QPushButton       { background: $button; color: $text; border: none; border-radius: 3px; padding: 5px 11px; }
QToolButton:hover, QPushButton:hover, QToolButton#mainButton, QPushButton:default
                               { background: $accent; color: $accentText; }
QToolButton:disabled, QPushButton:disabled, QToolButton#mainButton:disabled
                               { background: $heading; color: $disabledText; }
QLabel#heading                 { font-weight: bold; font-size: 15px; padding: 4px 0px; }
QListWidget, QTableView        { background: $base; border: 1px solid $line; border-radius: 3px; gridline-color: $line; }
QListWidget, QTableView        { outline: 0; }
QListWidget::item              { padding: 4px; }
QListWidget::item:selected     { background: $selection; color: $accent; }
QHeaderView                    { background: $heading; border: none; }
QHeaderView::section, QTableCornerButton::section
                               { background: $heading; color: $text; border: none; border-right: 1px solid $line;
                                 border-bottom: 1px solid $line; padding: 4px; }
QLineEdit, QPlainTextEdit      { background: $base; border: 1px solid $line; border-radius: 3px; padding: 4px; }
QLineEdit:focus, QPlainTextEdit:focus { border-color: $accent; }
QTableView QLineEdit           { border-radius: 0px; padding: 0px 2px; }
QMenu                          { background: $window; border: 1px solid $line; padding: 4px; }
QMenu::item                    { padding: 5px 18px 5px 10px; border-radius: 3px; }
QMenu::item:selected           { background: $selection; }
QMenu::item:disabled           { color: $disabledText; }
QScrollBar                     { background: $base; border: none; }
QScrollBar:vertical            { width: 12px; }
QScrollBar:horizontal          { height: 12px; }
QScrollBar::handle             { background: $scrollHandle; border-radius: 4px; margin: 2px; }
QScrollBar::handle:vertical    { min-height: 30px; }
QScrollBar::handle:horizontal  { min-width: 30px; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0px; height: 0px; }
QScrollBar::add-page, QScrollBar::sub-page { background: none; }
QSplitter::handle:horizontal   { background: $line; margin: 0px 8px; }
QSplitter::handle:vertical     { background: $line; margin: 8px 0px; }
QStatusBar                     { border-top: 1px solid $line; }
QStatusBar::item               { border: none; }
""")

def getColours() -> ThemeColours:
  """Returns the colours for the system's current light or dark theme."""
  isDark = (QGuiApplication.styleHints().colorScheme() == Qt.ColorScheme.Dark)
  return DARK_COLOURS if isDark else LIGHT_COLOURS

def getSeverityColour(severity: Severity) -> QColor:
  """Returns the colour that marks an error or a warning."""
  colours = getColours()
  return QColor(colours.error if (severity == Severity.ERROR) else colours.warning)

def loadFonts() -> None:
  """Makes the app's fonts available. If a file is missing, Qt uses the system font instead."""
  for fontFile in FONT_FILES:
    QFontDatabase.addApplicationFont(str(FONTS_FOLDER / fontFile))

def applyTheme(app: QApplication) -> None:
  """Sets the app's style and colours. Must be called again when the system theme changes."""
  colours = getColours()
  palette = QPalette(QColor(colours.button), QColor(colours.window))
  for role, colour in [(QPalette.ColorRole.Base,            colours.base),
                       (QPalette.ColorRole.Text,            colours.text),
                       (QPalette.ColorRole.WindowText,      colours.text),
                       (QPalette.ColorRole.ButtonText,      colours.text),
                       (QPalette.ColorRole.Highlight,       colours.selection),
                       (QPalette.ColorRole.HighlightedText, colours.text),
                       (QPalette.ColorRole.ToolTipBase,     colours.window),
                       (QPalette.ColorRole.ToolTipText,     colours.text),
                       (QPalette.ColorRole.PlaceholderText, colours.disabledText)]:
    palette.setColor(role, QColor(colour))
  palette.setColor(QPalette.ColorGroup.Disabled, QPalette.ColorRole.Text,       QColor(colours.disabledText))
  palette.setColor(QPalette.ColorGroup.Disabled, QPalette.ColorRole.ButtonText, QColor(colours.disabledText))

  app.setStyle(APP_STYLE)
  app.setPalette(palette)
  app.setStyleSheet(STYLE_SHEET.substitute(vars(colours)))
