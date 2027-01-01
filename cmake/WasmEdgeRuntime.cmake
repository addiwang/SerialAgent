# SerialAgent — WasmEdge 0.14.1 runtime preparation (GPL-3.0-or-later)
# Downloads the official WasmEdge release matching RightGate gateway (0.14.1) with pinned sha256,
# or reuses WASMEDGE_ROOT / build/wasmedge-sdk offline. Nothing from WasmEdge is committed to git.

include_guard(GLOBAL)

set(SA_WASMEDGE_VERSION "0.14.1")
set(WASMEDGE_ROOT "${CMAKE_BINARY_DIR}/wasmedge-sdk" CACHE PATH "Path to unpacked WasmEdge 0.14.1 runtime (include/ and lib/)")

if(CMAKE_SYSTEM_PROCESSOR MATCHES "arm64|aarch64")
  set(SA_WASMEDGE_ASSET "WasmEdge-0.14.1-darwin_arm64.tar.gz")
  set(SA_WASMEDGE_SHA256 "38dd10f4e78d339be91e0c3501055d4dad9bf08c3dc648e07a30df9bea2d6c4a")
else()
  set(SA_WASMEDGE_ASSET "WasmEdge-0.14.1-darwin_x86_64.tar.gz")
  set(SA_WASMEDGE_SHA256 "96d01cf083d4f7e1c55683dc4b60acca6d8517ad901e2d7b4b5d64ca9a6532e0")
endif()

if(NOT EXISTS "${WASMEDGE_ROOT}/lib/libwasmedge.dylib" OR NOT EXISTS "${WASMEDGE_ROOT}/include/wasmedge/wasmedge.h")
  set(SA_WASMEDGE_DL_DIR "${CMAKE_BINARY_DIR}/downloads/wasmedge")
  file(MAKE_DIRECTORY "${SA_WASMEDGE_DL_DIR}")
  set(SA_WASMEDGE_TGZ "${SA_WASMEDGE_DL_DIR}/${SA_WASMEDGE_ASSET}")
  set(SA_WASMEDGE_URL "https://github.com/WasmEdge/WasmEdge/releases/download/0.14.1/${SA_WASMEDGE_ASSET}")
  message(STATUS "Downloading WasmEdge ${SA_WASMEDGE_VERSION} runtime: ${SA_WASMEDGE_URL}")
  file(DOWNLOAD "${SA_WASMEDGE_URL}" "${SA_WASMEDGE_TGZ}"
       EXPECTED_HASH "SHA256=${SA_WASMEDGE_SHA256}"
       SHOW_PROGRESS
       STATUS SA_WASMEDGE_DL_STATUS
       TIMEOUT 180)
  list(GET SA_WASMEDGE_DL_STATUS 0 SA_WASMEDGE_DL_CODE)
  if(NOT SA_WASMEDGE_DL_CODE EQUAL 0)
    message(FATAL_ERROR "WasmEdge download failed: ${SA_WASMEDGE_DL_STATUS}. Pass -DWASMEDGE_ROOT=<local unpacked dir> for offline builds.")
  endif()
  file(MAKE_DIRECTORY "${SA_WASMEDGE_DL_DIR}/extract")
  execute_process(COMMAND ${CMAKE_COMMAND} -E tar xzf "${SA_WASMEDGE_TGZ}"
                  WORKING_DIRECTORY "${SA_WASMEDGE_DL_DIR}/extract"
                  RESULT_VARIABLE SA_WASMEDGE_TAR_RES)
  if(NOT SA_WASMEDGE_TAR_RES EQUAL 0)
    message(FATAL_ERROR "Failed to extract WasmEdge archive")
  endif()
  file(MAKE_DIRECTORY "${WASMEDGE_ROOT}")
  file(COPY "${SA_WASMEDGE_DL_DIR}/extract/WasmEdge-0.14.1-Darwin/"
       DESTINATION "${WASMEDGE_ROOT}"
       USE_SOURCE_PERMISSIONS)
endif()

set(WASMEDGE_INCLUDE_DIR "${WASMEDGE_ROOT}/include")
set(WASMEDGE_LIB_DIR "${WASMEDGE_ROOT}/lib")
set(WASMEDGE_DYLIB "${WASMEDGE_LIB_DIR}/libwasmedge.0.dylib")
if(NOT EXISTS "${WASMEDGE_DYLIB}")
  set(WASMEDGE_DYLIB "${WASMEDGE_LIB_DIR}/libwasmedge.0.1.0.dylib")
endif()
