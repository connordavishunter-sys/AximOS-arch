"""Apps installed from Arch's packages are in the start menu beside AximOS's own, as
their .desktop files say: Firefox, the browser, is in Internet, with its own icon, and
opens in a wm window from there. Searching finds installed apps by their names, and
runs them, and those whose .desktop file says not to show them aren't shown."""
import re, time
from vm import SCALE, VM, USER, center_of, check, finish, mark, wait_for

HOME = f'/home/{USER}'
APPS = f'{HOME}/.local/share/applications'

vm = VM()
try:
    vm.boot()
    check('wm runs as the live account', vm.wait_wm('wm: running at', 60), vm.wm_log())
    check('Firefox is installed', vm.run('test -f /usr/share/applications/firefox.desktop && echo yes') == 'yes',
          vm.run('ls /usr/share/applications'))

    # Someone's own .desktop files: a game, and one that says not to show it.
    vm.run(f'mkdir -p {APPS}')
    vm.run(f"printf '[Desktop Entry]\\nType=Application\\nName=Hello Test\\nExec=sh -c \"echo started > /tmp/hello-started\"\\n"
           f"Categories=Game;\\n' > {APPS}/hello.desktop")
    vm.run(f"printf '[Desktop Entry]\\nType=Application\\nName=Secret Test\\nExec=true\\nNoDisplay=true\\n' > {APPS}/secret.desktop")
    vm.run(f'chown -R {USER}: {HOME}/.local')

    # The start menu, with Internet among its folders, and Firefox in it.
    at = mark(vm)
    vm.key('meta_l')
    log = wait_for(vm, 'wm: menu 0 item Internet at', 10, at)
    check('the start menu has an Internet folder', log, vm.wm_log()[at:])
    check('beside AximOS\'s own apps and folders', log and 'wm: menu 0 item Accessories at' in log[at:]
          and 'wm: menu 0 item term at' in log[at:], log and log[at:])
    at = mark(vm)
    vm.click(*center_of(log, 'menu 0 item Internet'))
    log = wait_for(vm, 'wm: menu 1 item Firefox at', 10, at)
    check('Firefox is in it', log, vm.wm_log()[at:])
    print('screenshot:', vm.save_screenshot('apps-internet'))
    if log:
        x, y = center_of(log, 'menu 1 item Firefox')
        ix, iy, _, ih = map(int, re.findall(r'wm: menu 1 item Firefox at (\d+) (\d+) (\d+) (\d+)', log)[-1])
        _, _, pixel = vm.screenshot()
        # Its icon is at the item's left, orange, where the plain program icon isn't.
        colours = {pixel((ix + 6 + dx) * SCALE, (iy + ih // 2 + dy) * SCALE) for dx in range(16) for dy in range(-8, 8)}
        check('with its own icon', any(c >> 16 > 0xC0 and c >> 8 & 0xFF < 0xA0 and c & 0xFF < 0x60 for c in colours),
              sorted(map(hex, colours))[:20])

        at = mark(vm)
        vm.click(x, y)
        check('clicking it starts Firefox', wait_for(vm, 'wm: starting Firefox', 10, at), vm.wm_log()[at:])
        check('which opens in a wm window', wait_for(vm, 'wm: firefox opened a window', 90, at), vm.wm_log()[at:])
        time.sleep(5)
        print('screenshot:', vm.save_screenshot('apps-firefox'))
        vm.run('pkill -x firefox')
        time.sleep(3)

    # Searching finds an installed app by its name, and Enter runs it.
    at = mark(vm)
    vm.key('meta_l')
    wait_for(vm, 'wm: menu 0 at', 10, at)
    vm.keys('hello')
    log = wait_for(vm, 'wm: search hello: 1 apps', 10, at)
    check('searching finds an installed app', log, vm.wm_log()[at:])
    shot = vm.save_screenshot('apps-search')
    vm.key('ret')
    time.sleep(3)
    check('and Enter runs it', vm.run('cat /tmp/hello-started') == 'started', vm.wm_log()[at:])

    at = mark(vm)
    vm.key('meta_l')
    wait_for(vm, 'wm: menu 0 at', 10, at)
    vm.keys('secret')
    check('apps that say not to show them aren\'t shown', wait_for(vm, 'wm: search secret: 0 apps', 10, at),
          vm.wm_log()[at:])
    vm.key('esc')
    print('screenshot:', shot)
finally:
    vm.close()
finish()
