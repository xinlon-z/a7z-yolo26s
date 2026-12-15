#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>
#if defined(__aarch64__) && !defined(A7Z_SCALAR)
#include <arm_neon.h>
#define A7Z_NEON 1
#endif

namespace yolo {
constexpr int width = 1280, height = 720, side = 640;
#ifdef A7Z_RECT
constexpr int input_h = 384;
#else
constexpr int input_h = 640;
#endif
constexpr int pad = (input_h - height / 2) / 2;
constexpr int classes = 80;
constexpr std::array<int, 3> cells{side * input_h / 64, side * input_h / 256, side * input_h / 1024};
using TensorSet = std::array<const float *, 6>;
struct Box {
    int label;
    float score, x1, y1, x2, y2;
};

// Exact half-size bilinear sampling: a 2x2 box with one final rounding.
// Padding stays 114 for the lifetime of this input buffer.
inline void prepare(const uint8_t *bgr, uint8_t *rgb) {
    rgb += pad * side * 3;
    for (int y = 0; y < height / 2; ++y) {
        const auto *a = bgr + y * 2 * width * 3;
        const auto *b = a + width * 3;
        int x = 0;
#ifdef A7Z_NEON
        for (; x + 8 <= side; x += 8) {
            auto top = vld3q_u8(a + 6 * x);
            auto bottom = vld3q_u8(b + 6 * x);
            uint8x8x3_t pixels;
            for (int c = 0; c < 3; ++c) {
                auto sum = vpadalq_u8(vpaddlq_u8(top.val[c]), bottom.val[c]);
                pixels.val[2 - c] = vrshrn_n_u16(sum, 2);
            }
            vst3_u8(rgb + 3 * x, pixels);
        }
#endif
        for (; x < side; ++x)
            for (int c = 0; c < 3; ++c) {
                const int i = 6 * x + c;
                rgb[3 * x + 2 - c] = (a[i] + a[i + 3] + b[i] + b[i + 3] + 2) / 4;
            }
        rgb += side * 3;
    }
}

class Decoder {
    std::array<float, cells[0]> maxima;
    std::array<int32_t, cells[0]> ids;
    void reduce(const float *scores, int count) {
        std::fill_n(maxima.begin(), count, -std::numeric_limits<float>::infinity());
        std::fill_n(ids.begin(), count, 0);
        for (int c = 0; c < classes; ++c) {
            int i = 0;
#ifdef A7Z_NEON
            for (; i + 4 <= count; i += 4) {
                const auto best = vld1q_f32(maxima.data() + i);
                const auto value = vld1q_f32(scores + i);
                const auto mask = vcgtq_f32(value, best);
                if (!vmaxvq_u32(mask))
                    continue;
                vst1q_f32(maxima.data() + i, vbslq_f32(mask, value, best));
                auto labels = ids.data() + i;
                vst1q_s32(labels, vbslq_s32(mask, vdupq_n_s32(c), vld1q_s32(labels)));
            }
#endif
            // Strict comparison keeps the first label in a tie.
            for (; i < count; ++i)
                if (scores[i] > maxima[i]) {
                    maxima[i] = scores[i];
                    ids[i] = c;
                }
            scores += count;
        }
    }

  public:
    std::vector<Box> decode(const TensorSet &tensors, float threshold) {
        std::vector<Box> boxes;
        for (int level = 0; level < 3; ++level) {
            const int n = cells[level], step = 8 << level, edge = side / step;
            reduce(tensors[level + 3], n);
            const auto *d = tensors[level];
            for (int i = 0; i < n; ++i) {
                const float p = 1.f / (1.f + std::exp(-maxima[i]));
                if (p < threshold || !std::isfinite(maxima[i]))
                    continue;
                const float x = i % edge + 0.5f, y = i / edge + 0.5f;
                auto restore = [step](float cell, int offset, int limit) {
                    return std::clamp((cell * step - offset) * 2, 0.f, float(limit - 1));
                };
                Box box{ids[i],
                        p,
                        restore(x - d[i], 0, width),
                        restore(y - d[n + i], pad, height),
                        restore(x + d[2 * n + i], 0, width),
                        restore(y + d[3 * n + i], pad, height)};
                if (box.x2 >= box.x1 && box.y2 >= box.y1)
                    boxes.push_back(box);
            }
        }
        return boxes;
    }
};
} // namespace yolo
