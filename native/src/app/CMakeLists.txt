qt_add_executable(voges-click WIN32 MACOSX_BUNDLE main.cpp)
target_link_libraries(voges-click PRIVATE click_ui click_infrastructure)
click_enable_warnings(voges-click)
configure_file(version.h.in generated/app/version.h @ONLY)
target_include_directories(voges-click PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
set_target_properties(voges-click PROPERTIES
    MACOSX_BUNDLE_BUNDLE_NAME "Voges Click"
    MACOSX_BUNDLE_GUI_IDENTIFIER com.omanoloneto.vogesClick
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
)

if(WIN32)
    set_target_properties(voges-click PROPERTIES OUTPUT_NAME voges_click)
    configure_file(windows.rc.in generated/windows.rc @ONLY)
    target_sources(voges-click PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/windows.rc")
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    qt_add_resources(voges-click "desktop_icon"
        PREFIX "/"
        BASE "${PROJECT_SOURCE_DIR}/../assets/icon"
        FILES "${PROJECT_SOURCE_DIR}/../assets/icon/icon_rounded.png"
    )
endif()
