qt_add_library(click_infrastructure STATIC
    byte_reader.h
    packbits.cpp
    packbits.h
    psd_format.cpp
    psd_format.h
    psd_reader.cpp
    psd_reader.h
    psd_writer.cpp
    psd_writer.h
    settings_language_store.cpp
    settings_language_store.h
)
target_include_directories(click_infrastructure PUBLIC ..)
target_link_libraries(click_infrastructure PUBLIC click_application Qt6::Core PRIVATE click_zlib)
click_enable_warnings(click_infrastructure)
