# Só a descompressão, que o leitor de PSD usa; ver VERSION.
add_library(click_zlib STATIC
    src/adler32.c
    src/crc32.c
    src/inffast.c
    src/inflate.c
    src/inftrees.c
    src/zutil.c
)
# Código de terceiros, sem os nossos avisos. Os fontes ficam em src/: um VERSION ao
# lado deles taparia o <version> da biblioteca padrão nos sistemas sem caixa nos nomes.
target_include_directories(click_zlib SYSTEM PUBLIC src)
target_compile_definitions(click_zlib PUBLIC ZLIB_CONST)
set_target_properties(click_zlib PROPERTIES C_STANDARD 99 POSITION_INDEPENDENT_CODE ON)
