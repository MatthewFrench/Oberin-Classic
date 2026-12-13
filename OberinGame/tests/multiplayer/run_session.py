#!/usr/bin/env python3
"""Exercise three instrumented game clients against a disposable loopback world."""
import argparse
import json
import os
from pathlib import Path
import secrets
import socket
import subprocess
import sys
import tempfile
import time

GAME = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(GAME / 'tools'))
import create_account

ROLES = {'Macfern': 'Fighter', 'Winoak': 'Ranger', 'Linpine': 'Cleric'}
SERVER = 'server'


def available_port():
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', 0))
        return sock.getsockname()[1]


class Session:
    def __init__(self, args, root):
        self.args = args
        names = list(ROLES)
        self.classes = dict(zip(names[args.rotate:] + names[:args.rotate], ROLES.values()))
        self.root = root
        self.world = root / 'server'
        self.world.mkdir()
        (self.world / 'CC Status').write_text('On\n')
        self.started = time.monotonic()
        self.game_port = available_port()
        self.http_port = available_port()
        while self.http_port == self.game_port:
            self.http_port = available_port()
        self.cmd = {}
        self.processes = {}
        self.readers = {}
        self.events = []
        self.states = {}
        self.seq = 0
        self.passwords = {name: secrets.token_hex(8) for name in ROLES}
        self.container_dir = '/tmp/' + root.name

    def start(self, name):
        server = name == SERVER
        docker = name == 'Linpine' and self.args.linux_container
        wine = name == 'Winoak' and self.args.windows_client
        root = self.root / name
        root.mkdir(exist_ok=True)
        command = root / 'action.json'
        self.cmd[name] = command
        host = 'host.docker.internal' if docker else '127.0.0.1'
        exe = self.args.server if server else self.args.client
        env = {k: v for k, v in os.environ.items() if not k.startswith('OBERIN_')}
        env.update(OBERIN_CHARACTER_CREATION_BIND_ADDRESS='127.0.0.1',
                   OBERIN_CHARACTER_CREATION_PORT=str(self.http_port),
                   OBERIN_SERVER_TCP_PORT=str(self.game_port),
                   OBERIN_OPENPLAY_LOOPBACK_ONLY='1', OBERIN_STRICT_RESOURCE_CHECKS='1',
                   SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy', SDL_RENDER_DRIVER='software',
                   XDG_CONFIG_HOME=str(root / 'config'), OBERIN_TEST_COMMAND=str(command))
        env['OBERIN_RUNTIME_SERVER_ROOT' if server else 'OBERIN_RUNTIME_CLIENT_ROOT'] = str(root)
        if sys.platform.startswith('linux') and not docker:
            build = exe.parents[2]
            module = build / 'external/OpenPlay_Release/src/OpenPlay_Release-build'
            env['OPENPLAY_LIB'] = str(module)
            env['LD_LIBRARY_PATH'] = os.pathsep.join(filter(None, (
                str(build / 'sdl3_release/lib'), str(module), env.get('LD_LIBRARY_PATH'))))
        cmd = [str(exe)]
        if wine:
            exe = self.args.windows_client
            env.update(WINEPREFIX=str(self.args.wine_prefix), WINEDEBUG='-all',
                       WINEDLLOVERRIDES='mscoree,mshtml=', MVK_CONFIG_LOG_LEVEL='0',
                       OBERIN_TEST_COMMAND='Z:' + str(command).replace('/', '\\'),
                       OBERIN_RUNTIME_CLIENT_ROOT='Z:' + str(root).replace('/', '\\'))
            cmd = ['wine', exe.name]
        if docker:
            work = self.container_dir
            cmd = ['docker', 'exec', '-e', 'OBERIN_TEST_COMMAND='+work+'/action.json',
                   '-e', 'OBERIN_RUNTIME_CLIENT_ROOT='+work, '-e', 'XDG_CONFIG_HOME='+work+'/config',
                   '-e', 'SDL_VIDEODRIVER=dummy', docker, 'sh', '-ec',
                   'mkdir -p "$1"; echo $$ > "$1/client.pid"; shift; exec "$@"',
                   'sh', work, self.args.linux_launcher]
        if not server:
            cmd.extend(['--autologin-name', name, '--autologin-password', self.passwords[name],
                        '--autologin-server', f'{host}:{self.game_port}', '--autoconnect'])
        log = root / 'game.log'
        with log.open('wb') as output:
            self.processes[name] = subprocess.Popen(cmd, cwd=exe.parent, env=env,
                                                    stdout=output, stderr=subprocess.STDOUT)
        self.readers[name] = log.open('rb')

    def poll(self):
        for name, proc in self.processes.items():
            log = self.readers[name]
            while True:
                offset = log.tell()
                line = log.readline()
                if not line.endswith(b'\n'):
                    log.seek(offset)
                    break
                if line.startswith(b'OBERIN_TEST '):
                    data = json.loads(line[12:])
                    self.states[name] = data
                    self.events.append({'time': round(time.monotonic()-self.started, 3),
                                        'source': name, 'state': data})
            if proc.poll() is not None:
                raise RuntimeError(f'{name} exited with status {proc.returncode}')

    def wait(self, check, label, timeout=15):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            self.poll()
            if check():
                return
            time.sleep(0.08)
        raise TimeoutError(label)

    @property
    def players(self):
        return self.states.get(SERVER, {}).get('players', {})

    def issue(self, name, op, **kw):
        self.seq += 1
        body = dict(seq=self.seq, op=op, **kw)
        path = self.cmd[name]
        tmp = path.with_suffix('.tmp')
        tmp.write_text(json.dumps(body)+'\n')
        tmp.replace(path)
        if name == 'Linpine' and self.args.linux_container:
            subprocess.run(['docker', 'exec', '-i', self.args.linux_container, 'sh', '-ec',
                            'cat > "$1/incoming"; mv "$1/incoming" "$1/action.json"',
                            'sh', self.container_dir], input=path.read_bytes(), check=True, timeout=10)
        self.events.append({'time': round(time.monotonic()-self.started, 3), 'actor': name, **body})

    def send(self, name, op, **kw):
        self.issue(name, op, **kw)
        self.wait(lambda: self.states.get(name, {}).get('seq') == self.seq, f'{name} did not accept {op}')
        if not self.states[name]['accepted']:
            raise RuntimeError(f'{name} rejected test action {op}')

    def boot(self, prepare_world=None):
        self.start(SERVER)
        self.wait(lambda: SERVER in self.states, 'server not ready (check OBERIN_MULTIPLAYER_TEST)', 45)
        endpoint = create_account.parse_endpoint(f'http://127.0.0.1:{self.http_port}')
        for name, job in self.classes.items():
            payload = create_account.build_payload(name, 'Female' if job == 'Cleric' else 'Male',
                                                   self.passwords[name], name+'@example.com', job)
            create_account.request(endpoint, 'PUT', '/create', payload)
        if prepare_world is not None:
            prepare_world(self.world)
        for name in ROLES:
            self.start(name)
        self.wait(lambda: set(self.players) == set(ROLES) and all(
            self.states.get(n, {}).get('world_ready') and self.states[n].get('items',{}).get('256') == 20
            for n in ROLES), 'waiting for all three player inventories', 60)
        print('Three clients authenticated', flush=True)

    def cleanup_container(self):
        # docker exec is a local proxy. Verify the actual process rather than
        # assuming that stopping the proxy also stopped the client.
        script = """
            case "$1" in /tmp/oberin-multiplayer-*) ;; *) exit 2 ;; esac
            test -d "$1" || exit 0
            if test -f "$1/client.pid"; then
                pid=$(cat "$1/client.pid")
                if test -r "/proc/$pid/environ" &&
                   grep -Fq "OBERIN_TEST_COMMAND=$1/action.json" "/proc/$pid/environ"; then
                    kill -TERM "$pid" || true
                    sleep 2
                    if test -r "/proc/$pid/environ" &&
                       grep -Fq "OBERIN_TEST_COMMAND=$1/action.json" "/proc/$pid/environ"; then
                        kill -KILL "$pid"
                    fi
                fi
            fi
            rm -rf -- "$1"
        """
        subprocess.run(['docker', 'exec', self.args.linux_container, 'sh', '-ec', script,
                        'sh', self.container_dir], check=True, timeout=12)

    def close(self):
        errors = []
        for name in reversed(self.processes):
            proc = self.processes[name]
            try:
                require(proc.poll() is None, f'{name} exited before shutdown')
                if name == SERVER:
                    proc.terminate()
                else:
                    self.issue(name, 'quit')
                status = proc.wait(timeout=20)
                require(status == 0, f'{name} exited with status {status}')
            except Exception as exc:
                errors.append(f'{name} shutdown failed ({type(exc).__name__})')
                if proc.poll() is None:
                    proc.kill()
                    proc.wait()
            finally:
                self.readers[name].close()
                if name == 'Linpine' and self.args.linux_container:
                    try:
                        self.cleanup_container()
                    except Exception as exc:
                        errors.append(f'container cleanup failed ({type(exc).__name__})')
        if errors:
            raise RuntimeError('; '.join(errors))


def arguments():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build-dir', type=Path, default=GAME / 'build/multiplayer')
    parser.add_argument('--server', type=Path)
    parser.add_argument('--client', type=Path)
    parser.add_argument('--windows-client', type=Path)
    parser.add_argument('--wine-prefix', type=Path)
    parser.add_argument('--linux-container')
    parser.add_argument('--linux-launcher', default='/run-client.sh')
    parser.add_argument('--report', type=Path)
    parser.add_argument('--rotate', type=int, choices=(0, 1, 2), default=0,
                        help='cycle the Fighter, Ranger and Cleric assignments')
    args = parser.parse_args()
    for role in ('client', 'server'):
        if getattr(args, role):
            continue
        name = 'Oberin ' + role.title()
        directory = args.build_dir / role / 'release'
        if sys.platform == 'darwin':
            directory = directory / (name + '.app') / 'Contents/MacOS'
        elif sys.platform == 'win32':
            name += '.exe'
        setattr(args, role, directory / name)
    for key in ['client', 'server', 'windows_client', 'wine_prefix']:
        if getattr(args, key):
            value = getattr(args, key).resolve()
            if not value.exists():
                parser.error(f'Missing {value}. Build the test applications first.')
            setattr(args, key, value)
    if args.windows_client and not args.wine_prefix:
        parser.error('use a dedicated --wine-prefix with --windows-client')
    return args


def require(condition, reason):
    if not condition:
        raise RuntimeError(reason)


def visible(session, viewer, entity):
    return next((v for v in session.states[viewer]['visible'] if v['id'] == entity), None)


def check_chat(session, results):
    # New characters are stealthed until they act. Give each a chance to appear
    # and wait for the clients to resolve the names before scoring chat.
    time.sleep(1)
    for name in ROLES:
        session.send(name, 'say', text=f'Ready {name}')
        time.sleep(0.8)
    session.wait(lambda: all(
        (visible(session, viewer, player['id']) or {}).get('name') == name
        for viewer in ROLES for name, player in session.players.items()),
        'all three players must appear by name')
    results['chat'] = {}
    for sender in ROLES:
        message = {'id': session.players[sender]['id'], 'text': 'Greetings from ' + sender}
        session.send(sender, 'say', text=message['text'])
        session.wait(lambda: all(message in session.states[n]['speech'] for n in ROLES),
                     f'chat delivery from {sender}', 8)
        results['chat'][sender] = list(ROLES)
        time.sleep(0.8)
    print('Chat delivered to all three clients with matching sender IDs', flush=True)


def check_trade(session, results):
    # Player trades in Classic are immediate Give actions. Verify both legs
    # separately, including the uninvolved player's inventory at each step.
    bread, amber, coal = '256', '297', '301'
    expected = {n: {k: session.players[n]['items'][k] for k in (bread, amber, coal)} for n in ROLES}
    results['transfers'] = []
    for sender, recipient, item, count in [
            ('Macfern', 'Winoak', bread, 2), ('Winoak', 'Macfern', amber, 1),
            ('Winoak', 'Linpine', coal, 2), ('Linpine', 'Winoak', bread, 1),
            ('Linpine', 'Macfern', amber, 2), ('Macfern', 'Linpine', coal, 1)]:
        session.send(sender, 'give', id=session.players[recipient]['id'], item=int(item), count=count)
        expected[sender][item] -= count
        expected[recipient][item] += count
        session.wait(lambda: all(
            session.states[n]['items'].get(k) == session.players[n]['items'].get(k) == value
            for n in ROLES for k, value in expected[n].items()),
            f'inventory mismatch after {sender} gave {recipient} item {item}')
        results['transfers'].append(dict(sender=sender, recipient=recipient, item=int(item), count=count,
                                         balances={n: expected[n][item] for n in ROLES}))
        time.sleep(0.65)
    results['inventory'] = expected
    print('Six transfers verified on the server and all clients', flush=True)


def check_encounter(session, results):
    fighter, ranger, cleric = session.classes
    for name in (fighter, ranger):
        session.send(name, 'equip')
    session.wait(lambda: all(session.players[n]['right'] for n in (fighter, ranger)), 'equipment sync')
    time.sleep(0.8)
    session.send(SERVER, 'spawn')
    mob = session.states[SERVER]['mob']
    mid = mob['id']
    session.wait(lambda: all((visible(session, n, mid) or {}).get('kind') == mob['kind'] for n in ROLES),
                 'shared creature did not appear on every client')
    print(f'All clients see grey wolf {mid} with {mob["hp"]} HP', flush=True)
    session.send(fighter, 'attack', id=mid)
    session.wait(lambda: session.players[fighter]['target'] == mid, 'first attack did not reach server')
    # Let the first attacker draw a real hit before the group joins.
    session.wait(lambda: any(session.players[n]['hp'] < session.players[n]['max']
                             for n in (fighter, ranger)), 'no injury from encounter', 40)
    victim = min((fighter, ranger), key=lambda n: session.players[n]['hp']-session.players[n]['max'])
    session.wait(lambda: session.states[victim]['hp'] < session.states[victim]['max'], 'injury not replicated')
    for attempt in range(5):
        before = session.players[victim]['hp']
        mana = session.players[cleric]['mp']
        herbs = session.players[cleric]['items'].get('294', 0)
        session.send(cleric, 'heal', id=session.players[victim]['id'])
        try:
            session.wait(lambda: session.players[victim]['hp'] > before + 1
                         and session.states[victim]['hp'] > before + 1
                         and session.players[cleric]['mp'] < mana
                         and session.players[cleric]['items'].get('294', 0) == herbs - 1
                         and session.states[cleric]['items'].get('294', 0) == herbs - 1,
                         'heal result and costs', 3)
            results['healing'] = dict(caster=cleric, recipient=victim, hp_before=before,
                hp_after=session.players[victim]['hp'], mana_before=mana, mana_after=session.players[cleric]['mp'],
                ginseng_before=herbs, ginseng_after=herbs-1, attempts=attempt+1)
            break
        except TimeoutError:
            if attempt == 4:
                raise
    print('Healing verified', results['healing'], flush=True)
    time.sleep(0.65)
    for name in (ranger, cleric):
        session.send(name, 'attack', id=mid)
    session.wait(lambda: all(session.players[n]['target'] == mid for n in ROLES),
                 'all three players must target the same encounter', 5)
    session.wait(lambda: session.states[SERVER]['mob']['kind'] == 0, 'encounter did not finish', 100)
    session.wait(lambda: all(visible(session, n, mid) is None for n in ROLES),
                 'defeated creature remained visible')
    hp = [event['state']['mob']['hp'] for event in session.events if event.get('source') == SERVER
          and event['state'].get('mob',{}).get('kind') == mob['kind']]
    require(min(hp) < mob['hp'], 'no player damage on the server')
    bars = {}
    for name in ROLES:
        bars[name] = [v['health'] for event in session.events if event.get('source') == name
                      for v in event['state'].get('visible',[]) if v['id'] == mid]
        require(min(bars[name]) < max(bars[name]), f'no replicated damage for {name}')
    require(all(not session.players[n]['dead'] for n in ROLES), 'a player died')
    results['encounter'] = dict(id=mid, kind='Grey Wolf', start_hp=mob['hp'], lowest_hp=min(hp),
                                health_bars=bars, shared_targets=list(ROLES), removed_on=list(ROLES))
    print('Damage and creature removal confirmed on all three clients', flush=True)


def check_saved(session, results):
    for name, counts in results['inventory'].items():
        saved = json.loads((session.world / 'Accounts' / name).read_bytes())
        for item, value in counts.items():
            actual = sum(slot['count'] for slot in saved['inventory'] if slot['itemId'] == int(item))
            require(actual == value, f'{name} saved {actual} of {item}, expected {value}')
    results['saved'] = list(ROLES)
    print('Exchanged inventory persisted after logout', flush=True)


def main():
    args = arguments()
    with tempfile.TemporaryDirectory(prefix='oberin-multiplayer-') as root:
        session = Session(args, Path(root).resolve())
        results = {'passed': False, 'classes': session.classes, 'clients': {
            'Macfern': 'native', 'Winoak': 'Wine' if args.windows_client else 'native',
            'Linpine': 'Docker' if args.linux_container else 'native'}}
        try:
            try:
                session.boot()
                check_chat(session, results)
                check_trade(session, results)
                check_encounter(session, results)
            finally:
                session.close()
            check_saved(session, results)
            results['passed'] = True
        except Exception as exc:
            results['error'] = type(exc).__name__
            if isinstance(exc, (RuntimeError, TimeoutError)):
                results['detail'] = str(exc)
            raise
        finally:
            if args.report:
                args.report.write_text(json.dumps(dict(results, events=session.events), indent=2)+'\n',
                                       encoding='utf-8')


if __name__ == '__main__':
    main()
