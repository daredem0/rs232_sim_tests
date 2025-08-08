import mmap
import struct
import os
import time

class UARTSim:
    def __init__(self, path="/tmp/uart_dce_mem", size=128):
        self.fd = os.open(path, os.O_RDWR)
        self.memfile = path
        self.size = size
        self.mmap = mmap.mmap(self.fd, size)
        self.path = path
        self._init_mmap()

    def _init_mmap(self):
        self.mmap.seek(0)
        self.mmap.write(b'\x00' * self.size)
        self.mmap.seek(0)

    def close(self):
        self.mmap.close()
        os.close(self.fd)

    def write_reg(self, offset, value):
        self.mmap.seek(offset)
        self.mmap.write(struct.pack("B", value))

    def read_reg(self, offset):
        self.mmap.seek(offset)
        return struct.unpack("B", self.mmap.read(1))[0]

    # Register offsets
    RBR = 0x00
    THR = 0x01
    MCR = 0x06  # Modem Control (DTR, RTS)
    MSR = 0x08  # Modem Status (CTS, DSR, DCD)
    READ_REG = 13
    WRITE_REG = 14
    TX_READY = 15
    RX_READY = 16

    # Bit masks
    BIT_DTR = 0x01  # MCR
    BIT_RTS = 0x02  # MCR
    BIT_CTS = 0x10  # MSR
    BIT_DSR = 0x20  # MSR
    BIT_DCD = 0x80  # MSR

    # ========== SIGNAL CONTROL ==========

    def set_signal(self, reg_offset, bitmask, enable: bool):
        val = self.read_reg(reg_offset)
        new_val = (val | bitmask) if enable else (val & ~bitmask)
        self.write_reg(reg_offset, new_val)

    def get_signal(self, reg_offset, bitmask):
        val = self.read_reg(reg_offset)
        return bool(val & bitmask)

    # ====== OUTGOING (MCR) ======
    def set_dtr(self, on=True):
        self.set_signal(self.MCR, self.BIT_DTR, on)

    def set_rts(self, on=True):
        self.set_signal(self.MCR, self.BIT_RTS, on)

    def get_dtr(self):
        return self.get_signal(self.MCR, self.BIT_DTR)

    def get_rts(self):
        return self.get_signal(self.MCR, self.BIT_RTS)

    # ====== INCOMING (MSR) ======
    def set_cts(self, on=True):
        self.set_signal(self.MSR, self.BIT_CTS, on)

    def set_dsr(self, on=True):
        self.set_signal(self.MSR, self.BIT_DSR, on)

    def set_dcd(self, on=True):
        self.set_signal(self.MSR, self.BIT_DCD, on)

    def get_cts(self):
        return self.get_signal(self.MSR, self.BIT_CTS)

    def get_dsr(self):
        return self.get_signal(self.MSR, self.BIT_DSR)

    def get_dcd(self):
        return self.get_signal(self.MSR, self.BIT_DCD)

    # ========== DATA ==========

    def send(self, ch):        
        while self.read_reg(self.RX_READY) == 1:
            #self._dump_registers()
            time.sleep(.001)
            #print("RX not yet cleared")
        print(f"Writing {ord(ch)} to register")
        self.write_reg(self.READ_REG, ord(ch))
        self.write_reg(self.RX_READY, 1)

    def _dump_registers(self):
        for offset in range(0, 16):
            print("Offset: ", offset, self.read_reg(offset))

    def receive(self, timeout=2.0):
        start = time.time()
        while self.read_reg(self.TX_READY) != 1:
            #self._dump_registers()
            time.sleep(.001)
            #print("TX not ready")
            if time.time() - start >= timeout:
                return 0
        read =  chr(self.read_reg(self.WRITE_REG))
        print("Read: ", read)
        self.write_reg(self.TX_READY, 0)
        return read
    
    def wait_for_signal(self, get_func, expected=True, timeout=0.6, poll_interval=0.01):
        deadline = time.time() + timeout
        while time.time() < deadline:
            if get_func() == expected:
                return True
            time.sleep(poll_interval)
        return False

    def wait_for_echo(self, expected, timeout=1.0):
        start = time.time()
        while time.time() - start < timeout:
            value = chr(self.read_reg(self.RBR))
            if value == expected:
                return True
            time.sleep(0.05)
        return False
