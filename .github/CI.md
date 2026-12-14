# Native builds and releases

Merge a pull request into `MatthewFrench/Oberin-Classic:main` to release it. [GitHub Actions](workflows/native.yml) builds the game, signs and notarizes the Mac apps and publishes the tested downloads. It uses [standard GitHub-hosted runners](https://docs.github.com/en/actions/reference/runners/github-hosted-runners), whose [compute is free for public repositories](https://docs.github.com/en/billing/concepts/product-billing/github-actions). No maintainer computer needs to be online. Apple Developer membership is separate.

## What runs

| Event | Result |
| --- | --- |
| Pull request or direct push to main | Four Debug builds, tests and package checks. No release credentials. |
| A merged pull request pushes to upstream main | Debug and Release checks, mandatory Mac signing and notarization, verification of eight archives, then a stable GitHub release. |
| Manual run with Release enabled | All four Release bundles and a preview of checksums and release notes. No publication. |
| Manual run with **signed_preview** on upstream main | The full release checks including Apple submissions. No tag or publication. |
| Manual run with both options off | Debug builds and temporary developer packages. |

The push workflow checks GitHub's pull request metadata for the exact merge commit, including squash and rebase merges. A tag push never starts a second release. Forks can build the project but cannot run the upstream signing or publication jobs. Keep Actions disabled on the private preservation repository.

## Versions, notes and downloads

The workflow queues pushes to main so the next merge plans its version after the previous run finishes. It increments the latest stable patch number, using the version in [OberinVersion.cmake](../OberinGame/cmake/OberinVersion.cmake) as a minimum. For example, the first merge after v0.1.25 normally produces v0.1.26. Raise the source version in a PR to choose a higher minor or major version. Protocol and save format versions remain independent.

Every job receives the same `OBERIN_RELEASE_VERSION`. GitHub creates the release tag on the tested merge commit. The workflow makes no version-bump commit. To reproduce a release from a checkout or source archive, set that environment variable to the release number without the leading `v` for both configuration and packaging.

Write a short PR title that explains the change to players or contributors. Release notes group PR titles and direct changes since the previous release, link to each change and the full comparison, and include a download table and instructions for playing and hosting. Labels such as `bug`, `enhancement`, `documentation` or `breaking change` help organize the notes.

A release includes the eight archives below and `SHA256SUMS.txt`, plus GitHub's automatic source links. The intermediate Mac signing inputs expire after one day. Final build artifacts and previews expire after three days and diagnostics after seven days. Published downloads remain on GitHub Releases.

| Standard runner | Target | Download format |
| --- | --- | --- |
| `ubuntu-24.04` | Ubuntu 24.04-compatible desktop, x86-64 | .tar.gz |
| `macos-26` | Apple silicon, macOS 26+ | .tar.gz |
| `macos-26-intel` | Intel, macOS 26+ | .tar.gz |
| `windows-2025` | Windows 11 x64 | .zip |

Each download extracts to one **Oberin Client** or **Oberin Server** directory. The checks cover architecture, matching client/server versions, bundled community fonts, game resources, libraries, launchers, license notices and absence of the test driver. Windows packages use static curl with Schannel and include the [redistributable Visual C++ runtime](https://learn.microsoft.com/en-us/cpp/windows/redistributing-visual-cpp-files) from the selected toolchain. Mac packages use SDK curl. Mac verification checks signatures and external developer dependencies. Linux checks the compiled SDL desktop audio and video drivers.

Release builds on macOS and Linux also launch six clients against a temporary local server. They verify new-world registration, the writable world files before first login, reconnection, restored saves and preservation of disabled registration. Every Release bundle is checked against the runtime asset hashes, including the full server settings and all 1,147 historical hall and container files for servers. Run `just playtest` after `just release` to include additional recovery drills. Windows starts the packaged Release server five times with the native video driver and a fresh local world each time. Every launch must reach gameplay and answer the account status request. The first four stay ready for two seconds each and the last for 15 seconds. Any failed start blocks publication.

## One-time signing setup

1. Restrict the GitHub environments `release-signing` and `release` to the **main branch**. Only trusted maintainers should merge changes to workflows or signing tools. Use branch protection and required checks appropriate to the project.
2. In **Settings → Environments → release-signing**, add the three signing secrets below. Use GitHub's secret entry form or `gh secret set --env release-signing` with input on stdin. Keep credentials out of source, command history and build artifacts.
3. Configure **one** Apple notarization method in the same environment.
4. Run **Actions → Native builds and releases → Run workflow** on main with **signed_preview** enabled. Inspect both Mac signing jobs and the combined verification job. Download the four `native-release-*` artifacts and the `release-preview` artifact. Check the apps from a fresh extraction.

| Signing secret | Value |
| --- | --- |
| `MACOS_CERTIFICATE_P12_BASE64` | Base64 of a password-protected P12 containing one [Developer ID Application](https://developer.apple.com/help/account/certificates/create-developer-id-certificates/) certificate and its matching private key |
| `MACOS_CERTIFICATE_PASSWORD` | The P12 export password |
| `MACOS_SIGNING_IDENTITY` | Exact Developer ID Application name with team ID |

| Notarization method | Environment secrets |
| --- | --- |
| App Store Connect API key | `ASC_API_KEY_P8` (multiline key), `ASC_KEY_ID`, and `ASC_ISSUER_ID` for a team key. Omit the issuer for an individual key. |
| Apple Account | `APPLE_ID`, `APPLE_TEAM_ID` and an [app-specific password](https://support.apple.com/en-us/102654) stored as `APPLE_APP_SPECIFIC_PASSWORD`. Never use the account login password. |

The signing jobs use a temporary keychain on each hosted Mac. They sign nested code and the app with hardened runtime and secure timestamps, submit each app to [Apple](https://developer.apple.com/documentation/security/notarizing-macos-software-before-distribution), staple its ticket, then extract the final archive and check signatures, tickets and Gatekeeper. Only successfully notarized Mac artifacts use the final download names. Missing secrets, rejected submissions and failed verification block publication. Windows applications are currently unsigned.

The [weekly certificate check](CERTIFICATE_RENEWAL.md) inspects all four public Mac downloads and tracks renewal at 90, 30 and 7 days before expiry. It uses no signing credentials.

## Recovery and local checks

For a transient failure, rerun the failed jobs from the same Actions run to reuse matching artifacts. A retried published merge leaves existing releases unchanged. The uploader can resume a draft with matching files and commit. Conflicting assets, a reused tag or a newer release require maintainer review. Only the final publishing job has write access. It checks the remote draft and asset digests before publishing and checks the Git tag afterward.

For a local build use `python3 OberinGame/tools/ci/native_ci.py --community --release`. To assemble four downloaded artifacts offline, extract them to a common folder with all four per-platform checksum files and run `python3 OberinGame/tools/ci/release.py assemble --directory release-assets` with the matching version override. Local builds need no Apple credentials. The optional local signing helper accepts `--identity` and `--keychain-profile` together for maintainers testing their own builds outside Actions.
