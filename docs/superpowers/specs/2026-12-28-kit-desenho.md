# Adoção do Vibe Coding Toolkit: desenho

Fonte: [prompt 12](https://github.com/soumatheusgomes/vibe-coding-toolkit/blob/7ef68dd7b00ddfc5cd464458855e4ab66dd2128f/docs/prompts/12-existing-project-setup.md),
revisão `7ef68dd`. Todos os guias e modelos usados são dessa revisão.

## Por quê

Uma sessão de IA nova precisa trabalhar bem no MindStone sem redescobrir as
regras: instruções curtas, ferramentas prontas e verificações confiáveis. O
projeto foi divulgado e recebe gente de fora, então o que é preferência do dono
não pode virar obrigação de quem contribui.

## Objetivos

- Instruções únicas para qualquer agente, com os comandos que de fato existem.
- Lint do Android e análise do C++ no CI, sem erros.
- RTK, Graphify, Context7, Ponytail e Caveman prontos em toda sessão na nuvem.
- Revisão de segurança e avaliação das instruções repetíveis, com registro.

## Fora

- Mudar linguagem, framework, dependências do motor ou o visual do app.
- Dividir arquivos grandes, reformatar o código ou trocar de versão do Android.
- Hooks do Git, bloqueio de push, regras de branch, agendamentos.
- Serviços pagos, contas novas, proxy de modelo, telemetria.
- A auditoria avançada (prompt 16) e o Jev (17), que o kit trata como opcionais.

## Caminhos considerados

| Caminho | Por que sim | Por que não |
|---|---|---|
| **Dividido (escolhido em 28/12/2026)** | o projeto fica com o que serve a todos, e as ferramentas do dono seguem com ele | a preparação do ambiente vale para todos os seus projetos e deixa a primeira abertura mais lenta |
| Tudo no repositório | quem clona recebe tudo | impõe plugins e estilo a quem contribui |
| Só o essencial | menos peças | deixa de fora metade do que foi pedido |

## Situação em 28/12/2026

| Verificação | Antes |
|---|---|
| Compilador (`-Wall -Wextra -Wpedantic`) | sem avisos |
| `ctest` | 64 de 64 |
| Testes de unidade do app | passam |
| `:app:lintDebug` | **falha**: 1 erro, 33 avisos. Não roda no CI |
| `clang-tidy` nos 40 arquivos do motor | 54 avisos, 4 deles do `clang-analyzer` |

Erro do lint: `CodeEditor` estende `EditText`, e o Material pede
`AppCompatEditText`.

## No repositório

### Documentos

| Destino do kit | Aqui |
|---|---|
| `AGENTS.md` | novo: produto em uma linha, comandos, regras de trabalho, mapa dos documentos. Recebe as regras do `CLAUDE.md` atual sem perder nenhuma |
| `CLAUDE.md` | passa a conter só `@AGENTS.md` |
| `PRODUCT.md` | novo: problema, público, o que faz, o que não faz, limites |
| `README.md` | fica; ganha links para os novos |
| `docs/architecture.md` | já existe: `docs/manual/arquitetura.md` |
| `docs/onboarding.md` | já existe: `docs/manual/contribuir.md` e `android/README.md` |
| `docs/design.md` | novo e curto: onde ficam as cores, fontes e componentes do app, do site e da `ui`, e as regras de acessibilidade em uso |
| `docs/quality.md` | novo: o que cada verificação prova, revisão, segurança, avaliação das instruções |
| `docs/setup.md` | novo: revisão do kit, versões, matriz final, resultados e pendências |

Não se criam cópias dos dois que já existem: `AGENTS.md` aponta para eles. Os
documentos novos são em português, sem tradução, porque não fazem parte do
manual. `AGENTS.md` fica em até 100 linhas.

O `AGENTS.md` descreve as ferramentas como opcionais ("se instaladas"). As
respostas são em português claro, com frases completas, também com o Caveman
ligado: ele só tira o que sobra.

### Verificações

- `CodeEditor` passa a `AppCompatEditText`, e o CI do Android roda
  `:app:lintDebug`. Erros reprovam. Os avisos são avaliados um a um: corrige-se o
  que afeta quem usa, e o resto fica contado em `docs/quality.md`.
- `.clang-tidy` com `bugprone-*`, `clang-analyzer-*` e `performance-*`, sem as
  regras que só fazem barulho aqui (cada uma com o motivo). Os avisos atuais são
  corrigidos, e um trabalho novo do CI reprova os próximos.
- `tools/check.sh` junta tudo: motor, testes, `clang-tidy`, e o app quando há SDK.
  O CI chama os mesmos comandos.
- O teste do Termux tenta outro espelho de pacotes quando o sorteado falha: em
  28/12/2026 um espelho sem a lista de pacotes (404) derrubou o CI antes de
  chegar ao nosso código.
- Os jogos gerados continuam abaixo de 1.000.000 bytes (1.200.000 com Lua).

### Graphify

`.graphifyignore` no repositório (código de terceiros, builds, chaves, segredos)
e `graphify-out/` no `.gitignore`. O grafo é gerado só do código, sem modelo.

## No ambiente do Claude

O script de preparação do ambiente `Default` ganha, depois do Superpowers:

| Ferramenta | Como | Cuidado |
|---|---|---|
| RTK | instalador oficial, versão fixada, edição `oss` (Apache 2.0), hash conferido por ele | telemetria desligada; sem o daemon e sem o proxy |
| Graphify | `uv tool install graphifyy`, versão fixada | sem hook do Git |
| Context7 | plugin oficial da Upstash, sem chave | consultas levam só nomes de bibliotecas e dúvidas gerais |
| Ponytail | plugin oficial | registro de uso por projeto desligado; sem webhook |
| Caveman | plugin oficial, só as skills | sem proxy, CLI ou nuvem |

Uma instalação que falhe não impede a sessão de abrir. O script inteiro é testado
aqui antes, e a mudança só é gravada com a aprovação do dono na tela do Claude. O
script atual fica copiado em `docs/setup.md`, para voltar atrás.

Lido antes de propor: o instalador do RTK, os hooks do Ponytail (`c018488`) e do
Caveman (`95227c7`) e o plugin do Context7 (`b7915d6`). Nenhum deles envia dados
com essas opções.

## Matriz de cobertura

| Item do kit | Decisão | Onde e motivo |
|---|---|---|
| Superpowers | reutilizar | já instalado no ambiente (7.1.0) |
| Ponytail, Caveman, RTK, Context7, Graphify | instalar | ambiente |
| Subagentes | integrar | regra curta no `AGENTS.md`: só para trabalho independente ou revisão; modelo mais leve em buscas, o da sessão ou mais capaz em segurança e revisão final |
| ESLint, regras e modelos `eslint/`, prompts 02, 07 e 08 | não se aplica | JavaScript só em testes e numa página; `clang-tidy` e o lint do Android fazem esse papel |
| Limite de 350 linhas | registrar | 27 arquivos passam, contando a tabela da fonte; dividir é trabalho à parte |
| Memória do Claude | integrar | `AGENTS.md`, `docs/` e os desenhos em `docs/superpowers/` |
| Obsidian | não se aplica | não há acervo externo |
| Hooks do cliente | só os das ferramentas | nenhum próprio |
| agent-browser, Chrome DevTools | reutilizar equivalente | Playwright e Chromium já testam o site e a versão web |
| Skills da Anthropic | reutilizar | já vêm com a conta |
| Guia do Codex | parcial | o `AGENTS.md` serve ao Codex; o cliente não é usado aqui, então nada é instalado nem testado |
| Skills da Vercel | não se aplica | não há React, Next.js nem Vercel; a busca de skills do Claude cobre a `find-skills` |
| next-dev-loop, bundle-optimizer, PostgreSQL, shadcn, modelos `next/` | não se aplica | não há Next.js, banco nem shadcn |
| gh-fix-ci | não se aplica | é do Codex; a depuração do Superpowers e a API do GitHub cobrem |
| differential-review | reutilizar equivalente | a skill `security-review` do Claude faz diffs; o prompt 13 faz o repositório inteiro |
| Sentry | não se aplica | o projeto não envia dados de quem usa |
| Harness2 | integrar o método | prompt 15, sem a CLI, com o registro em `docs/setup.md` |
| Avaliação (prompt 14) | executar | os três casos da fixture, em cópias descartáveis |
| aia-harness e outros plugins oficiais | não instalar | repetiriam o que já existe |

## Conferir

- `tools/check.sh` verde, CI e Android verdes, tamanho dos jogos dentro do limite.
- O editor do app funciona como antes nos emuladores.
- Um agente sem contexto acha, só pelo `AGENTS.md`, os comandos e a regra dos
  quatro idiomas.
- Rodar o script do ambiente duas vezes não duplica nada.
- Uma consulta real ao Context7 e uma ao grafo.
- O efeito em sessões novas só se vê abrindo uma: fica pendente, com o passo a
  passo.
- Uma revisão independente do conjunto no fim.

## Limites desta adoção

Os commits vão para a branch de trabalho, porque esta máquina é apagada no fim da
sessão. Nada vai para a `main` sem aprovação. Não há versão nova do app: só muda a
classe do editor, que sai na próxima publicação.

## Por conta de quem implementa

Nomes dos trabalhos do CI, ordem das seções, quais regras do `clang-tidy` ficam de
fora e as versões exatas, desde que estáveis e registradas em `docs/setup.md`.
