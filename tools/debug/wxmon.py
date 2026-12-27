#!/usr/bin/env python3
"""Live monitor of the Wires-X service state of a connected radio: polls the
service's shared.view over the cable command line (no screen interaction
needed) and prints every change with a timestamp. Watch the room list /
connect / disconnect flow as it happens.

  py tools/debug/wxmon.py COM3 [seconds]

The address is shared[] of ysf_wiresx.c (bss): stable across builds that don't
add statics to services before it. The struct: state, room_id[5], room_name[17],
list_page, list_total, list_count (see wx_view_t).
"""
import struct
import sys
import time

import serial

SHARED = 0x0003F928
STATES = ['IDLE', 'CHECKING', 'LIST', 'CONNECTING', 'LINKED', 'DISCONNECTING', 'TIMEOUT', 'REFUSED']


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
                            raise RuntimeError(reply.decode(errors='replace').strip())
                        return reply
            time.sleep(0.1)
        raise RuntimeError('no reply to %r' % line)

    def mem_read(self, address, n):
        return self.cli('mem read 0x%x %d' % (address, n))[:n]


def main():
    port = sys.argv[1] if len(sys.argv) > 1 else 'COM3'
    duration = int(sys.argv[2]) if len(sys.argv) > 2 else 120
    r = Radio(port)
    last = None
    print('%s monitoring the Wires-X service for %d s' % (now(), duration), flush=True)
    end = time.time() + duration
    while time.time() < end:
        try:
            d = r.mem_read(SHARED, 31)
        except RuntimeError as e:
            print('%s read failed: %s' % (now(), e), flush=True)
            time.sleep(0.5)
            continue
        state = struct.unpack('<I', d[0:4])[0]
        room_id = d[4:9].decode(errors='replace').rstrip('\0')
        room_name = d[9:26].decode(errors='replace').split('\0')[0]
        list_page = d[26]
        list_total = struct.unpack('<H', d[28:30])[0]
        list_count = d[30]
        cur = (state, room_id, room_name, list_page, list_total, list_count)
        if cur != last:
            name = STATES[state] if state < len(STATES) else 'state %d' % state
            print('%s %-14s room=%-5r name=%-16r page=%d total=%d count=%d'
                  % (now(), name, room_id, room_name, list_page, list_total, list_count), flush=True)
            last = cur
        time.sleep(0.2)


if __name__ == '__main__':
    main()
