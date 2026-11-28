# Working on AximOS-arch

AximOS's desktop (wm, libgui and its apps) on Arch. README.md covers how it fits
together, docs/hacking.md where things are in the code, docs/libgui.md how to write
an app, and docs/scene.md the GPU compositing. This file is how we work on it.

## The loop for every change

1. Build and check it on the host: `make -j20` (see "Building on the host").
2. Rebuild the packages and ISO, and test it in the QEMU VM:
   `make packages > build/packages.log && make iso`, then `python3 tests/<name>_test.py`,
   at 1x and at 2x (`TEST_SCALE=2 python3 tests/<name>_test.py`). `python3 tests/run.py`
   runs them all. Look at the screenshots the tests save, too.
3. Ask "Commit, push and publish as rN?". Never commit or push without that yes.
4. On "Yes, publish rN": commit, `git push`, then
   `make packages > build/packages.log && make publish`. The laptop updates from that
   through Settings → Updates.
   When the maintainer asks for an ISO release too: `make publish-iso SF_USER=cdh2934`,
   which builds the ISO if it's out of date and puts it on SourceForge.

Publishing needs AximOS's signing key, so only the maintainer does step 4. Contributors
stop at a tested change, and open a pull request, as CONTRIBUTING.md says: with a test
for a new feature, passing at 1x and 2x, before and after screenshots for anything that
looks different, and docs updated. Say in it that Claude Code helped.

rN is the commit count (`git rev-list --count HEAD`, the `.rN.` in `VERSION`), so a
release made of two commits skips a number. Say the number it'll actually be.

## Building on the host

SceneFX 0.5 isn't installed on the host, only in the chroot. It's extracted into
`build/host-scenefx` already, so `PKG_CONFIG_PATH=$PWD/build/host-scenefx/pc make -j20`
works. If `build/` is cleaned, extract it again from the package cache:

```bash
mkdir -p build/host-scenefx && bsdtar -xf build/package-cache/scenefx-0.5-*.pkg.tar.zst -C build/host-scenefx usr
```

Then write `build/host-scenefx/pc/scenefx-0.5.pc` with `prefix` set to
`build/host-scenefx/usr` (absolute), `Cflags: -I${includedir}/scenefx-0.5`,
`Libs: -L${libdir} -lscenefx-0.5`, and build with
`PKG_CONFIG_PATH=$PWD/build/host-scenefx/pc make -j20`.

`make run` runs wm in a window on the desktop you're on, from `build/run`, to try a
change in seconds; the VM's for what needs the whole system.

`./build.sh` installs what's missing and builds everything in one go (`iso`, the
default, `packages` or `all`). Without the signing key, packages build unsigned.

## Tests

- `tests/vm.py` boots `build/aximos.iso` in QEMU. Its serial port is a root shell:
  `vm.run(cmd)`, `vm.keys(text)`, `vm.key('ctrl-shift-t')`, `vm.pointer(x, y, buttons)`
  (right button is 2), `vm.click`, `vm.command(...)` for the QEMU monitor (such as
  plugging in USB drives), `vm.save_screenshot(name)`.
- Apps and wm log what tests check for (`/tmp/<app>.log`, `vm.wm_log()`). `said()`
  waits for a line, `window_at()` finds a window from wm's log. Apps print their state
  on SIGUSR1 (the terminal prints its screen, row by row).
- wm logs a window by its title (the terminal's is "aximos@aximos:~"), not by app name.
- A test's docstring says, in plain words, what the user sees working; each `check()`
  is one sentence of it.

## Conventions

- Comments and docs are plain prose, saying what something is or does for the user, in
  short sentences, British spelling (colour). Match the style of what's around.
- Icons are drawn by `tools/icons.py` at 32px (`name@2x.png`), with new ones also
  downscaled to 16px: add the name to the "new ones" tuple there. Run it after adding
  drawings; both PNGs go in `share/icons/`.
- libgui is immediate-mode (`gui_ui_begin`/`gui_ui_end`). Menu items with icons use
  `gui_menu_icon_item(ui, label, gui_icon("name"))`.
- New runtime dependencies go in `packaging/PKGBUILD` and `iso/packages.x86_64`; new
  link flags in the Makefile's `LIBS_<app>`.
- Update README.md's Status and docs/scene.md when a feature lands.

## Ground rules

- Never write to the host's own drives (on the maintainer's laptop, nvme0n1) without
  asking. The installer and its tests only ever touch the VM's disks.
- sudo without a password is fine for reads and the build's own steps (mkarchroot,
  mkarchiso); ask before anything else.
- Keep personal details out of commits, issues and anything sent outside; the repo is
  public.

## What to work on

The GitHub issues are the list: `gh issue list`, with `good first issue` for small,
self-contained ones, and the labels `wm`, `apps`, `libgui` and `install & boot` for
where each is. docs/hacking.md maps the code: where in `wm.c`, `server.c` and libgui
to look, and how an app's put together. Check an idea isn't there already before
building it; the clock's calendar and the bell panel's notification history are, for
example.
