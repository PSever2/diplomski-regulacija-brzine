# Prevodi firmware (uz -Upisi ga i upisuje na Nucleo-F411RE).
# -Stm je mapa s HAL i CMSIS bibliotekama, startup datotekom i linker skriptom (vidi README).
param([switch]$Upisi, [string]$Stm = "$PSScriptRoot\..\stm32")

$ErrorActionPreference = "Stop"
$plugini = "C:\ST\STM32CubeIDE_2.1.1\STM32CubeIDE\plugins"
$gcc = (Get-ChildItem $plugini -Directory -Filter "*gnu-tools-for-stm32*" | Select-Object -First 1).FullName + "\tools\bin"
$programator = "C:\Program Files\STMicroelectronics\STM32Cube\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe"

$p = $PSScriptRoot
$stm = $Stm
$izlaz = Join-Path $p "build"
New-Item -ItemType Directory -Force $izlaz | Out-Null

$zast = @("-mcpu=cortex-m4", "-mthumb", "-mfpu=fpv4-sp-d16", "-mfloat-abi=hard",
    "-DSTM32F411xE", "-DUSE_HAL_DRIVER", "-O2", "-g", "-Wall", "-ffunction-sections", "-fdata-sections",
    "-I$p\Inc", "-I$p\sustav", "-I$stm\Drivers\HAL\Inc", "-I$stm\Drivers\CMSIS\Include", "-I$stm\Drivers\CMSIS\Device")

$izvori = @(Get-ChildItem "$p\Src\*.c") + @(Get-ChildItem "$p\sustav\*.c") + @(Get-ChildItem "$stm\Drivers\HAL\Src\*.c") + @(Get-ChildItem "$stm\Startup\*.s")
$obj = @()
foreach ($i in $izvori) {
    $o = Join-Path $izlaz ($i.BaseName + ".o")
    & "$gcc\arm-none-eabi-gcc.exe" @zast -c $i.FullName -o $o
    if ($LASTEXITCODE -ne 0) { throw "Greska u prevodenju: $($i.Name)" }
    $obj += $o
}

$elf = Join-Path $izlaz "pogon.elf"
& "$gcc\arm-none-eabi-gcc.exe" -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard `
    -T "$stm\STM32F411RETX_FLASH.ld" --specs=nano.specs --specs=nosys.specs `
    "-Wl,--gc-sections" "-Wl,-Map=$izlaz\pogon.map" $obj -lm -o $elf
if ($LASTEXITCODE -ne 0) { throw "Greska u povezivanju" }
& "$gcc\arm-none-eabi-size.exe" $elf

if ($Upisi) {
    & $programator -c port=SWD mode=UR -w $elf -v -rst
    if ($LASTEXITCODE -ne 0) { throw "Upisivanje nije uspjelo" }
}