@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
set "AXR_VS="
pushd "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer" || exit /b 1
for /f "delims=" %%V in ('vswhere.exe -latest -products * -version "[17.0,18.0)" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath') do set "AXR_VS=%%V"
popd
if not defined AXR_VS (
    echo Install Visual Studio 2022 or Build Tools with Desktop development with C++, ATL and a Windows SDK.
    exit /b 1
)
call "%AXR_VS%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 -no_logo
if errorlevel 1 exit /b 1
if not defined AXR_ATL_DIR set "AXR_ATL_DIR=%VCToolsInstallDir%atlmfc"
if not exist "%AXR_ATL_DIR%\include\atlbase.h" if exist "..\toolchain\%VCToolsVersion%\atlmfc\include\atlbase.h" set "AXR_ATL_DIR=%~dp0..\toolchain\%VCToolsVersion%\atlmfc"
if not exist "%AXR_ATL_DIR%\include\atlbase.h" (
    echo Install C++ ATL for v143 x64/x86 in Visual Studio Installer.
    exit /b 1
)
set "MSBUILD=%AXR_VS%\MSBuild\Current\Bin\amd64\MSBuild.exe"
"%MSBUILD%" "SourcesAXR\engine.sln" /t:Restore /p:RestorePackagesConfig=true /p:Configuration=Release /p:Platform=x64 /nologo /v:minimal
if errorlevel 1 exit /b 1
set "CL=/MP2 %CL%"
"%MSBUILD%" "SourcesAXR\Editors\SDK.vcxproj" /m:2 /nr:false /p:Configuration=Release /p:Platform=x64 /p:PreferredToolArchitecture=x64 "/p:ForceImportBeforeCppTargets=%~dp0SourcesAXR\Editors\SDKBuild.props" /nologo /v:minimal
if errorlevel 1 exit /b 1
echo Built AXR SDK in OutputDirectory\Binaries\Release.
if /i not "%~1"=="installer" exit /b 0

if not defined ISCC set "ISCC=%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if not exist "%ISCC%" (
    echo Install Inno Setup 6 or set ISCC to its compiler executable.
    exit /b 1
)
for /d %%D in ("%VCToolsRedistDir%x64\Microsoft.VC*.CRT") do set "AXR_CRT_DIR=%%~fD"
if not exist "%AXR_CRT_DIR%\msvcp140.dll" (
    echo Missing x64 Visual C++ redistributable in the Visual Studio installation.
    exit /b 1
)
"%ISCC%" "%~dp0SourcesAXR\Editors\Installer\AXR-SDK.iss"
exit /b %errorlevel%
