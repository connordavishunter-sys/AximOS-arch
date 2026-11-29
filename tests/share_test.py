"""Sharing the screen: apps see the protocols for copying it, for games' hold on the
pointer, for bringing a window forward and for input methods, and the session's
portal for sharing it is wlroots', which wm's told where apps connect. Firefox, as
Meet, Zoom's and Discord's pages are, shares the whole screen, at its own size."""
import base64, re, time
from vm import SCALE, VM, USER, WIDTH, HEIGHT, check, finish, mark, wait_for

HOME = f'/home/{USER}'
PROTOCOLS = ['zwlr_screencopy_manager_v1', 'ext_image_copy_capture_manager_v1',
             'ext_output_image_capture_source_manager_v1', 'zwp_pointer_constraints_v1',
             'zwp_relative_pointer_manager_v1', 'xdg_activation_v1', 'wp_fractional_scale_manager_v1',
             'zwp_text_input_manager_v3']

# A page that, clicked, shares the screen, and turns green if a frame of it came, of
# the whole screen, with the desktop's colours in it, red if not, and blue if sharing
# was refused.
PAGE = '''<!doctype html><html><body style="margin:0;height:100vh;background:#888"><script>
document.addEventListener('click', async () => {
  try {
    const stream = await navigator.mediaDevices.getDisplayMedia({video: true});
    const video = document.createElement('video');
    video.srcObject = stream; video.muted = true; await video.play();
    await new Promise(r => setTimeout(r, 2000));
    const canvas = document.createElement('canvas');
    canvas.width = video.videoWidth; canvas.height = video.videoHeight;
    const g = canvas.getContext('2d'); g.drawImage(video, 0, 0);
    const d = g.getImageData(0, 0, canvas.width, canvas.height).data, colours = new Set();
    for (let i = 0; i < d.length; i += 4 * 997) colours.add(d[i] << 16 | d[i + 1] << 8 | d[i + 2]);
    console.log(`shared ${canvas.width}x${canvas.height}, ${colours.size} colours`);
    document.body.style.background = canvas.width == %d && canvas.height == %d && colours.size > 8 ? '#0c0' : '#c00';
  } catch (e) { console.log('sharing failed: ' + e); document.body.style.background = '#00c'; }
});
</script></body></html>''' % (WIDTH, HEIGHT)

# A profile of its own, which lets pages share the screen without asking, as the
# portal's the one that asks, and starts without its first-run pages.
PREFS = '''user_pref("media.navigator.permission.disabled", true);
user_pref("browser.shell.checkDefaultBrowser", false);
user_pref("browser.aboutwelcome.enabled", false);
user_pref("trailhead.firstrun.didSeeAboutWelcome", true);
user_pref("browser.startup.homepage_override.mstone", "ignore");
user_pref("datareporting.policy.dataSubmissionPolicyBypassNotification", true);
user_pref("toolkit.telemetry.reportingpolicy.firstRun", false);
user_pref("devtools.console.stdout.content", true);
'''


def colour(c):
    r, g, b = c >> 16, c >> 8 & 255, c & 255
    return 'green' if g > 150 and r < 80 and b < 80 else 'red' if r > 150 and g < 80 else \
        'blue' if b > 150 and r < 80 else 'grey' if abs(r - 0x88) < 12 and abs(g - 0x88) < 12 else hex(c)


vm = VM()
try:
    vm.boot()
    check('wm runs as the live account', vm.wait_wm('wm: running at', 60), vm.wm_log())
    time.sleep(2)
    uid = vm.run(f'id -u {USER}')
    bus = f'DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/{uid}/bus XDG_RUNTIME_DIR=/run/user/{uid}'

    # The protocols, as an app sees them when it connects.
    vm.run('rm -f /tmp/globals.log')
    vm.as_user('WAYLAND_DEBUG=client timeout 5 foot -e true > /tmp/globals.log 2>&1')
    time.sleep(6)
    globals_ = vm.run("grep -o 'wl_registry#[0-9]*.global([0-9]*, \"[a-z0-9_]*\"' /tmp/globals.log | "
                      "grep -o '\"[a-z0-9_]*\"' | tr -d '\"' | sort -u | tr '\\n' ' '", 10).split()
    missing = [p for p in PROTOCOLS if p not in globals_]
    check('apps see the protocols for copying the screen, holding the pointer, bringing windows forward '
          'and input methods', globals_ and not missing, (missing, globals_))

    # The session's services know where apps connect, and which desktop it is.
    env = vm.run(f'runuser -u {USER} -- env {bus} systemctl --user show-environment', 10)
    check('wm tells the session\'s services where apps connect', re.search(r'^WAYLAND_DISPLAY=wayland-\d+', env, re.M)
          and 'XDG_CURRENT_DESKTOP=AximOS' in env and 'XDG_SESSION_TYPE=wayland' in env, env)
    types = vm.run(f'runuser -u {USER} -- env {bus} busctl --user get-property org.freedesktop.portal.Desktop '
                   '/org/freedesktop/portal/desktop org.freedesktop.portal.ScreenCast AvailableSourceTypes', 40)
    check('the portal for sharing the screen is there', types.startswith('u '), types)
    portals = vm.run('ps -eo comm | grep -c "^xdg-desktop-por"; ps -eo args | grep -o "xdg-desktop-portal-wlr" | head -1', 10)
    check('served by wlroots\' portal', 'xdg-desktop-portal-wlr' in portals, portals)

    # Firefox shares the screen.
    vm.run('mkdir -p /tmp/share-profile')
    vm.run(f'echo {base64.b64encode(PAGE.encode()).decode()} | base64 -d > /tmp/share.html')
    vm.run(f'echo {base64.b64encode(PREFS.encode()).decode()} | base64 -d > /tmp/share-profile/user.js')
    vm.run(f'chown -R {USER}: /tmp/share-profile /tmp/share.html; rm -f /tmp/firefox.log')
    at = mark(vm)
    # As wm starts apps, saying it's a Wayland desktop, AximOS, which is what has
    # Firefox share the screen through the portal.
    desktop = 'XDG_SESSION_TYPE=wayland XDG_CURRENT_DESKTOP=AximOS'
    vm.as_user(f'{bus} {desktop} firefox --new-instance --profile /tmp/share-profile file:///tmp/share.html > /tmp/firefox.log 2>&1')
    log = wait_for(vm, 'wm: firefox opened a window', 90, at)
    check('Firefox opens', log, vm.wm_log()[at:])
    found = re.findall(r'wm: firefox opened a window, (\d+)x(\d+) at (-?\d+) (-?\d+)', log or '')
    if found:
        w, h, x, y = map(int, found[-1])
        time.sleep(8) # for the page to load
        cx, cy = x + w // 2, y + h // 2 + 40
        _, _, pixel = vm.screenshot()
        check('with the page', colour(pixel(cx * SCALE, cy * SCALE)) == 'grey', hex(pixel(cx * SCALE, cy * SCALE)))
        vm.click(cx, cy)
        shown = None
        for _ in range(30):
            time.sleep(1)
            _, _, pixel = vm.screenshot()
            # Beside where it was clicked, as the pointer's left there.
            if (shown := colour(pixel((cx - 100) * SCALE, cy * SCALE))) in ('green', 'red', 'blue'):
                break
        said = vm.run("grep -a 'shared\\|sharing failed' /tmp/firefox.log | tail -3", 10)
        detail = (vm.run(f'journalctl -b --no-pager -q _UID={uid} | grep -i portal | tail -15', 15), shown, said)
        check('Firefox shares the screen, with the desktop in it', shown == 'green', detail)
        check(f'the whole screen, at {WIDTH}x{HEIGHT}', f'shared {WIDTH}x{HEIGHT}' in said, detail)
        print('screenshot:', vm.save_screenshot('share-firefox'))
    vm.run('pkill -x firefox')
finally:
    vm.close()
finish()
