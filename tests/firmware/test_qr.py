"""src/services/qr.c: the QR code matrices of tools/qr/ref_vectors.h (python-qrcode: the same text, version, error
correction M, and mask), the version a text length asks for, and the mask the penalty picks. The C test is
tools/qr/test_qr.c"""
from testlib.cc import CProgram

QR = CProgram('qr', sources=('tools/qr/test_qr.c',), includes=('src/services',))


def test_qr(check_c):
    check_c(QR)
