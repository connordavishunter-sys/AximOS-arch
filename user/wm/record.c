#include "record.h"
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

// Three frames: the one wm's filling, the one waiting for the thread, and the one it's
// writing. A frame wm finishes while one's still waiting takes its place, and the
// count of frames it stands for.
static struct {
    bool running, stopping;
    pid_t pid;
    int input, errors;   // ffmpeg's standard input, and its standard error
    int width, height, fps;
    int64_t started;     // in nanoseconds, on the monotonic clock
    int64_t stopped;     // likewise, once it's stopped, or 0
    bool interrupted;    // told to finish, as Ctrl+C would
    long sent;           // frames given since
    uint32_t *filling, *waiting, *writing;
    int waiting_copies;
    pthread_t thread;
    bool thread_started;
    pthread_mutex_t lock;
    pthread_cond_t ready;
    char said[512];      // the end of what ffmpeg said
    char path[1024];
} rec = {.input = -1, .errors = -1, .lock = PTHREAD_MUTEX_INITIALIZER, .ready = PTHREAD_COND_INITIALIZER};

static int64_t now_ns(void) {
    struct timespec t;

    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}

static bool write_all(int fd, const void *data, size_t size) {
    const char *p = data;

    while (size) {
        ssize_t n = write(fd, p, size);

        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return false;
        p += n;
        size -= (size_t)n;
    }
    return true;
}

static void *writer(void *data) {
    size_t size = (size_t)rec.width * rec.height * 4;

    (void)data;
    for (;;) {
        int copies;

        pthread_mutex_lock(&rec.lock);
        while (!rec.waiting_copies && !rec.stopping)
            pthread_cond_wait(&rec.ready, &rec.lock);
        if (!rec.waiting_copies) {
            pthread_mutex_unlock(&rec.lock);
            break;
        }
        uint32_t *swap = rec.writing;

        rec.writing = rec.waiting;
        rec.waiting = swap;
        copies = rec.waiting_copies;
        rec.waiting_copies = 0;
        pthread_mutex_unlock(&rec.lock);
        for (int i = 0; i < copies; i++) {
            if (!write_all(rec.input, rec.writing, size))
                goto done; // ffmpeg stopped
        }
    }
done:
    close(rec.input); // so ffmpeg finishes the file
    rec.input = -1;
    return NULL;
}

// ffmpeg's arguments, for what was asked.
static int arguments(char **argv, char (*text)[64], const struct gui_recording *r, int width, int height, int fps,
                     const char *path) {
    static const int x264_crf[] = {18, 23, 28}, vp9_crf[] = {31, 36, 42};
    bool webm = !strcmp(r->format, "webm");
    int n = 0, t = 0, sounds = 0;

#define ARG(s) (argv[n++] = (char *)(s))
#define ARGF(...) (snprintf(text[t], sizeof(text[0]), __VA_ARGS__), argv[n++] = text[t++])
    ARG("ffmpeg"), ARG("-hide_banner"), ARG("-loglevel"), ARG("error"), ARG("-nostdin");
    ARG("-f"), ARG("rawvideo"), ARG("-pix_fmt"), ARG("bgr0"), ARG("-video_size"), ARGF("%dx%d", width, height);
    ARG("-framerate"), ARGF("%d", fps), ARG("-i"), ARG("pipe:0");
    if (r->microphone) {
        ARG("-f"), ARG("pulse"), ARG("-i"), ARG("default");
        sounds++;
    }
    if (r->system_sound) {
        ARG("-f"), ARG("pulse"), ARG("-i"), ARG("@DEFAULT_MONITOR@");
        sounds++;
    }
    ARG("-map"), ARG("0:v");
    if (sounds == 2)
        ARG("-filter_complex"), ARG("[1:a][2:a]amix=inputs=2:duration=longest[a]"), ARG("-map"), ARG("[a]");
    else if (sounds == 1)
        ARG("-map"), ARG("1:a");
    ARG("-vf");
    if (r->height > 0 && r->height < height)
        ARGF("scale=-2:%d:flags=bicubic,format=yuv420p", r->height);
    else
        ARG("scale=trunc(iw/2)*2:trunc(ih/2)*2,format=yuv420p");
    if (webm) {
        ARG("-c:v"), ARG("libvpx-vp9"), ARG("-deadline"), ARG("realtime"), ARG("-cpu-used"), ARG("8");
        ARG("-row-mt"), ARG("1"), ARG("-b:v"), ARG("0"), ARG("-crf"), ARGF("%d", vp9_crf[r->quality % 3]);
        if (sounds)
            ARG("-c:a"), ARG("libopus"), ARG("-b:a"), ARG("128k");
    } else {
        ARG("-c:v"), ARG("libx264"), ARG("-preset"), ARG("ultrafast"), ARG("-crf"), ARGF("%d", x264_crf[r->quality % 3]);
        if (sounds)
            ARG("-c:a"), ARG("aac"), ARG("-b:a"), ARG("192k");
        if (!strcmp(r->format, "mp4"))
            ARG("-movflags"), ARG("+faststart");
    }
    if (sounds)
        ARG("-shortest"); // the sound goes on, so it ends with the video
    ARG("-y"), ARG(path);
    argv[n] = NULL;
#undef ARG
#undef ARGF
    return n;
}

bool record_start(const char *path, const struct gui_recording *r, int width, int height, int fps, char *error,
                  size_t size) {
    char *argv[96], text[16][64];
    int in[2], err[2];
    size_t frame = (size_t)width * height * 4;

    if (rec.running || rec.pid > 0) {
        snprintf(error, size, "It's recording already.");
        return false;
    }
    width &= ~1, height &= ~1; // as the encoders need
    if (width <= 0 || height <= 0 || fps <= 0) {
        snprintf(error, size, "There's no screen to record.");
        return false;
    }
    arguments(argv, text, r, width, height, fps, path);
    free(rec.filling), free(rec.waiting), free(rec.writing);
    rec.filling = malloc(frame), rec.waiting = malloc(frame), rec.writing = malloc(frame);
    if (!rec.filling || !rec.waiting || !rec.writing) {
        snprintf(error, size, "There's not enough memory.");
        return false;
    }
    if (pipe2(in, O_CLOEXEC) < 0 || pipe2(err, O_CLOEXEC) < 0) {
        snprintf(error, size, "%s", strerror(errno));
        return false;
    }
    if ((rec.pid = fork()) == 0) {
        int null = open("/dev/null", O_RDWR);

        dup2(in[0], 0), dup2(null, 1), dup2(err[1], 2);
        signal(SIGPIPE, SIG_DFL);
        execvp("ffmpeg", argv);
        dprintf(2, "ffmpeg isn't installed\n");
        _exit(127);
    }
    close(in[0]), close(err[1]);
    if (rec.pid < 0) {
        close(in[1]), close(err[0]);
        snprintf(error, size, "%s", strerror(errno));
        return false;
    }
    fcntl(err[0], F_SETFL, O_NONBLOCK);
    rec.input = in[1], rec.errors = err[0];
    rec.width = width, rec.height = height, rec.fps = fps;
    rec.started = now_ns(), rec.sent = 0, rec.stopped = 0, rec.interrupted = false;
    rec.waiting_copies = 0, rec.stopping = false, rec.said[0] = '\0';
    snprintf(rec.path, sizeof(rec.path), "%s", path);
    rec.thread_started = !pthread_create(&rec.thread, NULL, writer, NULL);
    rec.running = rec.thread_started;
    if (!rec.running) {
        snprintf(error, size, "Its thread couldn't start.");
        close(rec.input), rec.input = -1;
        return false;
    }
    return true;
}

bool record_running(void) {
    return rec.running;
}

int record_due(void) {
    long due;

    if (!rec.running)
        return 0;
    due = (long)((now_ns() - rec.started) * rec.fps / 1000000000) + 1; // the first at once
    return due > rec.sent ? (int)(due - rec.sent) : 0;
}

uint32_t *record_buffer(void) {
    return rec.filling;
}

void record_frames(int copies) {
    if (!rec.running || copies <= 0)
        return;
    pthread_mutex_lock(&rec.lock);
    uint32_t *swap = rec.waiting;

    rec.waiting = rec.filling;
    rec.filling = swap;
    rec.waiting_copies += copies;
    rec.sent += copies;
    pthread_cond_signal(&rec.ready);
    pthread_mutex_unlock(&rec.lock);
}

void record_stop(void) {
    if (!rec.running)
        return;
    pthread_mutex_lock(&rec.lock);
    rec.running = false;
    rec.stopping = true;
    rec.stopped = now_ns();
    pthread_cond_signal(&rec.ready);
    pthread_mutex_unlock(&rec.lock);
}

int record_fd(void) {
    return rec.errors;
}

int record_check(char *error, size_t size) {
    char buffer[256];
    ssize_t n;
    struct stat st;

    if (rec.errors < 0)
        return 0;
    while ((n = read(rec.errors, buffer, sizeof(buffer) - 1)) > 0) {
        size_t had = strlen(rec.said);

        buffer[n] = '\0';
        if (had + (size_t)n >= sizeof(rec.said)) // keep the end
            memmove(rec.said, rec.said + had / 2, had - had / 2 + 1), had -= had / 2;
        snprintf(rec.said + had, sizeof(rec.said) - had, "%s", buffer);
    }
    if (n < 0 && (errno == EAGAIN || errno == EINTR)) {
        // Still going, 5 s after it stopped: told to finish, as Ctrl+C would.
        if (rec.stopped && !rec.interrupted && now_ns() - rec.stopped > 5000000000LL && rec.pid > 0) {
            kill(rec.pid, SIGINT);
            rec.interrupted = true;
        }
        return 0;
    }
    // ffmpeg's gone, as it's closed its standard error.
    close(rec.errors);
    rec.errors = -1;
    if (rec.running)
        record_stop();
    if (rec.thread_started)
        pthread_join(rec.thread, NULL);
    rec.thread_started = false;
    waitpid(rec.pid, NULL, 0);
    rec.pid = 0;
    free(rec.filling), free(rec.waiting), free(rec.writing);
    rec.filling = rec.waiting = rec.writing = NULL;
    for (char *end = rec.said + strlen(rec.said); end > rec.said && (end[-1] == '\n' || end[-1] == '\r');)
        *--end = '\0';
    if (rec.said[0])
        printf("wm: ffmpeg said: %s\n", rec.said);
    if (stat(rec.path, &st) == 0 && st.st_size > 4096) // more than a header, so it's been written
        return 1;
    snprintf(error, size, "%s", rec.said[0] ? (strrchr(rec.said, '\n') ? strrchr(rec.said, '\n') + 1 : rec.said)
                                            : "ffmpeg stopped without saving it.");
    return -1;
}
