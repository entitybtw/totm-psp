"""The window: a tab per game (Tomb of the Mask, Color); pick (or let it find) the game file, press Build.
The Qt widgets live in gui_window.py, imported only when the window is opened, so the
command line works without Qt installed."""
from __future__ import annotations

import json
import os
import sys

REPO = 'https://github.com/entitybtw/totm-psp'
TABS = (('totm', 'totm'), ('color', 'totm-color'))         # (game, tab caption)
PER_GAME = ('apk', 'title', 'folder', 'icon', 'background', 'engine')  # fields each tab keeps
# What the fan-translations check box adds per tab: TotM already ships its ten
# languages and only gets Ukrainian; Color ships English only, so the check box
# adds every other language (the TotM ones plus Ukrainian).
COLOR_FAN_LANGS = ('German', 'Spanish', 'French', 'Italian', 'Portuguese', 'Russian',
                   'Japanese', 'Korean', 'Chinese', 'Ukrainian')
FAN_LABELS = {
    'totm': 'Include fan translations (Ukrainian)',
    'color': 'Include fan translations (' + ', '.join(COLOR_FAN_LANGS) + ')',
}
FAN_TIPS = {
    'totm': "Adds the project's Ukrainian translation to the game's ten languages",
    'color': "Adds every language (German, Spanish, French, Italian, Portuguese, Russian, "
             "Japanese, Korean, Chinese) plus Ukrainian; switch them in the Color settings",
}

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
    """the main window (imports Qt and gui_window lazily)"""
    from . import gui_window
    return gui_window.make_window()
