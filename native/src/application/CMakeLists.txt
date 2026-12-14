add_library(click_application STATIC
    fill.cpp
    fill.h
    interface_language.cpp
    interface_language.h
    language_choice.cpp
    language_choice.h
    language_store.h
    layer_commands.cpp
    layer_commands.h
    open_pictures.cpp
    open_pictures.h
    paint_stroke.cpp
    paint_stroke.h
    picture_history.cpp
    picture_file.h
    picture_history.h
    picture_source.cpp
    picture_source.h
    save_format.cpp
    save_format.h
    tool_settings.cpp
    tool_settings.h
    workers.h
)
target_include_directories(click_application PUBLIC ..)
target_link_libraries(click_application PUBLIC click_domain)
click_enable_warnings(click_application)
