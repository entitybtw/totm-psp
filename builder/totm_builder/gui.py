"""The window: a tab per game (Tomb of the Mask, Color); pick (or let it find) the game file, press Build."""
from __future__ import annotations

import json
import os
import sys
import traceback

from . import detect
import totm_builder
from .build import GAMES, ICON_SIZE, PIC_SIZE, BuildError, Options, build, fit_image, preview_art

REPO = 'https://github.com/entitybtw/totm-psp'
TABS = (('totm', 'totm'), ('color', 'totm-color'))         # (game, tab caption)
PER_GAME = ('apk', 'title', 'folder', 'icon', 'background', 'engine')  # fields each tab keeps

# The look follows the MCP Tools panel: hard edges, 1 px hairlines, small monospace upper-case
# captions, an inverted primary button and outlined secondary ones, colour only for status.
# Light and dark tokens; dark by default, switched from the header and remembered.
DARK = dict(bg='#111214', well='#08090a', ink='#eceae6', strong='#ffffff',
            muted='rgba(236,234,230,150)', faint='rgba(236,234,230,95)',
            line='rgba(236,234,230,36)', line_strong='rgba(236,234,230,100)',
            accent='#3b82f6', accent_ink='#7fb0ff', inv_bg='#ffffff', inv_fg='#0b0b0c',
            good='#34d3b0', warn='#ffc24a', bad='#ff6159')
LIGHT = dict(bg='#f3f2ef', well='#e8e7e3', ink='#121216', strong='#000000',
             muted='rgba(18,18,22,160)', faint='rgba(18,18,22,110)',
             line='rgba(18,18,22,40)', line_strong='rgba(18,18,22,100)',
             accent='#2f6fe4', accent_ink='#1a56c0', inv_bg='#121216', inv_fg='#f3f2ef',
             good='#0b7a64', warn='#8c5a00', bad='#b42a20')
ROLES = ('good', 'warn', 'bad', 'muted', 'accent_ink')


def style(t: dict) -> str:
    roles = '\n'.join(f'QLabel[role="{r}"] {{ color: {t[r]}; }}\n'
                      f'QLabel#tag[role="{r}"] {{ border-color: {t[r]}; }}' for r in ROLES)
    return f"""
* {{ color: {t['ink']}; font-size: 14px; }}
QMainWindow, QWidget#root, QDialog {{ background: {t['bg']}; }}
QScrollArea, QScrollArea > QWidget > QWidget {{ background: transparent; border: none; }}
QFrame#card {{ border: 1px solid {t['line']}; }}
QLabel#hud {{ color: {t['muted']}; font-size: 11px; }}
QLabel#title {{ color: {t['strong']}; font-size: 17px; font-weight: 700; }}
QLabel#subtitle, QLabel#hint, QLabel#link {{ color: {t['muted']}; font-size: 12px; }}
QLabel#tag {{ border: 1px solid {t['line_strong']}; padding: 1px 6px; font-size: 10px; }}
{roles}
QLineEdit {{ min-height: 18px; background: {t['well']}; border: 1px solid {t['line']}; border-radius: 0;
             padding: 5px 8px; selection-background-color: {t['accent']}; selection-color: #ffffff; }}
QLineEdit:hover {{ border-color: {t['line_strong']}; }}
QLineEdit:focus {{ border-color: {t['accent']}; }}
QPushButton {{ min-height: 18px; background: transparent; border: 1px solid {t['line_strong']};
               border-radius: 0; padding: 5px 12px; font-size: 13px; font-weight: 700; }}
QPushButton:hover {{ background: {t['well']}; color: {t['strong']}; }}
QPushButton:disabled {{ color: {t['faint']}; border-color: {t['line']}; }}
QPushButton#theme {{ padding: 0; border-color: {t['line_strong']}; }}
QPushButton#theme:hover {{ border-color: {t['ink']}; }}
QPushButton#primary {{ background: {t['inv_bg']}; color: {t['inv_fg']}; border-color: {t['inv_bg']};
                       padding: 7px 26px; }}
QPushButton#primary:hover {{ background: {t['strong']}; color: {t['inv_fg']}; }}
QPushButton#primary:disabled {{ background: transparent; color: {t['faint']}; border-color: {t['line']}; }}
QCheckBox {{ spacing: 8px; }}
QProgressBar {{ background: {t['line']}; border: none; border-radius: 0; }}
QProgressBar::chunk {{ background: {t['ink']}; }}
QPlainTextEdit {{ background: {t['well']}; color: {t['muted']}; border: 1px solid {t['line']};
                  border-radius: 0; font-size: 12px; }}
QFrame#footer {{ border: none; border-top: 1px solid {t['line']}; }}
QToolButton {{ color: {t['muted']}; border: none; font-size: 11px; }}
QToolButton:hover {{ color: {t['strong']}; }}
QPushButton#gametab {{ min-height: 18px; background: transparent; color: {t['muted']};
                       border: 1px solid {t['line_strong']}; border-radius: 0; padding: 5px 16px;
                       font-size: 11px; font-weight: 700; }}
QPushButton#gametab:checked, QPushButton#gametab:checked:hover, QPushButton#gametab:checked:pressed,
QPushButton#gametab:checked:focus {{ background: #ffffff; color: #0b0b0c; border-color: {t['line_strong']}; }}
QPushButton#gametab:!checked:hover {{ color: {t['strong']}; border-color: {t['ink']}; }}
QPushButton#gametab:disabled {{ color: {t['faint']}; border-color: {t['line']}; }}
QPushButton#gametab:checked:disabled {{ background: #ffffff; color: #77777c;
                                         border-color: {t['line_strong']}; }}
QLabel#preview {{ background: #000000; border: 1px solid {t['line']}; }}
QToolTip {{ background: {t['bg']}; color: {t['ink']}; border: 1px solid {t['line_strong']}; }}
QScrollBar:vertical {{ background: transparent; width: 6px; margin: 0; }}
QScrollBar::handle:vertical {{ background: {t['line_strong']}; min-height: 30px; }}
QScrollBar::add-line, QScrollBar::sub-line, QScrollBar::add-page, QScrollBar::sub-page {{ height: 0; background: none; }}
"""


def _config_path() -> str:
    if sys.platform == 'win32':
        base = os.environ.get('APPDATA') or os.path.expanduser('~')
    elif sys.platform == 'darwin':
        base = os.path.expanduser('~/Library/Application Support')
    else:
        base = os.environ.get('XDG_CONFIG_HOME') or os.path.expanduser('~/.config')
    return os.path.join(base, 'totm-builder', 'settings.json')


def load_settings() -> dict:
    try:
        with open(_config_path(), encoding='utf-8') as f:
            s = json.load(f)
        return s if isinstance(s, dict) else {}
    except (OSError, ValueError):
        return {}


def save_settings(s: dict):
    try:
        os.makedirs(os.path.dirname(_config_path()), exist_ok=True)
        with open(_config_path(), 'w', encoding='utf-8') as f:
            json.dump(s, f, indent=1)
    except OSError:
        pass


def _palette(t: dict):
    from PySide6.QtGui import QColor, QPalette
    p = QPalette()
    for role, key in ((QPalette.ColorRole.Window, 'bg'), (QPalette.ColorRole.Base, 'well'),
                      (QPalette.ColorRole.AlternateBase, 'well'), (QPalette.ColorRole.Button, 'bg'),
                      (QPalette.ColorRole.WindowText, 'ink'), (QPalette.ColorRole.Text, 'ink'),
                      (QPalette.ColorRole.ButtonText, 'ink'), (QPalette.ColorRole.ToolTipBase, 'bg'),
                      (QPalette.ColorRole.ToolTipText, 'ink'), (QPalette.ColorRole.Highlight, 'accent'),
                      (QPalette.ColorRole.Link, 'accent_ink'), (QPalette.ColorRole.LinkVisited, 'accent_ink')):
        p.setColor(role, QColor(t[key]))
    p.setColor(QPalette.ColorRole.HighlightedText, QColor('#ffffff'))
    return p


def apply_theme(app, dark: bool):
    t = DARK if dark else LIGHT
    app.setProperty('totm_tokens', t)
    app.setPalette(_palette(t))
    app.setStyleSheet(style(t))


# 12x12 pixel glyphs for the theme switch: it shows the theme a click switches to.
SUN = ('.....##.....',
       '.#...##...#.',
       '..#......#..',
       '....####....',
       '...######...',
       '##.######.##',
       '##.######.##',
       '...######...',
       '....####....',
       '..#......#..',
       '.#...##...#.',
       '.....##.....')
MOON = ('....####....',
        '..####......',
        '.####.......',
        '.###........',
        '####........',
        '####........',
        '####........',
        '####........',
        '.####......#',
        '.######..###',
        '..########..',
        '....####....')


def glyph_icon(rows, color: str):
    """Crisp square-pixel icon (drawn at 2x for HiDPI)."""
    from PySide6.QtGui import QColor, QIcon, QPainter, QPixmap
    from PySide6.QtCore import Qt
    pm = QPixmap(24, 24)
    pm.fill(Qt.GlobalColor.transparent)
    qp = QPainter(pm)
    for y, row in enumerate(rows):
        for x, c in enumerate(row):
            if c == '#':
                qp.fillRect(x * 2, y * 2, 2, 2, QColor(color))
    qp.end()
    pm.setDevicePixelRatio(2)
    return QIcon(pm)


def main() -> int:
    try:
        from PySide6.QtWidgets import QApplication
    except ImportError:
        return 2
    if sys.platform.startswith('linux') and not (os.environ.get('DISPLAY') or os.environ.get('WAYLAND_DISPLAY')):
        return 2
    app = QApplication.instance() or QApplication(sys.argv[:1])
    app.setApplicationName('Tomb of the Mask PSP builder')
    app.setDesktopFileName('totm-builder')  # Wayland: the window takes the .desktop icon and name
    app.setStyle('Fusion')
    w = make_window()
    w.show()
    return app.exec()


def make_window():
    from PySide6.QtCore import QObject, QRect, Qt, QThread, QUrl, Signal
    from PySide6.QtGui import QColor, QDesktopServices, QFont, QFontDatabase, QPainter, QPen
    from PySide6.QtWidgets import (QCheckBox, QFileDialog, QFrame, QGridLayout, QHBoxLayout, QLabel, QLineEdit,
                                   QMainWindow, QPlainTextEdit, QProgressBar, QPushButton, QScrollArea,
                                   QApplication, QButtonGroup, QStyle, QStyleOptionButton, QToolButton,
                                   QVBoxLayout, QWidget)

    class CheckBox(QCheckBox):
        """14 px square indicator with a drawn tick: crisp and identical on Linux and Windows."""
        def paintEvent(self, ev):
            opt = QStyleOptionButton()
            self.initStyleOption(opt)
            style = self.style()
            ind = style.subElementRect(QStyle.SubElement.SE_CheckBoxIndicator, opt, self)
            lbl = style.subElementRect(QStyle.SubElement.SE_CheckBoxContents, opt, self)
            t = QApplication.instance().property('totm_tokens') or DARK
            on = self.isEnabled()
            box = QRect(ind.x() + (ind.width() - 14) // 2, ind.y() + (ind.height() - 14) // 2, 14, 14)
            p = QPainter(self)
            if self.isChecked():
                fill = t['inv_bg'] if on else t['line_strong']
                p.fillRect(box, QColor(fill))
                p.setPen(QPen(QColor(fill), 1))
                p.drawRect(box.adjusted(0, 0, -1, -1))
                p.setRenderHint(QPainter.RenderHint.Antialiasing, True)
                p.setPen(QPen(QColor(t['inv_fg'] if on else t['bg']), 2))
                p.drawLine(box.x() + 3, box.y() + 7, box.x() + 6, box.y() + 10)
                p.drawLine(box.x() + 6, box.y() + 10, box.x() + 11, box.y() + 4)
                p.setRenderHint(QPainter.RenderHint.Antialiasing, False)
            else:
                p.fillRect(box, QColor(t['well']))
                p.setPen(QPen(QColor(t['line_strong'] if on else t['line']), 1))
                p.drawRect(box.adjusted(0, 0, -1, -1))
            p.setFont(self.font())
            p.setPen(QColor(t['ink'] if on else t['faint']))
            p.drawText(lbl, int(Qt.AlignmentFlag.AlignLeft | Qt.AlignmentFlag.AlignVCenter), self.text())
            p.end()

    class Worker(QObject):
        log = Signal(str)
        step = Signal(int, int, str)
        done = Signal(str)
        failed = Signal(str)

        def __init__(self, opts):
            super().__init__()
            self.opts = opts

        def run(self):
            try:
                self.done.emit(build(self.opts, self.log.emit, self.step.emit))
            except BuildError as e:
                self.failed.emit(str(e))
            except Exception:  # noqa: BLE001 (shown to the user in full)
                self.failed.emit(traceback.format_exc())

    class ArtWorker(QObject):
        done = Signal(object)          # ((apk, game), (ICON0, PIC1) PNG bytes or the error text)

        def __init__(self, apk, game):
            super().__init__()
            self.apk, self.game = apk, game

        def run(self):
            try:
                result = preview_art(self.apk, self.game)
            except BuildError as e:
                result = str(e)
            except Exception as e:  # noqa: BLE001 (a preview: the build reports it in full)
                result = f'{type(e).__name__}: {e}'
            self.done.emit(((self.apk, self.game), result))

    class Window(QMainWindow):
        def __init__(self):
            super().__init__()
            self.setWindowTitle('Tomb of the Mask · PSP builder')
            self.resize(780, 860)
            self.setMinimumSize(640, 560)
            self.result = None
            self.thread = None
            s = load_settings()
            self.f = {}
            root = QWidget(objectName='root')
            self.setCentralWidget(root)
            outer = QVBoxLayout(root)
            outer.setContentsMargins(0, 0, 0, 0)
            outer.setSpacing(0)

            head = QGridLayout()
            head.setContentsMargins(18, 16, 18, 12)
            head.setVerticalSpacing(2)
            head.setHorizontalSpacing(6)
            head.setColumnStretch(0, 1)
            head.addWidget(QLabel('Tomb of the Mask · PSP', objectName='title'), 0, 0)
            self.tag = self.hud('', 'tag', 10, 1.2)
            head.addWidget(self.tag, 0, 1, Qt.AlignmentFlag.AlignRight | Qt.AlignmentFlag.AlignVCenter)
            self.theme_btn = QPushButton(objectName='theme', clicked=self.toggle_theme)
            self.theme_btn.setFixedSize(26, 20)
            self.theme_btn.setCursor(Qt.CursorShape.PointingHandCursor)
            head.addWidget(self.theme_btn, 0, 2, Qt.AlignmentFlag.AlignVCenter)
            head.addWidget(QLabel(f'Builder {totm_builder.__version__}  ·  your own game files in, '
                                  'a PSP EBOOT.PBP out', objectName='subtitle'), 1, 0, 1, 3)
            self.dark = s.get('theme', 'dark') != 'light'
            self.set_theme()
            outer.addLayout(head)

            # one tab per game: each keeps its own package, title, folder, images and engine
            self.per = s.get('per_game') if isinstance(s.get('per_game'), dict) else {}
            if 'totm' not in self.per:     # settings from before the tabs belong to Tomb of the Mask
                self.per['totm'] = {k: s[k] for k in PER_GAME if isinstance(s.get(k), str)}
            self.game = s.get('game') if s.get('game') in GAMES else 'totm'
            # the games as separate outlined buttons, one checked (each border drawn whole)
            self.tabs = QButtonGroup(self, exclusive=True)
            tabs_row = QHBoxLayout()
            tabs_row.setContentsMargins(18, 0, 18, 12)
            tabs_row.setSpacing(8)
            for i, (game, caption) in enumerate(TABS):
                b = QPushButton(caption.upper(), objectName='gametab', checkable=True)
                b.setToolTip(detect.GAMES[game])
                b.setFont(self.mono(11, 1.6))
                b.setCursor(Qt.CursorShape.PointingHandCursor)
                self.tabs.addButton(b, i)
                tabs_row.addWidget(b)
            tabs_row.addStretch(1)
            outer.addLayout(tabs_row)

            scroll = QScrollArea(widgetResizable=True)
            scroll.setFrameShape(QFrame.Shape.NoFrame)
            scroll.setHorizontalScrollBarPolicy(Qt.ScrollBarPolicy.ScrollBarAlwaysOff)
            inner = QWidget()
            col = QVBoxLayout(inner)
            col.setContentsMargins(18, 0, 18, 12)
            col.setSpacing(12)
            scroll.setWidget(inner)
            outer.addWidget(scroll, 1)

            g = self.card(col, 'Game files')
            self.field(g, 0, 'Look in folder', 'dir', s.get('dir', os.getcwd()), browse='dir')
            find = QPushButton('Find files', clicked=self.scan)
            g.addWidget(find, 1, 1, Qt.AlignmentFlag.AlignLeft)
            self.field(g, 2, 'Android game', 'apk', '', browse='file',
                       types='Android package (*.apk *.xapk *.apkm)')
            self.apk_note = self.note(g, 3)

            g = self.card(col, 'Output')
            self.field(g, 0, 'Save to', 'out', s.get('out', os.path.expanduser('~')), browse='dir')
            self.field(g, 1, 'Title in the XMB', 'title', '')
            self.field(g, 2, 'Folder in PSP/GAME', 'folder', '')

            g = self.card(col, 'Icon and background')
            self.auto_art = CheckBox('Make them from the game logo (on black)')
            self.auto_art.setChecked(bool(s.get('auto_art', True)))
            g.addWidget(self.auto_art, 0, 1, 1, 2)
            self.field(g, 1, 'Icon (144×80)', 'icon', '', browse='file',
                       types='Image (*.png *.jpg *.jpeg *.bmp)', hint='default: the logo art above')
            self.field(g, 2, 'Background (480×272)', 'background', '', browse='file',
                       types='Image (*.png *.jpg *.jpeg *.bmp)', hint='default: the logo art above')
            g.addWidget(QLabel('Preview'), 3, 0, Qt.AlignmentFlag.AlignTop)
            pv = QHBoxLayout()
            pv.setSpacing(10)
            self.icon_view = QLabel(objectName='preview', alignment=Qt.AlignmentFlag.AlignCenter)
            self.icon_view.setFixedSize(ICON_SIZE[0] + 2, ICON_SIZE[1] + 2)
            self.pic_view = QLabel(objectName='preview', alignment=Qt.AlignmentFlag.AlignCenter)
            self.pic_view.setFixedSize(PIC_SIZE[0] // 2 + 2, PIC_SIZE[1] // 2 + 2)
            pv.addWidget(self.icon_view, 0, Qt.AlignmentFlag.AlignTop)
            pv.addWidget(self.pic_view, 0, Qt.AlignmentFlag.AlignTop)
            pv.addStretch(1)
            g.addLayout(pv, 3, 1, 1, 2)
            self.art_note = self.note(g, 4)
            self.art = {}             # (apk, game) -> (ICON0, PIC1) logo art, made in the background
            self.art_thread = None

            g = self.card(col, 'Optional')
            self.field(g, 0, 'Engine EBOOT.PBP', 'engine', '', browse='file',
                       types='EBOOT (*.PBP *.pbp)', hint='default: the bundled engine')
            self.data_file = CheckBox()
            self.data_file.setChecked(bool(s.get('data_file', False)))
            g.addWidget(self.data_file, 1, 1)
            self.fan_translations = CheckBox('Include fan translations (Color: Russian, Spanish...; Ukrainian)')
            self.fan_translations.setChecked(bool(s.get('fan_translations', False)))
            g.addWidget(self.fan_translations, 2, 1)

            col.addStretch(1)
            link = QLabel(f'<a href="{REPO}">{REPO}</a>', objectName='link', openExternalLinks=True)
            col.addWidget(link)

            foot = QFrame(objectName='footer')
            fl = QGridLayout(foot)
            fl.setContentsMargins(18, 10, 18, 14)
            fl.setVerticalSpacing(8)
            fl.setColumnStretch(0, 1)
            self.log_toggle = QToolButton(text='▸ DETAILS', checkable=True)
            self.log_toggle.setFont(self.mono(11, 1.6))
            self.log_toggle.toggled.connect(self.toggle_log)
            fl.addWidget(self.log_toggle, 0, 0, 1, 3, Qt.AlignmentFlag.AlignLeft)
            self.log = QPlainTextEdit(readOnly=True)
            self.log.setFont(self.mono(12))
            self.log.setFixedHeight(170)
            self.log.setVisible(False)
            fl.addWidget(self.log, 1, 0, 1, 3)
            self.status = QLabel('')
            self.status.setWordWrap(True)
            fl.addWidget(self.status, 2, 0)
            self.progress = QProgressBar(textVisible=False, maximum=6)
            self.progress.setFixedHeight(2)
            fl.addWidget(self.progress, 3, 0)
            self.open_btn = QPushButton('Open folder', clicked=self.open_output)
            self.open_btn.setVisible(False)
            fl.addWidget(self.open_btn, 2, 1, 2, 1)
            self.button = QPushButton('BUILD', objectName='primary', clicked=self.start)
            self.button.setCursor(Qt.CursorShape.PointingHandCursor)
            fl.addWidget(self.button, 2, 2, 2, 1)
            outer.addWidget(foot)

            self.f['apk'].textChanged.connect(self.check_files)
            for k in ('icon', 'background'):
                self.f[k].textChanged.connect(self.update_preview)
            self.auto_art.toggled.connect(self.update_preview)
            self.tabs.button([g for g, _ in TABS].index(self.game)).setChecked(True)
            self.tabs.idClicked.connect(self.switch_game)
            self.load_game()

        # ---- layout helpers
        def mono(self, size, spacing=0.0):
            f = QFontDatabase.systemFont(QFontDatabase.SystemFont.FixedFont)
            f.setPixelSize(size)
            if spacing:
                f.setLetterSpacing(QFont.SpacingType.AbsoluteSpacing, spacing)
            return f

        def hud(self, text, name='hud', size=11, spacing=1.6):
            """Monospace upper-case caption; `tag` is the outlined status mark in the header."""
            label = QLabel(text.upper(), objectName=name)
            label.setFont(self.mono(size, spacing))
            return label

        def card(self, col, title):
            card = QFrame(objectName='card')
            v = QVBoxLayout(card)
            v.setContentsMargins(14, 12, 14, 14)
            v.setSpacing(10)
            v.addWidget(self.hud(title))
            g = QGridLayout()
            g.setHorizontalSpacing(10)
            g.setVerticalSpacing(6)
            g.setColumnStretch(1, 1)
            g.setColumnMinimumWidth(0, 150)
            v.addLayout(g)
            col.addWidget(card)
            return g

        def field(self, g, r, label, key, value, browse=None, types='', hint=''):
            g.addWidget(QLabel(label), r, 0)
            e = QLineEdit(value, placeholderText=hint)
            self.f[key] = e
            g.addWidget(e, r, 1)
            if browse:
                b = QPushButton('Browse')
                b.setCursor(Qt.CursorShape.PointingHandCursor)
                b.clicked.connect(lambda: self.pick(key, browse, types))
                g.addWidget(b, r, 2)

        def note(self, g, r):
            n = QLabel('', objectName='hint')
            g.addWidget(n, r, 1, 1, 2)
            return n

        # ---- the game tabs
        def store_game(self):
            self.per[self.game] = {k: self.f[k].text() for k in PER_GAME}

        def load_game(self):
            game, v = GAMES[self.game], self.per.get(self.game, {})
            defaults = {'title': game.title, 'folder': game.folder}
            for k in PER_GAME:
                self.f[k].blockSignals(k == 'apk')
                self.f[k].setText(v.get(k) or defaults.get(k, ''))
                self.f[k].blockSignals(False)
            name = detect.GAMES[self.game]
            self.f['apk'].setPlaceholderText(f'{name} .apk, .xapk or .apkm')
            self.data_file.setText(f'Also write {game.data_file} (for emulator tests)')
            self.setWindowTitle(f'{name} · PSP builder')
            if not self.f['apk'].text():
                self.scan(quiet=True)
            self.check_files()

        def switch_game(self, i):
            if TABS[i][0] == self.game:
                return
            self.store_game()
            self.game = TABS[i][0]
            self.result = None
            self.open_btn.setVisible(False)
            self.progress.setValue(0)
            self.load_game()

        # ---- actions
        def pick(self, key, kind, types):
            cur = self.f[key].text() or self.f['dir'].text()
            if kind == 'dir':
                path = QFileDialog.getExistingDirectory(self, 'Choose a folder', cur)
            else:
                start = os.path.dirname(cur) if os.path.isfile(cur) else cur
                path, _ = QFileDialog.getOpenFileName(self, 'Choose a file', start, f'{types};;All files (*)')
            if path:
                self.f[key].setText(path)
                if key == 'dir':
                    self.scan()

        def scan(self, quiet=False):
            found = detect.scan(self.f['dir'].text())
            best = detect.best(found, 'apk', self.game)
            hit = best is not None
            if hit:
                self.f['apk'].setText(best.path)
            if not quiet:
                self.set_status('Found the game files.' if hit else 'No usable game files in that folder.',
                                'good' if hit else 'bad')

        def check_files(self):
            path = self.f['apk'].text().strip()
            found = detect.identify(path) if path else None
            if not path:
                text, color, ready = 'not chosen', 'muted', False
            elif found is None or found.kind != 'apk':
                text, color, ready = '✘  not an Android package', 'bad', False
            elif found.ok and found.game != self.game:
                other = [c for g, c in TABS if g == found.game][0].upper()
                text, color, ready = f'✘  {found.note}: build it in the {other} tab', 'bad', False
            else:
                text, color, ready = ('✔  ' if found.ok else '✘  ') + found.note, 'good' if found.ok else 'bad', found.ok
            self.apk_note.setText(text)
            self.paint(self.apk_note, color)
            if self.thread is None:
                self.button.setEnabled(ready)
                self.set_status('Ready to build.' if ready else 'Choose the Android game.',
                                'good' if ready else 'muted')
                self.set_tag('ready' if ready else 'no game', 'good' if ready else 'muted')
            self.update_preview()

        def set_tabs_enabled(self, on):
            for b in self.tabs.buttons():
                b.setEnabled(on)

        # ---- the icon / background preview
        def update_preview(self):
            """shows ICON0 and PIC1 as the build will pack them: the user's images, else the logo
            art (made from the package in a thread, once per package), else nothing"""
            apk = self.f['apk'].text().strip()
            found = detect.identify(apk) if apk else None
            ok = bool(found and found.ok and found.game == self.game)
            key = (apk, self.game)
            auto = self.auto_art.isChecked()
            art = self.art.get(key) if auto else None
            note = ''
            if auto and ok and self.art.get(key) is None:
                note = 'making the logo art from the game…'
                self.make_art(key)
            elif auto and isinstance(art, str):
                note, art = 'logo art: ' + art, None
            elif auto and not ok:
                note = 'the logo art needs the Android game'
            for k, view, size, i in (('icon', self.icon_view, ICON_SIZE, 0),
                                     ('background', self.pic_view, PIC_SIZE, 1)):
                path = self.f[k].text().strip()
                data = None
                if path:
                    try:
                        data = fit_image(path, size)
                    except BuildError:
                        note = f'cannot read {os.path.basename(path)}'
                elif isinstance(art, tuple):
                    data = art[i]
                self.show_png(view, data, size)
            self.art_note.setText(note)
            self.paint(self.art_note, 'bad' if note.startswith(('logo art:', 'cannot')) else 'muted')

        def show_png(self, view, data, size):
            from PySide6.QtGui import QPixmap
            pm = QPixmap()
            if not data or not pm.loadFromData(data):
                view.clear()
                view.setText('none')
                return
            w, h = view.width() - 2, view.height() - 2
            view.setPixmap(pm.scaled(w, h, Qt.AspectRatioMode.KeepAspectRatio,
                                     Qt.TransformationMode.SmoothTransformation))

        def make_art(self, key):
            if self.art_thread is not None:
                return                # one at a time; the finished one asks again
            thread = QThread(self)
            worker = ArtWorker(*key)
            worker.moveToThread(thread)
            thread.started.connect(worker.run)
            worker.done.connect(self.art_done)
            self.art_thread, self.art_worker = thread, worker
            thread.start()

        def art_done(self, payload):
            key, result = payload
            self.art_thread.quit()
            self.art_thread.wait()
            self.art_thread = self.art_worker = None
            self.art[key] = result
            self.update_preview()

        @staticmethod
        def paint(label, role):
            """Colour a label by status role; the stylesheet maps roles to the current theme."""
            label.setProperty('role', role)
            label.style().unpolish(label)
            label.style().polish(label)

        def set_status(self, text, role='muted'):
            self.status.setText(text)
            self.paint(self.status, role)

        def set_tag(self, text, role):
            self.tag.setText(text.upper())
            self.paint(self.tag, role)

        def toggle_log(self, on):
            self.log.setVisible(on)
            self.log_toggle.setText(('▾' if on else '▸') + ' DETAILS')

        def settings(self):
            self.store_game()
            s = {k: e.text() for k, e in self.f.items() if k not in PER_GAME}
            s['game'] = self.game
            s['per_game'] = self.per
            s['data_file'] = self.data_file.isChecked()
            s['fan_translations'] = self.fan_translations.isChecked()
            s['auto_art'] = self.auto_art.isChecked()
            s['theme'] = 'dark' if self.dark else 'light'
            return s

        def set_theme(self):
            apply_theme(QApplication.instance(), self.dark)
            t = DARK if self.dark else LIGHT
            self.theme_btn.setIcon(glyph_icon(SUN if self.dark else MOON, t['ink']))
            self.theme_btn.setToolTip('Light theme' if self.dark else 'Dark theme')

        def toggle_theme(self):
            self.dark = not self.dark
            self.set_theme()
            save_settings(self.settings())

        def start(self):
            s = self.settings()
            save_settings(s)
            g = s['per_game'][self.game]
            opts = Options(apk=g['apk'].strip(), out=s['out'].strip() or '.',
                           title=g['title'], folder=g['folder'].strip(), icon=g['icon'].strip() or None,
                           background=g['background'].strip() or None, engine=g['engine'].strip() or None,
                           data_file=s['data_file'], auto_art=s['auto_art'], game=self.game,
                           fan_translations=s['fan_translations'])
            self.log.clear()
            self.progress.setValue(0)
            self.open_btn.setVisible(False)
            self.button.setEnabled(False)
            self.set_tabs_enabled(False)
            self.button.setText('BUILDING…')
            self.set_status('Starting…', 'warn')
            self.set_tag('building', 'warn')
            self.thread = QThread(self)
            self.worker = Worker(opts)
            self.worker.moveToThread(self.thread)
            self.thread.started.connect(self.worker.run)
            self.worker.log.connect(self.log.appendPlainText)
            self.worker.step.connect(self.on_step)
            self.worker.done.connect(self.on_done)
            self.worker.failed.connect(self.on_failed)
            self.thread.start()

        def finish(self):
            self.thread.quit()
            self.thread.wait()
            self.thread = None
            self.set_tabs_enabled(True)
            self.button.setText('BUILD')
            self.check_files()

        def on_step(self, n, total, what):
            self.progress.setMaximum(total)
            self.progress.setValue(n)
            self.set_status(f'{n}/{total}  {what}', 'warn')
            self.set_tag(f'building {n}/{total}', 'warn')

        def on_done(self, path):
            self.finish()
            self.result = os.path.dirname(path)
            self.progress.setValue(self.progress.maximum())
            self.set_status(f'Done. Copy the folder "{os.path.basename(self.result)}" to PSP/GAME/ '
                            'on the memory stick.', 'good')
            self.set_tag('done', 'good')
            self.open_btn.setVisible(True)

        def on_failed(self, message):
            self.finish()
            self.progress.setValue(0)
            self.set_status('Build failed: ' + message.strip().splitlines()[-1], 'bad')
            self.set_tag('failed', 'bad')
            self.log.appendPlainText(message)
            self.log_toggle.setChecked(True)

        def open_output(self):
            if self.result:
                QDesktopServices.openUrl(QUrl.fromLocalFile(self.result))

        def closeEvent(self, ev):  # noqa: N802 (Qt's name)
            if self.thread is not None:
                ev.ignore()
                return
            if self.art_thread is not None:   # a preview being made: let it end
                self.art_thread.quit()
                self.art_thread.wait()
            save_settings(self.settings())
            ev.accept()

    return Window()
