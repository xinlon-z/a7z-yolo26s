#pragma once
#include "detection.hpp"
#include "video.hpp"
#include <cstdio>
extern "C" int encode_bgr(unsigned char *), init_encoder(), begin_stream(), finish_encoder();
#include <cstring>
#include <map>
#include <opencv2/imgproc.hpp>
#include <unistd.h>
struct Frame {
    Frame() = default;
    Frame(const Frame &) = delete;
    Frame &operator=(const Frame &) = delete;
    GstBuffer *buf = nullptr;
    ~Frame() {
        if (buf)
            gst_buffer_unref(buf);
    }
    void keep(GstBuffer *b) {
        if (buf)
            throw std::logic_error("busy");
        buf = gst_buffer_ref(b);
    }
    void paint(const std::vector<yolo::Box> &boxes) {
        constexpr int line = cv::LINE_AA;
        static const char *labels[] = {"person",        "bicycle",      "car",
                                       "motorcycle",    "airplane",     "bus",
                                       "train",         "truck",        "boat",
                                       "traffic light", "fire hydrant", "stop sign",
                                       "parking meter", "bench",        "bird",
                                       "cat",           "dog",          "horse",
                                       "sheep",         "cow",          "elephant",
                                       "bear",          "zebra",        "giraffe",
                                       "backpack",      "umbrella",     "handbag",
                                       "tie",           "suitcase",     "frisbee",
                                       "skis",          "snowboard",    "sports ball",
                                       "kite",          "baseball bat", "baseball glove",
                                       "skateboard",    "surfboard",    "tennis racket",
                                       "bottle",        "wine glass",   "cup",
                                       "fork",          "knife",        "spoon",
                                       "bowl",          "banana",       "apple",
                                       "sandwich",      "orange",       "broccoli",
                                       "carrot",        "hot dog",      "pizza",
                                       "donut",         "cake",         "chair",
                                       "couch",         "potted plant", "bed",
                                       "dining table",  "toilet",       "tv",
                                       "laptop",        "mouse",        "remote",
                                       "keyboard",      "cell phone",   "microwave",
                                       "oven",          "toaster",      "sink",
                                       "refrigerator",  "book",         "clock",
                                       "vase",          "scissors",     "teddy bear",
                                       "hair drier",    "toothbrush"};
        static_assert(std::size(labels) == yolo::classes);
        buf = gst_buffer_make_writable(buf);
        GstMapInfo map = GST_MAP_INFO_INIT;
        if (!buf || !gst_buffer_map(buf, &map, GST_MAP_READWRITE))
            throw std::runtime_error("writable mapping failed");
        struct Guard {
            GstBuffer *buf;
            GstMapInfo *info;
            ~Guard() {
                gst_buffer_unmap(buf, info);
            }
        } guard{buf, &map};
        cv::Mat img(720, 1280, CV_8UC3, map.data);
        for (auto &b : boxes) {
            cv::Scalar c = b.label == 0   ? cv::Scalar(165, 245, 62)
                           : b.label == 2 ? cv::Scalar(54, 205, 255)
                           : b.label == 9 ? cv::Scalar(150, 104, 255)
                                          : cv::Scalar(255, 210, 70);
            cv::Point a(cvRound(b.x1), cvRound(b.y1)), z(cvRound(b.x2), cvRound(b.y2));
            cv::rectangle(img, a, z, c, 2, line);
            static std::map<std::pair<int, int>, cv::Mat> cache;
            int pct = int(std::nearbyint(100.0 * b.score));
            auto &tag = cache[{b.label, pct}];
            if (tag.empty()) {
                char label[64];
                snprintf(label, sizeof(label), "%s %d%%", labels[b.label], pct);
                auto size = cv::getTextSize(label, cv::FONT_HERSHEY_SIMPLEX, .46, 1, nullptr);
                tag = cv::Mat(20, size.width + 8, CV_8UC3, c);
                cv::putText(tag, label, {3, 14}, cv::FONT_HERSHEY_SIMPLEX, .46, {18, 20, 25}, 1,
                            line);
            }
            int x = std::min(a.x, 1280 - tag.cols),
                y = a.y >= 21 ? a.y - 1 : std::min(z.y + 20, 719);
            for (int j = 0; j < tag.rows; j++)
                std::memcpy(img.ptr(y - 19 + j) + x * 3, tag.ptr(j), tag.cols * 3);
        }
        if (encode_bgr(map.data))
            throw std::runtime_error("encode failed");
    }
};
