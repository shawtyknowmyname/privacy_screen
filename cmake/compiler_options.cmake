# Flags shared by every first-party target. Targets link this PRIVATE so the
# flags never reach third-party code built by vcpkg.
add_library(privacy_screen_build_options INTERFACE)

target_compile_options(privacy_screen_build_options INTERFACE
    $<$<COMPILE_LANGUAGE:CXX>:/W4 /permissive- /utf-8 /Zc:__cplusplus /EHsc /guard:cf>
)

target_link_options(privacy_screen_build_options INTERFACE
    /guard:cf
    /CETCOMPAT
    # Static imports load from System32 only. The exe runs elevated, often from a Downloads
    # folder, where a planted DLL with a system name would otherwise be picked up first.
    /DEPENDENTLOADFLAG:0x800
    # `/DEBUG` makes the linker write the PDB but also switches off `/OPT:REF` and `/OPT:ICF`,
    # so they are restored explicitly.
    $<$<CONFIG:Release>:/DEBUG /OPT:REF /OPT:ICF>
)

target_compile_definitions(privacy_screen_build_options INTERFACE
    _CRT_SECURE_NO_WARNINGS
    NOMINMAX
    WIN32_LEAN_AND_MEAN
    UNICODE
    _UNICODE
)
