####
# F Prime CMakeLists.txt:
#
# SOURCES: list of source files (to be compiled)
# AUTOCODER_INPUTS: list of files to be passed to the autocoders
# DEPENDS: list of libraries that this module depends on
#
# More information in the F Prime CMake API documentation:
# https://fprime.jpl.nasa.gov/devel/docs/reference/api/cmake/API/
#
####

register_fprime_library(
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/ComFlowSplitter.cpp"
  AUTOCODER_INPUTS
    "${CMAKE_CURRENT_LIST_DIR}/ComFlowSplitter.fpp"
  DEPENDS
    Fw_Types
    Fw_Buffer
)

register_fprime_ut(
  SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/ComFlowSplitterTestMain.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/ComFlowSplitterTester.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/test/ut/Rules/Rules.cpp"
  AUTOCODER_INPUTS
    "${CMAKE_CURRENT_LIST_DIR}/ComFlowSplitter.fpp"
  DEPENDS
    Fw_Types
    Fw_Buffer
    STest
  UT_AUTO_HELPERS
)
