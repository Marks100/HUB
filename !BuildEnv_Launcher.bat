@echo off
REM Simple launcher for BuildEnv
REM Author: MS
REM Date: 2025-12-11

echo Starting Build Environment...
REM Run from the project's own BuildEnv/xBuildEnv: setup_paths.bat takes the project root (PTLD) as two levels up from here,
REM so this makes PTLD the MaxRx root. Launching xCOMMON_MODULES\BuildEnv\xBuildEnv would make PTLD the xCOMMON_MODULES folder.
cd /d "%~dp0BuildEnv\xBuildEnv"
call BuildEnv.bat
