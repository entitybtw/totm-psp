"""PyInstaller entry point of the packaged builder."""
import sys

import totm_builder  # noqa: F401  (puts the package modules on the path)
import cli

if __name__ == '__main__':
    sys.exit(cli.main())
