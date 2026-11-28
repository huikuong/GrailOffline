cmake_minimum_required(VERSION 3.20)
project(GrailOffline LANGUAGES CXX)

set(PROTOBUF_SOURCE_DIR "" CACHE PATH "Root folder of Protobuf 3.0.0 source")
set(PROTOBUF_LIBRARY "" CACHE FILEPATH "Path to the static Protobuf 3.0.0 library")
if(NOT EXISTS "${PROTOBUF_SOURCE_DIR}/src/google/protobuf/message.h" OR
   NOT EXISTS "${PROTOBUF_LIBRARY}")
  message(FATAL_ERROR "Set PROTOBUF_SOURCE_DIR and PROTOBUF_LIBRARY to Protobuf 3.0.0")
endif()

file(GLOB role_sources CONFIGURE_DEPENDS "role/*.cpp")
add_library(grail_rules OBJECT
  offline_bridge.cpp card_catalog.cpp match_ui.cpp local_skills.cpp ai_resources.cpp
  GameGrail.cpp GameGrailCommon.cpp GrailState.cpp PlayerEntity.cpp CardEntity.cpp
  base.pb.cc action_respond.pb.cc ${role_sources})
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set_target_properties(grail_rules PROPERTIES CXX_STANDARD 14 CXX_STANDARD_REQUIRED ON)
target_include_directories(grail_rules PUBLIC .)
target_include_directories(grail_rules SYSTEM PUBLIC "${PROTOBUF_SOURCE_DIR}/src")
target_link_libraries(grail_rules PUBLIC "${PROTOBUF_LIBRARY}" gdiplus shell32)
if(MINGW)
  target_link_options(grail_rules INTERFACE -static)
  target_compile_options(grail_rules PUBLIC -fms-extensions -Wno-deprecated-declarations)
endif()
add_executable(GrailOffline offline_main.cpp)
target_link_libraries(GrailOffline PRIVATE grail_rules)
option(GRAIL_SKILL_TESTS "Build local decision and skill-resolution scenarios" OFF)
if(GRAIL_SKILL_TESTS)
  enable_testing()
  add_executable(skill_scenarios tests/skill_scenarios.cpp)
  target_link_libraries(skill_scenarios PRIVATE grail_rules)
  add_test(NAME skill_scenarios COMMAND skill_scenarios "${CMAKE_CURRENT_SOURCE_DIR}/cardDB.txt")
  add_executable(anniversary_scenarios tests/anniv_middle_cases.cpp)
  target_link_libraries(anniversary_scenarios PRIVATE grail_rules)
  add_test(NAME anniversary_scenarios COMMAND anniversary_scenarios "${CMAKE_CURRENT_SOURCE_DIR}/cardDB.txt")
endif()
add_custom_command(TARGET GrailOffline POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
    "${CMAKE_CURRENT_SOURCE_DIR}/cardDB.txt" "$<TARGET_FILE_DIR:GrailOffline>/cardDB.txt")
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/card-index.tsv")
  add_custom_command(TARGET GrailOffline POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
      "${CMAKE_CURRENT_SOURCE_DIR}/card-index.tsv" "$<TARGET_FILE_DIR:GrailOffline>/card-index.tsv")
endif()
