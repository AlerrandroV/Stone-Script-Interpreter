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
# Ferramentas de IA. Uma que falhe não impede a sessão de abrir.
export PATH="$HOME/.local/bin:$PATH"
(
  curl -fsSL https://raw.githubusercontent.com/rtk-ai/rtk/v1.4.0/install.sh -o /tmp/rtk-install.sh &&
    RTK_VERSION=v1.4.0 RTK_EDITION=oss sh /tmp/rtk-install.sh
) || true
uv tool install graphifyy==0.9.137 || true
if command -v claude >/dev/null; then
  claude plugin marketplace add obra/superpowers-marketplace || true
  claude plugin install superpowers@superpowers-marketplace || true
  claude plugin marketplace add DietrichGebert/ponytail || true
  claude plugin install ponytail@ponytail --config ledger=false || true
  claude plugin marketplace add JuliusBrussee/caveman || true
  claude plugin install caveman@caveman || true
  claude plugin marketplace add upstash/context7 || true
  claude plugin install context7@context7-marketplace || true
fi
if command -v rtk >/dev/null; then
  rtk telemetry disable || true
  rtk init -g --agent claude --auto-patch || true
fi
true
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
| Primeira execução | saída 0 em 11 s; as ferramentas novas respondem |
| Segunda execução | saída 0; configuração idêntica, um só hook do RTK |
| Sem rede | saída 0 em 4 s: a sessão abre sem as ferramentas |
| `rtk git` e `rtk ctest` com falha | mesmo código de saída do comando original, com o motivo da falha |
| Hook do RTK | troca `git status && ctest` por `rtk git status && rtk ctest`; não aprova nada sozinho |
| Grafo do projeto | 6.095 nós em 4 s, sem código de terceiros; uma pergunta sobre `Runtime` achou `include/stone/runtime.hpp` |
| Context7 | achou a documentação do AndroidX a partir do nome |

O leitor de Kotlin do Graphify só entende em parte 8 arquivos do app. Para esses,
procure no código.

## Avaliação das instruções

Pendente.

## Pendências

- Gravar o script no ambiente depende da aprovação do dono.
- Só uma sessão nova mostra o ambiente em uso. Nela, confira: `rtk --version`,
  `rtk telemetry status` (deve dizer `enabled: no`), `graphify --version` e
  `claude plugin list`.
