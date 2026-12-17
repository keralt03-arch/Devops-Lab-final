@echo off
setlocal
set "PROJECT=%~dp0..\Ascension.uproject"
set "OUT_DIR=%~dp0..\PackagedDemo"
set "UAT=C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\RunUAT.bat"
echo Packaging standalone Windows build of Ascension into "%OUT_DIR%\Windows" ...
call "%UAT%" BuildCookRun -project="%PROJECT%" -noP4 -platform=Win64 -clientconfig=Development -cook -allmaps -build -stage -pak -archive -archivedirectory="%OUT_DIR%"
echo.
echo Done! Copy "%OUT_DIR%\Windows" to a USB drive or Google Drive for your friend's laptop.
pause
