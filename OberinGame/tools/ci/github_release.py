"""Synchronize verified assets to a GitHub draft, with optional publication."""
import hashlib
import json
from pathlib import Path
import re
import subprocess
import tempfile
import time


CHUNK = 1024 * 1024


def _gh(*args, payload=None, output=None):
    result = subprocess.run(
        ['gh', *map(str, args)],
        input=json.dumps(payload).encode() if payload is not None else None,
        stdout=output if output is not None else subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    if result.returncode:
        raise RuntimeError('GitHub release operation failed; the draft was not published by this step')
    return result.stdout


def _api(endpoint, *, payload=None, pages=False):
    args = ['api', endpoint]
    if pages:
        args += ['--paginate', '--slurp']
    if payload is not None:
        args += ['--method', 'PATCH', '--input', '-']
    try:
        value = json.loads(_gh(*args, payload=payload))
    except (ValueError, TypeError) as error:
        raise ValueError('Invalid GitHub API response') from error
    if pages:
        if not isinstance(value, list) or any(not isinstance(page, list) for page in value):
            raise ValueError('Invalid paginated GitHub API response')
        return [item for page in value for item in page]
    if not isinstance(value, dict):
        raise ValueError('Expected a GitHub release object')
    return value


def _hash(stream):
    digest = hashlib.sha256()
    for block in iter(lambda: stream.read(CHUNK), b''):
        digest.update(block)
    return digest.hexdigest()


def _local(path):
    if path.is_symlink() or not path.is_file():
        raise ValueError('Expected a regular release asset: ' + path.name)
    with path.open('rb') as stream:
        digest = _hash(stream)
    return path.stat().st_size, digest


def _check_release(release, tag, target, draft, release_id=None):
    if release.get('draft') is not draft:
        raise ValueError('Refusing to modify a published release' if draft else 'Publication was not confirmed')
    if release.get('tag_name') != tag or release.get('target_commitish') != target:
        raise ValueError('Release tag or target commit differs from this candidate')
    if type(release.get('id')) is not int or release['id'] <= 0:
        raise ValueError('Missing GitHub release ID')
    if release_id is not None and release['id'] != release_id:
        raise ValueError('The GitHub release identity changed')
    url = release.get('html_url', '')
    if not isinstance(url, str) or not url.startswith('https://github.com/'):
        raise ValueError('Missing GitHub release URL')


def _remote_assets(endpoint, expected, *, complete):
    assets = _api(endpoint + '/assets?per_page=100', pages=True)
    names = [asset.get('name') for asset in assets]
    if any(not isinstance(name, str) for name in names) or len(set(names)) != len(names):
        raise ValueError('Invalid or duplicate remote asset names')
    extras = set(names) - set(expected)
    if extras:
        raise ValueError('Unexpected assets already exist in the draft: ' + ', '.join(sorted(extras)))
    if complete and set(names) != set(expected):
        raise ValueError('The uploaded release asset set is incomplete')
    for asset in assets:
        size, digest = expected[asset['name']][1]
        if asset.get('state') != 'uploaded' or asset.get('size') != size:
            raise ValueError('Remote asset state or size mismatch: ' + asset['name'])
        remote_digest = asset.get('digest')
        if not remote_digest:
            asset_id = asset.get('id')
            if type(asset_id) is not int or asset_id <= 0:
                raise ValueError('Missing GitHub asset ID')
            repo_endpoint = endpoint.rsplit('/releases/', 1)[0]
            with tempfile.TemporaryFile() as data:
                _gh('api', repo_endpoint + '/releases/assets/' + str(asset_id),
                    '-H', 'Accept: application/octet-stream', output=data)
                if data.tell() != size:
                    raise ValueError('Downloaded asset size mismatch: ' + asset['name'])
                data.seek(0)
                remote_digest = 'sha256:' + _hash(data)
        if remote_digest != 'sha256:' + digest:
            raise ValueError('Remote asset hash mismatch: ' + asset['name'])
    return set(names)


def sync_draft(*, repo, tag, target, title, notes_path, assets, publish=False, prerelease=False,
               before_publish=None):
    """Create or resume a draft. The caller verifies any existing Git tag first.

    Existing files must already match. Unexpected files and conflicting uploads
    require explicit cleanup by the maintainer. Published assets are immutable
    here. No tag is created until GitHub publishes a draft without one.
    """
    if not re.fullmatch(r'[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+', repo):
        raise ValueError('Expected owner/repository')
    if not tag or tag.startswith('-') or any(ord(c) < 33 or ord(c) == 127 for c in tag):
        raise ValueError('Invalid release tag')
    if not re.fullmatch(r'[0-9a-f]{40}|[0-9a-f]{64}', target):
        raise ValueError('Expected the full target commit SHA')
    notes_path = Path(notes_path).resolve()
    notes = notes_path.read_text(encoding='utf-8')
    expected = {}
    for value in assets:
        path = Path(value).absolute()
        if path.name in expected or '#' in str(path) or any(ord(c) < 32 for c in path.name):
            raise ValueError('Duplicate or unsupported asset name: ' + path.name)
        expected[path.name] = (path, _local(path))
    if not expected:
        raise ValueError('At least one release asset is required')
    releases = _api('repos/' + repo + '/releases?per_page=100', pages=True)
    matches = [release for release in releases if release.get('tag_name') == tag]
    if len(matches) > 1:
        raise ValueError('More than one release has this tag')
    if not matches:
        _gh('release', 'create', tag, '--repo', repo, '--draft', '--target', target,
            '--title', title, '--notes-file', notes_path,
            *(['--prerelease'] if prerelease else []))
        # A newly created draft may not appear in the first list response.
        # Retry only the read. Never issue a second create on a miss.
        for delay in (0, 1, 2, 4, 8):
            if delay:
                time.sleep(delay)
            releases = _api('repos/' + repo + '/releases?per_page=100', pages=True)
            matches = [release for release in releases if release.get('tag_name') == tag]
            if matches:
                break
        if len(matches) != 1:
            raise ValueError('Draft creation was not confirmed')
    release = matches[0]
    _check_release(release, tag, target, True)
    endpoint = 'repos/' + repo + '/releases/' + str(release['id'])
    found = _remote_assets(endpoint, expected, complete=False)
    for name, (path, original) in expected.items():
        if _local(path) != original:
            raise ValueError('Local asset changed during upload: ' + name)
        if name not in found:
            _check_release(_api(endpoint), tag, target, True, release['id'])
            _gh('release', 'upload', tag, path, '--repo', repo)
    # Re-read state and all remote digests immediately before the final PATCH.
    current = _api(endpoint)
    _check_release(current, tag, target, True, release['id'])
    _remote_assets(endpoint, expected, complete=True)
    if publish and before_publish is not None:
        before_publish()
    # GitHub can substitute an untagged-* identifier when editing a draft
    # without explicitly retaining the proposed tag name.
    result = _api(endpoint, payload=dict(tag_name=tag, name=title, body=notes, target_commitish=target,
                                        draft=not publish, prerelease=prerelease,
                                        make_latest='true' if publish and not prerelease else 'false'))
    _check_release(result, tag, target, not publish, release['id'])
    _remote_assets(endpoint, expected, complete=True)
    return result['html_url']
