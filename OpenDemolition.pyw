"""OpenDemolition first-run setup and player shortcut."""

import sys
from pathlib import Path

if __name__ == "__main__":
    sys.dont_write_bytecode = True
    sys.path.insert(0, str(Path(__file__).resolve().parent / "tools"))
    from swd_setup import main

    main()
