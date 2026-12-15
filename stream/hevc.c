#include <grp.h>
#include <memoryAdapter.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <vencoder.h>
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        int r = (x);                                                                               \
        if (r) {                                                                                   \
            fprintf(stderr, "%s error %d\n", #x, r);                                               \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)
static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec * 1e-9;
}
static FILE *out;
static VideoEncoder *e;
static VencBaseConfig cfg;
static int n;
static double elapsed;
extern int RGB24ToI420(const unsigned char *, int, unsigned char *, int, unsigned char *, int,
                       unsigned char *, int, int, int);
static VencHeaderData s;
int init_encoder(void) {
    int fd = dup(STDOUT_FILENO);
    if (fd < 0 || dup2(STDERR_FILENO, STDOUT_FILENO) < 0)
        return 1;
    out = fdopen(fd, "wb");
    if (!out)
        return 1;

    cfg.memops = MemAdapterGetOpsS();
    CHECK(CdcMemOpen(cfg.memops));
    cfg.nInputWidth = cfg.nDstWidth = cfg.nStride = 1280;
    cfg.nInputHeight = cfg.nDstHeight = 720;
    cfg.eInputFormat = VENC_PIXEL_YUV420P;
    e = VideoEncCreate(VENC_CODEC_H265);
    if (!e)
        return 1;
    VencH265Param h = {0};
    h.sProfileLevel.nProfile = VENC_H265ProfileMain;
    h.sProfileLevel.nLevel = VENC_H265Level41;
    h.nFramerate = h.nSrcFramerate = 60;
    h.nBitrate = 6000000;
    h.nIntraPeriod = h.nGopSize = h.idr_period = 60;
    h.sQPRange = (VencQPRange){45, 12, 45, 12, 26, 0};
    h.nQPInit = 26;
    CHECK(VideoEncSetParameter(e, VENC_IndexParamH265Param, &h));
    CHECK(VideoEncInit(e, &cfg));
    VencAllocateBufferParam a = {3, 1280 * 720, 1280 * 360};
    CHECK(AllocInputBuffer(e, &a));
    CHECK(VideoEncGetParameter(e, VENC_IndexParamH265Header, &s));
    if (!geteuid()) {
        const char *uid = getenv("SUDO_UID"), *gid = getenv("SUDO_GID");
        if (!uid || !gid)
            return 1;
        char *end;
        unsigned long u = strtoul(uid, &end, 10);
        if (*end || !u || u >= UINT32_MAX)
            return 1;
        unsigned long g = strtoul(gid, &end, 10);
        if (*end || !g || g >= UINT32_MAX)
            return 1;
        CHECK(setgroups(0, NULL));
        CHECK(setgid(g));
        CHECK(setuid(u));
    }
    fprintf(stderr, "header=%u uid=%d\n", s.nLength, getuid());
    return 0;
}
int begin_stream(void) {
    fwrite(&s.nLength, 4, 1, out);
    fwrite(s.pBuffer, 1, s.nLength, out);
    fflush(out);
    return ferror(out);
}
int encode_bgr(unsigned char *pixels) {
    VencInputBuffer b = {0};
    CHECK(GetOneAllocInputBuffer(e, &b));
    CHECK(RGB24ToI420(pixels, 3840, b.pAddrVirY, 1280, b.pAddrVirC, 640, b.pAddrVirC + 230400, 640,
                      1280, 720));
    b.nPts = n * 1000000LL / 60;
    double t = now();
    CHECK(FlushCacheAllocInputBuffer(e, &b));
    CHECK(AddOneInputBuffer(e, &b));
    CHECK(VideoEncodeOneFrame(e));
    CHECK(AlreadyUsedInputBuffer(e, &b));
    CHECK(ReturnOneAllocInputBuffer(e, &b));
    VencOutputBuffer o = {0};
    CHECK(GetOneBitstreamFrame(e, &o));
    elapsed += now() - t;
    unsigned size = o.nSize0 + o.nSize1 + o.nSize2;
    fwrite(&size, 4, 1, out);
    fwrite(o.pData0, 1, o.nSize0, out);
    if (o.nSize1)
        fwrite(o.pData1, 1, o.nSize1, out);
    if (o.nSize2)
        fwrite(o.pData2, 1, o.nSize2, out);
    fflush(out);
    CHECK(FreeOneBitStreamFrame(e, &o));
    n++;
    return ferror(out);
}
int finish_encoder(void) {
    fprintf(stderr, "encoded=%d ve_ms=%.3f\n", n, n ? elapsed * 1000 / n : 0);
    fclose(out);
    ReleaseAllocInputBuffer(e);
    VideoEncDestroy(e);
    CdcMemClose(cfg.memops);
    return 0;
}
