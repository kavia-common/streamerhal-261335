cmake_minimum_required(VERSION 1.6.3)

PROJECT(xstream_test)

IF("$ENV{XCAM_MODEL}" STREQUAL "XHB1" OR "$ENV{XCAM_MODEL}" STREQUAL "XHC3")
  set(SHADOW_ROOT_LIB_PATH "${STAGING_DIR_TARGET}/sdk/fsroot/src/vendor/img/fs/shadow_root/usr/lib")
  set(AMBA_DIR_PATH "${STAGING_DIR_TARGET}/usr/include/amba")
  set(STREAMER_PATH "${RDK_PROJECT_ROOT_PATH}/streamer")
ELSE()
  set(SHADOW_ROOT_LIB_PATH "${RDK_PROJECT_ROOT_PATH}/sdk/fsroot/src/vendor/img/fs/shadow_root/usr/lib")
  set(AMBA_DIR_PATH "${RDK_PROJECT_ROOT_PATH}/sdk/fsroot/src/amba")
  set(STREAMER_PATH "${RDK_PROJECT_ROOT_PATH}/camera-hal/streamer")
ENDIF()

# ---------- Adding required definition flags ---------------------------------

ADD_DEFINITIONS(-DOPTIMIZED_PARSER)

IF("$ENV{XCAM_MODEL}" STREQUAL "XHB1" OR "$ENV{XCAM_MODEL}" STREQUAL "XHC3")
  ADD_DEFINITIONS(-DBREAKPAD)
ENDIF()

# ---------- Setting CXX compiler standard -------------------------------------

IF(NOT("$ENV{XCAM_MODEL}" STREQUAL "XHB1" OR "$ENV{XCAM_MODEL}" STREQUAL "XHC3"))
  set(CMAKE_CXX_STANDARD 11)
  set(CMAKE_CXX_STANDARD_REQUIRED True)
ENDIF()

# ---------- Adding source files --------------------------------------------------

FILE(GLOB_RECURSE SOURCES
        "xstream_test_app.cpp"
     )

# ---------- Adding library & executables to be built ----------------------------------------

ADD_EXECUTABLE(${PROJECT_NAME} ${SOURCES})

# ---------- Adding compiler flags -----------------------------------------------

INCLUDE_DIRECTORIES( "../"
                    ${INCLUDE_DIR_PATH}
                    ${AMBA_DIR_PATH}
                    ${AMBA_DIR_PATH}/include/${SOC_VERSION}
                    ${STREAMER_PATH}
                    ${STREAMER_PATH}/soc
                    ${STREAMER_PATH}/xBroker/
                    ${STREAMER_PATH}/xBroker/xProducer/include
                    ${STREAMER_PATH}/xaudio
# Legacy specific
                    ${AMBA_DIR_PATH}/include
                   )

IF("$ENV{XCAM_MODEL}" STREQUAL "XHB1" OR "$ENV{XCAM_MODEL}" STREQUAL "XHC3")
  target_compile_options(${PROJECT_NAME} PRIVATE -g -O3 -fpermissive -Wno-error -fstack-protector -fPIC -Wno-error=int-to-pointer-cast -Wno-error=pointer-to-int-cast -fno-aggressive-loop-optimizations -fno-strict-aliasing)
ELSE()
  target_compile_options(${PROJECT_NAME} PRIVATE -c -g -O3 -pthread -fpermissive -Wno-error)
ENDIF()

# ---------- Adding linker flags ---------------------------------------------------------

set(LD1 "-L${LIB_PATH}")
set(LD2 "-Wl,-rpath-link=${LIB_PATH}")
set(LD3 "-L${SHADOW_ROOT_LIB_PATH}")
set(LD4 "-Wl,-rpath-link=${SHADOW_ROOT_LIB_PATH}")
# Legacy specific
set(LD5 "-L${LIB_PATH}/../../../src/share/libsccomm/bin")
set(LD6 "-L${AMBA_DIR_PATH}/prebuild/third-party/armv7-a-hf/alsa-lib/usr/lib")

set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} ${LD1} ${LD2} ${LD3} ${LD4} ${LD5} ${LD6}")

TARGET_LINK_LIBRARIES(${PROJECT_NAME}
                      rdkloggers
                      streamerconsumer
                     )

IF(NOT("$ENV{XCAM_MODEL}" STREQUAL "XHB1" OR "$ENV{XCAM_MODEL}" STREQUAL "XHC3"))

  TARGET_LINK_LIBRARIES(${PROJECT_NAME}
                        cgicomm
                        sccomm
                        asound
                        mxml
                       )
ENDIF()

# ---------- Installing the target binary --------------------------------------------------

IF("$ENV{XCAM_MODEL}" STREQUAL "XHB1" OR "$ENV{XCAM_MODEL}" STREQUAL "XHC3")
  INSTALL(TARGETS ${PROJECT_NAME} DESTINATION local/bin)
ENDIF()
