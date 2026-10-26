#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace piper_sapi {
// float (-1..1) at in_rate -> 16-bit PCM at 22050 Hz. 22050: conversion only; 44100: pairwise average then
// conversion; any other rate: linear interpolation to round(count * 22050 / in_rate) samples. Clips.
std::vector<int16_t> to_pcm16_22050(const float* samples, size_t count, int in_rate);
void apply_gain(std::vector<int16_t>& pcm, float gain);    // clips to int16
// The gain with a soft limiter (spec 3.4a): in full-scale units (sample / 32768) y = x * gain passes unchanged while
// |y| <= 0.8; above that it becomes 0.8 + 0.2 * tanh((|y| - 0.8) / 0.2), so the output never passes full scale and a
// gain up to about 1.25 leaves normal speech untouched. Monotonic; gain 0 is silence.
void apply_gain_limited(std::vector<int16_t>& pcm, float gain);
}
