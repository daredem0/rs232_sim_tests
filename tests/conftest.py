import pytest
import subprocess
import os
import time
from uart_sim import UARTSim

BIN_DIR = "./"  # or wherever your C mock binaries are

def start_uart_mock(binary_name, memfile):
    # Ensure clean memory file
    if os.path.exists(memfile):
        os.remove(memfile)

    path = os.path.join(BIN_DIR, binary_name)
    proc = subprocess.Popen([path, memfile])
    time.sleep(0.3)  # let it initialize
    return proc

@pytest.fixture
def dce_uart():
    memfile = "/tmp/uart_dce_mem"
    #proc = start_uart_mock("dce_mock", memfile)
    uart = UARTSim(memfile)
    yield uart
    uart.close()
    #proc.terminate()
    #proc.wait()
    # if os.path.exists(memfile):
    #     os.remove(memfile)

@pytest.fixture
def dte_uart():
    memfile = "/tmp/uart_dte_mem"
    #proc = start_uart_mock("dte_mock", memfile)
    uart = UARTSim(memfile)
    yield uart
    uart.close()
    #proc.terminate()
    #proc.wait()
    # if os.path.exists(memfile):
    #     os.remove(memfile)