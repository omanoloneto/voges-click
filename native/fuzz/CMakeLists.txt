# Só no preset fuzz (Linux, Clang): o código todo é compilado com a
# instrumentação do libFuzzer, e este alvo liga o libFuzzer em si.
add_executable(fuzz_psd_reader psd_reader_fuzzer.cpp)
target_link_libraries(fuzz_psd_reader PRIVATE click_infrastructure)
target_link_options(fuzz_psd_reader PRIVATE -fsanitize=fuzzer)
click_enable_warnings(fuzz_psd_reader)

add_executable(fuzz_tga_reader tga_reader_fuzzer.cpp)
target_link_libraries(fuzz_tga_reader PRIVATE click_infrastructure)
target_link_options(fuzz_tga_reader PRIVATE -fsanitize=fuzzer)
click_enable_warnings(fuzz_tga_reader)
