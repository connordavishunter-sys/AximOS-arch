"""Recording the screen: Ctrl+Print Screen opens the recorder, whose Start has wm
record, with a red dot and the time in the top right, which the video leaves out;
Ctrl+Print Screen again saves it in ~/Videos, as an MP4 that plays. Then, as chosen
last time, a WebM at 720p, after counting down from 5."""
import re, time
from vm import SCALE, VM, check, finish, widget, wait_for, mark

RED = lambda r, g, b: r > 180 and g < 110 and b < 110


def probe(vm, path):
    """ffprobe's streams and duration, as codec_type=codec_name lines and duration."""
    return vm.run(f'ffprobe -v error -show_entries stream=codec_type,codec_name,width,height '
                  f'-show_entries format=duration -of compact "{path}"', 30)


def reds(vm, path, r):
    """How many red pixels there are where the red dot was, in a frame from the middle of the video."""
    x, y, w, h = (v * SCALE for v in r)
    out = vm.run(f'ffmpeg -v error -ss 2 -i "{path}" -frames:v 1 -vf crop={w}:{h}:{x}:{y} -f rawvideo '
                 f'-pix_fmt rgb24 - | od -An -tu1 -v', 30)
    values = [int(v) for v in out.split() if v.isdigit()]
    return sum(RED(*values[i:i + 3]) for i in range(0, len(values) - 2, 3)), len(values) // 3


vm = VM()
try:
    vm.boot()
    assert vm.wait_wm('wm: running at', 60), vm.wm_log()
    time.sleep(2)

    # Ctrl+Print Screen: the recorder.
    at = mark(vm)
    vm.key('ctrl-print')
    log = wait_for(vm, 'recorder: at start', 20, at)
    check('Ctrl+Print Screen opens the recorder', log and 'wm: recorder opened' in log, vm.wm_log()[at:])
    time.sleep(1)
    print('screenshot:', vm.save_screenshot('recorder'))

    # Start: recording, with the red dot and the time in the top right.
    at = mark(vm)
    vm.click(*widget(vm, vm.wm_log(), 'recorder', 'start'))
    log = wait_for(vm, 'wm: recording shown at', 20, at)
    check('Start has wm record', log and 'wm: recording to' in log, vm.wm_log()[at:])
    path = re.findall(r'wm: recording to (.+), \d+x\d+ at', log or '')
    shown = tuple(map(int, re.findall(r'wm: recording shown at (\d+) (\d+) (\d+) (\d+)', log or '')[-1])) if log else None
    time.sleep(1.5)
    w, h, pixel = vm.screenshot()
    on_screen = shown and RED(*((pixel((shown[0] + 17) * SCALE, (shown[1] + shown[3] // 2) * SCALE) >> s) & 255 for s in (16, 8, 0)))
    check('with a red dot in the top right', on_screen, shown)
    print('screenshot:', vm.save_screenshot('recording'))
    vm.key('meta_l-ret') # something happening: a terminal opening
    time.sleep(3)
    vm.key('meta_l-q')
    time.sleep(1)

    # Ctrl+Print Screen again: saved, an MP4 of the screen, which plays.
    at = mark(vm)
    vm.key('ctrl-print')
    log = wait_for(vm, 'wm: recording saved', 30, at)
    check('Ctrl+Print Screen again saves it', log and path and f'wm: recording saved {path[-1]}' in log,
          vm.wm_log()[at:])
    if path:
        info = probe(vm, path[-1])
        duration = re.findall(r'duration=([\d.]+)', info)
        check('in ~/Videos, as an MP4', path[-1].startswith('/home/aximos/Videos/Recording ') and path[-1].endswith('.mp4')
              and 'codec_name=h264' in info, info)
        check('of the whole screen', f'width={1280 * SCALE}|height={800 * SCALE}' in info, info)
        check('with the computer\'s sound', 'codec_name=aac' in info, info)
        check('as long as it went on', duration and 4 <= float(duration[0]) <= 15, info)
        found, total = reds(vm, path[-1], shown) if shown else (None, 0)
        check('without the red dot in it', total > 0 and found == 0, (found, total))
    print('screenshot:', vm.save_screenshot('recording-saved'))
    time.sleep(1)

    # As chosen last time: a WebM, at 720p, with no sound, after counting down from 5.
    vm.run('su aximos -c "mkdir -p ~/.config/aximos && printf \'format 1\\nquality 2\\nsize %d\\nrate 1\\n'
           'microphone 0\\nsystem_sound 0\\ncountdown 1\\n\' > ~/.config/aximos/recorder.conf"' % (2 if SCALE == 1 else 3))
    at = mark(vm)
    vm.key('ctrl-print')
    check('the recorder opens again', wait_for(vm, 'recorder: at start', 20, at), vm.wm_log()[at:])
    time.sleep(1)
    at = mark(vm)
    vm.key('ret')
    log = wait_for(vm, 'wm: recording in 5', 10, at)
    check('Enter starts it, counting down', log and 'recorder: started webm, quality 2, height 720, 30 fps, counting down' in log,
          vm.wm_log()[at:])
    time.sleep(1.5)
    print('screenshot:', vm.save_screenshot('recording-countdown'))
    log = wait_for(vm, 'wm: recording to', 10, at)
    check('then records', log, vm.wm_log()[at:])
    path = re.findall(r'wm: recording to (.+), \d+x\d+ at 30 fps', log or '')
    time.sleep(3)
    at = mark(vm)
    vm.key('ctrl-print')
    log = wait_for(vm, 'wm: recording saved', 30, at)
    check('and saves it', log, vm.wm_log()[at:])
    if path:
        info = probe(vm, path[-1])
        check('as a WebM, at 720p, without sound', path[-1].endswith('.webm') and 'codec_name=vp9' in info
              and '|height=720' in info and 'codec_type=audio' not in info, info)
    check('wm keeps running', 'wm' in vm.run('pgrep -x wm >/dev/null && echo wm'), vm.wm_log()[-1500:])
finally:
    vm.close()
finish()
