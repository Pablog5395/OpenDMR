#!/usr/bin/env python3
"""APRS AFSK over the air between two radios running this build: one transmits a test frame (a position
beacon and a text message addressed to the other's callsign), the other's APRS receiver decodes it.

  py tools/aprs/aprs_air_test.py --rx COM3 --tx COM7 [--freq 43350000] [--keep]
  py tools/aprs/aprs_air_test.py --selftest        (the frames through the PC's demodulator, no radio)

The sender builds the AX.25 frame here and hands its bits to the firmware's radio_aprs_send() (services/aprs.c
for the flags, stuffing, FCS and NRZI it matches); the source callsign is the receiver's with SSID 7, so the
receiver does not take it for its own (aprs_heard.c) and the message is stored and ACKed. The receiver is put
on a VFO, FM, FREQ, with 'aprs rx on' (any FM channel); both are put back afterwards. The message, as the radio
does it, also lands in the SMS inbox (sms.c, SMS_MODE_APRS): it is read there and deleted (--keep: left).

The radios: VFO A / the VFO shown is used; both VFOs' frequencies, mode, power and the home screen are restored.
"""
import argparse
import os
import re
import struct
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, '..', '..')
sys.path.insert(0, os.path.join(ROOT, 'tools', 'debug'))
import dm32dbg  # noqa: E402

DEST = 'APOG77'
FRAME_MAX = 332  # aprs_demod.h APRS_DEMOD_FRAME_MAX
HEARD = 4  # aprs_radio.h APRS_RADIO_HEARD
INBOX = 0  # sms.h SMS_INBOX


# ---- AX.25 as services/aprs.c puts it on the air ----

def ax25_address(call, ssid, last):
    c = call.upper().ljust(6)[:6]
    return bytes([ord(ch) << 1 for ch in c]) + bytes([0x60 | ((ssid & 0x0F) << 1) | (1 if last else 0)])


def crc_x25(data):
    crc = 0xFFFF
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = ((crc >> 1) ^ 0x8408) if (crc & 1) else (crc >> 1)
    return crc ^ 0xFFFF


def frame_bits(info, src, src_ssid=0, dst=DEST, flags=32):
    """The AX.25 bits before NRZI: flags, addresses, control / PID, info, FCS (stuffed after five 1s)"""
    body = ax25_address(dst, 0, False) + ax25_address(src, src_ssid, True)
    body += b'\x03\xF0' + info.encode('latin-1')
    fcs = crc_x25(body)
    body += bytes([fcs & 0xFF, (fcs >> 8) & 0xFF])
    flag = [(0x7E >> k) & 1 for k in range(8)]
    bits = flag * flags
    ones = 0
    for byte in body:
        for k in range(8):
            b = (byte >> k) & 1
            bits.append(b)
            ones = ones + 1 if b else 0
            if ones == 5:  # put_char(): a 0 after five 1s
                bits.append(0)
                ones = 0
    bits += flag * 3
    return bits


def nrzi(bits):
    """The tones as the modem sends them: a 0 changes the tone, a 1 keeps it; 1 = space (radio_aprs.c)"""
    level = 0
    out = []
    for b in bits:
        if b == 0:
            level ^= 1
        out.append(level)
    return out


def pack_bits(bits):
    out = bytearray((len(bits) + 7) // 8)
    for i, b in enumerate(bits):
        if b:
            out[i // 8] |= 1 << (i % 8)
    return bytes(out)


def ax25_text(frame):
    """'SRC>DST,PATH:info', as afsk_demod.ax25_text() has it (no numpy here)"""
    addresses = []
    i = 0
    while i + 7 <= len(frame):
        name = ''.join(chr(c >> 1) for c in frame[i:i + 6]).strip()
        ssid = (frame[i + 6] >> 1) & 0x0F
        addresses.append((name + ('-%d' % ssid if ssid else ''), bool(frame[i + 6] & 1)))
        i += 7
        if addresses[-1][1]:
            break
    if len(addresses) < 2 or i + 2 > len(frame):
        return frame.hex()
    dst, src = addresses[0][0], addresses[1][0]
    path = ','.join(n for n, _ in addresses[2:])
    return '%s>%s%s:%s' % (src, dst, (',' + path) if path else '', frame[i + 2:].decode('latin-1'))


# ---- the radios ----

def symbols(path):
    sym = {}
    for line in open(path):
        p = line.split()
        if len(p) == 3:
            sym[p[2]] = int(p[0], 16)
        elif len(p) == 4:
            sym[p[3]] = int(p[0], 16)
    return sym


class Radio:
    def __init__(self, port, sym):
        self.r = dm32dbg.Radio(port)
        self.sym = sym
        self.tap = sym['aprs_radio_tap']
        self.buf = self.tap + 0x7000

    def close(self):
        self.r.p.close()

    def state(self, group=''):
        return self.r.values(('state ' + group).strip())

    def name(self):
        self.r.mem_write_bytes(self.buf, b'\0' * 16)
        self.r.call(self.sym['codeplug_get_radio_name'], [self.buf])
        return self.r.mem_read(self.buf, 9).split(b'\0')[0].decode('latin-1').strip()

    def heard(self, since=0):
        n = self.r.value_read(self.sym['aprs_radio_heard_n'], 4)
        frames = []
        for k in range(since, n):
            i = k % HEARD
            ln = struct.unpack('<H', self.r.mem_read(self.sym['aprs_radio_heard_len'] + 2 * i, 2))[0]
            if 0 < ln <= FRAME_MAX:
                frames.append(ax25_text(self.r.mem_read(self.sym['aprs_radio_heard'] + i * FRAME_MAX, ln)))
        return n, frames

    def stats(self):
        return struct.unpack('<4I', self.r.mem_read(self.sym['aprs_radio_stats'], 16))

    def sms_count(self, box=INBOX):
        return self.r.call(self.sym['sms_count'], [box])

    def sms_newest(self, box=INBOX):
        self.r.mem_write_bytes(self.buf, b'\0' * 8)
        self.r.call(self.sym['sms_get'], [box, 0, self.buf])
        d = self.r.mem_read(self.buf, 512)
        used, unread, mode = d[0], d[1], d[2]
        peer = d[24:48].split(b'\0')[0].decode('latin-1')
        text = d[48:512].split(b'\0')[0].decode('latin-1')
        return used, unread, mode, peer, text

    def sms_delete_newest(self, box=INBOX):
        self.r.call(self.sym['sms_delete'], [box, 0])

    def listen(self, freq):
        """On a VFO, FM, FREQ, 'aprs rx on'; the state to put back"""
        ui = self.state('ui')
        orig = {'home': ui.get('home')}
        if ui.get('home') != 'vfo':
            self.r.cli('key red')
            time.sleep(0.6)
        ch = self.state('channel')
        orig.update({k: ch.get(k) for k in ('vfo', 'rx', 'tx', 'mode')})
        m = re.search(r'power=(\d+)', ch.get('use', ''))
        orig['power'] = m.group(1) if m else None
        self.r.cli('set rx=%d tx=%d mode=FM' % (freq, freq))
        self.r.cli('set power=2')  # 500 mW: the two radios side by side
        self.r.cli('aprs rx on')
        time.sleep(0.8)
        return orig

    def restore(self, orig):
        try:
            self.r.cli('aprs rx off')
        except RuntimeError:
            pass
        if orig.get('rx'):
            self.r.cli('set rx=%s tx=%s mode=%s' % (orig['rx'], orig['tx'], orig['mode']))
            if orig.get('power'):
                self.r.cli('set power=' + orig['power'])
        if orig.get('home') != 'vfo':
            self.r.cli('key red')
            time.sleep(0.5)

    def send(self, bits, freq):
        """radio_aprs_send(bits, count, false, FREQ) with the bits here (the report's request id)"""
        self.r.mem_write_bytes(self.tap, pack_bits(bits))
        for _ in range(3):
            rid = self.r.call(self.sym['radio_aprs_send'], [self.tap, len(bits), 0, freq])
            if rid:
                return rid
            time.sleep(0.5)
        raise RuntimeError('radio_aprs_send refused (busy, scan, no tx on that frequency?)')


def selftest():
    sys.path.insert(0, HERE)
    import afsk_demod  # the PC model: the frames through it

    ok = 0
    cases = [('beacon', '!3350.00S/06425.00W>OpenDMR RX test'),
             ('message', ':LU1ABC   :OpenDMR RX test{1')]
    for what, info in cases:
        raw = frame_bits(info, 'LU1ABC', 7)
        frames = afsk_demod.demodulate(afsk_demod.afsk(raw))
        good = any(f.endswith(info.encode()) for f in frames)
        print('%-8s %4d bits, %d frame(s): %s' % (what, len(raw), len(frames),
                                                  afsk_demod.ax25_text(frames[0]) if frames else 'nothing'))
        ok += good
    print('%d / %d' % (ok, len(cases)))
    return ok == len(cases)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--rx', help='the receiving radio')
    ap.add_argument('--tx', help='the radio that sends (none: only listen)')
    ap.add_argument('--freq', type=int, default=43350000, help='10 Hz units')
    ap.add_argument('--keep', action='store_true', help='leave the message in the inbox')
    ap.add_argument('--seconds', type=float, default=600, help='(no --tx) how long to listen, 0: until a frame')
    ap.add_argument('--selftest', action='store_true')
    a = ap.parse_args()
    if a.selftest:
        sys.exit(0 if selftest() else 1)
    if not a.rx:
        ap.error('--rx (and --tx, or --selftest)')

    sym = symbols(os.path.join(ROOT, 'src', 'build', 'sym.txt'))
    rx = Radio(a.rx, sym)
    tx = None
    rxo = None
    txo = None
    try:
        if not a.tx:
            rxo = rx.listen(a.freq)
            ch = rx.state('channel')
            print('listening on %s %s MHz FM, APRS receiver on, %.0f s' %
                  (ch.get('vfo'), int(ch.get('rx', '0')) / 100000, a.seconds), flush=True)
            n0, _ = rx.heard()
            count0 = rx.sms_count()
            s0 = rx.stats()
            start = time.time()
            got = 0
            last = 0
            while True:
                n, frames = rx.heard(n0)
                if n > n0:
                    for f in frames[got:]:
                        print('heard:', f, flush=True)
                    got = len(frames)
                    last = time.time()
                if got and (time.time() - last) > 3:
                    break
                if (a.seconds > 0) and ((time.time() - start) > a.seconds):
                    break
                time.sleep(0.5)
            h, missed, busy, crc = rx.stats()
            print('frame(s) %d, crc errors %d, %d half-frames missed, busiest half %d us' %
                  (got, crc - s0[3], missed, busy), flush=True)
            if count0 >= 0 and rx.sms_count() > count0:
                used, unread, mode, peer, text = rx.sms_newest()
                print('inbox: +%d, newest mode=%d peer=%r text=%r' % (rx.sms_count() - count0, mode, peer, text),
                      flush=True)
            sys.exit(0 if got else 1)

        tx = Radio(a.tx, sym)
        print('receiving %s, sending %s, %.5f MHz' % (a.rx, a.tx, a.freq / 100000))
        print('radio names: %r (rx) %r (tx)' % (rx.name(), tx.name()))
        name = rx.name()
        if not name:
            raise SystemExit('the receiving radio has no callsign: a message cannot be addressed to it')
        src, src_ssid = name[:6], 7

        txo = None
        rxo = rx.listen(a.freq)
        txo = tx.listen(a.freq)
        print('listening: %s %s MHz %s' % (rx.state('channel').get('rx'), rx.state('channel').get('vfo'),
                                           rx.state('channel').get('mode')))

        # 1. a position beacon
        n0, _ = rx.heard()
        s0 = rx.stats()
        info = '!3350.00S/06425.00W>OpenDMR RX test'
        bits = nrzi(frame_bits(info, src, src_ssid))
        print('beacon: %d bits' % len(bits))
        tx.send(bits, a.freq)
        time.sleep(4.0)
        n1, frames = rx.heard(n0)
        h, missed, busy, crc = rx.stats()
        print('  frames now %d (+%d); crc errors +%d; %d half-frames missed' % (n1, n1 - n0, crc - s0[3], missed))
        for f in frames:
            print('  heard:', f)

        # 2. a text message addressed to the receiving radio
        text = 'OpenDMR RX test %s' % time.strftime('%H%M')
        msgno = str(int(time.time()) % 99999)
        count0 = rx.sms_count()
        print('message: %r for %s (msgno %s), inbox %d' % (text, name, msgno, count0))
        info = ':' + name.ljust(9) + ':' + text + '{' + msgno
        bits = nrzi(frame_bits(info, src, src_ssid))
        tx.send(bits, a.freq)
        time.sleep(5.0)
        count1 = rx.sms_count()
        print('  inbox now %d (+%d)' % (count1, count1 - count0))
        used, unread, mode, peer, got = rx.sms_newest()
        print('  newest: used=0x%02x unread=0x%02x mode=%d peer=%r text=%r' % (used, unread, mode, peer, got))
        good = (count1 > count0) and (mode == 2) and (peer == ('%s-%d' % (src, src_ssid))) and (got == text)
        print('  message received:', 'OK' if good else 'NO')
        if good and not a.keep:
            rx.sms_delete_newest()
            print('  deleted from the inbox (inbox now %d)' % rx.sms_count())
        # the receiver's ACK, heard by the sender (its own call as the source: shown, not stored)
        tn0, _ = tx.heard()
        time.sleep(3.0)
        tn1, tframes = tx.heard(tn0)
        print('ACK frames at the sender: %d' % (tn1 - tn0))
        for f in tframes:
            print('  heard:', f)
        sys.exit(0 if good else 1)
    finally:
        if rxo:
            rx.restore(rxo)
        if txo:
            tx.restore(txo)
        rx.close()
        if tx:
            tx.close()


if __name__ == '__main__':
    main()
