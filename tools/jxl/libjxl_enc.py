"""Calls libjxl's public encoder API through ctypes (the libjxl that imagecodecs ships), to set the
frame options imagecodecs does not expose: progressive passes, LF frames, resampling, noise. The
library is the oracle only (ADR 1546); this is the documented API, nothing of its source."""
import ctypes as C, glob, numpy as np
import os, imagecodecs
_libs = os.path.join(os.path.dirname(imagecodecs.__file__), os.pardir, 'imagecodecs.libs')
lib = C.CDLL(sorted(glob.glob(os.path.join(_libs, 'libjxl-*.so*')))[0])
lib.JxlEncoderCreate.restype = C.c_void_p
lib.JxlEncoderFrameSettingsCreate.restype = C.c_void_p
lib.JxlEncoderFrameSettingsCreate.argtypes = [C.c_void_p, C.c_void_p]
lib.JxlEncoderFrameSettingsSetOption.argtypes = [C.c_void_p, C.c_int, C.c_int64]
lib.JxlEncoderFrameSettingsSetFloatOption.argtypes = [C.c_void_p, C.c_int, C.c_float]
lib.JxlEncoderSetFrameDistance.argtypes = [C.c_void_p, C.c_float]
lib.JxlEncoderSetBasicInfo.argtypes = [C.c_void_p, C.c_void_p]
lib.JxlEncoderSetColorEncoding.argtypes = [C.c_void_p, C.c_void_p]
lib.JxlEncoderAddImageFrame.argtypes = [C.c_void_p, C.c_void_p, C.c_void_p, C.c_size_t]
lib.JxlEncoderCloseInput.argtypes = [C.c_void_p]
lib.JxlEncoderProcessOutput.argtypes = [C.c_void_p, C.POINTER(C.c_void_p), C.POINTER(C.c_size_t)]
lib.JxlEncoderDestroy.argtypes = [C.c_void_p]
lib.JxlColorEncodingSetToSRGB.argtypes = [C.c_void_p, C.c_int]
lib.JxlEncoderInitBasicInfo.argtypes = [C.c_void_p]
EFFORT, DSPEED, RESAMPLING, PHOTON_NOISE, NOISE, DOTS, PATCHES, EPF, GABORISH, MODULAR = 0, 1, 2, 5, 6, 7, 8, 9, 10, 11
EC_RESAMPLING, ALREADY_DOWNSAMPLED = 3, 4
RESPONSIVE, PROGRESSIVE_AC, QPROGRESSIVE_AC, PROGRESSIVE_DC = 16, 17, 18, 19

class Fmt(C.Structure):
    _fields_ = [('n', C.c_uint32), ('t', C.c_int), ('e', C.c_int), ('a', C.c_size_t)]

def encode(a, distance=1.0, opts=(), fopts=(), ups_modes=(), lossless=False, scale=1, icc=None,
           original=None):
    # float32 and float16 arrays are written as floating-point samples (32 bits with an 8-bit
    # exponent, 16 with 5); anything else as 8 bits. original: lossy in the image's own colour
    # space (uses_original_profile), not XYB; it defaults to `lossless`.
    fl = {np.dtype(np.float32): (32, 8, 0), np.dtype(np.float16): (16, 5, 5)}.get(np.asarray(a).dtype)
    a = np.ascontiguousarray(a, np.asarray(a).dtype if fl else np.uint8)
    h, w = a.shape[:2]; nc = 1 if a.ndim == 2 else a.shape[2]
    bits, ebits, dtype = fl or (8, 0, 2)
    enc = lib.JxlEncoderCreate(None)
    bi = (C.c_uint8 * 512)(); lib.JxlEncoderInitBasicInfo(bi)
    u32 = lambda off, v: C.c_uint32.from_buffer(bi, off).__setattr__('value', v)
    u32(4, w * scale); u32(8, h * scale);  # scale: frames given already downsampled
    u32(12, bits); u32(16, ebits); u32(36, int(lossless if original is None else original)); u32(52, min(nc, 3))
    if nc == 4: u32(56, 1); u32(60, bits); u32(64, ebits)  # one extra channel: alpha
    assert lib.JxlEncoderSetBasicInfo(enc, bi) == 0, 'basic info'
    if icc is not None:
        lib.JxlEncoderSetICCProfile.argtypes = [C.c_void_p, C.c_char_p, C.c_size_t]
        assert lib.JxlEncoderSetICCProfile(enc, icc, len(icc)) == 0, 'icc'
    else:
        ce = (C.c_uint8 * 256)(); lib.JxlColorEncodingSetToSRGB(ce, int(nc == 1))
        assert lib.JxlEncoderSetColorEncoding(enc, ce) == 0, 'colour'
    lib.JxlEncoderSetUpsamplingMode.argtypes = [C.c_void_p, C.c_int64, C.c_int64]
    for f, m in ups_modes: assert lib.JxlEncoderSetUpsamplingMode(enc, f, m) == 0, ('ups mode', f)
    fs = lib.JxlEncoderFrameSettingsCreate(enc, None)
    for k, v in opts: assert lib.JxlEncoderFrameSettingsSetOption(fs, k, v) == 0, ('opt', k)
    for k, v in fopts: assert lib.JxlEncoderFrameSettingsSetFloatOption(fs, k, v) == 0, ('fopt', k)
    if lossless:
        lib.JxlEncoderSetFrameLossless.argtypes = [C.c_void_p, C.c_int]
        assert lib.JxlEncoderSetFrameLossless(fs, 1) == 0
    else:
        assert lib.JxlEncoderSetFrameDistance(fs, distance) == 0
    pf = Fmt(nc, dtype, 0, 0)
    buf = a.tobytes()
    assert lib.JxlEncoderAddImageFrame(fs, C.byref(pf), buf, len(buf)) == 0, 'frame'
    lib.JxlEncoderCloseInput(enc)
    out = bytearray(); chunk = 1 << 20
    while True:
        b = (C.c_uint8 * chunk)(); p = C.c_void_p(C.addressof(b)); n = C.c_size_t(chunk)
        st = lib.JxlEncoderProcessOutput(enc, C.byref(p), C.byref(n))
        out += bytes(b)[:chunk - n.value]
        if st != 2: break
    lib.JxlEncoderDestroy(enc)
    assert st == 0, ('process', st)
    return bytes(out)

