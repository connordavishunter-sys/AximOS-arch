# Finding your way around

A map of AximOS's code, for a first change. README.md says what each part does for
someone using AximOS, docs/scene.md how the GPU draws the screen, and CONTRIBUTING.md
how to build, try and test a change. Names below are functions and files to search
for; line numbers would go stale.

## The tree

| Where | What |
|---|---|
| `user/wm/` | wm, the window manager and Wayland compositor |
| `user/libgui/` | libgui, the toolkit every app draws with, as a Wayland client |
| `user/<app>/` | each app, one folder each: `term`, `files`, `editor`, `paint`, `settings`… |
| `user/libaudio/`, `user/codecs/` | sound, through PipeWire, and reading and writing sound files |
| `user/libaximos/` | small helpers shared by everything: `help_option`, accounts, line editing |
| `protocol/` | `aximos-shell-v1.xml`, AximOS's own Wayland protocol, between libgui and wm |
| `share/` | icons, fonts, wallpapers and the boot menu's logo, installed under `/usr/share/aximos` |
| `tools/icons.py` | draws every icon, at 16 and 32 pixels |
| `system/` | `aximos-install`, `aximos-update`, PAM and polkit files |
| `packaging/` | the PKGBUILD for AximOS's pacman packages, and its keyring |
| `iso/` | the archiso profile for the live ISO |
| `tests/` | the tests, which boot the ISO in QEMU: `vm.py` has the helpers |

## wm

wm is two halves. `server.c` is the wlroots side: the screen, input, apps' windows,
and the SceneFX scene the GPU draws. `wm.c` is the window manager as AximOS has
always had it: where windows go, their frames, the taskbar, tray, menus, panels and
notifications, drawn with libgui's drawing functions. `server.h` is the line between
them: `wm_…` functions are wm.c's, called by the server, and `server_…` functions are
the server's, called by wm.c.

In `wm.c`, by what you might be changing:

- **The main loop** is at the end, in `main`: it polls the screen, input, D-Bus and
  timers, then calls `redraw`.
- **Keys and the mouse**: `handle_key` and `handle_mouse`. Shortcuts are in
  `handle_key`, such as Super+F, Print Screen and Ctrl+Print Screen.
- **Drawing**: what wm draws goes in *pieces*, each a part of the scene of its own,
  uploaded only when it changes. `lay_over` places the pieces over the windows each
  frame, and `compose` draws what changed in them. Each piece has a `draw_…_piece`
  function, such as `draw_taskbar_piece`, which calls the drawing code, such as
  `draw_taskbar`.
- **Windows**: `lay_windows` tells the server where each window is and how it looks,
  and `draw_window` draws a frame. Animations are `animate`, with copies of windows
  that share their textures (`server_window_copy`).
- **The taskbar and tray**: `draw_taskbar`, and the panels the tray opens,
  `open_panel`, quick settings, the network, Bluetooth, the calendar and notifications.
- **Menus**: `fill_start_menu` for the start menu; the desktop's and windows' menus
  are filled where they're opened.
- **Notifications**: `add_notice`, with `notice_action` for a button.
- **Recording the screen**: `record_key`, `begin_recording` and `check_recording` in
  `wm.c`, `capture` in `server.c`, and ffmpeg in `record.c`.

The rest of `user/wm/`: `network.c` is NetworkManager's, `bluetooth.c` BlueZ's and
`polkit.c` polkit's agent, all over D-Bus with sd-bus, on wm's poll loop.

wm prints what tests look for, such as `wm: term opened a window, 648x408 at 80 84`,
to its log, which is the journal's `wm` on the ISO, or the terminal with `make run`.

## libgui

libgui is immediate-mode: each frame, an app calls widget functions between
`gui_ui_begin` and `gui_ui_end`, and each returns whether it was used. There's no
tree of widgets to keep in step. `include/gui.h` has all of it, with what each does.

- `ui.c`: the widgets, such as buttons, text boxes, lists, dropdowns, tabs and menus.
- `draw.c`, `font.c`, `cell.c`: drawing, text, and the terminal's cells.
- `gui_wl.c`: the Wayland client, which is windows, input, the clipboard, dragging,
  and AximOS's own protocol.
- `png.c`, `jpeg.c` and the rest: images. `settings.c`: the settings in
  `~/.config/aximos/gui.conf`, which wm and every app share.

## An app of your own

An app is a folder in `user/` with its C files, built by the Makefile's rule for
`APPS`. A small one:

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

To add it:

1. Put it in `user/hello/hello.c`.
2. Add `hello` to one of the Makefile's `APPS_…` folders, which are the start menu's,
   or to `APPS` for the top level. If it links more than libgui, add `LIBS_hello`.
3. Give it an icon in `tools/icons.py`, an `elif name == 'hello':` drawing, saved in
   `share/icons/apps/`, and run `python3 tools/icons.py`.
4. Try it with `make run RUN_APP=$PWD/build/run/lib/aximos/apps/<folder>/hello`.
5. Add a test in `tests/`, as `tests/recorder_test.py` or `tests/term_test.py` do:
   start it, find its widgets from what it prints, click them, and check what happens.

Apps the tests drive print where their widgets are, such as `recorder: at start 10 378 110 26`, so
the tests can click them; `gui_last_rect` says where the last widget went.

## Tests

`tests/vm.py` boots `build/aximos.iso` in QEMU, with the serial port as a root shell.
A test is a plain Python script: it boots the VM, does what someone would, through
`vm.key`, `vm.keys`, `vm.click` and `vm.run`, and calls `check` with a sentence saying
what should have happened. `finish` exits non-zero if any check failed. The tests'
docstrings say, in a few lines, what they show working; reading a couple is the
quickest way to learn how.
