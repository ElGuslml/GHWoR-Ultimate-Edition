// stb_image, which the launcher has in zip.cpp.
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include "windows.h"

#include <algorithm>
#include <array>
#include <unordered_map>
#include <vector>

namespace {

// Windows-1252's 0x80 to 0x9F. Its five holes are the control characters, as Windows reads them.
constexpr std::array<std::uint16_t, 32> k1252 = {
    0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
    0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178};

constexpr std::uint16_t kDecompositions[] = {
#include "decompositions.inc"
};

const std::unordered_map<std::uint32_t, const std::uint16_t*>& Decompositions() {
  static const auto map = [] {
    std::unordered_map<std::uint32_t, const std::uint16_t*> m;
    for (const std::uint16_t* p = kDecompositions; p != std::end(kDecompositions);) {
      m.emplace(p[0], p + 1);
      p += 2 + (p[1] >> 8) + (p[1] & 0xFF);
    }
    return m;
  }();
  return map;
}


template <typename Char>
int Give(const std::vector<Char>& from, Char* to, int room) {
  if (!to || room == 0) return int(from.size());
  if (int(from.size()) > room) return 0;
  std::copy(from.begin(), from.end(), to);
  return int(from.size());
}

}  // namespace

int MultiByteToWideChar(UINT code_page, DWORD flags, const char* text, int length, wchar_t* wide, int wide_length) {
  const size_t n = length < 0 ? std::strlen(text) + 1 : size_t(length);
  const auto* s = reinterpret_cast<const unsigned char*>(text);
  std::vector<wchar_t> out;
  out.reserve(n);
  if (code_page != CP_UTF8) {
    for (size_t i = 0; i < n; ++i) out.push_back(s[i] >= 0x80 && s[i] < 0xA0 ? wchar_t(k1252[s[i] - 0x80]) : wchar_t(s[i]));
    return Give(out, wide, wide_length);
  }
  for (size_t i = 0; i < n;) {
    const unsigned char c = s[i];
    const int more = c < 0x80 ? 0 : c >= 0xC2 && c < 0xE0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : -1;
    std::uint32_t code = more == 0 ? c : more == 1 ? c & 0x1Fu : more == 2 ? c & 0x0Fu : c & 0x07u;
    bool good = more >= 0 && i + size_t(more) < n;
    for (int k = 1; good && k <= more; ++k) {
      good = (s[i + size_t(k)] & 0xC0) == 0x80;
      code = code << 6 | (s[i + size_t(k)] & 0x3Fu);
    }
    good = good && !(more == 2 && (code < 0x800 || (code >= 0xD800 && code < 0xE000))) &&
           !(more == 3 && (code < 0x10000 || code > 0x10FFFF));
    if (!good) {
      if (flags & MB_ERR_INVALID_CHARS) return 0;
      out.push_back(0xFFFD);
      ++i;
      continue;
    }
    out.push_back(wchar_t(code));
    i += size_t(more) + 1;
  }
  return Give(out, wide, wide_length);
}

int WideCharToMultiByte(UINT code_page, DWORD, const wchar_t* wide, int length, char* text, int text_length,
                        const char* fallback, BOOL* used_fallback) {
  const size_t n = length < 0 ? std::wcslen(wide) + 1 : size_t(length);
  std::vector<char> out;
  out.reserve(n);
  if (used_fallback) *used_fallback = FALSE;
  for (size_t i = 0; i < n; ++i) {
    std::uint32_t c = std::uint32_t(wide[i]);
    if (code_page != CP_UTF8) {
      const auto high = std::find(k1252.begin(), k1252.end(), c);
      if (c < 0x80 || (c >= 0xA0 && c < 0x100)) {
        out.push_back(char(c));
      } else if (c < 0x10000 && high != k1252.end()) {
        out.push_back(char(0x80 + (high - k1252.begin())));
      } else {
        out.push_back(fallback ? *fallback : '?');
        if (used_fallback) *used_fallback = TRUE;
      }
      continue;
    }
    if (c >= 0xD800 && c < 0xDC00 && i + 1 < n && std::uint32_t(wide[i + 1]) >= 0xDC00 && std::uint32_t(wide[i + 1]) < 0xE000) {
      c = 0x10000 + ((c - 0xD800) << 10) + (std::uint32_t(wide[++i]) - 0xDC00);
    } else if ((c >= 0xD800 && c < 0xE000) || c > 0x10FFFF) {
      c = 0xFFFD;
    }
    if (c < 0x80) {
      out.push_back(char(c));
    } else if (c < 0x800) {
      out.insert(out.end(), {char(0xC0 | c >> 6), char(0x80 | (c & 0x3F))});
    } else if (c < 0x10000) {
      out.insert(out.end(), {char(0xE0 | c >> 12), char(0x80 | (c >> 6 & 0x3F)), char(0x80 | (c & 0x3F))});
    } else {
      out.insert(out.end(), {char(0xF0 | c >> 18), char(0x80 | (c >> 12 & 0x3F)), char(0x80 | (c >> 6 & 0x3F)), char(0x80 | (c & 0x3F))});
    }
  }
  return Give(out, text, text_length);
}

int NormalizeString(NORM_FORM form, const wchar_t* text, int length, wchar_t* out, int out_length) {
  const size_t n = length < 0 ? std::wcslen(text) + 1 : size_t(length);
  std::vector<wchar_t> all;
  for (size_t i = 0; i < n; ++i) {
    const auto it = Decompositions().find(std::uint32_t(text[i]));
    if (it == Decompositions().end()) {
      all.push_back(text[i]);
      continue;
    }
    const int canonical = it->second[0] >> 8, compatible = it->second[0] & 0xFF;
    const std::uint16_t* p = it->second + 1 + (form == NormalizationKD ? canonical : 0);
    const int count = form == NormalizationKD ? compatible : canonical;
    if (count == 0) all.push_back(text[i]);
    for (int k = 0; k < count; ++k) all.push_back(wchar_t(p[k]));
  }
  return Give(all, out, out_length);
}

DWORD CharLowerBuffW(wchar_t* text, DWORD length) {
  // The letters of Latin, Greek and Cyrillic, whatever the locale (towlower in "C" knows ASCII only).
  for (DWORD i = 0; i < length; ++i) {
    wchar_t& c = text[i];
    if ((c >= L'A' && c <= L'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7) || (c >= 0x391 && c <= 0x3A9) || (c >= 0x410 && c <= 0x42F)) {
      c += 0x20;
    } else if (c >= 0x400 && c <= 0x40F) {
      c += 0x50;
    } else if (c == 0x178) {
      c = 0xFF;
    } else if (((c >= 0x100 && c <= 0x137) || (c >= 0x14A && c <= 0x177) || (c >= 0x460 && c <= 0x481) || (c >= 0x48A && c <= 0x4BF) ||
                (c >= 0x4D0 && c <= 0x52F) || (c >= 0x1E00 && c <= 0x1E95) || (c >= 0x1EA0 && c <= 0x1EFF)) &&
               c != 0x130 && c != 0x131) {
      c |= 1;
    } else if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E) || (c >= 0x4C1 && c <= 0x4CE)) {
      c += c & 1;
    }
  }
  return length;
}

BOOL GetStringTypeW(DWORD, const wchar_t* text, int length, WORD* types) {
  for (int i = 0; i < length; ++i) {
    const std::uint32_t c = std::uint32_t(text[i]);
    const bool letter = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == 0xAA || c == 0xB5 || c == 0xBA ||
                        (c >= 0xC0 && c < 0x2C2 && c != 0xD7 && c != 0xF7) || (c >= 0x370 && c < 0x2000 && c != 0x37E && c != 0x387) ||
                        (c >= 0x3041 && c < 0xD7A4) || (c >= 0xF900 && c < 0xFB50);
    types[i] = letter ? C1_ALPHA : 0;
  }
  return TRUE;
}
