add_library(click_application STATIC
    fill.cpp
    fill.h
    image_clipboard.h
    interface_language.cpp
    interface_language.h
    language_choice.cpp
    language_choice.h
    language_store.h
    layer_commands.cpp
    layer_commands.h
    mark_drag.cpp
    mark_drag.h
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
    selection_commands.cpp
    selection_commands.h
    text_layer.cpp
    text_layer.h
    tile_painting.cpp
    tile_painting.h
    tool_settings.cpp
    tool_settings.h
    workers.h
)
target_include_directories(click_application PUBLIC ..)
target_link_libraries(click_application PUBLIC click_domain)
click_enable_warnings(click_application)
