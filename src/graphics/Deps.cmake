get_property(
    _BRISK_GRAPHICS
    TARGET brisk-graphics
    PROPERTY ALIASED_TARGET)
if ("${_BRISK_GRAPHICS}" STREQUAL "")
    set(_BRISK_GRAPHICS brisk-graphics)
endif ()

if (BRISK_WEBGPU)
    get_property(
        _BRISK_RENDERER_WEBGPU
        TARGET brisk-renderer-webgpu
        PROPERTY ALIASED_TARGET)
    if ("${_BRISK_RENDERER_WEBGPU}" STREQUAL "")
        set(_BRISK_RENDERER_WEBGPU brisk-renderer-webgpu)
    endif ()
endif ()

if (BRISK_D3D11)
    get_property(
        _BRISK_RENDERER_D3D11
        TARGET brisk-renderer-d3d11
        PROPERTY ALIASED_TARGET)
    if ("${_BRISK_RENDERER_D3D11}" STREQUAL "")
        set(_BRISK_RENDERER_D3D11 brisk-renderer-d3d11)
    endif ()
endif ()

# >PNG
find_package(PNG REQUIRED)
target_link_libraries(${_BRISK_GRAPHICS} ${_DEP_PRIVATE} PNG::PNG)
# /PNG

# >WebP
find_package(WebP CONFIG REQUIRED)
target_link_libraries(${_BRISK_GRAPHICS} ${_DEP_PRIVATE} WebP::webp WebP::webpdecoder WebP::libwebpmux)
# /WebP

# >libjpeg-turbo
find_package(libjpeg-turbo CONFIG REQUIRED)
target_link_libraries(
    ${_BRISK_GRAPHICS} ${_DEP_PRIVATE}
    $<IF:$<TARGET_EXISTS:libjpeg-turbo::turbojpeg>,libjpeg-turbo::turbojpeg,libjpeg-turbo::turbojpeg-static>)
# /libjpeg-turbo

# >lunasvg
find_package(lunasvg CONFIG REQUIRED)
target_link_libraries(${_BRISK_GRAPHICS} ${_DEP_PRIVATE} lunasvg::lunasvg)
# /lunasvg

# >harfbuzz
find_package(harfbuzz CONFIG REQUIRED)
target_link_libraries(${_BRISK_GRAPHICS} ${_DEP_PRIVATE} harfbuzz)
# /harfbuzz

# >freetype
find_package(freetype CONFIG REQUIRED)
target_link_libraries(${_BRISK_GRAPHICS} ${_DEP_PRIVATE} freetype)
# /freetype

# >libunibreak
if (NOT TARGET unibreak AND NOT TARGET libunibreak::libunibreak)
    find_package(libunibreak CONFIG REQUIRED)
endif ()
if (TARGET libunibreak::libunibreak)
    target_link_libraries(${_BRISK_GRAPHICS} ${_DEP_PRIVATE} libunibreak::libunibreak)
else ()
    target_link_libraries(${_BRISK_GRAPHICS} ${_DEP_PRIVATE} unibreak)
endif ()
# /libunibreak

# >sheenbidi
if (NOT TARGET SheenBidi::SheenBidi)
    find_package(SheenBidi CONFIG REQUIRED)
endif ()
target_link_libraries(${_BRISK_GRAPHICS} ${_DEP_PRIVATE} SheenBidi::SheenBidi)
# /sheenbidi

if (BRISK_WEBGPU)
    if (EMSCRIPTEN)
        target_compile_options(${_BRISK_RENDERER_WEBGPU} ${_DEP_PUBLIC} "--use-port=emdawnwebgpu")
        target_link_options(${_BRISK_RENDERER_WEBGPU} ${_DEP_PUBLIC} "--use-port=emdawnwebgpu")
    else ()
        find_package(Dawn CONFIG REQUIRED)
        target_link_libraries(${_BRISK_RENDERER_WEBGPU} ${_DEP_PRIVATE} dawn::webgpu_dawn)
    endif ()

    brisk_target_link_resource(
        ${_BRISK_RENDERER_WEBGPU} PUBLIC "webgpu/webgpu.wgsl"
        INPUT ${BRISK_RESOURCES_DIR}/shaders/webgpu.wgsl
        BROTLI)
        
    if (NOT WIN32 AND NOT APPLE AND NOT EMSCRIPTEN)
        find_package(glfw3 CONFIG REQUIRED)
        target_link_libraries(${_BRISK_RENDERER_WEBGPU} ${_DEP_PUBLIC} glfw)
    endif ()

endif ()

if (BRISK_D3D11)
    if (_EXPORT_MODE)
        set(SHADER_DIR ${BRISK_RESOURCES_DIR}/shaders)
    else ()
        set(SHADER_DIR ${D3D11_SHADER_DIR})
    endif ()

    brisk_target_link_resource(
        ${_BRISK_RENDERER_D3D11} PUBLIC "d3d11/fragment.fxc"
        INPUT ${SHADER_DIR}/fragment.fxc
        BROTLI)
    brisk_target_link_resource(
        ${_BRISK_RENDERER_D3D11} PUBLIC "d3d11/vertex.fxc"
        INPUT ${SHADER_DIR}/vertex.fxc
        BROTLI)

    if (NOT _EXPORT_MODE)
        target_sources(${_BRISK_RENDERER_D3D11} PRIVATE ${D3D11_SHADER_DIR}/fragment.fxc ${D3D11_SHADER_DIR}/vertex.fxc)
        set_source_files_properties(${D3D11_SHADER_DIR}/fragment.fxc ${D3D11_SHADER_DIR}/vertex.fxc
                                    PROPERTIES HEADER_FILE_ONLY ON)
    endif ()
endif ()
