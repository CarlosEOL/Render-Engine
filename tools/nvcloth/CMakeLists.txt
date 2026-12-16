cmake_minimum_required(VERSION 3.20)
project(NvClothRenderer LANGUAGES CXX)

# Only the solver and its DirectCompute and CPU backends.
set(sdk "${NVCLOTH_SOURCE}/NvCloth")
set(px "${NVCLOTH_SOURCE}/PxShared")
set(dx "${sdk}/src/dx")
file(GLOB core "${sdk}/src/*.cpp" "${dx}/*.cpp")

# NvCloth 1.1.6 reads accelerations as float4s but launches four writers
# per particle. This races writes and reads into adjacent crew members.
# Patch only the build copy, retaining both synchronization barriers.
set(kernel "${dx}/DxSolverKernel.hlsl")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${kernel}")
file(READ "${kernel}" shader)
function(fix_kernel before after)
    string(FIND "${shader}" "${before}" pos)
    if(pos EQUAL -1)
        message(FATAL_ERROR "Unexpected NvCloth kernel. Check the pinned SDK revision.")
    endif()
    string(REPLACE "${before}" "${after}" shader "${shader}")
    set(shader "${shader}" PARENT_SCOPE)
endfunction()
fix_kernel(" // looping with 4 instead of 1 thread per particle" "")
fix_kernel("~threadIdx & 0x3 ? gFrameData.mIterDt * gFrameData.mIterDt : 0.0f" "gFrameData.mIterDt * gFrameData.mIterDt")
fix_kernel("gClothData.mNumParticles * 4;" "gClothData.mNumParticles;")
fix_kernel("curParticles.get(i / 4)" "curParticles.get(i)")
fix_kernel("curParticles.set(i / 4, curPos)" "curParticles.set(i, curPos)")
set(out "${CMAKE_CURRENT_BINARY_DIR}/dx")
file(CONFIGURE OUTPUT "${out}/DxSolverKernel.hlsl" CONTENT "${shader}" @ONLY)
find_program(FXC fxc HINTS
    "[HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows Kits\\Installed Roots;KitsRoot10]/bin/${CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION}/x64"
    REQUIRED)
add_custom_command(OUTPUT "${out}/DxSolverKernelBlob.h"
    COMMAND "${FXC}" /nologo /T cs_5_0 /E main /O3
        /I "${dx}" /Vn gDxSolverKernel /Fh "${out}/DxSolverKernelBlob.h" "${out}/DxSolverKernel.hlsl"
    DEPENDS "${out}/DxSolverKernel.hlsl" "${dx}/DxClothData.h" "${dx}/DxSortKernel.inc" VERBATIM)
# The quoted blob include in DxFactory resolves from the source file's own
# directory first. Compile the factory beside the generated shader instead.
list(REMOVE_ITEM core "${dx}/DxFactory.cpp")
configure_file("${dx}/DxFactory.cpp" "${out}/DxFactory.cpp" COPYONLY)
set_source_files_properties("${out}/DxFactory.cpp" PROPERTIES INCLUDE_DIRECTORIES "${dx}")
add_library(NvCloth_x64 STATIC ${core} "${out}/DxFactory.cpp" "${out}/DxSolverKernelBlob.h"
    "${sdk}/include/NvCloth/ps/PsAllocator.cpp"
    "${sdk}/src/ps/windows/PsWindowsAtomic.cpp"
    "${sdk}/src/avx/SwSolveConstraints.cpp")
set_source_files_properties("${sdk}/src/avx/SwSolveConstraints.cpp"
    PROPERTIES COMPILE_OPTIONS /arch:AVX)
target_include_directories(NvCloth_x64 PRIVATE compat "${sdk}/include" "${sdk}/src"
    "${sdk}/include/NvCloth" "${px}/include" "${px}/src/foundation/include")
target_compile_definitions(NvCloth_x64 PRIVATE
    NV_CLOTH_IMPORT= NV_CLOTH_ENABLE_DX11=1 NV_CLOTH_ENABLE_CUDA=0)
target_compile_options(NvCloth_x64 PRIVATE /MP4)
install(TARGETS NvCloth_x64 ARCHIVE DESTINATION lib)
