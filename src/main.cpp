#include "pipeline.hpp"
#include "video.hpp"
#include "vip.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <memory>

using Clock = std::chrono::steady_clock;
double milliseconds(Clock::time_point a, Clock::time_point b) {
    return std::chrono::duration<double, std::milli>(b - a).count();
}
int main(int argc, char **argv) try {
    if (argc == 2 && std::string(argv[1]) == "--help") {
        std::cout << "Usage: a7z-yolo26s MODEL.nb VIDEO.mp4 [BOXES.csv [THRESHOLD]]\n"
                     "Input: 1280x720 H.264 MP4. Default confidence: 0.4. Use a new CSV path.\n";
        return 0;
    }
    if (argc < 3 || argc > 5)
        throw std::runtime_error("Use --help for usage");
    float threshold = 0.4f;
    if (argc == 5) {
        char *end = nullptr;
        threshold = std::strtof(argv[4], &end);
        if (end == argv[4] || *end || !(threshold > 0 && threshold <= 1))
            throw std::runtime_error("Threshold must be in (0,1]");
    }
    yolo::Accelerator npu(argv[1]);
    yolo::Video video(argv[2]);
    yolo::Decoder decoder;
    std::vector<uint8_t> bgr(yolo::width * yolo::height * 3);
    auto close_file = [](FILE *file) { std::fclose(file); };
    std::unique_ptr<FILE, decltype(close_file)> csv(nullptr, close_file);
    if (argc >= 4) {
        csv.reset(std::fopen(argv[3], "wx"));
        if (!csv)
            throw std::runtime_error("Cannot create CSV. Choose a new writable path.");
        std::fprintf(csv.get(), "frame,class_id,confidence,x1,y1,x2,y2\n");
    }
    size_t total = 0;
    auto start = Clock::now();
    video.play();
    const auto frames = yolo::pipeline(
        [&](unsigned i) {
            if (!video.read(bgr.data(), bgr.size()))
                return false;
            npu.load(i, bgr.data());
            return true;
        },
        [&](unsigned i) { npu.start(i); }, [&](unsigned) { npu.finish(); },
        [&](unsigned i, size_t frame) {
            auto boxes = decoder.decode(npu.outputs(i), threshold);
            total += boxes.size();
            if (csv)
                for (auto &b : boxes)
                    std::fprintf(csv.get(), "%zu,%d,%.5f,%.1f,%.1f,%.1f,%.1f\n", frame, b.label,
                                 b.score, b.x1, b.y1, b.x2, b.y2);
        });
    if (!frames)
        throw std::runtime_error("No frames. Expected 1280x720 H.264 MP4");
    if (csv && (std::fflush(csv.get()) || std::ferror(csv.get())))
        throw std::runtime_error("CSV write failed");
    auto ms = milliseconds(start, Clock::now());
    std::cerr << std::fixed << std::setprecision(3) << "frames=" << frames << " boxes=" << total
              << " elapsed_ms=" << ms << " fps=" << frames * 1000 / ms << '\n';
    return 0;
} catch (const std::exception &e) {
    std::cerr << "a7z-yolo26s: " << e.what() << '\n';
    return 1;
}
