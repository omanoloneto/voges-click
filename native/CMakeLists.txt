cmake_minimum_required(VERSION 3.25)

project(VogesClick VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# só o adaptador do canvas usa a QRhi, que é privada; o Qt é fixo por release (D4)
set(QT_NO_PRIVATE_MODULE_WARNING ON)
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Concurrent Network Gui Widgets LinguistTools Test ShaderTools)
# No Qt 6.8 do Debian, Gui já exporta o alvo privado, sem um pacote GuiPrivate separado.
if(NOT TARGET Qt6::GuiPrivate)
    find_package(Qt6 6.8 REQUIRED COMPONENTS GuiPrivate)
endif()
qt_standard_project_setup(REQUIRES 6.8 I18N_TRANSLATED_LANGUAGES pt es)

add_compile_definitions(
    QT_NO_KEYWORDS
    QT_NO_CAST_FROM_ASCII
    QT_NO_CAST_TO_ASCII
    QT_NO_NARROWING_CONVERSIONS_IN_CONNECT
    QT_NO_CONTEXTLESS_CONNECT
    QT_NO_FOREACH
    QT_DISABLE_DEPRECATED_UP_TO=0x060800
)

include(cmake/CompilerWarnings.cmake)

add_subdirectory(third_party/zlib)
add_subdirectory(src/domain)
add_subdirectory(src/application)
add_subdirectory(src/infrastructure)
add_subdirectory(src/ui)
add_subdirectory(src/app)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
add_subdirectory(benchmarks)

option(CLICK_FUZZ "Alvos do libFuzzer; só pelo preset fuzz" OFF)
if(CLICK_FUZZ)
    add_subdirectory(fuzz)
endif()
