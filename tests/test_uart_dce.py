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

# def test_dce_write_one_char(dce_uart: UARTSim):
#     dce_uart.set_rts()
#     assert dce_uart.wait_for_signal(dce_uart.get_cts, timeout=1) , "DCE did not set CTS"
#     dce_uart.send('A')

# def test_dce_write_pangram_char(dce_uart: UARTSim):
#     dce_uart.set_rts()
#     assert dce_uart.wait_for_signal(dce_uart.get_cts, timeout=1) , "DCE did not set CTS"
#     test_message = r"THE QUICK BROWN FOX JUMPS OVER A LAZY DOG 123456789."
#     for ch in test_message:
#         print(f"Sending {ch}")
#         dce_uart.send(ch)
#         time.sleep(0.01)



# def test_dce_receives_and_echoes_back(dce_uart):
#     dce_uart.send('A')
#     assert dce_uart.wait_for_echo('A'), "DCE did not echo back the sent byte"

# def test_cts_toggle_changes_bit(dce_uart):
#     dce_uart.set_cts(False)
#     assert (dce_uart.read_reg(UARTSim.MSR) & 0x10) == 0, "CTS bit should be cleared"

#     dce_uart.set_cts(True)
#     assert (dce_uart.read_reg(UARTSim.MSR) & 0x10) != 0, "CTS bit should be set"

# def test_multiple_characters(dce_uart):
#     for ch in "HELLO":
#         dce_uart.send(ch)
#         assert dce_uart.wait_for_echo(ch), f"DCE failed to echo '{ch}'"
