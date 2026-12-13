# Contributing

[Join the Oberin Discord](https://discord.gg/JhkeSwHfcT) to meet players and contributors, discuss ideas, and find a first project to help with.

Maintainers preparing source for redistribution should follow the
[community source export guide](Documentation/COMMUNITY_SOURCE.md).

Bug fixes, gameplay improvements, artwork, platform testing and clearer instructions are welcome. Start with a change you can reproduce in a local world. Discuss changes to gameplay rules, account formats or protocols in an issue before investing in a large patch.

## Your first change

1. Follow [Building](BUILDING.md) and [your first session](Documentation/FIRST_STEPS.md). Keep the server's writable world outside the checkout.
2. Fork the public repository and create a working branch. A small documentation correction, clearer error message or regression test for a reproducible bug makes a useful first contribution.
3. Make a focused change and try the affected behavior. Add a regression test when it captures a failure or protects a behavior that could break again. For visible changes, compare screenshots at the same display size.
4. Run `just test`. For Python tooling changes, also run `python3 -m unittest discover -s OberinGame/tools/tests -p 'test_*.py'`, using `py -3` on Windows. Report checks you could not run.
5. Open a draft pull request while the change is in progress. Explain the observed problem, intended behavior and checks you ran. Link the issue if there is one.

Use one machine with multiple local clients for multiplayer checks. For gameplay changes, run [the three-client test](OberinGame/tests/multiplayer/README.md), including the role rotations affected by your change. List the platforms and compatibility layers used. Keep instrumented binaries out of downloadable releases.

Public forks can run the [native workflow](.github/CI.md) on `main`, on a pull request targeting `main`, or manually. Fork runs build and test without entering the upstream signing and publishing jobs. Local build commands work while hosted Actions is disabled.

## Useful places to start

- Follow the first-session guide from a fresh client profile and report the first confusing step.
- Reproduce a reported menu, inventory or rendering problem in a small local scenario.
- Improve instructions that omit a dependency, command or recovery step.
- Add a test for a confirmed bug, then fix it in the same pull request.

Look for an existing issue before opening another one. If no issue covers the work, describe the proposed scope in a new issue. Keep conversations respectful, explain disagreements with examples and avoid sharing other players' information.

## Reporting problems

Use the bug report form for ordinary crashes, incorrect behavior and installation failures. Include your OS, architecture, revision or package name, steps, expected result and actual result. Mention Wine, Rosetta, containers or virtual machines where applicable. Redact passwords, account files, email addresses, private addresses and player chat from attachments.

For a vulnerability that could expose player data, grant unauthorized access or compromise a server, follow [Security](SECURITY.md). For a lost account or an incident on a particular world, contact that world's operator through their published support channel.

## Files and licenses

Keep generated output, player accounts, passwords and private server data out of patches. Preserve resource-fork sidecars and third-party notices. Review the diff before submitting.

Contributions must be compatible with the [AGPL code license](LICENSE), [Oberin asset terms](ASSETS_LICENSE.md) and [trademark policy](TRADEMARKS.md). Third-party files retain their own licenses and attribution. Asset changes may be shared in Oberin forks and project-specific patches under the asset terms.

Useful upstream pull requests are encouraged. The applicable licenses govern redistribution and source availability.
