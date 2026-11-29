#include <ctype.h>
#include <dirent.h>
#include <gui.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

// Apps installed from Arch's packages, such as Firefox, say what they are in a
// .desktop file: its name, the command that starts it, its icon and what kind of app
// it is. They're in ~/.local/share/applications and /usr/share/applications, with
// someone's own one hiding the system's of the same name. Only the [Desktop Entry]
// group's keys matter here, and only Name's own, not those in other languages.

#define MAX_EXEC 1024
#define MAX_ARGS 64

struct entry {
    struct gui_desktop_app app;
    char exec[MAX_EXEC], try_exec[GUI_PATH_MAX], categories[256], dir[GUI_PATH_MAX];
    bool application, hidden, terminal, only_elsewhere;
};

// The folders, most wanted first: ~/.local/share/applications, then each in
// XDG_DATA_DIRS, or /usr/local/share and /usr/share.
static int data_folders(char (*folders)[GUI_PATH_MAX], int max, const char *under) {
    const char *home = getenv("XDG_DATA_HOME"), *dirs = getenv("XDG_DATA_DIRS");
    int count = 0;

    if (home && *home)
        snprintf(folders[count++], GUI_PATH_MAX, "%s/%s", home, under);
    else if ((home = getenv("HOME")))
        snprintf(folders[count++], GUI_PATH_MAX, "%s/.local/share/%s", home, under);
    if (!dirs || !*dirs)
        dirs = "/usr/local/share:/usr/share";
    while (*dirs && count < max) {
        size_t len = strcspn(dirs, ":");

        if (len)
            snprintf(folders[count++], GUI_PATH_MAX, "%.*s/%s", (int)len, dirs, under);
        dirs += len + (dirs[len] == ':');
    }
    return count;
}

static bool is_true(const char *value) {
    return !strcmp(value, "true");
}

// A value, with its \s, \n, \t, \r and \\ turned back into what they stand for.
static void unescape(char *to, size_t room, const char *from) {
    size_t n = 0;

    for (; *from && n + 1 < room; from++) {
        if (*from == '\\' && from[1]) {
            from++;
            to[n++] = *from == 's' ? ' ' : *from == 'n' ? '\n' : *from == 't' ? '\t' : *from == 'r' ? '\r' : *from;
        } else {
            to[n++] = *from;
        }
    }
    to[n] = '\0';
}

// Whether a category is in a list of them, such as "Network;WebBrowser;".
static bool has_category(const char *list, const char *category) {
    size_t len = strlen(category);

    for (const char *at = list; *at; at += strcspn(at, ";"), at += *at == ';') {
        if (strcspn(at, ";") == len && !strncmp(at, category, len))
            return true;
    }
    return false;
}

// The start menu's folder for an app, by the main category it gives.
static const char *folder_for(const char *categories) {
    if (has_category(categories, "Game"))
        return "Games";
    if (has_category(categories, "Network"))
        return "Internet";
    if (has_category(categories, "System") || has_category(categories, "Settings"))
        return "System";
    return "Accessories";
}

// A program on the PATH, or at a path, that can be run.
static bool can_run(const char *program) {
    const char *path = getenv("PATH");
    char full[GUI_PATH_MAX];

    if (strchr(program, '/'))
        return access(program, X_OK) == 0;
    if (!path)
        path = "/usr/local/bin:/usr/bin";
    while (*path) {
        size_t len = strcspn(path, ":");

        snprintf(full, sizeof(full), "%.*s/%s", (int)len, path, program);
        if (len && access(full, X_OK) == 0)
            return true;
        path += len + (path[len] == ':');
    }
    return false;
}

static bool load(const char *path, struct entry *e) {
    FILE *f = fopen(path, "r");
    char line[2048];
    bool in_entry = false;

    if (!f)
        return false;
    memset(e, 0, sizeof(*e));
    snprintf(e->app.path, sizeof(e->app.path), "%s", path);
    snprintf(e->app.id, sizeof(e->app.id), "%s", strrchr(path, '/') ? strrchr(path, '/') + 1 : path);
    while (fgets(line, sizeof(line), f)) {
        char *key = line, *value;

        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '[') {
            in_entry = !strcmp(line, "[Desktop Entry]");
            continue;
        }
        if (!in_entry || line[0] == '#' || !(value = strchr(line, '=')))
            continue;
        *value++ = '\0';
        for (char *end = value - 2; end >= key && isspace((unsigned char)*end); end--)
            *end = '\0';
        while (isspace((unsigned char)*value))
            value++;
        if (!strcmp(key, "Type"))
            e->application = !strcmp(value, "Application");
        else if (!strcmp(key, "Name"))
            unescape(e->app.name, sizeof(e->app.name), value);
        else if (!strcmp(key, "Icon"))
            unescape(e->app.icon, sizeof(e->app.icon), value);
        else if (!strcmp(key, "Exec"))
            unescape(e->exec, sizeof(e->exec), value);
        else if (!strcmp(key, "TryExec"))
            unescape(e->try_exec, sizeof(e->try_exec), value);
        else if (!strcmp(key, "Path"))
            unescape(e->dir, sizeof(e->dir), value);
        else if (!strcmp(key, "Categories"))
            snprintf(e->categories, sizeof(e->categories), "%s", value);
        else if (!strcmp(key, "NoDisplay") || !strcmp(key, "Hidden"))
            e->hidden |= is_true(value);
        else if (!strcmp(key, "Terminal"))
            e->terminal = is_true(value);
        else if (!strcmp(key, "OnlyShowIn")) // for other desktops only, such as GNOME's
            e->only_elsewhere = *value != '\0';
    }
    fclose(f);
    snprintf(e->app.folder, sizeof(e->app.folder), "%s", folder_for(e->categories));
    return true;
}

// Whether the menu should show it: an app, with a name and a command, that's there.
static bool shown(const struct entry *e) {
    return e->application && !e->hidden && !e->only_elsewhere && e->app.name[0] && e->exec[0] &&
           (!e->try_exec[0] || can_run(e->try_exec));
}

static int compare_apps(const void *a, const void *b) {
    const struct gui_desktop_app *x = a, *y = b;

    return strcasecmp(x->name, y->name);
}

int gui_desktop_apps(struct gui_desktop_app *apps, int max) {
    char folders[16][GUI_PATH_MAX];
    char (*seen)[GUI_TITLE_MAX] = calloc(256, GUI_TITLE_MAX);
    int count = 0, seen_count = 0, folder_count = data_folders(folders, 16, "applications");
    struct entry *e = malloc(sizeof(*e));

    for (int i = 0; seen && e && i < folder_count; i++) {
        DIR *dir = opendir(folders[i]);
        struct dirent *d;

        while (dir && (d = readdir(dir))) {
            char path[GUI_PATH_MAX];
            size_t len = strlen(d->d_name);
            bool already = false;

            if (len < 9 || strcmp(d->d_name + len - 8, ".desktop") || len >= GUI_TITLE_MAX)
                continue;
            for (int j = 0; j < seen_count && !already; j++)
                already = !strcmp(seen[j], d->d_name);
            snprintf(path, sizeof(path), "%s/%s", folders[i], d->d_name);
            if (already || !load(path, e))
                continue;
            if (seen_count < 256) // one earlier hides those later, even if it's hidden itself
                snprintf(seen[seen_count++], GUI_TITLE_MAX, "%s", d->d_name);
            if (shown(e) && count < max)
                apps[count++] = e->app;
        }
        if (dir)
            closedir(dir);
    }
    free(seen);
    free(e);
    qsort(apps, count, sizeof(*apps), compare_apps);
    return count;
}

// Exec's command, split into its words, as a shell would but without running one,
// with its field codes filled in: %f and %u as the file, %F and %U as well, %i as
// the icon, %c as the name and %k as the .desktop file. A word that's only a code
// with nothing to fill it in goes.
static int split_exec(const struct entry *e, const char *file, char *words, size_t room, char **argv, int max) {
    size_t n = 0, start = 0;
    int count = 0;
    bool literal = false, quoted = false; // whether the word has more than codes, such as ""

#define PUT(c) (n + 1 < room ? (void)(words[n++] = (c)) : (void)0)
    for (const char *s = e->exec;; s++) {
        const char *text = NULL;

        if (!*s || (!quoted && isspace((unsigned char)*s))) {
            if ((literal || n > start) && count < max - 1) {
                words[n] = '\0';
                argv[count++] = words + start;
                n = n + 1 < room ? n + 1 : n;
            }
            start = n;
            literal = false;
            if (!*s)
                break;
        } else if (*s == '"') {
            quoted = !quoted;
            literal = true;
        } else if (quoted && *s == '\\' && s[1]) {
            PUT(*++s);
        } else if (*s == '%' && s[1]) {
            char code = *++s;

            if (code == '%')
                PUT('%');
            else if (strchr("fFuU", code))
                text = file;
            else if (code == 'c')
                text = e->app.name;
            else if (code == 'k')
                text = e->app.path;
            else if (code == 'i' && e->app.icon[0] && n == start && count < max - 1) {
                argv[count++] = "--icon";
                text = e->app.icon;
            }
            for (; text && *text; text++)
                PUT(*text);
        } else {
            PUT(*s);
        }
    }
#undef PUT
    argv[count] = NULL;
    return count;
}

bool gui_desktop_start(const char *path, const char *file) {
    struct entry *e = malloc(sizeof(*e));
    char words[MAX_EXEC * 2 + GUI_PATH_MAX], term[GUI_PATH_MAX];
    char *argv[MAX_ARGS + 1];
    char **run = argv + 1;
    int count;
    pid_t pid;

    if (!e)
        return false;
    if (!load(path, e) || !e->exec[0] || !(count = split_exec(e, file, words, sizeof(words), argv + 1, MAX_ARGS))) {
        free(e);
        return false;
    }
    if (e->terminal && gui_app_path("term", term)) { // in AximOS's terminal, which runs the command it's given
        argv[0] = term;
        run = argv;
    }
    if ((pid = fork()) == 0) {
        if (e->dir[0] && chdir(e->dir) < 0)
            _exit(127);
        setsid();
        execvp(run[0], run);
        _exit(127);
    }
    free(e);
    return pid > 0;
}

// The sizes icon themes are drawn at, as their folders are named, smallest first.
static const int theme_sizes[] = {16, 22, 24, 32, 48, 64, 96, 128, 192, 256, 512};
#define THEME_SIZES (int)(sizeof(theme_sizes) / sizeof(*theme_sizes))

static bool is_file(const char *path) {
    struct stat st;

    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

bool gui_desktop_icon(const char *icon, int size, char path[GUI_PATH_MAX]) {
    char folders[16][GUI_PATH_MAX];
    int folder_count = data_folders(folders, 16, "icons/hicolor");
    int first = 0;
    size_t len = strlen(icon);

    if (!*icon)
        return false;
    if (icon[0] == '/') {
        snprintf(path, GUI_PATH_MAX, "%s", icon);
        return len > 4 && !strcasecmp(icon + len - 4, ".png") && is_file(path);
    }
    if (strchr(icon, '/'))
        return false;
    while (first < THEME_SIZES - 1 && theme_sizes[first] < size)
        first++;
    // The size wanted, or the nearest bigger, which shrinks well, then smaller ones.
    for (int i = first; i < THEME_SIZES; i++) {
        for (int f = 0; f < folder_count; f++) {
            snprintf(path, GUI_PATH_MAX, "%s/%dx%d/apps/%s.png", folders[f], theme_sizes[i], theme_sizes[i], icon);
            if (is_file(path))
                return true;
        }
    }
    for (int i = first - 1; i >= 0; i--) {
        for (int f = 0; f < folder_count; f++) {
            snprintf(path, GUI_PATH_MAX, "%s/%dx%d/apps/%s.png", folders[f], theme_sizes[i], theme_sizes[i], icon);
            if (is_file(path))
                return true;
        }
    }
    snprintf(path, GUI_PATH_MAX, "/usr/share/pixmaps/%s.png", icon);
    return is_file(path);
}
