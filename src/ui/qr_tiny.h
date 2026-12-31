#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

// Ultra-lightweight, zero-dependency QR Code encoder for 1-bit e-Paper:
// - Version 2 (25x25): EC Level M for <= 26 bytes (all local URLs), EC Level L for 27..32 bytes.
// - Version 3 (29x29): EC Level M for 33..42 bytes (Wi-Fi WPA QR), EC Level L for 43..53 bytes.
// Evaluates ISO/IEC 18004 penalty scores across Masks 0, 2, 4, 6 and selects the cleanest mask
// for fast smartphone camera lock on matte e-Paper.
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
    uint8_t gen[32] = {};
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

inline void draw_format_bits(Matrix& m, int ec_bits, int mask_id) {
    // ISO/IEC 18004 EC indicator: M = 00 (0), L = 01 (1); mask_id = 0..7
    int data = ((ec_bits & 3) << 3) | (mask_id & 7);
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

inline bool mask_predicate(int mask_id, int x, int y) {
    switch (mask_id) {
        case 0: return ((x + y) & 1) == 0;
        case 2: return (x % 3) == 0;
        case 4: return (((y / 2) + (x / 3)) & 1) == 0;
        case 6: return ((((x * y) & 1) + ((x * y) % 3)) & 1) == 0;
        default: return ((x + y) & 1) == 0;
    }
}

inline int compute_penalty(const Matrix& m) {
    const int n = m.size;
    int score = 0;

    // Rule 1: Runs of >= 5 same-color modules in rows and columns
    for (int y = 0; y < n; ++y) {
        int run_len = 1;
        uint8_t prev = m.modules[y][0];
        for (int x = 1; x < n; ++x) {
            if (m.modules[y][x] == prev) {
                run_len++;
            } else {
                if (run_len >= 5) score += 3 + (run_len - 5);
                prev = m.modules[y][x];
                run_len = 1;
            }
        }
        if (run_len >= 5) score += 3 + (run_len - 5);
    }
    for (int x = 0; x < n; ++x) {
        int run_len = 1;
        uint8_t prev = m.modules[0][x];
        for (int y = 1; y < n; ++y) {
            if (m.modules[y][x] == prev) {
                run_len++;
            } else {
                if (run_len >= 5) score += 3 + (run_len - 5);
                prev = m.modules[y][x];
                run_len = 1;
            }
        }
        if (run_len >= 5) score += 3 + (run_len - 5);
    }

    // Rule 2: 2x2 blocks of identical color
    for (int y = 0; y < n - 1; ++y) {
        for (int x = 0; x < n - 1; ++x) {
            uint8_t v = m.modules[y][x];
            if (m.modules[y][x + 1] == v && m.modules[y + 1][x] == v && m.modules[y + 1][x + 1] == v) {
                score += 3;
            }
        }
    }

    // Rule 3: Finder-like 1:1:3:1:1 ratio with 4-module white margin (10111010000 or 00001011101)
    auto matches_finder_like = [](uint32_t w) -> bool {
        return (w == 0x5D0U) || (w == 0x05DU);
    };
    for (int y = 0; y < n; ++y) {
        uint32_t win = 0;
        for (int x = 0; x < n; ++x) {
            win = ((win << 1) | (m.modules[y][x] & 1U)) & 0x7FFU;
            if (x >= 10 && matches_finder_like(win)) score += 40;
        }
    }
    for (int x = 0; x < n; ++x) {
        uint32_t win = 0;
        for (int y = 0; y < n; ++y) {
            win = ((win << 1) | (m.modules[y][x] & 1U)) & 0x7FFU;
            if (y >= 10 && matches_finder_like(win)) score += 40;
        }
    }

    // Rule 4: Dark/light module ratio balance
    int dark = 0;
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            if (m.modules[y][x]) dark++;
        }
    }
    int total = n * n;
    int k = std::abs(dark * 20 - total * 10) / total;
    score += k * 10;
    return score;
}

} // namespace detail

inline bool encode(const std::string& text, Matrix& out) {
    int len = static_cast<int>(text.size());
    if (len <= 0 || len > 53) return false;

    // Single-RS-block ISO/IEC 18004 configurations:
    // - len <= 26: V2-M (25x25, 28 data + 16 ECC, ec_bits=0)
    // - len <= 32: V2-L (25x25, 34 data + 10 ECC, ec_bits=1)
    // - len <= 42: V3-M (29x29, 44 data + 26 ECC, ec_bits=0)
    // - len <= 53: V3-L (29x29, 55 data + 15 ECC, ec_bits=1)
    int size = 25;
    int data_cw = 28;
    int ecc_cw = 16;
    int ec_bits = 0; // EC Level M
    int align_pos = 18;

    if (len <= 26) {
        size = 25; data_cw = 28; ecc_cw = 16; ec_bits = 0; align_pos = 18;
    } else if (len <= 32) {
        size = 25; data_cw = 34; ecc_cw = 10; ec_bits = 1; align_pos = 18;
    } else if (len <= 42) {
        size = 29; data_cw = 44; ecc_cw = 26; ec_bits = 0; align_pos = 22;
    } else {
        size = 29; data_cw = 55; ecc_cw = 15; ec_bits = 1; align_pos = 22;
    }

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

    // Build unmasked base matrix
    Matrix base;
    std::memset(&base, 0, sizeof(base));
    base.size = size;

    // Timing patterns
    for (int i = 0; i < size; ++i) {
        detail::set_func(base, 6, i, (i & 1) == 0);
        detail::set_func(base, i, 6, (i & 1) == 0);
    }
    // Finder patterns + alignment pattern
    detail::draw_finder(base, 3, 3);
    detail::draw_finder(base, size - 4, 3);
    detail::draw_finder(base, 3, size - 4);
    detail::draw_alignment(base, align_pos, align_pos);

    // Reserve format areas before zig-zag placement
    detail::draw_format_bits(base, ec_bits, 0);

    // Place unmasked data + ECC bits in zig-zag order
    int total_bits = (data_cw + ecc_cw) * 8;
    int bi = 0;
    for (int right = size - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        for (int vert = 0; vert < size; ++vert) {
            for (int j = 0; j < 2; ++j) {
                int x = right - j;
                bool upward = (((right + 1) & 2) == 0);
                int y = upward ? (size - 1 - vert) : vert;
                if (!base.is_func[y][x]) {
                    bool dark = false;
                    if (bi < total_bits) {
                        dark = ((cw[bi >> 3] >> (7 - (bi & 7))) & 1) != 0;
                        bi++;
                    }
                    base.modules[y][x] = dark ? 1 : 0;
                }
            }
        }
    }

    // Score Masks 0, 2, 4, 6 and select lowest-penalty mask
    static constexpr int CANDIDATE_MASKS[4] = {0, 2, 4, 6};
    int best_penalty = 0x7FFFFFFF;
    for (int mask_id : CANDIDATE_MASKS) {
        Matrix cand = base;
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                if (!cand.is_func[y][x] && detail::mask_predicate(mask_id, x, y)) {
                    cand.modules[y][x] ^= 1U;
                }
            }
        }
        detail::draw_format_bits(cand, ec_bits, mask_id);
        int pen = detail::compute_penalty(cand);
        if (pen < best_penalty) {
            best_penalty = pen;
            out = cand;
        }
    }
    return true;
}

} // namespace TinyQR
