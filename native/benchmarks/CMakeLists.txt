# Mede o motor sem tela: só o domínio, sem Qt.
# a figura grande do 1.x, para os dois benchmarks
add_library(click_bench_picture STATIC large_picture_builder.cpp large_picture_builder.h)
target_include_directories(click_bench_picture PUBLIC .)
target_link_libraries(click_bench_picture PUBLIC click_domain)
click_enable_warnings(click_bench_picture)

add_executable(bench_large_picture large_picture.cpp)
target_link_libraries(bench_large_picture PRIVATE click_bench_picture)
click_enable_warnings(bench_large_picture)

# O executável não fica na mesma pasta nos três sistemas; o alvo sabe onde ele está.
add_custom_target(benchmark COMMAND bench_large_picture USES_TERMINAL VERBATIM)

# Uma figura pequena basta para os testes e os sanitizers passarem por todo o caminho.
if(BUILD_TESTING)
    add_test(NAME bench_large_picture_runs COMMAND bench_large_picture 1024)
endif()

# A janela de verdade com a figura grande; precisa de tela.
qt_add_executable(bench_canvas canvas_bench.cpp)
target_link_libraries(bench_canvas PRIVATE click_bench_picture click_ui click_infrastructure)
click_enable_warnings(bench_canvas)
