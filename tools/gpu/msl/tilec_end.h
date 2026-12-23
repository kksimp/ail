    // tile_end.h with DN_COOP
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
