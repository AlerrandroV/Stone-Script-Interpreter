# Lua 5.4.7

O interpretador Lua usado por `lua.Run`, `lua.Import` e companhia (seção
14.1 da especificação). São os arquivos de `src/` da distribuição oficial,
sem mudanças, menos os programas `lua.c` e `luac.c`.

- Origem: https://www.lua.org/ftp/lua-5.4.7.tar.gz
- SHA-256 do arquivo: `9fbf5e28ef86c69858f6d3d34eccc32e911c1a28b4120ff3e84aaa70cfbf1e30`
- Licença: MIT (veja `LICENSE`).

O CMake compila estes arquivos como C++. Assim um erro do Lua vira uma
exceção C++, em vez de um `longjmp`, e atravessa o código do interpretador
sem pular destrutores.
