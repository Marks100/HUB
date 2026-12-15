@echo off
REM ==================================================================================================
REM Batch file to run list_git_changes.rb Ruby script with --revert by default
REM Usage: list_git_changes.bat [options]
REM ==================================================================================================

REM Set up paths only (no ConEmu launch)
call "%~dp0..\BuildEnv\xBuildEnv\setup_paths.bat"

REM Save current directory and change to repository root
pushd "%~dp0.."

REM Run the Ruby script from repository root
ruby "scripts\list_git_changes.rb" --revert %*

REM Return to original directory
popd
