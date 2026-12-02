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
