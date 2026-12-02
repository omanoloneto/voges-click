add_library(click_domain INTERFACE)
target_sources(click_domain INTERFACE FILE_SET HEADERS BASE_DIRS .. FILES picture_limits.h)
target_compile_features(click_domain INTERFACE cxx_std_23)
