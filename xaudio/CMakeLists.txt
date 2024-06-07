cmake_minimum_required(VERSION 1.6.3)

PROJECT(xaudioapi)

set(RELEASE_TARGET "xaudioapi")
set(RELEASE_LIB "libxaudioapi.so")
set(DEBUG_TARGET "xaudioapi_debug")
set(DEBUG_LIB "libxaudioapi_debug.so")
set(APP_TARGET "xaudiotest")

IF("$ENV{XCAM_MODEL}" STREQUAL "XHB1" OR "$ENV{XCAM_MODEL}" STREQUAL "XHC3")
  set(SHADOW_ROOT_LIB_PATH "${STAGING_DIR_TARGET}/sdk/fsroot/src/vendor/img/fs/shadow_root/usr/lib")
  set(AMBA_DIR_PATH "${STAGING_DIR_TARGET}/usr/include/amba")
ELSE()
  set(SHADOW_ROOT_LIB_PATH "${RDK_PROJECT_ROOT_PATH}/sdk/fsroot/src/vendor/img/fs/shadow_root/usr/lib")
  set(AMBA_DIR_PATH "${RDK_PROJECT_ROOT_PATH}/sdk/fsroot/src/amba")
ENDIF()

# ---------- Adding required definition flags ---------------------------------

ADD_DEFINITIONS(-DOPTIMIZED_PARSER)

IF("$ENV{XCAM_MODEL}" STREQUAL "SCHC2")
  ADD_DEFINITIONS(-DXCAM2)
ENDIF()

IF("$ENV{XCAM_MODEL}" STREQUAL "XHB1")
  ADD_DEFINITIONS(-DS5L)
  ADD_DEFINITIONS(-DUSE_ALSA_G711_DECODE)
  ADD_DEFINITIONS(-DSPAWN_PLAYBACK_THREAD)
ENDIF()

IF("$ENV{XCAM_MODEL}" STREQUAL "XHC3")
  ADD_DEFINITIONS(-DS2L35M)
  ADD_DEFINITIONS(-DUSE_ALSA_G711_DECODE)
  ADD_DEFINITIONS(-DSPAWN_PLAYBACK_THREAD)
ENDIF()

# ---------- Setting CXX compiler standard -------------------------------------

IF(NOT("$ENV{XCAM_MODEL}" STREQUAL "XHB1" OR "$ENV{XCAM_MODEL}" STREQUAL "XHC3"))
  set(CMAKE_CXX_STANDARD 14)
  set(CMAKE_CXX_STANDARD_REQUIRED True)
ENDIF()

# ---------- Adding source files ---------------------------------------------------

FILE(GLOB LIB_SOURCES
        "xaudioapi.cpp"
        "logger.cpp"
     )

FILE(GLOB APP_SOURCES
        "main.cpp"
        "logger.cpp"
     )

# ---------- Adding library & executables to be built ----------------------------------------

ADD_LIBRARY(${RELEASE_TARGET} SHARED ${LIB_SOURCES} )

IF(NOT("$ENV{XCAM_MODEL}" STREQUAL "XHB1" OR "$ENV{XCAM_MODEL}" STREQUAL "XHC3"))
  ADD_LIBRARY(${DEBUG_TARGET} SHARED ${LIB_SOURCES})
ENDIF()

ADD_EXECUTABLE(${APP_TARGET} ${APP_SOURCES})

# ---------- Adding compiler flags -----------------------------------------------------

INCLUDE_DIRECTORIES( "."
                    ${INCLUDE_DIR_PATH}
                    ${AMBA_DIR_PATH}
                    ${AMBA_DIR_PATH}/include/${SOC_VERSION}
                    ${AMBA_DIR_PATH}/prebuild/third-party/${ARCH}/aac/include
# Legacy specific
                    ${AMBA_DIR_PATH}/prebuild/third-party/${ARCH}/alsa-lib/include
                    ${AMBA_DIR_PATH}/include
# Yocto specific
                    ${AMBA_DIR_PATH}/prebuild/third-party/${ARCH}/aac-new/include
                   )

IF("$ENV{XCAM_MODEL}" STREQUAL "XHB1" OR "$ENV{XCAM_MODEL}" STREQUAL "XHC3")
  target_compile_options(${RELEASE_TARGET} PRIVATE -g -O3 -fpermissive -Wno-error -fstack-protector -fPIC -Wno-error=int-to-pointer-cast -Wno-error=pointer-to-int-cast -fno-aggressive-loop-optimizations -fno-strict-aliasing)
  target_compile_options(${APP_TARGET} PRIVATE -g -O3 -fpermissive -Wno-error -fstack-protector -fPIC -Wno-error=int-to-pointer-cast -Wno-error=pointer-to-int-cast -fno-aggressive-loop-optimizations -fno-strict-aliasing)
ELSE()
  target_compile_options(${RELEASE_TARGET} PRIVATE -g -O3 -Wno-error -fpermissive -fPIC -Wall -Wextra -fstack-usage -Wstack-usage=120 -Wl,--print-memory-usage)
  target_compile_options(${DEBUG_TARGET} PRIVATE -g -O3 -Wno-error -fpermissive -fPIC -Wall -Wextra -fstack-usage -Wstack-usage=120 -Wl,--print-memory-usage)
  target_compile_options(${APP_TARGET} PRIVATE -g -O3 -Wno-error -fpermissive -fPIC -Wall -Wextra -fstack-usage -Wstack-usage=120 -Wl,--print-memory-usage)
ENDIF()

# ---------- Adding linker flags ---------------------------------------------------------

set(LD1 "-L${LIB_PATH}")
set(LD2 "-Wl,-rpath-link=${LIB_PATH}")
set(LD3 "-L${SHADOW_ROOT_LIB_PATH}")
set(LD4 "-Wl,-rpath-link=${SHADOW_ROOT_LIB_PATH}")
#Yocto specific
set(LD5 "-L${AMBA_DIR_PATH}/prebuild/third-party/armv8-a/alsa-lib/usr/lib")
# Legacy specific
set(LD6 "-L${AMBA_DIR_PATH}/prebuild/third-party/${ARCH}/aac/lib")
set(LD7 "-L${AMBA_DIR_PATH}/prebuild/third-party/armv7-a-hf/alsa-lib/usr/lib")

set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} ${LD1} ${LD2} ${LD3} ${LD4} ${LD5} ${LD6} ${LD7}")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} ${LD1} ${LD2} ${LD3} ${LD4} ${LD5} ${LD6} ${LD7}")


TARGET_LINK_LIBRARIES(${RELEASE_TARGET}
                      rdkloggers
                      aacdec
                      aacenc
                      asound
                      telemetry_msgsender
                      t2utils
                     )

TARGET_LINK_LIBRARIES(${APP_TARGET}
                      rdkloggers
                      aacdec
                      aacenc
                      asound
                      telemetry_msgsender
                      t2utils
                      xaudioapi
                     )

IF(NOT("$ENV{XCAM_MODEL}" STREQUAL "XHB1" OR "$ENV{XCAM_MODEL}" STREQUAL "XHC3"))

  TARGET_LINK_LIBRARIES(${RELEASE_TARGET}
                        mxml
                        secure_wrapper
                       )

  TARGET_LINK_LIBRARIES(${APP_TARGET}
                        mxml
                        secure_wrapper
                       )

  TARGET_LINK_LIBRARIES(${DEBUG_TARGET}
                        rdkloggers
                        aacdec
                        aacenc
                        asound
                        telemetry_msgsender
                        t2utils
                        mxml
                        secure_wrapper
                       )
ENDIF()

# ---------- Installing the targets --------------------------------------------------

INSTALL(TARGETS ${RELEASE_TARGET} LIBRARY DESTINATION lib)

IF(NOT("$ENV{XCAM_MODEL}" STREQUAL "XHB1" OR "$ENV{XCAM_MODEL}" STREQUAL "XHC3"))
  INSTALL(TARGETS ${DEBUG_TARGET} LIBRARY DESTINATION lib)
  INSTALL(TARGETS ${APP_TARGET} RUNTIME DESTINATION bin)
ENDIF()

# ---------- Installing the symbols ------------------------------------------------------------

IF(NOT("$ENV{XCAM_MODEL}" STREQUAL "XHB1" OR "$ENV{XCAM_MODEL}" STREQUAL "XHC3"))

  add_custom_command(TARGET ${RELEASE_TARGET}
                     POST_BUILD
                     COMMAND ${STRIP} ${RELEASE_LIB}
                     WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                    )

  add_custom_target(install_symbols
      COMMAND ${PLATFORM_BREAKPAD_BINARY} ${CMAKE_CURRENT_SOURCE_DIR}/${DEBUG_LIB} > ${CMAKE_CURRENT_SOURCE_DIR}/${RELEASE_LIB}.sym
      COMMAND sed -i "1s/${DEBUG_LIB}/${RELEASE_LIB}/" ${CMAKE_CURRENT_SOURCE_DIR}/${RELEASE_LIB}.sym
      COMMAND mv -f ${CMAKE_CURRENT_SOURCE_DIR}/${RELEASE_LIB}.sym ${PLATFORM_SYMBOL_PATH}
      COMMAND ${CMAKE_COMMAND} -E echo "xStreamer audio debug symbol created for ${RELEASE_LIB}"
  )
  add_dependencies(install_symbols ${RELEASE_TARGET} ${DEBUG_TARGET})

ENDIF()
