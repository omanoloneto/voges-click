qt_add_library(click_infrastructure STATIC
    settings_language_store.cpp
    settings_language_store.h
)
target_include_directories(click_infrastructure PUBLIC ..)
target_link_libraries(click_infrastructure PUBLIC click_application Qt6::Core)
click_enable_warnings(click_infrastructure)
