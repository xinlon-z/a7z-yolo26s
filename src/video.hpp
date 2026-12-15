#pragma once
#include <gst/app/gstappsink.h>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>

namespace yolo {
class Video {
    struct Release {
        void operator()(GstElement *p) const {
            gst_object_unref(p);
        }
        void operator()(GstSample *p) const {
            gst_sample_unref(p);
        }
        void operator()(GstBus *p) const {
            gst_object_unref(p);
        }
        void operator()(GstMessage *p) const {
            gst_message_unref(p);
        }
    };
    template <typename T> using Owner = std::unique_ptr<T, Release>;
    Owner<GstElement> graph, sink;
    Owner<GstBus> bus;
    static void check(GError *e) {
        if (e) {
            std::string message = e->message;
            g_error_free(e);
            throw std::runtime_error(message);
        }
    }

  public:
    explicit Video(const char *file) {
        gst_init(nullptr, nullptr);
        GError *err = nullptr;
        graph.reset(gst_parse_launch(
            "filesrc name=input ! qtdemux ! avdec_h264 ! "
            "videoconvert n-threads=2 ! video/x-raw,format=BGR,width=1280,height=720 ! "
            "appsink name=output sync=false max-buffers=2 drop=false",
            &err));
        check(err);
        if (!graph)
            throw std::runtime_error("Could not create GStreamer pipeline");
        Owner<GstElement> src(gst_bin_get_by_name(GST_BIN(graph.get()), "input"));
        sink.reset(gst_bin_get_by_name(GST_BIN(graph.get()), "output"));
        bus.reset(gst_element_get_bus(graph.get()));
        if (!src || !sink || !bus)
            throw std::runtime_error("Missing GStreamer element");
        g_object_set(src.get(), "location", file, nullptr);
    }
    void play() {
        if (gst_element_set_state(graph.get(), GST_STATE_PLAYING) == GST_STATE_CHANGE_FAILURE)
            throw std::runtime_error("Cannot start playback. Check the input file and decoder.");
    }
    template <class Consume> bool read(size_t bytes, Consume consume) {
        auto *app = GST_APP_SINK(sink.get());
        Owner<GstSample> sample(gst_app_sink_try_pull_sample(app, 5 * GST_SECOND));
        if (!sample) {
            Owner<GstMessage> msg(gst_bus_pop_filtered(bus.get(), GST_MESSAGE_ERROR));
            if (msg) {
                GError *err = nullptr;
                gst_message_parse_error(msg.get(), &err, nullptr);
                check(err);
            }
            if (gst_app_sink_is_eos(app))
                return false;
            throw std::runtime_error("Decoder timed out");
        }
        auto *buffer = gst_sample_get_buffer(sample.get());
        GstMapInfo info = GST_MAP_INFO_INIT;
        if (!buffer || !gst_buffer_map(buffer, &info, GST_MAP_READ))
            throw std::runtime_error("Cannot map BGR sample");
        struct Unmap {
            GstBuffer *buffer;
            GstMapInfo *info;
            ~Unmap() { gst_buffer_unmap(buffer, info); }
        } guard{buffer, &info};
        if (info.size != bytes)
            throw std::runtime_error("Expected packed 1280x720 BGR");
        // The callback must finish reading before the sample is unmapped.
        consume(info.data, buffer);
        return true;
    }
    ~Video() {
        gst_element_set_state(graph.get(), GST_STATE_NULL);
    }
};
} // namespace yolo
