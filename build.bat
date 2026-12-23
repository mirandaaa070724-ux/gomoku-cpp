@echo off
setlocal
cd /d "%~dp0"
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS (
  echo Install Visual Studio 2022 with Desktop development with C++.
  exit /b 1
)
call "%VS%\Common7\Tools\VsDevCmd.bat" -arch=x64 -no_logo || exit /b 1
msbuild Gomoku.vcxproj /nologo /v:minimal /p:Configuration=Release /p:Platform=x64 || exit /b 1
cl /nologo /EHsc /std:c++17 /utf-8 /W4 /MT /Fo:build\ /Fe:build\tests.exe tests\tests.cpp core\Game.cpp core\Protocol.cpp core\Session.cpp || exit /b 1
build\tests.exe
