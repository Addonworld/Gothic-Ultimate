@echo off
rem Buduje silnik gry. Potrzebne: VS 2022 Build Tools (C++), CMake, Ninja i glslangValidator w PATH (np. z Vulkan SDK). CMake sam pobierze DirectXShaderCompiler
set "VSW=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`"%VSW%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat" >nul
where glslangValidator >nul 2>nul || (echo Brakuje glslangValidator w PATH. Jest w Vulkan SDK. & exit /b 1)
cd /d "%~dp0zrodla"
if not exist build\build.ninja cmake -G Ninja -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DTEMPEST_BUILD_VULKAN=OFF %DODATKOWE% || exit /b 1
cmake --build build --target Gothic2Notr %*
