@echo off
setlocal
set "DEST=%APPDATA%\Velvet String Studio\SampleBankV2"
set "TEMPDEST=%APPDATA%\Velvet String Studio\SampleBankV2-installing-%RANDOM%-%RANDOM%"

if exist "%DEST%\Maps\primary.sfz" (
    echo Sample bank is already installed. Close and reopen your audio host.
    pause
    exit /b 0
)
if exist "%DEST%" (
    echo The destination already exists. Rename it before installing again.
    echo %DEST%
    pause
    exit /b 1
)
if not exist "%~dp0SampleBank.zip" (
    echo Extract the downloaded package first. SampleBank.zip was not found.
    pause
    exit /b 1
)
mkdir "%TEMPDEST%" 2>nul
if errorlevel 1 (
    echo Could not create the installation folder.
    pause
    exit /b 1
)
echo Extracting the sample bank. Please wait.
tar -xf "%~dp0SampleBank.zip" -C "%TEMPDEST%"
if errorlevel 1 (
    echo Extraction failed. The temporary folder remains at:
    echo %TEMPDEST%
    pause
    exit /b 1
)
if not exist "%TEMPDEST%\Maps\nylon.sfz" (
    echo The acoustic bank is incomplete.
    pause
    exit /b 1
)
if not exist "%TEMPDEST%\Maps\steel.sfz" (
    echo The acoustic bank is incomplete.
    pause
    exit /b 1
)
if not exist "%TEMPDEST%\Maps\primary.sfz" (
    echo The extracted bank is incomplete. The temporary folder remains at:
    echo %TEMPDEST%
    pause
    exit /b 1
)
move "%TEMPDEST%" "%DEST%" >nul
if errorlevel 1 (
    echo Could not finish installation. The temporary folder remains at:
    echo %TEMPDEST%
    pause
    exit /b 1
)
echo Sample bank installed. Close and reopen your audio host.
pause
exit /b 0
