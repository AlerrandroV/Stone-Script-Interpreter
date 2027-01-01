# Argumentos, arquivos e programas de texto

Data: 01/01/2027. Aprovado de antemão pelo dono do projeto, com PR e merge no fim.

## Por quê

O StoneScript deve servir para qualquer utilidade, não só para jogos. Hoje um
script não recebe argumentos, não grava arquivos e sempre abre uma tela.

## Como fica

```sh
mindstone --text --files ~/notas juntar.ss *.txt
```

- **Argumentos:** `sys.args` é uma lista de textos. As palavras depois do script
  vão para ele. As opções do mindstone continuam valendo depois do nome, porque os
  comandos de hoje são assim; o que vem depois de `--` vai sempre para o script.
  Opção desconhecida é erro, com a dica do `--`.
- **Programa de texto:** `--text` roda o script uma vez, sem tela. Cada `>` vira
  uma linha na saída, sem a posição e a cor. Com pedidos de `http` em andamento,
  roda mais quadros até eles terminarem. Erro de execução: saída de erro e código 1.
  `mindstone build --text` gera um executável assim.
- **Arquivos:** o objeto `file` ganha `Write`, `Append`, `List`, `IsFolder`,
  `MakeFolder`, `Copy`, `Move`, `Delete`, `Size`, `Modified` e `Export`.
- **IDE:** `mindstone run [--text] [--files PASTA] ARQUIVO [ARGUMENTOS…]`.

## Uma pasta só

Os caminhos são sempre relativos a uma pasta, e o script não sai dela, nem por
`..` nem por link. Sem opção, é uma pasta dos dados do programa, separada por
projeto. Com `--files PASTA`, é a pasta que a pessoa escolheu. Quem dá acesso aos
arquivos do aparelho é quem roda o programa, e não o script.

`Read`, `Exists`, `Size`, `Copy` (origem) e `Export` procuram nessa pasta, depois
nos arquivos que vêm com o programa e depois em `downloads`. Os outros só mexem na
pasta.

`Copy` e `Move` nunca substituem. `Delete` só apaga uma pasta com conteúdo com
`true` no fim. Os três devolvem se deu certo. `Write` e `Append` criam as pastas
que faltam e dão erro de execução quando não conseguem gravar.

## Caminhos considerados

1. **Disco inteiro, como no Python.** Mais simples de explicar, mas um script
   baixado apagaria qualquer arquivo sem aviso.
2. **Só a pasta de dados do programa.** Seguro, mas não serve para utilitários.
3. **Uma pasta, que a pessoa pode trocar (escolhido).** O mesmo script roda em
   todos os sistemas, e o acesso é dado na hora de rodar.

O Lua já tem `io` e `os` completos, e isso não muda aqui.

## Binários só nas versões

A parte pesada do CI (Windows, macOS, Termux, ARM, QEMU e página web) passa a
rodar só quando o `CMakeLists.txt` traz uma versão ainda não publicada, ou a
pedido. Nas outras mudanças ficam Linux, clang-tidy, sanitizers e o app Android,
com os emuladores. O preço: um erro que só existe no Windows ou no macOS aparece
na hora da versão, não antes.

## Fica de fora

Entrada pelo teclado em programas de texto, código de saída escolhido pelo
script, tela da IDE para digitar argumentos e seletor de arquivos do Android.
