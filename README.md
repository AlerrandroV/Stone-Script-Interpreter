# Stone Script Interpreter

[![CI](https://github.com/AlerrandroV/Stone-Script-Interpreter/actions/workflows/ci.yml/badge.svg)](https://github.com/AlerrandroV/Stone-Script-Interpreter/actions/workflows/ci.yml)

Interpretador independente, em C++17, para a linguagem StoneScript do
Stone Story RPG. O programa se chama `mindstone`: ele roda scripts no terminal
e tem um console interativo.

Projeto de fã, sem vínculo com a Martian Rex. Não inclui código nem assets do
jogo. A implementação segue a especificação em [`docs/SPEC.md`](docs/SPEC.md),
escrita a partir do manual público da linguagem.

## Instalação

Precisa de um compilador C++17 e CMake 3.16+. A biblioteca readline é opcional:
com ela, o console tem histórico e edição de linha.

```sh
git clone https://github.com/AlerrandroV/Stone-Script-Interpreter.git
cd Stone-Script-Interpreter
./install.sh
```

O script verifica as dependências (e diz qual pacote instalar, se faltar
algo), compila, roda os testes e instala em `~/.local`, sem precisar de root:

- `~/.local/bin/mindstone`
- `~/.local/share/mindstone/examples/` (jogos de exemplo)
- `~/.local/share/doc/mindstone/` (README e especificação)

Se `~/.local/bin` não estiver no seu `PATH`, o script mostra a linha para
adicionar ao `~/.bashrc`. Outras opções:

```sh
./install.sh --prefix /usr/local   # para todos os usuários (pede a senha do sudo)
./install.sh --uninstall           # remove (os dados salvos pelos jogos ficam)
./install.sh --help
```

### Binários prontos

Cada execução do CI compila e testa o `mindstone` em várias arquiteturas e
guarda os binários por 90 dias (aba **Actions** > execução > **Artifacts**):

| Sistema | Arquiteturas |
|---|---|
| Linux | x86_64, arm64, armv7, i386, riscv64, ppc64le, s390x |
| macOS | arm64 (Apple Silicon), x86_64 (Intel) |

Cada arquivo `.tar.gz` contém `bin/mindstone`, os exemplos e a documentação.
Os binários de Linux precisam da glibc e da readline instaladas no sistema
(x86_64 e arm64 foram compilados no Ubuntu 24.04; os demais no Debian 13).

### Compilar sem instalar

```sh
cmake -S . -B build
cmake --build build -j
ctest --test-dir build
```

## Uso

```sh
./build/mindstone                     # abre o console
./build/mindstone examples/snake.ss   # roda um jogo no terminal (Esc sai)
./build/mindstone --check jogo.ss     # só verifica a sintaxe
./build/mindstone --help              # todas as opções
```

Teclas: setas ou WASD; Enter/Espaço = `primary`; X = `back`; Q/E =
`ability1`/`ability2`; Z/C = `bumpL`/`bumpR`.

### Configuração do jogo

O script define a tela pelo objeto `config`, normalmente no topo:

```
config.title = "Meu jogo"
config.width = 40        // colunas
config.height = 20       // linhas
config.fps = 30          // frames por segundo
config.orientation = horizontal   // ou vertical (para a versão de celular)
config.background = #101018
config.border = true
```

Detalhes e faixas de valores na seção 15 da especificação.

### Console

Digite código StoneScript. Uma expressão sozinha mostra o valor; blocos (`?`,
`func`, `for`) terminam com uma linha vazia.

```
» 1 + 2
3
» func Ola(n)
…   return "Olá, " + n + "!"
…
» Ola(Ana)
"Olá, Ana!"
» .run examples/snake.ss
```

Comandos: `.help`, `.vars`, `.config`, `.load ARQUIVO`, `.run ARQUIVO`,
`.reset`, `.clear`, `.quit`.

### Rodar sem terminal

`--frames N` roda N frames e imprime a tela final como texto. Com `--press
F:AÇÃO`, uma tecla é apertada no frame F. Serve para testes automáticos:

```sh
./build/mindstone --frames 40 --press 10:down examples/snake.ss
```

## App para Android

A pasta [`android/`](android/README.md) tem o app MindStone: editor com cores
de sintaxe e verificação de erros, lista de scripts e tela de jogo com
controles na tela. Ele usa o mesmo núcleo C++ do `mindstone`.

O CI gera o APK a cada push na `main`. Para que cada versão nova atualize por
cima da anterior, o APK é assinado sempre com a mesma chave; veja como criá-la
em [`android/README.md`](android/README.md#assinatura-fixa-para-atualizar-sem-desinstalar).

## Limitações conhecidas

- O estado de combate do jogo (`hp`, `foe`, `item`…) não existe fora do
  Stone Story. Scripts que dependem dele dão erro dizendo qual nome falta.
- Ainda não implementados: `ui`, `music`, `ambient`, `BigNumber`, funções de
  `key` como `key.Bind`, e mouse (`input.x`/`input.y`).
- Em terminais sem o protocolo de teclado do kitty, o momento em que uma tecla
  é solta é estimado (seção 15.3 da especificação).
- As mensagens de erro do interpretador estão em inglês.

## Estado

- [x] Especificação (`docs/SPEC.md`)
- [x] Parser
- [x] Interpretador e biblioteca padrão
- [x] Runtime de terminal e console (`mindstone`)
- [ ] `ui` e namespaces específicos do jogo
- [x] App para Android (`android/`)
