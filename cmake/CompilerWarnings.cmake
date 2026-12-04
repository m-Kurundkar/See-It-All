# Helper function to apply strict compiler warnings to project targets.
function(seeitall_set_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE
            /utf-8
            /permissive-
            /W4
        )
    else()
        target_compile_options(${target} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
        )
    endif()
endfunction()
