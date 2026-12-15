#include "detection.hpp"
#include "pipeline.hpp"
#include <iostream>
#include <stdexcept>
#define REQUIRE(x)                                                                                 \
    do {                                                                                           \
        if (!(x))                                                                                  \
            throw std::runtime_error(#x);                                                          \
    } while (false)

void pixels() {
    using namespace yolo;
    std::vector<uint8_t> input(width * height * 3), output(side * input_h * 3, 114);
    for (size_t i = 0; i < input.size(); ++i)
        input[i] = (i * 37 + i / 17) % 256;
    prepare(input.data(), output.data());
    for (int y = 0; y < input_h; ++y)
        for (int x = 0; x < side; ++x)
            for (int c = 0; c < 3; ++c) {
                unsigned expected = 114;
                if (y >= pad && y < input_h - pad) {
                    int sum = 0;
                    for (int j = 0; j < 2; ++j)
                        for (int k = 0; k < 2; ++k)
                            sum += input[((2 * (y - pad) + j) * width + 2 * x + k) * 3 + 2 - c];
                    expected = (sum + 2) / 4;
                }
                REQUIRE(output[(y * side + x) * 3 + c] == expected);
            }
}
void tensors() {
    using namespace yolo;
    std::array<std::vector<float>, 6> memory;
    TensorSet data;
    for (int i = 0; i < 6; ++i) {
        memory[i].assign(cells[i % 3] * (i < 3 ? 4 : classes), i < 3 ? 1.f : -30.f);
        data[i] = memory[i].data();
    }
    Decoder decoder;
    REQUIRE(decoder.decode(data, 0.4f).empty());
    int index = (input_h / 16) * 80 + 40;
    memory[3][index + 3 * cells[0]] = memory[3][index + 2 * cells[0]] = 0;
    memory[4][79 * cells[1]] = 3;
    memory[5].back() = 5;
    auto boxes = decoder.decode(data, 0.5f);
    REQUIRE(boxes.size() == 3);
    REQUIRE(boxes[0].label == 2 && boxes[0].score == 0.5f);
    REQUIRE(boxes[0].x1 == 632 && boxes[0].x2 == 664 && boxes[0].y1 == 352 && boxes[0].y2 == 384);
    REQUIRE(boxes[1].label == 79 && boxes[1].x1 == 0 && boxes[1].y1 == 0);
    REQUIRE(boxes[2].x2 == 1279 && boxes[2].y2 == 719);
    REQUIRE(decoder.decode(data, 0.6f).size() == 2);
}
void sequence(size_t frames) {
    size_t next = 0, emitted = 0, slot[2] = {};
    bool complete[2] = {};
    int busy = -1;
    auto n = yolo::pipeline(
        [&](int i) {
            REQUIRE(i != busy && !slot[i]);
            if (next == frames)
                return false;
            slot[i] = ++next;
            return true;
        },
        [&](int i) {
            REQUIRE(busy == -1 && slot[i]);
            busy = i;
        },
        [&](int i) {
            REQUIRE(busy == i);
            busy = -1;
            complete[i] = true;
        },
        [&](int i, size_t frame) {
            REQUIRE(busy != i && complete[i] && slot[i] == frame && frame == emitted + 1);
            ++emitted;
            slot[i] = 0;
            complete[i] = false;
        });
    REQUIRE(n == frames && emitted == frames && busy == -1);
}
void queued(size_t frames) {
    size_t next = 0, emitted = 0, slots[2] = {};
    bool busy[2] = {};
    auto result = yolo::queued_pipeline(
        [&](unsigned i) {
            REQUIRE(!slots[i] && !busy[i]);
            if (next == frames)
                return false;
            slots[i] = ++next;
            return true;
        },
        [&](unsigned i) {
            REQUIRE(slots[i] && !busy[i]);
            busy[i] = true;
        },
        [&](unsigned i) {
            REQUIRE(busy[i] && (busy[i ^ 1] || slots[i] == frames));
            busy[i] = false;
        },
        [&](unsigned i, size_t frame) {
            REQUIRE(!busy[i] && slots[i] == frame && frame == emitted + 1);
            slots[i] = 0;
            ++emitted;
        });
    REQUIRE(result == frames && emitted == frames && !busy[0] && !busy[1]);
}
int main() {
    for (auto count : {0, 1, 2, 3, 600, 601, 6000}) {
        sequence(count);
        queued(count);
    }
    pixels();
    tensors();
    std::cout << "Preprocessing, decoding and pipeline tests passed\n";
}
