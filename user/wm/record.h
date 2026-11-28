#pragma once

#include <gui.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Recording the screen, with ffmpeg: wm gives it frames, width by height of the
// screen's own pixels, 0x00RRGGBB, as many each second as it asked for, and ffmpeg
// encodes them, with any sound it records itself, into the file. A thread of its own
// writes them to it, so ffmpeg falling behind never holds wm up; the newest frame
// stands in for any it missed, so the video keeps time with the sound.

// Starts ffmpeg, recording to path. Returns false, saying why in error, if it couldn't.
bool record_start(const char *path, const struct gui_recording *r, int width, int height, int fps, char *error,
                  size_t size);
bool record_running(void); // and wanting frames
// How many frames are due, since the last were given, by the time since it started.
int record_due(void);
uint32_t *record_buffer(void); // to put the next frame in
void record_frames(int copies); // it's there, standing for that many frames
// No more frames: ffmpeg finishes the file, which record_check says once it has.
void record_stop(void);
int record_fd(void); // ffmpeg's errors, to poll, or -1
// After polling: 0 while it's going, 1 once the file's saved, -1 if it failed, why
// in error.
int record_check(char *error, size_t size);
