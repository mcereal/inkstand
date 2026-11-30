# inkstand as an ESP-IDF component: what CMakeLists.txt does instead of the rest of itself when
# ESP-IDF's build includes it (ESP_PLATFORM is set). Put the repository under a project's
# components/ as inkstand, beside inkwell and inkcell (each a component the same way), and
# `REQUIRES inkstand`.
#
# Both halves, as one component: persist/ (headless) and form/, nav/ and app/ over inkcell. The
# control socket is a Unix socket and ESP-IDF has no AF_UNIX, so app/ builds the file that refuses,
# as Windows does.
#
# The host's warnings but two: ESP-IDF's own headers use asm and #include_next, so this build is
# gnu17 without -Wpedantic. The host builds hold the code to strict C17.
set(inkstand_root ${CMAKE_CURRENT_LIST_DIR}/..)
set(s ${inkstand_root}/src)
idf_component_register(
    SRCS
        ${s}/persist/fields.c ${s}/persist/journal.c ${s}/persist/keys.c ${s}/persist/recent.c
        ${s}/form/codec.c ${s}/form/field.c ${s}/form/scale.c
        ${s}/nav/dialog.c ${s}/nav/frame_scheduler.c ${s}/nav/toast.c
        ${s}/app/control_unavailable.c ${s}/app/scene.c
    INCLUDE_DIRS ${inkstand_root}/include
    REQUIRES inkwell inkcell)
target_compile_options(${COMPONENT_LIB} PRIVATE
    -std=gnu17 -Wall -Wextra -Wconversion -Wshadow -Wcast-align -Wstrict-prototypes
    -Wmissing-prototypes -Wformat=2)
