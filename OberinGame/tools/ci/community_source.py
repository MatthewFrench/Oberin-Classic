#!/usr/bin/env python3
"""Export a committed native community source snapshot without Git history."""
import argparse
import gzip
import hashlib
import io
import json
import os
from pathlib import Path, PurePosixPath
import re
import subprocess
import sys
import tarfile
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
from shipping import FONT_HASHES, FONT_NOTICE_HASHES

ROOT = Path(__file__).resolve().parents[3]
FONT = 'OberinGame/assets/fonts/Tangerine-Regular.ttf'
GENEVA = 'OberinGame/assets/fonts/Geneva.ttf'
TANGERINE_SHA256 = '3f5db6010de48f7173939f16621c0e0e794b589eec04e3b04e0a81be848dfab9'
SEED_MANIFEST = 'data/historical-world/manifest.json'
GENERATED = {'COMMUNITY_SOURCE.json', 'SOURCE_FILES.sha256'}
ARCHIVE_NOTE = ('> Community export notice\n>\n'
                '> The historical Mac OS 9 archive payloads described below are omitted\n'
                '> from this native source distribution pending their redistribution review.\n'
                '> The preservation documentation and manifest remain available. These\n'
                '> historical inputs are unnecessary for the modern native build.\n\n')
ANNOTATED = {'legacy/macos9/README.md', 'Documentation/legacy/CLASSIC_MAC_BUILDING.md'}


def git(repo, *args):
    return subprocess.check_output(['git', '-C', str(repo), *args])


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def safe_path(name):
    path = PurePosixPath(name)
    if (path.is_absolute() or not name or '\\' in name or '\n' in name or '\r' in name
            or any(part in ('', '.', '..', '.git') for part in name.split('/'))):
        raise ValueError('Unsupported source path ' + repr(name))
    return path


def excluded(name):
    path = safe_path(name)
    if name == GENEVA or name in GENERATED:
        return True
    if name.startswith('legacy/macos9/'):
        return name not in ('legacy/macos9/README.md', 'legacy/macos9/manifest.json')
    return (path.parts[0] in ('dist', 'build', 'Accounts', '.env')
            or name.startswith(('OberinGame/build/', 'OberinGame/Accounts/',
                                'OberinGame/serversettings/Accounts/', 'OberinGame/Oberin Logs/'))
            or name == 'OberinGame/server-runtime.local.json')


def load_tree(repo, revision):
    commit = git(repo, 'rev-parse', '--verify', '--end-of-options', revision + '^{commit}').decode().strip()
    timestamp = int(git(repo, 'show', '-s', '--format=%ct', commit))
    tree = {}
    for entry in git(repo, 'ls-tree', '-rz', '--full-tree', commit).split(b'\0'):
        if not entry:
            continue
        metadata, raw_name = entry.split(b'\t', 1)
        mode, kind, object_id = metadata.decode().split()
        name = raw_name.decode('utf-8')
        safe_path(name)
        if excluded(name):
            continue
        if kind != 'blob' or mode not in ('100644', '100755'):
            raise ValueError('Source export supports regular files only: ' + name)
        tree[name] = (int(mode, 8) & 0o777, object_id)
    return commit, timestamp, tree


def read_blob(repo, tree, name):
    if name not in tree:
        raise ValueError('Missing source input ' + name)
    return git(repo, 'cat-file', 'blob', tree[name][1])


def replacement_font(repo, tree, font_file=None, font_archive=None):
    if font_file is not None:
        data = Path(font_file).read_bytes()
    elif font_archive is not None:
        with tarfile.open(font_archive, 'r:*') as archive:
            matches = [member for member in archive if member.name.endswith('/' + FONT)]
            if len(matches) != 1 or not matches[0].isfile() or matches[0].size > 1024 * 1024:
                raise ValueError('Expected one regular Tangerine font in the source archive')
            with archive.extractfile(matches[0]) as stream:
                data = stream.read()
    else:
        data = read_blob(repo, tree, FONT)
    if sha256(data) != TANGERINE_SHA256:
        raise ValueError('Tangerine does not match the verified community font. '
                         'Supply --tangerine-file or --tangerine-archive.')
    return data


def seed_hashes(manifest):
    records = manifest.get('included', [])
    if manifest.get('member_count') != 1147 or len(records) != 1147:
        raise ValueError('Historical seed manifest must contain 1,147 records')
    hashes = {}
    for record in records:
        name = record['default_seed_path']
        safe_path(name)
        if not name.startswith(('OberinGame/serversettings/Oberin Halls/',
                                'OberinGame/serversettings/Oberin Containers/')):
            raise ValueError('Unexpected historical seed path ' + name)
        if name in hashes or not re.fullmatch('[0-9a-f]{64}', record['output_sha256']):
            raise ValueError('Invalid historical seed record ' + name)
        hashes[name] = record['output_sha256']
    return hashes


def add_file(archive, name, data, mode, timestamp):
    info = tarfile.TarInfo(name)
    info.size = len(data)
    info.mode = mode
    info.mtime = timestamp
    archive.addfile(info, io.BytesIO(data))


def export_source(repo, revision, output, font_file=None, font_archive=None):
    """Write an archive atomically, refusing to replace an existing destination."""
    repo, output = Path(repo), Path(output)
    if output.exists():
        raise ValueError('Destination already exists: ' + str(output))
    commit, timestamp, tree = load_tree(repo, revision)
    font = replacement_font(repo, tree, font_file, font_archive)
    font_root = "OberinGame/assets/fonts/"
    expected_fonts = {font_root + name: expected for name, expected in FONT_HASHES.items()}
    expected_fonts[FONT] = TANGERINE_SHA256
    expected_fonts.update({font_root + "licenses/" + name: expected
                           for name, expected in FONT_NOTICE_HASHES.items()})
    actual_fonts = {name for name in tree if name.startswith(font_root) and
                    PurePosixPath(name).suffix.lower() in (".ttf", ".otf", ".ttc")}
    if actual_fonts != {font_root + name for name in FONT_HASHES}:
        raise ValueError('Missing or unexpected community font files')
    if expected_fonts.keys() - tree.keys():
        raise ValueError('Missing community font notice')
    expected_seed = seed_hashes(json.loads(read_blob(repo, tree, SEED_MANIFEST)))
    missing = expected_seed.keys() - tree.keys()
    if missing:
        raise ValueError('Missing historical seed file ' + min(missing))
    actual_seed = {name for name in tree if name.startswith((
        'OberinGame/serversettings/Oberin Halls/',
        'OberinGame/serversettings/Oberin Containers/'))}
    if actual_seed != expected_seed.keys():
        raise ValueError('Historical seed files differ from the provenance inventory')
    version_text = read_blob(repo, tree, 'OberinGame/cmake/OberinVersion.cmake').decode()
    match = re.search(r'set\(OBERIN_APP_VERSION "([0-9]+\.[0-9]+\.[0-9]+)"\)', version_text)
    if not match:
        raise ValueError('Missing native version')
    prefix = 'Oberin-Classic-' + match[1]
    provenance = dict(format=1, source_commit=commit, version=match[1],
                      historical_seed_files=1147, tangerine_sha256=TANGERINE_SHA256,
                      omitted=['Git history and untracked files', GENEVA,
                               'legacy/macos9 archive payloads'],
                      annotated_documents=sorted(ANNOTATED))
    output.parent.mkdir(parents=True, exist_ok=True)
    # The final name appears only after every committed blob and seed hash passes.
    with tempfile.TemporaryDirectory(prefix='oberin-source-', dir=output.parent) as scratch:
        candidate = Path(scratch) / 'source.tar.gz'
        hashes = {}
        with candidate.open('wb') as raw, gzip.GzipFile(filename='', mode='wb', fileobj=raw,
                                                       mtime=0, compresslevel=9) as zipped:
            with tarfile.open(fileobj=zipped, mode='w', format=tarfile.PAX_FORMAT) as archive:
                with subprocess.Popen(['git', '-C', str(repo), 'cat-file', '--batch'],
                                      stdin=subprocess.PIPE, stdout=subprocess.PIPE) as batch:
                    try:
                        for name in sorted(tree):
                            mode, object_id = tree[name]
                            batch.stdin.write((object_id + '\n').encode())
                            batch.stdin.flush()
                            header = batch.stdout.readline().decode().split()
                            if len(header) != 3 or header[:2] != [object_id, 'blob']:
                                raise ValueError('Failed to read committed source ' + name)
                            data = batch.stdout.read(int(header[2]))
                            if len(data) != int(header[2]) or batch.stdout.read(1) != b'\n':
                                raise ValueError('Incomplete committed source ' + name)
                            if name == FONT:
                                data = font
                            if name in ANNOTATED and ARCHIVE_NOTE.encode() not in data:
                                data = ARCHIVE_NOTE.encode() + data
                            hashes[name] = sha256(data)
                            if name in expected_fonts and hashes[name] != expected_fonts[name]:
                                raise ValueError('Community font or notice hash mismatch ' + name)
                            if name in expected_seed and hashes[name] != expected_seed[name]:
                                raise ValueError('Historical seed hash mismatch ' + name)
                            add_file(archive, prefix + '/' + name, data, mode, timestamp)
                    finally:
                        batch.stdin.close()
                        batch.wait()
                data = (json.dumps(provenance, indent=2, sort_keys=True) + '\n').encode()
                hashes['COMMUNITY_SOURCE.json'] = sha256(data)
                add_file(archive, prefix + '/COMMUNITY_SOURCE.json', data, 0o644, timestamp)
                manifest = ''.join(hashes[name] + '  ' + name + '\n' for name in sorted(hashes)).encode()
                add_file(archive, prefix + '/SOURCE_FILES.sha256', manifest, 0o644, timestamp)
        # A same-filesystem link makes publication atomic and cannot replace a file.
        os.link(candidate, output)
    return dict(commit=commit, files=len(hashes) + 1, seed_files=len(expected_seed))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--repository', type=Path, default=ROOT)
    parser.add_argument('--revision', required=True, help='Explicit commit or revision to resolve once')
    parser.add_argument('--output', required=True, type=Path)
    group = parser.add_mutually_exclusive_group()
    group.add_argument('--tangerine-file', type=Path)
    group.add_argument('--tangerine-archive', type=Path)
    args = parser.parse_args()
    try:
        result = export_source(args.repository, args.revision, args.output,
                               args.tangerine_file, args.tangerine_archive)
    except (ValueError, OSError, KeyError, subprocess.CalledProcessError, tarfile.TarError) as error:
        parser.exit(1, 'Community export failed: ' + str(error) + '\n')
    print(json.dumps(result, sort_keys=True))


if __name__ == '__main__':
    main()
