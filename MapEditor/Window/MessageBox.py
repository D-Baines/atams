from PySide6.QtCore    import Qt
from PySide6.QtWidgets import QDialog, QHBoxLayout, QLabel, QPlainTextEdit, QPushButton, QVBoxLayout, QWidget

class MessageBox(QDialog):
  """A message with centred text and buttons. Used instead of Qt's, which is laid out differently on each system."""

  def __init__(self, parent: QWidget, title: str, message: str, buttonNames: list[str], details: str) -> None:
    super().__init__(parent.window())
    self.clickedButton = ""
    self.setWindowTitle(title)
    self.setMinimumWidth(320)

    messageLabel = QLabel(message)
    messageLabel.setAlignment(Qt.AlignmentFlag.AlignCenter)
    messageLabel.setWordWrap(True)

    layout = QVBoxLayout(self)
    layout.setContentsMargins(24, 24, 24, 20)
    layout.setSpacing(20)
    layout.addWidget(messageLabel)

    if details != "":
      detailsBox = QPlainTextEdit(details)
      detailsBox.setReadOnly(True)
      detailsBox.setMinimumWidth(520)
      layout.addWidget(detailsBox)

    buttonLayout = QHBoxLayout()
    buttonLayout.setSpacing(8)
    buttonLayout.addStretch()
    for buttonName in buttonNames:
      button = QPushButton(buttonName)
      button.clicked.connect(lambda isChecked, name=buttonName: self.closeWithButton(name))
      buttonLayout.addWidget(button)
    button.setDefault(True)
    button.setFocus()
    buttonLayout.addStretch()
    layout.addLayout(buttonLayout)

  def closeWithButton(self, buttonName: str) -> None:
    """Remembers which button was clicked, then closes."""
    self.clickedButton = buttonName
    self.accept()

def showMessageBox(parent: QWidget, title: str, message: str, details: str = "") -> None:
  """Shows a message until the user dismisses it. Details are shown below it in a box that scrolls."""
  MessageBox(parent, title, message, ["OK"], details).exec()

def askQuestion(parent: QWidget, title: str, question: str, buttonNames: list[str]) -> str:
  """Asks a question and returns the name of the clicked button, or "" if it was closed another way.

  The last button is the main one, which the Enter key clicks.
  """
  messageBox = MessageBox(parent, title, question, buttonNames, "")
  messageBox.exec()
  return messageBox.clickedButton
