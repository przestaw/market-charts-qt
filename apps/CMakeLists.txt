# ==== CLI EXECUTABLE TARGET ====
add_executable(cpp_template_cli
  main.cpp
)

# NOTE: Link against the namespaced alias `cpp_template::cpp_template` with
# `PRIVATE` scope so missing target names fail at CMake configure time rather
# than producing cryptic unresolved linker errors.
target_link_libraries(cpp_template_cli
  PRIVATE
    cpp_template::cpp_template
)

cpp_template_configure_target(cpp_template_cli FOLDER "Apps")

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Charts Network)
include(FetchContent)
FetchContent_Declare(fkYAML
  URL https://codeload.github.com/fktn-k/fkYAML/tar.gz/refs/tags/v0.5.0
  URL_HASH SHA256=eaab648ff79d4688a8fb41f36a83211e56df3287e1d7ccfb2d09c5daed318143
  SYSTEM
)
FetchContent_MakeAvailable(fkYAML)

add_library(market_data STATIC price_source.hpp nbp.cpp settings.cpp)
set_target_properties(market_data PROPERTIES AUTOMOC ON)
cpp_template_configure_target(market_data FOLDER "Apps")
target_compile_features(market_data PUBLIC cxx_std_23)
target_link_libraries(market_data PUBLIC Qt6::Network PRIVATE fkYAML::fkYAML)
target_include_directories(market_data PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

add_executable(market-charts-qt application.cpp mainwindow.cpp mainwindow.hpp mainwindow.ui)
set_target_properties(market-charts-qt PROPERTIES AUTOUIC ON)
cpp_template_configure_target(market-charts-qt FOLDER "Apps")
target_link_libraries(market-charts-qt PRIVATE Qt6::Widgets Qt6::Charts market_data)
if(MSVC)
  target_compile_options(market_data PRIVATE /utf-8)
  target_compile_options(market-charts-qt PRIVATE /utf-8)
endif()
configure_file(market-charts.yaml market-charts.yaml COPYONLY)
if(CPP_TEMPLATE_INSTALL)
  install(TARGETS market-charts-qt RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
  install(FILES market-charts.yaml DESTINATION "${CMAKE_INSTALL_BINDIR}")
endif()
