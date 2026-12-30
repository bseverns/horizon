"""Expand the lossless original-DSP fixture in the build tree, then compare."""
import gzip
from pathlib import Path
import subprocess
import sys

executable, fixture, expanded = sys.argv[1:]
Path(expanded).write_bytes(gzip.decompress(Path(fixture).read_bytes()))
raise SystemExit(subprocess.call([executable]))
