from PySide6.QtCore    import QSize, Qt, Signal
from PySide6.QtGui     import QColor, QIcon, QPainter, QPixmap
from PySide6.QtWidgets import QLabel, QListWidget, QListWidgetItem, QVBoxLayout, QWidget
from Map.MapValidation import MapProblem, Severity, countProblems, describeProblem, hasErrors
from Map.MemoryMap     import MemoryMap
from Window.Theme      import getSeverityColour

DOT_SIZE = 8

def findWorstSeverity(problems: list[MapProblem]) -> Severity:
  """Returns ERROR if any of the problems is an error."""
  return Severity.ERROR if hasErrors(problems) else Severity.WARNING

def createDotIcon(colour: QColor) -> QIcon:
  """Returns a round dot in the given colour."""
  pixmap = QPixmap(DOT_SIZE * 2, DOT_SIZE * 2)
  pixmap.fill(Qt.GlobalColor.transparent)
  painter = QPainter(pixmap)
  painter.setRenderHint(QPainter.RenderHint.Antialiasing)
  painter.setPen(Qt.PenStyle.NoPen)
  painter.setBrush(colour)
  painter.drawEllipse(pixmap.rect())
  painter.end()
  return QIcon(pixmap)

def formatCount(count: int, name: str) -> str:
  """Returns a count with its name, such as "1 error" or "2 errors"."""
  return f"{count} {name}" if (count == 1) else f"{count} {name}s"

class ProblemList(QWidget):
  """Lists every problem in the map, errors first. Clicking one emits problemClicked."""

  problemClicked = Signal(MapProblem)

  def __init__(self) -> None:
    super().__init__()
    self.problems:     list[MapProblem] = []
    self.summaryLabel = QLabel()
    self.listWidget   = QListWidget()
    self.summaryLabel.setObjectName("heading")
    self.listWidget.setIconSize(QSize(DOT_SIZE, DOT_SIZE))
    self.listWidget.setWordWrap(True)
    self.listWidget.setResizeMode(QListWidget.ResizeMode.Adjust)
    self.listWidget.setHorizontalScrollBarPolicy(Qt.ScrollBarPolicy.ScrollBarAlwaysOff)

    layout = QVBoxLayout(self)
    layout.setContentsMargins(0, 0, 0, 0)
    layout.addWidget(self.summaryLabel)
    layout.addWidget(self.listWidget)

    self.listWidget.itemClicked.connect(self.reportClickedProblem)

  def showProblems(self, problems: list[MapProblem], memoryMap: MemoryMap) -> None:
    """Replaces the list with the given problems."""
    errors        = [problem for problem in problems if (problem.severity == Severity.ERROR)]
    warnings      = [problem for problem in problems if (problem.severity == Severity.WARNING)]
    self.problems = errors + warnings

    self.summaryLabel.setText(f"Problems: {formatCount(countProblems(problems, Severity.ERROR), 'error')}, "
                              f"{formatCount(countProblems(problems, Severity.WARNING), 'warning')}")
    self.listWidget.clear()
    for problem in self.problems:
      item = QListWidgetItem(describeProblem(problem, memoryMap))
      item.setIcon(createDotIcon(getSeverityColour(problem.severity)))
      item.setToolTip(problem.details)
      self.listWidget.addItem(item)

  def reportClickedProblem(self, item: QListWidgetItem) -> None:
    """Tells the window which problem was clicked."""
    self.problemClicked.emit(self.problems[self.listWidget.row(item)])
