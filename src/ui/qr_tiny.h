#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

// Ultra-lightweight, zero-dependency QR Code encoder (Version 2: 25x25, EC Level L, up to 32 bytes;
// auto-upgrades to Version 3: 29x29, EC Level L, up to 53 bytes) for local Wi-Fi URLs on 1-bit e-Paper.
// Fits cleanly at 2x scale (50x50 or 58x58 px) inside our 250x122 landscape display.
namespace TinyQR {

struct Matrix {
    int size = 0;                 // 25 (V2) or 29 (V3)
    uint8_t modules[32][32];      // 1 = black, 0 = white
    uint8_t is_func[32][32];      // 1 = reserved function pattern

    bool get(int x, int y) const {
        if (x < 0 || y < 0 || x >= size || y >= size) return false;
        return modules[y][x] != 0;
    }
};

namespace detail {

inline uint8_t gf_mul(uint8_t x, uint8_t y) {
    uint8_t r = 0;
    for (int i = 7; i >= 0; --i) {
        r = static_cast<uint8_t>((r << 1) ^ ((r >> 7) * 0x1D));
        r ^= static_cast<uint8_t>(((y >> i) & 1) * x);
    }
    return r;
}

inline void rs_compute_ecc(const uint8_t* data, int data_len, uint8_t* ecc, int ecc_len) {
    uint8_t gen[20] = {};
    gen[ecc_len - 1] = 1;
    uint8_t root = 1;
    for (int i = 0; i < ecc_len; ++i) {
        for (int j = 0; j < ecc_len; ++j) {
            gen[j] = gf_mul(gen[j], root);
            if (j + 1 < ecc_len) gen[j] ^= gen[j + 1];
        }
        root = gf_mul(root, 0x02);
    }
    std::memset(ecc, 0, static_cast<size_t>(ecc_len));
    for (int i = 0; i < data_len; ++i) {
        uint8_t factor = data[i] ^ ecc[0];
        std::memmove(ecc, ecc + 1, static_cast<size_t>(ecc_len - 1));
        ecc[ecc_len - 1] = 0;
        for (int j = 0; j < ecc_len; ++j) {
            ecc[j] ^= gf_mul(gen[j], factor);
        }
    }
}

inline void set_func(Matrix& m, int x, int y, bool dark) {
    if (x < 0 || y < 0 || x >= m.size || y >= m.size) return;
    m.modules[y][x] = dark ? 1 : 0;
    m.is_func[y][x] = 1;
}

inline void draw_finder(Matrix& m, int cx, int cy) {
    for (int dy = -4; dy <= 4; ++dy) {
        for (int dx = -4; dx <= 4; ++dx) {
            int d = std::max(std::abs(dx), std::abs(dy));
            set_func(m, cx + dx, cy + dy, d != 2 && d != 4);
        }
    }
}

inline void draw_alignment(Matrix& m, int cx, int cy) {
    for (int dy = -2; dy <= 2; ++dy) {
        for (int dx = -2; dx <= 2; ++dx) {
            int d = std::max(std::abs(dx), std::abs(dy));
            set_func(m, cx + dx, cy + dy, d != 1);
        }
    }
}

inline void draw_format_bits(Matrix& m, int mask_id) {
    // EC Level L = 01 (bits 4..3), mask_id = 0..7 (bits 2..0)
    int data = (1 << 3) | (mask_id & 7);
    int rem = data;
    for (int i = 0; i < 10; ++i) rem = (rem << 1) ^ ((rem >> 9) * 0x537);
    int bits = ((data << 10) | rem) ^ 0x5412;

    for (int i = 0; i <= 5; ++i) set_func(m, 8, i, ((bits >> i) & 1) != 0);
    set_func(m, 8, 7, ((bits >> 6) & 1) != 0);
    set_func(m, 8, 8, ((bits >> 7) & 1) != 0);
    set_func(m, 7, 8, ((bits >> 8) & 1) != 0);
    for (int i = 9; i < 15; ++i) set_func(m, 14 - i, 8, ((bits >> i) & 1) != 0);

    for (int i = 0; i < 8; ++i) set_func(m, m.size - 1 - i, 8, ((bits >> i) & 1) != 0);
    for (int i = 8; i < 15; ++i) set_func(m, 8, m.size - 15 + i, ((bits >> i) & 1) != 0);
    set_func(m, 8, m.size - 8, true); // Dark module
}

} // namespace detail

inline bool encode(const std::string& text, Matrix& out) {
    int len = static_cast<int>(text.size());
    if (len <= 0 || len > 53) return false;

    // Version 2-L: 25x25, 34 data codewords, 10 EC codewords (max 32 bytes payload)
    // Version 3-L: 29x29, 55 data codewords, 15 EC codewords (max 53 bytes payload)
    const bool v3 = (len > 32);
    const int size = v3 ? 29 : 25;
    const int data_cw = v3 ? 55 : 34;
    const int ecc_cw  = v3 ? 15 : 10;
    const int align_pos = v3 ? 22 : 18;

    uint8_t cw[72] = {};
    int bit_pos = 0;
    auto push_bits = [&](uint32_t val, int n) {
        for (int i = n - 1; i >= 0; --i) {
            if ((val >> i) & 1U) {
                cw[bit_pos >> 3] |= static_cast<uint8_t>(0x80 >> (bit_pos & 7));
            }
            bit_pos++;
        }
    };

    // Byte mode (0100) + 8-bit length + payload + terminator
    push_bits(0x4, 4);
    push_bits(static_cast<uint32_t>(len), 8);
    for (int i = 0; i < len; ++i) {
        push_bits(static_cast<unsigned char>(text[i]), 8);
    }
    int cap_bits = data_cw * 8;
    int term = std::min(4, cap_bits - bit_pos);
    push_bits(0, term);
    while (bit_pos & 7) push_bits(0, 1);

    // Pad codewords 0xEC, 0x11
    int pad_idx = 0;
    while (bit_pos < cap_bits) {
        push_bits((pad_idx++ & 1) ? 0x11 : 0xEC, 8);
    }

    // Compute Reed-Solomon ECC
    detail::rs_compute_ecc(cw, data_cw, cw + data_cw, ecc_cw);

    // Build QR matrix
    std::memset(&out, 0, sizeof(out));
    out.size = size;

    // Timing patterns
    for (int i = 0; i < size; ++i) {
        detail::set_func(out, 6, i, (i & 1) == 0);
        detail::set_func(out, i, 6, (i & 1) == 0);
    }
    // Finder patterns + alignment pattern
    detail::draw_finder(out, 3, 3);
    detail::draw_finder(out, size - 4, 3);
    detail::draw_finder(out, 3, size - 4);
    detail::draw_alignment(out, align_pos, align_pos);

    // Reserve format areas with Mask 0 ((x + y) % 2 == 0)
    constexpr int MASK_ID = 0;
    detail::draw_format_bits(out, MASK_ID);

    // Zig-zag upward/downward data bit placement with Mask 0
    int total_bits = (data_cw + ecc_cw) * 8;
    int bi = 0;
    for (int right = size - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        for (int vert = 0; vert < size; ++vert) {
            for (int j = 0; j < 2; ++j) {
                int x = right - j;
                bool upward = (((right + 1) & 2) == 0);
                int y = upward ? (size - 1 - vert) : vert;
                if (!out.is_func[y][x]) {
                    bool dark = false;
                    if (bi < total_bits) {
                        dark = ((cw[bi >> 3] >> (7 - (bi & 7))) & 1) != 0;
                        bi++;
                    }
                    if (((x + y) & 1) == 0) dark = !dark; // Mask 0
                    out.modules[y][x] = dark ? 1 : 0;
                }
            }
        }
    }
    return true;
}

} // namespace TinyQR
