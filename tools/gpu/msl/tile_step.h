        // tile.h: the step's activations `u` and weights `v` into the tiles, then its products
#if DN_PLAIN
        // number `i` of column `c` at c * DN_PX + i, so that a SIMD group's stores and loads each touch different banks
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (int q = 0; q < DN_NX; q++) {
            int e = int(tid) + DN_NT * q;
            int at = e % DN_KV * 4 * DN_PX + e / DN_KV;
            if (e < DN_BM * DN_KV) {
                xs[at] = u[q].x;
                xs[at + DN_PX] = u[q].y;
                xs[at + 2 * DN_PX] = u[q].z;
                xs[at + 3 * DN_PX] = u[q].w;
            }
        }
        for (int q = 0; q < DN_NW; q++) {
            int e = int(tid) * DN_NW + q;
            int at = e % DN_KV * 4 * DN_PW + e / DN_KV;
            if (DN_WIN(e)) {
                ws[at] = v[q].x;
                ws[at + DN_PW] = v[q].y;
                ws[at + 2 * DN_PW] = v[q].z;
                ws[at + 3 * DN_PW] = v[q].w;
            }
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (int c = 0; c < DN_KV * 4; c++) {
            float a[DN_RM];
            float b[DN_RN];
            for (int i = 0; i < DN_RM; i++) a[i] = xs[c * DN_PX + ty + 16 * i];
            for (int j = 0; j < DN_RN; j++) b[j] = ws[c * DN_PW + tx + 16 * j];
            for (int i = 0; i < DN_RM; i++)
                for (int j = 0; j < DN_RN; j++) acc[i * DN_RN + j] = fma(a[i], b[j], acc[i * DN_RN + j]);
        }
#elif DN_COOP
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (int q = 0; q < DN_NX; q++) {
            int e = int(tid) + DN_NT * q;
            int at = e / DN_KV * DN_LD + e % DN_KV * 4;
            if (e < DN_BM * DN_KV) {
                xs[at] = half(u[q].x);
                xs[at + 1] = half(u[q].y);
                xs[at + 2] = half(u[q].z);
                xs[at + 3] = half(u[q].w);
#if DN_PAIR
                ys[at] = half(u[q].x - float(half(u[q].x)));
                ys[at + 1] = half(u[q].y - float(half(u[q].y)));
                ys[at + 2] = half(u[q].z - float(half(u[q].z)));
                ys[at + 3] = half(u[q].w - float(half(u[q].w)));
#endif
            }
        }
        for (int q = 0; q < DN_NW; q++) {
            int e = int(tid) * DN_NW + q;
            int at = e / DN_KV * DN_LD + e % DN_KV * 4;
            ws[at] = half(v[q].x);
            ws[at + 1] = half(v[q].y);
            ws[at + 2] = half(v[q].z);
            ws[at + 3] = half(v[q].w);
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (int kk = 0; kk < DN_KV * 4; kk += 16) {
            coop_half16x16_a a[DN_CM];
            coop_half16x16_b bm[DN_CN];
            for (int i = 0; i < DN_CM; i++) coop_load(a[i], xs + (tm + 16 * i) * DN_LD + kk, DN_LD, 0);
            // the tile's rows are the columns of the product's right side
            for (int j = 0; j < DN_CN; j++) coop_load(bm[j], ws + (tn + 16 * j) * DN_LD + kk, DN_LD, 1);
            for (int i = 0; i < DN_CM; i++)
                for (int j = 0; j < DN_CN; j++) coop_multiply_accumulate(acc[i][j], a[i], bm[j], acc[i][j]);
#if DN_PAIR
            for (int i = 0; i < DN_CM; i++) coop_load(a[i], ys + (tm + 16 * i) * DN_LD + kk, DN_LD, 0);
            for (int i = 0; i < DN_CM; i++)
                for (int j = 0; j < DN_CN; j++) coop_multiply_accumulate(acc[i][j], a[i], bm[j], acc[i][j]);
#endif
        }
#else
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (int q = 0; q < DN_NX; q++) {
            int e = int(tid) + 128 * q;
            if (e < DN_BM * 8) *(threadgroup DN_XT4 *)(xs + e / 8 * DN_LD + e % 8 * 4) = DN_XT4(u[q]);
        }
        for (int q = 0; q < DN_NW; q++) {
            int e = int(tid) * DN_NW + q;
            *(threadgroup DN_WT4 *)(ws + e / 8 * DN_LD + e % 8 * 4) = DN_WT4(v[q]);
        }
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (int kk = 0; kk < 32; kk += 8) {
            DN_FM a[DN_TM];
            DN_FM bm[DN_TN];
#if DN_SG
            for (int i = 0; i < DN_TM; i++) simdgroup_load(a[i], xs + (tm + 8 * DN_WM * i) * DN_LD + kk, DN_LD);
            for (int j = 0; j < DN_TN; j++) simdgroup_load(bm[j], ws + (tn + 8 * DN_WN * j) * DN_LD + kk, DN_LD, ulong2(0, 0), true);
#else
            simdgroup_barrier(mem_flags::mem_none);
            for (int i = 0; i < DN_TM; i++) {
                threadgroup const DN_XT *ap = xs + (tm + 8 * DN_WM * i + fm) * DN_LD + kk + fn;
                reinterpret_cast<thread float2 &>(a[i].thread_elements()) = float2(float(ap[0]), float(ap[1]));
            }
            simdgroup_barrier(mem_flags::mem_none);
            // element (fm, fn + e) of the transposed weights is row `fn + e`, column `fm` of the tile
            for (int j = 0; j < DN_TN; j++) {
                threadgroup const DN_WT *bp = ws + (tn + 8 * DN_WN * j + fn) * DN_LD + kk + fm;
                reinterpret_cast<thread float2 &>(bm[j].thread_elements()) = float2(float(bp[0]), float(bp[DN_LD]));
            }
            simdgroup_barrier(mem_flags::mem_none);
#endif
            for (int i = 0; i < DN_TM; i++)
                for (int j = 0; j < DN_TN; j++) simdgroup_multiply_accumulate(acc[i][j], a[i], bm[j], acc[i][j]);
        }
#endif
