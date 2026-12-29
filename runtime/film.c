/* The films shown inside a scene: the stunt's "rushes" after an award (z77blu/Rushes) and the pizza house's
   (z15phf/FMV), 256x256 MPEG-1, drawn on an object's texture. The game builds a DirectShow graph of its own for
   them (a source filter reading the file from memory, the MPEG-1 splitter, and a renderer that copies each picture
   into the texture). Without those Windows filters its open failed, and since nothing checks that, the first
   Run went through a null IMediaControl [verified: a player's crash log; disassembly of 0x40aca0, 0x419b50,
   0x41a190]. So the six functions the game uses are done here, with FFmpeg:
     0x40aca0 (name, holder, slot)  open: the texture object is at holder + 0x88 + slot * 4
     0x40b3c0  run        0x40b3e0  stop       0x40b420  back to the start
     0x40b400  1 once the film has ended (it is stopped then), until the next run
     0x40b380  close
   A picture is copied as 0x41eaa0 and 0x41e9d0 do: 1:1, through a system-memory texture and CopyRects. It follows
   the clock (the virtual one under --test, silent there) from the game's own thread, once a frame (0x447e00). */
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>
#include "runtime.h"
#include "sound.h"
#include "funcs.h"

#define DEVICE 0x5eb280u                /* the IDirect3DDevice8 */
#define FILM_PATH 0x40a660u             /* cdecl (name): the film's path on the disc, "%s.mpg"; 0 if it isn't there */
#define D3DX_CREATE_TEXTURE 0x53d7d6u   /* D3DXCreateTexture, linked in */

/* video.c: a file's whole soundtrack, 16 bit; its length in ms */
int video_sound(const char *host, int16_t **pcm, uint32_t *frames, int *channels, int *rate, double *ms);

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static struct {
    int open, running, done, due_full, eof, vi, voice, pictures;
    char name[128];
    uint32_t target;                    /* the game's texture object */
    uint32_t copy, scratch;             /* our system-memory texture; room for out values */
    double length, at, since;           /* ms: the film's; the position at the last run; the clock then */
    int16_t *pcm;
    uint32_t frames;
    int channels, rate;
    AVFormatContext *fc;
    AVCodecContext *cc;
    AVFrame *now, *due;
    AVPacket *pkt;
    struct SwsContext *sws;
    uint8_t *rgb;
} f = {.voice = -1};

static uint32_t method(CPU *c, uint32_t obj, int slot, int n, uint32_t a, uint32_t b, uint32_t d, uint32_t e, uint32_t g)
{
    const uint32_t args[6] = {obj, a, b, d, e, g};
    return guest_callv(c, R32(R32(obj) + 4 * (uint32_t)slot), n + 1, args);
}

static void silence(void)
{
    if (f.voice >= 0) sound_stream_stop(f.voice);
    f.voice = -1;
}

static void close_film(CPU *c)
{
    if (f.open) LOG(LOG_ALWAYS, "film: %s closed, %d pictures shown", f.name, f.pictures);
    silence();
    if (f.copy) method(c, f.copy, 2, 0, 0, 0, 0, 0, 0);     /* Release */
    free(f.pcm);
    free(f.rgb);
    sws_freeContext(f.sws);
    av_frame_free(&f.now);
    av_frame_free(&f.due);
    av_packet_free(&f.pkt);
    avcodec_free_context(&f.cc);
    avformat_close_input(&f.fc);
    uint32_t keep = f.scratch;
    memset(&f, 0, sizeof f);
    f.voice = -1;
    f.scratch = keep;
}

static int open_pictures(const char *host)
{
    if (avformat_open_input(&f.fc, host, NULL, NULL) < 0 || avformat_find_stream_info(f.fc, NULL) < 0) return 0;
    f.vi = av_find_best_stream(f.fc, AVMEDIA_TYPE_VIDEO, -1, -1, NULL, 0);
    if (f.vi < 0) return 0;
    AVCodecParameters *par = f.fc->streams[f.vi]->codecpar;
    const AVCodec *codec = avcodec_find_decoder(par->codec_id);
    if (!codec || !(f.cc = avcodec_alloc_context3(codec)) || avcodec_parameters_to_context(f.cc, par) < 0 ||
        avcodec_open2(f.cc, codec, NULL) < 0) return 0;
    f.now = av_frame_alloc();
    f.due = av_frame_alloc();
    f.pkt = av_packet_alloc();
    return f.now && f.due && f.pkt;
}

static double position(void) { return f.running ? f.at + (now_ms() - f.since) : f.at; }

static double frame_ms(const AVFrame *p)
{
    AVStream *st = f.fc->streams[f.vi];
    int64_t t = p->best_effort_timestamp;
    if (t == AV_NOPTS_VALUE) return 0;
    return (double)(t - (st->start_time != AV_NOPTS_VALUE ? st->start_time : 0)) * av_q2d(st->time_base) * 1000.0;
}

/* the picture `now` into the game's texture */
static void show(CPU *c)
{
    uint32_t t = f.target ? R32(f.target + 0x30) : 0, dev = R32(DEVICE);
    uint32_t tex = t ? R32(t) : 0;
    if (!tex || !dev) return;
    uint32_t fmt = R32(t + 8), tw = R32(t + 0x18), th = R32(t + 0x1c);
    enum AVPixelFormat pf = fmt == 0x15 || fmt == 0x16 ? AV_PIX_FMT_BGRA : fmt == 0x14 ? AV_PIX_FMT_BGR24 :
                            fmt == 0x18 || fmt == 0x19 ? AV_PIX_FMT_RGB555LE : AV_PIX_FMT_NONE;
    if (pf == AV_PIX_FMT_NONE) {        /* (the game's own renderer refuses the others too) */
        if (!f.pictures++) LOG(LOG_ALWAYS, "film: %s: no pictures for texture format %u", f.name, fmt);
        return;
    }
    int bpp = pf == AV_PIX_FMT_BGRA ? 4 : pf == AV_PIX_FMT_BGR24 ? 3 : 2, w = f.now->width, h = f.now->height;
    if (!f.sws) {
        f.sws = sws_getContext(w, h, f.now->format, w, h, pf, SWS_BILINEAR, NULL, NULL, NULL);
        f.rgb = malloc((size_t)w * h * bpp);
        if (!f.scratch) f.scratch = heap_alloc(process_heap, 32, 1);
        if (!f.sws || !f.rgb || !f.scratch) return;
        W32(f.scratch, 0);
        if ((int32_t)guest_call(c, D3DX_CREATE_TEXTURE, 8, dev, tw, th, 1, 0, fmt, 2, f.scratch) < 0) return;
        f.copy = R32(f.scratch);
    }
    if (!f.copy) return;
    int stride = w * bpp;
    sws_scale(f.sws, (const uint8_t *const *)f.now->data, f.now->linesize, 0, h, &f.rgb, &stride);
    if ((int32_t)method(c, f.copy, 16, 4, 0, f.scratch, 0, 0, 0) < 0) return;    /* LockRect */
    uint32_t pitch = R32(f.scratch), bits = R32(f.scratch + 4);
    uint32_t n = (uint32_t)(w < (int)tw ? w : (int)tw);
    for (uint32_t y = 0; y < th; y++) {                     /* (the game lines the bottoms up) */
        int from = h - (int)th + (int)y;
        uint8_t *to = gptr(bits + y * pitch);
        if (from < 0) { memset(to, 0, (size_t)tw * bpp); continue; }
        memcpy(to, f.rgb + (size_t)from * stride, (size_t)n * bpp);
        if (fmt == 0x19)
            for (uint32_t x = 0; x < n; x++) to[2 * x + 1] |= 0x80;     /* opaque */
    }
    method(c, f.copy, 17, 1, 0, 0, 0, 0, 0);                /* UnlockRect */
    uint32_t src = 0, dst = 0;
    if ((int32_t)method(c, f.copy, 15, 2, 0, f.scratch, 0, 0, 0) >= 0) src = R32(f.scratch);    /* GetSurfaceLevel */
    if ((int32_t)method(c, tex, 15, 2, 0, f.scratch, 0, 0, 0) >= 0) dst = R32(f.scratch);
    if (src && dst && (int32_t)method(c, dev, 28, 5, src, 0, 0, dst, 0) >= 0) f.pictures++;     /* CopyRects */
    if (src) method(c, src, 2, 0, 0, 0, 0, 0, 0);
    if (dst) method(c, dst, 2, 0, 0, 0, 0, 0, 0);
}

static void step(CPU *c)
{
    if (!f.open || !f.running) return;
    double t = position();
    int got = 0;
    while (!f.eof) {
        if (f.due_full) {
            if (frame_ms(f.due) > t) break;
            av_frame_unref(f.now);
            av_frame_move_ref(f.now, f.due);
            f.due_full = 0;
            got = 1;
            continue;
        }
        int r = avcodec_receive_frame(f.cc, f.due);
        if (r == 0) { f.due_full = 1; continue; }
        if (r != AVERROR(EAGAIN)) { f.eof = 1; break; }
        if (av_read_frame(f.fc, f.pkt) < 0) { avcodec_send_packet(f.cc, NULL); continue; }
        if (f.pkt->stream_index == f.vi) avcodec_send_packet(f.cc, f.pkt);
        av_packet_unref(f.pkt);
    }
    if (got) show(c);
}

static int ret(CPU *c, uint32_t v)
{
    c->eax = v;
    c->ret = R32(c->esp);
    c->esp += 4;
    return 1;
}

static int hook_film_open_fn(CPU *c)
{
    uint32_t name = ARG(0), holder = ARG(1), slot = ARG(2);
    char host[2048];
    int ok = 0;
    uint32_t path = guest_call(c, FILM_PATH, 1, name);
    pthread_mutex_lock(&lock);
    close_film(c);
    snprintf(f.name, sizeof f.name, "%s", gstr(name));
    if (path && path_to_host(gstr(path), host, sizeof host, 0) && open_pictures(host)) {
        video_sound(host, &f.pcm, &f.frames, &f.channels, &f.rate, &f.length);
        f.target = holder ? R32(holder + 0x88 + 4 * slot) : 0;
        f.open = ok = 1;
    }
    LOG(LOG_ALWAYS, "film: %s: %s, %.1f s", f.name, ok ? "open" : "cannot be opened", f.length / 1000.0);
    pthread_mutex_unlock(&lock);
    return ret(c, 1);
}

static int hook_film_run_fn(CPU *c)
{
    pthread_mutex_lock(&lock);
    f.done = 0;
    if (!f.running) {
        f.since = now_ms();
        f.running = 1;
        uint32_t from = (uint32_t)(f.at * f.rate / 1000.0);
        if (f.pcm && !deterministic && from < f.frames)
            f.voice = sound_stream_start(f.pcm + (size_t)from * f.channels, f.frames - from, f.channels, f.rate);
    }
    pthread_mutex_unlock(&lock);
    return ret(c, 1);
}

static void stop_film(void)
{
    f.at = position();
    f.running = 0;
    silence();
}

static int hook_film_stop_fn(CPU *c)
{
    pthread_mutex_lock(&lock);
    stop_film();
    pthread_mutex_unlock(&lock);
    return ret(c, 1);
}

static int hook_film_ended_fn(CPU *c)
{
    pthread_mutex_lock(&lock);
    if (f.running && position() >= f.length) {      /* (one that couldn't be opened ends at once) */
        stop_film();
        f.done = 1;
    }
    uint32_t d = (uint32_t)f.done;
    pthread_mutex_unlock(&lock);
    return ret(c, d);
}

static int hook_film_rewind_fn(CPU *c)
{
    pthread_mutex_lock(&lock);
    f.at = 0;
    f.since = now_ms();
    if (f.open) {
        av_seek_frame(f.fc, -1, f.fc->start_time != AV_NOPTS_VALUE ? f.fc->start_time : 0, AVSEEK_FLAG_BACKWARD);
        avcodec_flush_buffers(f.cc);
        av_frame_unref(f.due);
        f.due_full = f.eof = 0;
    }
    pthread_mutex_unlock(&lock);
    return ret(c, 0);
}

static int hook_film_close_fn(CPU *c)
{
    pthread_mutex_lock(&lock);
    close_film(c);
    pthread_mutex_unlock(&lock);
    return ret(c, 0);
}

static int hook_film_frame_fn(CPU *c)
{
    pthread_mutex_lock(&lock);
    step(c);
    pthread_mutex_unlock(&lock);
    return 0;
}

void film_init(void)
{
    hook_film_open = hook_film_open_fn;
    hook_film_run = hook_film_run_fn;
    hook_film_stop = hook_film_stop_fn;
    hook_film_ended = hook_film_ended_fn;
    hook_film_rewind = hook_film_rewind_fn;
    hook_film_close = hook_film_close_fn;
    hook_film_frame = hook_film_frame_fn;
}
