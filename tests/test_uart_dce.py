from uart_sim import UARTSim

def test_dce_receives_and_echoes_back(dce_uart):
    dce_uart.send('A')
    assert dce_uart.wait_for_echo('A'), "DCE did not echo back the sent byte"

def test_cts_toggle_changes_bit(dce_uart):
    dce_uart.set_cts(False)
    assert (dce_uart.read_reg(UARTSim.MSR) & 0x10) == 0, "CTS bit should be cleared"

    dce_uart.set_cts(True)
    assert (dce_uart.read_reg(UARTSim.MSR) & 0x10) != 0, "CTS bit should be set"

def test_multiple_characters(dce_uart):
    for ch in "HELLO":
        dce_uart.send(ch)
        assert dce_uart.wait_for_echo(ch), f"DCE failed to echo '{ch}'"
