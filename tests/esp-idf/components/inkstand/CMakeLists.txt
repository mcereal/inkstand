# The repository itself, as the component a project gets by putting inkstand under components/.
# A wrapper because ESP-IDF names a component after its directory, and a checkout's is not
# always called inkstand.
include(${CMAKE_CURRENT_LIST_DIR}/../../../../cmake/esp-idf.cmake)
