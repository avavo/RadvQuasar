"""Temporary trace files that can be reopened on Windows and POSIX."""
from contextlib import contextmanager
from pathlib import Path
from tempfile import TemporaryDirectory

@contextmanager
def trace_temp(*args, **kwargs):
    with TemporaryDirectory() as directory:
        with (Path(directory) / "trace.txt").open(*args, **kwargs) as stream:
            yield stream
