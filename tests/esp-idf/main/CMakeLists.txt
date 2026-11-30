idf_component_register(SRCS main.c REQUIRES inkstand inkwell)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Wconversion)
