#pragma once

#include "bbcore/collections/Bytes.hpp"
#include "bbcore/stdx/Result.hpp"
#include "bbcore/stdx/StringView.hpp"
#include "bbcore/stdx/Unit.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace bbcore {
namespace encoding {

// Non-owning sequential binary reader with explicit endianness, LEB128/ZigZag
// varint decoding, and bounds-checked Result returns.
class ByteReader {
public:
    ByteReader(const std::uint8_t* data, std::size_t size) noexcept
        : m_data(data), m_size(size), m_pos(0) {}

    explicit ByteReader(const Bytes& bytes) noexcept
        : m_data(bytes.data()), m_size(bytes.size()), m_pos(0) {}

    explicit ByteReader(const std::vector<std::uint8_t>& bytes) noexcept
        : m_data(bytes.data()), m_size(bytes.size()), m_pos(0) {}

    std::size_t position() const noexcept { return m_pos; }
    std::size_t size() const noexcept { return m_size; }
    std::size_t remaining() const noexcept { return m_size - m_pos; }
    bool empty() const noexcept { return m_pos >= m_size; }

    Result<Unit, std::string> skip(std::size_t count) {
        if (count > remaining()) {
            return Result<Unit, std::string>::Err("ByteReader: unexpected end of buffer");
        }
        m_pos += count;
        return Result<Unit, std::string>::Ok(Unit{});
    }

    Result<std::uint8_t, std::string> readU8() {
        if (remaining() < 1) {
            return Result<std::uint8_t, std::string>::Err("ByteReader: unexpected EOF reading u8");
        }
        return Result<std::uint8_t, std::string>::Ok(m_data[m_pos++]);
    }

    Result<std::uint16_t, std::string> readU16BE() {
        if (remaining() < 2) {
            return Result<std::uint16_t, std::string>::Err("ByteReader: unexpected EOF reading u16be");
        }
        const std::uint16_t value =
            static_cast<std::uint16_t>((static_cast<std::uint16_t>(m_data[m_pos]) << 8) |
                                       static_cast<std::uint16_t>(m_data[m_pos + 1]));
        m_pos += 2;
        return Result<std::uint16_t, std::string>::Ok(value);
    }

    Result<std::uint16_t, std::string> readU16LE() {
        if (remaining() < 2) {
            return Result<std::uint16_t, std::string>::Err("ByteReader: unexpected EOF reading u16le");
        }
        const std::uint16_t value =
            static_cast<std::uint16_t>(static_cast<std::uint16_t>(m_data[m_pos]) |
                                       (static_cast<std::uint16_t>(m_data[m_pos + 1]) << 8));
        m_pos += 2;
        return Result<std::uint16_t, std::string>::Ok(value);
    }

    Result<std::uint32_t, std::string> readU32BE() {
        if (remaining() < 4) {
            return Result<std::uint32_t, std::string>::Err("ByteReader: unexpected EOF reading u32be");
        }
        const std::uint32_t value = (static_cast<std::uint32_t>(m_data[m_pos]) << 24) |
                                    (static_cast<std::uint32_t>(m_data[m_pos + 1]) << 16) |
                                    (static_cast<std::uint32_t>(m_data[m_pos + 2]) << 8) |
                                    static_cast<std::uint32_t>(m_data[m_pos + 3]);
        m_pos += 4;
        return Result<std::uint32_t, std::string>::Ok(value);
    }

    Result<std::uint32_t, std::string> readU32LE() {
        if (remaining() < 4) {
            return Result<std::uint32_t, std::string>::Err("ByteReader: unexpected EOF reading u32le");
        }
        const std::uint32_t value = static_cast<std::uint32_t>(m_data[m_pos]) |
                                    (static_cast<std::uint32_t>(m_data[m_pos + 1]) << 8) |
                                    (static_cast<std::uint32_t>(m_data[m_pos + 2]) << 16) |
                                    (static_cast<std::uint32_t>(m_data[m_pos + 3]) << 24);
        m_pos += 4;
        return Result<std::uint32_t, std::string>::Ok(value);
    }

    Result<std::uint64_t, std::string> readU64BE() {
        if (remaining() < 8) {
            return Result<std::uint64_t, std::string>::Err("ByteReader: unexpected EOF reading u64be");
        }
        std::uint64_t value = 0;
        for (int i = 0; i < 8; ++i) {
            value = (value << 8) | static_cast<std::uint64_t>(m_data[m_pos + static_cast<std::size_t>(i)]);
        }
        m_pos += 8;
        return Result<std::uint64_t, std::string>::Ok(value);
    }

    Result<std::uint64_t, std::string> readU64LE() {
        if (remaining() < 8) {
            return Result<std::uint64_t, std::string>::Err("ByteReader: unexpected EOF reading u64le");
        }
        std::uint64_t value = 0;
        for (int i = 7; i >= 0; --i) {
            value = (value << 8) | static_cast<std::uint64_t>(m_data[m_pos + static_cast<std::size_t>(i)]);
        }
        m_pos += 8;
        return Result<std::uint64_t, std::string>::Ok(value);
    }

    Result<std::int16_t, std::string> readI16BE() {
        return readU16BE().map([](std::uint16_t v) { return static_cast<std::int16_t>(v); });
    }

    Result<std::int16_t, std::string> readI16LE() {
        return readU16LE().map([](std::uint16_t v) { return static_cast<std::int16_t>(v); });
    }

    Result<std::int32_t, std::string> readI32BE() {
        return readU32BE().map([](std::uint32_t v) { return static_cast<std::int32_t>(v); });
    }

    Result<std::int32_t, std::string> readI32LE() {
        return readU32LE().map([](std::uint32_t v) { return static_cast<std::int32_t>(v); });
    }

    Result<std::int64_t, std::string> readI64BE() {
        return readU64BE().map([](std::uint64_t v) { return static_cast<std::int64_t>(v); });
    }

    Result<std::int64_t, std::string> readI64LE() {
        return readU64LE().map([](std::uint64_t v) { return static_cast<std::int64_t>(v); });
    }

    Result<float, std::string> readF32BE() {
        return readU32BE().map([](std::uint32_t bits) {
            float out = 0.0f;
            std::memcpy(&out, &bits, sizeof(out));
            return out;
        });
    }

    Result<float, std::string> readF32LE() {
        return readU32LE().map([](std::uint32_t bits) {
            float out = 0.0f;
            std::memcpy(&out, &bits, sizeof(out));
            return out;
        });
    }

    Result<double, std::string> readF64BE() {
        return readU64BE().map([](std::uint64_t bits) {
            double out = 0.0;
            std::memcpy(&out, &bits, sizeof(out));
            return out;
        });
    }

    Result<double, std::string> readF64LE() {
        return readU64LE().map([](std::uint64_t bits) {
            double out = 0.0;
            std::memcpy(&out, &bits, sizeof(out));
            return out;
        });
    }

    // Unsigned LEB128 varint (up to 10 bytes for 64-bit values).
    Result<std::uint64_t, std::string> readVarintU64() {
        std::uint64_t value = 0;
        unsigned shift = 0;
        const std::size_t savedPos = m_pos;
        for (int i = 0; i < 10; ++i) {
            if (remaining() == 0) {
                m_pos = savedPos;
                return Result<std::uint64_t, std::string>::Err(
                    "ByteReader: truncated varint");
            }
            const std::uint8_t byte = m_data[m_pos++];
            if (i == 9 && (byte & 0xFEu) != 0) {
                m_pos = savedPos;
                return Result<std::uint64_t, std::string>::Err(
                    "ByteReader: varint overflow");
            }
            value |= static_cast<std::uint64_t>(byte & 0x7Fu) << shift;
            if ((byte & 0x80u) == 0) {
                return Result<std::uint64_t, std::string>::Ok(value);
            }
            shift += 7;
        }
        m_pos = savedPos;
        return Result<std::uint64_t, std::string>::Err("ByteReader: varint overflow");
    }

    // ZigZag-decoded signed 64-bit varint.
    Result<std::int64_t, std::string> readVarintI64() {
        return readVarintU64().map([](std::uint64_t encoded) {
            return static_cast<std::int64_t>((encoded >> 1) ^ (0ULL - (encoded & 1ULL)));
        });
    }

    Result<std::vector<std::uint8_t>, std::string> readBytes(std::size_t count) {
        if (count > remaining()) {
            return Result<std::vector<std::uint8_t>, std::string>::Err(
                "ByteReader: unexpected EOF reading bytes");
        }
        if (count == 0) {
            return Result<std::vector<std::uint8_t>, std::string>::Ok(
                std::vector<std::uint8_t>());
        }
        std::vector<std::uint8_t> out(m_data + m_pos, m_data + m_pos + count);
        m_pos += count;
        return Result<std::vector<std::uint8_t>, std::string>::Ok(std::move(out));
    }

    Result<std::string, std::string> readString(std::size_t count) {
        if (count > remaining()) {
            return Result<std::string, std::string>::Err(
                "ByteReader: unexpected EOF reading string");
        }
        if (count == 0) {
            return Result<std::string, std::string>::Ok(std::string());
        }
        std::string out(reinterpret_cast<const char*>(m_data + m_pos), count);
        m_pos += count;
        return Result<std::string, std::string>::Ok(std::move(out));
    }

private:
    const std::uint8_t* m_data;
    std::size_t m_size;
    std::size_t m_pos;
};

// Sequential binary writer backed by BytesMut (owned or borrowed) with
// explicit endianness and LEB128/ZigZag varint encoding.
class ByteWriter {
public:
    ByteWriter() : m_owned(), m_target(&m_owned) {}

    explicit ByteWriter(std::size_t reserveCapacity)
        : m_owned(reserveCapacity), m_target(&m_owned) {}

    explicit ByteWriter(BytesMut& external) noexcept : m_owned(), m_target(&external) {}

    std::size_t size() const noexcept { return m_target->size(); }
    bool empty() const noexcept { return m_target->empty(); }
    const std::uint8_t* data() const noexcept { return m_target->data(); }
    void clear() noexcept { m_target->clear(); }

    Bytes freeze() { return m_target->freeze(); }
    Bytes copyToBytes() const { return m_target->copyToBytes(); }

    void writeU8(std::uint8_t value) { m_target->append(&value, 1); }

    void writeU16BE(std::uint16_t value) {
        const std::uint8_t buf[2] = {
            static_cast<std::uint8_t>((value >> 8) & 0xFFu),
            static_cast<std::uint8_t>(value & 0xFFu),
        };
        m_target->append(buf, 2);
    }

    void writeU16LE(std::uint16_t value) {
        const std::uint8_t buf[2] = {
            static_cast<std::uint8_t>(value & 0xFFu),
            static_cast<std::uint8_t>((value >> 8) & 0xFFu),
        };
        m_target->append(buf, 2);
    }

    void writeU32BE(std::uint32_t value) {
        const std::uint8_t buf[4] = {
            static_cast<std::uint8_t>((value >> 24) & 0xFFu),
            static_cast<std::uint8_t>((value >> 16) & 0xFFu),
            static_cast<std::uint8_t>((value >> 8) & 0xFFu),
            static_cast<std::uint8_t>(value & 0xFFu),
        };
        m_target->append(buf, 4);
    }

    void writeU32LE(std::uint32_t value) {
        const std::uint8_t buf[4] = {
            static_cast<std::uint8_t>(value & 0xFFu),
            static_cast<std::uint8_t>((value >> 8) & 0xFFu),
            static_cast<std::uint8_t>((value >> 16) & 0xFFu),
            static_cast<std::uint8_t>((value >> 24) & 0xFFu),
        };
        m_target->append(buf, 4);
    }

    void writeU64BE(std::uint64_t value) {
        std::uint8_t buf[8];
        for (int i = 7; i >= 0; --i) {
            buf[i] = static_cast<std::uint8_t>(value & 0xFFu);
            value >>= 8;
        }
        m_target->append(buf, 8);
    }

    void writeU64LE(std::uint64_t value) {
        std::uint8_t buf[8];
        for (int i = 0; i < 8; ++i) {
            buf[i] = static_cast<std::uint8_t>(value & 0xFFu);
            value >>= 8;
        }
        m_target->append(buf, 8);
    }

    void writeI16BE(std::int16_t value) { writeU16BE(static_cast<std::uint16_t>(value)); }
    void writeI16LE(std::int16_t value) { writeU16LE(static_cast<std::uint16_t>(value)); }
    void writeI32BE(std::int32_t value) { writeU32BE(static_cast<std::uint32_t>(value)); }
    void writeI32LE(std::int32_t value) { writeU32LE(static_cast<std::uint32_t>(value)); }
    void writeI64BE(std::int64_t value) { writeU64BE(static_cast<std::uint64_t>(value)); }
    void writeI64LE(std::int64_t value) { writeU64LE(static_cast<std::uint64_t>(value)); }

    void writeF32BE(float value) {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        writeU32BE(bits);
    }

    void writeF32LE(float value) {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        writeU32LE(bits);
    }

    void writeF64BE(double value) {
        std::uint64_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        writeU64BE(bits);
    }

    void writeF64LE(double value) {
        std::uint64_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        writeU64LE(bits);
    }

    void writeVarintU64(std::uint64_t value) {
        std::uint8_t buf[10];
        std::size_t n = 0;
        while (value >= 0x80u) {
            buf[n++] = static_cast<std::uint8_t>((value & 0x7Fu) | 0x80u);
            value >>= 7;
        }
        buf[n++] = static_cast<std::uint8_t>(value);
        m_target->append(buf, n);
    }

    void writeVarintI64(std::int64_t value) {
        const std::uint64_t u = static_cast<std::uint64_t>(value);
        const std::uint64_t zigzag = (u << 1) ^ (0ULL - (u >> 63));
        writeVarintU64(zigzag);
    }

    void writeBytes(const void* data, std::size_t size) { m_target->append(data, size); }
    void writeBytes(const Bytes& bytes) { m_target->appendBytes(bytes); }
    void writeString(StringView text) { m_target->append(text.data(), text.size()); }

private:
    BytesMut m_owned;
    BytesMut* m_target;
};

}  // namespace encoding
}  // namespace bbcore
