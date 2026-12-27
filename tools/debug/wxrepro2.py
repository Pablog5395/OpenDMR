#!/usr/bin/env python3
"""Reproduce the Wires-X command drops with full transmission-path
instrumentation: watches the service, the screen, and the whole afrx / p25_phy
chain (the TX FIFO level shows a stuck modem) while driving the radio's keys.

  py tools/debug/wxrepro2.py COM3
"""
import struct
import sys
import time

import serial

# bss addresses (the build the radio runs)
SHARED = 0x0003F928      # ysf_wiresx.c shared.view
SNAP = 0x00042B94        # the screen's snap
SNAP_FRAME = 0x00042B90
FRAME_NUMBER = 0x0002598C
# afrx.c
AFRX_RUNNING = 0x00027947
AFRX_BUSY = 0x00027946
AFRX_TX_BUSY = 0x00027944
AFRX_TX_WANT = 0x00027945
AFRX_DATA_WANT = 0x000276A8
# ysf_radio.c
DATA_PENDING = 0x0003F7F5
DTMF_ABORT = 0x0003F781
DTMF_KEYED = 0x0003F782
# p25_phy.c
PHY_ACTIVE = 0x0003A844
PHY_TX_ACTIVE = 0x0003A81D
FIFO_IN = 0x0003966C
FIFO_OUT = 0x00039668
STATES = ['IDLE', 'CHECKING', 'LIST', 'CONNECTING', 'LINKED', 'DISCONNECTING', 'TIMEOUT', 'REFUSED']
DATA = ['NONE', '?', '?', 'GPS', 'WX', 'DTMF', 'MODEM']


def now():
    t = time.time()
    return '%02d:%02d:%02d.%03d' % (time.localtime(t).tm_hour, time.localtime(t).tm_min,
                                    time.localtime(t).tm_sec, int((t % 1) * 1000))


class Radio:
    def __init__(self, port):
        self.p = serial.Serial(port, 115200, timeout=0.3)

    def cli(self, line, timeout=1.0, retries=2):
        data = line.encode()
        for _ in range(retries):
            self.p.reset_input_buffer()
            self.p.write(b'Dt' + struct.pack('>H', len(data)) + data)
            buf = b''
            end = time.time() + timeout
            while time.time() < end:
                buf += self.p.read(max(1, self.p.in_waiting))
                i = buf.find(b'Dt')
                if i >= 0 and len(buf) - i >= 4:
                    n = struct.unpack('>H', buf[i + 2:i + 4])[0]
                    if len(buf) - i >= 4 + n:
                        reply = buf[i + 4:i + 4 + n]
                        if reply.startswith(b'error: '):
                            raise RuntimeError('%s: %s' % (line, reply.decode(errors='replace').strip()))
                        return reply
            time.sleep(0.1)
        raise RuntimeError('no reply to %r' % line)

    def mem_read(self, address, n):
        return self.cli('mem read 0x%x %d' % (address, n))[:n]

    def key(self, name, settle=0.3):
        self.cli('key %s' % name)
        time.sleep(settle)


def state_of(d):
    state = struct.unpack('<I', d[0:4])[0]
    room = d[4:9].decode(errors='replace').rstrip('\0 ')
    return '%s/%s' % (STATES[state] if state < len(STATES) else str(state), room)


def main():
    port = sys.argv[1] if len(sys.argv) > 1 else 'COM3'
    r = Radio(port)
    print('%s start: red red (to the channel screen), then # # # into Wires-X, then the list flow' % now(), flush=True)
    r.key('red', 0.4)
    r.key('red', 0.6)
    t0 = time.time()
    keys = [(2.0, 'hash'), (2.6, 'hash'), (3.2, 'hash'),      # into the Wires-X screen
            (14.0, '1'), (17.0, '1')]                          # list -> confirm yes
    fired = [False] * len(keys)
    last = None
    end = t0 + 45
    while time.time() < end:
        t = time.time() - t0
        for i, (due, key) in enumerate(keys):
            if t >= due and not fired[i]:
                fired[i] = True
                print('%s key %s' % (now(), key), flush=True)
                r.key(key)
        try:
            svc = state_of(r.mem_read(SHARED, 31))
            scr = state_of(r.mem_read(SNAP, 31))
            afrx = r.mem_read(AFRX_TX_BUSY, 4)  # tx_busy, tx_want, busy, running
            dw = r.mem_read(AFRX_DATA_WANT, 1)[0]
            cur = r.mem_read(DATA_PENDING, 1)[0]
            ab = r.mem_read(DTMF_ABORT, 2)      # dtmf_abort, dtmf_keyed
            act = r.mem_read(PHY_ACTIVE, 1)[0]
            txact = r.mem_read(PHY_TX_ACTIVE, 1)[0]
            fi = struct.unpack('<I', r.mem_read(FIFO_IN, 4))[0]
            fo = struct.unpack('<I', r.mem_read(FIFO_OUT, 4))[0]
            frame = struct.unpack('<I', r.mem_read(FRAME_NUMBER, 4))[0]
        except RuntimeError as e:
            print('%s read failed: %s' % (now(), e), flush=True)
            time.sleep(0.5)
            continue
        cur = DATA[cur] if cur < len(DATA) else str(cur)
        line = ('%s svc=%-16s scr=%-16s afrx[run=%d busy=%d txbusy=%d txwant=%d dwant=%d] '
                'pend=%s ab=%d key=%d phy[act=%d tx=%d fifo=%d] frame=%d'
                % (now(), svc, scr, afrx[3], afrx[2], afrx[0], afrx[1], dw, cur, ab[0], ab[1],
                   act, txact, (fi - fo) & 0xFFFFFFFF, frame))
        if line != last:
            print(line, flush=True)
            last = line
        time.sleep(0.2)


if __name__ == '__main__':
    main()
