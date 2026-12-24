# Installs caixa (and texto) from the official index in registry/ into a
# fresh folder and runs a game that imports them. This also checks that the
# SHA-256 in registry/index.txt match the files.
file(REMOVE_RECURSE ${WORK})
file(MAKE_DIRECTORY ${WORK})
file(COPY ${SRC}/tests/pkg/jogo.ss DESTINATION ${WORK})
execute_process(COMMAND ${MINDSTONE} pkg --index ${SRC}/registry/index.txt install caixa
                WORKING_DIRECTORY ${WORK} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT rc EQUAL 0)
  message(FATAL_ERROR "pkg install falhou:\n${out}${err}")
endif()
# Every package of the index must install.
execute_process(COMMAND ${MINDSTONE} pkg --index ${SRC}/registry/index.txt search
                WORKING_DIRECTORY ${WORK} OUTPUT_VARIABLE list RESULT_VARIABLE rc)
string(REGEX MATCHALL "(^|\n)[a-z][a-z0-9_-]*" names "${list}")
foreach(n ${names})
  string(STRIP "${n}" n)
  execute_process(COMMAND ${MINDSTONE} pkg --index ${SRC}/registry/index.txt install ${n}
                  WORKING_DIRECTORY ${WORK} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(NOT rc EQUAL 0)
    message(FATAL_ERROR "pacote ${n} do índice não instala:\n${out}${err}")
  endif()
endforeach()
execute_process(COMMAND ${MINDSTONE} --frames 1 jogo.ss
                WORKING_DIRECTORY ${WORK} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT rc EQUAL 0 OR NOT out MATCHES "\\|     ok     \\|")
  message(FATAL_ERROR "o jogo com pacotes não rodou como esperado:\n${out}${err}")
endif()
# And mindstone build puts the packages in the bundle.
execute_process(COMMAND ${MINDSTONE} build jogo.ss --terminal --runtime ${MINDSTONE} -o jogo-pronto${EXE}
                WORKING_DIRECTORY ${WORK} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT rc EQUAL 0 OR NOT out MATCHES "packages/caixa/main.ss" OR NOT out MATCHES "packages/texto/main.ss")
  message(FATAL_ERROR "mindstone build não incluiu os pacotes:\n${out}${err}")
endif()
file(REMOVE_RECURSE ${WORK}/packages)
execute_process(COMMAND ${WORK}/jogo-pronto${EXE} --frames 1
                WORKING_DIRECTORY ${WORK} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT rc EQUAL 0 OR NOT out MATCHES "\\|     ok     \\|")
  message(FATAL_ERROR "o jogo empacotado não achou os pacotes:\n${out}${err}")
endif()
