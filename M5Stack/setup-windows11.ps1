Write-Host "Checking local tools for M5Stack development..." -ForegroundColor Cyan

$checks = @(
  @{ Name = "VS Code"; Command = "code --version" },
  @{ Name = "Python"; Command = "py --version" },
  @{ Name = "Git"; Command = "git --version" }
)

foreach ($check in $checks) {
  Write-Host ""
  Write-Host ("[{0}]" -f $check.Name) -ForegroundColor Yellow
  try {
    Invoke-Expression $check.Command | Select-Object -First 1
  } catch {
    Write-Host "Not found" -ForegroundColor Red
  }
}

Write-Host ""
Write-Host "Recommended next actions:" -ForegroundColor Cyan
Write-Host "1. Open the M5Stack folder in VS Code."
Write-Host "2. Confirm PlatformIO extension is enabled."
Write-Host "3. Select the correct board in platformio.ini."
Write-Host "4. Connect the device and confirm a COM port appears in Device Manager."
Write-Host "5. Build and upload the sample app."
