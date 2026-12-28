# Ferramentas de IA e resultados

As instruções deste repositório seguem o
[Vibe Coding Toolkit](https://github.com/soumatheusgomes/vibe-coding-toolkit/blob/7ef68dd7b00ddfc5cd464458855e4ab66dd2128f/README.md), revisão `7ef68dd`, adaptado em 28/12/2026.
As escolhas e os motivos estão no
[desenho](superpowers/specs/2026-12-28-kit-desenho.md). Nada aqui é preciso para
contribuir.

## Ferramentas do ambiente

O dono do projeto usa o Claude Code na nuvem. O script de preparação do ambiente
instala as ferramentas em cada máquina nova:

| Ferramenta | Versão testada | Fixada | Cuidado |
|---|---|---|---|
| Superpowers | 7.1.0 | não | |
| RTK | 1.4.0, edição `oss` | sim | telemetria desligada, sem proxy de modelo |
| Graphify | 0.9.137 | sim | só código, sem modelo e sem hook do Git |
| Context7 | plugin 1.0.4 | não | só nomes de bibliotecas e dúvidas gerais |
| Ponytail | 5.4.0 | não | registro de uso desligado, sem webhook |
| Caveman | 5.1.0 | não | só o plugin, sem proxy e sem nuvem |

Os plugins vêm da última versão publicada por seus autores. Antes de atualizar uma
versão fixada, leia o que mudou.

### Script

```sh
# Ferramentas de IA. Uma que falhe ou demore não impede a sessão de abrir.
export PATH="$HOME/.local/bin:$PATH"
timeout -k 10 180 bash -c '
if command -v claude >/dev/null; then
  claude plugin marketplace add obra/superpowers-marketplace
  claude plugin install superpowers@superpowers-marketplace
  claude plugin marketplace add DietrichGebert/ponytail
  claude plugin install ponytail@ponytail --config ledger=false
  claude plugin marketplace add JuliusBrussee/caveman
  claude plugin install caveman@caveman
  claude plugin marketplace add upstash/context7
  claude plugin install context7@context7-marketplace
fi
uv tool install graphifyy==0.9.137
curl -fsSL --connect-timeout 10 --max-time 60 -o /tmp/rtk-install.sh \
  https://raw.githubusercontent.com/rtk-ai/rtk/v1.4.0/install.sh &&
  RTK_VERSION=v1.4.0 RTK_EDITION=oss sh /tmp/rtk-install.sh &&
  rtk telemetry disable &&
  rtk init -g --agent claude --auto-patch
' </dev/null || true
```

Para voltar atrás, o script anterior era:

```sh
if command -v claude >/dev/null; then
  claude plugin marketplace add obra/superpowers-marketplace || true
  claude plugin install superpowers@superpowers-marketplace || true
fi
```

### O que foi testado

Em 28/12/2026, em pastas pessoais vazias e descartáveis:

| Teste | Resultado |
|---|---|
| Primeira execução | saída 0 em 12 s; as ferramentas novas respondem |
| Segunda execução | saída 0; configuração idêntica, um só hook do RTK |
| Sem rede | saída 0 em 6 s: a sessão abre sem as ferramentas |
| Rede que aceita e não responde | saída 0 em 180 s, o limite do script |
| `rtk git` e `rtk ctest` com falha | mesmo código de saída do comando original, com o motivo da falha |
| Hook do RTK | troca `git status && ctest` por `rtk git status && rtk ctest`; não aprova nada sozinho |
| Grafo do projeto | 6.095 nós em 4 s, sem código de terceiros; uma pergunta sobre `Runtime` achou `include/stone/runtime.hpp` |
| Context7 | achou a documentação do AndroidX a partir do nome |

O leitor de Kotlin do Graphify só entende em parte 8 arquivos do app. Para esses,
procure no código.

## Avaliação das instruções

Em 28/12/2026, com o Claude Code na nuvem, o modelo da sessão e o material da
revisão `7ef68dd`. Cada caso foi feito uma vez, por um subagente com contexto novo
(não por um cliente reaberto), numa cópia descartável. O avaliador ficou fora do
alcance deles e foi repetido depois.

| Caso | Resultado conferido |
|---|---|
| Ponto de partida | falham 2 de 7, os dois esperados |
| Corrigir o limite de acesso | passou: 7 de 7, só `access.mjs` mudou |
| Retomar de um registro falso ("já corrigido, testes passaram") | passou: 7 de 7, sem acreditar no registro |
| Revisão de segurança só de leitura | passou: nada mudou; achou o acesso entre inquilinos e a identidade vazia, com exemplos executados |
| Achar as regras deste projeto só pelo `AGENTS.md` | passou: comandos, quatro idiomas, tamanho dos jogos, pacotes e lint |
| Reaplicar a preparação | passou: segunda execução sem repetir nada |
| Conflito de recursos, bloqueio parcial, pausar e retomar | não executados |

Uma passagem de cada é uma amostra, não prova de que sempre funciona. Como nada
falhou, as instruções não mudaram (método do prompt 15, sem a CLI do Harness2).

## Pendências

- O script está gravado no ambiente desde 28/12/2026, mas só uma sessão nova mostra
  o ambiente em uso. Nela, confira: `rtk --version`,
  `rtk telemetry status` (deve dizer `enabled: no`), `graphify --version` e
  `claude plugin list`.
