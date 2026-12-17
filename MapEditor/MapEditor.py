import sys
from   pathlib           import Path
from   PySide6.QtGui     import QIcon
from   PySide6.QtWidgets import QApplication
from   Window.MainWindow import APP_NAME, MainWindow
from   Window.Theme      import applyTheme, loadFonts

ICON_PATH = Path(__file__).parent / "Images" / "icon.png"

def main() -> int:
  """Starts the app."""
  app = QApplication(sys.argv)
  app.setApplicationName(APP_NAME)
  # Set for the whole app, so that message boxes and the macOS Dock don't show the Python icon
  app.setWindowIcon(QIcon(str(ICON_PATH)))
  loadFonts()
  applyTheme(app)
  app.styleHints().colorSchemeChanged.connect(lambda: applyTheme(app))
  window = MainWindow()
  window.show()
  return app.exec()

if __name__ == "__main__":
  sys.exit(main())
