# RS-232 UART Simulation Mocks

## What is this?

This repo builds two minimal C mock binaries:

- **`uart_mock_dce`** – simulates the **DCE** (modem) side
- **`uart_mock_dte`** – simulates the **DTE** (terminal/host) side

The mocks talk over **UNIX domain sockets** and expose a tiny “register file” via **mmap’d files** in `/tmp` so Python tests can poke bits (DTR/DSR/RTS/CTS/DCD) and place/read bytes (THR/RBR).

Python tests use a helper (`UARTSim`) to drive handshakes and read/write data to validate the link.

> Typical loop: bring up DCE → bring up DTE → assert control lines → send a byte → check it arrives on the other end → teardown.

## Repo layout

```
c/
  inc/                # C headers (ringbuffer, uart_socket, common UART defs)
  src/                # C sources for mocks & helpers
CMakeLists.txt        # builds uart_mock_dce and uart_mock_dte
tests/
  uart_sim.py         # Python-side UART shim over mmap
  conftest.py         # pytest fixtures to launch mocks and provide UARTSim
  test_*.py           # DCE, DTE and end-to-end tests
pyproject.toml        # pytest logging config
.vscode/              # editor hints
```

## Quick start

### Prereqs

- Linux with **CMake ≥ 3.22** and **GCC/Clang**  
- **Python 3.10+** with `pytest`

### Build the C mocks

```bash
mkdir -p build
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j
# binaries end up in build/bin: uart_mock_dce, uart_mock_dte
```

Nice-to-have flags are already set for debug-ability (`-g -O0 -fno-omit-frame-pointer`).  
You can also enable AddressSanitizer:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DENABLE_ASAN=ON
cmake --build build -j
```

### Run tests

```bash
python -m venv .venv && source .venv/bin/activate
pip install -U pytest
pytest -q
```

The pytest fixtures in `tests/conftest.py` **start DCE first, then DTE**, wire them together via `/tmp/uart_*` files/sockets, and hand you ready-to-use `UARTSim` instances.

## How the simulation works (high level)

```mermaid
flowchart LR
    subgraph C_Mocks[ C mocks ]
      DCE[uart_mock_dce] <-->|unix socket| DTE[uart_mock_dte]
    end
    subgraph ControlData[ Shared state ]
      MMAP_DCE[/ /tmp/uart_dce_mem /]
      MMAP_DTE[/ /tmp/uart_dte_mem /]
    end
    Tests[[pytest + UARTSim]] -->|mmap read/write regs| MMAP_DCE
    Tests -->|mmap read/write regs| MMAP_DTE
    DCE <--> MMAP_DCE
    DTE <--> MMAP_DTE
```

- **UNIX sockets** carry “wire” bytes between DCE and DTE processes.
- **Memory-mapped files** expose small registers so Python can set/observe control lines and data registers without ptrace.

## Key Python API (`UARTSim`)

Defined in `tests/uart_sim.py`. Important methods:

- `set_dtr(bool=True)`, `get_dsr()`
- `set_rts(bool=True)`, `get_cts()`
- `set_dcd(bool=True)`, `get_dcd()`
- `get_dtr()`, `get_rts()`
- `send(byte_or_int)` → write to THR
- `receive()` → read from RBR
- `wait_for_signal(getter, expected=True, timeout=...)`
- `_dump_registers()` for debugging

These drive typical RS‑232 handshakes and blocking waits used by the tests.

## C helpers of interest

- `int connect_to_unix_socket(const char* path);`
- `int create_unix_server_socket(const char* path);`
- `int accept_unix_socket(int server_fd);`

Located in `c/inc/uart_socket.h` and `c/src/uart_socket.c`.

There’s also a small `ringbuffer` used internally by the mocks for TX/RX staging.

## Running by hand (optional)

In one shell:

```bash
./build/bin/uart_mock_dce
```

In another:

```bash
./build/bin/uart_mock_dte
```

Then use a quick Python REPL and `UARTSim` to flip lines and send a byte. The tests already demonstrate canonical flows in `test_uart_dce.py`, `test_uart_dte.py`, and `test_sim.py`.

## Troubleshooting

- **`/tmp/uart_*` conflicts**: stale files can block startup. Remove `/tmp/uart_dce_mem`, `/tmp/uart_dte_mem`, and any corresponding socket paths before re-running.
- **Permission errors**: ensure the repo is on a local filesystem that supports UNIX domain sockets and `mmap` (avoid weird containers or network FS unless configured).
- **ASAN trips immediately**: rebuild clean (`rm -rf build/ && cmake …`) and run single tests to isolate.
- **Order matters**: DCE must start before DTE; the fixtures already do that for you.
- You can turn off clean up in the fixtures if you want to see the last state of the mmap files
- Observe mmap files like so: ```watch -n 0.2 xxd /tmp/uart_d[c|t]e_mem```

## Contributing

See `CONTRIBUTING.md` in this docs set for coding style, testing, and commit guidance.

---

> Tip: if you want to integrate this into CI, run `cmake --build build --target all && pytest -q` in a Linux job.

