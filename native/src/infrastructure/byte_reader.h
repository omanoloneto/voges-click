#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace click::infrastructure {

// Lê números big endian de bytes que vieram de fora. Nunca passa do fim: a
// leitura que não cabe marca a falha e devolve zero, e as seguintes também.
// Quem usa confere failed() antes de confiar no que leu.
class ByteReader {
public:
    explicit ByteReader(std::span<const std::uint8_t> bytes) noexcept
        : m_bytes(bytes)
    {
    }

    [[nodiscard]] bool failed() const noexcept { return m_failed; }
    [[nodiscard]] std::size_t position() const noexcept { return m_position; }

    // Se os count bytes seguintes existem, sem andar.
    [[nodiscard]] bool has(std::size_t count) const noexcept
    {
        return !m_failed && count <= m_bytes.size() - m_position;
    }

    // position precisa estar dentro dos bytes, ou no fim deles.
    void seek(std::size_t position) noexcept
    {
        if (m_failed || position > m_bytes.size()) {
            m_failed = true;
            return;
        }
        m_position = position;
    }

    void skip(std::size_t count) noexcept { static_cast<void>(take(count)); }

    // Os count bytes seguintes como estão; vazio quando não cabem.
    [[nodiscard]] std::span<const std::uint8_t> take(std::size_t count) noexcept
    {
        if (!has(count)) {
            m_failed = true;
            return {};
        }
        const auto taken = m_bytes.subspan(m_position, count);
        m_position += count;
        return taken;
    }

    [[nodiscard]] std::uint8_t u8() noexcept
    {
        const auto bytes = take(1);
        return bytes.empty() ? 0 : bytes[0];
    }

    [[nodiscard]] std::uint16_t u16() noexcept
    {
        const auto bytes = take(2);
        return bytes.empty()
            ? 0
            : static_cast<std::uint16_t>((unsigned {bytes[0]} << 8U) | unsigned {bytes[1]});
    }

    [[nodiscard]] std::int16_t i16() noexcept { return static_cast<std::int16_t>(u16()); }

    [[nodiscard]] std::uint32_t u32() noexcept
    {
        const auto bytes = take(4);
        if (bytes.empty()) {
            return 0;
        }
        return (std::uint32_t {bytes[0]} << 24U) | (std::uint32_t {bytes[1]} << 16U)
            | (std::uint32_t {bytes[2]} << 8U) | std::uint32_t {bytes[3]};
    }

    [[nodiscard]] std::int32_t i32() noexcept { return static_cast<std::int32_t>(u32()); }

private:
    std::span<const std::uint8_t> m_bytes;
    std::size_t m_position = 0;
    bool m_failed = false;
};

} // namespace click::infrastructure
