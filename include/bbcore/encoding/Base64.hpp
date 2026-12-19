#pragma once

#include "bbcore/stdx/Result.hpp"
#include "bbcore/stdx/StringView.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace bbcore {
namespace encoding {

namespace detail {

inline std::string base64EncodeImpl(const std::uint8_t* data,
                                    std::size_t size,
                                    const char* alphabet,
                                    bool pad) {
    if (size == 0) {
        return std::string();
    }
    std::string out;
    out.reserve(((size + 2) / 3) * 4);

    std::size_t i = 0;
    while (i + 3 <= size) {
        const std::uint32_t triple = (static_cast<std::uint32_t>(data[i]) << 16) |
                                     (static_cast<std::uint32_t>(data[i + 1]) << 8) |
                                     static_cast<std::uint32_t>(data[i + 2]);
        out.push_back(alphabet[(triple >> 18) & 0x3Fu]);
        out.push_back(alphabet[(triple >> 12) & 0x3Fu]);
        out.push_back(alphabet[(triple >> 6) & 0x3Fu]);
        out.push_back(alphabet[triple & 0x3Fu]);
        i += 3;
    }

    const std::size_t rem = size - i;
    if (rem == 1) {
        const std::uint32_t v = static_cast<std::uint32_t>(data[i]) << 16;
        out.push_back(alphabet[(v >> 18) & 0x3Fu]);
        out.push_back(alphabet[(v >> 12) & 0x3Fu]);
        if (pad) {
            out.push_back('=');
            out.push_back('=');
        }
    } else if (rem == 2) {
        const std::uint32_t v = (static_cast<std::uint32_t>(data[i]) << 16) |
                                (static_cast<std::uint32_t>(data[i + 1]) << 8);
        out.push_back(alphabet[(v >> 18) & 0x3Fu]);
        out.push_back(alphabet[(v >> 12) & 0x3Fu]);
        out.push_back(alphabet[(v >> 6) & 0x3Fu]);
        if (pad) {
            out.push_back('=');
        }
    }
    return out;
}

inline int base64DecodeChar(unsigned char ch, bool urlSafe) noexcept {
    if (ch >= 'A' && ch <= 'Z') {
        return static_cast<int>(ch - 'A');
    }
    if (ch >= 'a' && ch <= 'z') {
        return static_cast<int>(ch - 'a') + 26;
    }
    if (ch >= '0' && ch <= '9') {
        return static_cast<int>(ch - '0') + 52;
    }
    if (!urlSafe) {
        if (ch == '+') {
            return 62;
        }
        if (ch == '/') {
            return 63;
        }
    } else {
        if (ch == '-') {
            return 62;
        }
        if (ch == '_') {
            return 63;
        }
    }
    return -1;
}

inline Result<std::vector<std::uint8_t>, std::string> base64DecodeImpl(StringView input,
                                                                       bool urlSafe) {
    if (input.empty()) {
        return Result<std::vector<std::uint8_t>, std::string>::Ok(std::vector<std::uint8_t>());
    }

    std::size_t len = input.size();
    std::size_t padCount = 0;
    if (!urlSafe) {
        if (len % 4 != 0) {
            return Result<std::vector<std::uint8_t>, std::string>::Err(
                "base64Decode: invalid length");
        }
        if (len >= 1 && input[len - 1] == '=') {
            ++padCount;
        }
        if (len >= 2 && input[len - 2] == '=') {
            ++padCount;
        }
        len -= padCount;
    } else {
        while (len > 0 && input[len - 1] == '=') {
            --len;
            ++padCount;
        }
        if (padCount > 2 || (padCount > 0 && (len == 0 || (len + padCount) % 4 != 0))) {
            return Result<std::vector<std::uint8_t>, std::string>::Err(
                "base64DecodeUrl: invalid padding");
        }
        if (len % 4 == 1) {
            return Result<std::vector<std::uint8_t>, std::string>::Err(
                "base64DecodeUrl: invalid length");
        }
    }

    std::vector<std::uint8_t> out;
    out.reserve((len * 3) / 4);

    std::size_t i = 0;
    while (i + 4 <= len) {
        const int v0 = base64DecodeChar(static_cast<unsigned char>(input[i]), urlSafe);
        const int v1 = base64DecodeChar(static_cast<unsigned char>(input[i + 1]), urlSafe);
        const int v2 = base64DecodeChar(static_cast<unsigned char>(input[i + 2]), urlSafe);
        const int v3 = base64DecodeChar(static_cast<unsigned char>(input[i + 3]), urlSafe);
        if (v0 < 0 || v1 < 0 || v2 < 0 || v3 < 0) {
            return Result<std::vector<std::uint8_t>, std::string>::Err(
                "base64Decode: invalid character");
        }
        const std::uint32_t triple = (static_cast<std::uint32_t>(v0) << 18) |
                                     (static_cast<std::uint32_t>(v1) << 12) |
                                     (static_cast<std::uint32_t>(v2) << 6) |
                                     static_cast<std::uint32_t>(v3);
        out.push_back(static_cast<std::uint8_t>((triple >> 16) & 0xFFu));
        out.push_back(static_cast<std::uint8_t>((triple >> 8) & 0xFFu));
        out.push_back(static_cast<std::uint8_t>(triple & 0xFFu));
        i += 4;
    }

    const std::size_t rem = len - i;
    if (rem == 2) {
        const int v0 = base64DecodeChar(static_cast<unsigned char>(input[i]), urlSafe);
        const int v1 = base64DecodeChar(static_cast<unsigned char>(input[i + 1]), urlSafe);
        if (v0 < 0 || v1 < 0) {
            return Result<std::vector<std::uint8_t>, std::string>::Err(
                "base64Decode: invalid character");
        }
        const std::uint32_t v =
            (static_cast<std::uint32_t>(v0) << 18) | (static_cast<std::uint32_t>(v1) << 12);
        out.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFFu));
    } else if (rem == 3) {
        const int v0 = base64DecodeChar(static_cast<unsigned char>(input[i]), urlSafe);
        const int v1 = base64DecodeChar(static_cast<unsigned char>(input[i + 1]), urlSafe);
        const int v2 = base64DecodeChar(static_cast<unsigned char>(input[i + 2]), urlSafe);
        if (v0 < 0 || v1 < 0 || v2 < 0) {
            return Result<std::vector<std::uint8_t>, std::string>::Err(
                "base64Decode: invalid character");
        }
        const std::uint32_t v = (static_cast<std::uint32_t>(v0) << 18) |
                                (static_cast<std::uint32_t>(v1) << 12) |
                                (static_cast<std::uint32_t>(v2) << 6);
        out.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFFu));
        out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFFu));
    } else if (rem == 1) {
        return Result<std::vector<std::uint8_t>, std::string>::Err(
            "base64Decode: invalid trailing quantum");
    }

    return Result<std::vector<std::uint8_t>, std::string>::Ok(std::move(out));
}

}  // namespace detail

inline std::string base64Encode(const void* data, std::size_t size) {
    static const char kStdAlphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    return detail::base64EncodeImpl(
        static_cast<const std::uint8_t*>(data), size, kStdAlphabet, true);
}

inline std::string base64Encode(StringView text) {
    return base64Encode(text.data(), text.size());
}

inline std::string base64EncodeUrl(const void* data, std::size_t size, bool pad = false) {
    static const char kUrlAlphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    return detail::base64EncodeImpl(
        static_cast<const std::uint8_t*>(data), size, kUrlAlphabet, pad);
}

inline std::string base64EncodeUrl(StringView text, bool pad = false) {
    return base64EncodeUrl(text.data(), text.size(), pad);
}

inline Result<std::vector<std::uint8_t>, std::string> base64Decode(StringView input) {
    return detail::base64DecodeImpl(input, false);
}

inline Result<std::vector<std::uint8_t>, std::string> base64DecodeUrl(StringView input) {
    return detail::base64DecodeImpl(input, true);
}

}  // namespace encoding
}  // namespace bbcore
