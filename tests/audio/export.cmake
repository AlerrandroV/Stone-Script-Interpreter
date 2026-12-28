# sound.Export in the window: the system's dialog gives the place, and the
# file there is the WAV. SOURCE has zenity's stand-in. The game must outlast it.
file(REMOVE_RECURSE ${WORK})
file(MAKE_DIRECTORY ${WORK})
set(ENV{PATH} "${SOURCE}:$ENV{PATH}")
foreach(folder "${WORK}" "")
  set(ENV{EXPORT_DIR} "${folder}")
  execute_process(COMMAND ${MINDSTONE} --window --no-storage --frames 1500 ${SOURCE}/exportar.ss
                  RESULT_VARIABLE code ERROR_VARIABLE err)
  if(NOT code EQUAL 0 OR NOT err STREQUAL "")
    message(FATAL_ERROR "exit ${code}: ${err}")
  endif()
endforeach()
file(READ "${WORK}/minha música.wav" bytes HEX)
if(NOT bytes MATCHES "^52494646.*6461746103000000050607(00)?$")
  message(FATAL_ERROR "not the sound: ${bytes}")
endif()
