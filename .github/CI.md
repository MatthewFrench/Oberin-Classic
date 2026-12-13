# Native builds and releases

[The workflow](workflows/native.yml) uses [standard GitHub-hosted runners](https://docs.github.com/en/actions/reference/runners/github-hosted-runners). Their compute is [free for public repositories](https://docs.github.com/en/billing/concepts/product-billing/github-actions). The project uses no self-hosted or larger runners. Keep Actions disabled on the private preservation repository. The public-only job condition also guards against accidental private execution.

## Preparing a public repository

1. Follow the [community source guide](../Documentation/COMMUNITY_SOURCE.md). Use a reviewed, clean Git history for publication. GitHub attaches the tagged tree as source downloads. Check that the historical ZIPs and private font copies are absent. The workflow checks the current checkout, not your Git history.
2. Verify the public repository name and release URLs. Only `MatthewFrench/Oberin-Classic` may sign or publish here. Review both the YAML and `release.py` before moving to another upstream.
3. Once the intended repository is public, enable Actions in its settings. Review Actions policy and runner availability. Configure protected release environments before using credentials.
4. Run **Actions → Native builds and releases → Run workflow** on `main` with `release_build=true`. Check all four platforms, the combined verification job and the release preview. This never creates a tag or a release.
5. Download and extract the packages. Confirm launch, local play and recovery. Resolve any outstanding rehearsal draft for the same version before tagging. The tagged workflow refuses to take over a draft belonging to another commit or with mismatched assets.

## What runs

| Event | Checks and artifacts |
| --- | --- |
| Push to `main` or PR targeting `main` | Four Debug builds, tests and package verification. No publication or signing credentials. Public forks can use these checks. |
| Manual run with Release disabled | Debug checks and developer packages, retained for three days. |
| Manual run with Release enabled | Debug and Release, eight archives, cross-platform verification, checksums and a release page preview. |
| Upstream `vMAJOR.MINOR.PATCH` tag | Verify the version and ancestry, build all four targets, optionally sign the Mac apps, verify downloads, then publish through GitHub Releases. |

Release artifacts are retained for 14 days. Failure diagnostics are retained for seven days. The public release page contains only the eight Release archives and a combined `SHA256SUMS.txt`, in addition to GitHub's default source links. A failed build, verification or requested signing step prevents publication. Only the publication job gets write permission.

| Standard runner | Target | Download format |
| --- | --- | --- |
| `ubuntu-24.04` | Ubuntu 24.04-compatible desktop, x86-64 | .tar.gz |
| `macos-26` | Apple silicon, macOS 26+ | .tar.gz |
| `macos-26-intel` | Intel, macOS 26+ | .tar.gz |
| `windows-2025` | Windows 11 x64 | .zip |

Each download extracts to one **Oberin Client** or **Oberin Server** directory. The checks cover architecture, matching client/server versions, bundled community fonts, game resources, libraries, launchers, license notices and absence of the test driver. Windows packages use static curl with Schannel and include the [redistributable Visual C++ runtime](https://learn.microsoft.com/en-us/cpp/windows/redistributing-visual-cpp-files) from the selected toolchain. Mac packages use SDK curl. Mac verification checks signatures and external developer dependencies. Linux checks the compiled SDL desktop audio and video drivers.

Release builds on macOS and Linux also launch six clients against a temporary local server. They verify new-world registration, the writable world files before first login, reconnection, restored saves and preservation of disabled registration. Every Release bundle is checked against the runtime asset hashes, including the full server settings and all 1,147 historical hall and container files for servers. Run `just playtest` after `just release` to include additional recovery drills. Windows uses the native test suite and ZIP checks.

## Rehearsal and publication

From a clean community checkout with Python 3.12+ and the [build dependencies](../BUILDING.md), run the platform job locally.

```sh
python3 OberinGame/tools/ci/native_ci.py --community --release
```

Combine the four `native-release-*` artifacts in one directory, keeping all four per-platform checksum files. Preview the release without GitHub credentials.

```sh
python3 OberinGame/tools/ci/release.py assemble --directory release-assets
```

This writes `RELEASE_NOTES.md` and `SHA256SUMS.txt`. To upload a review-only draft, a maintainer can use `release.py draft --directory release-assets` via Python from a clean checkout matching upstream main. This explicit operation uses the authenticated GitHub CLI. It creates no tag and leaves the draft unpublished. A private rehearsal draft is for reviewing the assets. Future public distribution should use the reviewed public tag workflow.

When ready to publish from a public repository, run `just release-tag vMAJOR.MINOR.PATCH` with the version in `OberinGame/cmake/OberinVersion.cmake`. The helper checks visibility, Actions, the community source, version, a clean tree and matching upstream main before pushing a tag. It does not change repository settings. The workflow checks the live tag again before publication. Uploads are verified against remote sizes and digests. A retry can resume matching assets. Conflicting drafts and previously published releases require maintainer review.

Use a local volume outside iCloud-managed folders for Mac builds so Finder metadata does not interfere with signing.

## Contribution and reporting setup

Test one fork pull request with an intentional test failure, then a correction,
when activating the public workflow. Build jobs have read-only repository access
and use no signing credentials. Require the passing platform checks before
merging once their hosted runs have been verified. Review the workflow's upstream
name if the public repository uses a different name.

Before inviting vulnerability reports, enable GitHub's private vulnerability
reporting and verify that **Report a vulnerability** appears in the Security tab.
See [the reporting policy](../SECURITY.md). This repository does not configure
that setting automatically. The [bug form](ISSUE_TEMPLATE/bug_report.yml) and
[PR template](pull_request_template.md) collect reproduction and test details.

## Optional Developer ID signing and notarization

By default the workflow uses ad-hoc signatures for Mac releases and labels them
**not notarized**. Windows packages are not Authenticode signed. Build and pull
request jobs run without signing credentials.

### Sign on a Mac

For a local release, keep your [Developer ID Application certificate](https://developer.apple.com/help/account/certificates/create-developer-id-certificates/)
and its matching private key in Keychain. Confirm the identity appears in
`security find-identity -v -p codesigning`. Use an existing `notarytool` profile
or run `xcrun notarytool store-credentials Oberin-Classic` and follow Apple's
interactive prompts. Keep private keys and passwords out of the checkout,
command history and GitHub.

Download a trusted `native-release-macos-arm64` or `native-release-macos-x86_64`
artifact from a reviewed release build. Extract it into its own input directory.
Each input must contain just one architecture's client and server archives and
the matching `SHA256SUMS-macos-*.txt`. Use a checkout matching the release
version. For example, run this from the repository root after substituting the
exact identity printed by `security`.

```sh
python3 OberinGame/tools/ci/sign_macos.py \
  --input-dir dist/unsigned/macos-arm64 \
  --output-dir dist/signed/macos-arm64 \
  --identity 'Developer ID Application: NAME (TEAMID)' \
  --keychain-profile Oberin-Classic
```

Repeat with separate directories for `macos-x86_64`. Each run submits both apps
to Apple, staples the accepted tickets and creates a new checksum manifest.
The script reopens the finished archives to check their signatures, tickets
and Gatekeeper assessments. Use the signed archives and their new checksums
together. This command leaves the inputs untouched and publishes nothing.
If Apple rejects a submission, use the reported ID to inspect the log locally
with `xcrun notarytool log SUBMISSION_ID --keychain-profile Oberin-Classic`.

### Sign from a protected GitHub tag job

Before enabling signing, create a protected GitHub environment `release-signing`
with a required reviewer and deployment rules limited to release tags. Configure
these environment secrets through GitHub's secure UI/CLI, never source or chat:

| Secret | Secure setup requirement |
| --- | --- |
| `MACOS_CERTIFICATE_P12_BASE64` | Developer ID Application certificate and private key exported as password-protected P12, then base64-encoded |
| `MACOS_CERTIFICATE_PASSWORD` | P12 export password |
| `MACOS_SIGNING_IDENTITY` | Exact Developer ID Application signing identity |
| `ASC_API_KEY_P8` | App Store Connect API private key authorized for notarization |
| `ASC_KEY_ID` | That API key's identifier |
| `ASC_ISSUER_ID` | Its issuer identifier |

Set repository variable `MACOS_SIGNING_ENABLED=true` only after these are ready.
Missing credentials or rejected notarization fail the release; there is no silent
unsigned fallback. The script creates a temporary keychain, signs nested code from
inside out with hardened runtime and timestamps, submits to Apple, staples and
validates the ticket, verifies Gatekeeper assessment, and removes its keychain/key
files. It does not change the user's default keychain or keychain search list.
Notarization requires Apple Developer membership and appropriate Developer ID/API
access. Local Keychain profiles are disabled in CI.

Also protect the `release` environment and `main`/release tags against unreviewed
changes. All actions are pinned to reviewed commit SHAs; checkout credentials are
not persisted. Jobs default to `contents: read`; only the publishing job receives
`contents: write`. No `pull_request_target` or cross-workflow artifact execution is
used. These repository protections and credentials require owner setup; the code
does not pretend they are configured.

References: [runner labels](https://docs.github.com/en/actions/reference/runners/github-hosted-runners),
[Actions permissions API](https://docs.github.com/en/rest/actions/permissions),
[workflow security](https://docs.github.com/en/actions/reference/security/secure-use),
[Apple notarization](https://developer.apple.com/documentation/security/notarizing-macos-software-before-distribution).
