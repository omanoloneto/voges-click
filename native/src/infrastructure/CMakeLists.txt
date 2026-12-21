qt_add_library(click_infrastructure STATIC
    byte_reader.h
    image_files.cpp
    image_files.h
    packbits.cpp
    packbits.h
    psd_format.cpp
    psd_format.h
    psd_reader.cpp
    psd_reader.h
    psd_writer.cpp
    psd_writer.h
    qimage_pixels.cpp
    qimage_pixels.h
    qt_image_clipboard.cpp
    qt_image_clipboard.h
    qt_text_renderer.cpp
    qt_text_renderer.h
    settings_language_store.cpp
    suite_updates.cpp
    suite_updates.h
    thread_pool_workers.cpp
    thread_pool_workers.h
    tga_reader.cpp
    tga_reader.h
    settings_language_store.h
)
target_include_directories(click_infrastructure PUBLIC ..)
target_link_libraries(click_infrastructure PUBLIC click_application Qt6::Core Qt6::Gui Qt6::Network PRIVATE Qt6::Concurrent click_zlib)
click_enable_warnings(click_infrastructure)
