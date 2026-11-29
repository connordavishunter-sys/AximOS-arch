> **AI disclosure:** all of the code from this repository's owner is written by Claude
> Opus 5.5, in Claude Code. Contributions from others say in their pull request which AI
> tools, if any, helped write them.

<p align="center"><img src="docs/logo.svg" width="112" alt="AximOS's logo, an A of glass"></p>

# AximOS on Arch

<p align="center">
  <a href="https://sourceforge.net/projects/aximos/files/"><b>Download the live ISO</b></a> ·
  <a href="CONTRIBUTING.md">Contribute</a> ·
  <a href="https://github.com/connordavishunter-sys/AximOS-arch/issues?q=is%3Aopen+label%3A%22good+first+issue%22">Good first issues</a> ·
  <a href="https://github.com/connordavishunter-sys/AximOS-arch/discussions">Discussions</a>
</p>

<p align="center"><img src="docs/screenshot.png" alt="AximOS's desktop, with Files open, renaming a folder"></p>

**AximOS is alpha.** It boots, installs and updates, and it's used every day, but it's
only been on a few computers, so expect rough edges. The live ISO boots straight into
the desktop, and installs from there, beside another system or in its place.

**Contributors wanted.** AximOS is actively looking for contributors, and every
contribution is appreciated, big or small, including vibe-coded ones, as long as they
follow the [AI guidelines](CONTRIBUTING.md#ai-tools). The
[good first issues](https://github.com/connordavishunter-sys/AximOS-arch/issues?q=is%3Aopen+label%3A%22good+first+issue%22)
are a place to start.

AximOS's desktop on Arch Linux: **wm**, AximOS's window manager, as a Wayland compositor
on wlroots, with XWayland, so ordinary Linux apps open in its windows beside AximOS's
own. It keeps everything that made it AximOS's: its frames, taskbar, tray, start menu,
workspaces, animations, glass and drawing. Arch does the rest: systemd, NetworkManager,
PipeWire and UPower in place of AximOS's own init, netd and audiod.

AximOS began with a kernel of its own, then moved onto an LFS-style Linux with its own
userland, in the AximOS repository. This repository takes its desktop and apps onto Arch.

## Status

Phase one: wm on wlroots, libgui's apps as Wayland clients, Wayland and X apps in wm's
windows, PipeWire for sound, greetd with wm's own log-in screen, pacman packages, and a
live ISO that boots straight into the desktop, tested in QEMU.

Phase two, under way: the tray's network icon opens a Wi-Fi panel, on NetworkManager,
listing the networks nearby and the cable, joining open, secured and hidden networks,
leaving and forgetting them, and turning Wi-Fi off, as airplane mode does too. The
brightness keys and slider set the backlight through logind, as its file is root's. On
screens 2560 wide or more, everything's drawn at 2x, at the screen's own resolution:
wm, libgui's apps, whose canvases are laid out as at 1x and drawn twice as sharp, and
Wayland apps such as foot, at their own 2x. X apps draw at 1x, made twice the size.
The live ISO's installer, in System, puts AximOS on a drive: in place of an AximOS
already on it, in its free space, or over the whole of it. Settings is the system's
front end: its Network, Power, Date & time and About pages are NetworkManager's,
UPower's and power-profiles-daemon's, timedated's and hostnamed's, and wm asks for an
admin's password, as polkit's agent, when a change needs one. Taskbar buttons have a
menu, the desktop's makes new folders and files and opens Settings, and things are
renamed where their names are, on the desktop and in Files. Installed systems update
from AximOS's own signed repository and Arch's, from Settings' Updates page, which wm
tells of each day. Files drag from the desktop into apps, and from one app to
another: the editor, Paint, the viewer and the player open them, Files moves them into
its folder, and the terminal types their paths. Bluetooth has its own panel in the
tray, BlueZ's: it finds devices nearby, pairs and connects, with wm as BlueZ's agent
for any code pairing asks to be checked or typed, and PipeWire plays through
headphones and speakers once they're connected. USB sticks, cards and discs show down
Files' side as they're plugged in, udisks2's: clicking one mounts it, without a
password, and Eject unmounts it and powers it off, so it can be taken out.
Ctrl+Print Screen records the screen: the recorder asks for the format (MP4, WebM or
MKV), quality, resolution, frame rate, whether to record the microphone and the
computer's sound, and whether to count down first, then wm records, with ffmpeg, with
a red dot and the time in the top right, which the video leaves out. Ctrl+Print Screen
again saves it in ~/Videos.
Apps can share the screen, as in a call in Meet, Zoom or Discord, through the
desktop's portals: wlroots' for sharing it, which shares all of it, and GTK's for the
rest, such as opening files. Games can lock the pointer or keep it in their window,
and hear how far the mouse moved, browsers are brought forward when another app opens
a link in them, and apps hear the screen's scale, and have a place for input methods
to type into.
Apps installed from Arch's packages are in the start menu beside AximOS's own, in its
folders by the category their .desktop files give, with their icons, and its search
finds them: Firefox, which the ISO has, is in Internet.

Still to come: screens beyond the first.

## How it fits together

- **wm** (`user/wm`) is `wm.c`, the window manager as it was, and `server.c`, its
  wlroots server. wlroots has the screen, through DRM, the input, through libinput,
  and the session, through libseat. The GPU composites the screen, through SceneFX,
  wlroots' scene graph with blur, shadows and rounded corners (`docs/scene.md`): apps'
  windows straight from their buffers, and what wm draws itself, the desktop, title bars,
  the taskbar, panels, menus and the cursor, each in a part of its own, uploaded only
  when it changes. Glass blurs what's behind it on the GPU, flyouts fade and slide there,
  windows open, close, minimize and tile there, as copies sharing their textures, and
  the night light is a colour transform there. A fullscreen window, as its app or
  Super+F asks, covers the taskbar, and is all that's composited, but for what's over
  it. At 2x, everything's drawn at the
  screen's own resolution, and only laid out in the desktop's pixels, each two of the
  screen's across.
- **Icons** are 16x16, with a 32x32 one for 2x beside each, `name@2x.png`, which
  `tools/icons.py` draws. AximOS's logo, an A of glass on the accent colour, is
  `logo` there, and `docs/logo.svg` at any size. It's on the Apps button, the log-in
  and lock screens, Settings' About page, the installer's first page, and Limine's menu.
- **libgui** (`user/libgui`) is a Wayland client: each window is an xdg-shell toplevel,
  drawn from shared memory, with the clipboard and dragging files on Wayland's data
  device. wm's own drags, from the desktop, are Wayland drags too, once over an app,
  so any Wayland app takes them. That's cleaner than keeping its own socket protocol beside Wayland: wm has one
  kind of app, not two, and libgui's apps run on any Wayland desktop. What Wayland has no
  protocol for goes through AximOS's own, `protocol/aximos-shell-v1.xml`: notifications
  with buttons, blur behind see-through windows, the screen's size and scale, settings
  changing, and the log-in screen unlocking.
- **libaudio** (`user/libaudio`) plays through PipeWire, as PulseAudio, which
  pipewire-pulse serves, and reads and writes sound files with Arch's codec libraries.
- **The network** (`user/wm/network.c`) is NetworkManager's, over D-Bus with sd-bus, on
  wm's own poll loop. Networks joined from the panel belong to whoever's logged in, as
  NetworkManager lets them make those without an admin's password.
- **Admin rights** come from polkit, whose agent wm is (`user/wm/polkit.c`): it
  shows its own dialog for the password, which polkit's helper checks, through its
  socket. Settings' system pages (`user/settings/system.c`) ask for what needs it
  as interactive, so polkit asks wm, and the network's is wm's own `network.c`.
- **Installing**: the installer (`user/installer`) asks which drive, how, the first
  account, the computer's name and the time zone, then runs `aximos-install`
  (`system/aximos-install`) as root. That copies the live system onto an ext4 root,
  takes out what only the live system has (its account, logging in by itself, the
  serial port's root shell, the tests' tools and itself, and the development tools
  unless they were asked for), and makes the account. Limine boots it, from AximOS's
  own boot partition, with a menu of every other system's EFI loader it finds, so a
  system beside it, such as CachyOS, stays in the menu.
- **Updating**: `make packages` versions each build from git and signs the packages
  and the repository's database with AximOS's key, whose public half is
  `aximos-keyring`'s (`packaging/keyring`). `make publish` puts them on this
  repository's `packages` release, which installed systems' `pacman.conf` has as
  `[aximos]`, trusting only that key. Settings' Updates page lists what's waiting, with
  `checkupdates`, and installs it with `aximos-update`, through `pkexec`, so wm asks for
  the password; wm looks each day, and says when there are some. `aximos-update` keeps
  what each update changed in `/var/lib/aximos/last-update`, and `aximos-update --undo`,
  from Settings or the boot menu's recovery entry, which starts a text console without
  wm, puts back the versions it replaced: from pacman's cache, or else the Arch Linux
  Archive, or the release, which keeps the version before the newest.
- **The live ISO** is on SourceForge, at sourceforge.net/projects/aximos, as GitHub's
  releases can't hold a file over 2 GiB: `make publish-iso SF_USER=...` uploads it,
  with its checksum and signature, which an `iso-rN` release here has too, with the link.
- **Logging in**: greetd runs `wm --login`, whose log-in screen (`user/login`) logs in
  through greetd's socket. The lock screen checks the password with PAM.

## Building

On Arch, or anything based on it, `build.sh` installs whatever the build needs and
builds the live ISO, `build/aximos.iso`, in one go; `./build.sh packages` stops at the
packages, and `./build.sh all` builds wm and the apps here. Without AximOS's signing
key, the packages are built unsigned, which the ISO takes.

```bash
./build.sh
```

Or by hand:

```bash
sudo pacman -S --needed base-devel wlroots0.20 scenefx wayland wayland-protocols libinput libxkbcommon pixman libdrm libpulse pam stb mpg123 lame flac libvorbis libogg opus faad2 faac libxcrypt ttf-dejavu
```

```bash
make
```

`make install` puts it under `/usr`, or `DESTDIR` and `PREFIX`. `make packages` builds
the pacman packages, `aximos-libgui`, `aximos-apps` and `aximos-desktop`, in a clean
chroot of Arch's own repositories, which needs devtools. `make iso` makes
`build/aximos.iso`, which needs archiso, and `make test` boots it in QEMU and runs the
tests in `tests/`.

wm runs in a window on another Wayland desktop as well as on the screen itself:
`make run` builds it and starts it that way, from `build/`, with the terminal open in
it. `WM_NESTED=1 wm foot` starts it with foot in it, and `WLR_BACKENDS=headless` runs it
with no screen at all. `kill -USR1` saves what it's showing to
`$XDG_RUNTIME_DIR/wm-screen.png`.

## The live ISO

It boots straight into the desktop as `aximos`, whose password, for the lock screen, is
`aximos`. It has Arch's base and kernel, NetworkManager, PipeWire with WirePlumber,
UPower, `nvidia-open` for NVIDIA's GPUs, `foot`, `xterm` and DejaVu's fonts. The serial port has a root
shell, for the tests, and hostapd and dnsmasq, which the Wi-Fi test makes access points
of simulated radios with.

## Contributing

AximOS is actively looking for contributors, and contributions of every size are
appreciated: bug reports, fixes, features, docs, and code written with AI tools, vibe
coding included, as long as it follows the AI guidelines in CONTRIBUTING.md: say which
tools helped, and test the change and understand it, as you would code of your own.

CONTRIBUTING.md says how to send a change: fork, try it with `make run`, test it in
the VM, and open a pull request. docs/hacking.md is a map of the code, for a first
change, and docs/libgui.md how to write an app. Bugs go in Issues, and questions and
ideas in Discussions; security holes go privately, as SECURITY.md says. Everyone's
expected to follow CODE_OF_CONDUCT.md.

## License

GNU General Public License, version 3 or later: LICENSE.
