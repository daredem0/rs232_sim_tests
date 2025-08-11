import time
from uart_sim import UARTSim

def test_dte_dtr(dte_uart: UARTSim):
    dte_uart.set_dsr(False)
    time.sleep(.1)
    assert not dte_uart.get_dtr(), "DTE set DTR although DSR is not set"
    dte_uart.set_dsr()
    assert dte_uart.wait_for_signal(dte_uart.get_dtr, timeout=0.5), "DTE did not set DTR"
