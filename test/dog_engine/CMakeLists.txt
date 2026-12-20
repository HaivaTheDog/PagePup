add_executable(DogEngineTest
  DogEngineTest.cpp
  ${REPO_ROOT}/src/dog/DogEngine.cpp
  ${REPO_ROOT}/src/dog/DogNames.cpp
)

target_include_directories(DogEngineTest PRIVATE
  ${REPO_ROOT}/src/dog
  ${PAGEPUP_TUNING_DIR}
)

target_link_libraries(DogEngineTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(DogEngineTest)
