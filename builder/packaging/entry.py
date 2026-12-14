"""PyInstaller entry point of the packaged builder."""
import sys

from totm_builder import cli

if __name__ == '__main__':
    sys.exit(cli.main())
