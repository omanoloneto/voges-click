# Domínio e aplicação não enxergam o Qt: um arquivo deles que inclua um
# cabeçalho do Qt não pode compilar. Cada alvo abaixo tenta, e o teste passa
# quando o compilador recusa por não achar o cabeçalho.
function(click_add_layering_test layer)
    set(target layering_${layer}_includes_qt)
    add_library(${target} OBJECT EXCLUDE_FROM_ALL includes_qt.cpp)
    target_link_libraries(${target} PRIVATE click_${layer})
    add_test(NAME ${layer}_cannot_include_qt
        COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target ${target})
    set_tests_properties(${layer}_cannot_include_qt PROPERTIES
        PASS_REGULAR_EXPRESSION "QString"
        RESOURCE_LOCK build_tree)
endfunction()

click_add_layering_test(domain)
click_add_layering_test(application)
