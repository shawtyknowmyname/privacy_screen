# Flags shared by every first-party target. Targets link this PRIVATE so the
# flags never reach third-party code built by vcpkg.
add_library(privacy_screen_build_options INTERFACE)

target_compile_options(privacy_screen_build_options INTERFACE
    $<$<COMPILE_LANGUAGE:CXX>:/W4 /permissive- /utf-8 /Zc:__cplusplus /EHsc>
)

# `/DEBUG` makes the linker write the PDB but also switches off `/OPT:REF` and `/OPT:ICF`, so
# they are restored explicitly.
target_link_options(privacy_screen_build_options INTERFACE
    $<$<CONFIG:Release>:/DEBUG /OPT:REF /OPT:ICF>
)

target_compile_definitions(privacy_screen_build_options INTERFACE
    _CRT_SECURE_NO_WARNINGS
    NOMINMAX
    WIN32_LEAN_AND_MEAN
    UNICODE
    _UNICODE
)
