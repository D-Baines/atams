import re
from   dataclasses         import dataclass
from   PySide6.QtCore      import QAbstractItemModel, QEvent, QModelIndex, QPointF, QRect, QRectF, Qt
from   PySide6.QtGui       import QBrush, QColor, QPainter, QPalette, QPen, QTextCursor
from   PySide6.QtWidgets   import (QDialog, QDialogButtonBox, QLabel, QMenu, QPlainTextEdit, QStyle, QStyledItemDelegate,
                                   QStyleOptionViewItem, QVBoxLayout, QWidget)
from   Map.MemoryMap       import FieldValue, Number, VariableField, VariableOption
from   Map.VariableOptions import ACCESS_LEVELS, DATA_TYPES, WIDGETS
from   Window.Theme        import getColours

NVM_YES = "YES"
NVM_NO  = "NO"

# Sizes in pixels
ARROW_MARGIN  = 10
CHECKBOX_SIZE = 16

# How strongly a cell with a problem is tinted, from 0 to 255
PROBLEM_TINT_ALPHA = 55

@dataclass(frozen=True)
class Column:
  """One column of the variable table."""
  field:   VariableField
  heading: str
  width:   int

COLUMNS = [
  Column(VariableField.NAME,        "Var Name",        190),
  Column(VariableField.DATA_TYPE,   "Data Type",       90),
  Column(VariableField.ACCESS,      "External Access", 70),
  Column(VariableField.UNITS,       "Units",           70),
  Column(VariableField.MIN_LIMIT,   "Min Limit",       85),
  Column(VariableField.MAX_LIMIT,   "Max Limit",       85),
  Column(VariableField.DEFAULT,     "Default",         85),
  Column(VariableField.IS_NVM,      "NVM Storage",     65),
  Column(VariableField.DESCRIPTION, "Description",     260),
  Column(VariableField.WIDGET,      "Config Widget",   100),
  Column(VariableField.OPTIONS,     "Widget Options",  220),
  Column(VariableField.OPTION_MASK, "Option Mask",     85),
]

# Fields edited in a separate text box, because they can hold long text
TEXT_BOX_FIELDS = [VariableField.DESCRIPTION, VariableField.OPTIONS]

NUMBER_FIELDS = [VariableField.MIN_LIMIT, VariableField.MAX_LIMIT, VariableField.DEFAULT, VariableField.OPTION_MASK]

DROPDOWN_CHOICES: dict[VariableField, list[str]] = {
  VariableField.DATA_TYPE: list(DATA_TYPES),
  VariableField.ACCESS:    ACCESS_LEVELS,
  VariableField.WIDGET:    WIDGETS,
}

class CellTextError(Exception):
  """Text can't be put in a cell. The message says why."""

def findColumnIndex(field: VariableField) -> int:
  """Returns the position of a field's column in the table."""
  return [column.field for column in COLUMNS].index(field)

def formatCellText(field: VariableField, value: FieldValue) -> str:
  """Returns a cell's value as text, which parseCellText converts back to the same value."""
  if value is None:
    return ""
  if field == VariableField.IS_NVM:
    return NVM_YES if value else NVM_NO
  if field == VariableField.OPTIONS:
    return "\n".join(f"{option.value} = {option.label}" for option in value)
  if (field == VariableField.OPTION_MASK) and isinstance(value, int) and (value >= 0):
    return f"0x{value:02X}"
  return str(value)

def parseCellText(field: VariableField, text: str) -> FieldValue:
  """Converts text to a cell's value. Raises a CellTextError if the cell can't hold it."""
  trimmedText = text.strip()

  if field in NUMBER_FIELDS:
    return None if (trimmedText == "") else parseNumber(trimmedText)
  if field == VariableField.OPTIONS:
    return parseOptions(trimmedText)
  if field == VariableField.IS_NVM:
    if trimmedText not in ["", NVM_YES, NVM_NO]:
      raise CellTextError(f"'{trimmedText}' must be {NVM_YES} or {NVM_NO}")
    return trimmedText == NVM_YES
  if field in DROPDOWN_CHOICES:
    if (trimmedText != "") and (trimmedText not in DROPDOWN_CHOICES[field]):
      raise CellTextError(f"'{trimmedText}' must be one of {', '.join(DROPDOWN_CHOICES[field])}")
  return trimmedText

def parseNumber(text: str) -> Number:
  """Converts text such as 111, 0x6F or 1.5 to a number, or raises a CellTextError."""
  if re.fullmatch(r"[+-]?[0-9]+", text) is not None:
    return int(text)
  if re.fullmatch(r"[+-]?0[xX][0-9a-fA-F]+", text) is not None:
    return int(text, 16)
  if re.fullmatch(r"[+-]?([0-9]+\.?[0-9]*|\.[0-9]+)([eE][+-]?[0-9]+)?", text) is not None:
    return float(text)
  raise CellTextError(f"'{text}' isn't a number")

def parseOptions(text: str) -> tuple[VariableOption, ...]:
  """Converts lines such as "0 = Off" to options, or raises a CellTextError."""
  options: list[VariableOption] = []
  for line in text.splitlines():
    if line.strip() == "":
      continue
    valueText, separator, label = line.partition("=")
    if separator == "":
      raise CellTextError(f"'{line.strip()}' must be a value and a label, such as 0 = Off")
    value = parseNumber(valueText.strip())
    if value in [option.value for option in options]:
      raise CellTextError(f"the option value {value} is used more than once")
    options.append(VariableOption(value, label.strip()))
  return tuple(options)

class CellDelegate(QStyledItemDelegate):
  """Tints a cell with a problem, using the colour the table model gives as its background, and shades the current cell."""

  def initStyleOption(self, option: QStyleOptionViewItem, index: QModelIndex) -> None:
    """Called by Qt before drawing a cell. The full problem colour is removed, because paint adds a softer tint.
    The current cell gets a stronger grey than the rest of the selection, as the table has no focus outline."""
    super().initStyleOption(option, index)
    option.backgroundBrush = QBrush()
    isCurrentCell = bool(option.state & QStyle.StateFlag.State_HasFocus)
    if isCurrentCell:
      option.palette.setColor(QPalette.ColorRole.Highlight, QColor(getColours().currentCell))

  def paint(self, painter: QPainter, option: QStyleOptionViewItem, index: QModelIndex) -> None:
    """Called by Qt to draw a cell. The tint goes underneath, so that the text stays clear."""
    problemColour = index.data(Qt.ItemDataRole.BackgroundRole)
    if problemColour is not None:
      tintColour = QColor(problemColour)
      tintColour.setAlpha(PROBLEM_TINT_ALPHA)
      painter.fillRect(option.rect, tintColour)
    super().paint(painter, option, index)

class DropdownDelegate(CellDelegate):
  """Draws an arrow in a cell that opens a dropdown list."""

  def paint(self, painter: QPainter, option: QStyleOptionViewItem, index: QModelIndex) -> None:
    """Called by Qt to draw a cell."""
    super().paint(painter, option, index)
    centre = QPointF(option.rect.right() - ARROW_MARGIN, option.rect.center().y() + 0.5)
    painter.save()
    painter.setRenderHint(QPainter.RenderHint.Antialiasing)
    painter.setPen(Qt.PenStyle.NoPen)
    painter.setBrush(QColor(getColours().disabledText))
    painter.drawPolygon([centre + QPointF(-4, -2), centre + QPointF(4, -2), centre + QPointF(0, 3)])
    painter.restore()

class CheckboxDelegate(CellDelegate):
  """Draws a checkbox in the middle of a cell, and toggles it with a click or the space bar."""

  def initStyleOption(self, option: QStyleOptionViewItem, index: QModelIndex) -> None:
    """Called by Qt before drawing a cell. Qt's own checkbox is removed, because it can't be centred."""
    super().initStyleOption(option, index)
    option.features &= ~QStyleOptionViewItem.ViewItemFeature.HasCheckIndicator

  def findCheckboxRect(self, cellRect: QRect) -> QRect:
    """Returns where the checkbox is drawn in a cell."""
    checkboxRect = QRect(0, 0, CHECKBOX_SIZE, CHECKBOX_SIZE)
    checkboxRect.moveCenter(cellRect.center())
    return checkboxRect

  def isChecked(self, index: QModelIndex) -> bool:
    """Returns whether a cell is ticked."""
    return Qt.CheckState(index.data(Qt.ItemDataRole.CheckStateRole)) == Qt.CheckState.Checked

  def paint(self, painter: QPainter, option: QStyleOptionViewItem, index: QModelIndex) -> None:
    """Called by Qt to draw a cell."""
    super().paint(painter, option, index)
    checkboxRect = self.findCheckboxRect(option.rect)
    painter.save()
    painter.setRenderHint(QPainter.RenderHint.Antialiasing)
    painter.setPen(QPen(QColor(getColours().checkboxEdge), 1))
    painter.setBrush(QColor(getColours().base))
    painter.drawRoundedRect(QRectF(checkboxRect).adjusted(0.5, 0.5, -0.5, -0.5), 3, 3)
    if self.isChecked(index):
      corner = QPointF(checkboxRect.topLeft())
      painter.setPen(QPen(QColor(getColours().accent), 2.2, Qt.PenStyle.SolidLine, Qt.PenCapStyle.RoundCap))
      painter.drawPolyline([corner + QPointF(3.5, 8.5), corner + QPointF(6.5, 11.5), corner + QPointF(12.5, 4.5)])
    painter.restore()

  def editorEvent(self, event: QEvent, model: QAbstractItemModel, option: QStyleOptionViewItem, index: QModelIndex) -> bool:
    """Called by Qt when a cell is clicked or a key is pressed in it."""
    # The second of two quick clicks only arrives here as a double click, because Qt's table ignores its release
    clickTypes = [QEvent.Type.MouseButtonRelease, QEvent.Type.MouseButtonDblClick]
    isClicked  = ((event.type() in clickTypes)                  and
                  (event.button() == Qt.MouseButton.LeftButton) and
                  self.findCheckboxRect(option.rect).contains(event.position().toPoint()))
    isSpaceKey = (event.type() == QEvent.Type.KeyPress) and (event.key() == Qt.Key.Key_Space)
    if not (isClicked or isSpaceKey):
      return False
    newState = Qt.CheckState.Unchecked if self.isChecked(index) else Qt.CheckState.Checked
    return model.setData(index, newState, Qt.ItemDataRole.CheckStateRole)

def createDropdownMenu(field: VariableField, currentText: str, parent: QWidget) -> QMenu:
  """Returns the dropdown list for a cell, with its current value in bold. Each action holds the new cell text."""
  menu = QMenu(parent)
  for choice in ["", *DROPDOWN_CHOICES[field]]:
    action = menu.addAction(choice or "(blank)")
    action.setData(choice)
    if choice == currentText:
      boldFont = action.font()
      boldFont.setBold(True)
      action.setFont(boldFont)
      menu.setActiveAction(action)
  return menu

class CellTextDialog(QDialog):
  """Edits a cell that needs more space than the table gives it. It can't be accepted until the text is valid.
  In a release, it only shows the text, with a Close button."""

  def __init__(self, field: VariableField, variableName: str, cellText: str, isReadOnly: bool, parent: QWidget) -> None:
    super().__init__(parent)
    self.field = field
    self.setWindowTitle(f"{COLUMNS[findColumnIndex(field)].heading} - {variableName or 'Unnamed variable'}")
    self.resize(420, 300)

    self.textBox    = QPlainTextEdit(cellText)
    self.errorLabel = QLabel()
    self.errorLabel.setWordWrap(True)
    if isReadOnly:
      self.buttons = QDialogButtonBox(QDialogButtonBox.StandardButton.Close)
      self.textBox.setReadOnly(True)
    else:
      self.buttons = QDialogButtonBox(QDialogButtonBox.StandardButton.Ok | QDialogButtonBox.StandardButton.Cancel)
    self.textBox.moveCursor(QTextCursor.MoveOperation.End)

    layout = QVBoxLayout(self)
    if field == VariableField.OPTIONS:
      layout.addWidget(QLabel("One option per line, such as 0 = Off"))
    layout.addWidget(self.textBox)
    layout.addWidget(self.errorLabel)
    layout.addWidget(self.buttons)

    self.textBox.textChanged.connect(self.checkText)
    self.buttons.accepted.connect(self.accept)
    self.buttons.rejected.connect(self.reject)
    self.checkText()

  def checkText(self) -> None:
    """Shows what is wrong with the text, and only allows OK if nothing is."""
    errorText = ""
    try:
      parseCellText(self.field, self.textBox.toPlainText())
    except CellTextError as error:
      errorText = str(error)
    self.errorLabel.setText(errorText)
    okButton = self.buttons.button(QDialogButtonBox.StandardButton.Ok)
    if okButton is not None:
      okButton.setEnabled(errorText == "")
