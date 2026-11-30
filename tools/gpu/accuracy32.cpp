// Accuracy of the f32 profile against the exact binary64 profile, op by op, at model-sized shapes with random data
// (std.gpu.25, ADR 1369). Prints the largest relative error (to the largest magnitude of the vector) of each op.
#include <cstdio>
#include <cmath>
#include <vector>
#include <random>
#include <algorithm>
using namespace std;
static mt19937_64 rng(5);
static double rnd(double s) { return ((double)(rng() % 2000001) / 1000000.0 - 1.0) * s; }
template <class A, class B> static double relerr(const vector<A> &a, const vector<B> &b) {
    double m = 0, e = 0; for (size_t i = 0; i < a.size(); i++) { m = max(m, fabs((double)b[i])); e = max(e, fabs((double)a[i] - (double)b[i])); } return e / m;
}
int main() {
    int n = 1536;
    { vector<double> x(n), w(n), y(n); vector<float> xf(n), wf(n), yf(n);
      for (int i = 0; i < n; i++) { x[i] = rnd(3) + (i % 97 == 0 ? 40 : 0); w[i] = rnd(2); xf[i] = x[i]; wf[i] = w[i]; }
      double ss = 0; float sf = 0; for (int i = 0; i < n; i++) { ss += x[i] * x[i]; sf = sf + xf[i] * xf[i]; }
      double k = 1 / sqrt(ss / n + 1e-6); float kf = 1.0f / sqrtf(sf / (float)n + 1e-6f);
      for (int i = 0; i < n; i++) { y[i] = x[i] * k * w[i]; yf[i] = xf[i] * kf * wf[i]; }
      printf("rmsnorm (1536, serial f32 sum): max relative error %.2e\n", relerr(yf, y)); }
    { int m = 8960; vector<double> g(m), u(m), o(m); vector<float> gf(m), uf(m), of(m);
      for (int i = 0; i < m; i++) { g[i] = rnd(8); u[i] = rnd(2); gf[i] = g[i]; uf[i] = u[i]; }
      for (int i = 0; i < m; i++) { o[i] = g[i] / (1 + exp(-g[i])) * u[i];
        float x = -gf[i]; float e; if (x >= 88) e = INFINITY; else if (x < -87) e = 0; else { float fx = floorf(x * 1.44269504088896341f + 0.5f); float r = x - fx * 0.693359375f; r = r - fx * -2.12194440e-4f; float z = r * r, y = 1.9875691500E-4f; y = y * r + 1.3981999507E-3f; y = y * r + 8.3334519073E-3f; y = y * r + 4.1665795894E-2f; y = y * r + 1.6666665459E-1f; y = y * r + 5.0000001201E-1f; y = y * z + r + 1.0f; e = ldexpf(y, (int)fx); }
        of[i] = gf[i] / (1.0f + e) * uf[i]; }
      printf("swiglu (8960): max relative error %.2e\n", relerr(of, o)); }
    { int rows = 4096, groups = 48; vector<double> a(rows), af(rows); vector<float> f(rows);
      for (int r = 0; r < rows; r++) { double acc = 0; float accf = 0;
        for (int g = 0; g < groups; g++) { long v = (long)rnd(2.5e6); double s = rnd(0.02), sx = rnd(0.004) + 0.0045, b = rnd(0.2), xs = rnd(30);
          acc += s * sx * (double)v + b * xs;
          float sf = s, sxf = sx, bf = b, xsf = xs; accf = accf + (sf * sxf * (float)v + bf * xsf); }
        a[r] = acc; f[r] = accf; }
      printf("fold (48 groups, MLX 3 planes): max relative error %.2e\n", relerr(f, a)); }
    { int T = 512, hd = 128; vector<double> q(hd), o(hd, 0.0); vector<float> qf(hd), of(hd, 0.f);
      vector<vector<double>> K(T, vector<double>(hd)), V(T, vector<double>(hd));
      for (int j = 0; j < hd; j++) { q[j] = rnd(1.5); qf[j] = q[j]; }
      for (int t = 0; t < T; t++) for (int j = 0; j < hd; j++) { K[t][j] = (double)(float)(_Float16)rnd(2); V[t][j] = (double)(float)(_Float16)rnd(1); }
      vector<double> s(T); vector<float> sf(T); double scale = 1 / sqrt((double)hd); float scalef = 1.0f / sqrtf((float)hd);
      for (int t = 0; t < T; t++) { double d = 0; float df = 0; for (int j = 0; j < hd; j++) { d += q[j] * K[t][j]; df = df + qf[j] * (float)K[t][j]; } s[t] = d * scale; sf[t] = df * scalef; }
      double mx = -1e300; float mxf = -1e30f; for (int t = 0; t < T; t++) { mx = max(mx, s[t]); mxf = max(mxf, sf[t]); }
      double sum = 0; float sumf = 0; vector<double> e(T); vector<float> ef(T);
      for (int t = 0; t < T; t++) { e[t] = exp(s[t] - mx); sum += e[t]; float x = sf[t] - mxf; float fx = floorf(x * 1.44269504088896341f + 0.5f); float r = x - fx * 0.693359375f; r = r - fx * -2.12194440e-4f; float z = r * r, y = 1.9875691500E-4f; y = y * r + 1.3981999507E-3f; y = y * r + 8.3334519073E-3f; y = y * r + 4.1665795894E-2f; y = y * r + 1.6666665459E-1f; y = y * r + 5.0000001201E-1f; y = y * z + r + 1.0f; ef[t] = ldexpf(y, (int)fx); sumf = sumf + ef[t]; }
      for (int j = 0; j < hd; j++) { double a = 0; float af = 0; for (int t = 0; t < T; t++) { a += e[t] / sum * V[t][j]; af = af + ef[t] / sumf * (float)V[t][j]; } o[j] = a; of[j] = af; }
      printf("attention (512 positions, head 128, serial f32 sums): max relative error %.2e\n", relerr(of, o)); }
}
