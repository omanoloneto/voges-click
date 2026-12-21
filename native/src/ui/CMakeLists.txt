qt_add_library(click_ui STATIC
    adjustment_dialog.cpp
    adjustment_dialog.h
    canvas_view.cpp
    canvas_view.h
    color_panel.cpp
    color_panel.h
    dialog_prompts.cpp
    dialog_prompts.h
    editor_style.cpp
    editor_style.h
    interface_translator.cpp
    interface_translator.h
    layer_delegate.cpp
    layer_delegate.h
    layers_panel.cpp
    layers_panel.h
    main_window.cpp
    main_window.h
    picture_editor.cpp
    picture_editor.h
    prompts.h
    selection_overlay.cpp
    selection_overlay.h
    system_open.cpp
    system_open.h
    tool_icons.cpp
    tool_icons.h
    tool_options_bar.cpp
    tool_options_bar.h
    update_button.cpp
    update_button.h
    viewport.cpp
    viewport.h
)
target_include_directories(click_ui PUBLIC ..)
target_link_libraries(click_ui PUBLIC click_application Qt6::Widgets Qt6::Concurrent PRIVATE Qt6::GuiPrivate)

# os shaders do canvas, compilados pelo qsb para Metal, Direct3D, Vulkan e OpenGL
qt_add_shaders(click_ui "canvas_shaders"
    PREFIX "/canvas"
    BASE ${CMAKE_CURRENT_SOURCE_DIR}/shaders
    FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/tile.vert
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/tile.frag
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/blend.frag
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/screen.vert
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/copy.frag
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/picture.vert
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders/picture.frag
)
click_enable_warnings(click_ui)

qt_add_translations(
    TARGETS click_ui
    TS_FILE_BASE voges-click
    TS_FILE_DIR ${PROJECT_SOURCE_DIR}/translations
    RESOURCE_PREFIX /i18n
    LUPDATE_OPTIONS -no-obsolete -locations none
)
