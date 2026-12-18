function(tb_add_test name source)
    add_executable(${name} ${source})
    target_link_libraries(${name} PRIVATE tunerbase m)
    target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

tb_add_test(test_c_api test_c_api.c)
set_target_properties(test_c_api PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_compile_options(test_c_api PRIVATE -Wall -Wextra -Wpedantic)
# The number in VERSION, to check that tunerbase.h says the same.
target_compile_definitions(test_c_api PRIVATE TB_EXPECTED_VERSION="${PROJECT_VERSION}")

tb_add_test(test_fft test_fft.cpp)
tb_add_test(test_detection test_detection.cpp)
tb_add_test(test_behaviour test_behaviour.cpp)

# Wrapping malloc needs the GNU or LLVM linker (Linux).
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    tb_add_test(test_no_alloc test_no_alloc.cpp)
    target_link_options(test_no_alloc PRIVATE
        -Wl,--wrap=malloc -Wl,--wrap=calloc -Wl,--wrap=realloc -Wl,--wrap=free)
endif()

foreach(t test_fft test_detection test_behaviour test_no_alloc)
    if(TARGET ${t})
        set_target_properties(${t} PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
    endif()
endforeach()

# Real recordings, kept outside the repository: one WAV per note, named after
# the note. Skipped (not failed) when the folder does not exist.
set(TB_SAMPLES_DIR "${PROJECT_SOURCE_DIR}/guitar-samples" CACHE PATH "Folder with guitar_NN_<note>_<string>.wav recordings")
tb_add_test(test_samples test_samples.cpp)
set_target_properties(test_samples PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_compile_definitions(test_samples PRIVATE TB_SAMPLES_DIR="${TB_SAMPLES_DIR}")
set_tests_properties(test_samples PROPERTIES SKIP_RETURN_CODE 77)
