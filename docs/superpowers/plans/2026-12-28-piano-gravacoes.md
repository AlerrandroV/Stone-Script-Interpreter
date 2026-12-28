# Piano: gravações em WAV — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Salvar, organizar e exportar em WAV as músicas do Piano.

**Architecture:** `audio.Mix` usa o próprio `Mixer`, então o WAV é o que se ouve. `Export` deixa os bytes no `Runtime`, e cada sistema os busca depois do frame, como `sys.Copy`. O modal e o gerenciador do Piano são componentes da `ui`.

**Tech Stack:** C++17, SDL3 (`SDL_ShowSaveFileDialog`), `ACTION_CREATE_DOCUMENT`, download do navegador.

**Spec:** `docs/superpowers/specs/2026-12-28-piano-gravacoes-design.md`

## Global Constraints

- Nomes de arquivo: a regra de `som.Save`. Nada é lido ou escrito fora da pasta de sons do jogo.
- `Mix`: até 180 s; sem volume geral. Mono quando os dois lados são iguais.
- Sem permissão nem dependência nova. Jogo gerado abaixo de 1 MB (1,2 MB com Lua).
- Manual nos quatro idiomas e `docs/SPEC.md` §14.3.

## Review Focus

1. Duas notas iguais sobrepostas, nota ainda apertada ao parar, e 60 s cheios de acordes: o WAV termina, sem travar o jogo.
2. Teclas digitadas no nome não tocam o piano nem acionam os atalhos.
3. Nome com `/`, vazio, com acento, só com `.wav`, ou repetido.
4. Fechar a tela de salvar sem escolher, ou o Android encerrar o jogo enquanto ela está aberta.
5. Sair e voltar: as músicas continuam lá; um WAV sem notas guardadas não quebra o gerenciador.

## Tasks

- [ ] **1. Motor** — `src/audio.cpp`, `src/audio_library.cpp`, `runtime.hpp`, `tests/test_audio.cpp`. `Sound mix_sounds(const std::vector<MixPart>&)`; `Runtime::set_export(bool)`, `bool take_export(std::string& name, std::string& bytes)`. Testes: um som sozinho sai igual; início e duração em pontos; dois lados; pasta com `Files`, `Rename`, `Delete`; nomes ruins; `Export` com e sem quem receba.
- [ ] **2. PC e web** — `window_runner.cpp`, `web_runner.cpp`, `shell.html`, `tests/web/export.mjs`: o arquivo baixado é igual ao de `Save`.
- [ ] **3. Android** — `engine_jni.cpp`, `NativeEngine.kt`, `GameScreen.kt`; teste no emulador.
- [ ] **4. Piano** — `examples/piano.ss`, `tests/test_examples.cpp`.
- [ ] **5. Manual** nos quatro idiomas, SPEC, versão 0.3.0.
- [ ] **6. CI**, APK, e a `main` quando houver o pedido.
