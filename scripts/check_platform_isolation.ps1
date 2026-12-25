$ErrorActionPreference = "Stop"

$patterns = @(
    '#include\s+[<"]freertos/',
    '#include\s+[<"]esp_',
    '#include\s+[<"]driver/',
    '#include\s+[<"]mqtt_client\.h',
    '#include\s+[<"]nvs_flash\.h',
    '#include\s+[<"]lwip/'
)

$targets = @()
$targets += Get-ChildItem -Recurse -Path "src" -Include "*.c","*.h"
$targets += Get-ChildItem -Recurse -Path "include" -Include "*.h"

$violations = @()
foreach ($file in $targets) {
    foreach ($pat in $patterns) {
        $matches = Select-String -Path $file.FullName -Pattern $pat
        if ($matches) {
            $violations += $matches
        }
    }
}

if ($violations.Count -gt 0) {
    Write-Error "Platform dependency isolation check FAILED. Forbidden includes found:`n$($violations | Out-String)"
    exit 1
}

Write-Host "Platform dependency isolation check PASSED (0 forbidden includes in src/ and include/)."
exit 0
