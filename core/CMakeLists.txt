file(GLOB CORE_SRC CONFIGURE_DEPENDS src/*.cpp)
add_library(revlab_core STATIC ${CORE_SRC} src/miniaudio_impl.c)
target_include_directories(revlab_core PUBLIC include src)
target_include_directories(revlab_core PRIVATE ../third_party/miniaudio)
if(MSVC)
  target_compile_options(revlab_core PRIVATE /W3 /O2)
else()
  target_compile_options(revlab_core PRIVATE $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra>
    -O3 -fno-math-errno -fno-trapping-math
    # Without this the compiler joins a multiplication and an addition where it likes, and a change of layout that leaves
    # the arithmetic alone still moves last digits. The spark search turns those into 0.1% at 2000 rpm.
    -ffp-contract=off)
  # AVX2 and FMA are on every x86 laptop since about 2013. See DECISIONS.md.
  if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64")
    target_compile_options(revlab_core PRIVATE -march=x86-64-v3)
  endif()
endif()
# The pipe loops vectorise only when the compiler may assume finite numbers. Nothing in that file tests for NaN.
if(NOT MSVC)
  set_source_files_properties(src/pipes.cpp src/field_gas.cpp PROPERTIES COMPILE_OPTIONS "-ffast-math;-ffp-contract=fast")
endif()
find_package(Threads REQUIRED)
target_link_libraries(revlab_core PUBLIC Threads::Threads ${CMAKE_DL_LIBS})
if(UNIX)
  target_link_libraries(revlab_core PUBLIC m)
endif()
