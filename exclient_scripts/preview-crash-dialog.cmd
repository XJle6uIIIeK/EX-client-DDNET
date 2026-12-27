@echo off
setlocal

set "EX_PREVIEW_BUILD_DIR=%~1"
if not defined EX_PREVIEW_BUILD_DIR set "EX_PREVIEW_BUILD_DIR=cmake-build-fast"
set "EX_PREVIEW_TYPE=%~2"
if not defined EX_PREVIEW_TYPE set "EX_PREVIEW_TYPE=graphics"
set "EX_PREVIEW_CLIENT=%~dp0..\%EX_PREVIEW_BUILD_DIR%\DDNet.exe"

if not exist "%EX_PREVIEW_CLIENT%" (
	echo Preview client not found: "%EX_PREVIEW_CLIENT%"
	echo Build it first with exclient_scripts\cmake-windows.cmd --build %EX_PREVIEW_BUILD_DIR% --target game-client -j 8
	exit /b 1
)

"%EX_PREVIEW_CLIENT%" --ex-preview-crash-dialog "%EX_PREVIEW_TYPE%"
exit /b %errorlevel%
