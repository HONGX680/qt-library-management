# 本机直连编译脚本（备用）。
#
# 正常的构建方式仍然是：
#   cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=C:/Qt/6.12.0/mingw_64
#   cmake --build build
#
# 本脚本用 g++ 直接编译，供 CMake / Ninja 在本机不可用时自测使用。
# 用法：pwsh -File tools/build-local.ps1 [-Run]

param(
    [switch]$Run
)

$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$qt = 'C:/Qt/6.12.0/mingw_64'
$mingw = 'C:\Qt\Tools\mingw1310_64\bin'
$gxx = "$mingw\g++.exe"
$moc = "$qt/bin/moc.exe"

$env:PATH = "$mingw;$qt/bin;" + $env:PATH

$build = Join-Path $root 'build-local'
New-Item -ItemType Directory -Force -Path $build | Out-Null

$includes = @(
    "-I$root/src",
    "-I$qt/include",
    "-I$qt/include/QtCore",
    "-I$qt/include/QtGui",
    "-I$qt/include/QtWidgets",
    "-I$qt/include/QtSql",
    "-I$qt/include/QtTest"
)

$defines = @(
    '-DQT_WIDGETS_LIB', '-DQT_GUI_LIB', '-DQT_CORE_LIB', '-DQT_SQL_LIB', '-DQT_TESTLIB_LIB',
    '-DUNICODE', '-D_UNICODE', '-DQT_NO_DEBUG'
)

$schemaHeader = Join-Path $build 'catalog_test_config.h'
$schemaPath = ($root -replace '\\', '/') + '/db/schema.sql'
@"
#pragma once
#define CATALOG_SCHEMA_FILE "$schemaPath"
"@ | Set-Content -Path $schemaHeader -Encoding ascii

$commonFlags = @('-std=c++17', '-O1', '-g', '-Wall', '-Wextra') + $defines + $includes

function Invoke-Step {
    param([string]$Label, [scriptblock]$Action)
    Write-Host "==> $Label"
    & $Action
    if ($LASTEXITCODE -ne 0) {
        throw "步骤失败：$Label (exit $LASTEXITCODE)"
    }
}

$sources = @(
    'src/common/session.cpp',
    'src/catalog/book_service.cpp',
    'src/catalog/book_dialog.cpp',
    'src/catalog/admin_catalog_page.cpp',
    'src/catalog/admin_loan_page.cpp'
)

$objects = @()
foreach ($src in $sources) {
    $obj = Join-Path $build ((Split-Path $src -Leaf) -replace '\.cpp$', '.o')
    Invoke-Step "compile $src" { & $gxx @commonFlags -c (Join-Path $root $src) -o $obj }
    $objects += $obj
}

# Q_OBJECT 头文件生成 moc 代码后一起编译。
$mocTargets = @(
    @{ Header = 'src/catalog/book_dialog.h'; Out = 'moc_book_dialog.cpp' },
    @{ Header = 'src/catalog/admin_catalog_page.h'; Out = 'moc_admin_catalog_page.cpp' },
    @{ Header = 'src/catalog/admin_loan_page.h'; Out = 'moc_admin_loan_page.cpp' }
)
foreach ($target in $mocTargets) {
    $out = Join-Path $build $target.Out
    Invoke-Step "moc $($target.Header)" {
        & $moc "-I$root/src" (Join-Path $root $target.Header) -o $out
    }
    $obj = $out -replace '\.cpp$', '.o'
    Invoke-Step "compile $($target.Out)" { & $gxx @commonFlags -c $out -o $obj }
    $objects += $obj
}

$libs = @(
    "-L$qt/lib",
    '-lQt6Widgets', '-lQt6Gui', '-lQt6Core', '-lQt6Sql', '-lQt6Test',
    '-lmingw32', '-lmingwex', '-lmsvcrt', '-ladvapi32', '-lshell32',
    '-luser32', '-lkernel32', '-lole32', '-loleaut32', '-luuid', '-lws2_32'
)

$catalogLib = Join-Path $build 'catalog_core.a'
Invoke-Step 'archive catalog_core' { & "$mingw\ar.exe" rcs $catalogLib @objects }

function Build-Executable {
    param([string]$Name, [string]$Source, [switch]$ExtraMoc)

    $extra = @("-I$build", '-include', $schemaHeader)
    $obj = Join-Path $build ($Name + '.o')

    # 测试文件内联 Q_OBJECT 时，moc 生成 <名字>.moc，由源文件 #include 进来，不再单独编译。
    if ($ExtraMoc) {
        $mocFile = Join-Path $build ($Name + '.moc')
        Invoke-Step "moc $Source" { & $moc "-I$root/src" "-I$root/tests" (Join-Path $root $Source) -o $mocFile }
    }

    Invoke-Step "compile $Source" { & $gxx @commonFlags @extra -c (Join-Path $root $Source) -o $obj }

    $exe = Join-Path $build ($Name + '.exe')
    Invoke-Step "link $Name" { & $gxx $obj $catalogLib @libs -o $exe }
    return $exe
}

$testExe = Build-Executable -Name 'tst_catalog' -Source 'tests/tst_catalog.cpp' -ExtraMoc
$uiExe = Build-Executable -Name 'tst_catalog_ui' -Source 'tests/tst_catalog_ui.cpp' -ExtraMoc
$demoExe = Build-Executable -Name 'catalog_demo' -Source 'tests/demo_app/main.cpp'

Write-Host "构建完成：$testExe / $uiExe / $demoExe"

if ($Run) {
    $env:QT_QPA_PLATFORM = 'offscreen'
    Invoke-Step 'run tst_catalog' { & $testExe }
    Invoke-Step 'run tst_catalog_ui' { & $uiExe }
}
