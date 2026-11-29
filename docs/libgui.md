# Writing apps with libgui

libgui is the toolkit every AximOS app is written with: Files, the terminal,
Settings, Paint and the rest. This is how to write one. `user/libgui/include/gui.h`
has every function, each with a comment saying what it does; this guide is the tour.

## What it's like

- **Immediate-mode**, in the style of Dear ImGui. There's no tree of widget objects to
  build and keep in step with your data. Each frame, your code calls the widgets from
  the top of the window down, and each one draws itself and says what was done to it:
  `if (gui_button(ui, "Save")) save();`. Your own variables are the state.
- **A Wayland client.** Each window is an xdg-shell toplevel, drawn on the CPU into
  shared memory. libgui apps run on wm, and on any other Wayland desktop too.
- **Sharp at 2x.** On screens 2560 wide or more, windows are laid out in the desktop's
  pixels, as at 1x, and drawn with twice as many each way. You write the layout once,
  in desktop pixels, and libgui does the rest.
- **It looks like AximOS** by itself: the theme, light or dark, the accent colour,
  corners, and the font all come from the settings, and change when they do.

## A first app

```c
#include <aximos.h>
#include <gui.h>

static int clicks;

// Each frame: the widgets, from the top, as they are now.
static void frame(struct gui_ui *ui) {
    gui_ui_begin(ui);
    gui_heading(ui, "Hello");
    if (gui_button(ui, "Click me"))
        clicks++;
    gui_label(ui, "Clicked %d times", clicks);
    gui_ui_end(ui);
}

int main(int argc, char **argv) {
    help_option(argc, argv, "usage: hello\nSays hello.\n");
    struct gui_window *window;
    struct gui_message e;
    struct gui_ui ui;

    if (!gui_connect() || !(window = gui_create_window("Hello", 300, 160)))
        return 1;
    gui_ui_init(&ui, window);
    frame(&ui);
    while (gui_next_event(&e) && e.type != GUI_CLOSE) {
        if (gui_ui_event(&ui, &e)) // it changed something, so it's drawn again
            frame(&ui);
    }
    gui_destroy_window(window);
    return 0;
}
```

What each part does:

- `help_option` answers `--help` with the usage text, as every AximOS program does.
- `gui_connect` connects to the compositor, and `gui_create_window` makes a window,
  in desktop pixels. Its icon is the one named after the program, from
  `share/icons/apps/`.
- `gui_ui_init` ties the widgets' state to the window.
- `gui_next_event` waits for the next event. `gui_ui_event` takes its input, the mouse,
  keys, focus, and resizing, which it does itself, and returns whether the frame
  should be drawn again. Most events need one; some, such as a key let go, don't.
- `frame` draws the whole window, between `gui_ui_begin`, which clears it, and
  `gui_ui_end`, which shows it.
- `GUI_CLOSE` comes when the close button's clicked or Super+Q is pressed.

### Building and running it

Put it in `user/hello/hello.c`, and add `hello` to one of the Makefile's start menu
folders, such as `APPS_Accessories := calculator editor paint viewer player hello`.
Then `make run` builds and installs everything into `build/run`, and you can run the
app straight on the desktop you're on, as it's a Wayland client like any other:

```bash
make run
```

```bash
LD_LIBRARY_PATH=build/run/lib build/run/lib/aximos/apps/Accessories/hello
```

`make run` starts wm in a window as well; close it if you only want the app. To try
it inside wm instead, `make run RUN_APP=$PWD/build/run/lib/aximos/apps/Accessories/hello`.

## How frames work

**Labels are names.** A widget is known by its label, so it can keep things such as
whether it's pressed or has the keyboard. Two widgets with the same label would be
taken for one; add `##` and something different after it, which isn't shown: `"Delete##row3"`.
A label that's only `##name` shows nothing, for a widget with a label of its own
above it:

```c
gui_label(ui, "Name");
gui_textbox(ui, "##name", name, sizeof(name));
```

**Your variables are the state.** A checkbox shows `*value` and flips it when clicked;
a text box edits your buffer in place; a dropdown changes your `int`. Widgets return
`true` the frame they're pressed or change what they hold, so that's where you act.

**Frames are drawn after events**, not all the time. If something changes on its own,
such as a download finishing, draw a frame yourself, or post a `GUI_REDRAW` with
`gui_post`. If something changes *during* a frame that was already drawn above, set
`ui->again = true`, and `gui_ui_end` draws the frame once more.

**The keyboard.** Tab and Shift+Tab move between widgets, and Enter or Space presses
the one with the keyboard. `gui_set_focus(ui, "##name", NULL)` gives it to one.
`gui_key(ui, KEY_ENTER)` says whether a key was pressed this frame, and
`gui_shortcut(ui, 's')` whether Ctrl+S was; a capital letter means with Shift.

## Laying out

Widgets go down the window, one under another, each as wide as it needs or the rest
of the line, with the usual spacing.

- `gui_same_line(ui)` puts the next widget beside the last, rather than under it.
- `gui_column_begin(ui, width)` … `gui_column_end(ui)`: the widgets between go in a
  column, and what comes after goes beside it.
- `gui_scroll_begin(ui, "##list", height)` … `gui_scroll_end(ui)`: an area that
  scrolls, with the wheel and a scroll bar, when what's in it doesn't fit. A height
  of 0 goes down to the bottom of the window.
- `gui_room(ui)` says how much of the line is left, and `gui_last_rect(ui)` where the
  last widget went.
- `gui_space(ui, width, height)` leaves room to draw something yourself, and returns
  where it is (see "Drawing your own").

## The widgets

| Widget | What it is |
|---|---|
| `gui_heading`, `gui_label`, `gui_separator` | text: a heading, a line of `printf`-style text, a line across |
| `gui_button`, `gui_button_sized` | a button; returns `true` when pressed |
| `gui_checkbox` | a checkbox, for a `bool` |
| `gui_slider` | a slider, for an `int` between two values |
| `gui_dropdown` | one of a list of strings, for an `int` |
| `gui_textbox`, `gui_password` | a line of text, in your buffer; the password one shows stars |
| `gui_textarea`, `gui_code_area` | several lines of text; the code one colours it, with line numbers, wrapping and indenting if asked |
| `gui_list`, `gui_list_icons` | a list that scrolls, choosing one, or several with `gui_list_marks`; returns `GUI_LIST_ACTIVATED` on a double-click or Enter |
| `gui_grid` | pictures with names under them, as Files' grid view is |
| `gui_image_button` | a picture with its name under it, framed when selected |
| `gui_progress` | a progress bar, for a fraction from 0 to 1 |
| `gui_display` | a big display, as the calculator's |

Lists and grids can rename an item in place, as Files does, with `gui_edit_name`,
`gui_list_edit` and `gui_edit_result`.

## Menus, tabs, dialogs and help

Some things go at the top of a frame, in this order: a dialog or the help, then the
menu bar, then tabs, then the rest.

**Menus.** `gui_menu_bar` starts the bar. Each `gui_menu` that returns `true` is open,
and has its items, then `gui_menu_end`. Items return `true` when chosen. Give them
icons with `gui_menu_icon_item`, as the other apps do; `tools/icons.py` has icons for
the usual things, such as `open`, `save`, `copy`, `delete` and `refresh`.

```c
gui_menu_bar(ui);
if (gui_menu(ui, "File")) {
    if (gui_menu_icon_item(ui, "Open...", gui_icon("open")))
        gui_picker_open(&picker, home, "", false);
    gui_menu_separator(ui);
    if (gui_menu_item(ui, "Quit"))
        quitting = true;
    gui_menu_end(ui);
}
```

**Right-click menus.** `gui_context_menu(ui, "##menu", area)` opens where `area` is
right-clicked, and is filled like `gui_menu`. Right-clicking a list selects the item
under the mouse, and `ui->clicked_item` says which.

**Tabs.** `gui_tabs(ui, names, count, &active, &closing)` draws a bar of tabs, and says
when one's chosen (`GUI_TABS_CHANGED`), closed (`GUI_TABS_CLOSE`, with `closing` set)
or a new one's wanted (`GUI_TABS_NEW`). Ctrl+Tab, Ctrl+W and Ctrl+T work by themselves.
Pass `NULL` for `closing` for tabs that can't be closed, as Settings' pages are.

**Dialogs.** `gui_dialog(ui, message, buttons, count)` shows a message with buttons over
the middle of the window, and dims what's behind it. It returns the button pressed,
counting from 1, or 0 until one is; Escape presses the last.

**Help.** `gui_help(ui, help)` shows the app's keyboard shortcuts when F1 is pressed:
a line each, the keys, then what they do, lined up with spaces. Call it when there's
no dialog showing.

**Opening and saving files.** A `struct gui_file_picker` fills the window while it's
open: `gui_picker_open` opens it, and while `picker.open`, call `gui_file_picker` in
place of your own widgets. It returns `GUI_PICKED`, with the path in `picker.path`,
`GUI_PICK_CANCELLED`, or 0 until one or the other.

## A second app

A stopwatch, with a menu, a dialog, a timer and a keyboard shortcut:

```c
#include <aximos.h>
#include <gui.h>
#include <stdio.h>
#include <time.h>

static const char *const help = "Space         Start or stop\n"
                                "Ctrl+R        Reset\n"
                                "F1            This help";
static long started = -1, kept; // running since, in milliseconds, and the time before
static bool asking;              // whether to reset

static long now_ms(void) {
    struct timespec t;

    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000L + t.tv_nsec / 1000000;
}

static long elapsed(void) {
    return kept + (started >= 0 ? now_ms() - started : 0);
}

static void start_stop(void) {
    if (started >= 0)
        kept = elapsed(), started = -1;
    else
        started = now_ms();
}

static void frame(struct gui_ui *ui) {
    static const char *const buttons[] = {"Reset", "Cancel"};
    char shown[32];
    int button;
    long t = elapsed();

    gui_ui_begin(ui);
    if (asking && (button = gui_dialog(ui, "Reset the stopwatch?", buttons, 2))) {
        if (button == 1)
            kept = 0, started = started >= 0 ? now_ms() : -1;
        asking = false;
    } else if (!asking) {
        gui_help(ui, help);
    }
    gui_menu_bar(ui);
    if (gui_menu(ui, "Stopwatch")) {
        if (gui_menu_icon_item(ui, "Reset", gui_icon("refresh")))
            asking = true;
        gui_menu_end(ui);
    }
    snprintf(shown, sizeof(shown), "%ld:%02ld.%ld", t / 60000, t / 1000 % 60, t / 100 % 10);
    gui_display(ui, shown, 64);
    if (gui_button(ui, started >= 0 ? "Stop" : "Start") || gui_key(ui, KEY_SPACE))
        start_stop();
    if (gui_shortcut(ui, 'r'))
        asking = true;
    gui_ui_end(ui);
}

int main(int argc, char **argv) {
    help_option(argc, argv, "usage: stopwatch\nTimes things.\n");
    struct gui_window *window;
    struct gui_message e;
    struct gui_ui ui;

    if (!gui_connect() || !(window = gui_create_window("Stopwatch", 320, 200)))
        return 1;
    gui_ui_init(&ui, window);
    gui_timer_start(100, true); // a GUI_TIMER each tenth of a second, to show the time going on
    frame(&ui);
    while (gui_next_event(&e) && e.type != GUI_CLOSE) {
        if (gui_ui_event(&ui, &e))
            frame(&ui);
    }
    gui_destroy_window(window);
    return 0;
}
```

The space bar starts and stops it as well as the button; Space would also press the
button with the keyboard, but only when the button has it, so the key's looked at too.

## Drawing your own

For what the widgets don't do, such as a graph, a canvas to paint on, or a game,
`gui_space` leaves room, and you draw there on the window's canvas, after the widgets
above it:

```c
struct gui_rect r = gui_space(ui, 0, 120); // across the window, 120 high
struct gui_canvas *c = &ui->window->canvas;

gui_fill_rounded(c, r.x, r.y, r.width, r.height, 6, 0x181B21);
gui_text(c, r.x + 8, r.y + 8, "Drawn by hand", 0xFFFFFF, 1);
```

- Coordinates are desktop pixels, as everywhere else; at 2x, everything's drawn twice
  as sharp without you doing anything.
- Colours are `0x00RRGGBB`. `GUI_NONE` is no colour, for an outline without a fill.
- `gui_fill`, `gui_fill_rounded` and `gui_frame_rounded` draw rectangles; `gui_text`
  draws text, in DejaVu Sans, at a whole-number scale, and `gui_mono_text` in
  columns. `gui_text_width` measures it.
- `gui_icon("name")` gives an icon, 16 pixels square, from `share/icons/`, at the
  screen's scale; `gui_image_load` loads a PNG, JPEG, BMP, GIF or WebP file; and
  `gui_draw_image` draws either.
- To match the theme, load the settings with `gui_settings_load`: `settings.light` says
  which theme it is, and `gui_accent_colors[settings.accent]` is the accent colour.
  Load them again on `GUI_SETTINGS`, which comes when they change.

The Tasks app (`user/tasks/tasks.c`) draws its graphs this way, and Snake
(`user/snake/snake.c`) its whole game.

## Timers, and waiting on other things

`gui_timer_start(ms, repeat)` sends a `GUI_TIMER` every `ms` milliseconds, or once;
`gui_ui_event` returns `true` for it, so the frame's drawn again. Its number is in
`e.x`, for telling timers apart.

An app that waits on other files too, such as a socket, D-Bus, or a child process's
output, polls them together with libgui's connection. `gui_fd` is the connection,
`gui_ready` says if an event's already waiting, and `gui_due_ms` how long until a
timer or a key repeating is due; then `gui_wait_event(&e, 0)` takes an event without
waiting:

```c
for (;;) {
    int due = gui_due_ms();
    struct pollfd fds[2] = {{.fd = gui_fd(), .events = POLLIN}, {.fd = my_fd, .events = POLLIN}};

    poll(fds, 2, gui_ready() ? 0 : due);
    if (fds[1].revents)
        read_mine(), frame(&ui);

    int got = gui_wait_event(&e, 0);

    if (got < 0 || (got && e.type == GUI_CLOSE))
        break;
    if (got && gui_ui_event(&ui, &e))
        frame(&ui);
}
```

Files does this for udisks2, as drives come and go, and the terminal for its shells.

## Talking to the desktop

- **Notifications:** `gui_notify(window, title, text)`, or `gui_notify_action` with a
  button that runs a command.
- **The clipboard:** `gui_clipboard_set` and `gui_clipboard_get` for text, and
  `gui_clipboard_set_image` and `gui_clipboard_get_image` for pictures.
- **Dragging files:** `gui_drag_file(path)` starts dragging one; a window it's dropped
  on gets a `GUI_DROP`, whose path `gui_dropped_file` gives, and `gui_ui_drop` tells
  the widgets, so lists and tabs know what it landed on.
- **Opening files:** `gui_app_for(path)` says which app the settings open a file with,
  and `gui_app_path` where an app is. `gui_recent_add` adds a file to what was opened
  lately, which Files shows in its Recent place.
- **Installed apps:** `gui_desktop_apps` lists the apps installed from Arch's
  packages, as their .desktop files describe them, `gui_desktop_start` starts one, with
  a file or without, and `gui_desktop_icon` finds its icon in the icon theme.
- **The trash:** `gui_trash(path)` moves something to it, as Delete in Files does.
- **Settings:** `gui_settings_load`, `gui_settings_save`, then `gui_settings_changed`,
  which tells wm and every app to load them again.
- **The screen:** `gui_screen()` gives its size and scale, as of the last
  `GUI_SCREEN`, which comes after the window's made and whenever it changes.
- **See-through windows:** `gui_set_translucent(window, true)` has wm blur what's
  under the window, through pixels with a top byte above 0, as the terminal's
  background does with transparency on.

## Making it testable

The tests boot the ISO in QEMU and drive apps with the mouse and keyboard, so an app
says where its widgets are, for them to click, and what it did, for them to check.
Print a line when something happens, and where a widget is when it moves, with
`gui_last_rect` after drawing it:

```c
static void report(struct gui_ui *ui, int index, const char *what) {
    static struct gui_rect places[8];
    struct gui_rect r = gui_last_rect(ui);

    if (memcmp(&places[index], &r, sizeof(r)))
        printf("hello: at %s %d %d %d %d\n", what, r.x, r.y, r.width, r.height);
    places[index] = r;
}
```

Call `fflush(stdout)` after each frame, so the lines come out as they happen. A test
then starts the app, finds a widget with `widget(vm, log, 'hello', 'start')` from
`tests/vm.py`, clicks it, and checks what the app printed. `tests/recorder_test.py`
is a short one to copy.

## A new app, from start to finish

1. Its code in `user/<name>/`, any number of `.c` and `.h` files.
2. Its name in a start menu folder in the Makefile, `APPS_Accessories`, `APPS_Games`,
   `APPS_System` or `APPS_Demos`, or in `APPS` for the top level. If it links more than
   libgui, its libraries in `LIBS_<name>`, such as `LIBS_player := -laudio -lpthread`.
3. An icon: an `elif name == '<name>':` drawing in `tools/icons.py`, its name in the
   tuple of new apps' icons there, then `python3 tools/icons.py`, which writes
   `share/icons/apps/<name>.png` and `<name>@2x.png`.
4. Try it with `make run`, and run it as above.
5. A test in `tests/`, passing at 1x and 2x, as CONTRIBUTING.md says.
6. A line in README.md's Status about it. It goes in the `aximos-apps` package with
   the others without anything more, unless it needs a package Arch has to be
   installed with it, which goes in `packaging/PKGBUILD` and `iso/packages.x86_64`.
