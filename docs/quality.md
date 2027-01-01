# Qualidade

## O que cada verificação prova

| Verificação | Prova | Onde roda |
|---|---|---|
| `tools/check.sh core` | o motor compila e os testes passam: linguagem, sons, pacotes, exemplos, manual e site | aqui e no CI |
| `tools/check.sh tidy` | nenhum defeito das regras de `.clang-tidy` no motor | aqui e no CI |
| `tools/check.sh android` | lint sem erros e testes de unidade do app | aqui, com Android SDK, e no CI |
| Sanitizers (ASan, UBSan) | nenhum erro de memória ou conta indefinida nos testes | CI |
| Outros sistemas | Windows, macOS, Termux e outras arquiteturas | CI, só nas versões |
| Navegador | uma página gerada roda no Chromium | CI, só nas versões; o site, sempre |
| Emuladores | as telas do app no Android 7, 11 e 16, e um jogo gerado instalado de verdade | CI |
| Tamanho | jogo abaixo de 1.000.000 bytes, 1.200.000 com Lua | CI do Android |

"Só nas versões" quer dizer: quando o `CMakeLists.txt` traz uma versão ainda não
publicada, ou quando alguém roda o workflow `CI` à mão. Um erro que só existe no
Windows ou no macOS aparece nessa hora. Antes de mudar código próprio de um
sistema, rode o workflow à mão no seu ramo.

Nenhuma delas mede o atraso do som em fones, o toque num aparelho real ou o
visual: isso se confere à mão.

O `tidy` não analisa o que precisa de outro sistema: a janela com SDL, o
navegador e a ponte do Android. A primeira execução baixa a libgit2.

## Avisos aceitos no lint do Android

Erros reprovam. Em 28/12/2026 restavam 31 avisos:

| Aviso | Quantos | Por que fica |
|---|---|---|
| `UseKtx` | 15 | só estilo |
| `PluralsCandidate` | 3 | o número nunca é 1 sozinho |
| `AlwaysShowAction` | 3 | são as ações principais do editor |
| `ExifInterface` | 2 | outra dependência, só para a rotação de fotos |
| `ViewConstructor` | 2 | telas criadas no código, não em XML |
| `OldTargetApi`, `GradleDependency`, `NewerVersionAvailable`, `AndroidGradlePluginVersion` | 4 | atualizar é um trabalho próprio |
| `SdCardPath` | 1 | só reconhece a pasta para mostrar `~` |
| `IconXmlAndPng` | 1 | o ícone do jogo é trocado ao gerar |

As regras deixadas fora do `clang-tidy` e os motivos estão no próprio
`.clang-tidy`.

## Tamanho dos arquivos

A referência é 350 linhas. Em 28/12/2026, 27 arquivos do motor e do app passavam
disso, com `src/ui.cpp` (1.800) à frente. Não há reprovação: ao mexer bastante
num deles, separe por responsabilidade, sem reformatar o resto.

## Revisão

Pelo risco, sobre a diferença exata e o código que a chama. Mudança que não seja
trivial tem um revisor independente quando possível. Termina quando os achados
importantes foram corrigidos ou explicados e as verificações passaram. Mais uma
rodada só com evidência nova.

## Segurança

Merecem revisão própria: assinatura e geração de APK, leitura de zip, imagens e
pacotes, git e tokens do GitHub, rede e tudo o que um script recebe de fora.

- Uma mudança: a revisão de segurança do cliente (`/security-review` no Claude Code).
- O repositório inteiro: [prompt 13](https://github.com/soumatheusgomes/vibe-coding-toolkit/blob/7ef68dd7b00ddfc5cd464458855e4ab66dd2128f/docs/prompts/13-security-review.md),
  só de leitura.

O relatório fica fora do repositório, sem segredos. Nenhum achado não quer dizer
que é seguro.

## Avaliar estas instruções

Depois de mudar `AGENTS.md`, skills ou ferramentas, rode os casos do
[prompt 14](https://github.com/soumatheusgomes/vibe-coding-toolkit/blob/7ef68dd7b00ddfc5cd464458855e4ab66dd2128f/docs/prompts/14-harness-evaluation.md)
em cópias descartáveis. Uma falha observada justifica uma tentativa de melhoria,
pelo [prompt 15](https://github.com/soumatheusgomes/vibe-coding-toolkit/blob/7ef68dd7b00ddfc5cd464458855e4ab66dd2128f/docs/prompts/15-harness-improvement.md),
que é um método inspirado no Harness2 e não executa o framework. Sem falha, não
se muda nada. Os resultados ficam em [`setup.md`](setup.md).
