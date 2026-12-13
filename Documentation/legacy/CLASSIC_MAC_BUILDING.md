> Community export notice
>
> The historical Mac OS 9 archive payloads described below are omitted
> from this native source distribution pending their redistribution review.
> The preservation documentation and manifest remain available. These
> historical inputs are unnecessary for the modern native build.

# Classic Mac OS and CodeWarrior build guide

This historical guide describes the OS 9/PowerPC toolchain. Use compatible, lawfully obtained CodeWarrior and Apple SDKs; historical download links and paths may need adaptation.

## Current file locations

The [Classic Mac file map](../../legacy/macos9/README.md) describes the supplied snapshots and resource-fork gaps. Paths used in the original instructions below now correspond to:

- `OberinGame/rsrc.zip`: `legacy/macos9/shared-assets/client-server-resources.zip`
- `OberinGame/lib/OpenPlay.zip`: `legacy/macos9/openplay/prebuilt-classic-modules.zip`
- OpenPlay source and CodeWarrior projects: `legacy/macos9/openplay/source-and-projects.zip`
- Oberin CodeWarrior projects and CR settings: `legacy/macos9/supplemental/classic-projects-and-settings.zip`
- Graphics and sound archives: `legacy/macos9/shared-assets/graphics.zip` and `sounds.zip`
- Earlier game source/resource snapshots: `legacy/macos9/original-game/`

Use resource-fork-aware extraction on the receiving Mac and keep AppleDouble companions with their files. Back up live server data before migrating historical settings.

# Building OberinGame

Brought to you by the Oberin community. Long live Oberin!  
This directory contains all the code and assets necessary to build and run OberinClient and OberinServer on MacOSX

This file describes how to put together a development environment to build and debug Oberin. If this sounds daunting or just too time consuming, check out the oberin_qemu image, which has all of the necessary software (and more) to enjoy experimenting with the Oberin code.

## Prerequisites

### Compatible MacOS

- Building and Running: MacOS9 or MacOSX up to 10.6 PPC/Intel
- Debugging: MacOS 10.4 PPC

### CodeWarrior

This guide uses CodeWarrior 10. Versions 8-10 have been verified. CW8 is the last OS9 native version. If you use anything other than 10, you will need to read the MSL libraries from the install directory to update the paths for the project. Some of these have updates, and don't forget to grab the license file. If you are not interested in debugging, skip down to the building section.

- These can be downloaded from Macintosh Garden. --- [CodeWarrior10](https://macintoshgarden.org/apps/codewarrior-development-studio-10) --- [CodeWarrior9](https://macintoshgarden.org/apps/codewarrior-development-studio-v9) --- [CodeWarrior8](https://macintoshgarden.org/apps/codewarrior-pro-8x) ---

### Xcode Command Line Tools (for debugging)

In order to debug Oberin, the command line tools for Xcode are required. Debugging on OSX uses the GNU debugger, known as `gdb`. There are different versions of this binary with varying levels of compatibility depending on OS version and gdb version. There are also multiple versions that have shipped, which will be described.

**Note:** For debugging on OS9, you need to run from OS9, and this will use the Metrowerks debugger included with CodeWarrior. However, you can run OS9 executables by running them in "Classic Mode", on MacOSX 10.4 and below. This requires a functioning Classic environment, which runs as the process "TruBlueEnvironment".

**_BEWARE:_** _Not all versions of gdb will work for debugging with CodeWarrior!_ In fact, Apple included a custom version after Xcode2.0 and 3.\* labeled `gdb-for-codewarrior` that just does not seem to work on 10.4 or 10.5. If you have any knowledge about this topic, please reach out.

Depending on the version, Xcode installers will overwrite subsequent versions of itself, meaning it will potentially overwrite both the launch script for the debugger located in `/usr/bin/gdb/` and the `gdb` executables located in `/usr/libexec/gdb/`

If you don't need Xcode2.5, you can pick an installer from A) or B) and it should work out of the box. The `gdb` binaries included with Xcode2.5 do not seem to work with CodeWarrior. If you want to use Xcode2.5, it is recommended to either:

- A): Download and install the [Developer Tools](https://macintoshgarden.org/apps/mac-os-x-developer-tools-cd-rom) from December 2002. This is not a version of Xcode which will allow you to apply it on top of 2.5. The binary from this disc is called `gdb-powerpc-apple-macos`

**OR**

- B): Install Xcode2.0 from [OSX Tiger Retail DVD](https://archive.org/details/mac-os-x-10.4-tiger-retail-dvd) before installing Xcode2.5, but make a backup of the working `gdb-powerpc-apple-darwin` - this can be renamed to something used in the next step. For example, to create a renamed copy in the correct location, run `sudo cp /usr/libexec/gdb/gdb-powerpc-apple-darwin /usr/libexec/gdb/gdb-powerpc-apple-darwin_Xcode2`

For either case, the launch script `/usr/bin/gdb` will be invoked by CodeWarrior when the user starts debugging. You need to verify the compatible executable is being used.

- For A): If you installed the Dec02 Tools after Xcode2.5, you should be fine. If you installed another version of Xcode after, edit `/usr/bin/gdb` and look for the logic that launches the CodeWarrior `gdb` binary. There are two lines that will need to be edited. Change `gdb-for-codewarrior` to `gdb-powerpc-apple-macos` for both lines, and save the file.

- For B): Edit `/usr/bin/gdb` and look for the logic that launches the CodeWarrior gdb binary. There are two lines that will need to be edited. Change `gdb-for-codewarrior` to your renamed gdb from before, e.g. `gdb-powerpc-apple-darwin_Xcode2`

## Building

After downloading the repository, you need to do some setup. In Classic version of MacOS, there is a concept of files called a [resource fork](https://en.wikipedia.org/wiki/Resource_fork) . Unfortunately, these types of files do not play well with some modern filesystems and archival software. For this reason, they need to be archived (zipped, compressed) and opened on a compatible system.

Before opening the CodeWarrior OberinGame.mcp project, be sure to unpack the resource files and libraries required for the app:

- `OberinGame/rsrc.zip` . This will unpack into a directory required at `OberinGame/rsrc/`
- `OberinGame/lib/OpenPlay.zip` . This will unpack into a directory `OberinGame/lib/OpenPlay/` with entries for both debug and release.

Open OberinProject.mcp, select the desired `$target` configuration, and from the menu bar, select Project>Make . A window will pop up and a compilation process will begin. If it completes without errors, the output will be located in `/OberinGame/build/$target/`

- The debug target configurations will generate the symbols required to populate the debugger with useful information a well as add a \_DEBUG preprocessor define macro.

## Running

To run the built target, the output directeory needs to be populated with the appropriate files. Unpack `Oberin\ Graphics.zip` and `Oberin\ Sounds.zip` in `/OberinGame/assets/` . The client will need both of these folders, but the server just needs the graphics folder. Copy them appropriately so they sit next to the executable. `Oberin\ World` is used by both so copy that also.

Both client and server also needed the dependent OpenPlay libraries. For debug, copy the file and folder from `OberinGame/lib/OpenPlay/debug/` to the debug client or server folder. For release, copy the file and folder from `OberinGame/lib/OpenPlay/release/` to the normal client or server folder.

Lastly, if you are running the server, don't forget to copy items from `OberinGame/serversettings/` into the built server folder.

At this point, if the builds have succeeded, it's time to open the executables. Either use the CodeWarrior IDE and hit the Play button to build and run the code, or simply open it up from Finder.

For the debug targets, to invoke the debugger, use the green play arrow button with the little bug and it should automatically find the symbols and attach to the Oberin process after launching the app.
