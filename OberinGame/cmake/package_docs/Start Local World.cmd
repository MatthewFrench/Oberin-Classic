@echo off
setlocal DisableDelayedExpansion
rem Keep errors readable when opened in Explorer. Scripts can pass --no-pause.
set "result=1"
set "errorlevel="
for %%F in ("Oberin Server.exe" "SDL3.dll" "OpenPlay.dll" "OpenPlay Modules\TCPIP.dll" "Oberin World") do (
    if not exist "%~dp0%%~F" (
        echo Missing "%%~F" in the Oberin Server package.
        echo Use Extract All on the Windows Server ZIP and keep the folder together.
        echo Run this launcher from the folder containing Oberin Server.exe.
        goto failed
    )
)
if not defined LOCALAPPDATA (
    echo The local application data directory is unavailable.
    goto failed
)
if "%LOCALAPPDATA:~1,2%"==":\" goto valid_root
if "%LOCALAPPDATA:~0,2%"=="\\" goto valid_root
echo An absolute local application data directory is required.
goto failed
:valid_root
set "world_parent=%LOCALAPPDATA%\Oberin"
set "world=%world_parent%\Local World"
if exist "%world%\" goto launch
if exist "%world%" (
    echo The local world path is a file, not a directory.
    goto failed
)
if not exist "%world_parent%\" mkdir "%world_parent%"
mkdir "%world%" >nul 2>&1
if errorlevel 1 (
    if exist "%world%\" goto launch
    echo Cannot create the local world directory.
    goto failed
)
> "%world%\CC Status" echo(On
if errorlevel 1 (
    echo Cannot write the character creation setting in "%world%".
    goto failed
)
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
set "startup_log=%world_parent%\Local World startup.log"
rem Echo preserves a previous error level when its redirection succeeds.
ver >nul
> "%startup_log%" echo Launching Oberin Server on this computer
if errorlevel 1 (
    echo Cannot write "%startup_log%". Check folder permissions and close any other server.
    goto failed
)
pushd "%~dp0"
if errorlevel 1 (
    echo Cannot open the server folder "%~dp0".
    goto failed
)
echo Starting your local world in "%world%"
echo Connect the client to 127.0.0.1. Leave this window open while playing.
echo Server output is saved in "%startup_log%".
rem A direct call from a batch file waits for the app and captures both streams.
rem Some older builds return zero even if hosting stopped during startup.
set "started=%TIME: =0%"
".\Oberin Server.exe" >> "%startup_log%" 2>&1
set "result=%ERRORLEVEL%"
set "ended=%TIME: =0%"
popd
set /a "elapsed=(1%ended:~0,2%-1%started:~0,2%)*3600+(1%ended:~3,2%-1%started:~3,2%)*60+1%ended:~6,2%-1%started:~6,2%" >nul
if %elapsed% lss 0 set /a "elapsed+=86400" >nul
if "%result%"=="0" if %elapsed% geq 15 exit /b 0
echo.
if exist "%startup_log%" (
    for %%F in ("%startup_log%") do if %%~zF leq 16384 type "%startup_log%"
)
echo Oberin Server stopped. Exit code: %result%
echo If you did not quit, check for another running Oberin Server.
echo Startup log: "%startup_log%"
echo Server error log if available: "%world%\Oberin Logs\Oberin Error Log"
>> "%startup_log%" echo Oberin Server stopped. Exit code: %result%
:failed
if /i not "%~1"=="--no-pause" pause
exit /b %result%
