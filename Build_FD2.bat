@echo off
rem FD2 Reboot - builds the playable game into E:\unrealProject\FD2_Play (FrameDragon.exe). Run it again after changes; saves stay.
setlocal
set OUT=E:\unrealProject\FD2_Play
call "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%~dp0FrameDragon.uproject" -noP4 -utf8output -platform=Win64 -clientconfig=Development -build -cook -map=/Engine/Maps/Entry -stage -pak -nodebuginfo -archive -archivedirectory="%~dp0Saved\Packaged"
if errorlevel 1 exit /b 1
robocopy "%~dp0Saved\Packaged\Windows" "%OUT%" /E /R:2 /W:3 /NFL /NDL /NJH /NP
if errorlevel 8 exit /b 1
rem the new pictures, fonts and texts; the files of the original game are not copied, they stay where [FD2] DataDir of Config\DefaultGame.ini says (or in FD2_Play\FrameDragon\FD2Game)
robocopy "%~dp0FD2Data" "%OUT%\FrameDragon\FD2Data" /MIR /R:2 /W:3 /NFL /NDL /NJH /NP
if errorlevel 8 exit /b 1
>"%OUT%\Play_Window.bat" echo start "" "%%~dp0FrameDragon.exe" -windowed -ResX=1600 -ResY=1000
exit /b 0
