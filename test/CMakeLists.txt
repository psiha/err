if ( PSI_ERR_MODULE AND TARGET psi_err_module )
    add_executable( err_module_smoke_test EXCLUDE_FROM_ALL "${CMAKE_CURRENT_SOURCE_DIR}/module_smoke_test.cpp" )
    target_link_libraries( err_module_smoke_test PRIVATE psi::err_module )
    set_target_properties( err_module_smoke_test PROPERTIES CXX_SCAN_FOR_MODULES ON DISABLE_PRECOMPILE_HEADERS ON )
    add_test( NAME err_module_smoke_test COMMAND err_module_smoke_test )
endif()

if ( NOT WIN32 )
    add_library( err_unload_module MODULE unload_module.cpp )
    target_link_libraries( err_unload_module PRIVATE psi_err )
    set_target_properties( err_unload_module PROPERTIES PREFIX "" )

    add_executable( err_unload_test unload_test.cpp )
    target_link_libraries( err_unload_test PRIVATE ${CMAKE_DL_LIBS} )
    add_dependencies( err_unload_test err_unload_module )
    add_test( NAME err_unload_test COMMAND err_unload_test $<TARGET_FILE:err_unload_module> )
endif()

add_executable( err_exception_test exception_test.cpp )
target_link_libraries( err_exception_test PRIVATE psi_err )
add_test( NAME err_exception_test COMMAND err_exception_test )

# The headers must be free of warnings (unknown attributes, ignored calling conventions) under the
# strictest settings a consumer is likely to use.
add_executable( err_warning_free_test exception_test.cpp )
target_link_libraries( err_warning_free_test PRIVATE psi_err )
if ( MSVC ) # clang-cl too: there "-Wall" means -Weverything
    target_compile_options( err_warning_free_test PRIVATE /W4 /WX )
else()
    target_compile_options( err_warning_free_test PRIVATE -Wall -Wextra -Werror )
endif()
add_test( NAME err_warning_free_test COMMAND err_warning_free_test )

# Converting a returned fallible_result to a result_or_error must be warning-free and valid.
add_executable( err_conversion_test conversion_test.cpp )
target_link_libraries( err_conversion_test PRIVATE psi_err )
if ( MSVC )
    target_compile_options( err_conversion_test PRIVATE /W4 /WX )
else()
    target_compile_options( err_conversion_test PRIVATE -Wall -Wextra -Werror )
endif()
add_test( NAME err_conversion_test COMMAND err_conversion_test )

# The opt-in misuse check keeps working (Debug builds only).
if ( NOT CMAKE_BUILD_TYPE MATCHES "^(Release|MinSizeRel|RelWithDebInfo)$" AND NOT CMAKE_CONFIGURATION_TYPES )
    add_executable( err_sanitizer_test exception_test.cpp )
    target_link_libraries( err_sanitizer_test PRIVATE psi_err )
    target_compile_definitions( err_sanitizer_test PRIVATE PSI_ERR_FALLIBLE_RESULT_SANITIZER=1 )
    add_test( NAME err_sanitizer_test COMMAND err_sanitizer_test )
endif()

# succeeded() must keep its write of the inspected flag when it is not inlined (optimised, with
# inlining off), which a [[ gnu::pure ]] declaration would allow the compiler to drop.
add_executable( err_inspected_test inspected_test.cpp )
target_link_libraries( err_inspected_test PRIVATE psi_err )
if ( MSVC )
    target_compile_options( err_inspected_test PRIVATE /W4 /WX /O2 /Ob0 )
else()
    target_compile_options( err_inspected_test PRIVATE -Wall -Wextra -Werror -O2 -fno-inline )
endif()
add_test( NAME err_inspected_test COMMAND err_inspected_test )

# A value converts to the Result or the Error by the better match (an aggregate Error must not
# make an int ambiguous); only a truly ambiguous value is rejected.
add_executable( err_construction_test construction_test.cpp )
target_link_libraries( err_construction_test PRIVATE psi_err )
if ( MSVC )
    target_compile_options( err_construction_test PRIVATE /W4 /WX )
else()
    target_compile_options( err_construction_test PRIVATE -Wall -Wextra -Werror )
endif()
add_test( NAME err_construction_test COMMAND err_construction_test )

# The payload of a result_or_error comes first, followed by the flags (no padding before it).
add_executable( err_layout_test layout_test.cpp )
target_link_libraries( err_layout_test PRIVATE psi_err )
if ( MSVC )
    target_compile_options( err_layout_test PRIVATE /W4 /WX )
else()
    target_compile_options( err_layout_test PRIVATE -Wall -Wextra -Werror )
endif()
add_test( NAME err_layout_test COMMAND err_layout_test )

# A failed result throws its error once (on conversion or when discarded); a succeeded, an
# inspected and an ignored one do not.
add_executable( err_throw_test throw_test.cpp )
target_link_libraries( err_throw_test PRIVATE psi_err )
if ( MSVC )
    target_compile_options( err_throw_test PRIVATE /W4 /WX )
else()
    target_compile_options( err_throw_test PRIVATE -Wall -Wextra -Werror )
endif()
add_test( NAME err_throw_test COMMAND err_throw_test )

# A failed result nobody examined, destroyed while another exception is in flight: the
# 'compressed' form drops its error, the others terminate the program.
add_executable( err_unwinding_test unwinding_test.cpp )
target_link_libraries( err_unwinding_test PRIVATE psi_err )
add_test( NAME err_unwinding_test           COMMAND err_unwinding_test        )
add_test( NAME err_unwinding_terminate_test COMMAND err_unwinding_test result )
add_test( NAME err_unwinding_void_test      COMMAND err_unwinding_test void   )

# Misuse that must stay ill-formed (static assertions only).
add_executable( err_misuse_test misuse_test.cpp )
target_link_libraries( err_misuse_test PRIVATE psi_err )
if ( MSVC )
    target_compile_options( err_misuse_test PRIVATE /W4 /WX )
else()
    target_compile_options( err_misuse_test PRIVATE -Wall -Wextra -Werror )
endif()
add_test( NAME err_misuse_test COMMAND err_misuse_test )

# Checks on the optimised LLVM IR of small callers (so with Clang only, and not when the build is
# instrumented):
#  - a caller that leaves a failure to be thrown needs no unwind cleanup for the fallible_result,
#  - a caller of a function that returns its fallible_result in registers keeps it there.
if ( CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND NOT MSVC AND NOT CMAKE_CXX_FLAGS MATCHES "-fsanitize|-fprofile|-fcoverage" )
    function( err_codegen_test name source forbidden )
        add_library( ${name}_probe OBJECT ${source} )
        target_link_libraries( ${name}_probe PRIVATE psi_err )
        target_compile_options( ${name}_probe PRIVATE -O2 -DNDEBUG -S -emit-llvm -Wno-unused-command-line-argument )
        add_test( NAME ${name} COMMAND ${CMAKE_COMMAND} -DIR=$<TARGET_OBJECTS:${name}_probe> "-DFORBIDDEN=${forbidden}" -P "${CMAKE_CURRENT_SOURCE_DIR}/codegen/check_ir.cmake" )
    endfunction()

    err_codegen_test( err_codegen_unwind_test codegen/throwing_callers.cpp "landingpad;cleanuppad; invoke " )
    if ( CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|aarch64|arm64" AND NOT WIN32 )
        err_codegen_test( err_codegen_register_test codegen/register_callers.cpp "alloca %.class.psi::err" )
    endif()
endif()
