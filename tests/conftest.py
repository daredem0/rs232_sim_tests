import pytest
import subprocess
import os
import time
from uart_sim import UARTSim

BIN_DIR = "./build/bin"  # or wherever your C mock binaries are

def start_uart_mock(binary_name, memfile):
    # Ensure clean memory file
    if os.path.exists(memfile):
        os.remove(memfile)

    path = os.path.join(BIN_DIR, binary_name)
    proc = subprocess.Popen([path, memfile])
    time.sleep(0.3)  # let it initialize
    return proc

def _setup_generic(name: str, path: str):
    print(f"Setting up {name} uart")
    memfile = path
    proc = start_uart_mock(name, memfile)
    uart = UARTSim(memfile)
    return proc, uart

def _setup_dce():
    return _setup_generic("uart_mock_dce", "/tmp/uart_dce_mem")

def _setup_dte():
    return _setup_generic("uart_mock_dte", "/tmp/uart_dte_mem")

def _teardown_generic(uart: UARTSim, proc: subprocess.Popen):
    uart.set_cts(False)
    uart.set_rts(False)
    uart.set_dtr(False)
    uart.set_dsr(False)
    uart.set_dcd(False)
    uart.close()
    proc.terminate()
    proc.wait()
    if os.path.exists(uart.memfile):
        os.remove(uart.memfile)

def _teardown_dce(uart: UARTSim, proc: subprocess.Popen):
    return _teardown_generic(uart, proc)

def _teardown_dte(uart: UARTSim, proc: subprocess.Popen):
    return _teardown_generic(uart, proc)

@pytest.fixture
def sim_uart():
    # dce opens the sockets, hence it has to be started first
    proc_dce, dce_uart = _setup_dce()
    proc_dte, dte_uart = _setup_dte()
    yield [dce_uart, dte_uart]
    #_teardown_dce(dce_uart, proc_dce)
    _teardown_dte(dte_uart, proc_dte)


@pytest.fixture
def dce_uart():
    proc_dce, dce_uart = _setup_dce()
    proc_dte, dte_uart = _setup_dte()
    yield dce_uart
    _teardown_dce(dce_uart, proc_dce)
    _teardown_dte(dte_uart, proc_dte)

@pytest.fixture
def dte_uart():
    memfile = "/tmp/uart_dte_mem"
    #proc = start_uart_mock("dte_mock", memfile)
    uart = UARTSim(memfile)
    yield uart
    uart.set_cts(False)
    uart.set_rts(False)
    uart.set_dtr(False)
    uart.set_dsr(False)
    uart.close()
    #proc.terminate()
    #proc.wait()
    # if os.path.exists(memfile):
    #     os.remove(memfile)