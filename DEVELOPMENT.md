# Development Guide

## Toolchain

- **C**: CMake ≥ 3.22, GCC/Clang, optional AddressSanitizer
- **Python**: pytest

## Build

```bash
mkdir -p build
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug [-DENABLE_ASAN=ON]
cmake --build build -j
```

## Test

```bash
pytest -q
```

Useful options:

- `-k name` to filter tests
- `-vv` for verbosity
- `-s` to see prints/logs
- `--log-cli-level=DEBUG` to surface logs (also see `pyproject.toml` for defaults)

## Code style

- C: keep functions small and defensive. Enable warnings (`-Wall -Wextra`) if you extend CMake.
- Python: black/ruff are recommended; tests should be clear and side-effect free.

## Debugging tips

- Use `_dump_registers()` from `UARTSim` to snapshot control/data registers during tests.
- Run mocks under `gdb` when a test hangs; look for blocking socket calls.
- Toggle ASAN with `-DENABLE_ASAN=ON` to catch OOB/memory lifetime bugs early.

