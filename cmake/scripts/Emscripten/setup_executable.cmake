# Emscripten uses the POSIX-style Brisk entry point and emits a browser shell.
function (setup_executable_platform TARGET)
    target_sources(${TARGET} PRIVATE ${_BRISK_INCLUDE_DIR}/brisk/application/main/Main_Linux.cpp)
    set_target_properties(${TARGET} PROPERTIES SUFFIX ".html")
endfunction ()
