    // tile.h: threadgroup memory, this SIMD group's place in the tile and its accumulators
#if DN_COOP
    threadgroup half xs[DN_BM * DN_LD];
#if DN_PAIR
    threadgroup half ys[DN_BM * DN_LD];
#endif
    threadgroup half ws[DN_BN * DN_LD];
    // each SIMD group's 16 x 16 results
    threadgroup float cs[2048];
#else
    threadgroup float smem[DN_SMEM];
    threadgroup DN_XT *xs = (threadgroup DN_XT *)smem;
    threadgroup DN_WT *ws = (threadgroup DN_WT *)(smem + DN_XOFF);
#endif
#if DN_PLAIN
    int ty = int(tid) / 16;
    int tx = int(tid) % 16;
    float acc[DN_RM * DN_RN];
    // two short loops: one long one is not unrolled on CUDA, `acc` is then indexed in memory and all of it is 20 times slower
    for (int i = 0; i < DN_RM; i++)
        for (int j = 0; j < DN_RN; j++) acc[i * DN_RN + j] = 0.0f;
#elif DN_COOP
    int tm = DN_BM / 2 * (int(sg) / 4);
    int tn = DN_BN / 4 * (int(sg) % 4);
    coop_float16x16_acc acc[DN_CM][DN_CN];
    for (int i = 0; i < DN_CM; i++)
        for (int j = 0; j < DN_CN; j++) acc[i][j] = coop_float16x16_acc(0.0f);
#else
    int tm = 8 * (int(sg) / DN_WN);
    int tn = 8 * (int(sg) % DN_WN);
    simdgroup_float8x8 acc[DN_TM][DN_TN];
    for (int i = 0; i < DN_TM; i++)
        for (int j = 0; j < DN_TN; j++) acc[i][j] = simdgroup_float8x8(0.0f);
#if !DN_SG
    // this lane's two numbers of an 8 x 8 fragment: row `fm`, columns `fn` and `fn + 1`
    int qid = int(lane) / 4;
    int fm = (qid & 4) + (int(lane) / 2) % 4;
    int fn = (qid & 2) * 2 + (int(lane) % 2) * 2;
#endif
#endif
