// Sinir agi uyarlamali katmani (KOM4510 9. hafta: Neural Network Control). LQR'in ustune eklenir.
//
// Model: x' = A x + B (u + d(x)). d: modelde olmayan, girisle ayni yoldan giren her sey (disli boslugu,
// surtunme, olu bolge, kutle hatasi). Ag d'yi kestirir, u_ad = -f_hat ile iptal eder.
// Dersteki x'' = f + u tam surulebilir sistem icindir; bizde 4 durum / 1 giris var. Bu yuzden dersteki
// suzulmus hata r yerine kapali dongu Lyapunov denkleminden r = B^T P e kullanilir (P: (A-BK)^T P (A-BK) - P = -Q).
// Ders isaretiyle fark: dersin r'si f - f_hat'i eksi isaretle gorur, buradaki r arti; bu yuzden W' = +Gamma phi r.
//   f_hat = W^T sigma(V^T xb),  phi = sigma - sigma' V^T xb
//   W' =  Gw (phi r - kappa |r| W)
//   V' =  Gv (xb (r W o sigma')^T - kappa |r| V)
// kappa |r| (e-modifikasyonu) ve |r| < r0 iken ogrenmeme (olu bolge): agirliklar gurultuyle buyumesin.
#pragma once
#include <math.h>
#include <string.h>

namespace cdtp {

class NnAdapt {
 public:
  static constexpr int N = 5;   // [1, x, v, theta, omega] (olcekli)
  static constexpr int L = 10;  // gizli noron
  float gw = 10.0f, gv = 2.0f, kappa = 0.05f, r0 = 0.02f, uMax = 3.0f;

  NnAdapt() { reset(); }

  void reset() {
    memset(W_, 0, sizeof W_);  // W(0) = 0: ilk anda yalniz LQR
    uint32_t s = 12345;         // V(0) kucuk ve sutunlari farkli (ders: ozdes sutunlar ayrismaz)
    for (int i = 0; i < N; ++i)
      for (int k = 0; k < L; ++k) {
        s = s * 1664525u + 1013904223u;
        V_[i][k] = 0.3f * (((s >> 8) & 0xFFFF) / 32768.0f - 1.0f);
      }
    fhat_ = 0;
  }

  // e: [x - xRef, v - vRef, theta - thetaRef, omega] (m, m/s, rad, rad/s). Donus: eklenecek gerilim (V).
  float step(const float e[4], bool learn, float dt) {
    static constexpr float S[4] = {0.06f, 0.08f, 0.0698f, 1.047f};  // LQR Bryson olcekleri
    static constexpr float PB[4] = {-4.0701f, -4.3380f, -8.0806f, -1.0334f};
    float xb[N] = {1, 0, 0, 0, 0};
    float r = 0;
    for (int i = 0; i < 4; ++i) {
      xb[i + 1] = e[i] / S[i];
      r += PB[i] * e[i];
    }
    float z[L], sg[L], sd[L];
    fhat_ = 0;
    for (int k = 0; k < L; ++k) {
      z[k] = 0;
      for (int i = 0; i < N; ++i) z[k] += V_[i][k] * xb[i];
      sg[k] = tanhf(z[k]);
      sd[k] = 1 - sg[k] * sg[k];
      fhat_ += W_[k] * sg[k];
    }
    if (learn && fabsf(r) > r0) {
      const float ar = fabsf(r);
      for (int k = 0; k < L; ++k) {
        const float phi = sg[k] - sd[k] * z[k];
        const float g = r * W_[k] * sd[k];  // V guncellemesi W'yu eski haliyle kullanir
        W_[k] += dt * gw * (phi * r - kappa * ar * W_[k]);
        for (int i = 0; i < N; ++i) V_[i][k] += dt * gv * (xb[i] * g - kappa * ar * V_[i][k]);
      }
    }
    if (fhat_ > uMax) fhat_ = uMax;
    if (fhat_ < -uMax) fhat_ = -uMax;
    return -fhat_;
  }

  float fhat() const { return fhat_; }

 private:
  float W_[L];
  float V_[N][L];
  float fhat_ = 0;
};

}  // namespace cdtp
