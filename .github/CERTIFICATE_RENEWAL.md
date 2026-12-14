# Mac signing certificate renewal

The [Mac signing certificate check](workflows/certificate-renewal.yml) runs each Monday at 09:17 UTC on standard GitHub-hosted runners. Maintainers can also run it manually on `main`. It monitors the four Mac applications in the latest stable public release.

The macOS job downloads those archives, checks each against GitHub's published SHA-256 digest and size, verifies the signatures, and extracts their public signing certificates. It records the certificate fingerprints and expiry dates. This job reads no Keychain items, signing secrets or Apple account credentials.

A separate Ubuntu job has permission to maintain one GitHub issue. The first issue opens when the earliest certificate expiry is within 90 days. It advances at the 30-day and 7-day milestones and after expiry. A milestone comment notifies subscribers once. Repeated runs and new releases using the same certificate do not add notices. The issue has no automatic mentions or assignees. Subscribe to it if you want GitHub notifications.

When a public release replaces all certificates that were within the renewal window, the workflow closes the issue. It reuses that issue for future renewals. Failed downloads, invalid signatures, missing release files or stale reports fail the workflow without changing the issue. Check the failed Actions run if the inspection cannot complete.

## Apple Developer membership reminder

The same weekly workflow runs a separate GitHub-only reminder when the repository variable `APPLE_MEMBERSHIP_REMINDER` is set. Choose a reminder date about one month before renewal, in `MM-DD` format. The first run in the 28 days starting on that reminder date creates one public maintenance issue assigned to the repository owner. Check [GitHub notification settings](https://github.com/settings/notifications) for how to receive assignment notifications. Closing the issue acknowledges it for that year.

This reminder uses no Apple credentials. Check [Apple Developer membership](https://developer.apple.com/account/) to confirm actual renewal. If the renewal moves, update the reminder date. Clear the variable to turn this reminder off. The signing certificate check continues independently.

## Renewing the CI signing identity

1. Create or renew the Developer ID Application signing identity in the Apple Developer account.
2. Update the protected `release-signing` environment's certificate, P12 password and exact signing identity secrets. See [CI setup](CI.md).
3. Run a signed release rehearsal and check both Mac architectures.
4. Publish a release using the replacement certificate. The next scheduled or manual certificate check verifies the rotation from the actual public downloads.

Existing apps with valid secure timestamps can remain valid after their signing certificate expires. The reminder helps preserve the ability to sign future releases. It does not revoke certificates, rotate secrets or publish a release.

## Local inspection and dry runs

Use macOS with Python 3.12 or later, `codesign` and `openssl` to inspect the current public downloads.

```sh
python3 OberinGame/tools/ci/certificate_renewal.py inspect --report /tmp/oberin-certificates.json
python3 OberinGame/tools/ci/certificate_renewal.py sync-issue --report /tmp/oberin-certificates.json
```

The second command requires GitHub CLI for read-only issue lookup and prints its proposed action. It changes nothing unless `--apply` is supplied by the upstream scheduled or manual workflow on `main`.

## Limits

This is a weekly check of published applications. A certificate stored in CI can change before the next public release exposes it. The workflow cannot detect whether Apple membership actually renewed, whether an API key expired or whether Apple requires a new agreement. Regular release rehearsals check those dependencies.

GitHub can delay scheduled jobs and disables schedules on public repositories after 60 days without repository activity. Manual runs remain available. This workflow consumes ordinary public-runner compute and retains a small public report for seven days.

[GitHub's schedule behavior](https://docs.github.com/en/actions/reference/workflows-and-actions/events-that-trigger-workflows#schedule) and [Apple's Developer ID certificate guidance](https://developer.apple.com/help/account/certificates/create-developer-id-certificates/) describe these limits.
