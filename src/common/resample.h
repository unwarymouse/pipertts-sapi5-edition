#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace piper_sapi {
// float (-1..1) at in_rate -> 16-bit PCM at 22050 Hz. 22050: conversion only; 44100: pairwise average then
// conversion; any other rate: linear interpolation to round(count * 22050 / in_rate) samples. Clips.
std::vector<int16_t> to_pcm16_22050(const float* samples, size_t count, int in_rate);
void apply_gain(std::vector<int16_t>& pcm, float gain);    // clips to int16
}
