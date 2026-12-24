// Minimal WAV reader/writer for the tools: PCM 16/24/32 and float 32, any channel count (first two are used).
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

struct Wav {
  int rate = 48000;
  std::vector<float> l, r;
};

inline bool readWav(const std::string& path, Wav& w) {
  FILE* f = std::fopen(path.c_str(), "rb");
  if (!f) return false;
  std::vector<uint8_t> d;
  uint8_t buf[65536];
  size_t n;
  while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) d.insert(d.end(), buf, buf + n);
  std::fclose(f);
  if (d.size() < 12 || std::memcmp(d.data(), "RIFF", 4) || std::memcmp(d.data() + 8, "WAVE", 4)) return false;
  int fmt = 0, ch = 0, bits = 0;
  size_t p = 12, dataPos = 0, dataLen = 0;
  while (p + 8 <= d.size()) {
    uint32_t len;
    std::memcpy(&len, d.data() + p + 4, 4);
    if (!std::memcmp(d.data() + p, "fmt ", 4)) {
      uint16_t v16;
      uint32_t v32;
      std::memcpy(&v16, d.data() + p + 8, 2); fmt = v16;
      std::memcpy(&v16, d.data() + p + 10, 2); ch = v16;
      std::memcpy(&v32, d.data() + p + 12, 4); w.rate = (int)v32;
      std::memcpy(&v16, d.data() + p + 22, 2); bits = v16;
      if (fmt == 0xFFFE && len >= 26) { std::memcpy(&v16, d.data() + p + 32, 2); fmt = v16; }
    } else if (!std::memcmp(d.data() + p, "data", 4)) {
      dataPos = p + 8;
      dataLen = std::min<size_t>(len, d.size() - dataPos);
      break;
    }
    p += 8 + len + (len & 1);
  }
  if (!dataPos || ch < 1) return false;
  const int bps = bits / 8;
  const size_t frames = dataLen / (size_t)(bps * ch);
  w.l.resize(frames);
  w.r.resize(frames);
  for (size_t i = 0; i < frames; ++i) {
    for (int c = 0; c < 2; ++c) {
      const int cc = c < ch ? c : 0;
      const uint8_t* s = d.data() + dataPos + (i * ch + cc) * bps;
      float v = 0.f;
      if (fmt == 3 && bits == 32) std::memcpy(&v, s, 4);
      else if (bits == 16) { int16_t x; std::memcpy(&x, s, 2); v = x / 32768.f; }
      else if (bits == 24) { int32_t x = (s[0] << 8) | (s[1] << 16) | (s[2] << 24); v = (float)(x >> 8) / 8388608.f; }
      else if (bits == 32) { int32_t x; std::memcpy(&x, s, 4); v = (float)(x / 2147483648.0); }
      (c ? w.r : w.l)[i] = v;
    }
  }
  return true;
}

// Writes 24-bit PCM stereo.
inline bool writeWav(const std::string& path, const Wav& w) {
  FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) return false;
  const uint32_t frames = (uint32_t)w.l.size(), dataLen = frames * 6, riff = 36 + dataLen;
  const uint16_t fmt = 1, ch = 2, bits = 24, align = 6;
  const uint32_t rate = (uint32_t)w.rate, bytesPerSec = rate * 6, fmtLen = 16;
  std::fwrite("RIFF", 1, 4, f); std::fwrite(&riff, 4, 1, f); std::fwrite("WAVEfmt ", 1, 8, f);
  std::fwrite(&fmtLen, 4, 1, f); std::fwrite(&fmt, 2, 1, f); std::fwrite(&ch, 2, 1, f);
  std::fwrite(&rate, 4, 1, f); std::fwrite(&bytesPerSec, 4, 1, f); std::fwrite(&align, 2, 1, f); std::fwrite(&bits, 2, 1, f);
  std::fwrite("data", 1, 4, f); std::fwrite(&dataLen, 4, 1, f);
  std::vector<uint8_t> out(dataLen);
  for (uint32_t i = 0; i < frames; ++i)
    for (int c = 0; c < 2; ++c) {
      float v = (c ? w.r : w.l)[i];
      v = v > 1.f ? 1.f : (v < -1.f ? -1.f : v);
      const int32_t x = (int32_t)(v * 8388607.f);
      uint8_t* o = out.data() + i * 6 + c * 3;
      o[0] = (uint8_t)(x & 0xFF); o[1] = (uint8_t)((x >> 8) & 0xFF); o[2] = (uint8_t)((x >> 16) & 0xFF);
    }
  std::fwrite(out.data(), 1, out.size(), f);
  std::fclose(f);
  return true;
}
