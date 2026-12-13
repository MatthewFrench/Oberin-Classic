"""Check the shipped seed and preserved inputs against their recorded hashes."""

import hashlib
import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[3]
WORLD = ROOT / "data/historical-world"
ARCHIVE = ROOT / "legacy/macos9"


class PreservedDataTests(unittest.TestCase):
    def check_digest(self, path, expected):
        digest = hashlib.sha256()
        with path.open("rb") as stream:
            for chunk in iter(lambda: stream.read(1024 * 1024), b""):
                digest.update(chunk)
        self.assertEqual(digest.hexdigest(), expected, str(path))

    def test_halls_and_saved_containers(self):
        manifest = json.loads((WORLD / "manifest.json").read_text(encoding="utf-8"))
        records = manifest["included"]
        self.assertEqual(len({entry["path"] for entry in records}), manifest["member_count"])
        for entry in records:
            path = ROOT / "OberinGame/serversettings" / entry["path"]
            self.assertEqual(path, ROOT / entry["default_seed_path"])
            self.check_digest(path, entry["output_sha256"])

    def test_guild_artwork(self):
        artwork = json.loads((WORLD / "guild-artwork.json").read_text(encoding="utf-8"))
        self.assertTrue((ROOT / artwork["resource_container"]).is_file())
        self.check_digest(ROOT / artwork["resource_payload"], artwork["payload_sha256"])

    def test_classic_mac_archives(self):
        manifest = json.loads((ARCHIVE / "manifest.json").read_text(encoding="utf-8"))
        export_record = ROOT / "COMMUNITY_SOURCE.json"
        if export_record.exists():
            exported = json.loads(export_record.read_text(encoding="utf-8"))
            if (exported.get("format") == 1 and
                    "legacy/macos9 archive payloads" in exported.get("omitted", [])):
                for archive in manifest["archives"]:
                    self.assertFalse((ARCHIVE / archive["output"]).exists(),
                                     "Community export unexpectedly includes an archive payload")
                self.skipTest("Community export records the omission of classic archive payloads")
        for archive in manifest["archives"]:
            self.check_digest(ARCHIVE / archive["output"], archive["output_sha256"])
