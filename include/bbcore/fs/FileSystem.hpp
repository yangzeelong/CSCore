#pragma once

#include "bbcore/collections/Bytes.hpp"
#include "bbcore/fs/Path.hpp"
#include "bbcore/stdx/Result.hpp"
#include "bbcore/stdx/StringView.hpp"
#include "bbcore/stdx/Unit.hpp"

#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#if defined(_WIN32)
#include <direct.h>
#include <io.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <wchar.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

namespace bbcore {
namespace fs {

namespace detail {

struct FileStatus {
    bool exists;
    bool isFile;
    bool isDirectory;
    bool isSymlink;
    std::uint64_t size;

    FileStatus() : exists(false), isFile(false), isDirectory(false), isSymlink(false), size(0) {}
};

inline std::string makeError(const char* operation, const Path& path,
                             const std::string& reason) {
    return std::string("fs::") + operation + ": " + path.string() + ": " + reason;
}

#if defined(_WIN32)

// Minimal Win32 declarations with primitive/pointer signatures only. We
// deliberately do not include <windows.h> in a public header, so no Win32
// macros (min/max, DELETE, ERROR, CreateDirectory, ...) leak into consumers.
namespace win32 {
extern "C" __declspec(dllimport) int __stdcall MultiByteToWideChar(
    unsigned int codePage, unsigned long flags, const char* multiByteStr,
    int multiByteLen, wchar_t* wideCharStr, int wideCharLen);
extern "C" __declspec(dllimport) int __stdcall WideCharToMultiByte(
    unsigned int codePage, unsigned long flags, const wchar_t* wideCharStr,
    int wideCharLen, char* multiByteStr, int multiByteLen,
    const char* defaultChar, int* usedDefaultChar);
extern "C" __declspec(dllimport) unsigned long __stdcall GetEnvironmentVariableW(
    const wchar_t* name, wchar_t* buffer, unsigned long size);
extern "C" __declspec(dllimport) unsigned long __stdcall GetLastError();
} // namespace win32

inline std::string platformErrorText(int errorNumber) {
    if (errorNumber != 0) {
        char buffer[256];
        buffer[0] = '\0';
        ::strerror_s(buffer, sizeof(buffer), errorNumber);
        return std::string(buffer);
    }
    return "Win32 error " + std::to_string(static_cast<unsigned long>(win32::GetLastError()));
}

inline Result<std::wstring, std::string> toWide(const std::string& text) {
    if (text.empty()) {
        return Result<std::wstring, std::string>::Ok(std::wstring());
    }
    if (text.size() > static_cast<std::size_t>(INT_MAX)) {
        return Result<std::wstring, std::string>::Err("path is too long");
    }
    const int length = static_cast<int>(text.size());
    const int needed = win32::MultiByteToWideChar(65001u, 0x8ul, text.data(), length, nullptr, 0);
    if (needed <= 0) {
        return Result<std::wstring, std::string>::Err("invalid UTF-8 path");
    }
    std::wstring wide(static_cast<std::size_t>(needed), L'\0');
    const int written =
        win32::MultiByteToWideChar(65001u, 0x8ul, text.data(), length, &wide[0], needed);
    if (written <= 0) {
        return Result<std::wstring, std::string>::Err("UTF-8 to UTF-16 conversion failed");
    }
    return Result<std::wstring, std::string>::Ok(std::move(wide));
}

inline Result<std::string, std::string> fromWide(const std::wstring& text) {
    if (text.empty()) {
        return Result<std::string, std::string>::Ok(std::string());
    }
    if (text.size() > static_cast<std::size_t>(INT_MAX)) {
        return Result<std::string, std::string>::Err("path is too long");
    }
    const int length = static_cast<int>(text.size());
    const int needed = win32::WideCharToMultiByte(65001u, 0ul, text.data(), length, nullptr, 0,
                                                  nullptr, nullptr);
    if (needed <= 0) {
        return Result<std::string, std::string>::Err("UTF-16 to UTF-8 conversion failed");
    }
    std::string utf8(static_cast<std::size_t>(needed), '\0');
    const int written = win32::WideCharToMultiByte(65001u, 0ul, text.data(), length, &utf8[0],
                                                   needed, nullptr, nullptr);
    if (written <= 0) {
        return Result<std::string, std::string>::Err("UTF-16 to UTF-8 conversion failed");
    }
    return Result<std::string, std::string>::Ok(std::move(utf8));
}

inline std::wstring getEnvironmentWide(const wchar_t* name) {
    const unsigned long needed = win32::GetEnvironmentVariableW(name, nullptr, 0);
    if (needed == 0) {
        return std::wstring();
    }
    std::vector<wchar_t> buffer(static_cast<std::size_t>(needed), L'\0');
    const unsigned long written =
        win32::GetEnvironmentVariableW(name, buffer.data(), needed);
    if (written == 0) {
        return std::wstring();
    }
    return std::wstring(buffer.data(), static_cast<std::size_t>(written));
}

inline Result<FileStatus, std::string> queryStatus(const Path& path, bool) {
    const Result<std::wstring, std::string> wide = toWide(path.string());
    if (wide.isErr()) {
        return Result<FileStatus, std::string>::Err(makeError("stat", path, wide.error()));
    }
    struct _stat64 info;
    errno = 0;
    if (::_wstat64(wide.value().c_str(), &info) != 0) {
        const int errorNumber = errno;
        if (errorNumber == ENOENT || errorNumber == ENOTDIR) {
            return Result<FileStatus, std::string>::Ok(FileStatus());
        }
        return Result<FileStatus, std::string>::Err(
            makeError("stat", path, platformErrorText(errorNumber)));
    }
    FileStatus status;
    status.exists = true;
    const unsigned int mode = static_cast<unsigned int>(info.st_mode);
    status.isFile = (mode & static_cast<unsigned int>(_S_IFREG)) != 0;
    status.isDirectory = (mode & static_cast<unsigned int>(_S_IFDIR)) != 0;
    status.size = info.st_size > 0 ? static_cast<std::uint64_t>(info.st_size) : 0u;
    return Result<FileStatus, std::string>::Ok(status);
}

inline Result<Unit, std::string> createSingleDirectory(const Path& path) {
    const Result<std::wstring, std::string> wide = toWide(path.string());
    if (wide.isErr()) {
        return Result<Unit, std::string>::Err(
            makeError("createDirectory", path, wide.error()));
    }
    errno = 0;
    if (::_wmkdir(wide.value().c_str()) == 0) {
        return Result<Unit, std::string>::Ok(Unit{});
    }
    const int errorNumber = errno;
    return Result<Unit, std::string>::Err(
        makeError("createDirectory", path, platformErrorText(errorNumber)));
}

inline Result<Unit, std::string> removeFileEntry(const Path& path) {
    const Result<std::wstring, std::string> wide = toWide(path.string());
    if (wide.isErr()) {
        return Result<Unit, std::string>::Err(makeError("remove", path, wide.error()));
    }
    errno = 0;
    if (::_wremove(wide.value().c_str()) == 0) {
        return Result<Unit, std::string>::Ok(Unit{});
    }
    const int errorNumber = errno;
    return Result<Unit, std::string>::Err(
        makeError("remove", path, platformErrorText(errorNumber)));
}

inline Result<Unit, std::string> removeDirectoryEntry(const Path& path) {
    const Result<std::wstring, std::string> wide = toWide(path.string());
    if (wide.isErr()) {
        return Result<Unit, std::string>::Err(makeError("rmdir", path, wide.error()));
    }
    errno = 0;
    if (::_wrmdir(wide.value().c_str()) == 0) {
        return Result<Unit, std::string>::Ok(Unit{});
    }
    const int errorNumber = errno;
    return Result<Unit, std::string>::Err(
        makeError("rmdir", path, platformErrorText(errorNumber)));
}

inline Result<Unit, std::string> renameEntry(const Path& from, const Path& to) {
    const Result<std::wstring, std::string> wideFrom = toWide(from.string());
    if (wideFrom.isErr()) {
        return Result<Unit, std::string>::Err(makeError("rename", from, wideFrom.error()));
    }
    const Result<std::wstring, std::string> wideTo = toWide(to.string());
    if (wideTo.isErr()) {
        return Result<Unit, std::string>::Err(makeError("rename", to, wideTo.error()));
    }
    errno = 0;
    if (::_wrename(wideFrom.value().c_str(), wideTo.value().c_str()) == 0) {
        return Result<Unit, std::string>::Ok(Unit{});
    }
    const int errorNumber = errno;
    return Result<Unit, std::string>::Err(
        makeError("rename", from, platformErrorText(errorNumber)));
}

inline Result<std::vector<std::string>, std::string> readDirectoryNames(const Path& path) {
    const Result<std::wstring, std::string> wide = toWide(path.string());
    if (wide.isErr()) {
        return Result<std::vector<std::string>, std::string>::Err(
            makeError("listDirectory", path, wide.error()));
    }
    std::wstring pattern = wide.value();
    if (!pattern.empty() && pattern.back() != L'\\' && pattern.back() != L'/') {
        pattern.push_back(L'\\');
    }
    pattern.push_back(L'*');
    struct _wfinddata64_t entry;
    errno = 0;
    const intptr_t handle = ::_wfindfirst64(pattern.c_str(), &entry);
    if (handle == static_cast<intptr_t>(-1)) {
        const int errorNumber = errno;
        return Result<std::vector<std::string>, std::string>::Err(
            makeError("listDirectory", path, platformErrorText(errorNumber)));
    }
    std::vector<std::string> names;
    std::string error;
    for (;;) {
        const wchar_t* entryName = entry.name;
        const bool isDot = entryName[0] == L'.' && entryName[1] == L'\0';
        const bool isDotDot =
            entryName[0] == L'.' && entryName[1] == L'.' && entryName[2] == L'\0';
        if (!isDot && !isDotDot) {
            const Result<std::string, std::string> utf8 = fromWide(std::wstring(entryName));
            if (utf8.isErr()) {
                error = makeError("listDirectory", path, utf8.error());
                break;
            }
            names.push_back(utf8.value());
        }
        errno = 0;
        if (::_wfindnext64(handle, &entry) != 0) {
            const int errorNumber = errno;
            if (errorNumber != ENOENT) {
                error = makeError("listDirectory", path, platformErrorText(errorNumber));
            }
            break;
        }
    }
    ::_findclose(handle);
    if (!error.empty()) {
        return Result<std::vector<std::string>, std::string>::Err(std::move(error));
    }
    return Result<std::vector<std::string>, std::string>::Ok(std::move(names));
}

inline Result<Path, std::string> currentDirectoryPath() {
    std::vector<wchar_t> buffer(4096);
    for (;;) {
        errno = 0;
        if (::_wgetcwd(buffer.data(), static_cast<int>(buffer.size())) != nullptr) {
            const Result<std::string, std::string> utf8 = fromWide(std::wstring(buffer.data()));
            if (utf8.isErr()) {
                return Result<Path, std::string>::Err(
                    makeError("currentPath", Path("."), utf8.error()));
            }
            return Result<Path, std::string>::Ok(Path(utf8.value()));
        }
        const int errorNumber = errno;
        if (errorNumber != ERANGE || buffer.size() >= 32768u) {
            return Result<Path, std::string>::Err(
                makeError("currentPath", Path("."), platformErrorText(errorNumber)));
        }
        buffer.resize(buffer.size() * 2);
    }
}

inline Result<Path, std::string> tempDirectoryPathImpl() {
    const wchar_t* names[] = {L"TEMP", L"TMP"};
    for (const wchar_t* name : names) {
        const std::wstring wide = getEnvironmentWide(name);
        if (wide.empty()) {
            continue;
        }
        const Result<std::string, std::string> utf8 = fromWide(wide);
        if (utf8.isErr()) {
            continue;
        }
        const Path candidate(utf8.value());
        const Result<FileStatus, std::string> status = queryStatus(candidate, true);
        if (status.isOk() && status.value().exists && status.value().isDirectory) {
            return Result<Path, std::string>::Ok(candidate);
        }
    }
    return Result<Path, std::string>::Err(
        "fs::tempDirectoryPath: TEMP/TMP is not set or not a directory");
}

inline Result<std::FILE*, std::string> openReadFile(const Path& path) {
    const Result<std::wstring, std::string> wide = toWide(path.string());
    if (wide.isErr()) {
        return Result<std::FILE*, std::string>::Err(makeError("read", path, wide.error()));
    }
    std::FILE* file = nullptr;
    errno = 0;
    const int openResult = ::_wfopen_s(&file, wide.value().c_str(), L"rb");
    if (openResult != 0 || file == nullptr) {
        const int errorNumber = errno != 0 ? errno : openResult;
        return Result<std::FILE*, std::string>::Err(
            makeError("read", path, platformErrorText(errorNumber)));
    }
    return Result<std::FILE*, std::string>::Ok(file);
}

inline Result<std::FILE*, std::string> openWriteFile(const Path& path) {
    const Result<std::wstring, std::string> wide = toWide(path.string());
    if (wide.isErr()) {
        return Result<std::FILE*, std::string>::Err(makeError("write", path, wide.error()));
    }
    std::FILE* file = nullptr;
    errno = 0;
    const int openResult = ::_wfopen_s(&file, wide.value().c_str(), L"wb");
    if (openResult != 0 || file == nullptr) {
        const int errorNumber = errno != 0 ? errno : openResult;
        return Result<std::FILE*, std::string>::Err(
            makeError("write", path, platformErrorText(errorNumber)));
    }
    return Result<std::FILE*, std::string>::Ok(file);
}

#else // POSIX

inline std::string platformErrorText(int errorNumber) {
    if (errorNumber != 0) {
        return std::string(std::strerror(errorNumber));
    }
    return "unknown error";
}

inline Result<FileStatus, std::string> queryStatus(const Path& path, bool followSymlinks) {
    const std::string native = path.string();
    struct stat info;
    errno = 0;
    const int rc = followSymlinks ? ::stat(native.c_str(), &info) : ::lstat(native.c_str(), &info);
    if (rc != 0) {
        const int errorNumber = errno;
        if (errorNumber == ENOENT || errorNumber == ENOTDIR) {
            return Result<FileStatus, std::string>::Ok(FileStatus());
        }
        return Result<FileStatus, std::string>::Err(
            makeError("stat", path, platformErrorText(errorNumber)));
    }
    FileStatus status;
    status.exists = true;
    status.isFile = S_ISREG(info.st_mode);
    status.isDirectory = S_ISDIR(info.st_mode);
    status.isSymlink = S_ISLNK(info.st_mode);
    status.size = info.st_size > 0 ? static_cast<std::uint64_t>(info.st_size) : 0u;
    return Result<FileStatus, std::string>::Ok(status);
}

inline Result<Unit, std::string> createSingleDirectory(const Path& path) {
    const std::string native = path.string();
    errno = 0;
    if (::mkdir(native.c_str(), 0777) == 0) {
        return Result<Unit, std::string>::Ok(Unit{});
    }
    const int errorNumber = errno;
    return Result<Unit, std::string>::Err(
        makeError("createDirectory", path, platformErrorText(errorNumber)));
}

inline Result<Unit, std::string> removeFileEntry(const Path& path) {
    const std::string native = path.string();
    errno = 0;
    if (::unlink(native.c_str()) == 0) {
        return Result<Unit, std::string>::Ok(Unit{});
    }
    const int errorNumber = errno;
    return Result<Unit, std::string>::Err(
        makeError("remove", path, platformErrorText(errorNumber)));
}

inline Result<Unit, std::string> removeDirectoryEntry(const Path& path) {
    const std::string native = path.string();
    errno = 0;
    if (::rmdir(native.c_str()) == 0) {
        return Result<Unit, std::string>::Ok(Unit{});
    }
    const int errorNumber = errno;
    return Result<Unit, std::string>::Err(
        makeError("rmdir", path, platformErrorText(errorNumber)));
}

inline Result<Unit, std::string> renameEntry(const Path& from, const Path& to) {
    const std::string nativeFrom = from.string();
    const std::string nativeTo = to.string();
    errno = 0;
    if (::rename(nativeFrom.c_str(), nativeTo.c_str()) == 0) {
        return Result<Unit, std::string>::Ok(Unit{});
    }
    const int errorNumber = errno;
    return Result<Unit, std::string>::Err(
        makeError("rename", from, platformErrorText(errorNumber)));
}

inline Result<std::vector<std::string>, std::string> readDirectoryNames(const Path& path) {
    const std::string native = path.string();
    DIR* directory = ::opendir(native.c_str());
    if (directory == nullptr) {
        const int errorNumber = errno;
        return Result<std::vector<std::string>, std::string>::Err(
            makeError("listDirectory", path, platformErrorText(errorNumber)));
    }
    std::vector<std::string> names;
    std::string error;
    for (;;) {
        errno = 0;
        struct dirent* entry = ::readdir(directory);
        if (entry == nullptr) {
            const int errorNumber = errno;
            if (errorNumber != 0) {
                error = makeError("listDirectory", path, platformErrorText(errorNumber));
            }
            break;
        }
        const char* name = entry->d_name;
        if (std::strcmp(name, ".") == 0 || std::strcmp(name, "..") == 0) {
            continue;
        }
        names.emplace_back(name);
    }
    ::closedir(directory);
    if (!error.empty()) {
        return Result<std::vector<std::string>, std::string>::Err(std::move(error));
    }
    return Result<std::vector<std::string>, std::string>::Ok(std::move(names));
}

inline Result<Path, std::string> currentDirectoryPath() {
    std::vector<char> buffer(4096);
    for (;;) {
        errno = 0;
        if (::getcwd(buffer.data(), buffer.size()) != nullptr) {
            return Result<Path, std::string>::Ok(Path(std::string(buffer.data())));
        }
        const int errorNumber = errno;
        if (errorNumber != ERANGE || buffer.size() >= (1u << 20)) {
            return Result<Path, std::string>::Err(
                makeError("currentPath", Path("."), platformErrorText(errorNumber)));
        }
        buffer.resize(buffer.size() * 2);
    }
}

inline Result<Path, std::string> tempDirectoryPathImpl() {
    const char* configured = std::getenv("TMPDIR");
    if (configured != nullptr && configured[0] != '\0') {
        const Path candidate(configured);
        const Result<FileStatus, std::string> status = queryStatus(candidate, true);
        if (status.isOk() && status.value().exists && status.value().isDirectory) {
            return Result<Path, std::string>::Ok(candidate);
        }
    }
    const Path fallback("/tmp");
    const Result<FileStatus, std::string> status = queryStatus(fallback, true);
    if (status.isOk() && status.value().exists && status.value().isDirectory) {
        return Result<Path, std::string>::Ok(fallback);
    }
    return Result<Path, std::string>::Err(
        "fs::tempDirectoryPath: TMPDIR is not set and /tmp is not a directory");
}

inline Result<std::FILE*, std::string> openReadFile(const Path& path) {
    const std::string native = path.string();
    errno = 0;
    std::FILE* file = std::fopen(native.c_str(), "rb");
    if (file == nullptr) {
        const int errorNumber = errno;
        return Result<std::FILE*, std::string>::Err(
            makeError("read", path, platformErrorText(errorNumber)));
    }
    return Result<std::FILE*, std::string>::Ok(file);
}

inline Result<std::FILE*, std::string> openWriteFile(const Path& path) {
    const std::string native = path.string();
    errno = 0;
    std::FILE* file = std::fopen(native.c_str(), "wb");
    if (file == nullptr) {
        const int errorNumber = errno;
        return Result<std::FILE*, std::string>::Err(
            makeError("write", path, platformErrorText(errorNumber)));
    }
    return Result<std::FILE*, std::string>::Ok(file);
}

#endif

} // namespace detail

inline Result<bool, std::string> exists(const Path& path) {
    const Result<detail::FileStatus, std::string> status = detail::queryStatus(path, true);
    if (status.isErr()) {
        return Result<bool, std::string>::Err(status.error());
    }
    return Result<bool, std::string>::Ok(status.value().exists);
}

inline Result<bool, std::string> isFile(const Path& path) {
    const Result<detail::FileStatus, std::string> status = detail::queryStatus(path, true);
    if (status.isErr()) {
        return Result<bool, std::string>::Err(status.error());
    }
    return Result<bool, std::string>::Ok(status.value().exists && status.value().isFile);
}

inline Result<bool, std::string> isDirectory(const Path& path) {
    const Result<detail::FileStatus, std::string> status = detail::queryStatus(path, true);
    if (status.isErr()) {
        return Result<bool, std::string>::Err(status.error());
    }
    return Result<bool, std::string>::Ok(status.value().exists && status.value().isDirectory);
}

inline Result<std::uint64_t, std::string> fileSize(const Path& path) {
    const Result<detail::FileStatus, std::string> status = detail::queryStatus(path, true);
    if (status.isErr()) {
        return Result<std::uint64_t, std::string>::Err(status.error());
    }
    if (!status.value().exists) {
        return Result<std::uint64_t, std::string>::Err(
            detail::makeError("fileSize", path, "no such file or directory"));
    }
    if (status.value().isDirectory) {
        return Result<std::uint64_t, std::string>::Err(
            detail::makeError("fileSize", path, "is a directory"));
    }
    return Result<std::uint64_t, std::string>::Ok(status.value().size);
}

inline Result<Unit, std::string> createDirectory(const Path& path) {
    const Result<detail::FileStatus, std::string> status = detail::queryStatus(path, true);
    if (status.isErr()) {
        return Result<Unit, std::string>::Err(status.error());
    }
    if (status.value().exists) {
        if (status.value().isDirectory) {
            return Result<Unit, std::string>::Ok(Unit{});
        }
        return Result<Unit, std::string>::Err(
            detail::makeError("createDirectory", path, "path exists and is not a directory"));
    }
    const Result<Unit, std::string> created = detail::createSingleDirectory(path);
    if (created.isErr()) {
        const Result<detail::FileStatus, std::string> again = detail::queryStatus(path, true);
        if (again.isOk() && again.value().exists && again.value().isDirectory) {
            return Result<Unit, std::string>::Ok(Unit{});
        }
        return created;
    }
    return Result<Unit, std::string>::Ok(Unit{});
}

inline Result<Unit, std::string> createDirectories(const Path& path) {
    std::vector<Path> chain;
    Path current = path;
    for (;;) {
        chain.push_back(current);
        const Path next = current.parent();
        if (next == current) {
            break;
        }
        current = next;
    }
    std::reverse(chain.begin(), chain.end());
    for (const Path& entry : chain) {
        const Result<Unit, std::string> result = createDirectory(entry);
        if (result.isErr()) {
            return result;
        }
    }
    return Result<Unit, std::string>::Ok(Unit{});
}

inline Result<Unit, std::string> remove(const Path& path) {
    const Result<detail::FileStatus, std::string> status = detail::queryStatus(path, false);
    if (status.isErr()) {
        return Result<Unit, std::string>::Err(status.error());
    }
    if (!status.value().exists) {
        return Result<Unit, std::string>::Err(
            detail::makeError("remove", path, "no such file or directory"));
    }
    if (status.value().isSymlink) {
        return detail::removeFileEntry(path);
    }
    if (status.value().isDirectory) {
        return detail::removeDirectoryEntry(path);
    }
    return detail::removeFileEntry(path);
}

inline Result<Unit, std::string> removeAll(const Path& path) {
    const Result<detail::FileStatus, std::string> status = detail::queryStatus(path, false);
    if (status.isErr()) {
        return Result<Unit, std::string>::Err(status.error());
    }
    if (!status.value().exists) {
        return Result<Unit, std::string>::Ok(Unit{});
    }
    if (status.value().isSymlink) {
        return detail::removeFileEntry(path);
    }
    if (!status.value().isDirectory) {
        return detail::removeFileEntry(path);
    }
    const Result<std::vector<std::string>, std::string> names = detail::readDirectoryNames(path);
    if (names.isErr()) {
        return Result<Unit, std::string>::Err(names.error());
    }
    for (const std::string& name : names.value()) {
        const Result<Unit, std::string> child = removeAll(path / Path(name));
        if (child.isErr()) {
            return child;
        }
    }
    return detail::removeDirectoryEntry(path);
}

inline Result<Unit, std::string> rename(const Path& from, const Path& to) {
    if (from.lexicallyNormal() == to.lexicallyNormal()) {
        const Result<detail::FileStatus, std::string> status = detail::queryStatus(from, true);
        if (status.isErr()) {
            return Result<Unit, std::string>::Err(status.error());
        }
        if (!status.value().exists) {
            return Result<Unit, std::string>::Err(
                detail::makeError("rename", from, "no such file or directory"));
        }
        return Result<Unit, std::string>::Ok(Unit{});
    }
    const Result<detail::FileStatus, std::string> source = detail::queryStatus(from, true);
    if (source.isErr()) {
        return Result<Unit, std::string>::Err(source.error());
    }
    if (!source.value().exists) {
        return Result<Unit, std::string>::Err(
            detail::makeError("rename", from, "no such file or directory"));
    }
    const Result<detail::FileStatus, std::string> destination = detail::queryStatus(to, true);
    if (destination.isErr()) {
        return Result<Unit, std::string>::Err(destination.error());
    }
    if (destination.value().exists) {
        return Result<Unit, std::string>::Err(
            detail::makeError("rename", to, "destination already exists"));
    }
    return detail::renameEntry(from, to);
}

inline Result<Unit, std::string> copyFile(const Path& from, const Path& to) {
    if (from.lexicallyNormal() == to.lexicallyNormal()) {
        return Result<Unit, std::string>::Err(
            detail::makeError("copyFile", from, "source and destination are the same path"));
    }
    const Result<detail::FileStatus, std::string> source = detail::queryStatus(from, true);
    if (source.isErr()) {
        return Result<Unit, std::string>::Err(source.error());
    }
    if (!source.value().exists) {
        return Result<Unit, std::string>::Err(
            detail::makeError("copyFile", from, "no such file or directory"));
    }
    if (!source.value().isFile) {
        return Result<Unit, std::string>::Err(
            detail::makeError("copyFile", from, "not a regular file"));
    }
    const Result<detail::FileStatus, std::string> destination = detail::queryStatus(to, true);
    if (destination.isErr()) {
        return Result<Unit, std::string>::Err(destination.error());
    }
    if (destination.value().exists && destination.value().isDirectory) {
        return Result<Unit, std::string>::Err(
            detail::makeError("copyFile", to, "destination is a directory"));
    }
    const Result<std::FILE*, std::string> input = detail::openReadFile(from);
    if (input.isErr()) {
        return Result<Unit, std::string>::Err(input.error());
    }
    const Result<std::FILE*, std::string> output = detail::openWriteFile(to);
    if (output.isErr()) {
        std::fclose(input.value());
        return Result<Unit, std::string>::Err(output.error());
    }
    std::vector<char> buffer(64u * 1024u);
    std::string error;
    for (;;) {
        const std::size_t count = std::fread(buffer.data(), 1, buffer.size(), input.value());
        if (count > 0) {
            const std::size_t written = std::fwrite(buffer.data(), 1, count, output.value());
            if (written != count) {
                error = detail::makeError("copyFile", to, detail::platformErrorText(errno));
                break;
            }
        }
        if (count < buffer.size()) {
            if (std::ferror(input.value()) != 0) {
                error = detail::makeError("copyFile", from, detail::platformErrorText(errno));
            }
            break;
        }
    }
    std::fclose(input.value());
    if (std::fclose(output.value()) != 0 && error.empty()) {
        error = detail::makeError("copyFile", to, detail::platformErrorText(errno));
    }
    if (!error.empty()) {
        detail::removeFileEntry(to);
        return Result<Unit, std::string>::Err(std::move(error));
    }
    return Result<Unit, std::string>::Ok(Unit{});
}

inline Result<Path, std::string> currentPath() {
    return detail::currentDirectoryPath();
}

inline Result<Path, std::string> tempDirectoryPath() {
    return detail::tempDirectoryPathImpl();
}

inline Result<std::vector<Path>, std::string> listDirectory(const Path& path) {
    const Result<detail::FileStatus, std::string> status = detail::queryStatus(path, true);
    if (status.isErr()) {
        return Result<std::vector<Path>, std::string>::Err(status.error());
    }
    if (!status.value().exists) {
        return Result<std::vector<Path>, std::string>::Err(
            detail::makeError("listDirectory", path, "no such file or directory"));
    }
    if (!status.value().isDirectory) {
        return Result<std::vector<Path>, std::string>::Err(
            detail::makeError("listDirectory", path, "not a directory"));
    }
    const Result<std::vector<std::string>, std::string> names = detail::readDirectoryNames(path);
    if (names.isErr()) {
        return Result<std::vector<Path>, std::string>::Err(names.error());
    }
    std::vector<Path> entries;
    entries.reserve(names.value().size());
    for (const std::string& name : names.value()) {
        entries.push_back(path / Path(name));
    }
    std::sort(entries.begin(), entries.end(),
              [](const Path& lhs, const Path& rhs) { return lhs.asPosix() < rhs.asPosix(); });
    return Result<std::vector<Path>, std::string>::Ok(std::move(entries));
}

inline Result<std::string, std::string> readText(const Path& path) {
    const Result<std::FILE*, std::string> file = detail::openReadFile(path);
    if (file.isErr()) {
        return Result<std::string, std::string>::Err(file.error());
    }
    std::string result;
    char buffer[8192];
    for (;;) {
        const std::size_t count = std::fread(buffer, 1, sizeof(buffer), file.value());
        if (count > 0) {
            result.append(buffer, count);
        }
        if (count < sizeof(buffer)) {
            if (std::ferror(file.value()) != 0) {
                const int errorNumber = errno;
                std::fclose(file.value());
                return Result<std::string, std::string>::Err(
                    detail::makeError("readText", path, detail::platformErrorText(errorNumber)));
            }
            break;
        }
    }
    std::fclose(file.value());
    return Result<std::string, std::string>::Ok(std::move(result));
}

inline Result<Unit, std::string> writeText(const Path& path, StringView text) {
    const Result<std::FILE*, std::string> file = detail::openWriteFile(path);
    if (file.isErr()) {
        return Result<Unit, std::string>::Err(file.error());
    }
    std::string error;
    if (!text.empty()) {
        const std::size_t written =
            std::fwrite(text.data(), 1, text.size(), file.value());
        if (written != text.size()) {
            error = detail::makeError("writeText", path, detail::platformErrorText(errno));
        }
    }
    if (std::fclose(file.value()) != 0 && error.empty()) {
        error = detail::makeError("writeText", path, detail::platformErrorText(errno));
    }
    if (!error.empty()) {
        return Result<Unit, std::string>::Err(std::move(error));
    }
    return Result<Unit, std::string>::Ok(Unit{});
}

inline Result<Bytes, std::string> readBytes(const Path& path) {
    const Result<std::FILE*, std::string> file = detail::openReadFile(path);
    if (file.isErr()) {
        return Result<Bytes, std::string>::Err(file.error());
    }
    BytesMut result;
    std::uint8_t buffer[8192];
    for (;;) {
        const std::size_t count = std::fread(buffer, 1, sizeof(buffer), file.value());
        if (count > 0) {
            result.append(buffer, count);
        }
        if (count < sizeof(buffer)) {
            if (std::ferror(file.value()) != 0) {
                const int errorNumber = errno;
                std::fclose(file.value());
                return Result<Bytes, std::string>::Err(
                    detail::makeError("readBytes", path, detail::platformErrorText(errorNumber)));
            }
            break;
        }
    }
    std::fclose(file.value());
    return Result<Bytes, std::string>::Ok(result.freeze());
}

inline Result<Unit, std::string> writeBytes(const Path& path, const Bytes& bytes) {
    const Result<std::FILE*, std::string> file = detail::openWriteFile(path);
    if (file.isErr()) {
        return Result<Unit, std::string>::Err(file.error());
    }
    std::string error;
    if (!bytes.empty()) {
        const std::size_t written =
            std::fwrite(bytes.data(), 1, bytes.size(), file.value());
        if (written != bytes.size()) {
            error = detail::makeError("writeBytes", path, detail::platformErrorText(errno));
        }
    }
    if (std::fclose(file.value()) != 0 && error.empty()) {
        error = detail::makeError("writeBytes", path, detail::platformErrorText(errno));
    }
    if (!error.empty()) {
        return Result<Unit, std::string>::Err(std::move(error));
    }
    return Result<Unit, std::string>::Ok(Unit{});
}

// Path convenience wrappers (declared in Path.hpp).
inline Result<bool, std::string> Path::exists() const {
    return ::bbcore::fs::exists(*this);
}

inline Result<bool, std::string> Path::isFile() const {
    return ::bbcore::fs::isFile(*this);
}

inline Result<bool, std::string> Path::isDir() const {
    return ::bbcore::fs::isDirectory(*this);
}

inline Result<bool, std::string> Path::isDirectory() const {
    return ::bbcore::fs::isDirectory(*this);
}

inline Result<std::uint64_t, std::string> Path::fileSize() const {
    return ::bbcore::fs::fileSize(*this);
}

inline Result<std::string, std::string> Path::readText() const {
    return ::bbcore::fs::readText(*this);
}

inline Result<Unit, std::string> Path::writeText(StringView text) const {
    return ::bbcore::fs::writeText(*this, text);
}

inline Result<Bytes, std::string> Path::readBytes() const {
    return ::bbcore::fs::readBytes(*this);
}

inline Result<Unit, std::string> Path::writeBytes(const Bytes& bytes) const {
    return ::bbcore::fs::writeBytes(*this, bytes);
}

inline Result<Unit, std::string> Path::mkdir(bool parents) const {
    if (parents) {
        return ::bbcore::fs::createDirectories(*this);
    }
    return ::bbcore::fs::createDirectory(*this);
}

inline Result<Unit, std::string> Path::rmdir() const {
    return ::bbcore::fs::detail::removeDirectoryEntry(*this);
}

inline Result<Unit, std::string> Path::unlink() const {
    return ::bbcore::fs::detail::removeFileEntry(*this);
}

inline Result<std::vector<Path>, std::string> Path::iterDir() const {
    return ::bbcore::fs::listDirectory(*this);
}

} // namespace fs
} // namespace bbcore
