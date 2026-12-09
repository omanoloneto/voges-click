#include "infrastructure/packbits.h"

#include <algorithm>
#include <cstddef>

namespace click::infrastructure {

namespace {

constexpr std::size_t longestBlock = 128;
constexpr std::size_t shortestRun = 3;

} // namespace

std::vector<std::uint8_t> packBits(std::span<const std::uint8_t> row)
{
    std::vector<std::uint8_t> packed;
    std::size_t at = 0;
    while (at < row.size()) {
        std::size_t run = 1;
        while (at + run < row.size() && run < longestBlock && row[at + run] == row[at]) {
            ++run;
        }
        if (run >= shortestRun) {
            packed.push_back(static_cast<std::uint8_t>(257 - run));
            packed.push_back(row[at]);
            at += run;
            continue;
        }
        const std::size_t start = at;
        while (at < row.size() && at - start < longestBlock) {
            if (at + 2 < row.size() && row[at] == row[at + 1] && row[at] == row[at + 2]) {
                break;
            }
            ++at;
        }
        packed.push_back(static_cast<std::uint8_t>(at - start - 1));
        packed.insert(packed.end(), row.begin() + static_cast<std::ptrdiff_t>(start),
            row.begin() + static_cast<std::ptrdiff_t>(at));
    }
    return packed;
}

void unpackBits(std::span<const std::uint8_t> source, std::span<std::uint8_t> target) noexcept
{
    std::size_t from = 0;
    std::size_t to = 0;
    while (from < source.size() && to < target.size()) {
        const std::uint8_t header = source[from++];
        // 128 não quer dizer nada: alguns programas o usam para preencher
        if (header == 128) {
            continue;
        }
        if (header > 128) {
            if (from >= source.size()) {
                return;
            }
            const std::uint8_t value = source[from++];
            const std::size_t count = std::min<std::size_t>(257U - header, target.size() - to);
            std::fill_n(target.begin() + static_cast<std::ptrdiff_t>(to), count, value);
            to += count;
            continue;
        }
        const std::size_t count =
            std::min({std::size_t {header} + 1, source.size() - from, target.size() - to});
        std::copy_n(source.begin() + static_cast<std::ptrdiff_t>(from), count,
            target.begin() + static_cast<std::ptrdiff_t>(to));
        from += count;
        to += count;
    }
}

} // namespace click::infrastructure
