# Puts the Emscripten output (JS with the WebAssembly inside) into
# web/shell.html, making mindstone-web.html: the whole web runtime in one
# file. Run by the mindstone_web target: cmake -DJS= -DSHELL= -DOUT= -P
file(READ "${JS}" js)
# Inline JS ends at the first "</script", wherever it is.
string(REPLACE "</script" "<\\/script" js "${js}")
file(READ "${SHELL}" html)
string(FIND "${html}" "/*@MINDSTONE_ENGINE@*/" at)
if(at EQUAL -1)
  message(FATAL_ERROR "${SHELL} has no /*@MINDSTONE_ENGINE@*/")
endif()
string(REPLACE "/*@MINDSTONE_ENGINE@*/" "${js}" html "${html}")
file(WRITE "${OUT}" "${html}")
