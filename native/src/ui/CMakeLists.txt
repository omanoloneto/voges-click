qt_add_library(click_ui STATIC
    interface_translator.cpp
    interface_translator.h
    main_window.cpp
    main_window.h
)
target_include_directories(click_ui PUBLIC ..)
target_link_libraries(click_ui PUBLIC click_application Qt6::Widgets)
click_enable_warnings(click_ui)

qt_add_translations(
    TARGETS click_ui
    TS_FILE_BASE voges-click
    TS_FILE_DIR ${PROJECT_SOURCE_DIR}/translations
    RESOURCE_PREFIX /i18n
    LUPDATE_OPTIONS -no-obsolete -locations none
)
