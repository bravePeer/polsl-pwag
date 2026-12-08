1. Install C++ compiler using MSYS2
    - in UCRT64 console `pacman -S mingw-w64-ucrt-x86_64-gcc`
2. Install VulkanSDK
3. Install vcpkg and following packages
    - `vcpkg install glfw3`
    - `vcpkg install glm`
    - `vcpkg install shader-slang`
4. Install Ninja
5. Install CMake
6. Set environment variables:
    - `VCPKG_ROOT` e.g. `VCPKG_ROOT=C:/vcpkg`
    - `MSYS2_ROOT` e.g. `MSYS2=C:/msys64`
7. To configure project run (or use VS Code command):
    `cmake --preset Debug`
8. To build project run (or use VS Code command):
    `cmake --build build`