# from uart_sim import UARTSim

# def test_dte_receives_and_echoes_back(dte_uart):
#     dte_uart.send('B')
#     assert dte_uart.wait_for_echo('B'), "DTE did not echo back the sent byte"

# def test_cts_toggle_changes_bit(dte_uart):
#     dte_uart.set_cts(False)
#     assert (dte_uart.read_reg(UARTSim.MSR) & 0x10) == 0, "CTS bit should be cleared"

#     dte_uart.set_cts(True)
#     assert (dte_uart.read_reg(UARTSim.MSR) & 0x10) != 0, "CTS bit should be set"

# def test_multiple_characters(dte_uart):
#     for ch in "WORLD":
#         dte_uart.send(ch)
#         assert dte_uart.wait_for_echo(ch), f"DTE failed to echo '{ch}'"
