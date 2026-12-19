@echo off
echo Turn off Start with Windows and exit Qxndelle first.
choice /m "Remove Qxndelle Desktop registration for your account"
if errorlevel 2 exit /b
powershell.exe -NoProfile -Command "$ErrorActionPreference='Stop'; $name='Qxndelle Desktop - '+[Security.Principal.WindowsIdentity]::GetCurrent().User.Value; Get-ScheduledTask -TaskName $name -ErrorAction SilentlyContinue | Unregister-ScheduledTask -Confirm:$false; Get-AppxPackage -Name Qxndelle.Desktop.Direct | Remove-AppxPackage"
if errorlevel 1 pause
