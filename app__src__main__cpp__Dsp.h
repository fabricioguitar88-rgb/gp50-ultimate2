// Motor DSP do GP-50 Ultimate. Sem dependência de Android: compila e testa no PC.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>
namespace gp {
constexpr float kPi = 3.14159265358979f;
inline float fl(float x) { return std::fabs(x) < 1e-15f ? 0.f : x; }  // anti-denormal
struct Smooth {
  float v = 0, t = 0, a = .001f;
  void tc(float ms, float sr) { a = 1.f - std::exp(-1.f / (ms * .001f * sr)); }
  float next() { v += a * (t - v); return v; }
};
enum BType { HP, LS, PK, HS, LP };
struct Biquad {  // RBJ cookbook; mantém o estado ao trocar coeficientes (sem clique)
  float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
  void set(BType t, float f, float g, float q, float sr) {
    f = std::min(f, sr * .45f);
    const float w = 2 * kPi * f / sr, c = std::cos(w), s = std::sin(w), al = s / (2 * q), A = std::pow(10.f, g / 40.f);
    float B0, B1, B2, A0, A1, A2;
    switch (t) {
      case HP: B0 = (1 + c) / 2; B1 = -(1 + c); B2 = B0; A0 = 1 + al; A1 = -2 * c; A2 = 1 - al; break;
      case LP: B0 = (1 - c) / 2; B1 = 1 - c; B2 = B0; A0 = 1 + al; A1 = -2 * c; A2 = 1 - al; break;
      case PK: B0 = 1 + al * A; B1 = -2 * c; B2 = 1 - al * A; A0 = 1 + al / A; A1 = -2 * c; A2 = 1 - al / A; break;
      case LS: { float sA = 2 * std::sqrt(A) * al;
        B0 = A * ((A + 1) - (A - 1) * c + sA); B1 = 2 * A * ((A - 1) - (A + 1) * c); B2 = A * ((A + 1) - (A - 1) * c - sA);
        A0 = (A + 1) + (A - 1) * c + sA; A1 = -2 * ((A - 1) + (A + 1) * c); A2 = (A + 1) + (A - 1) * c - sA; break; }
      default: { float sA = 2 * std::sqrt(A) * al;
        B0 = A * ((A + 1) + (A - 1) * c + sA); B1 = -2 * A * ((A - 1) + (A + 1) * c); B2 = A * ((A + 1) + (A - 1) * c - sA);
        A0 = (A + 1) - (A - 1) * c + sA; A1 = 2 * ((A - 1) - (A + 1) * c); A2 = (A + 1) - (A - 1) * c - sA; }
    }
    b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
  }
  float run(float x) { float y = b0 * x + z1; z1 = fl(b1 * x - a1 * y + z2); z2 = fl(b2 * x - a2 * y); return y; }
};
struct Delay {  // buffer nunca é zerado fora do init: é isso que preserva as repetições
  std::vector<float> buf; int w = 0; float lp = 0, lc = .4f;
  void init(float sr) { buf.assign((int)(sr * 2.f) + 4, 0.f); w = 0; lp = 0; lc = 1.f - std::exp(-2 * kPi * 3500.f / sr); }
  float run(float in, float tS, float fb) {
    const int N = (int)buf.size(); float r = w - tS; while (r < 0) r += N;
    int i0 = (int)r, i1 = i0 + 1 >= N ? 0 : i0 + 1; float fr = r - i0;
    float y = buf[i0] * (1 - fr) + buf[i1] * fr; lp = fl(lp + lc * (y - lp));
    buf[w] = in + lp * fb; if (++w >= N) w = 0; return lp;
  }
};
struct Comb { std::vector<float> b; int i = 0; float st = 0;
  void init(int n) { b.assign(n, 0.f); i = 0; st = 0; }
  float run(float x, float fb, float d) { float y = b[i]; st = fl(y * (1 - d) + st * d); b[i] = x + st * fb; if (++i >= (int)b.size()) i = 0; return y; } };
struct AP { std::vector<float> b; int i = 0;
  void init(int n) { b.assign(n, 0.f); i = 0; }
  float run(float x) { float y = b[i]; b[i] = x + y * .5f; if (++i >= (int)b.size()) i = 0; return y - x; } };
struct Reverb {  // Freeverb estéreo; ao fechar o envio, a cauda continua sozinha
  Comb c[2][8]; AP a[2][4];
  void init(float sr) {
    static const int ct[8] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617}, at[4] = {556, 441, 341, 225};
    const float k = sr / 44100.f;
    for (int ch = 0; ch < 2; ch++) { const int sp = ch * (int)(23 * k);
      for (int j = 0; j < 8; j++) c[ch][j].init((int)(ct[j] * k) + sp);
      for (int j = 0; j < 4; j++) a[ch][j].init((int)(at[j] * k) + sp); }
  }
  void run(float in, float& l, float& r) {
    const float x = in * .015f; float o[2];
    for (int ch = 0; ch < 2; ch++) { float s = 0;
      for (int j = 0; j < 8; j++) s += c[ch][j].run(x, .84f, .2f);
      for (int j = 0; j < 4; j++) s = a[ch][j].run(s);
      o[ch] = s * 3.f; }
    l = o[0]; r = o[1];
  }
};
class Engine {
 public:
  void setLive(int drive, bool delay, bool boost, float rev, float dt, float fb) {
    pDrive = drive; pDelay = delay; pBoost = boost; pRev = rev; pDt = dt; pFb = fb;
  }
  void setEq(bool on, float outDb, const float* f, const float* g, const float* q) {
    for (int i = 0; i < 6; i++) { ef[i] = f[i]; eg[i] = g[i]; eqq[i] = q[i]; }
    eqOn = on; eqOutDb = outDb; ver++;
  }
  void init(float sampleRate) {
    sr = sampleRate; dly.init(sr); rev.init(sr);
    for (Smooth* s : {&g0, &g1, &g2, &bst, &dS, &rS, &fbS, &eqW, &og}) s->tc(15, sr);
    dtS.tc(250, sr); load(); for (Smooth* s : {&g0, &g1, &g2, &bst, &dS, &rS, &fbS, &eqW, &og, &dtS}) s->v = s->t;
    seen = -1; updEq();
  }
  void process(const float* in, float* L, float* R, int n) {
    load(); if (ver.load() != seen) updEq();
    for (int i = 0; i < n; i++) {
      const float x = in[i];
      float d = x * g0.next() + std::tanh(4 * x) / std::tanh(4.f) * g1.next() + std::tanh(26 * x) / std::tanh(26.f) * g2.next();
      float bus = d * bst.next();
      float dw = dly.run(bus * dS.next(), std::max(2.f, dtS.next()), fbS.next());
      float rl, rr; rev.run(bus * rS.next(), rl, rr);
      float m = bus + dw * .55f, l = m + rl * .8f, r = m + rr * .8f, el = l, er = r;
      for (int b = 0; b < 6; b++) { el = eL[b].run(el); er = eR[b].run(er); }  // roda sempre: sem clique no bypass
      float w = eqW.next(), g = og.next();
      L[i] = lim((l * (1 - w) + el * w) * g); R[i] = lim((r * (1 - w) + er * w) * g);
    }
  }
 private:
  static float lim(float x) { float a = std::fabs(x); if (!(a == a)) return 0.f; if (a <= .8f) return x; float y = .8f + .2f * std::tanh((a - .8f) / .2f); return x < 0 ? -y : y; }
  void load() {
    int dr = pDrive; g0.t = dr == 0; g1.t = dr == 1 ? .75f : 0; g2.t = dr == 2 ? .42f : 0;
    bst.t = pBoost ? 1.8f : 1.f; dS.t = pDelay ? .8f : 0.f; rS.t = pRev; fbS.t = pFb; dtS.t = pDt * sr;
    eqW.t = eqOn ? 1.f : 0.f; og.t = std::pow(10.f, eqOutDb / 20.f);
  }
  void updEq() {
    static const BType ty[6] = {HP, LS, PK, PK, HS, LP}; seen = ver.load();
    for (int b = 0; b < 6; b++) { eL[b].set(ty[b], ef[b], eg[b], eqq[b], sr); eR[b].set(ty[b], ef[b], eg[b], eqq[b], sr); }
  }
  float sr = 48000; int seen = -1;
  std::atomic<int> pDrive{0}, ver{0}; std::atomic<bool> pDelay{false}, pBoost{false}, eqOn{true};
  std::atomic<float> pRev{.15f}, pDt{.38f}, pFb{.4f}, eqOutDb{0.f};
  std::atomic<float> ef[6] = {{60.f}, {120.f}, {400.f}, {2000.f}, {6000.f}, {12000.f}}, eg[6] = {{0.f}, {0.f}, {0.f}, {0.f}, {0.f}, {0.f}},
                     eqq[6] = {{.7f}, {.7f}, {1.f}, {1.f}, {.7f}, {.7f}};
  Smooth g0, g1, g2, bst, dS, rS, fbS, dtS, eqW, og;
  Delay dly; Reverb rev; Biquad eL[6], eR[6];
};
}  // namespace gp
