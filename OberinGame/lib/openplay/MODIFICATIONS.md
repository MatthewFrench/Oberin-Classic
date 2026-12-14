# OpenPlay changes in Oberin Classic

The source identifies itself as **OpenPlay 2.2 release 5 (2.2r5), build 210910**. See the [version header](Interfaces/OpenPlay.h), [Apple Public Source License 1.1](Documentation/APPLE_LICENSE.txt) and [upstream changelog](Documentation/ChangeLog.txt). The Apple license and individual file notices apply to covered code. The Oberin code license does not replace them.

## Obtaining the matching source

For a published build, visit https://github.com/MatthewFrench/Oberin-Classic/releases and select the same release as the downloaded application. Download the source ZIP or tarball linked from that release and open the OberinGame/lib/openplay directory. The source for this networking library is included there.

## Scope of this record

The maintained tree started from a modified copy imported on 2026-10-12. This record covers the changes recoverable from the subsequent development history. The import date does not establish when earlier work was done. The project credits Lane for ARM64 work. The original patch and complete earlier modification dates have not been established.

### 2026-10-12

Removed browser and WebSocket paths and adjusted the native APIs, platform transports, exported symbols and build files.

- Removed `AGENTS.md`
- Changed `CMakeLists.txt`
- Changed `Interfaces/OpenPlay.h`
- Changed `README.md`
- Changed `Source/NetSprocketLib/CEndpoint_OP.cpp`
- Changed `Source/NetSprocketLib/CEndpoint_OP.h`
- Changed `Source/NetSprocketLib/NetSprocketLib.cpp`
- Changed `Source/OPNetModules/Posix/TCP_IP/tcp_module.h`
- Changed `Source/OPNetModules/Posix/TCP_IP/tcp_module_communication.cpp`
- Changed `Source/OPNetModules/Posix/TCP_IP/tcp_module_config.cpp`
- Removed `Source/OPNetModules/Posix/TCP_IP/tcp_module_websocket_bridge.cpp`
- Changed `Source/OPNetModules/Windows/TCP_IP/win_ip_module.c`
- Changed `Source/OPNetModules/Windows/TCP_IP/win_ip_module.h`
- Changed `Source/OPNetModules/Windows/TCP_IP/win_ip_module_config.c`
- Changed `Source/OpenPlayLib/Common/op_module_mgmt.cpp`
- Changed `Source/OpenPlayLib/Macintosh/OpenPlayMac.exp`
- Changed `Source/OpenPlayLib/Posix/openplay_darwin.exp`
- Changed `Source/OpenPlayLib/Posix/openplay_darwin64.exp`
- Changed `Source/OpenPlayLib/Posix/openplay_posix.cpp`
- Changed `Source/OpenPlayLib/Windows/OpenPlay.def`
- Changed `Source/OpenPlayLib/Windows/OpenPlayWin.exp`
- Changed `Source/Utilities/Posix/dll_utils_posix.cpp`
- Changed `Source/Utilities/portable_files.h`
- Removed `WINDOWS_64BIT_FIXES.md`

### 2026-10-15

Added loopback support for native game connections and isolated test and build configuration.

- Changed `CMakeLists.txt`
- Changed `Source/OPNetModules/Posix/TCP_IP/tcp_module.h`
- Changed `Source/OPNetModules/Posix/TCP_IP/tcp_module_communication.cpp`
- Changed `Source/OPNetModules/Posix/TCP_IP/tcp_module_enumeration.cpp`

### 2026-10-15

Removed generated Visual Studio and Xcode project state.

- Removed `Project_Files/VC/OPNetModulesWin/OPNetModulesWin.ncb`
- Removed `Project_Files/VC/OPNetModulesWin/OPNetModulesWin.opt`
- Removed `Project_Files/VC/OPNetModulesWin/OPNetModulesWin.plg`
- Removed `Project_Files/VC/OpenPlayLib/OpenPlayLib.ncb`
- Removed `Project_Files/VC/OpenPlayLib/OpenPlayLib.opt`
- Removed `Project_Files/VC/OpenPlayLib/OpenPlayLib.plg`
- Removed `Project_Files/xcode/OpenPlay64.xcodeproj/project.xcworkspace/xcshareddata/IDEWorkspaceChecks.plist`
- Removed `Project_Files/xcode/OpenPlay64.xcodeproj/xcuserdata/[redacted-user]/xcschemes/xcschememanagement.plist`

### 2026-12-12

Adjusted CMake handling for paths containing spaces.

- Changed `CMakeLists.txt`

### 2026-12-13

Requested MSG_NOSIGNAL, where supported, on connected POSIX sends so a closed peer returns a transport error.

- Changed `Source/OPNetModules/Posix/TCP_IP/tcp_module_communication.cpp`

### 2026-12-13

Prepared this source record and removed the unused Rendezvous module from the community copy while its separate license is reviewed. The native game uses the TCP/IP module.

- Removed `Source/OPNetModules/Rendezvous/LRdzEnumerator.cpp`
- Removed `Source/OPNetModules/Rendezvous/LRdzEnumerator.h`
- Removed `Source/OPNetModules/Rendezvous/NetModuleDefs.h`
- Removed `Source/OPNetModules/Rendezvous/NetModuleLRdz.cpp`
- Removed `Source/OPNetModules/Rendezvous/NetModuleLRdz.h`
- Removed `Source/OPNetModules/Rendezvous/NetModuleLRdz.r`
- Removed `Source/OPNetModules/Rendezvous/OTLRdzEndpoint.cpp`
- Removed `Source/OPNetModules/Rendezvous/OTLRdzEndpoint.h`
- Removed `Source/OPNetModules/Rendezvous/OTLRdzEnumerator.cpp`
- Removed `Source/OPNetModules/Rendezvous/OTLRdzEnumerator.h`
- Removed `Source/OPNetModules/Rendezvous/XRendezvous/XNetwork.cpp`
- Removed `Source/OPNetModules/Rendezvous/XRendezvous/XNetwork.h`
- Removed `Source/OPNetModules/Rendezvous/XRendezvous/XRendezvous.cpp`
- Removed `Source/OPNetModules/Rendezvous/XRendezvous/XRendezvous.h`

### 2026-12-13

Kept full Windows socket handles when building the Winsock readiness sets. Deferred disconnect callbacks now honor the same notifier lock as other endpoint events.

- Changed `Source/OPNetModules/Posix/TCP_IP/tcp_module_communication.cpp`

### 2026-12-13

Updated Windows automatic port selection to request TCP first and bind UDP to the same port. Bounded the search for a usable pair, closed discarded sockets and added diagnostics for failed startup.

- Changed `Source/OPNetModules/Posix/TCP_IP/tcp_module_communication.cpp`
