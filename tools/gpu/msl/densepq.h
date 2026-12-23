// std.gpu.71 (std.gpu.dense): the packed product of densep.h over GGUF Q8_0 weights, kept in 8 bits (kksimp/ail#2901, #3001).
// Metal only; dense.h includes it where DN_SG is 0.
//
// A Q8_0 matrix is rows of `cols / 32` blocks of 34 bytes: a half `d`, then 32 i8 `q`; a weight is d * q, exact in f32.
// The packed matrix takes the same bytes: strips of 32 rows, the last one filled with zeros; in a strip, a record of 1,088
// bytes for every 32 columns: the 32 rows' `d` for those columns, then four groups of 8 columns, each the four transposed
// 8 x 8 fragments of the strip's 4 x 8 rows, a fragment's 32 pairs of i8 in the order of the lanes that hold them.

// buffers: 0 the Q8_0 matrix from byte `wat`, 1 the packed one, written from byte `at`; `n` its bytes, one a thread
kernel void dense_pack_q8(
    device const uchar *w [[buffer(0)]],
    device uchar *o [[buffer(1)]],
    constant int &rows [[buffer(2)]],
    constant int &cols [[buffer(3)]],
    constant int &wat [[buffer(4)]],
    constant int &at [[buffer(5)]],
    constant int &n [[buffer(6)]],
    uint i [[thread_position_in_grid]]) {
    if (int(i) >= n) return;
    int blocks = cols / 32;
    int rec = int(i) / 1088;
    int b = int(i) % 1088;
    int strip = rec / blocks;
    int blk = rec % blocks;
    // the byte of row `r`'s block: 0 and 1 its `d`, 2 + k its column k
    int r = strip * 32 + b / 2;
    int from = b % 2;
    if (b >= 64) {
        int q = b - 64;
        int lane = q / 2 % 32;
        int f = q / 64;
        r = strip * 32 + f % 4 * 8 + (lane / 4 & 2) * 2 + lane % 2 * 2 + q % 2;
        from = 2 + f / 4 * 8 + (lane / 4 & 4) + lane / 2 % 4;
    }
    uchar v = uchar(0);
    if (r < rows) v = w[long(wat) + (long(r) * long(blocks) + long(blk)) * 34L + long(from)];
    o[long(at) + long(i)] = v;
}

// Buffers and constants as `dense_gemm`, but the weights are a packed Q8_0 matrix from byte `wat` (even), and `cols` is a
// multiple of 32. A threadgroup is one SIMD group making 32 tokens by 32 rows, as `dense_packed`.
kernel void dense_packed_q8(
    device const uchar *w [[buffer(0)]],
    device const float *x [[buffer(1)]],
    device const float *bias [[buffer(2)]],
    device float *out [[buffer(3)]],
    constant int &rows [[buffer(4)]],
    constant int &cols [[buffer(5)]],
    constant int &ntok [[buffer(6)]],
    constant int &wat [[buffer(7)]],
    constant int &hasb [[buffer(8)]],
    constant int &ostride [[buffer(9)]],
    constant int &obase [[buffer(10)]],
    constant int &add [[buffer(11)]],
    uint tg [[threadgroup_position_in_grid]],
    uint lane [[thread_index_in_simdgroup]]) {
    int fm = (int(lane) / 4 & 4) + int(lane) / 2 % 4;
    int fn = (int(lane) / 4 & 2) * 2 + int(lane) % 2 * 2;
    int nrt = (rows + 31) / 32;
    int r0 = int(tg) % nrt * 32;
    int t0 = int(tg) / nrt * 32;
    int blocks = cols / 32;
    simdgroup_float8x8 acc[4][4];
    DN_UNROLL
    for (int i = 0; i < 4; i++) {
        DN_UNROLL
        for (int j = 0; j < 4; j++) acc[i][j] = simdgroup_float8x8(0.0f);
    }
    device const uchar *rp = w + (long(wat) + long(r0 / 32) * long(blocks) * 1088L);
    device const float *xp = x + (long(t0 + fm) * long(cols) + long(fn));
    int left = ntok - (t0 + fm);
    for (int blk = 0; blk < blocks; blk++) {
        // this lane's two rows of each fragment, their `d` for these 32 columns
        float2 d[4];
        DN_UNROLL
        for (int j = 0; j < 4; j++) d[j] = float2(*(device const packed_half2 *)(rp + 2 * (8 * j + fn)));
        device const uchar *wp = rp + 64 + 2 * int(lane);
        DN_UNROLL
        for (int c = 0; c < 4; c++) {
            simdgroup_float8x8 a[4];
            simdgroup_float8x8 b[4];
            DN_UNROLL
            for (int i = 0; i < 4; i++) {
                float2 v = float2(0.0f, 0.0f);
                if (8 * i < left) v = float2(*(device const packed_float2 *)(xp + long(i) * long(8 * cols) + long(blk * 32 + c * 8)));
                reinterpret_cast<thread float2 &>(a[i].thread_elements()) = v;
            }
            DN_UNROLL
            for (int j = 0; j < 4; j++) {
                float2 q = float2(*(device const packed_char2 *)(wp + (c * 4 + j) * 64));
                reinterpret_cast<thread float2 &>(b[j].thread_elements()) = q * d[j];
            }
            DN_UNROLL
            for (int i = 0; i < 4; i++) {
                DN_UNROLL
                for (int j = 0; j < 4; j++) simdgroup_multiply_accumulate(acc[i][j], a[i], b[j], acc[i][j]);
            }
        }
        rp += 1088;
    }
    DN_UNROLL
    for (int i = 0; i < 4; i++) {
        int t = t0 + 8 * i + fm;
        if (t >= ntok) continue;
        DN_UNROLL
        for (int j = 0; j < 4; j++) {
            int r = r0 + 8 * j + fn;
            float2 s = reinterpret_cast<thread float2 &>(acc[i][j].thread_elements());
            if (r < rows) {
                DN_PUT(t, r, s.x);
            }
            if (r + 1 < rows) {
                DN_PUT(t, r + 1, s.y);
            }
        }
    }
}
