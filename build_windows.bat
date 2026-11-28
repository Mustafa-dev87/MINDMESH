@echo off
setlocal
where cmake >nul 2>nul
if errorlevel 1 (
  echo CMake was not found. Install CMake and add it to PATH.
  exit /b 1
)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DMINDMESH_BUILD_TESTS=ON
if errorlevel 1 exit /b 1
cmake --build build --config Release --parallel
if errorlevel 1 exit /b 1
ctest --test-dir build -C Release --output-on-failure
if errorlevel 1 exit /b 1
echo MINDMESH build and tests completed successfully.
echo Note: SQLite3 development files must be available to CMake.
endlocal
