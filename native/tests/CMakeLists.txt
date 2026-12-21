# Um executável do Qt Test por arquivo; sem tela, pela plataforma offscreen.
function(click_add_test name)
    cmake_parse_arguments(ARG "" "" "SOURCES;LIBRARIES" ${ARGN})
    qt_add_executable(${name} ${ARG_SOURCES})
    target_link_libraries(${name} PRIVATE ${ARG_LIBRARIES} Qt6::Test)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_compile_definitions(${name}
        PRIVATE CLICK_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
    click_enable_warnings(${name})
    add_test(NAME ${name} COMMAND ${name})
    set(environment "QT_QPA_PLATFORM=offscreen")
    if(WIN32)
        # a plataforma offscreen do Windows não acha sozinha as fontes do sistema
        file(TO_CMAKE_PATH "$ENV{WINDIR}/Fonts" fonts)
        list(APPEND environment "QT_QPA_FONTDIR=${fonts}")
    endif()
    set_tests_properties(${name} PROPERTIES ENVIRONMENT "${environment}")
endfunction()

click_add_test(tst_picture_limits
    SOURCES domain/tst_picture_limits.cpp
    LIBRARIES click_domain)

click_add_test(tst_rgba_image
    SOURCES domain/tst_rgba_image.cpp
    LIBRARIES click_domain)

click_add_test(tst_opaque_bounds
    SOURCES domain/tst_opaque_bounds.cpp
    LIBRARIES click_domain)

click_add_test(tst_color_matrix
    SOURCES domain/tst_color_matrix.cpp
    LIBRARIES click_domain)

click_add_test(tst_flood_fill
    SOURCES domain/tst_flood_fill.cpp
    LIBRARIES click_domain)

click_add_test(tst_tiled_image
    SOURCES domain/tst_tiled_image.cpp
    LIBRARIES click_domain)

click_add_test(tst_document
    SOURCES domain/tst_document.cpp
    LIBRARIES click_domain)

click_add_test(tst_blending
    SOURCES domain/tst_blending.cpp
    LIBRARIES click_domain)

click_add_test(tst_compositor
    SOURCES domain/tst_compositor.cpp
    LIBRARIES click_domain)

click_add_test(tst_free_transform
    SOURCES domain/tst_free_transform.cpp
    LIBRARIES click_domain)

click_add_test(tst_pen_stroke
    SOURCES domain/tst_pen_stroke.cpp
    LIBRARIES click_domain)

click_add_test(tst_document_difference
    SOURCES domain/tst_document_difference.cpp
    LIBRARIES click_domain)

click_add_test(tst_layer_merge
    SOURCES domain/tst_layer_merge.cpp
    LIBRARIES click_domain)

click_add_test(tst_layer_commands
    SOURCES application/tst_layer_commands.cpp
    LIBRARIES click_application)

click_add_test(tst_open_pictures
    SOURCES application/tst_open_pictures.cpp
    LIBRARIES click_application)

click_add_test(tst_color_adjustment
    SOURCES application/tst_color_adjustment.cpp
    LIBRARIES click_application)

click_add_test(tst_fill
    SOURCES application/tst_fill.cpp
    LIBRARIES click_application)

click_add_test(tst_tool_settings
    SOURCES application/tst_tool_settings.cpp
    LIBRARIES click_application)

click_add_test(tst_selection
    SOURCES domain/tst_selection.cpp
    LIBRARIES click_domain)

click_add_test(tst_resampling
    SOURCES domain/tst_resampling.cpp
    LIBRARIES click_domain)

click_add_test(tst_marks
    SOURCES domain/tst_marks.cpp
    LIBRARIES click_domain)

click_add_test(tst_mark_drag
    SOURCES application/tst_mark_drag.cpp
    LIBRARIES click_application)

click_add_test(tst_text_layer
    SOURCES application/tst_text_layer.cpp application/fake_text_renderer.h
    LIBRARIES click_application)

click_add_test(tst_selection_commands
    SOURCES application/tst_selection_commands.cpp
    LIBRARIES click_application)

click_add_test(tst_image_commands
    SOURCES application/tst_image_commands.cpp
    LIBRARIES click_application)

click_add_test(tst_floating_piece
    SOURCES application/tst_floating_piece.cpp
    LIBRARIES click_application)

click_add_test(tst_paint_stroke
    SOURCES application/tst_paint_stroke.cpp
    LIBRARIES click_application)

click_add_test(tst_interface_language
    SOURCES application/tst_interface_language.cpp
    LIBRARIES click_application)

click_add_test(tst_language_choice
    SOURCES application/tst_language_choice.cpp application/fake_language_store.h
    LIBRARIES click_application)

click_add_test(tst_picture_history
    SOURCES application/tst_picture_history.cpp
    LIBRARIES click_application)

click_add_test(tst_save_format
    SOURCES application/tst_save_format.cpp
    LIBRARIES click_application)

click_add_test(tst_picture_source
    SOURCES application/tst_picture_source.cpp
    LIBRARIES click_application)

click_add_test(tst_settings_language_store
    SOURCES infrastructure/tst_settings_language_store.cpp
    LIBRARIES click_infrastructure)

click_add_test(tst_psd
    SOURCES infrastructure/tst_psd.cpp
    LIBRARIES click_infrastructure)

click_add_test(tst_qt_image_clipboard
    SOURCES infrastructure/tst_qt_image_clipboard.cpp
    LIBRARIES click_infrastructure)

click_add_test(tst_qt_text_renderer
    SOURCES infrastructure/tst_qt_text_renderer.cpp
    LIBRARIES click_infrastructure)

click_add_test(tst_image_files
    SOURCES infrastructure/tst_image_files.cpp
    LIBRARIES click_infrastructure)

click_add_test(tst_real_psd
    SOURCES infrastructure/tst_real_psd.cpp
    LIBRARIES click_infrastructure)

click_add_test(tst_tga
    SOURCES infrastructure/tst_tga.cpp
    LIBRARIES click_infrastructure)

click_add_test(tst_viewport
    SOURCES ui/tst_viewport.cpp
    LIBRARIES click_ui)

click_add_test(tst_main_window
    SOURCES ui/tst_main_window.cpp application/fake_language_store.h
        application/fake_picture_reader.h application/fake_picture_writer.h
        application/fake_text_renderer.h application/fake_image_clipboard.h ui/fake_prompts.h
    LIBRARIES click_ui)

add_subdirectory(layering)

click_add_test(tst_suite_updates
    SOURCES infrastructure/tst_suite_updates.cpp
    LIBRARIES click_infrastructure)
