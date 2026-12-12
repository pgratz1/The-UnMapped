// P6-03 13.2: the chain code of a road's cells.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "worldgen/core/error.hpp"
#include "worldgen/db/result.hpp"
#include "worldgen/derive/routes.hpp"

namespace worldgen::derive {

namespace {

// P1-00 2.3: the D8 offsets by code.
constexpr std::int32_t DX[8] = {1, 1, 0, -1, -1, -1, 0, 1};
constexpr std::int32_t DY[8] = {0, 1, 1, 1, 0, -1, -1, -1};

void put_varint(std::vector<std::uint8_t>& out, std::uint64_t v) {
    while (v >= 0x80U) {
        out.push_back(static_cast<std::uint8_t>((v & 0x7FU) | 0x80U));
        v >>= 7U;
    }
    out.push_back(static_cast<std::uint8_t>(v));
}

// Reads a minimal unsigned LEB128 varint at pos; false when it is
// truncated, not minimal or above 2^35.
bool get_varint(std::span<const std::uint8_t> blob, std::size_t& pos, std::uint64_t& v) {
    v = 0;
    unsigned shift = 0;
    for (int k = 0; k < 5; ++k) {
        if (pos >= blob.size()) {
            return false;
        }
        const std::uint8_t b = blob[pos++];
        v |= std::uint64_t{b & 0x7FU} << shift;
        if ((b & 0x80U) == 0U) {
            return !(k > 0 && b == 0U);  // minimal: no final zero group after a continuation
        }
        shift += 7U;
    }
    return false;
}

db::Error bad(const std::string& why) {
    return db::Error{db::ErrorCode::corrupt_layer, "bad points: " + why};
}

}  // namespace

std::vector<std::uint8_t> encode_points(std::span<const std::int32_t> cells, std::int32_t n_map) {
    if (n_map < 1) {
        fatal("encode_points: map size below 1");
    }
    const std::int64_t n = n_map;
    std::vector<std::uint8_t> out;
    put_varint(out, static_cast<std::uint64_t>(cells.size()));
    if (cells.empty()) {
        return out;
    }
    const auto check = [n](std::int32_t c) {
        if (c < 0 || std::int64_t{c} >= n * n) {
            fatal("encode_points: a cell outside the map");
        }
    };
    check(cells[0]);
    put_varint(out, static_cast<std::uint64_t>(cells[0] % n_map));
    put_varint(out, static_cast<std::uint64_t>(cells[0] / n_map));
    std::uint8_t pending = 0;
    bool half = false;
    for (std::size_t k = 1; k < cells.size(); ++k) {
        check(cells[k]);
        const std::int32_t dx = cells[k] % n_map - cells[k - 1] % n_map;
        const std::int32_t dy = cells[k] / n_map - cells[k - 1] / n_map;
        int code = -1;
        for (int d = 0; d < 8; ++d) {
            if (DX[d] == dx && DY[d] == dy) {
                code = d;
            }
        }
        if (code < 0) {
            fatal("encode_points: a step is not to an 8-neighbour");
        }
        if (!half) {
            pending = static_cast<std::uint8_t>(code);
            half = true;
        } else {
            out.push_back(static_cast<std::uint8_t>(pending | static_cast<std::uint8_t>(code << 4)));
            half = false;
        }
    }
    if (half) {
        out.push_back(pending);
    }
    return out;
}

db::Result<std::vector<std::int32_t>> decode_points(std::span<const std::uint8_t> blob, std::int32_t n_map) {
    if (n_map < 1) {
        return bad("map size below 1");
    }
    std::size_t pos = 0;
    std::uint64_t count = 0;
    if (!get_varint(blob, pos, count)) {
        return bad("the cell count is not a minimal varint");
    }
    const std::uint64_t nn = std::uint64_t{static_cast<std::uint32_t>(n_map)} * static_cast<std::uint32_t>(n_map);
    if (count > nn) {
        return bad("more cells than the map holds");
    }
    std::vector<std::int32_t> cells;
    if (count == 0) {
        if (pos != blob.size()) {
            return bad("trailing bytes");
        }
        return cells;
    }
    std::uint64_t x = 0;
    std::uint64_t y = 0;
    if (!get_varint(blob, pos, x) || !get_varint(blob, pos, y)) {
        return bad("the first cell is not a pair of minimal varints");
    }
    const std::uint64_t n = static_cast<std::uint32_t>(n_map);
    if (x >= n || y >= n) {
        return bad("the first cell is outside the map");
    }
    cells.reserve(static_cast<std::size_t>(count));
    std::int64_t cx = static_cast<std::int64_t>(x);
    std::int64_t cy = static_cast<std::int64_t>(y);
    cells.push_back(static_cast<std::int32_t>(cy * n_map + cx));
    const std::uint64_t steps = count - 1U;
    const std::uint64_t bytes = (steps + 1U) / 2U;
    if (blob.size() - pos != bytes) {
        return blob.size() - pos < bytes ? bad("too few step bytes") : bad("trailing bytes");
    }
    for (std::uint64_t k = 0; k < steps; ++k) {
        const std::uint8_t b = blob[pos + static_cast<std::size_t>(k / 2U)];
        const unsigned code = (k % 2U == 0U) ? (b & 0x0FU) : (b >> 4U);
        if (code > 7U) {
            return bad("a step code above 7");
        }
        cx += DX[code];
        cy += DY[code];
        if (cx < 0 || cy < 0 || cx >= n_map || cy >= n_map) {
            return bad("a step leaves the map");
        }
        cells.push_back(static_cast<std::int32_t>(cy * n_map + cx));
    }
    if (steps % 2U == 1U && (blob.back() >> 4U) != 0U) {
        return bad("a non-zero padding nibble");
    }
    return cells;
}

}  // namespace worldgen::derive
