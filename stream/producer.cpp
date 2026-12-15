#include "pipeline.hpp"
#include "vip.hpp"
#include "worker.hpp"
#include <csignal>
#include <cstdio>
#include <iostream>

int main(int argc, char **argv) try {
    if (argc != 4) {
        std::cerr << "Usage: a7z-encode MODEL.nb VIDEO.mp4 NEW.csv\n";
        return 2;
    }
    // Only the encoder may need elevated access. Drop it before reading user files.
    std::signal(SIGPIPE, SIG_IGN);
    if (init_encoder())
        throw std::runtime_error("Cedar initialization failed");
    struct Cleanup {
        ~Cleanup() {
            finish_encoder();
        }
    } cleanup;
    auto close_file = [](FILE *f) { std::fclose(f); };
    std::unique_ptr<FILE, decltype(close_file)> csv(std::fopen(argv[3], "wx"), close_file);
    if (!csv)
        throw std::runtime_error("Select a new writable CSV path");
    std::fprintf(csv.get(), "frame,class_id,confidence,x1,y1,x2,y2\n");
    yolo::Runtime runtime;
    yolo::NetworkRunner<1> first(argv[1]), second(argv[1]);
    yolo::NetworkRunner<1> *net[] = {&first, &second};
    yolo::Video video(argv[2]);
    yolo::Decoder decoder;
    Frame slots[2];
    Worker worker;
    size_t count = 0;
    if (begin_stream())
        throw std::runtime_error("Cannot write HEVC header");
    auto start = std::chrono::steady_clock::now();
    video.play();
    auto frames = yolo::queued_pipeline(
        [&](unsigned i) {
            return video.read(yolo::width * yolo::height * 3,
                              [&](const uint8_t *pixels, GstBuffer *buffer) {
                                  slots[i].keep(buffer);
                                  net[i]->load(0, pixels);
                              });
        },
        [&](unsigned i) { net[i]->start(0); }, [&](unsigned i) { net[i]->finish(); },
        [&](unsigned i, size_t frame) {
            auto boxes = decoder.decode(net[i]->outputs(0), 0.4f);
            count += boxes.size();
            for (const auto &b : boxes)
                std::fprintf(csv.get(), "%zu,%d,%.5f,%.1f,%.1f,%.1f,%.1f\n", frame, b.label,
                             b.score, b.x1, b.y1, b.x2, b.y2);
            worker.enqueue(slots[i], std::move(boxes));
        });
    worker.drain();
    if (!frames || worker.done != frames || std::fflush(csv.get()) || std::ferror(csv.get()))
        throw std::runtime_error("Incomplete video or CSV");
    double seconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::fprintf(stderr, "frames=%zu boxes=%zu elapsed=%.3f fps=%.3f\n", frames, count, seconds,
                 frames / seconds);
    return 0;
} catch (const std::exception &ex) {
    std::cerr << "a7z-encode: " << ex.what() << '\n';
    return 1;
}
