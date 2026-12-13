"""Exercise standalone local-world launchers with synthetic executables only."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

TEMPLATES = Path(__file__).resolve().parents[2] / 'cmake/package_docs'
REQUIRED = {
    'OBERIN_OPENPLAY_LOOPBACK_ONLY': '1',
    'OBERIN_SERVER_TCP_PORT': '44777',
    'OBERIN_CHARACTER_CREATION_BIND_ADDRESS': '127.0.0.1',
    'OBERIN_CHARACTER_CREATION_PORT': '44779',
}


@unittest.skipIf(os.name == 'nt', 'POSIX launcher execution requires sh')
class LocalWorldTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix='oberin local launcher ')
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name).resolve()
        self.home = self.root / 'home with spaces'
        self.package = self.root / 'download with spaces'
        self.package.mkdir()
        self.home.mkdir()
        self.record = self.root / 'observed.json'
        self.env = dict(os.environ, HOME=str(self.home), LOCAL_WORLD_PROBE=str(self.record),
                        OBERIN_RUNTIME_SERVER_ROOT=str(self.root / 'production'),
                        OBERIN_RUNTIME_SERVER_SEED_ROOT=str(self.root / 'other seed'),
                        OBERIN_SERVER_RUNTIME_CONFIG_PATH='production.json',
                        OBERIN_RUNTIME_FORCE_ROLE='client', OBERIN_TEST_COMMAND='test.json',
                        OBERIN_CHARACTER_CREATION_BIND_ADDRESS='0.0.0.0',
                        OBERIN_SERVER_TCP_PORT='54321', OBERIN_OPENPLAY_LOOPBACK_ONLY='0',
                        SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy',
                        LD_LIBRARY_PATH='/development/libraries', OPENPLAY_LIB='/other/modules')
        self.env.pop('XDG_DATA_HOME', None)
        self.probe = (
            '#!' + sys.executable + '\n'
            'import json,os,pathlib,sys\n'
            "pathlib.Path(os.environ['LOCAL_WORLD_PROBE']).write_text(json.dumps(dict("
            "cwd=os.getcwd(), args=sys.argv[1:], env=dict(os.environ))))\n"
            "sys.exit(int(os.environ.get('LOCAL_WORLD_EXIT',0)))\n"
        )

    def setup_package(self, platform):
        if platform == 'mac':
            template = 'Start Local World.command'
            binary = self.package / 'Oberin Server.app/Contents/MacOS/Oberin Server'
            self.world = self.home / 'Library/Application Support/Oberin/Local World'
        else:
            template = 'start-local-world.sh'
            binary = self.package / 'Oberin Server'
            self.world = Path(self.env.get('XDG_DATA_HOME', str(self.home / '.local/share'))) / 'Oberin/Local World'
            launcher = self.package / 'launch-oberin-server.sh'
            launcher.write_text('#!/bin/sh\nexec "./Oberin Server" "$@"\n')
            launcher.chmod(0o755)
        binary.parent.mkdir(parents=True, exist_ok=True)
        binary.write_text(self.probe)
        binary.chmod(0o755)
        self.script = self.package / template
        shutil.copyfile(TEMPLATES / template, self.script)
        self.script.chmod(0o755)
        return binary

    def run_script(self, *args):
        return subprocess.run(['/bin/sh', str(self.script), *args], env=self.env,
                              cwd=self.root, capture_output=True, text=True, timeout=10)

    def test_create_world_and_clear_inherited_overrides(self):
        for platform in ('mac', 'linux'):
            with self.subTest(platform=platform):
                self.setup_package(platform)
                result = self.run_script('--untrusted-argument')
                self.assertEqual(result.returncode, 0, result.stderr)
                info = json.loads(self.record.read_text())
                self.assertEqual(info['cwd'], str(self.package))
                self.assertEqual(info['args'], [])
                actual = {k: v for k, v in info['env'].items() if k.startswith('OBERIN_')}
                self.assertEqual(actual, dict(REQUIRED, OBERIN_RUNTIME_SERVER_ROOT=str(self.world)))
                self.assertEqual((self.world / 'CC Status').read_text(), 'On\n')
                self.assertEqual(self.world.stat().st_mode & 0o777, 0o700)
                self.assertFalse((self.root / 'production').exists())
                for name in ['SDL_VIDEODRIVER', 'SDL_AUDIODRIVER', 'LD_LIBRARY_PATH', 'OPENPLAY_LIB']:
                    self.assertNotIn(name, info['env'])
                if platform == 'linux':
                    self.assertEqual(info['env']['XDG_CONFIG_HOME'], str(self.world / 'config'))

    def test_preserve_existing_world_and_account_creation_setting(self):
        for platform in ('mac', 'linux'):
            with self.subTest(platform=platform):
                self.setup_package(platform)
                self.world.mkdir(parents=True)
                saved = self.world / 'Accounts' / 'Example'
                saved.parent.mkdir()
                saved.write_bytes(b'untouched world data')
                self.assertEqual(self.run_script().returncode, 0)
                self.assertFalse((self.world / 'CC Status').exists())
                marker = self.world / 'CC Status'
                marker.write_bytes(b'Existing setting\r\n')
                self.assertEqual(self.run_script().returncode, 0)
                self.assertEqual(marker.read_bytes(), b'Existing setting\r\n')
                self.assertEqual(saved.read_bytes(), b'untouched world data')

    def test_missing_binary_fails_before_creating_data(self):
        for platform in ('mac', 'linux'):
            with self.subTest(platform=platform):
                binary = self.setup_package(platform)
                binary.unlink()
                self.assertNotEqual(self.run_script().returncode, 0)
                self.assertFalse(self.world.exists())
                self.assertFalse(self.record.exists())

    def test_file_in_place_of_world_fails_without_overwriting(self):
        for platform in ('mac', 'linux'):
            with self.subTest(platform=platform):
                self.setup_package(platform)
                self.world.parent.mkdir(parents=True)
                self.world.write_bytes(b'keep')
                self.assertNotEqual(self.run_script().returncode, 0)
                self.assertEqual(self.world.read_bytes(), b'keep')
                self.assertFalse(self.record.exists())

    def test_xdg_directory_with_spaces_and_application_exit_status(self):
        self.env.update(XDG_DATA_HOME=str(self.root / 'alternate data'), LOCAL_WORLD_EXIT='17')
        self.setup_package('linux')
        self.assertEqual(self.run_script().returncode, 17)
        self.assertEqual(json.loads(self.record.read_text())['env']['OBERIN_RUNTIME_SERVER_ROOT'], str(self.world))
        self.assertTrue((self.world / 'CC Status').exists())

    def test_relative_data_directory_is_rejected(self):
        self.env['XDG_DATA_HOME'] = 'relative'
        self.setup_package('linux')
        self.assertNotEqual(self.run_script().returncode, 0)
        self.assertFalse(self.record.exists())
        self.assertFalse((self.root / 'relative').exists())

    def test_existing_empty_root_keeps_creation_disabled(self):
        self.setup_package('mac')
        self.world.mkdir(parents=True)
        self.assertEqual(self.run_script().returncode, 0)
        self.assertFalse((self.world / 'CC Status').exists())


PROBE_SOURCE = r'''typedef unsigned long DWORD;
typedef void* HANDLE;
extern "C" {
__declspec(dllimport) DWORD __stdcall GetEnvironmentVariableW(const wchar_t*, wchar_t*, DWORD);
__declspec(dllimport) DWORD __stdcall GetCurrentDirectoryW(DWORD, wchar_t*);
__declspec(dllimport) HANDLE __stdcall CreateFileW(const wchar_t*, DWORD, DWORD, void*, DWORD, DWORD, HANDLE);
__declspec(dllimport) int __stdcall WriteFile(HANDLE, const void*, DWORD, DWORD*, void*);
__declspec(dllimport) HANDLE __stdcall GetStdHandle(DWORD);
__declspec(dllimport) int __stdcall CloseHandle(HANDLE);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int);
}
static wchar_t buffer[32768];
static const wchar_t* names[] = {L"OBERIN_RUNTIME_SERVER_ROOT",L"OBERIN_OPENPLAY_LOOPBACK_ONLY",L"OBERIN_SERVER_TCP_PORT",L"OBERIN_CHARACTER_CREATION_BIND_ADDRESS",L"OBERIN_CHARACTER_CREATION_PORT",L"OBERIN_RUNTIME_SERVER_SEED_ROOT",L"OBERIN_TEST_COMMAND",L"OBERIN_SERVER_RUNTIME_CONFIG_PATH",L"OBERIN_RUNTIME_FORCE_ROLE",L"SDL_VIDEODRIVER",L"OPENPLAY_LIB"};
static void output(HANDLE file,const wchar_t* data,DWORD size) { DWORD wrote; WriteFile(file,data,size*2,&wrote,0); }
extern "C" void mainCRTStartup() {
 DWORD written;
 WriteFile(GetStdHandle((DWORD)-11),"Probe stdout\r\n",14,&written,0);
 WriteFile(GetStdHandle((DWORD)-12),"Probe stderr\r\n",14,&written,0);
 GetEnvironmentVariableW(L"LOCAL_WORLD_PROBE",buffer,32768);
 HANDLE file=CreateFileW(buffer,0x40000000,0,0,2,128,0);
 if(file==(HANDLE)-1) ExitProcess(91);
 for(auto name:names) {
  DWORD n=0;while(name[n])++n;output(file,name,n);output(file,L"=",1);
  n=GetEnvironmentVariableW(name,buffer,32768);if(n&&n<32768)output(file,buffer,n);output(file,L"\n",1);
 }
 output(file,L"cwd=",4);DWORD n=GetCurrentDirectoryW(32768,buffer);output(file,buffer,n);output(file,L"\n",1);
 CloseHandle(file);GetEnvironmentVariableW(L"LOCAL_WORLD_EXIT",buffer,32768);
 unsigned int code=0;for(int i=0;buffer[i]>=L'0'&&buffer[i]<=L'9';++i)code=code*10+buffer[i]-L'0';ExitProcess(code);
}
'''


# Set these only for an explicitly isolated Wine test. Default discovery never
# starts Wine or uses a personal prefix.
WINE = os.environ.get('OBERIN_LOCAL_WORLD_TEST_WINE')
PREFIX = os.environ.get('OBERIN_LOCAL_WORLD_TEST_WINEPREFIX')
PROBE = os.environ.get('OBERIN_LOCAL_WORLD_TEST_PROBE')
WINDOWS_TEST = os.name == 'nt' or bool(WINE and PREFIX and PROBE)


@unittest.skipUnless(WINDOWS_TEST, 'Windows or an explicitly isolated Wine test required')
class WindowsWorldTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix='oberin cmd local ')
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name).resolve()
        self.package = self.root / 'download with spaces'
        self.package.mkdir()
        self.script = self.package / 'Start Local World.cmd'
        shutil.copyfile(TEMPLATES / self.script.name, self.script)
        self.appdata = self.root / 'app data'
        self.world = self.appdata / 'Oberin/Local World'
        self.log = self.appdata / 'Oberin/Local World startup.log'
        self.record = self.root / 'observed.txt'
        self.env = dict(os.environ, OBERIN_RUNTIME_SERVER_ROOT='other world',
                        OBERIN_CHARACTER_CREATION_PORT='12345',
                        OBERIN_CHARACTER_CREATION_BIND_ADDRESS='0.0.0.0',
                        OBERIN_OPENPLAY_LOOPBACK_ONLY='0',
                        OBERIN_TEST_COMMAND='test.json',
                        OBERIN_RUNTIME_SERVER_SEED_ROOT='other seed',
                        OBERIN_SERVER_RUNTIME_CONFIG_PATH='production.json',
                        OBERIN_RUNTIME_FORCE_ROLE='client', SDL_VIDEODRIVER='dummy',
                        OPENPLAY_LIB='other modules', LOCAL_WORLD_EXIT='0')
        if os.name != 'nt':
            self.env.update(WINEPREFIX=PREFIX, WINEDEBUG='-all', WINEDLLOVERRIDES='mscoree,mshtml=',
                            MVK_CONFIG_LOG_LEVEL='0')

    def windows_path(self, path):
        return str(path) if os.name == 'nt' else 'Z:' + str(path).replace('/', chr(92))

    def install_probe(self):
        binary = Path(PROBE) if PROBE else None
        if binary is None and os.name == 'nt' and shutil.which('cl'):
            source = self.root / 'probe.cpp'
            binary = self.root / 'probe.exe'
            source.write_text(PROBE_SOURCE)
            compiled = subprocess.run(['cl', '/nologo', '/GS-', '/Zl', '/Fe' + str(binary),
                                       str(source), '/link', '/nodefaultlib', 'kernel32.lib',
                                       '/entry:mainCRTStartup', '/subsystem:console'],
                                      cwd=self.root, capture_output=True, timeout=30)
            self.assertEqual(compiled.returncode, 0, compiled.stdout + compiled.stderr)
        if binary is None or not binary.is_file():
            self.skipTest('A C++ compiler or OBERIN_LOCAL_WORLD_TEST_PROBE is required')
        shutil.copyfile(binary, self.package / 'Oberin Server.exe')
        for name in ('SDL3.dll', 'OpenPlay.dll', 'OpenPlay Modules/TCPIP.dll', 'Oberin World'):
            path = self.package / name
            path.parent.mkdir(exist_ok=True)
            path.touch()

    def run_script(self, *, interactive=False):
        wrapper = self.root / 'run.cmd'
        wrapper.write_text('@echo off\nset "LOCALAPPDATA=' + self.windows_path(self.appdata) +
                           '"\nset "LOCAL_WORLD_PROBE=' + self.windows_path(self.record) +
                           '"\ncall "' + self.windows_path(self.script) +
                           ('"\n' if interactive else '" --no-pause\n'), encoding='utf-8')
        command = ['cmd.exe', '/d', '/c', self.windows_path(wrapper)]
        if os.name != 'nt':
            command.insert(0, WINE)
        return subprocess.run(command, env=self.env, cwd=self.root, capture_output=True,
                              input=b'\r\n' if interactive else b'', timeout=40)

    def test_missing_binary_does_not_create_world(self):
        result = self.run_script()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(b'Oberin Server.exe', result.stdout)
        self.assertIn(b'Extract All', result.stdout)
        self.assertFalse(self.appdata.exists())

    def test_incomplete_extraction_is_reported_before_creating_world(self):
        self.install_probe()
        (self.package / 'OpenPlay Modules/TCPIP.dll').unlink()
        result = self.run_script()
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        self.assertIn(b'TCPIP.dll', result.stdout)
        self.assertFalse(self.appdata.exists())
        self.assertFalse(self.record.exists())

    def test_world_path_is_a_file(self):
        self.install_probe()
        self.world.parent.mkdir(parents=True)
        self.world.write_bytes(b'keep me')
        result = self.run_script()
        self.assertEqual(result.returncode, 1)
        self.assertIn(b'not a directory', result.stdout)
        self.assertEqual(self.world.read_bytes(), b'keep me')
        self.assertFalse(self.record.exists())

    def test_new_world_and_override_reset_with_space_paths(self):
        self.install_probe()
        result = self.run_script()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        values = dict(line.split('=', 1) for line in self.record.read_text(encoding='utf-16le').splitlines())
        for key, value in REQUIRED.items():
            self.assertEqual(values[key], value)
        self.assertEqual(values['OBERIN_RUNTIME_SERVER_ROOT'], self.windows_path(self.world))
        self.assertEqual(values['cwd'], self.windows_path(self.package))
        for key in ['OBERIN_TEST_COMMAND', 'OBERIN_RUNTIME_SERVER_SEED_ROOT',
                    'OBERIN_SERVER_RUNTIME_CONFIG_PATH', 'OBERIN_RUNTIME_FORCE_ROLE',
                    'SDL_VIDEODRIVER', 'OPENPLAY_LIB']:
            self.assertEqual(values[key], '')
        self.assertEqual((self.world / 'CC Status').read_text(), 'On\n')

    def test_existing_world_marker_and_disabled_creation_preserved(self):
        self.install_probe()
        self.world.mkdir(parents=True)
        save = self.world / 'saved-data'
        save.write_bytes(b'unchanged')
        self.assertEqual(self.run_script().returncode, 0)
        marker = self.world / 'CC Status'
        self.assertFalse(marker.exists())
        marker.write_bytes(b'existing marker')
        self.assertEqual(self.run_script().returncode, 0)
        self.assertEqual(marker.read_bytes(), b'existing marker')
        self.assertEqual(save.read_bytes(), b'unchanged')

    def test_failed_launch_exit_status(self):
        self.install_probe()
        self.env['LOCAL_WORLD_EXIT'] = '17'
        result = self.run_script(interactive=True)
        self.assertEqual(result.returncode, 17, result.stdout + result.stderr)
        self.assertIn(b'Exit code: 17', result.stdout)
        self.assertIn(b'Local World startup.log', result.stdout)
        self.assertIn(b'Oberin Error Log', result.stdout)
        self.assertIn(b'Probe stdout', self.log.read_bytes())
        self.assertIn(b'Probe stderr', self.log.read_bytes())
        self.assertIn(b'Exit code: 17', self.log.read_bytes())
        self.assertIn(b'Probe stderr', result.stdout)

    def test_quick_clean_exit_also_exposes_startup_messages(self):
        self.install_probe()
        result = self.run_script()
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn(b'Exit code: 0', result.stdout)
        self.assertIn(b'Probe stdout', result.stdout)


if __name__ == '__main__':
    unittest.main()
