"""libjxl's decoder through ctypes (the libjxl that imagecodecs ships): every shown frame as
32-bit float RGBA, so that tests can round it themselves (libjxl's own 8-bit output dithers).
The library is the oracle only (ADR 1546); this is its documented API.
"""
import ctypes as C

import numpy as np

from libjxl_enc import lib

lib.JxlDecoderCreate.restype = C.c_void_p
lib.JxlDecoderCreate.argtypes = [C.c_void_p]
lib.JxlDecoderSubscribeEvents.argtypes = [C.c_void_p, C.c_int]
lib.JxlDecoderSetInput.argtypes = [C.c_void_p, C.c_char_p, C.c_size_t]
lib.JxlDecoderCloseInput.argtypes = [C.c_void_p]
lib.JxlDecoderProcessInput.argtypes = [C.c_void_p]
lib.JxlDecoderGetBasicInfo.argtypes = [C.c_void_p, C.c_void_p]
lib.JxlDecoderImageOutBufferSize.argtypes = [C.c_void_p, C.c_void_p, C.POINTER(C.c_size_t)]
lib.JxlDecoderSetImageOutBuffer.argtypes = [C.c_void_p, C.c_void_p, C.c_void_p, C.c_size_t]
lib.JxlDecoderDestroy.argtypes = [C.c_void_p]

BASIC_INFO, FULL_IMAGE = 0x40, 0x1000
SUCCESS, ERROR, NEED_MORE_INPUT, NEED_OUT = 0, 1, 2, 5


class Fmt(C.Structure):
    _fields_ = [('n', C.c_uint32), ('t', C.c_int), ('e', C.c_int), ('a', C.c_size_t)]


def decode_float(data):
    """The shown frames as float32 arrays of (height, width, 4), as libjxl composes them."""
    d = lib.JxlDecoderCreate(None)
    assert lib.JxlDecoderSubscribeEvents(d, BASIC_INFO | FULL_IMAGE) == 0
    buf = C.create_string_buffer(data, len(data))
    lib.JxlDecoderSetInput(d, buf, len(data))
    lib.JxlDecoderCloseInput(d)
    fmt = Fmt(4, 0, 0, 0)
    frames, w, h, out = [], 0, 0, None
    try:
        while True:
            st = lib.JxlDecoderProcessInput(d)
            if st == BASIC_INFO:
                bi = (C.c_uint8 * 512)()
                assert lib.JxlDecoderGetBasicInfo(d, bi) == 0
                w = C.c_uint32.from_buffer(bi, 4).value
                h = C.c_uint32.from_buffer(bi, 8).value
            elif st == NEED_OUT:
                n = C.c_size_t()
                assert lib.JxlDecoderImageOutBufferSize(d, C.byref(fmt), C.byref(n)) == 0
                out = np.zeros((h, w, 4), np.float32)
                assert n.value == out.nbytes
                assert lib.JxlDecoderSetImageOutBuffer(d, C.byref(fmt), out.ctypes.data, out.nbytes) == 0
            elif st == FULL_IMAGE:
                frames.append(out)
            elif st == SUCCESS:
                return frames
            else:
                raise RuntimeError('libjxl: status %d' % st)
    finally:
        lib.JxlDecoderDestroy(d)


def to8(a):
    """Clamped to 0..1 and rounded half up to 8 bits (NaN gives 0)."""
    a = np.nan_to_num(np.asarray(a, np.float64), nan=0.0)
    return np.floor(np.clip(a, 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8)
