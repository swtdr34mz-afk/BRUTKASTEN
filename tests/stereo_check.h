// stereo_check.h - what a stereo render does in mono. No dependencies, C++17.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
struct StereoCheck { double balance = 0, corr = 1, monoLoss = 0, worst = 0; }; // dB (R-L), -1..1, dB, dB
// lowHz > 0: only what lies below it (two one-poles). from: first sample looked at (skip the attack).
inline StereoCheck stereoCheck(const std::vector<float> &L, const std::vector<float> &R, double sr, double lowHz = 0, size_t from = 0)
{
    const double k = lowHz > 0 ? 1 - std::exp(-2 * M_PI * lowHz / sr) : 1;
    const size_t win = (size_t)(0.25 * sr);
    double a1 = 0, a2 = 0, b1 = 0, b2 = 0, ll = 0, rr = 0, lr = 0, wl = 0, wr = 0, wx = 0;
    std::vector<double> e, loss;
    auto mono = [](double l, double r, double x) { return 10 * std::log10((l + r + 2 * x) / (2 * (l + r) + 1e-30) + 1e-12); };
    for (size_t i = 0; i < L.size(); i++) {
        a1 += (L[i] - a1) * k; a2 += (a1 - a2) * k;
        b1 += (R[i] - b1) * k; b2 += (b1 - b2) * k;
        if (i < from) continue;
        wl += a2 * a2; wr += b2 * b2; wx += a2 * b2;
        if ((i - from + 1) % win == 0) {
            e.push_back(wl + wr); loss.push_back(mono(wl, wr, wx));
            ll += wl; rr += wr; lr += wx; wl = wr = wx = 0;
        }
    }
    StereoCheck s;
    if (ll + rr <= 0) return s;                                  // silence
    s.balance = 10 * std::log10((rr + 1e-12) / (ll + 1e-12));
    s.corr = lr / (std::sqrt(ll * rr) + 1e-30);
    s.monoLoss = mono(ll, rr, lr);
    const double loud = *std::max_element(e.begin(), e.end());
    for (size_t i = 0; i < e.size(); i++)
        if (e[i] > loud * 0.01) s.worst = std::min(s.worst, loss[i]); // windows within 20 dB of the loudest
    return s;
}
// how much later R comes than L, in ms, in the samples [a, a + n): the peak of the cross-correlation within +-maxMs
inline double rightLateMs(const std::vector<float> &L, const std::vector<float> &R, double sr, size_t a, size_t n, double maxMs = 30)
{
    const long m = (long)(maxMs * sr / 1000);
    double best = -1e30; long at = 0;
    for (long d = -m; d <= m; d++) {
        double s = 0;
        for (size_t i = a; i < a + n; i++)
            if ((long)i + d >= 0 && i + d < R.size() && i < L.size()) s += (double)L[i] * R[i + d];
        if (s > best) { best = s; at = d; }
    }
    return at * 1000.0 / sr;
}
