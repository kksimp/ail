#!/usr/bin/env python3
"""Expected output of tests/cases/av1_headers.ail, from FFmpeg's trace_headers filter.

    python3 tools/avif/headers_golden.py tests/data/av1/*.obu > tests/cases/av1_headers.out

For each AV1 stream it runs `ffmpeg -i X -c copy -bsf:v trace_headers`, reads the syntax
elements the parser traced, and prints the fields std.image.av1 keeps, in the order the test
prints them. A field the stream does not code takes the value the AV1 specification gives it.
The streams were made by libaom through FFmpeg (see tools/avif/headers_fixtures.sh); FFmpeg's
parser is the oracle, not the AIL code.
"""

import re
import subprocess
import sys
import os


def trace(path):
    r = subprocess.run(
        ["ffmpeg", "-hide_banner", "-y", "-i", path, "-c", "copy", "-bsf:v", "trace_headers", "-f", "null", "-"],
        capture_output=True,
        text=True,
    )
    rows = []
    for line in r.stderr.split("\n"):
        m = re.match(r"\[trace_headers @ [^\]]*\] (\d+)\s+(\S+)\s+([01]*) = (-?\d+)$", line)
        if m:
            rows.append((int(m.group(1)), m.group(2), len(m.group(3)), int(m.group(4))))
        elif "] Frame Header" in line or "] Sequence Header" in line or "] Tile Group" in line:
            rows.append((-1, line.split("] ")[-1].strip(), 0, 0))
    return rows


def leb(data, i):
    v = 0
    for k in range(8):
        b = data[i + k]
        v |= (b & 127) << (7 * k)
        if not b & 128:
            return v, i + k + 1
    raise ValueError


def obus(data):
    i = 0
    out = []
    while i < len(data):
        t = (data[i] >> 3) & 15
        ext = (data[i] >> 2) & 1
        start = i
        i += 1 + ext
        size, i = leb(data, i)
        out.append((t, i, size, start))
        i += size
    return out


def fields(path):
    rows = trace(path)
    # Elements of the first sequence header and the first frame header.
    seq = {}
    frame = {}
    cur = None
    frame_end_bit = 0
    for pos, name, width, val in rows:
        if pos == -1:
            if name == "Sequence Header":
                cur = seq if not seq else {}
            elif name == "Frame Header":
                cur = frame if not frame else {}
            else:
                cur = None
            continue
        if cur is None:
            continue
        if cur is frame and name != "zero_bit":
            frame_end_bit = max(frame_end_bit, pos + width)
        cur[name] = val
    data = open(path, "rb").read()
    o = obus(data)
    frame_obu = [x for x in o if x[0] in (3, 6)][0]
    body, size, start = frame_obu[1], frame_obu[2], frame_obu[3]
    # Trace positions count bits from the start of the OBU, header included.
    hdr = (frame_end_bit + 7) // 8 - (body - start)
    out = []
    p = lambda k, v: out.append(f"{k} = {v}")
    profile = seq["seq_profile"]
    mono = seq.get("mono_chrome", 0)
    p("seq_profile", profile)
    p("still_picture", seq["still_picture"])
    p("reduced_still", seq["reduced_still_picture_header"])
    p("max_width", seq["max_frame_width_minus_1"] + 1)
    p("max_height", seq["max_frame_height_minus_1"] + 1)
    for k, n in [("sb128", "use_128x128_superblock"), ("filter_intra", "enable_filter_intra"), ("intra_edge", "enable_intra_edge_filter"), ("superres", "enable_superres"), ("cdef", "enable_cdef"), ("restoration", "enable_restoration")]:
        p(k, seq[n])
    p("bit_depth", 12 if seq.get("twelve_bit", 0) else (10 if seq["high_bitdepth"] else 8))
    p("mono", mono)
    ss = 0 if profile == 1 else 1
    p("subsampling", f"{ss}{ss}")
    p("separate_uv_delta_q", seq.get("separate_uv_delta_q", 0))
    p("film_grain_present", seq["film_grain_params_present"])
    p("frame_type", frame.get("frame_type", 0))
    p("base_q_idx", frame["base_q_idx"])
    p("using_qmatrix", frame["using_qmatrix"])
    p("qm", f"{frame.get('qm_y', 15)} {frame.get('qm_u', 15)} {frame.get('qm_v', frame.get('qm_u', 15))}")
    p("segmentation_enabled", frame["segmentation_enabled"])
    p("delta_q_present", frame.get("delta_q_present", 0))
    p("delta_lf_present", frame.get("delta_lf_present", 0))
    p("lf_level", " ".join(str(frame.get(f"loop_filter_level[{i}]", 0)) for i in range(4)))
    p("lf_sharpness", frame.get("loop_filter_sharpness", 0))
    p("lf_delta_enabled", frame.get("loop_filter_delta_enabled", 0))
    p("cdef_damping", frame.get("cdef_damping_minus_3", 0) + 3 if "cdef_damping_minus_3" in frame else 3)
    p("cdef_bits", frame.get("cdef_bits", 0))
    for k, n in [("cdef_y_pri", "cdef_y_pri_strength[0]"), ("cdef_y_sec", "cdef_y_sec_strength[0]"), ("cdef_uv_pri", "cdef_uv_pri_strength[0]"), ("cdef_uv_sec", "cdef_uv_sec_strength[0]")]:
        p(k, frame.get(n, 0))
    remap = [0, 3, 1, 2]
    p("lr_type", " ".join(str(remap[frame[f"lr_type[{i}]"]]) if f"lr_type[{i}]" in frame else "0" for i in range(3)))
    p("tx_mode", frame.get("tx_mode", 0))
    p("reduced_tx_set", frame.get("reduced_tx_set", 0))
    p("tile_log2", f"{frame.get('tile_cols_log2', 0)} {frame.get('tile_rows_log2', 0)}")
    p("tile_off", body + hdr)
    p("tile_len", size - hdr)
    return out


def main():
    for path in sys.argv[1:]:
        print(f"== {os.path.basename(path)}")
        print("\n".join(fields(path)))


if __name__ == "__main__":
    main()
