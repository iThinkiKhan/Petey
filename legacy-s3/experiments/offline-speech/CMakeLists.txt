# An ESP-IDF component, deliberately absent from the production PlatformIO build.
idf_component_register(SRCS "MultiNetAdapter.cpp" INCLUDE_DIRS "." REQUIRES esp-sr)
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
