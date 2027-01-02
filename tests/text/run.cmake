# Arguments, --text and --files, from the command line and in a built program.
file(REMOVE_RECURSE ${WORK})
file(MAKE_DIRECTORY ${WORK}/pasta)
file(WRITE ${WORK}/pasta/a.txt "um")
file(WRITE ${WORK}/pasta/b.txt "dois")

# expect(CODE TEXT ARGS...): runs a program, and TEXT has to be in what it says.
function(expect code text)
  execute_process(COMMAND ${ARGN} WORKING_DIRECTORY ${WORK} RESULT_VARIABLE got OUTPUT_VARIABLE out ERROR_VARIABLE err)
  string(FIND "${out}${err}" "${text}" at)
  if(NOT got EQUAL code OR at EQUAL -1)
    message(SEND_ERROR "${ARGN}\n  code ${got}, expected ${code}\n  out: ${out}\n  err: ${err}\n  expected: ${text}")
  endif()
endfunction()

set(M ${MINDSTONE} --no-storage)
expect(0 "total 6 de 3\n" ${M} --text ${SOURCE}/soma.ss 1 2 3)
expect(0 "total 5 de 2\n" ${M} ${SOURCE}/soma.ss 7 --text -- -2)  # its options are known anywhere, until --
expect(0 "total 0 de 0\n" ${M} --text ${SOURCE}/soma.ss)
expect(0 "total 4 de 1\n" ${M} --frames 1 ${SOURCE}/soma.ss 4)
expect(2 "opção desconhecida '-v' (para o script, escreva depois de --)" ${M} --text ${SOURCE}/soma.ss -v)
expect(2 "--text não combina" ${M} --text --frames 2 ${SOURCE}/soma.ss)
expect(2 "--text não combina" ${M} --text --window ${SOURCE}/soma.ss)
expect(2 "--text precisa de um script" ${M} --text)
expect(2 "uso:" ${M} --check ${SOURCE}/soma.ss ${SOURCE}/juntar.ss)

expect(0 "a.txt b.txt tudo.txt\n" ${M} --text --files pasta ${SOURCE}/juntar.ss tudo.txt a.txt b.txt)
file(READ ${WORK}/pasta/tudo.txt all)
if(NOT all STREQUAL "um+dois")
  message(SEND_ERROR "tudo.txt: ${all}")
endif()
expect(1 "não é uma pasta" ${M} --text --files pasta/a.txt ${SOURCE}/soma.ss)
expect(1 "has no folder for its files" ${M} --text ${SOURCE}/juntar.ss x soma.ss)

# What is typed: text, an empty line, the word null, a line from Windows, and a last one without its end.
file(WRITE ${WORK}/digitado.txt "Zoé 😀\n\nnull\na = b\r\nsem fim")
execute_process(COMMAND ${M} --text ${SOURCE}/conversa.ss INPUT_FILE ${WORK}/digitado.txt OUTPUT_VARIABLE out ERROR_VARIABLE err)
if(NOT "${out}${err}" STREQUAL "Nome? Oi, Zoé 😀\n1: []\n2: [null]\n3: [a = b]\n4: [sem fim]\nmais? fim, true\n")
  message(SEND_ERROR "conversa.ss: ${out}${err}")
endif()
# A game has nobody typing lines.
expect(0 "fim, true" ${M} --frames 1 ${SOURCE}/conversa.ss)

# A built program takes the same.
expect(0 "" ${MINDSTONE} build --text ${SOURCE}/soma.ss -o ${WORK}/soma${EXE})
expect(0 "total 9 de 2\n" ${WORK}/soma${EXE} --no-storage 4 5)
expect(2 "opção desconhecida '-v'" ${WORK}/soma${EXE} -v)
expect(0 "" ${MINDSTONE} build --terminal ${SOURCE}/juntar.ss -o ${WORK}/juntar${EXE})
expect(0 "a.txt b.txt c.txt tudo.txt\n" ${WORK}/juntar${EXE} --no-storage --text --files pasta c.txt b.txt)
