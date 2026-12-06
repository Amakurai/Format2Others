find_package(Threads REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(spdlog REQUIRED)

add_library(f2o_core STATIC
    src/ffmpeg/ffmpeg_raii.cpp
    src/model/presets.cpp
    src/probe/media_prober.cpp
    src/planner/smart_planner.cpp
    src/pipeline/filter_graph.cpp
    src/pipeline/remux_pipeline.cpp
    src/pipeline/transcode_pipeline.cpp
    src/media/cover_extractor.cpp
    src/engine/task_scheduler.cpp
    src/platform/path_provider.cpp
)

add_library(f2o::core ALIAS f2o_core)

target_include_directories(f2o_core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_link_libraries(f2o_core
    PUBLIC
        f2o_ffmpeg
        nlohmann_json::nlohmann_json
        Threads::Threads
    PRIVATE
        f2o_project_options
        spdlog::spdlog
)
