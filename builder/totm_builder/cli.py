"""Command line.

    totm-builder                     the window (or this help without a display)
    totm-builder build [options]     build; finds the game files in --dir if not given
    totm-builder scan [DIR]          list the game files found in DIR
    totm-builder <tool> [ARGS]       developer tools (see devtools.TOOLS); no ARGS prints the tool's usage
"""
from __future__ import annotations

import argparse
import os
import sys
import time

from rich.console import Console
from rich.panel import Panel
from rich.progress import BarColumn, Progress, SpinnerColumn, TextColumn, TimeElapsedColumn
from rich.prompt import IntPrompt, Prompt
from rich.table import Table
from rich.text import Text

from . import detect
from . import devtools
import totm_builder
from .banner import BANNER
from .build import GAMES, BuildError, Options, build, check_inputs

YELLOW = '#fff600'
PURPLE = '#d700ff'
REPO = 'https://github.com/entitybtw/totm-psp'
EXTS = '.apk / .xapk / .apkm'

# bound to the real streams: build() redirects sys.stdout to its log while it
# runs, and the step lines and the bar must not go there
console = Console(file=sys.stdout, highlight=False)
err = Console(file=sys.stderr, highlight=False)


def show_banner():
    if console.width >= 80:
        console.print(Text(BANNER, style=f'bold {YELLOW}'))
    else:
        console.print(Text('TOMB OF THE MASK', style=f'bold {YELLOW}'))
    console.print(Text.assemble(('  PSP builder ', f'bold {PURPLE}'), (totm_builder.__version__, 'bold'),
                                ('  ·  your own game files in, a PSP EBOOT.PBP out', 'dim')))
    console.print()


def scan_table(found, numbered=False) -> Table:
    t = Table(box=None, pad_edge=False, show_header=True, header_style='bold')
    if numbered:
        t.add_column('#', justify='right', style=f'bold {YELLOW}')
    t.add_column('')
    t.add_column('file')
    t.add_column('what it is')
    n = 0
    for f in found:
        row = ['[green]✔[/]' if f.ok else '[red]✘[/]', os.path.basename(f.path),
               f.note if f.ok else f'[dim]{f.note}[/]']
        if numbered:
            n += f.ok
            row.insert(0, str(n) if f.ok else '')
        t.add_row(*row)
    return t


def ask_path() -> detect.Found | None:
    """asks for the APK until a usable one is given; empty input gives up"""
    console.print(f'[bold]Drag the game file ({EXTS}) here[/] or type its path; Enter to cancel.')
    while True:
        path = Prompt.ask(f'[{YELLOW}]APK[/]', default='', show_default=False, console=console).strip()
        if not path:
            return None
        path = os.path.expanduser(path.strip('\'"'))
        f = detect.identify(path)
        if f and f.ok:
            return f
        console.print(f'[red]✘[/] {f.note if f else "not an Android package (" + EXTS + ")"}: [dim]{path}[/]')


def pick_apk(folder: str, interactive: bool, game: str | None = None) -> str | None:
    """the APK from the folder: the only usable one, the user's choice among
    several, or (in a terminal) a path typed or dropped in; `game` keeps only
    that game's packages (None: any, Tomb of the Mask first)"""
    found = [f for f in detect.scan(folder) if game is None or f.game == game]
    usable = [f for f in found if f.ok]
    best = detect.best(found, 'apk', game or 'totm') or detect.best(found, 'apk', 'color')
    if len(usable) == 1 or (usable and not interactive):
        return best.path
    if usable:
        console.print(f'Several game files in [bold]{os.path.abspath(folder)}[/]:')
        console.print(scan_table(found, numbered=True))
        n = IntPrompt.ask(f'[{YELLOW}]Build which[/]', choices=[str(i + 1) for i in range(len(usable))],
                          default=usable.index(best) + 1, console=console)
        console.print()
        return usable[n - 1].path
    if found:
        console.print(f'No usable game file in [bold]{os.path.abspath(folder)}[/]:')
        console.print(scan_table(found))
        console.print()
    if not interactive:
        return None
    if not found:
        console.print(f'No game file ({EXTS}) in [bold]{os.path.abspath(folder)}[/].')
    f = ask_path()
    console.print()
    return f.path if f else None


def parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(
        prog='totm-builder',
        description='Build Tomb of the Mask for the PSP from your own copies of the game.',
        epilog=f'Without a command the window opens. Help and downloads: {REPO}')
    p.add_argument('--version', action='version', version=f'totm-builder {totm_builder.__version__}')
    sub = p.add_subparsers(dest='cmd', metavar='command')
    b = sub.add_parser('build', help='build the EBOOT.PBP',
                       description='Build the EBOOT.PBP. Files not given are looked for in --dir; '
                                   'in a terminal it asks when there is a choice to make.')
    b.add_argument('--dir', default='.', help='where to look for the game files (default: here)')
    b.add_argument('--apk', help=f'Tomb of the Mask or Tomb of the Mask: Color for Android ({EXTS})')
    b.add_argument('--game', choices=list(GAMES),
                   help='which game to build: totm or color (default: the one the package is)')
    b.add_argument('-o', '--out', default='.', help='output folder (default: here)')
    b.add_argument('--title', help='title in the XMB (default: ' +
                   ', '.join(f'{g.title!r} for {k}' for k, g in GAMES.items()) + ')')
    b.add_argument('--folder', help='folder in PSP/GAME (default: ' +
                   ', '.join(f'{g.folder} for {k}' for k, g in GAMES.items()) + ')')
    b.add_argument('--icon', metavar='IMAGE', help='ICON0 image, fit to 144x80 (default: the game logo on black)')
    b.add_argument('--background', metavar='IMAGE',
                   help='PIC1 image, fit to 480x272 (default: the game logo on a black screen)')
    b.add_argument('--no-auto-art', dest='auto_art', action='store_false',
                   help='no icon / background from the game logo: only the images given')
    b.add_argument('--engine', metavar='EBOOT', help='engine EBOOT.PBP (default: the bundled one)')
    b.add_argument('--data-file', action='store_true', help='also write TOTM.DAT / COLOR.DAT (emulator tests)')
    b.add_argument('--fan-translations', action='store_true',
                   help='include the fan translations (Tomb of the Mask: Ukrainian; Color: German, Spanish, '
                        'French, Italian, Portuguese, Russian, Japanese, Korean, Chinese, Ukrainian)')
    b.add_argument('-v', '--verbose', action='store_true', help='show every step of the extraction')
    b.add_argument('-q', '--quiet', action='store_true', help='print only errors and the result path')
    b.add_argument('--no-input', action='store_true', help='never ask; fail when the APK is not found')
    s = sub.add_parser('scan', help='list the game files in a folder')
    s.add_argument('dir', nargs='?', default='.')
    sub.add_parser('gui', help='open the window')
    for name, (_, text) in devtools.TOOLS.items():
        sub.add_parser(name, help=f'(dev) {text}', add_help=False)
    return p


def cmd_scan(a) -> int:
    show_banner()
    found = detect.scan(a.dir)
    if not found:
        console.print(f'No {EXTS} files in [bold]{os.path.abspath(a.dir)}[/].')
        return 1
    console.print(scan_table(found))
    ready = [k for k in GAMES if detect.best(found, 'apk', k)]
    console.print()
    for k in ready:
        console.print(f'[green]Ready to build {detect.GAMES[k]}:[/] totm-builder build --game {k} --dir "{a.dir}"')
    if not ready:
        console.print('[yellow]Missing:[/] a supported Android game (' + ', '.join(
            f'{detect.GAMES[k]} {v}' for k, v in sorted(detect.SUPPORTED.values())) + ')')
    return 0 if ready else 1


class Steps:
    """the build's progress: a live bar for the running step and a ✔ line with
    its time for each finished one; extraction lines above it with -v"""

    def __init__(self, verbose: bool):
        self.verbose = verbose
        # the build captures the modules' prints itself (build._Log): the bar
        # must not redirect them a second time, or they land inside the bar
        self.prog = Progress(SpinnerColumn(style=YELLOW), TextColumn('[bold]{task.description}'),
                             BarColumn(complete_style=YELLOW, finished_style='green'),
                             TextColumn('{task.completed}/{task.total}'), TimeElapsedColumn(),
                             console=console, transient=True, redirect_stdout=False, redirect_stderr=False)
        self.task = self.prog.add_task('starting', total=6)
        self.cur = None                       # (n, total, what, start time)

    def __enter__(self):
        self.prog.start()
        return self

    def __exit__(self, *exc):
        self.prog.stop()

    def finish_current(self):
        if self.cur:
            n, total, what, t = self.cur
            self.prog.console.print(Text.assemble(('  ✔ ', 'bold green'), (f'{n}/{total - 1}  ', 'dim'), what,
                                                  (f'  {time.monotonic() - t:.1f} s', 'dim')))
            self.cur = None

    def log(self, line: str):
        if self.verbose:
            self.prog.console.print(Text('    │ ' + line, style='dim'))

    def step(self, n: int, total: int, what: str):
        self.finish_current()
        if n < total:                         # the last step is "done": nothing to run
            self.cur = (n, total, what, time.monotonic())
        self.prog.update(self.task, completed=n - 1 if n < total else n, total=total, description=what)

    def failed(self):
        if self.cur:
            n, total, what, _ = self.cur
            self.prog.console.print(Text.assemble(('  ✘ ', 'bold red'), (f'{n}/{total - 1}  ', 'dim'), what))
            self.cur = None


def done_panel(path: str, folder: str, seconds: float) -> Panel:
    size = os.path.getsize(path) / 1048576
    info = Text.assemble(('EBOOT.PBP', 'bold'), f'  {size:.1f} MiB  ·  {seconds:.0f} s\n', (path, YELLOW),
                         '\n\nCopy the folder ', (f'"{folder}"', 'bold'), ' to ', ('PSP/GAME/', 'bold'),
                         ' on the memory stick,\nthen start it from ', ('Game › Memory Stick', 'bold'), '.')
    return Panel(info, title='[bold green]done', border_style='green', title_align='left', padding=(1, 2))


def cmd_build(a) -> int:
    if not a.quiet:
        show_banner()
    interactive = not (a.quiet or a.no_input) and sys.stdin.isatty() and console.is_terminal
    apk = a.apk or pick_apk(a.dir, interactive, a.game)
    if not apk:
        err.print(f'[red bold]error:[/] the Android game ({EXTS}) was not found in '
                  f'{os.path.abspath(a.dir)}; give it with --apk.')
        err.print('[dim]See which files are where: totm-builder scan <folder>[/]')
        return 2
    opts = Options(apk=apk, out=a.out, title=a.title, folder=a.folder, icon=a.icon,
                   background=a.background, auto_art=a.auto_art, engine=a.engine, data_file=a.data_file,
                   game=a.game, fan_translations=a.fan_translations)
    if a.quiet:
        try:
            path = build(opts, lambda line: None)
        except BuildError as e:
            err.print(f'error: {e}')
            return 1
        print(path)
        return 0
    try:
        check_inputs(opts)          # fills in the game, title and folder
    except BuildError as e:
        err.print(Panel(str(e), title='[bold]build failed', border_style='red', title_align='left'))
        return 1
    info = Table.grid(padding=(0, 2))
    info.add_column(style='bold')
    info.add_column(overflow='fold')
    for k, v in (('Game', detect.GAMES[opts.game]), ('Android game', apk), ('Title', opts.title),
                 ('Output', os.path.join(os.path.abspath(opts.out), opts.folder, 'EBOOT.PBP'))):
        info.add_row(k, v)
    console.print(Panel(info, border_style=PURPLE, title='build', title_align='left'))
    t0 = time.monotonic()
    with Steps(a.verbose) as steps:
        try:
            path = build(opts, steps.log, steps.step)
        except BuildError as e:
            steps.failed()
            steps.prog.stop()
            err.print(Panel(str(e), title='[bold]build failed', border_style='red', title_align='left'))
            return 1
        except Exception:  # noqa: BLE001 (a bug: shown in full for the report)
            steps.failed()
            steps.prog.stop()
            err.print_exception()
            err.print(f'[red bold]internal error[/]: please report it at {REPO}/issues')
            return 3
    console.print()
    console.print(done_panel(path, opts.folder, time.monotonic() - t0))
    return 0


def main(argv=None) -> int:
    argv = sys.argv[1:] if argv is None else argv
    if argv and argv[0] in devtools.TOOLS:     # the tools parse their own arguments
        return devtools.run(argv[0], argv[1:])
    p = parser()
    a = p.parse_args(argv)
    if a.cmd == 'scan':
        return cmd_scan(a)
    if a.cmd == 'build':
        return cmd_build(a)
    from . import gui
    rc = gui.main()
    if rc == 2 and a.cmd is None:          # no display: the command line it is
        show_banner()
        p.print_help()
    return rc


if __name__ == '__main__':
    sys.exit(main())
