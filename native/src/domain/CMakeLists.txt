add_library(click_domain STATIC
    blend_mode.h
    blending.cpp
    blending.h
    color.h
    color_matrix.cpp
    color_matrix.h
    compositor.cpp
    compositor.h
    flood_fill.cpp
    flood_fill.h
    document.cpp
    document.h
    document_difference.cpp
    document_difference.h
    free_transform.cpp
    free_transform.h
    geometry.h
    layer_merge.cpp
    layer_merge.h
    layer_room.h
    layer.h
    numeric.h
    opaque_bounds.cpp
    opaque_bounds.h
    pen_stroke.cpp
    pen_stroke.h
    picture_limits.h
    pixel_rect.h
    rgba_image.cpp
    rgba_image.h
    tiled_image.cpp
    tiled_image.h
)
target_include_directories(click_domain PUBLIC ..)
target_compile_features(click_domain PUBLIC cxx_std_23)
click_enable_warnings(click_domain)
