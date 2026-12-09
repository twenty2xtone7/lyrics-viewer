include(FetchContent)
FetchContent_Declare(doctest
  GIT_REPOSITORY https://github.com/doctest/doctest.git
  GIT_TAG        v2.4.11
  GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(doctest)

add_executable(lv_tests
  test_main.cpp
  test_sync.cpp
  test_instrumentals.cpp
  test_text_out.cpp
  test_lrc.cpp
  test_ttml.cpp
  test_style.cpp
  test_render.cpp)
target_link_libraries(lv_tests PRIVATE lvlib doctest::doctest)
target_compile_definitions(lv_tests PRIVATE LV_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME lv_tests COMMAND lv_tests)
