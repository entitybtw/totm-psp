import sys

from . import devtools

if len(sys.argv) > 1 and sys.argv[1] in devtools.TOOLS:   # no CLI dependencies
    sys.exit(devtools.run(sys.argv[1], sys.argv[2:]))

from . import cli

sys.exit(cli.main())
