import hashlib
import importlib.util
import io
import json
import os
from pathlib import Path
import subprocess
import tarfile
import tempfile
import unittest
from unittest.mock import patch

SPEC = importlib.util.spec_from_file_location('community_source', Path(__file__).parents[1] / 'ci/community_source.py')
exporter = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(exporter)
PRESERVED_SPEC = importlib.util.spec_from_file_location(
    'preserved_data_export_check', Path(__file__).with_name('test_preserved_data.py'))
preserved = importlib.util.module_from_spec(PRESERVED_SPEC)
PRESERVED_SPEC.loader.exec_module(preserved)


class CommunitySourceTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.workspace = tempfile.TemporaryDirectory(prefix='oberin-export-tests-')
        cls.repo = Path(cls.workspace.name) / 'repository'
        cls.repo.mkdir()
        cls.font = b'verified test font'
        cls.font_hash = hashlib.sha256(cls.font).hexdigest()
        cls.fonts = {name: ("fixture " + name).encode() for name in exporter.FONT_HASHES}
        cls.fonts["Tangerine-Regular.ttf"] = cls.font
        cls.notices = {name: ("fixture notice " + name).encode() for name in exporter.FONT_NOTICE_HASHES}
        subprocess.run(['git', 'init', '-q', cls.repo], check=True)
        cls.git('config', 'user.email', 'test@example.com')
        cls.git('config', 'user.name', 'Source Export Test')
        for name, data in cls.fonts.items():
            cls.write('OberinGame/assets/fonts/' + name, data)
        for name, data in cls.notices.items():
            cls.write('OberinGame/assets/fonts/licenses/' + name, data)
        cls.write(exporter.FONT, b'private font')
        cls.write(exporter.GENEVA, b'private Geneva')
        cls.write('OberinGame/cmake/OberinVersion.cmake', b'set(OBERIN_APP_VERSION "1.2.3")\n')
        cls.write('README.md', b'Committed instructions\n')
        cls.write('legacy/macos9/README.md', b'# Archive history\n')
        cls.write('legacy/macos9/manifest.json', b'{"archives": []}\n')
        cls.write('legacy/macos9/private.zip', b'archive payload')
        cls.write('Documentation/legacy/CLASSIC_MAC_BUILDING.md', b'# Historical guide\n')
        cls.write('OberinGame/assets/test.rsrc', b'\x00original\xffresource')
        cls.write('OberinGame/serversettings/Accounts/Private', b'saved account')
        records = []
        for i in range(1147):
            name = 'OberinGame/serversettings/Oberin Containers/Chest ' + str(i)
            data = ('seed %d\n' % i).encode()
            cls.write(name, data)
            records.append(dict(default_seed_path=name, output_sha256=exporter.sha256(data)))
        cls.write(exporter.SEED_MANIFEST, json.dumps(dict(member_count=1147, included=records)).encode())
        cls.git('add', '.')
        cls.git('commit', '-qm', 'Fixture')
        cls.revision = cls.git('rev-parse', 'HEAD').decode().strip()
        cls.replacement = Path(cls.workspace.name) / 'Tangerine.ttf'
        cls.replacement.write_bytes(cls.font)
        # An export must ignore both dirty tracked files and untracked data.
        cls.write('README.md', b'dirty working copy')
        cls.write('Accounts/Private', b'untracked account')

    @classmethod
    def tearDownClass(cls):
        cls.workspace.cleanup()

    @classmethod
    def git(cls, *args):
        return subprocess.check_output(['git', '-C', str(cls.repo), *args], stderr=subprocess.PIPE)

    @classmethod
    def write(cls, name, content):
        path = cls.repo / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(content)

    def setUp(self):
        self.outputs = tempfile.TemporaryDirectory(prefix='oberin-export-output-')
        self.addCleanup(self.outputs.cleanup)
        self.output = Path(self.outputs.name) / 'source.tar.gz'
        self.pinned = patch.object(exporter, 'TANGERINE_SHA256', self.font_hash)
        self.pinned.start()
        self.addCleanup(self.pinned.stop)
        for attribute, values in (('FONT_HASHES', self.fonts), ('FONT_NOTICE_HASHES', self.notices)):
            p = patch.object(exporter, attribute, {name: hashlib.sha256(data).hexdigest()
                                                 for name, data in values.items()})
            p.start()
            self.addCleanup(p.stop)

    def export(self, **kwargs):
        args = dict(repo=self.repo, revision=self.revision, output=self.output,
                    font_file=self.replacement)
        args.update(kwargs)
        return exporter.export_source(**args)

    def test_deterministic_committed_snapshot_and_manifest(self):
        result = self.export()
        second = Path(self.outputs.name) / 'again.tar.gz'
        self.export(output=second)
        self.assertEqual(self.output.read_bytes(), second.read_bytes())
        self.assertEqual(result['seed_files'], 1147)
        with tarfile.open(self.output) as archive:
            files = {member.name.split('/', 1)[1]: archive.extractfile(member).read()
                     for member in archive}
        self.assertEqual(files['README.md'], b'Committed instructions\n')
        self.assertEqual(files[exporter.FONT], self.font)
        self.assertEqual(files['OberinGame/assets/test.rsrc'], b'\x00original\xffresource')
        self.assertNotIn(exporter.GENEVA, files)
        self.assertNotIn('legacy/macos9/private.zip', files)
        self.assertNotIn('Accounts/Private', files)
        self.assertNotIn('OberinGame/serversettings/Accounts/Private', files)
        self.assertIn('legacy/macos9/manifest.json', files)
        self.assertTrue(files['legacy/macos9/README.md'].startswith(exporter.ARCHIVE_NOTE.encode()))
        manifest = files['SOURCE_FILES.sha256'].decode().splitlines()
        self.assertEqual(len(manifest), len(files) - 1)
        for line in manifest:
            digest, name = line.split('  ', 1)
            self.assertEqual(exporter.sha256(files[name]), digest)
        self.assertEqual(json.loads(files['COMMUNITY_SOURCE.json'])['source_commit'], self.revision)
        with self.assertRaises(ValueError):
            self.export()

    def test_seed_tampering_fails_without_publishing(self):
        name = 'OberinGame/serversettings/Oberin Containers/Chest 0'
        self.write(name, b'changed inventory')
        self.git('add', name)
        self.git('commit', '-qm', 'Changed seed')
        with self.assertRaisesRegex(ValueError, 'seed hash mismatch'):
            self.export(revision='HEAD')
        self.assertFalse(self.output.exists())
        self.write(name, b'seed 0\n')
        self.git('add', name)
        self.git('commit', '-qm', 'Restore seed')

    def test_wrong_font_fails(self):
        with self.assertRaisesRegex(ValueError, 'verified community font'):
            self.export(font_file=None)

    def test_export_rejects_missing_changed_or_unlisted_font_inputs(self):
        fixtures = (
            ('OberinGame/assets/fonts/NotoSansJP-Regular.otf', b'changed font'),
            ('OberinGame/assets/fonts/licenses/NotoSansJP/COPYRIGHT.txt', b'changed attribution'),
            ('OberinGame/assets/fonts/licenses/BlackChancery/NOTICE.txt', None),
            ('OberinGame/assets/fonts/Unreviewed.ttf', b'extra font'),
        )
        for name, replacement in fixtures:
            path = self.repo / name
            previous = path.read_bytes() if path.exists() else None
            try:
                if replacement is None:
                    path.unlink()
                else:
                    self.write(name, replacement)
                self.git('add', '--', name)
                self.git('commit', '-qm', 'Mutate reviewed font inputs')
                with self.subTest(name=name), self.assertRaisesRegex(ValueError, '[Ff]ont'):
                    self.export(revision='HEAD')
                self.assertFalse(self.output.exists())
            finally:
                if previous is None:
                    path.unlink()
                else:
                    self.write(name, previous)
                self.git('add', '--', name)
                self.git('commit', '-qm', 'Restore reviewed font inputs')
        self.assertFalse(self.output.exists())

    def test_existing_community_font_needs_no_private_archive(self):
        self.write(exporter.FONT, self.font)
        self.git('add', exporter.FONT)
        self.git('commit', '-qm', 'Community font')
        self.export(revision='HEAD', font_file=None)
        self.assertTrue(self.output.exists())
        self.write(exporter.FONT, b'private font')
        self.git('add', exporter.FONT)
        self.git('commit', '-qm', 'Restore font')

    def test_font_archive_is_read_without_extracting_paths(self):
        font_archive = Path(self.outputs.name) / 'fonts.tar'
        with tarfile.open(font_archive, 'w') as archive:
            info = tarfile.TarInfo('snapshot/' + exporter.FONT)
            info.size = len(self.font)
            archive.addfile(info, io.BytesIO(self.font))
        self.export(font_file=None, font_archive=font_archive)
        self.assertTrue(self.output.exists())

    def test_symlinks_and_unsafe_names_are_rejected(self):
        for name in ('../outside', '/absolute', 'a/../b', '.git/config', 'bad\nname'):
            with self.assertRaises(ValueError):
                exporter.safe_path(name)
        link = self.repo / 'outside-link'
        try:
            os.symlink('../outside', link)
        except (OSError, NotImplementedError):
            self.skipTest('Symlinks unavailable')
        self.git('add', 'outside-link')
        self.git('commit', '-qm', 'Symlink')
        with self.assertRaisesRegex(ValueError, 'regular files only'):
            self.export(revision='HEAD')
        link.unlink()
        self.git('add', 'outside-link')
        self.git('commit', '-qm', 'Remove symlink')

    def test_preservation_check_requires_an_explicit_export_record(self):
        root = Path(self.outputs.name) / 'preservation'
        archive_root = root / 'legacy/macos9'
        archive_root.mkdir(parents=True)
        (archive_root / 'manifest.json').write_text(json.dumps(dict(archives=[dict(
            output='payload.zip', output_sha256=exporter.sha256(b'archive'))])))
        with patch.object(preserved, 'ROOT', root), patch.object(preserved, 'ARCHIVE', archive_root):
            result = unittest.TestResult()
            preserved.PreservedDataTests('test_classic_mac_archives').run(result)
            self.assertEqual(len(result.errors), 1)
            (root / 'COMMUNITY_SOURCE.json').write_text(json.dumps(dict(
                format=1, omitted=['legacy/macos9 archive payloads'])))
            result = unittest.TestResult()
            preserved.PreservedDataTests('test_classic_mac_archives').run(result)
            self.assertEqual(len(result.skipped), 1)
            (archive_root / 'payload.zip').write_bytes(b'archive')
            result = unittest.TestResult()
            preserved.PreservedDataTests('test_classic_mac_archives').run(result)
            self.assertEqual(len(result.failures), 1)


if __name__ == '__main__':
    unittest.main()
