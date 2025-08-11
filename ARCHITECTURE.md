# Architecture & Internals

This project models a minimal RS‑232 link at the “UART-ish” register level and at the wire level via UNIX sockets.

## Components

- **uart_mock_dce**: modem-side process. Listens/accepts on a UNIX socket, mirrors basic control-line semantics:
  - `CTS` follows peer `RTS`
  - `DSR` follows peer `DTR`
  - `DCD` can be asserted to indicate carrier
- **uart_mock_dte**: host-side process. Connects to the DCE, drives `RTS`/`DTR`, and reads/writes bytes.

Both processes memory-map a small struct in `/tmp/uart_*_mem` that includes (names inferred from code):

- Control bits: `DTR`, `RTS`, `CTS`, `DSR`, `DCD`
- Data regs: `THR` (TX holding), `RBR` (RX buffer)
- Interrupt & status regs (stubs for the tests)

## Data flow

1. Python test writes a byte `send(0x41)` to DTE `THR` via `UARTSim`.
2. DTE mock reads `THR`, pushes byte into its TX path and over the UNIX socket.
3. DCE mock receives the byte and places it into its `RBR` memory view.
4. Python test on the DCE side `receive()` fetches the byte and asserts it equals what was sent.

Control lines follow similar mirrored logic: when DTE sets `RTS`, DCE eventually sets `CTS`, etc. Tests use `wait_for_signal` polling with timeouts to assert eventual conditions.

## Error handling

- Socket connect retries with backoff while DCE starts up.
- Compile-time flags include debug symbols; optional `-fsanitize=address` for runtime checks.

## Extensibility ideas

- Model baud/latency and introduce jitter or framing errors.
- Expand register map (LSR, IER, IIR) and properly drive interrupts.
- Swap UNIX sockets for TCP to enable cross-host simulations.
- Add a CLI to each mock for scripted scenarios (drop bytes, toggle lines).

