"""POCSAG: src/services/pocsag.c, the encoder and the 8 kHz discriminator decoder, on synthetic audio
(tests/firmware/pocsag_core_test.c)."""
from testlib.cc import CProgram

CORE = CProgram('pocsag', sources=('tests/firmware/pocsag_core_test.c', 'src/services/pocsag.c'),
                includes=('src/services',))


def test_pocsag_core(check_c):
    check_c(CORE)
