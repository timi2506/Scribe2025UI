add_library(kppmods-scribe-2025-features SHARED scribe2025.cpp)
set_target_properties(kppmods-scribe-2025-features PROPERTIES CXX_STANDARD 17 LIBRARY_OUTPUT_DIRECTORY "${KPPMODS_NATIVE_OUTPUT}/modules")
target_link_libraries(kppmods-scribe-2025-features PRIVATE kppmods-build dl)
