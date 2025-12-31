cmake_minimum_required(VERSION 4.1)
project(MediatekBackend)

set(CMAKE_CXX_STANDARD 20)
# Requerimos Android
if(NOT ANDROID)
    message(FATAL_ERROR "Este proyecto debe compilarse con Android NDK")
endif()

# Archivos fuente
# Y define explícitamente:
set(SRC_FILES
        src/YetParser.cpp
        src/YetCompiler.cpp
        src/NeuronWrapper.cpp
)

set(HEADER_FILES
        include/YetParser.h
        include/YetCompiler.h
        include/NeuronWrapper.h
)

# Biblioteca compartida → generará libyadra_mtk.so
add_library(yadra_mtk SHARED
        ${SRC_FILES}
        ${HEADER_FILES}  # opcional, pero ayuda a CLion
)
# --- Test standalone (opcional, para adb shell) ---
# Test
add_executable(test_yadra
        src/main_test.cpp
        ${SRC_FILES}
        ${HEADER_FILES}
)

target_include_directories(test_yadra PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Incluir directorio de headers
target_include_directories(yadra_mtk PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Enlazar bibliotecas del sistema
target_link_libraries(yadra_mtk
        log      # __android_log_print
        android  # __system_property_get, ASharedMemory (opcional)
        dl       # dlopen, dlsym
)


# Opciones de compilación
target_compile_options(yadra_mtk PRIVATE
        -O2
        -flto
        -fvisibility=hidden
        -fno-rtti
        -fno-exceptions
)

# Definir macros si las necesitas más tarde
# target_compile_definitions(yadra_mtk PRIVATE NDEBUG)