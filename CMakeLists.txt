cmake_minimum_required(VERSION 3.16)
project(xxl4keclap CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# --- Plugin CLAP ---
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/src/plugin.cpp)
  add_library(xxl4ke SHARED
    src/plugin.cpp
    src/gui.cpp
  )
  target_include_directories(xxl4ke PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/clap/include
  )
  set_target_properties(xxl4ke PROPERTIES
    PREFIX ""
    SUFFIX ".clap"
    OUTPUT_NAME "dmlxxl4ke"   # 2-dic: renombrado Apolo->DML (build/dmlxxl4ke.clap)
    C_VISIBILITY_PRESET hidden
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
  )
  target_compile_options(xxl4ke PRIVATE -O2 -fPIC)
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(X11 REQUIRED x11)
  pkg_check_modules(CAIRO REQUIRED cairo)
  target_include_directories(xxl4ke PRIVATE ${X11_INCLUDE_DIRS} ${CAIRO_INCLUDE_DIRS})
  target_link_libraries(xxl4ke PRIVATE ${X11_LIBRARIES} ${CAIRO_LIBRARIES} m pthread dl)

  add_executable(clap_host_test test/host.cpp)
  target_include_directories(clap_host_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/clap/include
  )
  target_compile_features(clap_host_test PRIVATE cxx_std_17)
  target_link_libraries(clap_host_test PRIVATE dl m pthread)

  add_custom_target(install-clap
    COMMAND ${CMAKE_COMMAND} -E make_directory $ENV{HOME}/.clap
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:xxl4ke> $ENV{HOME}/.clap/dmlxxl4ke.clap
    DEPENDS xxl4ke
  )
endif()

# --- Probes DSP (header-only, fase 2) ---
foreach(probe probe_dials probe_eq probe_filters probe_drive probe_mk probe_dyn_curve probe_dyn_ar probe_route probe_link probe_meter probe_gate_hyst probe_gate_mat probe_eq_pop probe_toggles probe_atk probe_gate_atk probe_fast probe_rel probe_demos)
  if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test/${probe}.cpp)
    add_executable(${probe} test/${probe}.cpp)
    target_include_directories(${probe} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_features(${probe} PRIVATE cxx_std_17)
    target_compile_options(${probe} PRIVATE -O2)
    target_link_libraries(${probe} PRIVATE m)
    if(probe STREQUAL "probe_fast" OR probe STREQUAL "probe_demos")   # estos probes cargan el .clap: necesitan clap/ y dl
      target_include_directories(${probe} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/third_party/clap/include)
      target_link_libraries(${probe} PRIVATE dl pthread)
    endif()
  endif()
endforeach()
