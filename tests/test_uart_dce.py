import time
from uart_sim import UARTSim

def test_dce_dsr(dce_uart: UARTSim):
    dce_uart.set_dtr(False)
    time.sleep(.1)
    assert not dce_uart.get_dsr(), "DCE set DSR although DTR is not set"
    dce_uart.set_dtr()
    assert dce_uart.wait_for_signal(dce_uart.get_dsr, timeout=0.1), "DCE did not set DSR"

def test_dce_rts(dce_uart: UARTSim):
    dce_uart.set_rts(False)
    assert not dce_uart.get_cts(), "DCE set CTS although RTS is not set"
    dce_uart.set_rts()
    assert dce_uart.wait_for_signal(dce_uart.get_cts, timeout=1) , "DCE did not set CTS"

