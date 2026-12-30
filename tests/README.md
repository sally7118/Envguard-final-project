# tests/ – unit test

`test_alert.c` checks the temperature alarm logic in `src/alert.c` without any hardware:
the alarm turns on only after the configured number of samples at or above the threshold,
turns off only at or below threshold - hysteresis, and does not toggle around the threshold.

```
make test        # builds tests/test_alert and runs it; exit code 0 = all checks passed
```

The system tests on the real Pi (12 acceptance tests: boot time, sampling period, hysteresis, flame response,
mute, sensor error, log latency, no log loss, log size, CPU/memory, GPIO currents) are described with their
results in the project guide.
