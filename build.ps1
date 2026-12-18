param([string]$Lvgl="$PSScriptRoot/third_party/lvgl", [string]$Cjson="$PSScriptRoot/third_party/cJSON")
$ErrorActionPreference='Stop'
$env:Path="C:\msys64\ucrt64\bin;$env:Path;C:\Program Files\Git\ucrt64\bin"
Set-Location $PSScriptRoot
cmake -S . -B build -G Ninja "-DLVGL_DIR=$Lvgl" "-DCJSON_DIR=$Cjson" -DCMAKE_BUILD_TYPE=Release "-DCURL_DLL=C:/Program Files/Git/ucrt64/bin/libcurl-openssl-4.dll" -DCONFIG_LV_BUILD_DEMOS=OFF -DCONFIG_LV_BUILD_EXAMPLES=OFF -DCONFIG_LV_USE_THORVG=OFF -DCONFIG_LV_USE_THORVG_INTERNAL=OFF
if ($LASTEXITCODE) { exit $LASTEXITCODE }
cmake --build build -j 8
if ($LASTEXITCODE) { exit $LASTEXITCODE }
ctest --test-dir build --output-on-failure
exit $LASTEXITCODE
