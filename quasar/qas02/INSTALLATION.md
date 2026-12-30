# QAS-02 Installation and operation

Requires Python 3.10+; standard library only. No third-party Python package is needed.

Run tests: `PYTHONPATH=quasar python3 -m unittest discover -s quasar/qas02/tests -v`.
Inspect SPIR-V: `PYTHONPATH=quasar python3 -m qas02.cli inspect path/to/module.spv`.
Inspect a textual NIR dump: `PYTHONPATH=quasar python3 -m qas02.cli inspect-nir path/to/dump.txt`.

For thermal-aware scheduling, pass the dictionary returned by `qas01.telemetry.snapshot()` to `CompilationScheduler.take(snapshot)`. The scheduler only gates work admission; the caller remains responsible for executing and completing tasks.

The cache contains compiled artifacts and should be treated as disposable. Driver/compiler identity must be supplied consistently. Delete the cache directory to invalidate all entries. Cache data is integrity-checked but is not authenticated against a malicious local writer.
