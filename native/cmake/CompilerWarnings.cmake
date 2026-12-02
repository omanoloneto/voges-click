# Avisos são erros no código do projeto; cabeçalhos do Qt e de terceiros entram
# como includes de sistema e não contam.
function(click_enable_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX /permissive-)
    else()
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow
            -Wnon-virtual-dtor -Wold-style-cast -Werror)
    endif()
endfunction()
