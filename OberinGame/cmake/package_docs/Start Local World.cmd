@echo off
setlocal DisableDelayedExpansion
if not exist "%~dp0Oberin Server.exe" (
    echo The packaged Oberin Server executable is missing.
    exit /b 1
)
if not defined LOCALAPPDATA (
    echo The local application data directory is unavailable.
    exit /b 1
)
if "%LOCALAPPDATA:~1,2%"==":\" goto valid_root
if "%LOCALAPPDATA:~0,2%"=="\\" goto valid_root
echo An absolute local application data directory is required.
exit /b 1
:valid_root
set "world_parent=%LOCALAPPDATA%\Oberin"
set "world=%world_parent%\Local World"
if exist "%world%\" goto launch
if exist "%world%" (
    echo The local world path is a file, not a directory.
    exit /b 1
)
if not exist "%world_parent%\" mkdir "%world_parent%"
mkdir "%world%" >nul 2>&1
if errorlevel 1 (
    if exist "%world%\" goto launch
    echo Cannot create the local world directory.
    exit /b 1
)
> "%world%\CC Status" echo(On
if errorlevel 1 exit /b 1
:launch
rem Ignore settings inherited from a developer shell or another hosted world.
for /f "tokens=1 delims==" %%G in ('set OBERIN_ 2^>nul') do set "%%G="
rem Wine cmd may omit inherited variables from the prefix listing. Clear the
rem runtime controls explicitly as well before setting the local configuration.
for %%G in (OBERIN_ALLOW_BUNDLE_WRITES OBERIN_ENABLE_SIBLING_RUNTIME_FALLBACK OBERIN_RUNTIME_CLIENT_ROOT OBERIN_RUNTIME_FORCE_APP_BUNDLE_MODE OBERIN_RUNTIME_FORCE_ROLE OBERIN_RUNTIME_PATH_DEBUG OBERIN_RUNTIME_SERVER_ROOT OBERIN_RUNTIME_SERVER_SEED_ROOT OBERIN_SERVER_RUNTIME_CONFIG_PATH OBERIN_SERVER_CONTROL_ENDPOINT OBERIN_SERVER_CONTROL_TOKEN OBERIN_SERVER_DIRECTORY_OVERRIDE_PATH OBERIN_SERVER_DIRECTORY_URL OBERIN_TEST_COMMAND OBERIN_STRICT_RESOURCE_CHECKS OBERIN_CHARACTER_CREATION_MAX_WORKERS OBERIN_OPENPLAY_TRANSPORT_HEX_LOG) do set "%%G="
set "OPENPLAY_LIB="
set "SDL_VIDEODRIVER="
set "SDL_VIDEO_DRIVER="
set "SDL_AUDIODRIVER="
set "SDL_AUDIO_DRIVER="
set "SDL_RENDER_DRIVER="
set "OBERIN_RUNTIME_SERVER_ROOT=%world%"
set "OBERIN_OPENPLAY_LOOPBACK_ONLY=1"
set "OBERIN_SERVER_TCP_PORT=44777"
set "OBERIN_CHARACTER_CREATION_BIND_ADDRESS=127.0.0.1"
set "OBERIN_CHARACTER_CREATION_PORT=44779"
echo Starting your local world in "%world%"
echo Connect the client to 127.0.0.1.
pushd "%~dp0"
if errorlevel 1 exit /b 1
start "" /wait "Oberin Server.exe"
set "result=%ERRORLEVEL%"
popd
exit /b %result%
