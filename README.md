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

## Estado

- [x] Lexer inicial
- [ ] Especificação revisada (`docs/SPEC.md`, rascunho v0.1)
- [ ] Parser
- [ ] Interpretador com estado entre frames
- [ ] Host simulado para testes
