# Security

AximOS logs people in, asks for admins' passwords as polkit's agent, installs itself
onto drives, and updates from a signed repository, so a hole in it can matter. If
you find one, please tell the maintainer privately first, rather than in an issue or
a discussion, so it can be fixed before it's known.

## Reporting one

Use GitHub's private reporting: on the repository's **Security** tab, choose **Report
a vulnerability**. Only you and the maintainer see what you write. Say what's wrong,
how to make it happen, and what someone could do with it. A test in the VM showing
it, or the steps to show it there, helps most. If you can't use GitHub's reporting,
email [aximos2026@gmail.com](mailto:aximos2026@gmail.com) instead.

You'll hear back within a week, and once it's fixed, a release says so, with your name
if you'd like.

## What's covered

The newest release, which installed systems update to from Settings. Anything in this
repository counts, but these matter most:

- the log-in and lock screens, and greetd's and PAM's part in them (`user/login`)
- wm as polkit's agent, asking for admins' passwords (`user/wm/polkit.c`)
- what only wm's own programs may ask of it, such as unlocking and recording the
  screen (`protocol/aximos-shell-v1.xml`, `user/wm/server.c`)
- the installer, which runs as root (`system/aximos-install`)
- updating: the signed repository, its keyring and `aximos-update`, which runs as root
  (`packaging/keyring`, `system/aximos-update`)

Holes in Arch's own packages, such as wlroots, the kernel or systemd, are theirs:
please report them to Arch or the project itself.
