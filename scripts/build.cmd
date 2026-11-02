@echo off
setlocal
for %%I in ("%~dp0..") do set "ROOT=%%~fI"
if "%QT_HOME%"=="" set "QT_HOME=D:\QtCreator\5.12.12\mingw73_64"
if "%MINGW_HOME%"=="" set "MINGW_HOME=D:\QtCreator\Tools\mingw730_64"
if not exist "%QT_HOME%\bin\qmake.exe" (
    echo Qt was not found. Set QT_HOME to your Qt MinGW desktop directory.
    exit /b 1
)
if not exist "%MINGW_HOME%\bin\mingw32-make.exe" (
    echo MinGW was not found. Set MINGW_HOME to the matching MinGW directory.
    exit /b 1
)
set "PATH=%QT_HOME%\bin;%MINGW_HOME%\bin;%PATH%"
if not exist "%ROOT%\build-mindcanvas" mkdir "%ROOT%\build-mindcanvas"
pushd "%ROOT%\build-mindcanvas"
"%QT_HOME%\bin\qmake.exe" "%ROOT%\test.pro" CONFIG+=release CONFIG-=debug
if errorlevel 1 goto :failed
"%MINGW_HOME%\bin\mingw32-make.exe" -j4
if errorlevel 1 goto :failed
popd
if /I "%~1"=="test" goto :test
echo Build succeeded: %ROOT%\build-mindcanvas\release\MindCanvas.exe
exit /b 0

:test
if not exist "%ROOT%\build-tests" mkdir "%ROOT%\build-tests"
if not exist "%ROOT%\artifacts" mkdir "%ROOT%\artifacts"
pushd "%ROOT%\build-tests"
"%QT_HOME%\bin\qmake.exe" "%ROOT%\tests\tests.pro" CONFIG+=release CONFIG-=debug
if errorlevel 1 goto :failed
"%MINGW_HOME%\bin\mingw32-make.exe" -j4
if errorlevel 1 goto :failed
set "QT_QPA_PLATFORM=windows"
set "MINDCANVAS_TEST_ARTIFACTS=%ROOT%\artifacts\ui"
"%ROOT%\build-tests\release\mindcanvas_tests.exe" -o "%ROOT%\artifacts\qt-tests-windows.txt",txt
if errorlevel 1 goto :failed
findstr /C:"Totals:" "%ROOT%\artifacts\qt-tests-windows.txt" | findstr /C:" 0 failed" >nul
if errorlevel 1 goto :failed
findstr /C:"Finished testing" "%ROOT%\artifacts\qt-tests-windows.txt" >nul
if errorlevel 1 goto :failed
"%ROOT%\build-mindcanvas\release\MindCanvas.exe" --smoke-test "%ROOT%\artifacts\smoke-windows"
if errorlevel 1 goto :failed
popd
echo All tests passed. Results: %ROOT%\artifacts\qt-tests-windows.txt
exit /b 0

:failed
popd
echo Build or verification failed. See the output above and artifacts for details.
exit /b 1
