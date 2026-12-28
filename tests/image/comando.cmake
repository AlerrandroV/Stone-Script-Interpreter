# `mindstone image`: from PNG files to a script that draws them.
file(REMOVE_RECURSE ${WORK})
file(MAKE_DIRECTORY ${WORK})

function(run expected pattern)
  execute_process(COMMAND ${MINDSTONE} ${ARGN} WORKING_DIRECTORY ${WORK} RESULT_VARIABLE code OUTPUT_VARIABLE out ERROR_VARIABLE err)
  if(NOT code EQUAL expected OR NOT "${out}${err}" MATCHES "${pattern}")
    message(FATAL_ERROR "mindstone ${ARGN}: ${code}\n${out}${err}")
  endif()
endfunction()

configure_file(${SOURCE}/rgb.png ${WORK}/andar1.png COPYONLY)
configure_file(${SOURCE}/rgba.png ${WORK}/andar2.png COPYONLY)
configure_file(${SOURCE}/rgb.png "${WORK}/Meu herói.png" COPYONLY)
configure_file(${SOURCE}/rgb.png ${WORK}/jogo.png COPYONLY)

run(0 "andar.ss: 5x2 caracteres, 2 quadros, 1 KB" image andar1.png andar2.png)
run(0 "andar.ss: 3x1 caracteres, 2 quadros" image andar1.png andar2.png --width 3 --colors 4)  # again: it is ours
run(0 "Meu_her_i.ss: 5x2 caracteres, 1 KB" image "Meu herói.png")
run(0 "sub.ss" image jogo.png -o sub.ss)

file(WRITE ${WORK}/jogo.ss "var andar = import andar\nandar.Draw(0, 0, time)\n>`0,3,@andar.w@ @andar.frames@\n")
run(1 "jogo.ss já existe" image jogo.png)
run(0 "3 2" jogo.ss --frames 2 --no-storage)

run(2 "uso: mindstone image" image)
run(0 "uso: mindstone image" image --help)
run(2 "1 a 500" image jogo.png --width 0)
run(2 "2 a 63" image jogo.png --colors 64)
run(2 "precisa de" image jogo.png -o)
run(2 "desconhecida" image jogo.png --wide)
run(1 "não consegui ler" image nada.png)
run(1 "não é uma imagem PNG" image jogo.ss)
run(1 "não consegui gravar" image jogo.png -o nada/aqui.ss)
