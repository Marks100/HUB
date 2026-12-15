@echo off
rem Installs the pinned VS Code extensions (.vscode\extensions.txt) into the portable VS Code's data folder (data, next to Code.exe) if VS Code does not list them, then opens the HUB workspace.
rem Run by the build environment at startup, or on its own:  launch_vscode [folder, file or other VS Code arguments]
setlocal

rem Code.exe comes from the build environment's PATH (setup_paths.bat), which decides the VS Code version.
rem Always run setup_paths.bat, whether started from the build environment or on its own (setlocal keeps the changes out of the caller's shell).
rem It takes the project root (PTLD) as two levels up from the current folder, so it must run from BuildEnv\xBuildEnv.
pushd "%~dp0..\BuildEnv\xBuildEnv" || exit /b 1
rem (.\ because cmd does not search the current folder for a bare name when NoDefaultCurrentDirectoryInExePath is set)
call .\setup_paths.bat
popd
set "CODE_EXE="
for %%I in (Code.exe) do set "CODE_EXE=%%~$PATH:I"
if not defined CODE_EXE (
  echo ERROR: Code.exe is not on PATH, even after running BuildEnv\xBuildEnv\setup_paths.bat.
  exit /b 1
)
if not exist "%CODE_EXE%" (
  echo ERROR: Code.exe not found at %CODE_EXE%
  exit /b 1
)
for %%I in ("%CODE_EXE%") do set "VSC_DIR=%%~dpI"

rem This is a portable VS Code: the data folder next to Code.exe holds the settings (user-data) and the extensions (extensions).
rem Both are passed explicitly (VSC_ARGS, on every call below) so VS Code never falls back to %APPDATA% or %USERPROFILE%\.vscode.
set "VSC_DATA=%VSC_DIR%data"
if not exist "%VSC_DATA%" (
  echo Creating %VSC_DATA%
  mkdir "%VSC_DATA%" || exit /b 1
)
set "VSC_EXT=%VSC_DATA%\extensions"
set "VSC_USER=%VSC_DATA%\user-data"
set VSC_ARGS=--extensions-dir "%VSC_EXT%" --user-data-dir "%VSC_USER%"

rem The bin\code*.cmd wrappers do not work in this build (code.cmd is missing, code-insiders.cmd wants "Code - Insiders.exe"),
rem so run the VS Code command line the way the wrappers do: Code.exe as node, running <build folder>\resources\app\out\cli.js
set "VSC_CLI="
for /d %%D in ("%VSC_DIR%*") do if exist "%%D\resources\app\out\cli.js" set "VSC_CLI=%%D\resources\app\out\cli.js"
if not defined VSC_CLI (
  echo ERROR: resources\app\out\cli.js not found under %VSC_DIR%
  exit /b 1
)

set "EXT_LIST=%~dp0..\.vscode\extensions.txt"
set "LISTED=%TEMP%\hub_vscode_extensions.txt"

rem VS Code only loads the extensions registered in extensions\extensions.json, and it does not rebuild that file from the folders (1.150 writes [] and loads nothing).
rem So ask VS Code which extensions it has, and install the ones in the list that it does not (any version: VS Code may update them, and people may install their own).
rem VS Code writes the list with bare LF line endings, which findstr /x cannot match, so convert it to CRLF with find /v ""
call :vsc --list-extensions > "%LISTED%.lf"
"%SystemRoot%\System32\find.exe" /v "" < "%LISTED%.lf" > "%LISTED%"
for /f "usebackq eol=# tokens=1,2 delims=@" %%A in ("%EXT_LIST%") do (
  call :has_extension %%A
  if not defined FOUND (
    echo Installing %%A@%%B
    call :vsc --install-extension %%A@%%B --force || echo WARNING: could not install %%A@%%B
  )
)
del "%LISTED%" "%LISTED%.lf" 2>nul

for %%I in ("%~dp0..\.vscode\HUB.code-workspace") do set "WORKSPACE=%%~fI"
set "TARGET=%*"
if not defined TARGET set TARGET="%WORKSPACE%"
start "" "%CODE_EXE%" %VSC_ARGS% %TARGET%
exit /b 0

:vsc
rem Runs the VS Code command line on the portable data folder. setlocal keeps ELECTRON_RUN_AS_NODE out of the VS Code started later.
setlocal
set "VSCODE_DEV="
set "ELECTRON_RUN_AS_NODE=1"
"%CODE_EXE%" "%VSC_CLI%" %* %VSC_ARGS%
exit /b %errorlevel%

:has_extension
rem Sets FOUND when VS Code lists the extension id (whole line, any case).
set "FOUND="
findstr /i /x /c:"%1" "%LISTED%" >nul && set "FOUND=1"
exit /b 0
