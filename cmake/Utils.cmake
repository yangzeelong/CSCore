# Shared CMake helpers for first-party targets.

# Stricter warnings for first-party targets only (never third-party targets).
# Warnings are errors so CI fails when a new warning sneaks in. Only the test
# and benchmark executables call this; the exported INTERFACE target is never
# touched, so downstream users are not forced into /WX or -Werror.
function(bb_core_enable_warnings TARGET)
    if(MSVC)
        # /utf-8: the sources are UTF-8; without it MSVC warns C4819 on
        # non-ASCII comment characters under a non-UTF-8 code page.
        target_compile_options(${TARGET} PRIVATE /W4 /WX /utf-8)
    else()
        target_compile_options(${TARGET} PRIVATE -Wall -Wextra -Werror)
    endif()
endfunction()
