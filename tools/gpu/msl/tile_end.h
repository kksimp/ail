    // tile.h: DN_PUT(t, r, s) for every token `t` and row `r` of the tile inside `ntok` and `rows`, `s` its sum
#if DN_PLAIN
    for (int i = 0; i < DN_RM; i++) {
        int t = t0 + ty + 16 * i;
        for (int j = 0; j < DN_RN; j++) {
            int r = r0 + tx + 16 * j;
            if (t < ntok && r < rows) {
                DN_PUT(t, r, acc[i * DN_RN + j]);
            }
        }
    }
#elif DN_COOP
    // one matrix at a time through the SIMD group's own memory, so a tile's results need not fit it
    for (int i = 0; i < DN_CM; i++)
        for (int j = 0; j < DN_CN; j++) {
            coop_store(acc[i][j], cs + int(sg) * 256, 16, 0);
            simdgroup_barrier(mem_flags::mem_threadgroup);
            for (int q = 0; q < 8; q++) {
                int e = int(lane) + 32 * q;
                int t = t0 + tm + 16 * i + e / 16;
                int r = r0 + tn + 16 * j + e % 16;
                if (t < ntok && r < rows) {
                    DN_PUT(t, r, cs[int(sg) * 256 + e]);
                }
            }
            simdgroup_barrier(mem_flags::mem_threadgroup);
        }
#elif DN_SG
    threadgroup_barrier(mem_flags::mem_threadgroup);
    for (int i = 0; i < DN_TM; i++)
        for (int j = 0; j < DN_TN; j++)
            simdgroup_store(acc[i][j], smem + (tm + 8 * DN_WM * i) * DN_BN + tn + 8 * DN_WN * j, DN_BN);
    threadgroup_barrier(mem_flags::mem_threadgroup);
    for (int e = int(tid); e < DN_BM * DN_BN; e += 128) {
        int t = t0 + e / DN_BN;
        int r = r0 + e % DN_BN;
        if (t < ntok && r < rows) {
            DN_PUT(t, r, smem[e]);
        }
    }
#else
    // unrolled in full, so `acc` is never indexed by a variable (see gemmx.h)
    DN_UNROLL
    for (int i = 0; i < DN_TM; i++) {
        int t = t0 + tm + 8 * DN_WM * i + fm;
        if (t >= ntok) continue;
        DN_UNROLL
        for (int j = 0; j < DN_TN; j++) {
            int r = r0 + tn + 8 * DN_WN * j + fn;
            float2 s = reinterpret_cast<thread float2 &>(acc[i][j].thread_elements());
            if (r < rows) {
                DN_PUT(t, r, s.x);
            }
            if (r + 1 < rows) {
                DN_PUT(t, r + 1, s.y);
            }
        }
    }
#endif
