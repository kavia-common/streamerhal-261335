cmake_minimum_required(VERSION 1.6.3)

PROJECT(streamerproducer)

set(RELEASE_TARGET "streamerproducer")
set(RELEASE_LIB "libstreamerproducer.so.0.0")
set(DEBUG_TARGET "streamerproducer_debug")
set(DEBUG_LIB "libstreamerproducer_debug.so.0.0")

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
ADD_DEFINITIONS(-DBREAKPAD)

IF("$ENV{XCAM_MODEL}" STREQUAL "XHB1")
  ADD_DEFINITIONS(-DS5L)
ENDIF()

IF("$ENV{XCAM_MODEL}" STREQUAL "XHC3")
  ADD_DEFINITIONS(-DS2L35M)
ENDIF()

IF(NOT("$ENV{XCAM_MODEL}" STREQUAL "XHB1" OR "$ENV{XCAM_MODEL}" STREQUAL "XHC3"))
  ADD_DEFINITIONS(-DS3L)
  ADD_DEFINITIONS(-DXFINITY_SUPPORT)
  ADD_DEFINITIONS(-D_POSIX_SOURCE)
  ADD_DEFINITIONS(-D_BSD_SOURCE)
ENDIF()

# ---------- Setting CXX compiler standard -------------------------------------

IF(NOT("$ENV{XCAM_MODEL}" STREQUAL "XHB1" OR "$ENV{XCAM_MODEL}" STREQUAL "XHC3"))
  set(CMAKE_CXX_STANDARD 11)
  set(CMAKE_CXX_STANDARD_REQUIRED True)
ENDIF()

# ---------- Adding source files ---------------------------------------------------

FILE(GLOB SOURCES "src/xStreamerProducer.cpp"
                   "../xStreamerAgent.cpp")

# ---------- Adding library & executables to be built ----------------------------------------

ADD_LIBRARY(${RELEASE_TARGET} SHARED ${SOURCES} )

IF(NOT("$ENV{XCAM_MODEL}" STREQUAL "XHB1" OR "$ENV{XCAM_MODEL}" STREQUAL "XHC3"))
  set_target_properties(${RELEASE_TARGET} PROPERTIES OUTPUT_NAME ${RELEASE_TARGET} VERSION 0.0 SOVERSION 0.0)

  ADD_LIBRARY(${DEBUG_TARGET} SHARED ${SOURCES})
  set_target_properties(${DEBUG_TARGET} PROPERTIES OUTPUT_NAME ${DEBUG_TARGET} VERSION 0.0 SOVERSION 0.0)
ENDIF()

# ---------- Adding compiler flags -----------------------------------------------------

INCLUDE_DIRECTORIES(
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
  target_compile_options(${RELEASE_TARGET} PRIVATE -g -O3 -fpermissive -Wno-error -fstack-protector -fPIC -Wno-error=int-to-pointer-cast -Wno-error=pointer-to-int-cast -fno-aggressive-loop-optimizations -fno-strict-aliasing)
ELSE()
  target_compile_options(${RELEASE_TARGET} PRIVATE -g -O3 -Wno-error -pthread -fpermissive)
  target_compile_options(${DEBUG_TARGET} PRIVATE -g -O3 -Wno-error -pthread -fpermissive)
ENDIF()

# ---------- Adding linker flags ---------------------------------------------------------

set(LD1 "-L${LIB_PATH}")
set(LD2 "-Wl,-rpath-link=${LIB_PATH}")
set(LD3 "-L${SHADOW_ROOT_LIB_PATH}")
set(LD4 "-Wl,-rpath-link=${SHADOW_ROOT_LIB_PATH}")
#Legacy specific
set(LD5 "-L${AMBA_DIR_PATH}/prebuild/third-party/${ARCH}/aac/lib")
set(LD6 "-L${AMBA_DIR_PATH}/prebuild/third-party/${ARCH}/alsa-lib/usr/lib")

set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} ${LD1} ${LD2} ${LD3} ${LD4} ${LD5} ${LD6}")

TARGET_LINK_LIBRARIES(${RELEASE_TARGET}
                      streamerhal
                      xaudioapi
                      miscutils
                      telemetry_msgsender
                      t2utils
                     )

IF(NOT("$ENV{XCAM_MODEL}" STREQUAL "XHB1" OR "$ENV{XCAM_MODEL}" STREQUAL "XHC3"))

  TARGET_LINK_LIBRARIES(${DEBUG_TARGET}
                        streamerhal
                        xaudioapi
                        miscutils
                        telemetry_msgsender
                        t2utils
                       )
ENDIF()

# ---------- Installing the targets ------------------------------------------------------------

INSTALL(TARGETS ${RELEASE_TARGET} LIBRARY DESTINATION lib)

IF(NOT("$ENV{XCAM_MODEL}" STREQUAL "XHB1" OR "$ENV{XCAM_MODEL}" STREQUAL "XHC3"))
  set_target_properties(${RELEASE_TARGET} PROPERTIES LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/lib)
  set_target_properties(${DEBUG_TARGET} PROPERTIES LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/lib)

  INSTALL(TARGETS ${DEBUG_TARGET} LIBRARY DESTINATION lib)
ENDIF()

# ---------- Installing the symbols ------------------------------------------------------------

IF(NOT("$ENV{XCAM_MODEL}" STREQUAL "XHB1" OR "$ENV{XCAM_MODEL}" STREQUAL "XHC3"))

  add_custom_command(TARGET ${RELEASE_TARGET}
                     POST_BUILD
                     COMMAND ${STRIP} ${RELEASE_LIB}
                     WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/lib
                    )

  add_custom_target(install_symbols
      COMMAND ${PLATFORM_BREAKPAD_BINARY} ${CMAKE_CURRENT_SOURCE_DIR}/lib/${DEBUG_LIB} > ${CMAKE_CURRENT_SOURCE_DIR}/lib/${RELEASE_LIB}.sym
      COMMAND sed -i "1s/${DEBUG_LIB}/${RELEASE_LIB}/" ${CMAKE_CURRENT_SOURCE_DIR}/lib/${RELEASE_LIB}.sym
      COMMAND mv -f ${CMAKE_CURRENT_SOURCE_DIR}/lib/${RELEASE_LIB}.sym ${PLATFORM_SYMBOL_PATH}
      COMMAND ${CMAKE_COMMAND} -E echo "xStreamer Producer debug symbol created for ${RELEASE_LIB}"
  )
  add_dependencies(install_symbols ${RELEASE_TARGET} ${DEBUG_TARGET})

ENDIF()
