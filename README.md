# Stone Script Interpreter

Interpretador independente, em C++17, para a linguagem StoneScript do
Stone Story RPG. O objetivo é rodar scripts fora do jogo, tanto para testar
scripts do jogo quanto para escrever jogos próprios em StoneScript.

Projeto de fã, sem vínculo com a Martian Rex. Não inclui código nem assets do
jogo. A implementação segue a especificação em [`docs/SPEC.md`](docs/SPEC.md),
escrita a partir do manual público da linguagem.

## Build

```sh
cmake -S . -B build
cmake --build build -j
ctest --test-dir build
```

## Uso

```sh
./build/stonec script.stone           # mostra a árvore sintática
./build/stonec --check script.stone   # só verifica erros
./build/stonec --tokens script.stone  # mostra linhas lógicas e tokens
```

## Estado

- [x] Lexer inicial
- [x] Especificação (`docs/SPEC.md`, rascunho v0.1)
- [x] Parser
- [ ] Interpretador com estado entre frames
- [ ] Host simulado para testes
