
#
# Vulkan SDK Setup
#

find_package(Vulkan REQUIRED COMPONENTS volk dxc)

get_filename_component(_Vulkan_LIB_DIR ${Vulkan_LIBRARY} DIRECTORY)

message(CHECK_START "Finding volk")
if(Vulkan_volk_FOUND)
    message(CHECK_PASS "Found volk ${Vulkan_volk_LIBRARY}")
else()
    message(CHECK_FAIL "Unable to find volk")
endif()

find_library(SLANG_LIB
        NAMES slang
        HINTS ${_Vulkan_LIB_DIR}
)
message(CHECK_START "Finding slang")
if(SLANG_LIB)
    message(CHECK_PASS "Found slang ${SLANG_LIB}")
else()
    message(CHECK_FAIL "Unable to find slang")
endif()

find_library(SLANGD_LIB
        NAMES slangd
        HINTS ${_Vulkan_LIB_DIR}
)
message(CHECK_START "Finding slangd")
if(SLANGD_LIB)
    message(CHECK_PASS "Found slangd ${SLANGD_LIB}")
else()
    message(CHECK_FAIL "Unable to find slangd")
    set(SLANGD_LIB ${SLANG_LIB})
endif()

find_program(SLANGC_EXE
        NAMES slangc
        HINTS ${Vulkan_LIB_DIR}/../Bin
)

message(CHECK_START "Finding shader compilers")
if(SLANGC_EXE)
    message(CHECK_PASS "Found slangc: ${SLANGC_EXE}")

    set(_SLANG_FLAGS
            -I Assets/ShaderLibrary/
            -profile sm_6_0+spirv_1_6
            -capability spvInt64Atomics+spvShaderInvocationReorderNV+spvShaderClockKHR+spvRayTracingMotionBlurNV
            -target spirv
            -emit-spirv-directly
            -force-glsl-scalar-layout
            -fvk-use-entrypoint-name
            -g2
            -source-embed-style text
    )

    # Compile Slang shaders using slangc
    file(GLOB_RECURSE SHADER_SLANG_FILES LIST_DIRECTORIES FALSE "Assets/Shaders/*.slang" "Assets/ShaderLibrary/*.slang")
    cmake_path(APPEND SHADER_OUTPUT_DIR ${CMAKE_CURRENT_BINARY_DIR} generated Assets)
    file(MAKE_DIRECTORY ${SHADER_OUTPUT_DIR})
    foreach(SHADER ${SHADER_SLANG_FILES})
        get_filename_component(SHADER_NAME ${SHADER} NAME)
        string(REPLACE "." "_" EMBED_SHADER_NAME ${SHADER_NAME})
        cmake_path(APPEND OUTPUT_FILE ${SHADER_OUTPUT_DIR} Shaders ${SHADER_NAME}.h)
        get_filename_component(OUTPUT_NAME ${OUTPUT_FILE} NAME)
        add_custom_command(
                OUTPUT ${OUTPUT_FILE}
                COMMAND ${SLANGC_EXE} ${_SLANG_FLAGS} -source-embed-name ${EMBED_SHADER_NAME} -o ${OUTPUT_FILE} ${SHADER}
                MAIN_DEPENDENCY ${SHADER}
                COMMENT "slangc: Compiling shader ${SHADER_NAME} -> ${OUTPUT_NAME}..."
                VERBATIM
        )
        list(APPEND SHADER_HEADERS ${OUTPUT_FILE})
    endforeach()
else ()
    message(CHECK_FAIL "Unable to find slangc")
endif()

#
# ZeroPoint Engine
#

project(ZeroPoint VERSION ${ZP_VERSION} LANGUAGES CXX)

set(ZP_TARGET ${PROJECT_NAME}_${ZP_PLATFORM_NAME}_${ZP_PLATFORM_ARCH})

set(ZP_RENDERING_API_VULKAN Vulkan)
set(ZP_RENDERING_API_D3D12  D3D12)
set(ZP_SUPPORTED_RENDERING_API ${ZP_RENDERING_API_VULKAN} ${ZP_RENDERING_API_D3D12})

set(ZP_DEFAULT_RENDERING_API ${ZP_RENDERING_API_VULKAN})

set(ZP_RENDERING_API ${ZP_DEFAULT_RENDERING_API} CACHE STRING "Rendering API")
set_property(CACHE ZP_RENDERING_API PROPERTY STRINGS ${ZP_SUPPORTED_RENDERING_API})

if(NOT ZP_RENDERING_API IN_LIST ZP_SUPPORTED_RENDERING_API)
     message(FATAL_ERROR "Invalid ZP_RENDERING_API: '${ZP_RENDERING_API}'")
endif()

option(ZP_CONFIG_INCLUDE_TESTS "Include tests in build" OFF)

# Source Files
set(ZP_CORE_SRC
    "src/Core/Allocator.cpp"
    "src/Core/CommandLine.cpp"
    "src/Core/Common.cpp"
    "src/Core/Data.cpp"
    "src/Core/Http.cpp"
    "src/Core/Job.cpp"
    "src/Core/Log.cpp"
    "src/Core/Math.cpp"
    "src/Core/Profiler.cpp"
    "src/Core/Properties.cpp"
    "src/Core/String.cpp"
    "src/Core/Threading.cpp"
)

set(ZP_PLATFORM_SRC
    "src/Platform/${ZP_PLATFORM_FULL_NAME}/Platform${ZP_PLATFORM_FULL_NAME}.cpp"
)

set(ZP_RENDERING_SRC
    "src/Rendering/BatchModeRenderer.cpp"
    "src/Rendering/GraphicsDevice.cpp"
    "src/Rendering/GraphicsCommandBuffer.cpp"
    "src/Rendering/GraphicsResource.cpp"
    "src/Rendering/GraphicsTypes.cpp"
    "src/Rendering/ImmediateModeRenderer.cpp"
    #    "src/Rendering/RenderGraph.cpp"
    "src/Rendering/RenderSystem.cpp"
    "src/Rendering/Texture.cpp"
)

set(ZP_RENDERING_API_SRC
    "src/Rendering/${ZP_RENDERING_API}/${ZP_RENDERING_API}GraphicsDevice.cpp"
    #"src/Rendering/${ZP_RENDERING_API}/${ZP_RENDERING_API}RenderingEngine.cpp"
    "src/Rendering/${ZP_RENDERING_API}/${ZP_RENDERING_API}Shader.cpp"
)

set(ZP_ENGINE_SRC
    "src/Engine/AssetSystem.cpp"
    "src/Engine/Component.cpp"
    "src/Engine/Engine.cpp"
    "src/Engine/Entity.cpp"
    "src/Engine/EntityComponentManager.cpp"
    "src/Engine/EntityQuery.cpp"
    "src/Engine/ExecutionGraph.cpp"
    "src/Engine/Subsystem.cpp"
#    "src/Engine/${PLATFORM_FULL_NAME}/Main${PLATFORM_FULL_NAME}.cpp"
)

set(ZP_TEST_SRC
    "src/Test/Test.cpp"
)

# Header Files
configure_file(
    "include/Core/Version.h.in"
    "include/Core/Version.h"
    NEWLINE_STYLE UNIX
    @ONLY
)
configure_file(
    "include/Core/Config.h.in"
    "include/Core/Config.h"
    NEWLINE_STYLE UNIX
    @ONLY
)
configure_file(
    "src/Rendering/RenderingApi.inl.in"
    "src/Rendering/RenderingApi.inl"
    NEWLINE_STYLE UNIX
    @ONLY
)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)
include_directories(${CMAKE_CURRENT_BINARY_DIR}/include)

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/src)
include_directories(${CMAKE_CURRENT_BINARY_DIR}/src)

set(ZP_CORE_HEADERS
    "Core/Allocator.h"
    "Core/Atomic.h"
    "Core/CommandLine.h"
    "Core/Common.h"
    "Core/Data.h"
    "Core/Defines.h"
    "Core/Function.h"
    "Core/Hash.h"
    "Core/Http.h"
    "Core/Job.h"
    "Core/Log.h"
    "Core/Macros.h"
    "Core/Map.h"
    "Core/Math.h"
    "Core/Memory.h"
    "Core/Profiler.h"
    "Core/Properties.h"
    "Core/Queue.h"
    "Core/Set.h"
    "Core/String.h"
    "Core/Threading.h"
    "Core/Types.h"
    "Core/Vector.h"
)
source_group(Include/Core FILES ${ZP_CORE_HEADERS})

set(ZP_ENGINE_HEADERS
    "include/Engine/ApplicationEntryPoint.h"
    "include/Engine/AssetSystem.h"
    "include/Engine/BaseComponentSystem.h"
    "include/Engine/Component.h"
    "include/Engine/ComponentSignature.h"
    "include/Engine/Engine.h"
    "include/Engine/EnginePipeline.h"
    "include/Engine/Entity.h"
    "include/Engine/EntityComponentManager.h"
    "include/Engine/EntityQuery.h"
    "include/Engine/ExecutionGraph.h"
    "include/Engine/MemoryLabels.h"
    "include/Engine/ModuleEntryPointAPI.h"
    "include/Engine/Subsystem.h"
    "include/Engine/TransformComponent.h"
)
source_group(Include/Engine FILES ${ZP_ENGINE_HEADERS})

set(ZP_ENTRY_POINT_HEADERS
    "include/EntryPoint/EntryPoint.h"
)
source_group(Include/EntryPoint FILES ${ZP_ENTRY_POINT_HEADERS})

set(ZP_PLATFORM_HEADERS
    "include/Platform/Platform.h"
)
source_group(Include/Platform FILES ${ZP_PLATFORM_HEADERS})

set(ZP_RENDERING_HEADERS
    "include/Rendering/BatchModeRenderer.h"
    "include/Rendering/Camera.h"
    "include/Rendering/GraphicsBuffer.h"
    "include/Rendering/GraphicsCommandBuffer.h"
    "include/Rendering/GraphicsDevice.h"
    "include/Rendering/GraphicsResource.h"
    "include/Rendering/GraphicsTypes.h"
    "include/Rendering/ImmediateModeRenderer.h"
    "include/Rendering/Material.h"
    #"include/Rendering/RenderGraph.h"
    "include/Rendering/RenderPass.h"
    "include/Rendering/RenderPipeline.h"
    "include/Rendering/RenderSystem.h"
    "include/Rendering/RenderTarget.h"
    "include/Rendering/Sampler.h"
    "include/Rendering/Shader.h"
    "include/Rendering/Texture.h"
    "include/Rendering/Swapchain.h"
)
set(ZP_RENDERING_API_HEADERS
    "include/Rendering/${ZP_RENDERING_API}/${ZP_RENDERING_API}GraphicsDevice.h"
)
source_group(Include/Rendering FILES ${ZP_RENDERING_HEADERS} ${ZP_RENDERING_API_HEADERS})

set(ZP_TEST_HEADERS
    "include/Test/Test.h"
)
source_group(Include/Engine FILES ${ZP_TEST_HEADERS})

# External
set(ZP_EXTERNAL_HEADERS
    "external/tlsf/tlsf.h"
    "external/stb/stb_image.h"
)
source_group(Include/External FILES ${ZP_EXTERNAL_HEADERS})

set(ZP_EXTERNAL_SRC
    "external/tlsf/tlsf.c"
    "external/stb/stb_image.cpp"
)
source_group(Source/External FILES ${ZP_EXTERNAL_SRC})

# LIBs
set(ZP_EXTERNAL_LIB     External)
set(ZP_EXTERNAL_ILIB    ExternalILib)
set(ZP_CORE_LIB         Core)
set(ZP_PLATFORM_LIB     Platform)
set(ZP_RENDERING_LIB    Rendering)
set(ZP_ENGINE_LIB       Engine)

#
add_library(${ZP_EXTERNAL_LIB} STATIC
    ${ZP_EXTERNAL_SRC}
)

if(ZP_RENDERING_API STREQUAL ZP_RENDERING_API_VULKAN)
    target_include_directories(${ZP_EXTERNAL_LIB}
        SYSTEM PRIVATE ${Vulkan_INCLUDE_DIRS}
    )
endif()

add_library(${ZP_EXTERNAL_ILIB} INTERFACE
    ${ZP_EXTERNAL_HEADERS}
)
target_include_directories(${ZP_EXTERNAL_ILIB}
    INTERFACE external
)

#
add_library(${ZP_CORE_LIB} STATIC
    ${ZP_CORE_SRC}
)
target_link_libraries(${ZP_CORE_LIB}
    ${ZP_EXTERNAL_LIB}
    ${ZP_EXTERNAL_ILIB}
)

#
add_library(${ZP_PLATFORM_LIB} STATIC
    ${ZP_PLATFORM_SRC}
)

if(MSVC)
    target_compile_options(${ZP_PLATFORM_LIB} PRIVATE
        /Z1
        /EHs-C-
        /GR-
    )
    target_link_options(${ZP_PLATFORM_LIB} PRIVATE
        /NODEFAULTLIB
    )
elseif(GCC OR CLANG)
    target_compile_options(${ZP_PLATFORM_LIB} PRIVATE
#        -ffreestanding
#        -fno-builtin
#        -nostdinc
#        -nostdinc++
#        -fno-exceptions
#        -fno-rtti
    )
    target_link_options(${ZP_PLATFORM_LIB} PRIVATE
#        -nostdlib
#        -nodefaultlibs
    )
endif()

if(ZP_PLATFORM_NAME STREQUAL "Win")
    target_link_libraries(${ZP_PLATFORM_LIB} PRIVATE
        rpcrt4
        dwmapi
        Ws2_32
        dbghelp
    )
    target_compile_definitions(${ZP_PLATFORM_LIB} PRIVATE
        WIN32_LEAN_AND_MEAN
        NOMINMAX
    )
endif()

#
add_library(${ZP_RENDERING_LIB} STATIC
    ${ZP_RENDERING_SRC}
    ${ZP_RENDERING_API_SRC}
)
target_link_libraries(${ZP_RENDERING_LIB}
    ${ZP_CORE_LIB}
    ${ZP_EXTERNAL_LIB}
    ${ZP_EXTERNAL_ILIB}
)

if(ZP_RENDERING_API STREQUAL ZP_RENDERING_API_VULKAN)
    add_library(${ZP_RENDERING_LIB} STATIC
        "${Vulkan_INCLUDE_DIRS}/Volk/volk.c"
    )
    target_link_libraries(${ZP_RENDERING_LIB}
        ${Vulkan_LIBRARIES}
    )

    # Define VK_NO_PROTOTYPES to avoid including Vulkan prototypes
    # This is necessary because we are using volk to load Vulkan functions
    target_compile_definitions(${ZP_RENDERING_LIB} PRIVATE VK_NO_PROTOTYPES)

    if(ZP_PLATFORM_NAME STREQUAL "Win")
        target_compile_definitions(${ZP_RENDERING_LIB} PRIVATE
            VK_USE_PLATFORM_WIN32_KHR
            WIN32_LEAN_AND_MEAN
            NOMINMAX
        )
    endif()

    target_include_directories(${ZP_RENDERING_LIB}
        SYSTEM PRIVATE ${Vulkan_INCLUDE_DIRS}
    )
    target_link_directories(${ZP_RENDERING_LIB}
        PRIVATE ${Vulkan_LIB_DIR}
    )
endif()

target_sources(${ZP_RENDERING_LIB} PRIVATE ${SHADER_HEADERS})
target_include_directories(${ZP_RENDERING_LIB} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/")

#
add_library(${ZP_ENGINE_LIB} STATIC
    ${ZP_ENGINE_SRC}
)
target_link_libraries(${ZP_ENGINE_LIB} PRIVATE
    ${ZP_CORE_LIB}
    ${ZP_PLATFORM_LIB}
    ${ZP_RENDERING_LIB}
)

# set(ZP_CORE_MODULE
#     "modules/Core/Core.ixx"
#     "modules/Core/Core-Types.ixx"
#     "modules/Core/Core-Rect.ixx"
#     "modules/Core/Core-Vector2.ixx"
#     "modules/Core/Core-Printf.ixx"
#     )

# set(ZP_PLATFORM_MODULE
#     "modules/Platform/Platform.ixx"
#     "src/Platform/Platform-${PLATFORM_FULL_NAME}.cpp"
#     )


#if (GCC OR CLANG)
#target_compile_definitions(${ZP_TARGET}}
#    PUBLIC -D_WIN32_WINNT=0x0A00
#    )
#endif ()

add_executable(${ZP_TARGET}
    WIN32
    "src/Engine/${ZP_PLATFORM_FULL_NAME}/Main${ZP_PLATFORM_FULL_NAME}.cpp"
    "res/${ZP_PLATFORM_FULL_NAME}/resource.rc"
)
target_link_libraries(${ZP_TARGET} PRIVATE
    ${ZP_ENGINE_LIB}
)

# add_module(CoreModule ${ZP_CORE_MODULE})
# add_module(PlatformModule ${ZP_PLATFORM_MODULE})

# target_link_libraries(${ZP_TARGET}
#     PRIVATE CoreModule
#     PRIVATE PlatformModule
#     )

#if (${ZP_RENDERING_API} EQUAL Vulkan)
#cmake_path(SET VulkanSDK $ENV{VULKAN_SDK})


#target_link_options(${ZP_TARGET}
#    PRIVATE -static-libgcc -static-libstdc++
#)
target_link_libraries(${ZP_TARGET} PRIVATE
    rpcrt4
    dwmapi
    Ws2_32
    dbghelp
)
#endif ()

set_target_properties(${ZP_TARGET} PROPERTIES
    VERSION ${ZP_VERSION}
)

if (MSVC)
    set_target_properties(${ZP_TARGET} PROPERTIES
        LINK_FLAGS "/SUBSYSTEM:WINDOWS"
        VS_DEBUGGER_WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    )
elseif (GCC OR CLANG)
else ()
endif ()

install(TARGETS ${ZP_TARGET}
    CONFIGURATIONS Debug
    RUNTIME DESTINATION ${ROOT_DIR}/Debug/bin
)
install(TARGETS ${ZP_TARGET}
    CONFIGURATIONS Release
    RUNTIME DESTINATION ${ROOT_DIR}/Release/bin
)

#
# AssetCompiler
#

project(AssetCompiler VERSION ${ZP_VERSION} LANGUAGES CXX)

set(ZP_TOOLS_TARGET ${PROJECT_NAME}_${ZP_PLATFORM_NAME}_${ZP_PLATFORM_ARCH})

set(ZP_TOOLS_SRC
    "src/Tools/AssetCompiler.cpp"
    "src/Tools/ShaderCompiler.cpp"
    "src/Tools/${ZP_PLATFORM_FULL_NAME}/AssetCompiler${ZP_PLATFORM_FULL_NAME}Main.cpp"
    #"src/Tools/${PLATFORM_FULL_NAME}/ShaderCompiler${PLATFORM_FULL_NAME}.cpp"
)

set(ZP_TOOLS_HEADERS
    "include/Tools/AssetCompiler.h"
)

add_executable(${ZP_TOOLS_TARGET})
target_sources(${ZP_TOOLS_TARGET}
        PRIVATE ${ZP_TOOLS_HEADERS}
        PRIVATE ${ZP_TOOLS_SRC}
)
target_include_directories(${ZP_TOOLS_TARGET}
        PRIVATE include
        PRIVATE external
)

set_target_properties(${ZP_TOOLS_TARGET} PROPERTIES
        VERSION ${ZP_VERSION}
)

target_include_directories(${ZP_TOOLS_TARGET}
        PRIVATE ${Vulkan_INCLUDE_DIRS}
)
target_link_options(${ZP_TOOLS_TARGET}
        PRIVATE -static-libgcc -static-libstdc++ -static
)
target_link_libraries(${ZP_TOOLS_TARGET} PRIVATE
        ZP_CORE_LIB
        ${Vulkan_LIBRARIES}
        ${Vulkan_dxc_LIBRARY}
        debug ${SLANGD_LIB}
        general ${SLANG_LIB}
        rpcrt4
        dwmapi
        Ws2_32
        dbghelp
)

if (MSVC)
    set_target_properties(${ZP_TOOLS_TARGET} PROPERTIES
            LINK_FLAGS "/SUBSYSTEM:WINDOWS"
            VS_DEBUGGER_WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
    )
elseif (GCC OR CLANG)
else ()
endif ()

install(TARGETS ${ZP_TOOLS_TARGET}
        CONFIGURATIONS Debug
        RUNTIME DESTINATION ${ROOT_DIR}/Debug/bin
)
install(TARGETS ${ZP_TOOLS_TARGET}
        CONFIGURATIONS Release
        RUNTIME DESTINATION ${ROOT_DIR}/Release/bin
)
