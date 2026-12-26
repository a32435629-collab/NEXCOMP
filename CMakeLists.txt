cmake_minimum_required(VERSION 3.24)
project(NEXCOMP VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(SQLite3 REQUIRED)

add_library(nexcomp_models STATIC
    src/models/tensor.cpp
    src/models/autograd.cpp
    src/models/layers.cpp
    src/models/dataset.cpp
    src/models/training.cpp
    src/models/model_registry.cpp
    src/models/model_runtime.cpp
    src/models/model_connector.cpp
    src/models/model_formats.cpp
    src/models/model_orchestrator.cpp
    src/models/model_discovery.cpp
    src/models/model_creation.cpp
    src/models/autonomous_training.cpp
    src/models/model_benchmark.cpp
    src/models/model_evolution.cpp
    src/models/text_dataset_builder.cpp
)
target_include_directories(nexcomp_models PUBLIC include)
if(MSVC)
    target_compile_options(nexcomp_models PRIVATE /W4 /permissive- /EHsc /utf-8)
else()
    target_compile_options(nexcomp_models PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(nexcomp
    src/main.cpp
    src/core/cli.cpp
    src/core/knowledge_base.cpp
    src/core/persistent_memory.cpp
    src/core/knowledge_retrieval.cpp
    src/core/knowledge_graph.cpp
    src/core/knowledge_graph_intelligence.cpp
    src/core/reasoning.cpp
    src/core/self_monitoring.cpp
    src/core/autonomous_planning.cpp
    src/core/self_improvement.cpp
    src/core/autonomous_runtime.cpp
    src/net/http_client.cpp
    src/research/html_extractor.cpp
    src/research/msvc_research.cpp
    src/research/web_research.cpp
    src/research/knowledge_extraction.cpp
    src/research/learning_loop.cpp
    src/research/autonomous_research_planner.cpp
    src/research/hypothesis_engine.cpp
    src/research/experiment_engine.cpp
    src/research/research_intelligence.cpp
    src/research/source_discovery.cpp
    src/research/repository_analysis.cpp
    src/research/code_analysis.cpp
    src/research/architecture_analysis.cpp
    src/research/semantic_architecture.cpp
    src/research/deep_code_intelligence.cpp
    src/research/cross_language_intelligence.cpp
    src/research/language_knowledge.cpp
    src/research/semantic_language.cpp
    src/msvc/compatibility.cpp
    src/msvc/toolchain_scanner.cpp
    src/research/autonomous_language_learning.cpp
)
target_include_directories(nexcomp PRIVATE include)
target_link_libraries(nexcomp PRIVATE SQLite::SQLite3 nexcomp_models)

if(WIN32)
    target_link_libraries(nexcomp PRIVATE winhttp version)
    target_compile_definitions(nexcomp PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

if(MSVC)
    target_compile_options(nexcomp PRIVATE /W4 /permissive- /EHsc /utf-8)
else()
    target_compile_options(nexcomp PRIVATE -Wall -Wextra -Wpedantic)
endif()

enable_testing()

add_executable(nexcomp_html_extractor_tests
    tests/cpp/test_html_extractor.cpp
    src/research/html_extractor.cpp
)
target_include_directories(nexcomp_html_extractor_tests PRIVATE include)
add_test(NAME nexcomp_html_extractor COMMAND nexcomp_html_extractor_tests)

add_test(NAME nexcomp_version COMMAND nexcomp --version)

add_executable(nexcomp_msvc_tests
    tests/cpp/test_msvc_compatibility.cpp
    src/msvc/compatibility.cpp
)
target_include_directories(nexcomp_msvc_tests PRIVATE include)
add_test(NAME nexcomp_msvc_compatibility COMMAND nexcomp_msvc_tests)

add_executable(nexcomp_reasoning_tests
    tests/cpp/test_reasoning.cpp
    src/core/reasoning.cpp
    src/core/knowledge_base.cpp
)
target_include_directories(nexcomp_reasoning_tests PRIVATE include)
target_link_libraries(nexcomp_reasoning_tests PRIVATE SQLite::SQLite3)
add_test(NAME nexcomp_reasoning COMMAND nexcomp_reasoning_tests)

add_executable(nexcomp_persistent_memory_tests
    tests/cpp/test_persistent_memory.cpp
    src/core/persistent_memory.cpp
)
target_include_directories(nexcomp_persistent_memory_tests PRIVATE include)
target_link_libraries(nexcomp_persistent_memory_tests PRIVATE SQLite::SQLite3)
add_test(NAME nexcomp_persistent_memory COMMAND nexcomp_persistent_memory_tests)

add_executable(nexcomp_toolchain_tests
    tests/cpp/test_toolchain_scanner.cpp
    src/msvc/toolchain_scanner.cpp
)
target_include_directories(nexcomp_toolchain_tests PRIVATE include)
if(WIN32)
    target_link_libraries(nexcomp_toolchain_tests PRIVATE version)
endif()
add_test(NAME nexcomp_toolchain_scanner COMMAND nexcomp_toolchain_tests)

add_executable(nexcomp_tensor_tests tests/cpp/test_tensor.cpp)
target_link_libraries(nexcomp_tensor_tests PRIVATE nexcomp_models)
add_test(NAME nexcomp_tensor COMMAND nexcomp_tensor_tests)

add_executable(nexcomp_model_factory_tests tests/cpp/test_model_factory_core.cpp)
target_link_libraries(nexcomp_model_factory_tests PRIVATE nexcomp_models)
add_test(NAME nexcomp_model_factory_core COMMAND nexcomp_model_factory_tests)

add_executable(nexcomp_autograd_tests tests/cpp/test_autograd.cpp)
target_link_libraries(nexcomp_autograd_tests PRIVATE nexcomp_models)
add_test(NAME nexcomp_autograd_training COMMAND nexcomp_autograd_tests)

add_executable(nexcomp_training_tests tests/cpp/test_training_engine.cpp)
target_link_libraries(nexcomp_training_tests PRIVATE nexcomp_models)
add_test(NAME nexcomp_training_engine COMMAND nexcomp_training_tests)

add_executable(nexcomp_model_registry_tests tests/cpp/test_model_registry.cpp)
target_link_libraries(nexcomp_model_registry_tests PRIVATE nexcomp_models)
add_test(NAME nexcomp_model_registry COMMAND nexcomp_model_registry_tests)


add_executable(nexcomp_knowledge_extraction_tests
    tests/cpp/test_knowledge_extraction.cpp
    src/research/knowledge_extraction.cpp
    src/core/knowledge_base.cpp
)
target_include_directories(nexcomp_knowledge_extraction_tests PRIVATE include)
target_link_libraries(nexcomp_knowledge_extraction_tests PRIVATE SQLite::SQLite3)
add_test(NAME nexcomp_knowledge_extraction COMMAND nexcomp_knowledge_extraction_tests)


add_executable(nexcomp_learning_loop_tests
    tests/cpp/test_learning_loop.cpp
    src/research/learning_loop.cpp
    src/research/knowledge_extraction.cpp
    src/research/web_research.cpp
    src/research/html_extractor.cpp
    src/core/knowledge_base.cpp
    src/net/http_client.cpp
)
target_include_directories(nexcomp_learning_loop_tests PRIVATE include)
target_link_libraries(nexcomp_learning_loop_tests PRIVATE nexcomp_models SQLite::SQLite3)
if(WIN32)
    target_link_libraries(nexcomp_learning_loop_tests PRIVATE winhttp)
    target_compile_definitions(nexcomp_learning_loop_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
add_test(NAME nexcomp_learning_loop COMMAND nexcomp_learning_loop_tests)


add_executable(nexcomp_source_discovery_tests
    tests/cpp/test_source_discovery.cpp
    src/research/source_discovery.cpp
    src/net/http_client.cpp
)
target_include_directories(nexcomp_source_discovery_tests PRIVATE include)
if(WIN32)
    target_link_libraries(nexcomp_source_discovery_tests PRIVATE winhttp)
    target_compile_definitions(nexcomp_source_discovery_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
add_test(NAME nexcomp_source_discovery COMMAND nexcomp_source_discovery_tests)


add_executable(nexcomp_code_analysis_tests
    tests/cpp/test_code_analysis.cpp
    src/research/code_analysis.cpp
)
target_include_directories(nexcomp_code_analysis_tests PRIVATE include)
add_test(NAME nexcomp_code_analysis COMMAND nexcomp_code_analysis_tests)

add_executable(nexcomp_architecture_analysis_tests
    tests/cpp/test_architecture_analysis.cpp
    src/research/architecture_analysis.cpp
)
target_include_directories(nexcomp_architecture_analysis_tests PRIVATE include)
add_test(NAME nexcomp_architecture_analysis COMMAND nexcomp_architecture_analysis_tests)

add_executable(nexcomp_semantic_architecture_tests
    tests/cpp/test_semantic_architecture.cpp
    src/research/semantic_architecture.cpp
)
target_include_directories(nexcomp_semantic_architecture_tests PRIVATE include)
add_test(NAME nexcomp_semantic_architecture COMMAND nexcomp_semantic_architecture_tests)

add_executable(nexcomp_deep_code_intelligence_tests
    tests/cpp/test_deep_code_intelligence.cpp
    src/research/deep_code_intelligence.cpp
)
target_include_directories(nexcomp_deep_code_intelligence_tests PRIVATE include)
add_test(NAME nexcomp_deep_code_intelligence COMMAND nexcomp_deep_code_intelligence_tests)

add_executable(nexcomp_cross_language_intelligence_tests
    tests/cpp/test_cross_language_intelligence.cpp
    src/research/cross_language_intelligence.cpp
)
target_include_directories(nexcomp_cross_language_intelligence_tests PRIVATE include)
add_test(NAME nexcomp_cross_language_intelligence COMMAND nexcomp_cross_language_intelligence_tests)

add_executable(nexcomp_language_knowledge_tests
    tests/cpp/test_language_knowledge.cpp
    src/research/language_knowledge.cpp
    src/research/web_research.cpp
    src/research/html_extractor.cpp
    src/core/knowledge_base.cpp
    src/net/http_client.cpp
)
target_include_directories(nexcomp_language_knowledge_tests PRIVATE include)
target_link_libraries(nexcomp_language_knowledge_tests PRIVATE SQLite::SQLite3)
if(WIN32)
    target_link_libraries(nexcomp_language_knowledge_tests PRIVATE winhttp)
    target_compile_definitions(nexcomp_language_knowledge_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
add_test(NAME nexcomp_language_knowledge COMMAND nexcomp_language_knowledge_tests)

add_executable(nexcomp_semantic_language_tests
    tests/cpp/test_semantic_language.cpp
    src/research/semantic_language.cpp
    src/research/language_knowledge.cpp
    src/research/web_research.cpp
    src/research/html_extractor.cpp
    src/core/knowledge_base.cpp
    src/net/http_client.cpp
)
target_include_directories(nexcomp_semantic_language_tests PRIVATE include)
target_link_libraries(nexcomp_semantic_language_tests PRIVATE SQLite::SQLite3)
if(WIN32)
    target_link_libraries(nexcomp_semantic_language_tests PRIVATE winhttp)
    target_compile_definitions(nexcomp_semantic_language_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
add_test(NAME nexcomp_semantic_language COMMAND nexcomp_semantic_language_tests)

add_executable(nexcomp_autonomous_language_learning_tests
    tests/cpp/test_autonomous_language_learning.cpp
    src/research/autonomous_language_learning.cpp
    src/research/language_knowledge.cpp
    src/research/web_research.cpp
    src/research/html_extractor.cpp
    src/core/knowledge_base.cpp
    src/net/http_client.cpp
)
target_include_directories(nexcomp_autonomous_language_learning_tests PRIVATE include)
target_link_libraries(nexcomp_autonomous_language_learning_tests PRIVATE SQLite::SQLite3)
if(WIN32)
    target_link_libraries(nexcomp_autonomous_language_learning_tests PRIVATE winhttp)
    target_compile_definitions(nexcomp_autonomous_language_learning_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
add_test(NAME nexcomp_autonomous_language_learning COMMAND nexcomp_autonomous_language_learning_tests)

add_executable(nexcomp_repository_analysis_tests
    tests/cpp/test_repository_analysis.cpp
    src/research/repository_analysis.cpp
    src/research/code_analysis.cpp
    src/research/architecture_analysis.cpp
    src/research/semantic_architecture.cpp
    src/research/deep_code_intelligence.cpp
    src/research/cross_language_intelligence.cpp
    src/net/http_client.cpp
)
target_include_directories(nexcomp_repository_analysis_tests PRIVATE include)
if(WIN32)
    target_link_libraries(nexcomp_repository_analysis_tests PRIVATE winhttp)
    target_compile_definitions(nexcomp_repository_analysis_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
add_test(NAME nexcomp_repository_analysis COMMAND nexcomp_repository_analysis_tests)

install(TARGETS nexcomp RUNTIME DESTINATION bin)

add_executable(nexcomp_model_registry_sequential_tests tests/cpp/test_model_registry_sequential.cpp)
target_link_libraries(nexcomp_model_registry_sequential_tests PRIVATE nexcomp_models)
add_test(NAME nexcomp_model_registry_sequential COMMAND nexcomp_model_registry_sequential_tests)

add_executable(nexcomp_model_runtime_tests tests/cpp/test_model_runtime.cpp)
target_link_libraries(nexcomp_model_runtime_tests PRIVATE nexcomp_models)
add_test(NAME nexcomp_model_runtime COMMAND nexcomp_model_runtime_tests)

add_executable(nexcomp_model_connector_tests tests/cpp/test_model_connector.cpp)
target_link_libraries(nexcomp_model_connector_tests PRIVATE nexcomp_models)
add_test(NAME nexcomp_model_connector COMMAND nexcomp_model_connector_tests)

add_executable(nexcomp_model_formats_tests tests/cpp/test_model_formats.cpp)
target_link_libraries(nexcomp_model_formats_tests PRIVATE nexcomp_models)
add_test(NAME nexcomp_model_formats COMMAND nexcomp_model_formats_tests)

add_executable(nexcomp_model_orchestrator_tests tests/cpp/test_model_orchestrator.cpp)
target_link_libraries(nexcomp_model_orchestrator_tests PRIVATE nexcomp_models)
add_test(NAME nexcomp_model_orchestrator COMMAND nexcomp_model_orchestrator_tests)

add_executable(nexcomp_model_discovery_tests tests/cpp/test_model_discovery.cpp)
target_link_libraries(nexcomp_model_discovery_tests PRIVATE nexcomp_models)
add_test(NAME nexcomp_model_discovery COMMAND nexcomp_model_discovery_tests)

add_executable(nexcomp_model_creation_tests tests/cpp/test_model_creation.cpp)
target_link_libraries(nexcomp_model_creation_tests PRIVATE nexcomp_models)
add_test(NAME nexcomp_model_creation COMMAND nexcomp_model_creation_tests)

add_executable(nexcomp_web_research_tests
    tests/cpp/test_web_research.cpp
    src/research/web_research.cpp
    src/research/html_extractor.cpp
    src/core/knowledge_base.cpp
    src/net/http_client.cpp
)
target_include_directories(nexcomp_web_research_tests PRIVATE include)
target_link_libraries(nexcomp_web_research_tests PRIVATE SQLite::SQLite3)
if(WIN32)
    target_link_libraries(nexcomp_web_research_tests PRIVATE winhttp)
    target_compile_definitions(nexcomp_web_research_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
add_test(NAME nexcomp_web_research COMMAND nexcomp_web_research_tests)

# Keep test assertions active in Release builds (MSVC /O2 and other release
# configurations normally define NDEBUG, which would otherwise erase assert()).
set(NEXCOMP_TEST_TARGETS
    nexcomp_html_extractor_tests
    nexcomp_msvc_tests
    nexcomp_reasoning_tests
    nexcomp_toolchain_tests
    nexcomp_tensor_tests
    nexcomp_model_factory_tests
    nexcomp_autograd_tests
    nexcomp_training_tests
    nexcomp_model_registry_tests
    nexcomp_model_registry_sequential_tests
    nexcomp_model_runtime_tests
    nexcomp_model_connector_tests
    nexcomp_model_formats_tests
    nexcomp_model_orchestrator_tests
    nexcomp_model_discovery_tests
    nexcomp_model_creation_tests
    nexcomp_web_research_tests
    nexcomp_knowledge_extraction_tests
    nexcomp_learning_loop_tests
    nexcomp_source_discovery_tests
    nexcomp_repository_analysis_tests
    nexcomp_architecture_analysis_tests
    nexcomp_semantic_architecture_tests
    nexcomp_deep_code_intelligence_tests
    nexcomp_cross_language_intelligence_tests
    nexcomp_language_knowledge_tests
    nexcomp_semantic_language_tests
    nexcomp_autonomous_language_learning_tests
    nexcomp_code_analysis_tests
)
if(MSVC)
    foreach(test_target IN LISTS NEXCOMP_TEST_TARGETS)
        target_compile_options(${test_target} PRIVATE /UNDEBUG)
    endforeach()
else()
    foreach(test_target IN LISTS NEXCOMP_TEST_TARGETS)
        target_compile_options(${test_target} PRIVATE -UNDEBUG)
    endforeach()
endif()

add_executable(nexcomp_knowledge_retrieval_tests
    tests/cpp/test_knowledge_retrieval.cpp
    src/core/knowledge_retrieval.cpp
    src/core/persistent_memory.cpp
)
target_include_directories(nexcomp_knowledge_retrieval_tests PRIVATE include)
target_link_libraries(nexcomp_knowledge_retrieval_tests PRIVATE SQLite::SQLite3)
add_test(NAME nexcomp_knowledge_retrieval COMMAND nexcomp_knowledge_retrieval_tests)

add_executable(nexcomp_knowledge_graph_tests
    tests/cpp/test_knowledge_graph.cpp
    src/core/knowledge_graph.cpp
    src/core/persistent_memory.cpp
)
target_include_directories(nexcomp_knowledge_graph_tests PRIVATE include)
target_link_libraries(nexcomp_knowledge_graph_tests PRIVATE SQLite::SQLite3)
add_test(NAME nexcomp_knowledge_graph COMMAND nexcomp_knowledge_graph_tests)
if(MSVC)
    target_compile_options(nexcomp_knowledge_graph_tests PRIVATE /UNDEBUG)
else()
    target_compile_options(nexcomp_knowledge_graph_tests PRIVATE -UNDEBUG)
endif()

add_executable(nexcomp_knowledge_graph_intelligence_tests
    tests/cpp/test_knowledge_graph_intelligence.cpp
    src/core/knowledge_graph_intelligence.cpp
    src/core/knowledge_graph.cpp
    src/core/persistent_memory.cpp
)
target_include_directories(nexcomp_knowledge_graph_intelligence_tests PRIVATE include)
target_link_libraries(nexcomp_knowledge_graph_intelligence_tests PRIVATE SQLite::SQLite3)
add_test(NAME nexcomp_knowledge_graph_intelligence COMMAND nexcomp_knowledge_graph_intelligence_tests)
if(MSVC)
    target_compile_options(nexcomp_knowledge_graph_intelligence_tests PRIVATE /UNDEBUG)
else()
    target_compile_options(nexcomp_knowledge_graph_intelligence_tests PRIVATE -UNDEBUG)
endif()

add_executable(nexcomp_autonomous_training_tests
    tests/cpp/test_autonomous_training.cpp
)
target_link_libraries(nexcomp_autonomous_training_tests PRIVATE nexcomp_models)
add_test(NAME nexcomp_autonomous_training COMMAND nexcomp_autonomous_training_tests)
if(MSVC)
    target_compile_options(nexcomp_autonomous_training_tests PRIVATE /UNDEBUG)
else()
    target_compile_options(nexcomp_autonomous_training_tests PRIVATE -UNDEBUG)
endif()

add_executable(nexcomp_model_benchmark_tests
    tests/cpp/test_model_benchmark.cpp
)
target_link_libraries(nexcomp_model_benchmark_tests PRIVATE nexcomp_models)
add_test(NAME nexcomp_model_benchmark COMMAND nexcomp_model_benchmark_tests)
if(MSVC)
    target_compile_options(nexcomp_model_benchmark_tests PRIVATE /UNDEBUG)
else()
    target_compile_options(nexcomp_model_benchmark_tests PRIVATE -UNDEBUG)
endif()

add_executable(nexcomp_model_evolution_tests
    tests/cpp/test_model_evolution.cpp
)
target_link_libraries(nexcomp_model_evolution_tests PRIVATE nexcomp_models)
add_test(NAME nexcomp_model_evolution COMMAND nexcomp_model_evolution_tests)
if(MSVC)
    target_compile_options(nexcomp_model_evolution_tests PRIVATE /UNDEBUG)
else()
    target_compile_options(nexcomp_model_evolution_tests PRIVATE -UNDEBUG)
endif()

add_executable(nexcomp_text_dataset_builder_tests
    tests/cpp/test_text_dataset_builder.cpp
)
target_link_libraries(nexcomp_text_dataset_builder_tests PRIVATE nexcomp_models)
add_test(NAME nexcomp_text_dataset_builder COMMAND nexcomp_text_dataset_builder_tests)
if(MSVC)
    target_compile_options(nexcomp_text_dataset_builder_tests PRIVATE /UNDEBUG)
else()
    target_compile_options(nexcomp_text_dataset_builder_tests PRIVATE -UNDEBUG)
endif()

add_executable(nexcomp_autonomous_research_planner_tests
    tests/cpp/test_autonomous_research_planner.cpp
    src/research/autonomous_research_planner.cpp
    src/core/knowledge_retrieval.cpp
    src/core/persistent_memory.cpp
    src/core/knowledge_base.cpp
    src/research/source_discovery.cpp
    src/net/http_client.cpp
)
target_include_directories(nexcomp_autonomous_research_planner_tests PRIVATE include)
target_link_libraries(nexcomp_autonomous_research_planner_tests PRIVATE SQLite::SQLite3)
if(WIN32)
    target_link_libraries(nexcomp_autonomous_research_planner_tests PRIVATE winhttp)
    target_compile_definitions(nexcomp_autonomous_research_planner_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
add_test(NAME nexcomp_autonomous_research_planner COMMAND nexcomp_autonomous_research_planner_tests)
if(MSVC)
    target_compile_options(nexcomp_autonomous_research_planner_tests PRIVATE /UNDEBUG)
else()
    target_compile_options(nexcomp_autonomous_research_planner_tests PRIVATE -UNDEBUG)
endif()

add_executable(nexcomp_hypothesis_engine_tests
    tests/cpp/test_hypothesis_engine.cpp
    src/research/hypothesis_engine.cpp
    src/core/persistent_memory.cpp
)
target_include_directories(nexcomp_hypothesis_engine_tests PRIVATE include)
target_link_libraries(nexcomp_hypothesis_engine_tests PRIVATE SQLite::SQLite3)
add_test(NAME nexcomp_hypothesis_engine COMMAND nexcomp_hypothesis_engine_tests)
if(MSVC)
    target_compile_options(nexcomp_hypothesis_engine_tests PRIVATE /UNDEBUG)
else()
    target_compile_options(nexcomp_hypothesis_engine_tests PRIVATE -UNDEBUG)
endif()

add_executable(nexcomp_experiment_engine_tests
    tests/cpp/test_experiment_engine.cpp
    src/research/experiment_engine.cpp
    src/research/hypothesis_engine.cpp
    src/core/persistent_memory.cpp
)
target_include_directories(nexcomp_experiment_engine_tests PRIVATE include)
target_link_libraries(nexcomp_experiment_engine_tests PRIVATE SQLite::SQLite3)
add_test(NAME nexcomp_experiment_engine COMMAND nexcomp_experiment_engine_tests)
if(MSVC)
    target_compile_options(nexcomp_experiment_engine_tests PRIVATE /UNDEBUG)
else()
    target_compile_options(nexcomp_experiment_engine_tests PRIVATE -UNDEBUG)
endif()

add_executable(nexcomp_research_intelligence_tests
    tests/cpp/test_research_intelligence.cpp
    src/research/research_intelligence.cpp
    src/core/persistent_memory.cpp
)
target_include_directories(nexcomp_research_intelligence_tests PRIVATE include)
target_link_libraries(nexcomp_research_intelligence_tests PRIVATE SQLite::SQLite3)
add_test(NAME nexcomp_research_intelligence COMMAND nexcomp_research_intelligence_tests)
if(MSVC)
    target_compile_options(nexcomp_research_intelligence_tests PRIVATE /UNDEBUG)
else()
    target_compile_options(nexcomp_research_intelligence_tests PRIVATE -UNDEBUG)
endif()


add_executable(nexcomp_self_monitoring_tests
    tests/cpp/test_self_monitoring.cpp
    src/core/self_monitoring.cpp
    src/core/persistent_memory.cpp
)
target_include_directories(nexcomp_self_monitoring_tests PRIVATE include)
target_link_libraries(nexcomp_self_monitoring_tests PRIVATE SQLite::SQLite3)
add_test(NAME nexcomp_self_monitoring COMMAND nexcomp_self_monitoring_tests)
if(MSVC)
    target_compile_options(nexcomp_self_monitoring_tests PRIVATE /UNDEBUG)
else()
    target_compile_options(nexcomp_self_monitoring_tests PRIVATE -UNDEBUG)
endif()

add_executable(nexcomp_autonomous_planning_tests
    tests/cpp/test_autonomous_planning.cpp
    src/core/autonomous_planning.cpp
    src/core/self_monitoring.cpp
    src/core/persistent_memory.cpp
)
target_include_directories(nexcomp_autonomous_planning_tests PRIVATE include)
target_link_libraries(nexcomp_autonomous_planning_tests PRIVATE SQLite::SQLite3)
add_test(NAME nexcomp_autonomous_planning COMMAND nexcomp_autonomous_planning_tests)
if(MSVC)
    target_compile_options(nexcomp_autonomous_planning_tests PRIVATE /UNDEBUG)
else()
    target_compile_options(nexcomp_autonomous_planning_tests PRIVATE -UNDEBUG)
endif()

add_executable(nexcomp_self_improvement_tests
    tests/cpp/test_self_improvement.cpp
    src/core/self_improvement.cpp
    src/core/self_monitoring.cpp
    src/core/persistent_memory.cpp
)
target_include_directories(nexcomp_self_improvement_tests PRIVATE include)
target_link_libraries(nexcomp_self_improvement_tests PRIVATE SQLite::SQLite3)
add_test(NAME nexcomp_self_improvement COMMAND nexcomp_self_improvement_tests)
if(MSVC)
    target_compile_options(nexcomp_self_improvement_tests PRIVATE /UNDEBUG)
else()
    target_compile_options(nexcomp_self_improvement_tests PRIVATE -UNDEBUG)
endif()

add_executable(nexcomp_autonomous_runtime_tests
    tests/cpp/test_autonomous_runtime.cpp
    src/core/autonomous_runtime.cpp
    src/core/autonomous_planning.cpp
    src/core/self_improvement.cpp
    src/core/self_monitoring.cpp
    src/research/research_intelligence.cpp
    src/core/persistent_memory.cpp
)
target_include_directories(nexcomp_autonomous_runtime_tests PRIVATE include)
target_link_libraries(nexcomp_autonomous_runtime_tests PRIVATE SQLite::SQLite3)
add_test(NAME nexcomp_autonomous_runtime COMMAND nexcomp_autonomous_runtime_tests)
if(MSVC)
    target_compile_options(nexcomp_autonomous_runtime_tests PRIVATE /UNDEBUG)
else()
    target_compile_options(nexcomp_autonomous_runtime_tests PRIVATE -UNDEBUG)
endif()
