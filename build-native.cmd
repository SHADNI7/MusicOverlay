@echo off
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1
set "P=%~dp0"
if not defined MUSICOVERLAY_OBS_SDK exit /b 2
set "S=%MUSICOVERLAY_OBS_SDK%"
set "Q=%S%\qt6\include"
if not exist "%P%native-build" mkdir "%P%native-build"
cl.exe /nologo /std:c++20 /Zc:__cplusplus /EHsc /utf-8 /O2 /MD /LD /DWIN32_LEAN_AND_MEAN /DNOMINMAX /DQT_NO_DEBUG /I"%P%native\third_party" /I"%S%" /I"%S%\obs-studio-33.0.3\libobs" /I"%S%\obs-studio-33.0.3\frontend\api" /I"%Q%" /I"%Q%\QtCore" /I"%Q%\QtGui" /I"%Q%\QtWidgets" /I"%Q%\QtNetwork" /Fo"%P%native-build\music-overlay-native.obj" "%P%native\src\music-overlay-native.cpp" /link /NOLOGO /MACHINE:X64 /OUT:"%P%native-build\music-overlay-native.dll" /IMPLIB:"%P%native-build\music-overlay-native.lib" "%S%\obs.lib" "%S%\obs-frontend-api.lib" "%S%\qt6\lib\Qt6Core.lib" "%S%\qt6\lib\Qt6Gui.lib" "%S%\qt6\lib\Qt6Widgets.lib" "%S%\qt6\lib\Qt6Network.lib" user32.lib ws2_32.lib
exit /b %errorlevel%
