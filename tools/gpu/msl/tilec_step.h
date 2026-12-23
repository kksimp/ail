        // tile_step.h with DN_COOP: `u` and `v` to the tile, then the products
        threadgroup_barrier(mem_flags::mem_threadgroup);
        for (int q = 0; q < DN_NX; q++) {
            int e = int(tid) + DN_NT * q;
            int at = e / DN_KV * DN_LD + e % DN_KV * 4;
            if (e < DN_BM * DN_KV) {
#if DN_SPLIT
                // the high half by its bits, as in densec.h: a driver may take `float(half(x))` for `x`, and the rest would be 0
                float4 f = as_type<float4>(as_type<uint4>(u[q]) & uint4(0xFFFFE000u));
                half4 l = half4(u[q] - f);
                xr[at] = l.x;
                xr[at + 1] = l.y;
                xr[at + 2] = l.z;
                xr[at + 3] = l.w;
#else
                float4 f = u[q];
#endif
                half4 h = half4(f);
                xs[at] = h.x;
                xs[at + 1] = h.y;
                xs[at + 2] = h.z;
                xs[at + 3] = h.w;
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
#if DN_SPLIT
            for (int i = 0; i < DN_CM; i++) coop_load(a[i], xr + (tm + 16 * i) * DN_LD + kk, DN_LD, 0);
            for (int i = 0; i < DN_CM; i++)
                for (int j = 0; j < DN_CN; j++) coop_multiply_accumulate(acc[i][j], a[i], bm[j], acc[i][j]);
#endif
        }
