#!/usr/bin/env python3
"""Repair the custom data area when stale 1-byte blocks left by test builds block
all writes ("a block keeps its size": custom_data_write() refuses to change a
block's length, so a 1-byte Wires-X favorites block makes every favorite save
fail, and the same for KEYMAP / P25 lockouts).

What it does, over the cable command line (read-only until --apply):
  - walks the block chain and prints it (as wxdiag.py)
  - backs up every good block after the first stale one (headers + data) to
    wxfix_backup.bin next to this script
  --apply:
  - erases [first stale block, chain end), re-writes the backed-up blocks
    contiguously, and appends an empty valid Wires-X favorites store
    (version 1, count 0), so favorites (and keymap / P25 lockouts) save again
  --test:
  - live test: adds a favorite by calling ysf_wiresx_favorite_toggle() and
    removes it again, printing the counts

  py tools/debug/wxfix.py COM3            dry run
  py tools/debug/wxfix.py COM3 --apply    repair
  py tools/debug/wxfix.py COM3 --test    live toggle test (radio untouched at the end)

The radio must run the firmware this build's symbol addresses come from and
must not be touched while it runs.
"""
import os
import struct
import sys
import time

import serial

# Symbol addresses of src/build/opendmr.elf (the build the radio runs). Re-check with the toolchain's nm
# after a build that moves them
FLASH_READ = 0x03015798
CUSTOM_DATA_FIND = 0x0302D638
WX_FAVORITES_COUNT = 0x0305CA58
WX_FAVORITE_TOGGLE = 0x0305CBEC
SCRATCH = 0x0003F8B4  # favorite_read[] of ysf_wiresx.c: 23 bytes of scratch

BASE = 0x20000  # custom data BASE, flash window addresses
END = 0x10000   # blocks below this (offset from BASE)

TX_TONES = 0x44540001
KEYMAP = 0x44540002
FM_STATE = 0x44540003
LANGUAGE_NUMBER = 0x44540004
P25_LOCKOUTS = 0x44540009
DSTAR = 0x4454000A
WX_FAVORITES = 0x4454000C
USER_TONES = 0x4454000D

NAMES = {
    TX_TONES: 'TX tones', KEYMAP: 'keymap', FM_STATE: 'FM state', LANGUAGE_NUMBER: 'language number',
    P25_LOCKOUTS: 'P25 lockouts', DSTAR: 'D-STAR settings', WX_FAVORITES: 'Wires-X favorites',
    USER_TONES: 'user tones',
}
STORE_SIZE = 462  # sizeof(wx_favorites_store_t): version, count, 20 x (id[6] + name[17])


class Radio:
    def __init__(self, port):
        self.p = serial.Serial(port, 115200, timeout=0.5)

    def cli(self, line, timeout=2.0, retries=3):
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
            time.sleep(0.2)
        raise RuntimeError('no reply to %r' % line)

    def call(self, address, *args):
        """Call a firmware function; r0 returned as a signed 32 bit value."""
        words = 'call 0x%x' % address + ''.join(' 0x%x' % a for a in args)
        value = int(self.cli(words).decode(errors='replace').split('=', 1)[1].strip(), 16)
        return value - 0x100000000 if value >= 0x80000000 else value

    def mem_read(self, address, n):
        return self.cli('mem read 0x%x %d' % (address, n))[:n]

    def mem_set(self, address, width, value):
        self.cli('mem set 0x%x %d 0x%x' % (address, width, value & 0xFFFFFFFF))

    def fread(self, address, n):
        """Read n bytes of the data flash window, in 20-byte chunks through the scratch buffer."""
        out = b''
        while len(out) < n:
            k = min(20, n - len(out))
            if self.call(FLASH_READ, address + len(out), SCRATCH, k) != 1:
                raise RuntimeError('flash_read(0x%x) failed' % (address + len(out)))
            out += self.mem_read(SCRATCH, k)
        return out

    def fwrite(self, address, data):
        """Write bytes into the data flash window (a 0xFF byte erases the position)."""
        for at in range(0, len(data), 512):
            chunk = data[at:at + 512]
            self.cli('flash write 0x%x %s' % (address + at, chunk.hex()), timeout=5.0)


class Block:
    def __init__(self, off, type, length):
        self.off = off
        self.type = type
        self.length = length

    @property
    def name(self):
        return NAMES.get(self.type, 'type 0x%08x' % self.type)

    def __repr__(self):
        return '+0x%05x %-18s length=%d' % (self.off, self.name, self.length)


def walk(r):
    """The chain of blocks as find_block() sees it: [Block] and the free slot's offset."""
    if r.fread(BASE, 8) != b'OpenGD77':
        raise RuntimeError('no OpenGD77 header: not a valid custom data area')
    blocks = []
    off = 12
    while off + 8 <= END:
        t, l = struct.unpack('<II', r.fread(BASE + off, 8))
        if t == 0xFFFFFFFF and l == 0xFFFFFFFF:
            return blocks, off  # the free slot
        blocks.append(Block(off, t, l))
        if l == 0 or l > (END - off - 8):
            raise RuntimeError('chain breaks at +0x%x (length %d)' % (off, l))
        off += 8 + l
    raise RuntimeError('no free slot: the area is full')


def check_empty_after(r, free_off):
    for off in (free_off, free_off + 0x100, free_off + 0x400, 0xb000, 0xd000, 0xf000, 0xfff8):
        if off + 8 > END:
            continue
        d = r.fread(BASE + off, 8)
        if d != b'\xff' * 8:
            print('WARNING: data at +0x%05x is not erased: %s' % (off, d.hex()))


def live_test(r):
    """Add a favorite with the firmware's own toggle, read the count, remove it again."""
    # id "00001\0" at scratch, name "TEST\0" at scratch + 8
    r.mem_set(SCRATCH, 4, 0x30303030)  # "0000"
    r.mem_set(SCRATCH + 4, 2, 0x0031)  # "1\0"
    r.mem_set(SCRATCH + 8, 4, 0x54455354)  # "TEST"
    r.mem_set(SCRATCH + 12, 1, 0)
    print('count before: %d' % r.call(WX_FAVORITES_COUNT))
    print('toggle -> %d (1: added, 0: removed, -1: failed)' % r.call(WX_FAVORITE_TOGGLE, SCRATCH, SCRATCH + 8))
    print('count after add: %d' % r.call(WX_FAVORITES_COUNT))
    print('toggle -> %d' % r.call(WX_FAVORITE_TOGGLE, SCRATCH, SCRATCH + 8))
    print('count after remove: %d' % r.call(WX_FAVORITES_COUNT))


def main():
    args = [a for a in sys.argv[1:]]
    apply = '--apply' in args
    test = '--test' in args
    port = args[0] if args and not args[0].startswith('--') else 'COM3'
    r = Radio(port)

    blocks, free_off = walk(r)
    for b in blocks:
        print(b)
    print('free slot at +0x%05x' % free_off)

    stale = [b for b in blocks if b.length == 1]
    if test:
        live_test(r)
        return
    if not stale:
        print('\nno stale blocks: nothing to repair')
        return

    start = stale[0].off
    keep = [b for b in blocks if b.off >= start and b.length != 1]
    print('\nstale 1-byte blocks (test build leftovers), repair region starts at +0x%05x:' % start)
    for b in stale:
        print('  drop %s' % b)
    print('blocks to keep and rewrite:')
    for b in keep:
        print('  keep %s' % b)

    # the new chain as bytes: kept blocks in order, then an empty favorites store
    empty_store = bytes([1, 0]) + b'\x00' * (STORE_SIZE - 2)
    pieces = [struct.pack('<II', b.type, b.length) + r.fread(BASE + b.off + 8, b.length) for b in keep]
    pieces.append(struct.pack('<II', WX_FAVORITES, STORE_SIZE) + empty_store)
    new = b''.join(pieces)

    here = os.path.dirname(os.path.abspath(__file__))
    path = os.path.join(here, 'wxfix_backup.bin')
    with open(path, 'wb') as f:
        f.write(new[:sum(len(p) for p in pieces[:-1])])  # the kept blocks only
    print('\nbacked up %d bytes to %s' % (sum(len(p) for p in pieces[:-1]), path))

    check_empty_after(r, free_off)
    if not apply:
        print('\ndry run only: re-run with --apply to repair')
        return

    # erase the repair region, then write the new chain
    r.fwrite(BASE + start, b'\xff' * (free_off - start))
    r.fwrite(BASE + start, new)
    print('\nrepaired: %d bytes written from +0x%05x' % (len(new), start))

    # verify: the chain reads back as what we wrote
    blocks, free_off = walk(r)
    print('new chain:')
    for b in blocks:
        print('  %s' % b)
    print('  free slot at +0x%05x' % free_off)
    got = r.fread(BASE + start, len(new))
    print('chain reads back %s' % ('identical: OK' if got == new else 'MISMATCH'))
    assert got == new
    print('favorites block found at 0x%x' % r.call(CUSTOM_DATA_FIND, WX_FAVORITES, 0))
    print('favorites count: %d' % r.call(WX_FAVORITES_COUNT))


if __name__ == '__main__':
    main()
