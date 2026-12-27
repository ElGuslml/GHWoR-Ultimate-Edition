// The few Windows functions the launcher's importers use, for the import tool (../main.cpp) on Linux and macOS. Only the
// tool's include path has this folder. wchar_t is UTF-32 here.
#pragma once

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <filesystem>
#include <string>
#include <thread>

#include <unistd.h>

using DWORD = std::uint32_t;
using UINT = unsigned;
using WORD = std::uint16_t;
using BOOL = int;
#ifndef FALSE
#define FALSE 0
#define TRUE 1
#endif

#ifndef CP_UTF8
#define CP_UTF8 65001u
#define CP_ACP 1252u
#define MB_ERR_INVALID_CHARS 8u
#define WC_NO_BEST_FIT_CHARS 1024u
#endif

int MultiByteToWideChar(UINT code_page, DWORD flags, const char* text, int length, wchar_t* wide, int wide_length);
enum NORM_FORM { NormalizationC = 1, NormalizationD = 2, NormalizationKD = 6 };
// D and KD only. Returns the length, or 0 when it does not fit.
int NormalizeString(NORM_FORM form, const wchar_t* text, int length, wchar_t* out, int out_length);
DWORD CharLowerBuffW(wchar_t* text, DWORD length);
#define CT_CTYPE1 1u
#define C1_ALPHA 0x0100
BOOL GetStringTypeW(DWORD type, const wchar_t* text, int length, WORD* types);

constexpr DWORD INVALID_FILE_ATTRIBUTES = 0xFFFFFFFF, FILE_ATTRIBUTE_DIRECTORY = 0x10, FILE_ATTRIBUTE_REPARSE_POINT = 0x400;
inline DWORD GetFileAttributesW(const std::filesystem::path& path) {
  std::error_code ec;
  auto link = std::filesystem::symlink_status(path, ec);
  if (ec) link = std::filesystem::status(path, ec);  // where lstat is refused: a drive without links
  if (ec || link.type() == std::filesystem::file_type::not_found) return INVALID_FILE_ATTRIBUTES;
  DWORD attributes = std::filesystem::is_symlink(link) ? FILE_ATTRIBUTE_REPARSE_POINT : 0;
  if (std::filesystem::is_directory(path, ec)) attributes |= FILE_ATTRIBUTE_DIRECTORY;
  return attributes;
}

struct MEMORYSTATUSEX {
  DWORD dwLength = 0;
  std::uint64_t ullTotalPhys = 0, ullAvailPhys = 0;
};
// A fixed amount: the tool runs in a container with a memory limit that the system's figures leave out.
inline BOOL GlobalMemoryStatusEx(MEMORYSTATUSEX* status) {
  status->ullTotalPhys = status->ullAvailPhys = std::uint64_t(8) << 30;
  return TRUE;
}

// A file put in another's place, whole or not at all.
constexpr DWORD MOVEFILE_REPLACE_EXISTING = 1, MOVEFILE_WRITE_THROUGH = 8;
constexpr DWORD ERROR_SUCCESS = 0, ERROR_ACCESS_DENIED = 5, ERROR_SHARING_VIOLATION = 32, ERROR_LOCK_VIOLATION = 33;
inline thread_local DWORD g_compat_last_error = 0;
inline DWORD GetLastError() { return g_compat_last_error; }
inline BOOL MoveFileExW(const std::filesystem::path& from, const std::filesystem::path& to, DWORD) {
  std::error_code ec;
  std::filesystem::rename(from, to, ec);
  g_compat_last_error = DWORD(ec.value());
  return !ec;
}
inline void Sleep(DWORD ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
constexpr int THREAD_PRIORITY_BELOW_NORMAL = -1, THREAD_PRIORITY_LOWEST = -2, THREAD_PRIORITY_NORMAL = 0,
              THREAD_MODE_BACKGROUND_BEGIN = 0x10000, THREAD_MODE_BACKGROUND_END = 0x20000;
inline int GetCurrentThread() { return 0; }
inline BOOL SetThreadPriority(int, int) { return TRUE; }

inline std::FILE* _wfopen(const wchar_t* path, const wchar_t* mode) {
  return std::fopen(std::filesystem::path(path).c_str(), std::filesystem::path(mode).c_str());
}
inline std::FILE* _wfopen(const char* path, const wchar_t* mode) {
  return std::fopen(path, std::filesystem::path(mode).c_str());
}
inline int _fseeki64(std::FILE* file, std::int64_t offset, int origin) { return fseeko(file, off_t(offset), origin); }
inline std::int64_t _ftelli64(std::FILE* file) { return std::int64_t(ftello(file)); }

int WideCharToMultiByte(UINT code_page, DWORD flags, const wchar_t* wide, int length, char* text, int text_length,
                        const char* fallback, BOOL* used_fallback);

// What dlc.cpp and gxnova_mode.h ask of the system: no variable set, no Documents folder.
using HRESULT = long;
using PWSTR = wchar_t*;
#define SUCCEEDED(result) ((result) >= 0)
constexpr int FOLDERID_Documents = 0;
constexpr DWORD KF_FLAG_DEFAULT = 0;
inline HRESULT SHGetKnownFolderPath(int, DWORD, void*, PWSTR*) { return -1; }
inline void CoTaskMemFree(void*) {}
inline DWORD GetCurrentProcessId() { return DWORD(::getpid()); }
inline int _wdupenv_s(wchar_t** value, std::size_t* length, const wchar_t*) {
  *value = nullptr;
  *length = 0;
  return 0;
}

// The launcher's texts ask for the system's language; the game always names one itself.
#ifndef PRIMARYLANGID
#define PRIMARYLANGID(id) ((id) & 0x3FF)
#define LANG_ENGLISH 0x09
#define LANG_GERMAN 0x07
#define LANG_SPANISH 0x0A
#define LANG_FRENCH 0x0C
#define LANG_ITALIAN 0x10
inline unsigned short GetUserDefaultUILanguage() { return 0x0409; }
#endif
