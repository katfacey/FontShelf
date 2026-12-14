@echo off
setlocal
cd /d "%~dp0"
if not defined VSCMD_VER (
  for /f "usebackq tokens=*" %%v in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%v\VC\Auxiliary\Build\vcvars64.bat"
)
cl /nologo /c /O1 /MT /EHsc /std:c++17 /utf-8 windows.cpp || exit /b 1
rustc --edition 2021 -C opt-level=z -C panic=abort -C target-feature=+crt-static -C link-arg=windows.obj main.rs -o FontShelf.exe
exit /b %errorlevel%
