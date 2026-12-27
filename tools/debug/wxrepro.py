#!/usr/bin/env python3
"""Reproduce the Wires-X screen refresh problem with full instrumentation:
drives the radio's keys over the cable (the # cycle into the Wires-X screen,
then 1 to ask for the list) while watching, every 200 ms:

  - frame_number: the UI's global frame counter (frames being drawn)
  - snap / snap_frame: the screen's own copy of the state and when it was taken
  - shared.view: the service's live state (what SHOULD be shown)
  - confirm_unlink / send_failed: the screen's flow flags

Prints a timeline; the screen failing to refresh shows as shared.view changing
while snap stays behind (and whether the screen's event chain is alive shows in
snap_frame advancing).

  py tools/debug/wxrepro.py COM3
"""
import struct
import sys
import time

import serial

# bss addresses, same in the build the radio runs and the current one
SHARED = 0x0003F928   # ysf_wiresx.c: shared.view (state, room_id[5], room_name[17], page, total, count)
SNAP = 0x00042B94     # ysf_wiresx_screen.c: snap
SNAP_FRAME = 0x00042B90
FRAME_NUMBER = 0x0002598C  # ui.c: frame_number
CONFIRM_UNLINK = 0x00042B3D
SEND_FAILED = 0x00042B8C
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
                            raise RuntimeError('%s: %s' % (line, reply.decode(errors='replace').strip()))
                        return reply
            time.sleep(0.1)
        raise RuntimeError('no reply to %r' % line)

    def mem_read(self, address, n):
        return self.cli('mem read 0x%x %d' % (address, n))[:n]

    def u32(self, address):
        return struct.unpack('<I', self.mem_read(address, 4))[0]

    def key(self, name, settle=0.25):
        self.cli('key %s' % name)
        time.sleep(settle)


def view_of(d):
    """Decode the first fields of a wx_view_t / wx_snapshot_t."""
    state = struct.unpack('<I', d[0:4])[0]
    room = d[4:9].decode(errors='replace').rstrip('\0 ')
    name = d[9:26].decode(errors='replace').split('\0')[0].rstrip()
    page = d[26]
    total = struct.unpack('<H', d[28:30])[0]
    count = d[30]
    return '%s room=%r name=%r page=%d total=%d count=%d' % (
        STATES[state] if state < len(STATES) else str(state), room, name, page, total, count)


def main():
    global keys_fired
    keys_fired = [False] * 5
    port = sys.argv[1] if len(sys.argv) > 1 else 'COM3'
    r = Radio(port)
    last = None
    keys = [
        (1.0, 'hash'), (1.5, 'hash'), (2.0, 'hash'),   # DG-ID -> DTMF -> the Wires-X screen
        (12.0, '1'),                                    # ask for the list (confirm while linked)
        (15.0, '1'),                                    # confirm yes: drop the room, ask the list
    ]
    end = time.time() + 40
    start = time.time()
    print('%s repro starts (keys: %s)' % (now(), keys), flush=True)
    while time.time() < end:
        t = time.time() - start
        for i, (due, key) in enumerate(keys):
            if (t >= due) and not keys_fired[i]:
                keys_fired[i] = True
                print('%s key %s' % (now(), key), flush=True)
                r.key(key)
        try:
            frame_number = r.u32(FRAME_NUMBER)
            snap_frame = r.u32(SNAP_FRAME)
            snap = r.mem_read(SNAP, 31)
            service = r.mem_read(SHARED, 31)
            confirm = r.mem_read(CONFIRM_UNLINK, 1)[0]
            failed = r.mem_read(SEND_FAILED, 1)[0]
        except RuntimeError as e:
            print('%s read failed: %s' % (now(), e), flush=True)
            time.sleep(0.5)
            continue
        cur = (frame_number, snap_frame, snap, service[:30], confirm, failed)
        if cur != last:
            print('%s frame=%d snap_frame=%d | screen: %s | service: %s | confirm=%d failed=%d'
                  % (now(), frame_number, snap_frame, view_of(snap), view_of(service), confirm, failed), flush=True)
            last = cur
        time.sleep(0.2)


if __name__ == '__main__':
    main()
