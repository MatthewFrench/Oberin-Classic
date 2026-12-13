"""Release API state-machine tests. No network access or GitHub mutations."""
import hashlib
import importlib.util
import json
from pathlib import Path
import tempfile
import types
import unittest
from unittest.mock import patch

SPEC = importlib.util.spec_from_file_location('github_release', Path(__file__).parents[1] / 'ci/github_release.py')
release = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(release)
SHA = 'a' * 40


class GitHub:
    def __init__(self):
        self.release = None
        self.assets = []
        self.calls = []
        self.blobs = {}
        self.omit_digest = False
        self.fail_upload = False
        self.before_patch = None
        self.after_upload = None
        self.api_fail = False
        self.list_reads = 0
        self.hidden_reads = 0

    def draft(self, target=SHA):
        self.release = dict(id=42, draft=True, tag_name='v1.2.3', target_commitish=target,
                            html_url='https://github.com/owner/repo/releases/tag/v1.2.3')
        return self.release

    def asset(self, path, name=None):
        data = path.read_bytes()
        asset = dict(id=len(self.assets) + 1, name=name or path.name, state='uploaded', size=len(data))
        if not self.omit_digest:
            asset['digest'] = 'sha256:' + hashlib.sha256(data).hexdigest()
        self.assets.append(asset)
        self.blobs[asset['id']] = data
        return asset

    def run(self, args, **kwargs):
        self.calls.append((args, kwargs))
        data = b''
        code = 0
        if args[1] == 'api':
            if self.api_fail:
                return types.SimpleNamespace(returncode=1, stdout=b'', stderr=b'HTTP 403')
            endpoint = args[2]
            if '/releases/assets/' in endpoint:
                data = self.blobs[int(endpoint.rsplit('/', 1)[1])]
                kwargs['stdout'].write(data)
                return types.SimpleNamespace(returncode=0, stdout=None, stderr=b'')
            if endpoint.endswith('/releases?per_page=100'):
                obj = [[], [self.release] if self.release else []]
                if self.release and self.hidden_reads:
                    self.hidden_reads -= 1
                    obj = [[]]
            elif endpoint.endswith('/assets?per_page=100'):
                self.list_reads += 1
                if self.before_patch and self.list_reads == 2:
                    self.before_patch(self)
                obj = [self.assets[:1], self.assets[1:]]
            elif '--method' in args:
                update = json.loads(kwargs['input'])
                if self.release['draft'] and 'tag_name' not in update:
                    self.release['tag_name'] = 'untagged-0000'
                self.release.update(update)
                obj = self.release
            else:
                obj = self.release
            data = json.dumps(obj).encode()
        elif args[1:3] == ['release', 'create']:
            self.draft(args[args.index('--target') + 1])
        elif args[1:3] == ['release', 'upload']:
            if self.fail_upload:
                code = 1
            else:
                self.asset(Path(args[4]))
                if self.after_upload:
                    self.after_upload(self)
        else:
            raise AssertionError(args)
        return types.SimpleNamespace(returncode=code, stdout=data, stderr=b'')

    def patches(self):
        return [kwargs['input'] for args, kwargs in self.calls if '--method' in args]

    def uploads(self):
        return [args for args, _ in self.calls if args[1:3] == ['release', 'upload']]


class DraftTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.file = self.root / 'Oberin Client.zip'
        self.file.write_bytes(b'client executable and resources')
        self.notes = self.root / 'notes.md'
        self.notes.write_text('Native builds.\n\nUse the full folder.\n')
        self.api = GitHub()
        self.mock = patch.object(release.subprocess, 'run', self.api.run)
        self.mock.start()
        self.addCleanup(self.mock.stop)

    def sync(self, **options):
        args = dict(repo='owner/repo', tag='v1.2.3', target=SHA, title='Oberin 1.2.3',
                    notes_path=self.notes, assets=[self.file])
        args.update(options)
        return release.sync_draft(**args)

    def test_create_verified_draft_without_creating_tag(self):
        url = self.sync()
        self.assertEqual(url, self.api.release['html_url'])
        self.assertTrue(self.api.release['draft'])
        self.assertEqual(self.api.release['target_commitish'], SHA)
        self.assertEqual(self.api.release['body'], self.notes.read_text())
        self.assertEqual(1, len(self.api.uploads()))
        creation = next(a for a, _ in self.api.calls if a[1:3] == ['release', 'create'])
        self.assertIn('--draft', creation)
        self.assertIn('--target', creation)
        self.assertNotIn('--verify-tag', creation)
        self.assertFalse(any('git' in a for a, _ in self.api.calls))

    def test_draft_creation_waits_for_visibility_and_preserves_tag_on_edit(self):
        self.api.hidden_reads = 2
        with patch.object(release.time, 'sleep') as sleep:
            self.sync()
        self.assertEqual(sleep.call_count, 2)
        self.assertEqual(self.api.release['tag_name'], 'v1.2.3')
        self.assertEqual(1, sum(a[1:3] == ['release', 'create'] for a, _ in self.api.calls))
        self.assertTrue(self.api.release['draft'])

    def test_unconfirmed_draft_never_repeats_creation_or_uploads(self):
        self.api.hidden_reads = 99
        with patch.object(release.time, 'sleep'), self.assertRaisesRegex(ValueError, 'not confirmed'):
            self.sync()
        self.assertFalse(self.api.uploads())
        self.assertEqual(1, sum(a[1:3] == ['release', 'create'] for a, _ in self.api.calls))

    def test_resume_valid_partial_upload_without_overwriting(self):
        self.api.draft()
        self.api.asset(self.file)
        other = self.root / 'SHA256SUMS.txt'
        other.write_text('example\n')
        self.sync(assets=[self.file, other])
        self.assertEqual(1, len(self.api.uploads()))
        self.assertEqual(str(other), self.api.uploads()[0][4])
        self.assertFalse(any('--clobber' in a for a, _ in self.api.calls))

    def test_live_tag_failure_after_upload_leaves_unpublished_draft(self):
        def changed_tag():
            self.assertEqual(1, len(self.api.uploads()))
            raise ValueError('tag moved')

        with self.assertRaisesRegex(ValueError, 'tag moved'):
            self.sync(publish=True, before_publish=changed_tag)
        self.assertTrue(self.api.release['draft'])

    def test_publish_only_after_verification_and_keep_prerelease_off_latest(self):
        self.sync(publish=True, prerelease=True)
        self.assertFalse(self.api.release['draft'])
        self.assertTrue(self.api.release['prerelease'])
        self.assertEqual('false', self.api.release['make_latest'])
        patch_index = next(i for i, (a, _) in enumerate(self.api.calls) if '--method' in a)
        self.assertIn('/assets?', self.api.calls[patch_index - 1][0][2])
        self.assertGreaterEqual(self.api.list_reads, 3)

    def test_stable_publication_can_be_latest(self):
        self.sync(publish=True)
        self.assertEqual('true', self.api.release['make_latest'])
        self.assertFalse(self.api.release['draft'])

    def test_reject_published_or_wrong_target_before_mutating(self):
        for mode in ['published', 'wrong', 'branch']:
            with self.subTest(mode=mode):
                self.api = GitHub()
                self.mock.stop()
                self.mock = patch.object(release.subprocess, 'run', self.api.run)
                self.mock.start()
                self.addCleanup(self.mock.stop)
                self.api.draft('main' if mode == 'branch' else 'b' * 40 if mode == 'wrong' else SHA)
                if mode == 'published':
                    self.api.release['draft'] = False
                with self.assertRaises(ValueError):
                    self.sync(publish=True)
                self.assertFalse(self.api.patches())
                self.assertFalse(self.api.uploads())

    def test_stale_extra_assets_fail_before_mutating(self):
        self.api.draft()
        self.api.asset(self.file, 'old-unreviewed.zip')
        with self.assertRaisesRegex(ValueError, 'Unexpected assets'):
            self.sync(publish=True)
        self.assertFalse(self.api.uploads())
        self.assertFalse(self.api.patches())

    def test_remote_size_or_digest_mismatch_is_not_overwritten(self):
        self.api.draft()
        asset = self.api.asset(self.file)
        for field, bad in [('size', 1000), ('digest', 'sha256:' + '0' * 64), ('state', 'starter')]:
            old = asset[field]
            asset[field] = bad
            with self.subTest(field=field), self.assertRaises(ValueError):
                self.sync(publish=True)
            asset[field] = old
        self.assertFalse(self.api.uploads())
        self.assertFalse(self.api.patches())

    def test_missing_digest_downloads_and_hashes_bytes(self):
        self.api.omit_digest = True
        self.sync(publish=True)
        downloads = [a for a, _ in self.api.calls if 'Accept: application/octet-stream' in a]
        self.assertEqual(2, len(downloads))
        self.assertTrue(all('/releases/assets/' in a[2] for a in downloads))

    def test_download_hash_mismatch_blocks_publication(self):
        self.api.draft()
        self.api.omit_digest = True
        asset = self.api.asset(self.file)
        self.api.blobs[asset['id']] = b'X' * len(self.file.read_bytes())
        with self.assertRaisesRegex(ValueError, 'hash mismatch'):
            self.sync(publish=True)
        self.assertFalse(self.api.patches())

    def test_upload_or_api_failure_leaves_draft_unpublished(self):
        self.api.fail_upload = True
        with self.assertRaises(RuntimeError):
            self.sync(publish=True)
        self.assertTrue(self.api.release['draft'])
        self.assertFalse(self.api.patches())
        self.api.api_fail = True
        with self.assertRaises(RuntimeError):
            self.sync(publish=True)
        self.assertFalse(self.api.patches())

    def test_extra_asset_appearing_during_upload_blocks_publication(self):
        self.api.before_patch = lambda api: api.asset(self.file, 'extra.zip')
        with self.assertRaisesRegex(ValueError, 'Unexpected assets'):
            self.sync(publish=True)
        self.assertFalse(self.api.patches())

    def test_target_changed_during_upload_blocks_publication(self):
        self.api.after_upload = lambda api: api.release.update(target_commitish='b' * 40)
        with self.assertRaisesRegex(ValueError, 'target commit'):
            self.sync(publish=True)
        self.assertFalse(self.api.patches())

    def test_uploaded_corruption_blocks_publication(self):
        self.api.after_upload = lambda api: api.assets[-1].update(digest='sha256:' + '0' * 64)
        with self.assertRaisesRegex(ValueError, 'hash mismatch'):
            self.sync(publish=True)
        self.assertFalse(self.api.patches())

    def test_missing_uploaded_asset_blocks_publication(self):
        self.api.before_patch = lambda api: api.assets.clear()
        with self.assertRaisesRegex(ValueError, 'incomplete'):
            self.sync(publish=True)
        self.assertFalse(self.api.patches())

    def test_local_mutation_during_upload_blocks_next_upload(self):
        other = self.root / 'SHA256SUMS.txt'
        other.write_text('original')
        self.api.after_upload = lambda api: other.write_text('changed')
        with self.assertRaisesRegex(ValueError, 'Local asset changed'):
            self.sync(assets=[self.file, other], publish=True)
        self.assertEqual(1, len(self.api.uploads()))
        self.assertFalse(self.api.patches())

    def test_duplicate_names_and_invalid_input_do_not_call_github(self):
        for kwargs in [dict(assets=[self.file, self.file]), dict(assets=[]), dict(target='main'),
                       dict(repo='owner/repo/extra'), dict(tag='--help')]:
            with self.subTest(kwargs=kwargs), self.assertRaises(ValueError):
                self.sync(**kwargs)
        self.assertFalse(self.api.calls)


if __name__ == '__main__':
    unittest.main()
