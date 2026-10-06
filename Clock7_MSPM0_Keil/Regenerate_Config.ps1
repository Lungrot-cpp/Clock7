$ErrorActionPreference = 'Stop'
$sysconfigCli = 'D:\Ti\sysconfig_1.25.0\sysconfig_cli.bat'
$productFile = 'D:\Ti\mspm0_sdk_2_08_00_03\.metadata\product.json'
$configDir = Join-Path $PSScriptRoot 'Config'
& $sysconfigCli -o $configDir -s $productFile --compiler keil (Join-Path $configDir 'config.syscfg')
if ($LASTEXITCODE -ne 0) { throw 'SysConfig failed. Review pin conflicts before building.' }
