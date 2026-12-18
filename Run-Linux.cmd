@echo off
setlocal
pushd "%~dp0" || exit /b 1
echo Checking for a Linux build environment...
wsl.exe --cd "%CD%" --exec bash -c "command -v gcc >/dev/null && command -v make >/dev/null && command -v python3 >/dev/null && test -f /usr/include/ncurses.h && test -f verify-linux.sh" >nul 2>&1
if errorlevel 1 goto docker
echo Running inside WSL.
wsl.exe --cd "%CD%" --exec bash verify-linux.sh
if errorlevel 1 goto failed
goto done

:docker
docker.exe info >nul 2>&1
if errorlevel 1 goto unavailable
echo Running inside a temporary Linux container. The first build may take a few minutes.
docker.exe run --rm -it --mount "type=bind,source=%CD%,target=/project" -w /project gcc:14-bookworm bash verify-linux.sh --container
if errorlevel 1 goto failed
goto done

:unavailable
echo Start Docker Desktop and wait for its engine to start, then open this file again.
echo Alternatively, use Ubuntu in WSL with build-essential, libncurses-dev and python3.
goto failed

:done
popd
exit /b 0

:failed
echo The Linux run stopped. See the message above and linux-verification.log if created.
pause
popd
exit /b 1
