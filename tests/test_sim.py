import time
from uart_sim import UARTSim
from typing import List
import logging

# Get a logger for the current module
log = logging.getLogger(__name__)

TEST_CHARACTER = 'A'
TEST_MESSAGE_PANGRAM = r"THE QUICK BROWN FOX JUMPS OVER A LAZY DOG 123456789."

def test_tx_write_one_char(sim_uart: List[UARTSim]):
    dce_uart = sim_uart[0]
    dte_uart = sim_uart[1]
    dce_uart.set_rts()
    dce_uart._dump_registers()
    assert dce_uart.wait_for_signal(dce_uart.get_cts, timeout=5) , "DCE did not set CTS"
    dce_uart.send(TEST_CHARACTER)
    assert dte_uart.wait_for_signal(dte_uart.get_rts, timeout=5), "DTE did not set RTS"
    dte_uart.set_cts()
    received = dte_uart.receive()
    log.info(f"Received from DTE: {received}")
    assert received == TEST_CHARACTER
    assert dte_uart.wait_for_signal(dte_uart.get_rts, False, .5), "DTE still setting RTS although data should be gone"

def test_rx_write_one_char(sim_uart: List[UARTSim]):
    dce_uart = sim_uart[0]
    dte_uart = sim_uart[1]
    dte_uart.set_dcd()
    dte_uart._dump_registers()
    time.sleep(.5)
    dte_uart.send(TEST_CHARACTER)
    assert dce_uart.wait_for_signal(dce_uart.get_dcd, timeout=5), "DCE did not set DCD"
    received = dce_uart.receive()
    log.info(f"Received from DCE: {received}")
    assert received == TEST_CHARACTER
    assert dce_uart.wait_for_signal(dce_uart.get_dcd, False, .5), "DCE still setting DCD although data should be gone"

def test_tx_write_pangram_char(sim_uart: List[UARTSim]):
    dce_uart = sim_uart[0]
    dte_uart = sim_uart[1]
    dce_uart.set_rts()
    assert dce_uart.wait_for_signal(dce_uart.get_cts, timeout=1) , "DCE did not set CTS"
    test_message = TEST_MESSAGE_PANGRAM
    first_char = True
    for ch in test_message:
        dce_uart.send(ch)
        time.sleep(0.01)
        if first_char:
            first_char = False
            assert dte_uart.wait_for_signal(dte_uart.get_rts), "DTE did not set RTS"
            dte_uart.set_cts()
        result = ""
    while True:
        val = dte_uart.receive()
        if val == 0 and not dte_uart.get_rts():
            dte_uart.set_cts(False)
            break
        result += val  # if val is an int (e.g. byte value)
        if len(result) >= len(test_message):
            break
    log.info(f"Received from DTE: {result}")
    assert result == test_message, f"{result} != test message"

def test_rx_write_pangram_char(sim_uart: List[UARTSim]):
    dce_uart = sim_uart[0]
    dte_uart = sim_uart[1]
    dte_uart.set_dcd()
    test_message = TEST_MESSAGE_PANGRAM
    first_char = True
    for ch in test_message:
        dte_uart.send(ch)
        time.sleep(0.01)
        if first_char:
            first_char = False
            assert dce_uart.wait_for_signal(dce_uart.get_dcd), "DCE did not set DCD"
        result = ""
    dte_uart.set_dcd(False)
    while True:
        val = dce_uart.receive()
        if val == 0 and not dce_uart.get_dcd():
            dte_uart.set_cts(False)
            break
        result += val  # if val is an int (e.g. byte value)
        if len(result) >= len(test_message):
            break
    log.info(f"Received from DCE: {result}")
    assert result == test_message, f"{result} != test message"
