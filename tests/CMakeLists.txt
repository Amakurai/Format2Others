find_package(GTest REQUIRED)
include(GoogleTest)

add_executable(f2o_tests
    test_media_prober.cpp
    test_smart_planner.cpp
    test_remux_pipeline.cpp
    test_transcode_pipeline.cpp
    test_preprocess.cpp
    test_metadata_cover.cpp
    test_task_scheduler.cpp
)

target_link_libraries(f2o_tests
    PRIVATE
        f2o::core
        GTest::gtest_main
        f2o_project_options
)

gtest_discover_tests(f2o_tests
    PROPERTIES TIMEOUT 120
)
