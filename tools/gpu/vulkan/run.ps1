# The `--accel` offload on Vulkan on Windows (ADR 1496, std.gpu.60): the PowerShell twin of run.sh. Every offload and
# `gpu.Vec` test case is built with `--accel` (`--accel=marked` for the marked one), run on this machine's Vulkan device
# (`vulkan-1.dll`, any AMD, NVIDIA or Intel driver), and must print its golden and run at least one kernel on the GPU.
# With the Vulkan SDK installed (`VULKAN_SDK`), the runs go through the Khronos validation layer (core,
# synchronization and the AMD best-practice checks) and any VUID or SYNC message fails the run.
#   tools\gpu\vulkan\run.ps1      from the repository root
$ErrorActionPreference = 'Continue'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
Set-Location $root
$ail = Join-Path $root 'ail.ps1'
$work = Join-Path $env:TEMP "ail-vk-$PID"
New-Item -ItemType Directory -Force -Path $work | Out-Null
$layer = $false
if ($env:VULKAN_SDK -and (Test-Path (Join-Path $env:VULKAN_SDK 'Bin\VkLayer_khronos_validation.json'))) { $layer = $true }
$log = Join-Path $work 'vk.log'
$settings = Join-Path $work 'vk_layer_settings.txt'
@(
    'khronos_validation.debug_action = VK_DBG_LAYER_ACTION_LOG_MSG',
    'khronos_validation.report_flags = error,warn',
    "khronos_validation.log_filename = $($log -replace '\\', '/')",
    'khronos_validation.enables = VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT,VK_VALIDATION_FEATURE_ENABLE_BEST_PRACTICES_EXT,VALIDATION_CHECK_ENABLE_VENDOR_SPECIFIC_AMD'
) | Set-Content -Path $settings -Encoding ascii
$fail = $false
$tests = 'gpu_offload_fallback', 'gpu_offload_int', 'gpu_offload_kept_stale', 'gpu_offload_mapped', 'gpu_offload_marked',
    'gpu_vec_free', 'gpu_vec_read', 'gpu_vec_small'
foreach ($t in $tests) {
    $env:AIL_ACCEL = if ($t -eq 'gpu_offload_marked') { 'marked' } else { '1' }
    $exe = Join-Path $work "$t.exe"
    & powershell -NoProfile -ExecutionPolicy Bypass -File $ail build "tests/cases/$t.ail" -o ($exe -replace '\\', '/') *> (Join-Path $work "$t.build")
    Remove-Item Env:AIL_ACCEL
    if ($LASTEXITCODE -ne 0 -or -not (Test-Path $exe)) { "FAIL ${t}: does not build"; $fail = $true; continue }
    if (Test-Path $log) { Remove-Item $log }
    $env:AIL_PAR_LOG = '1'
    $env:AIL_GPU = 'vulkan'
    if ($layer) { $env:VK_INSTANCE_LAYERS = 'VK_LAYER_KHRONOS_validation'; $env:VK_LAYER_SETTINGS_PATH = $settings }
    & $exe > (Join-Path $work "$t.out") 2> (Join-Path $work "$t.err")
    Remove-Item Env:AIL_PAR_LOG
    Remove-Item Env:AIL_GPU
    if ($layer) { Remove-Item Env:VK_INSTANCE_LAYERS; Remove-Item Env:VK_LAYER_SETTINGS_PATH }
    $got = (Get-Content (Join-Path $work "$t.out") -Raw) -replace "`r", ''
    $want = (Get-Content "tests/cases/$t.out" -Raw) -replace "`r", ''
    $gpu = @(Select-String -Path (Join-Path $work "$t.err") -Pattern 'the GPU').Count
    if ($got -ne $want) { "FAIL ${t}: output differs"; $fail = $true }
    elseif ($gpu -eq 0) { "FAIL ${t}: no kernel ran on the GPU"; Get-Content (Join-Path $work "$t.err") | Select-Object -First 5; $fail = $true }
    elseif ((Test-Path $log) -and (Select-String -Path $log -Pattern 'VUID|SYNC-' -Quiet)) {
        "FAIL ${t}: the validation layer reported"; Select-String -Path $log -Pattern 'VUID|SYNC-' | Select-Object -First 5; $fail = $true
    }
    else { "ok   $t ($gpu on the GPU)" }
}
if (-not $layer) { 'note: no Vulkan SDK validation layer; the runs were not validated' }
if ($fail) { 'VULKAN OFFLOAD RED'; exit 1 }
'VULKAN OFFLOAD GREEN'
