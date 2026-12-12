# The display name and project(VERSION) are written down only here; the
# header and the manifest are generated from them.
set(PRIVACY_SCREEN_DISPLAY_NAME "Privacy Screen")
set(PRIVACY_SCREEN_GENERATED_DIR ${PROJECT_BINARY_DIR}/generated)

configure_file(
    ${PROJECT_SOURCE_DIR}/cmake/product_info.h.in
    ${PRIVACY_SCREEN_GENERATED_DIR}/product_info.h
    @ONLY
)
configure_file(
    ${PROJECT_SOURCE_DIR}/src/app/app.manifest.in
    ${PRIVACY_SCREEN_GENERATED_DIR}/app.manifest
    @ONLY
)

add_library(privacy_screen_product_info INTERFACE)
target_include_directories(privacy_screen_product_info INTERFACE ${PRIVACY_SCREEN_GENERATED_DIR})
