<#
.SYNOPSIS
    Build all CK-LAB SafeHub CH32V003F4P6 companion firmware images on Windows.
.EXAMPLE
    .\build.ps1
    .\build.ps1 -Board SAFEHUB_ISO480_CN -ExtraFlags "-DDISABLE_IWDG"
#>
param(
    [ValidateSet("ALL", "SAFEHUB_5G", "SAFEHUB_ISO480", "SAFEHUB_ISO480_CN")]
    [string]$Board = "ALL",
    [string]$GccPath = "",
    [string]$ExtraFlags = ""
)

$ErrorActionPreference = "Stop"
$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$buildDir  = Join-Path $scriptDir "build"
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null

function Find-RiscvGcc {
    if ($GccPath -and (Test-Path $GccPath)) { return $GccPath }
    foreach ($name in @("riscv-none-elf-gcc", "riscv-none-embed-gcc", "riscv64-unknown-elf-gcc", "riscv32-unknown-elf-gcc", "riscv32-esp-elf-gcc")) {
        $cmd = Get-Command $name -ErrorAction SilentlyContinue
        if ($cmd) { return $cmd.Source }
    }
    # Check common Windows install locations (MounRiver Studio, Arduino ESP32, xPack, PlatformIO)
    $searchRoots = @(
        "$env:LOCALAPPDATA\Arduino15\packages\esp32\tools\esp-rv32",
        "$env:USERPROFILE\.platformio\packages\toolchain-riscv",
        "C:\MounRiver"
    )
    foreach ($root in $searchRoots) {
        if (Test-Path $root) {
            $hit = Get-ChildItem $root -Recurse -Filter "riscv*-gcc.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
            if ($hit) { return $hit.FullName }
        }
    }
    throw "No RISC-V GCC toolchain found. Install xPack riscv-none-elf-gcc, MounRiver Studio, or pass -GccPath."
}

$gcc = Find-RiscvGcc
$binDir = Split-Path -Parent $gcc
$prefix = (Split-Path -Leaf $gcc) -replace 'gcc\.exe$', ''
$objcopy = Join-Path $binDir "${prefix}objcopy.exe"
$objdump = Join-Path $binDir "${prefix}objdump.exe"
$size    = Join-Path $binDir "${prefix}size.exe"

Write-Host "Using toolchain: $gcc" -ForegroundColor Cyan
& $gcc --version | Select-Object -First 1

$targets = if ($Board -eq "ALL") { @("SAFEHUB_5G", "SAFEHUB_ISO480", "SAFEHUB_ISO480_CN") } else { @($Board) }

foreach ($b in $targets) {
    $slug = $b.ToLower()
    $elf  = Join-Path $buildDir "$slug.elf"
    $bin  = Join-Path $buildDir "$slug.bin"
    $hex  = Join-Path $buildDir "$slug.hex"
    $lst  = Join-Path $buildDir "$slug.lst"
    $map  = Join-Path $buildDir "$slug.map"

    $argsList = @(
        "-march=rv32ec_zicsr", "-mabi=ilp32e", "-msmall-data-limit=8",
        "-Os", "-g", "-Wall", "-Wextra", "-Werror", "-std=c11",
        "-ffunction-sections", "-fdata-sections", "-fno-builtin",
        "-nostdlib", "-nostartfiles",
        "-I$scriptDir\include",
        "-DBOARD_$b"
    )
    if ($ExtraFlags) {
        $argsList += ($ExtraFlags -split '\s+' | Where-Object { $_ })
    }
    $argsList += @(
        "$scriptDir\src\startup_ch32v003.S",
        "$scriptDir\src\drivers.c",
        "$scriptDir\src\main.c",
        "-T$scriptDir\ld\ch32v003f4p6.ld",
        "-Wl,--gc-sections",
        "-Wl,-Map=$map",
        "-o", $elf
    )

    Write-Host "`n--- Building $b ---" -ForegroundColor Yellow
    & $gcc @argsList
    if ($LASTEXITCODE -ne 0) { throw "Compilation failed for $b (exit $LASTEXITCODE)" }

    & $objcopy -O binary $elf $bin
    if ($LASTEXITCODE -ne 0) { throw "objcopy .bin failed for $b" }

    & $objcopy -O ihex --change-addresses 0x08000000 $elf $hex
    if ($LASTEXITCODE -ne 0) { throw "objcopy .hex failed for $b" }

    & $objdump -d -S $elf | Set-Content -Path $lst -Encoding UTF8

    & $size $elf
    $binBytes = (Get-Item $bin).Length
    Write-Host "OK: $bin ($binBytes bytes / 16384 bytes Flash)" -ForegroundColor Green
}
