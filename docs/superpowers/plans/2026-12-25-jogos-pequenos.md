# Jogos pequenos — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** O jogo Android do Cripta passa de 9,7 MB para menos de 1 MB, sem configuração.

**Architecture:** O código do jogo vai para `android/player/`, usado por dois apps: a IDE (`:app`) e um app só de jogo (`:game`), com um motor sem Lua e outro com. O APK do `:game` vai dentro da IDE como asset. `make_apk` o tira de lá, escolhe motor e processadores e assina, no celular e no PC.

**Tech Stack:** C++17, NDK/CMake com LTO, Kotlin, Gradle (AGP 9.5.3).

**Spec:** `docs/superpowers/specs/2026-12-25-jogos-pequenos-design.md`

## Global Constraints

- Cripta feito com a base de release: menos de 1.000.000 bytes; jogo com Lua: até 1.200.000. O app de release cresce no máximo 2.200.000 bytes sobre 13.602.023.
- Motor em `-O2`; `-Oz` só em arquivos frios.
- Jogo: abre por `io.github.alerrandrov.mindstone.MainActivity`, salva em `files/storage`, nenhuma permissão `android.permission.*`, minSdk 24, targetSdk 36.
- `applicationId` e assinatura do app MindStone não mudam.
- Release: `arm64-v8a` e `armeabi-v7a` na base. Debug: também `x86_64`.
- Textos do app em português no `strings.xml`; comentários do código em inglês; documentação em português.
- Nunca pular ou desligar testes.

## Review Focus

1. `Lua.Import` ou `LUA` (nomes não diferenciam maiúsculas), num módulo ou pacote e não no script principal: o motor com Lua entra e o módulo `.lua` vai junto (Task 3).
2. `processors` escrito à mão, como `processors=ARM64 , arm`, com CRLF, vazio ou repetido: funciona ou dá erro claro, nunca um APK sem motor (Task 3).
3. `lua` num comentário não engorda o jogo; num texto da tela engorda, e o resultado diz a linha (Task 3).
4. Jogo sem motor para este celular: a IDE explica antes de o Android recusar (Task 4).
5. Jogo novo instalado sobre o antigo: mesma tela de entrada e mesmos dados (Tasks 2 e 5).

---

### Task 1: O código do jogo numa pasta comum

**Files:**
- Create: `android/player/java/io/github/alerrandrov/mindstone/{GameScreen,ScreenTools}.kt`, `android/player/cpp/engine_jni.cpp`, `android/player/res/values/player.xml`
- Move para `android/player/`: `GameView.kt`, `GameInput.kt`, `GameSound.kt`, `NativeEngine.kt`, `jni_text.hpp`, `res/mipmap*/`, `drawable/ic_launcher_foreground.xml`, `drawable-nodpi/game_icon.webp`
- Create: `android/app/src/main/java/io/github/alerrandrov/mindstone/NativeTools.kt`; rename `mindstone_jni.cpp` → `tools_jni.cpp`
- Modify: `GameActivity.kt`, `Ui.kt`, `Sessions.kt`, `EditorTabs.kt`, `ProjectActivity.kt`, `GameBuilder.kt`, `android/app/build.gradle.kts`, `android/app/src/main/cpp/CMakeLists.txt`, `proguard-rules.pro`, `values/{strings,colors,themes}.xml`

**Interfaces:**
- Produces: `abstract class GameScreen : Activity()` com tudo que `GameActivity` faz hoje, menos escolher o script, e dois pontos de extensão: `protected abstract fun open(storage: String): Long` (0 fecha a tela) e `protected open fun ended(handle: Long)`, chamado antes de `destroy`.
- Produces: `NativeEngine` só com o que o jogo usa (de `create` a `errors`); `NativeTools` com `replCreate`, `replDestroy`, `replFeed`, `replHelp`, `pkg`, `build`, `checkLua`, `check`, com as assinaturas de hoje. Os dois carregam `mindstone_jni`.
- Produces: `ScreenTools.kt` com `Context.color`, `Context.dp`, `Activity.drawBehindSystemBars` e `parseDiagnostics`; `player.xml` com `status_error`, `cannot_run`, `game_background`, `game_error`, `syn_interp` e `Theme.MindStone.Game`.

- [ ] **Step 1:** Mover e dividir. `:app` passa a ler `../player/java` e `../player/res` em `sourceSets`, e o CMake compila `engine_jni.cpp` e `tools_jni.cpp` na mesma `mindstone_jni`. Nenhum comportamento muda, então os testes que já existem são a prova.
- [ ] **Step 2:** Run: `cd android && ./gradlew testDebugUnitTest assembleRelease assembleDebugAndroidTest`. Expected: `BUILD SUCCESSFUL`.
- [ ] **Step 3:** Run: `grep -rl "NativeEngine_\(repl\|pkg\|build\|check\)" android`. Expected: nada.
- [ ] **Step 4: Commit** "android: separa o código do jogo do código da IDE".

### Task 2: O app só de jogo

**Files:**
- Create: `android/game/build.gradle.kts`, `android/game/proguard-rules.pro`, `android/game/src/main/AndroidManifest.xml`, `android/game/src/main/java/io/github/alerrandrov/mindstone/GameActivity.kt`, `android/game/src/main/cpp/{CMakeLists.txt,no_lua.cpp}`, `android/game/src/main/assets/mindstone-runtime.txt`, `android/tools/check-game-base.sh`
- Modify: `android/settings.gradle.kts`, `android/app/build.gradle.kts`

**Interfaces:**
- Consumes: `GameScreen`, `NativeEngine`, `android/player/` (Task 1).
- Produces: APK com `assets/mindstone-runtime.txt`, `lib/ABI/libmindstone_jni.so` (sem Lua) e `lib/ABI/libmindstone_lua.so` (com Lua), comprimidos.
- Produces: esse APK em `assets/mindstone-game.apk` da IDE: a variante debug leva a base debug; a release, a base release.

- [ ] **Step 1: Escrever a verificação que falha,** `check-game-base.sh BASE.apk ABI...`: com `aapt2 dump badging`/`xmltree` e `unzip -l`, exige a tela de entrada `io.github.alerrandrov.mindstone.MainActivity`, `extractNativeLibs=true`, minSdk 24, targetSdk 36, nenhum `uses-permission`, o meta-data `mindstone.game_icon`, a marca `mindstone-game-icon-v1` em `res/`, exatamente os dois `.so` de cada ABI pedida, nenhum arquivo `kotlin/`, `DebugProbesKt.bin` ou `androidx`; e, com `llvm-nm -D`, só símbolos `Java_…NativeEngine_…` exportados e nenhum texto `lua_newstate` ou `LuaBridge` no motor sem Lua.
- [ ] **Step 2:** Run: `sh android/tools/check-game-base.sh android/game/build/outputs/apk/release/game-release-unsigned.apk arm64-v8a armeabi-v7a`. Expected: FAIL, o arquivo não existe.
- [ ] **Step 3: Módulo `:game`.** Mesmo `namespace` da IDE, sem dependências, R8 e redução de recursos nas duas variantes, `useLegacyPackaging = true`, `ndk.abiFilters` por variante, mesma versão (`MINDSTONE_VERSION_CODE`) da IDE. A `GameActivity` daqui abre `assets/game.msb`; `MainActivity` é um `activity-alias` para ela, com o `intent-filter` de entrada.
- [ ] **Step 4: Motores.** CMake com LTO, `-O2`, `--gc-sections`, `--exclude-libs,ALL` e um version script que só exporta `Java_*`. `mindstone_jni` liga `no_lua.cpp` (define `register_lua`, que não faz nada, e `is_empty_lua_table`, que dá falso) antes de `stone_core`, para o `lua_bridge` nem ser puxado; `mindstone_lua` liga só `stone_core`.
- [ ] **Step 5: Levar a base para a IDE.** Configuração Gradle consumível em `:game`, por variante, com `SingleArtifact.APK`, e uma tarefa `CopyGameBase` em `:app`, no molde de `CopyWebRuntime`.
- [ ] **Step 6:** Run: `cd android && ./gradlew assembleRelease assembleDebug` e o script do Step 2 nas duas bases (debug também com `x86_64`). Expected: passa; `unzip -l` da IDE mostra `assets/mindstone-game.apk`.
- [ ] **Step 7: Commit** "android: app só de jogo, com motor sem e com Lua".

### Task 3: O gerador escolhe o que vai no jogo

**Files:**
- Modify: `include/stone/apk.hpp`, `src/apk.cpp`, `include/stone/bundle.hpp`, `src/bundle.cpp`, `src/lua_bridge.cpp`, `docs/SPEC.md`, `tests/android/{make_runtime.py,README.md}`
- Create: `tests/android/base.apk` e `tests/android/runtime-59.apk` (o `runtime.apk` de hoje, renomeado: gera do jeito antigo)
- Modify: `android/app/src/main/java/.../MainActivity.kt` (sai o desvio para o jogo) e apagar o `mindstone-runtime.txt` da IDE
- Test: `tests/test_apk.cpp`

**Interfaces:**
- Consumes: os nomes de arquivo da Task 2.
- Produces em `ApkRequest`: `std::string lua;` (onde a Lua é usada, `"mapa.ss:3"`; vazio é sem Lua) e `std::vector<std::string> abis;` (vazio: todos da base).
- Produces em `ApkResult`: `std::vector<std::string> abis;`
- Produces no jogo: `assets/mindstone-engine.txt`, com as linhas `lua = mapa.ss:3` (ou `lua =`) e `processors = arm64, arm`.
- Produces: `bool processors_to_abis(const std::string& text, std::vector<std::string>& abis, std::string& error)` em `apk.hpp`: `arm64` → `arm64-v8a`, `arm` → `armeabi-v7a`, `x86_64` → `x86_64`; vírgulas ou espaços, sem diferenciar maiúsculas, repetidos uma vez só.

- [ ] **Step 1: Testes que falham** em `tests/test_apk.cpp`, com `runtime.apk` novo (a IDE com `assets/mindstone-game.apk` dentro):
  - `test_game_base`: o jogo tem `lib/arm64-v8a/libmindstone_jni.so` com o conteúdo do motor sem Lua, nenhum `libmindstone_lua.so`, nada da IDE; os `.so` seguem comprimidos (`method == 8`); com `lua = "a.ss:1"` o `libmindstone_jni.so` tem o conteúdo do motor com Lua.
  - `test_uses_lua`: entra com `lua.Eval("1")`, `Lua.Import("m")` (e `m.lua` vai no pacote), `LUA.x` num módulo importado e em `>@lua.x@`; não entra com `// usa lua`, `var lualine = 1`, `var x_lua = 1` nem sem a palavra. O lugar é `arquivo:linha`.
  - `test_processors`: `processors_to_abis` para `arm64`, `ARM64 , arm`, `arm arm`; erro para vazio e `mips`. Pelo `build_game`, `project.cfg` com `processors=arm64\r\n` deixa só `lib/arm64-v8a/`; `processors = mips` falha com `project.cfg: processors: não conheço 'mips'; use arm64, arm ou os dois, separados por vírgula`; um processador que a base não tem também falha, dizendo quais ela tem.
  - `test_old_runtime`: `runtime-59.apk` ainda gera o jogo como hoje.
- [ ] **Step 2:** Run: `$S/math.sh`. Expected: `apk` falha por falta das funções novas.
- [ ] **Step 3: Implementar.** `make_apk` troca o runtime pela base se achar `assets/mindstone-game.apk`; `apk_can_run_games` aceita a base ou a marca antiga; `lua_imports` passa a não diferenciar maiúsculas no `lua.Import`. A saída ganha `  motor: sem Lua; arm64, arm` ou `  motor: com Lua (mapa.ss:3); arm64, arm`, e o tamanho em bytes.
- [ ] **Step 4:** Atualizar a SPEC (seção do build de Android) e regenerar as fixtures com `make_runtime.py`.
- [ ] **Step 5:** Run: `$S/math.sh`. Expected: tudo passa.
- [ ] **Step 6:** Run: `build/mindstone build examples/cripta.ss --name Cripta --runtime android/app/build/outputs/apk/release/*.apk -o cripta.apk` numa pasta temporária, mais `apksigner verify` e `stat -c %s`. Expected: assinatura aceita, menos de 1.000.000. O mesmo com um script que usa Lua: até 1.200.000.
- [ ] **Step 7: Commit** "build: jogos Android só com o que usam".

### Task 4: O que a IDE mostra

**Files:**
- Create: `android/app/src/main/java/.../GameEngineInfo.kt`
- Modify: `BuildActivity.kt`, `GameInstaller.kt`, `values/strings.xml`
- Test: `android/app/src/test/java/.../GameEngineInfoTest.kt`, `GameBuilderTest.kt`

**Interfaces:**
- Consumes: `assets/mindstone-engine.txt` (Task 3).
- Produces: `data class GameEngineInfo(val luaAt: Pair<String, Int>?, val processors: List<String>)` com `companion fun read(apk: File): GameEngineInfo?` (nulo para jogos gerados antes) e `fun runsOn(abis: List<String>): Boolean`.
- Produces: `GameInstaller.Conflict.OTHER_PROCESSOR`, conferido antes dos outros.

- [ ] **Step 1: Testes que falham.** JVM: lê com Lua, sem Lua e zip sem o arquivo; `runsOn(listOf("armeabi-v7a"))` é falso com só `arm64` e verdadeiro com `arm64, arm`. Emulador, em `GameBuilderTest`: `aSmallGameHasNoLua` (menos de 3.000.000 bytes, base debug com 3 processadores) e `luaIsFoundInAModule` (`luaAt == "util.ss" to 1`).
- [ ] **Step 2:** Run: `./gradlew testDebugUnitTest`. Expected: FAIL, `GameEngineInfo` não existe.
- [ ] **Step 3: Implementar.** Textos exatos: `Sem Lua: nenhum script usa.`, `Com Lua: usada em %1$s, linha %2$d.`, `Para celulares de 64 e 32 bits.`, `Só para celulares de 64 bits.`, `Só para celulares de 32 bits.` e, ao instalar, `Este jogo não tem motor para o processador deste aparelho. No project.cfg, a linha processors escolhe os processadores.`
- [ ] **Step 4:** Run: `./gradlew testDebugUnitTest assembleDebugAndroidTest`. Expected: passa.
- [ ] **Step 5: Commit** "android: Gerar jogo diz o que foi junto".

### Task 5: CI, medidas e documentação

**Files:**
- Modify: `.github/workflows/android.yml`, `android/README.md`, `README.md`

- [ ] **Step 1:** No job `apk`, depois do build: `check-game-base.sh` na base de release, `mindstone build examples/cripta.ss` com ela e erro se passar de 999.999 bytes; o tamanho vai no resumo. A base de release é gerada mesmo sem a chave.
- [ ] **Step 2:** `test-game-apk.sh` e `test-built-game.sh` ficam como estão: abrir por `MainActivity`, achar `files/storage/bundle__main.ss.txt` e atualizar por cima provam o Review Focus 5. Um dos dois jogos do workflow passa a usar Lua, para os dois motores rodarem no emulador.
- [ ] **Step 3:** Documentar: o que vai num jogo, `processors`, os números medidos, `android/player` e `android/game`.
- [ ] **Step 4:** Velocidade: `Cripta` por 1.500 quadros no motor `-O2` de antes e no de agora, três vezes cada, no PC. Expected: diferença dentro da variação das medidas.
- [ ] **Step 5: Commit** e rodar android.yml e ci.yml no ramo. Expected: os dois verdes, nos três emuladores.
- [ ] **Step 6:** Com o APK do CI: tamanho do app (até 15.802.023), do Cripta e de um jogo com Lua. Mandar o APK do MindStone e o do Cripta ao usuário.
