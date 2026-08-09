find_package(Bash-completion QUIET)

add_test(
  NAME minic_tests
  COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/run_tests.sh
              $<TARGET_FILE:minic> $<TARGET_FILE:cfgviz>
              ${CMAKE_CURRENT_SOURCE_DIR}/fixtures
              ${PROJECT_SOURCE_DIR}/examples)
set_tests_properties(minic_tests PROPERTIES TIMEOUT 300)
