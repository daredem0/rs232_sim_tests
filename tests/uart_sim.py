import mmap
import struct
import os
import time

class UARTSim:
    def __init__(self, path="/tmp/uart_dce_mem", size=128):
        self.fd = os.open(path, os.O_RDWR)
        self.mmap = mmap.mmap(self.fd, size)
        self.path = path

    def close(self):
        self.mmap.close()
        os.close(self.fd)

    def write_reg(self, offset, value):
        self.mmap.seek(offset)
        self.mmap.write(struct.pack("B", value))

    def read_reg(self, offset):
        self.mmap.seek(offset)
        return struct.unpack("B", self.mmap.read(1))[0]

    # UART16550 offsets
    RBR = 0x00
    THR = 0x01
    MSR = 0x08  # CTS bit = 4

    def set_cts(self, on=True):
        msr = self.read_reg(self.MSR)
        if on:
            msr |= 0x10
        else:
            msr &= ~0x10
        self.write_reg(self.MSR, msr)

    def send(self, ch):
        self.write_reg(self.THR, ord(ch))

    def receive(self):
        return chr(self.read_reg(self.RBR))

    def wait_for_echo(self, expected, timeout=1.0):
        start = time.time()
        while time.time() - start < timeout:
            value = chr(self.read_reg(self.RBR))
            if value == expected:
                return True
            time.sleep(0.05)
        return False
