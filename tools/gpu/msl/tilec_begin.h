    // tile_begin.h with DN_COOP
    threadgroup half xs[DN_BM * DN_LD];
#if DN_SPLIT
    threadgroup half xr[DN_BM * DN_LD];
#endif
    threadgroup half ws[DN_BN * DN_LD];
    // each SIMD group's 16 x 16 results
    threadgroup float cs[2048];
    int tm = DN_BM / 2 * (int(sg) / 4);
    int tn = DN_BN / 4 * (int(sg) % 4);
    coop_float16x16_acc acc[DN_CM][DN_CN];
    for (int i = 0; i < DN_CM; i++)
        for (int j = 0; j < DN_CN; j++) acc[i][j] = coop_float16x16_acc(0.0f);
