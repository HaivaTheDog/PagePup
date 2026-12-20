add_executable(DogStoreTest
  DogStoreTest.cpp
  ${REPO_ROOT}/src/dog/DogStore.cpp
  ${REPO_ROOT}/src/dog/DogEngine.cpp
  ${REPO_ROOT}/src/dog/DogNames.cpp
  ${REPO_ROOT}/src/dog/DogPetText.cpp
)

target_include_directories(DogStoreTest PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/src
  ${REPO_ROOT}/src/dog
  ${PAGEPUP_TUNING_DIR}
)

target_link_libraries(DogStoreTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(DogStoreTest)
