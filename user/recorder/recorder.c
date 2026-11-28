#include <aximos.h>
#include <gui.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

// What Ctrl+Print Screen opens: how to record the screen, then Start, which has wm
// record it. wm starts it with a connection of its own, so only it can ask; pressing
// Ctrl+Print Screen again stops the recording. The choices are kept for next time, in
// ~/.config/aximos/recorder.conf.

static const char *const formats[] = {"MP4", "WebM", "MKV"};
static const char *const format_names[] = {"mp4", "webm", "mkv"};
static const char *const qualities[] = {"High", "Medium", "Low"};
static const char *const rates[] = {"60 fps", "30 fps", "The screen's own rate"};
static const int rate_fps[] = {60, 30, 0};

#define SIZES 4
static char size_text[SIZES][48];
static const char *size_items[SIZES];
static int size_heights[SIZES], size_count;

static int format, quality, size, rate, size_saved; // size_saved: as loaded, till the sizes are known
static bool microphone, system_sound = true, countdown;
static char message[96];

static void config_path(char path[GUI_PATH_MAX]) {
    const char *home = getenv("HOME");

    snprintf(path, GUI_PATH_MAX, "%s/.config/aximos/recorder.conf", home ? home : "");
}

static int clamp(int value, int count) {
    return value >= 0 && value < count ? value : 0;
}

static void load(void) {
    char path[GUI_PATH_MAX], key[32];
    int value;
    FILE *f;

    config_path(path);
    if (!(f = fopen(path, "r")))
        return;
    while (fscanf(f, "%31s %d", key, &value) == 2) {
        if (!strcmp(key, "format"))
            format = clamp(value, 3);
        else if (!strcmp(key, "quality"))
            quality = clamp(value, 3);
        else if (!strcmp(key, "size"))
            size_saved = value; // checked once the sizes are known
        else if (!strcmp(key, "rate"))
            rate = clamp(value, 3);
        else if (!strcmp(key, "microphone"))
            microphone = value;
        else if (!strcmp(key, "system_sound"))
            system_sound = value;
        else if (!strcmp(key, "countdown"))
            countdown = value;
    }
    fclose(f);
}

static void save(void) {
    char path[GUI_PATH_MAX];
    FILE *f;

    config_path(path);
    *strrchr(path, '/') = '\0';
    mkdir(path, 0755);
    config_path(path);
    size_saved = size;
    if (!(f = fopen(path, "w")))
        return;
    fprintf(f, "format %d\nquality %d\nsize %d\nrate %d\nmicrophone %d\nsystem_sound %d\ncountdown %d\n", format, quality,
            size, rate, microphone, system_sound, countdown);
    fclose(f);
}

// The screen's own size, then smaller ones, of those less tall than it, once wm's
// said how big it is, and again if it changes.
static void find_sizes(void) {
    const struct gui_screen *s = gui_screen();
    int width = s->width * s->scale, height = s->height * s->scale;

    size_count = 0;
    snprintf(size_text[size_count], sizeof(size_text[0]), "The screen's own, %dx%d", width, height);
    size_heights[size_count++] = 0;
    snprintf(size_text[size_count], sizeof(size_text[0]), "Half, %dx%d", width / 2 / 2 * 2, height / 2 / 2 * 2);
    size_heights[size_count++] = height / 2 / 2 * 2;
    if (height > 1080 && height / 2 < 1080) {
        snprintf(size_text[size_count], sizeof(size_text[0]), "1080p");
        size_heights[size_count++] = 1080;
    }
    if (height > 720 && height / 2 != 720) {
        snprintf(size_text[size_count], sizeof(size_text[0]), "720p");
        size_heights[size_count++] = 720;
    }
    for (int i = 0; i < size_count; i++)
        size_items[i] = size_text[i];
    size = clamp(size_saved, size_count);
}

static void report(struct gui_ui *ui, int index, const char *what) {
    static struct gui_rect places[8];
    struct gui_rect r = gui_last_rect(ui);

    if (memcmp(&places[index], &r, sizeof(r)))
        printf("recorder: at %s %d %d %d %d\n", what, r.x, r.y, r.width, r.height);
    places[index] = r;
}

// Returns whether wm's recording.
static bool frame(struct gui_ui *ui) {
    bool start;

    gui_ui_begin(ui);
    start = gui_key(ui, KEY_ENTER);
    gui_heading(ui, "Record the screen");
    gui_label(ui, "Format");
    gui_dropdown(ui, "##format", formats, 3, &format);
    gui_label(ui, "Quality");
    gui_dropdown(ui, "##quality", qualities, 3, &quality);
    gui_label(ui, "Resolution");
    gui_dropdown(ui, "##size", size_items, size_count, &size);
    gui_label(ui, "Frame rate");
    gui_dropdown(ui, "##rate", rates, 3, &rate);
    gui_checkbox(ui, "Record the microphone", &microphone);
    report(ui, 1, "microphone");
    gui_checkbox(ui, "Record the computer's sound", &system_sound);
    report(ui, 2, "system sound");
    gui_checkbox(ui, "Count down from 5 first", &countdown);
    report(ui, 3, "countdown");
    if (message[0])
        gui_label(ui, "%s", message);
    gui_label(ui, "Ctrl+Print Screen again stops it.");
    start |= gui_button(ui, "Start recording");
    report(ui, 0, "start");
    gui_ui_end(ui);
    fflush(stdout);
    if (!start)
        return false;

    struct gui_recording r = {format_names[format], quality, size_heights[size], rate_fps[rate], microphone,
                              system_sound, countdown};

    save();
    if (!gui_record(&r)) {
        snprintf(message, sizeof(message), "wm couldn't be asked to record.");
        printf("recorder: wm couldn't be asked\n");
        ui->again = true;
        return false;
    }
    printf("recorder: started %s, quality %d, height %d, %d fps%s%s%s\n", r.format, r.quality, r.height, r.fps,
           r.microphone ? ", microphone" : "", r.system_sound ? ", sound" : "", r.countdown ? ", counting down" : "");
    return true;
}

int main(int argc, char **argv) {
    help_option(argc, argv, "usage: recorder\n"
                            "How to record the screen, which wm opens on Ctrl+Print Screen, and only it can start.\n");
    struct gui_window *window;
    struct gui_message e;
    struct gui_ui ui;
    bool done = false;

    if (!gui_connect()) {
        dprintf(2, "recorder: couldn't connect to wm\n");
        return 1;
    }
    load();
    if (!(window = gui_create_window("Record the screen", 380, 440))) {
        dprintf(2, "recorder: couldn't make its window\n");
        return 1;
    }
    find_sizes(); // as wm's said the screen's size by now
    gui_ui_init(&ui, window);
    printf("recorder: open\n");
    done = frame(&ui);
    while (!done && gui_next_event(&e) && e.type != GUI_CLOSE) {
        if (e.type == GUI_SCREEN)
            find_sizes(), ui.again = true;
        if (gui_ui_event(&ui, &e))
            done = frame(&ui);
    }
    gui_destroy_window(window);
    return 0;
}
