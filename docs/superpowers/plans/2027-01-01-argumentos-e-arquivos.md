# Plano: argumentos, arquivos e programas de texto

**Spec:** `docs/superpowers/specs/2027-01-01-argumentos-e-arquivos-design.md`

Execução direta nesta sessão, com teste antes do código. Manual nos quatro idiomas
e SPEC no mesmo commit de cada função.

- [x] **1. CI:** um trabalho `plan` em `ci.yml` diz se a versão é nova; os
  trabalhos pesados dependem dele. `docs/quality.md` e `AGENTS.md`.
- [x] **2. Motor:** `Runtime::Options::{args, files_dir, text_out}`,
  `Runtime::run_text`, `HttpClient::idle`, `src/file_library.cpp`
  (`register_file(Runtime&)`). Teste: `tests/test_file.cpp`.
- [x] **3. Linha de comando:** argumentos, `--`, `--text`, `--files` e
  `build --text`. Testes em `tests/text/`.
- [x] **4. Exportar qualquer arquivo:** tipo pelo nome na janela, na web e no Android.
- [x] **5. IDE:** `RunCommand`, `NativeTools.runText`, argumentos em
  `GameActivity`. Testes: `RunCommandTest`, `ToolsTest`.
- [x] **6. Manual:** página `ferramentas.md` com animação, nos quatro idiomas.
- [ ] **7.** Revisão, PR, CI, merge e APK da IDE.

## Entradas que mais podem dar errado

- `..`, links e caracteres de controle no caminho: erro, sem sair da pasta.
- Copiar uma pasta para dentro dela mesma: `false`, sem laço infinito.
- `Delete` numa pasta cheia ou num link: não apaga o que está dentro do alvo.
- Falha no meio de uma gravação: o arquivo antigo fica inteiro.
- Jogo gerado que recebe palavras: vão para `sys.args`.
