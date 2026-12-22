/*
 * Biquad — second-order IIR section (transposed direct form II), with
 * RBJ-cookbook low-pass and high-pass designs. Used by AudioAnalyzer to keep
 * ADC hiss out of the level and pitch paths, and by BandAnalyzer.
 *
 * Plain C++ (no Arduino), so it also runs in host unit tests.
 */
#pragma once
#include <cmath>

class Biquad {
public:
  // Low-pass at fc Hz; q = 1/sqrt(2) is Butterworth (flat, no peak).
  void lowPass(float fs, float fc, float q = 0.70710678f) {
    const float w = 2.0f * (float)M_PI * fc / fs;
    const float a = std::sin(w) / (2.0f * q), c = std::cos(w);
    const float a0 = 1.0f + a;
    b0_ = (1.0f - c) / 2.0f / a0;
    b1_ = (1.0f - c) / a0;
    b2_ = b0_;
    a1_ = -2.0f * c / a0;
    a2_ = (1.0f - a) / a0;
    z1_ = z2_ = 0.0f;
  }
  void highPass(float fs, float fc, float q = 0.70710678f) {
    const float w = 2.0f * (float)M_PI * fc / fs;
    const float a = std::sin(w) / (2.0f * q), c = std::cos(w);
    const float a0 = 1.0f + a;
    b0_ = (1.0f + c) / 2.0f / a0;
    b1_ = -(1.0f + c) / a0;
    b2_ = b0_;
    a1_ = -2.0f * c / a0;
    a2_ = (1.0f - a) / a0;
    z1_ = z2_ = 0.0f;
  }
  float process(float x) {
    const float y = b0_ * x + z1_;
    z1_ = b1_ * x - a1_ * y + z2_;
    z2_ = b2_ * x - a2_ * y;
    return y;
  }

private:
  float b0_ = 1.0f, b1_ = 0.0f, b2_ = 0.0f, a1_ = 0.0f, a2_ = 0.0f;
  float z1_ = 0.0f, z2_ = 0.0f;
};
