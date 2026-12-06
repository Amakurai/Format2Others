add_executable(f2o-cli
    main.cpp
)

target_link_libraries(f2o-cli
    PRIVATE
        f2o::core
        f2o_project_options
)
