# The libraries of Aurora for Windows: all of them go into the program, which then needs nothing that Windows 10 does not have. extern/CMakeLists.txt includes this.
set(BUILD_SHARED_LIBS OFF)
set(AURORA_SDL3_PROVIDER vendor CACHE STRING "" FORCE)
set(AURORA_SDL3_LINKAGE static CACHE STRING "" FORCE)

# Dawn, built once for all builds of this user: half an hour on a busy computer, 1.5 GB while it is built, 60 MB afterwards.
set(DAWN_REV 1155e0ed531126f33a1279afa029349651ca1c93)      # AURORA_DAWN_REF in Aurora's cmake/AuroraDependencyVersions.cmake
set(DAWN_SHA256 d0d291936d02a56b3b7e92e84e8b8c71db04a9c9e2b3a41cc6d7540cf13b4167)
set(options -DCMAKE_SYSTEM_NAME=${CMAKE_SYSTEM_NAME} -DCMAKE_SYSTEM_PROCESSOR=${CMAKE_SYSTEM_PROCESSOR} -DCMAKE_C_COMPILER=${CMAKE_C_COMPILER} -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER})
if(CCACHE)
  list(APPEND options -DCMAKE_C_COMPILER_LAUNCHER=${CCACHE} -DCMAKE_CXX_COMPILER_LAUNCHER=${CCACHE})
endif()
set(JIBOLBA_DEPENDENCY_KEY "${CMAKE_SYSTEM_PROCESSOR} ${CMAKE_CXX_COMPILER_VERSION}")
foreach(file build_dawn.sh ../patches/dawn/0001-mingw.patch windows/DXProgrammableCapture.h)
  file(SHA256 ${CMAKE_CURRENT_LIST_DIR}/${file} sum)
  string(APPEND JIBOLBA_DEPENDENCY_KEY " ${sum}")
endforeach()
message(STATUS "Dawn for Windows: built from its sources if this computer does not have it yet, which takes a while")
jibolba_dependency(dawn_mingw https://github.com/encounter/dawn/archive/${DAWN_REV}.tar.gz SHA256=${DAWN_SHA256} dawn
  sh ${CMAKE_CURRENT_LIST_DIR}/build_dawn.sh ${CMAKE_CURRENT_LIST_DIR}/../patches/dawn/0001-mingw.patch ${CMAKE_CURRENT_LIST_DIR}/windows ${options})
unset(JIBOLBA_DEPENDENCY_KEY)
add_library(dawn::webgpu_dawn STATIC IMPORTED GLOBAL)
# onecore last: it has the names of the others, too, but under names of DLLs that older versions of Windows lack.
set_target_properties(dawn::webgpu_dawn PROPERTIES IMPORTED_LOCATION ${dawn}/built/lib/libwebgpu_dawn.a INTERFACE_INCLUDE_DIRECTORIES ${dawn}/built/include
  INTERFACE_LINK_LIBRARIES "dbghelp;dxguid;user32;advapi32;ole32;cfgmgr32;kernel32;onecore")
set(Dawn_FOUND TRUE)
set(AURORA_DAWN_PROVIDER system CACHE STRING "" FORCE)

# Behind add_subdirectory of Aurora: what it says for MSVC.
function(jibolba_aurora_for_mingw)
  foreach(target aurora_core aurora_os)
    target_include_directories(${target} BEFORE PRIVATE ${CMAKE_SOURCE_DIR}/extern/windows)
  endforeach()
  foreach(property LINK_LIBRARIES INTERFACE_LINK_LIBRARIES)
    get_target_property(libraries aurora_core ${property})
    list(TRANSFORM libraries REPLACE "comsuppw\\.lib" "oleaut32")       # in mingw a part of the headers
    list(TRANSFORM libraries REPLACE "DXGI\\.lib" "dxgi")
    list(TRANSFORM libraries REPLACE "(wbemuuid|ntdll)\\.lib" "\\1")
    set_target_properties(aurora_core PROPERTIES ${property} "${libraries}")
  endforeach()
endfunction()
