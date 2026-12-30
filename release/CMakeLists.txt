# Cartoon Wars: Gunner (PS Vita) - builds the game data from the original APK.
#
# Put your original, unmodified 1.1.1 APK next to this file, then run here:
#
#     cmake -B build
#     cmake --build build
#
# Or point to an APK somewhere else: cmake -B build -DAPK=path/to/game.apk
#
# Then copy the new "cwgunner" folder to ux0:data/ on the Vita (keep your old
# "saves" folder when updating) and install cartoonwars_gunner.vpk.
# Needs CMake 3.18 or newer. No compiler or VitaSDK is required.

cmake_minimum_required(VERSION 3.18)

set(APK_SHA256 8fd90df985bc6bdc2db2ff9fb8df996bf4846bee753b3c7dde152bba1481bf47)

# The build step runs this same file as a script to unpack the APK.
if (CMAKE_SCRIPT_MODE_FILE)
  if (NOT EXISTS "${APK}")
    message(FATAL_ERROR "APK not found: ${APK}")
  endif()
  file(SHA256 "${APK}" sha)
  if (NOT sha STREQUAL APK_SHA256)
    message(FATAL_ERROR "This is not the original, unmodified 1.1.1 APK: ${APK}")
  endif()

  file(REMOVE_RECURSE "${TMP}")
  file(ARCHIVE_EXTRACT INPUT "${APK}" DESTINATION "${TMP}"
       PATTERNS "lib/armeabi/libgameDSO.so" "res/raw/*.ogg" "assets/font/*")
  file(MAKE_DIRECTORY "${OUT}/saves")
  file(COPY "${TMP}/lib/armeabi/libgameDSO.so" "${TMP}/res" "${TMP}/assets" DESTINATION "${OUT}")
  configure_file("${APK}" "${OUT}/game.apk" COPYONLY)
  file(REMOVE_RECURSE "${TMP}")
  message("Done. Copy this folder to ux0:data/ on the Vita: ${OUT}")
  return()
endif()

project(cwgunner_data NONE)

set(APK "" CACHE FILEPATH "Original 1.1.1 APK (default: the .apk next to this file)")
if (APK)
  get_filename_component(apk "${APK}" ABSOLUTE BASE_DIR "${CMAKE_BINARY_DIR}")
else()
  file(GLOB apk CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/*.apk")
  list(LENGTH apk count)
  if (NOT count EQUAL 1)
    message(FATAL_ERROR "Found ${count} .apk files next to CMakeLists.txt, expected 1. "
                        "Put the original 1.1.1 APK there or use -DAPK=path/to/game.apk")
  endif()
endif()
if (NOT EXISTS "${apk}")
  message(FATAL_ERROR "APK not found: ${apk}")
endif()

add_custom_target(data ALL
                  COMMAND ${CMAKE_COMMAND} "-DAPK=${apk}" "-DOUT=${CMAKE_SOURCE_DIR}/cwgunner"
                          "-DTMP=${CMAKE_BINARY_DIR}/unpacked" -P "${CMAKE_CURRENT_LIST_FILE}"
                  COMMENT "Preparing the game data"
                  VERBATIM)
