# Mede o motor sem tela: só o domínio, sem Qt.
add_executable(bench_large_picture large_picture.cpp)
target_link_libraries(bench_large_picture PRIVATE click_domain)
click_enable_warnings(bench_large_picture)

# O executável não fica na mesma pasta nos três sistemas; o alvo sabe onde ele está.
add_custom_target(benchmark COMMAND bench_large_picture USES_TERMINAL VERBATIM)

# Uma figura pequena basta para os testes e os sanitizers passarem por todo o caminho.
if(BUILD_TESTING)
    add_test(NAME bench_large_picture_runs COMMAND bench_large_picture 1024)
endif()
