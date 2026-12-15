#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/time.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define OK(x)                                                                                      \
    do {                                                                                           \
        int r = (x);                                                                               \
        if (r < 0) {                                                                               \
            fprintf(stderr, "%s: %s\n", #x, av_err2str(r));                                        \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)
int main(int argc, char **argv) {
    if (argc != 3 || strncmp(argv[1], "rtsp://", 7) ||
        (strcmp(argv[2], "paced") && strcmp(argv[2], "max"))) {
        fprintf(stderr, "Usage: a7z-publish rtsp://HOST:PORT/PATH paced|max\n");
        return 2;
    }
    int pace = !strcmp(argv[2], "paced");
    AVFormatContext *oc = NULL;
    OK(avformat_alloc_output_context2(&oc, NULL, "rtsp", argv[1]));
    AVStream *st = avformat_new_stream(oc, NULL);
    if (!st)
        return 1;
    st->time_base = (AVRational){1, 90000};
    st->avg_frame_rate = (AVRational){60, 1};
    AVCodecParameters *c = st->codecpar;
    c->codec_type = AVMEDIA_TYPE_VIDEO;
    c->codec_id = AV_CODEC_ID_HEVC;
    c->width = 1280;
    c->height = 720;
    c->format = AV_PIX_FMT_YUV420P;
    uint32_t sz;
    if (fread(&sz, 4, 1, stdin) != 1 || !sz || sz > 4096)
        return 1;
    c->extradata = av_mallocz(sz + AV_INPUT_BUFFER_PADDING_SIZE);
    if (!c->extradata)
        return 1;
    c->extradata_size = sz;
    if (fread(c->extradata, 1, sz, stdin) != sz)
        return 1;
    AVDictionary *d = NULL;
    av_dict_set(&d, "rtsp_transport", "tcp", 0);
    oc->flags |= AVFMT_FLAG_FLUSH_PACKETS;
    OK(avformat_write_header(oc, &d));
    AVPacket *pkt = av_packet_alloc();
    if (!pkt)
        return 1;
    int64_t n = 0, bytes = 0;
    int64_t t = av_gettime_relative(), first = 0, last = t;
    int64_t epoch = 0;
    for (;;) {
        size_t got = fread(&sz, 1, sizeof sz, stdin);
        if (!got && feof(stdin))
            break;
        if (got != sizeof sz)
            return 2;
        if (!sz || sz > 4000000)
            return 2;
        OK(av_new_packet(pkt, sz));
        if (fread(pkt->data, 1, sz, stdin) != sz)
            return 3;
        pkt->pts = pkt->dts = av_rescale_q(n, (AVRational){1, 60}, st->time_base);
        pkt->duration = av_rescale_q(1, (AVRational){1, 60}, st->time_base);
        pkt->stream_index = 0;
        if (sz > 5 && ((pkt->data[4] >> 1) & 63) >= 16 && ((pkt->data[4] >> 1) & 63) <= 21)
            pkt->flags |= AV_PKT_FLAG_KEY;

        if (!n)
            epoch = av_gettime_relative() + 33333;
        int64_t due = epoch + (int64_t)n * 1000000 / 60;
        int64_t wait = due - av_gettime_relative();
        if (pace && wait > 0)
            av_usleep(wait);
        OK(av_write_frame(oc, pkt));
        av_packet_unref(pkt);
        last = av_gettime_relative();
        if (!n)
            first = last;
        n++;
        bytes += sz;
        if (n % 600 == 0)
            fprintf(stderr, "chunk=%ld elapsed=%.6f\n", n, (av_gettime_relative() - t) / 1e6);
    }
    if (!n) {
        fprintf(stderr, "No video frames received\n");
        return 1;
    }
    double secs = (last - t) / 1e6;
    fprintf(stderr, "sent=%ld bytes=%ld elapsed=%.4f fps=%.3f steady_fps=%.3f first_ms=%.2f\n", n,
            bytes, secs, secs > 0 ? n / secs : 0, last > first ? (n - 1) * 1e6 / (last - first) : 0,
            (first - t) / 1000.0);
    OK(av_write_trailer(oc));
    av_packet_free(&pkt);
    av_dict_free(&d);
    avformat_free_context(oc);
    return 0;
}
