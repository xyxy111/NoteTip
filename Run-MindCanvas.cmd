@echo off
setlocal
set "ROOT=%~dp0"
if "%QT_HOME%"=="" set "QT_HOME=D:\QtCreator\5.12.12\mingw73_64"
if "%MINGW_HOME%"=="" set "MINGW_HOME=D:\QtCreator\Tools\mingw730_64"
set "PATH=%QT_HOME%\bin;%MINGW_HOME%\bin;%PATH%"
if not exist "%ROOT%build-mindcanvas\release\MindCanvas.exe" (
    echo MindCanvas has not been built. Running the build script...
    call "%ROOT%scripts\build.cmd"
    if errorlevel 1 exit /b 1
)
start "MindCanvas" /D "%ROOT%" "%ROOT%build-mindcanvas\release\MindCanvas.exe" %*
endlocal
