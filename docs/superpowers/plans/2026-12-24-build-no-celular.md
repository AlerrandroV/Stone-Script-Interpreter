# Build no celular — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Gerar, instalar e compartilhar um jogo (APK ou página web) dentro do app Android, sem PC nem internet.

**Architecture:** O `build_game` em C++, hoje só no programa de PC, vira uma biblioteca que o app também usa por JNI, com o APK instalado como base. Kotlin cuida de `project.cfg`, da chave, da tela e das intents do Android.

**Tech Stack:** C++17, JNI, Kotlin, Material 3 (já no app), `java.security.KeyStore` PKCS12, Emscripten (só no CI, para a página web).

**Spec:** `docs/superpowers/specs/2026-12-24-build-no-celular-design.md`

## Global Constraints

- `minSdk = 24`, `targetSdk = 36`; `applicationId` e assinatura do MindStone não mudam.
- Nenhuma dependência nova no app nem no motor.
- Textos da interface em português, em `strings.xml`; comentários do código em inglês.
- Os jogos gerados não têm `INTERNET` nem `REQUEST_INSTALL_PACKAGES`.
- Chave em `files/keys/android-key.pem`, resultados em `files/builds/PROJETO/`.
- Senhas e chaves nunca vão para log, exceções ou mensagens; testes criam as suas chaves e as apagam.
- Build, chave e cópias fora da thread principal.
- Nunca pular ou desativar um teste para passar.
- Commits no branch `ccr-9d1e4b4a-0lqron`, com autor Claude e os trailers da sessão.
- **Pré-requisito:** a etapa 1 fechada (testes nos três Androids, CI do motor e correções da revisão).

## Como verificar

| Nome | Comando | Passa quando |
|---|---|---|
| **MOTOR** | `cmake --build build -j4 && (cd build && ctest -j4 --output-on-failure)` | `100% tests passed` |
| **JVM** | `cd android && ./gradlew testDebugUnitTest` | `BUILD SUCCESSFUL` |
| **APP** | `cd android && ./gradlew assembleDebug assembleDebugAndroidTest` | `BUILD SUCCESSFUL`, sem avisos novos |
| **TELAS** | push e dispatch de `android.yml` no branch | os três jobs `emulator` com `success` |

## Review Focus

1. Gerar de novo depois de renomear o projeto: o jogo atualiza por cima, com os dados salvos (Task 3 e 9).
2. Imagem de ícone enorme, girada por EXIF, transparente ou não quadrada: ícone correto e sem falta de memória (Task 6).
3. Falta de espaço ou app fechado no meio do build: o resultado anterior continua inteiro e `version_code` não sobe (Task 4).
4. Restaurar com senha errada ou com um arquivo que não é chave: a chave atual não é tocada (Task 5).
5. Principal em pasta que importa módulo da raiz, e pacote global: funcionam no jogo gerado como no IDE (Task 1).

## File Structure

K/, T/ e U/ são as pastas Kotlin do app, dos testes JVM e dos testes de tela, como no plano da etapa 1.

| Arquivo | Papel |
|---|---|
| `src/bundle.cpp`, `src/apk.cpp` | build e APK, agora na biblioteca `stone_build` |
| `K/BuildConfigFile.kt` | dados de build em `project.cfg` |
| `K/GameBuilder.kt` | junta projeto, base, chave e resultado |
| `K/SigningKeys.kt` | criar, copiar com senha e restaurar a chave |
| `K/GameIcon.kt` | imagem escolhida → PNG quadrado |
| `K/BuildActivity.kt` | a tela |
| `K/GameInstaller.kt` | instalar, compartilhar, salvar, conflitos |

---

### Task 1: Motor — build de um projeto

**Files:** Modify `include/stone/bundle.hpp`, `src/bundle.cpp`, `src/mindstone.cpp`, `CMakeLists.txt`; Test `tests/test_apk.cpp`, `tests/bundle_project/` (novo)

**Interfaces — Produces:**
```cpp
// BuildOptions
std::string root;    // project folder: names are relative to it; default: the script's folder
std::string icon;    // PNG for an Android game
struct BuildProblem { std::string file; int line; int col; std::string message; bool warning; };
struct BuildResult { std::string output; std::string package; std::string version_name; long version_code; std::vector<BuildProblem> problems; };
int build_game(const BuildOptions&, const char* argv0, std::ostream& out, std::ostream& err, BuildResult* result = nullptr);
```

- [ ] **Step 1: Testes que falham** em `test_apk.cpp`, com `tests/bundle_project/` (`jogo/main.ss` importa `util` da raiz e o pacote `caixa` de uma pasta global): `project_main_in_a_folder` (`bundle.main == "jogo/main.ss"`, `files` contém `util.ss`); `global_packages_are_bundled` (o bundle, executado por `Interpreter`, imprime o valor do pacote); `problems_name_the_file_and_line` (erro em `util.ss` linha 2 → `file == "util.ss"`, `line == 2`, `warning == false`); `missing_import_is_a_warning`.
- [ ] **Step 2:** MOTOR falha por falta de `root` e `BuildResult`.
- [ ] **Step 3: Implementar.** `BuildProblem.file` é relativo a `root`. Os textos em `out`/`err` do PC não mudam. Alvo novo `stone_build` (`apk.cpp`, `bundle.cpp`), definido antes do `return()` de `MINDSTONE_BUILD_CLI` e ligado por `stone_cli`.
- [ ] **Step 4:** MOTOR passa. **Commit** "build: pasta do projeto, pacotes globais e lista de problemas".

### Task 2: APK — sem permissões e com ícone próprio

**Files:** Modify `src/apk.cpp`, `include/stone/apk.hpp`, `src/mindstone.cpp`, `android/app/src/main/AndroidManifest.xml`, `android/app/src/main/res/`, `tests/android/runtime.apk` (gerado de novo a partir do APK de depuração, com biblioteca e dex falsos, como diz o README da pasta); Test `tests/test_apk.cpp`

**Interfaces — Produces:** `ApkRequest::icon` (bytes do PNG, vazio = ícone do MindStone); opção `--icon` no PC.

- [ ] **Step 1: Testes que falham:** `game_has_no_ide_permissions` (nenhum `uses-permission` `INTERNET`/`REQUEST_INSTALL_PACKAGES`; o `DYNAMIC_RECEIVER…` do pacote do jogo continua); `game_drops_ide_assets` (sem `assets/mindstone-web.html` e `assets/examples/`); `icon_replaces_the_placeholder` (`android:icon` e `roundIcon` apontam para o recurso do jogo e o arquivo dele tem os bytes do PNG); `without_icon_keeps_the_app_icon`; `icon_must_be_png` (erro claro); `runtime_without_icon_slot_is_reported`.
- [ ] **Step 2: Implementar.** Remover elementos XML do início ao fim, com os filhos. No app, `drawable-nodpi/game_icon.webp` é o lugar do ícone: um WebP com a marca `mindstone-game-icon-v1` nos bytes, que o gerador procura no APK (os nomes dos recursos mudam na versão de release). O Android reconhece PNG pelo conteúdo, não pela extensão. `mipmap/game_icon` usa a imagem direto no Android 7 e, em `anydpi-v26`, um `adaptive-icon` com `<inset android:inset="16.67%">`. Uma `<meta-data android:name="mindstone.game_icon" android:resource="@mipmap/game_icon">` dá ao gerador o id do recurso.
- [ ] **Step 3:** MOTOR e APP passam; o APK gerado do **release** passa em `apksigner verify --min-sdk-version 24` e `aapt2 dump badging` mostra o ícone novo e nenhuma das permissões. **Commit** "build: jogos Android sem permissões do IDE e com ícone próprio".

### Task 3: Dados de build do projeto

**Files:** Create `K/BuildConfigFile.kt`; Modify `K/Project.kt`, `K/ProjectStore.kt`; Test `T/BuildConfigFileTest.kt`

**Interfaces — Produces:**
```kotlin
data class GameInfo(val name: String, val version: String, val versionCode: Int, val packageName: String?, val icon: String?)
fun Project.gameInfo(): GameInfo            // defaults: project name, "1.0", 0, null, null
fun Project.saveGameInfo(info: GameInfo)    // other lines and comments of project.cfg stay
fun ProjectStore.projectsWithPackage(name: String): List<Project>
fun defaultPackage(name: String): String    // same result as default_android_package in C++
```

- [ ] **Step 1: Testes JVM que falham:** `defaultsComeFromTheProject`; `savingKeepsMainAndUnknownLines`; `badNumbersFallBack` (`version_code = abc` → 0); `duplicateForgetsPackageAndCode`; `renameKeepsThePackage`; `zipKeepsThePackage`; `defaultPackageMatchesTheEngine` ("Ação 2" e "123" com os valores de `test_apk.cpp`); `movingTheIconUpdatesTheConfig` (renomear ou mover `icone.png`, como já ocorre com `main`).
- [ ] **Step 2: Implementar.** JVM passa. **Commit** "IDE Android: nome, versão e pacote do jogo em project.cfg".

### Task 4: Gerar pelo app

**Files:** Create `K/GameBuilder.kt`; Modify `mindstone_jni.cpp`, `android/app/src/main/cpp/CMakeLists.txt`, `K/NativeEngine.kt`; Test `U/GameBuilderTest.kt`

**Interfaces — Consumes:** Tasks 1 a 3. **Produces:**
```kotlin
enum class Target(val extension: String) { APK("apk"), WEB("html") }
class BuildProblem(val file: String, val line: Int, val col: Int, val message: String, val warning: Boolean)
sealed interface BuildOutcome {
    class Done(val file: File, val warnings: List<BuildProblem>, val newKey: Boolean) : BuildOutcome
    class Failed(val message: String, val problems: List<BuildProblem>) : BuildOutcome
}
class GameBuilder(context: Context, store: ProjectStore) {
    fun build(project: Project, target: Target): BuildOutcome   // blocking
    fun last(project: Project, target: Target): File?
}
```

- [ ] **Step 1: Testes de emulador que falham** (sem tela): `buildsAnApkFromTheInstalledApp` (`packageManager.getPackageArchiveInfo` devolve pacote, `versionName` e `versionCode`; `requestedPermissions` sem as duas do IDE); `codeGrowsOnlyAfterSuccess`; `failedBuildKeepsTheLastFile`; `twoBuildsUseTheSameKey`; `reportsTheFileAndLine`; `aSecondBuildWaits` (duas chamadas ao mesmo tempo não se misturam).
- [ ] **Step 2: Implementar.** Base = `applicationInfo.sourceDir`; `search_paths` = `files/packages`. Arquivo `NOME-VERSÃO.apk`, com o nome limpo por `Names.sanitizeFile`; o anterior do mesmo tipo é apagado só depois. O pacote é gravado em `project.cfg` junto com o novo `version_code`, após o sucesso. Um `synchronized` por processo.
- [ ] **Step 3:** APP e TELAS passam. **Commit** "IDE Android: gerar o APK do jogo dentro do app".

### Task 5: Cópia da chave de assinatura

**Files:** Create `K/SigningKeys.kt`; Test `T/SigningKeysTest.kt`, `U/SigningKeysDeviceTest.kt`

**Interfaces — Produces:**
```kotlin
class SigningKeys(files: File) {
    val file: File; val exists: Boolean
    var backedUp: Boolean
    fun fingerprint(): String?                      // SHA-256 of the certificate
    fun export(password: CharArray, out: OutputStream)
    fun read(input: InputStream, password: CharArray): Restored   // changes nothing
    fun replace(key: Restored)
}
```

- [ ] **Step 1: Testes que falham**, na JVM e num emulador (o PKCS12 do Android 7 é outra implementação): `exportAndRestoreGiveTheSameKey` (mesma impressão digital e PEM lido pelo motor); `wrongPasswordChangesNothing`; `notAKeyFileChangesNothing`; `shortPasswordIsRefused` (7 caracteres); `replacingMarksItBackedUp`; `aNewKeyIsNotBackedUp`; `messagesNeverContainThePassword`.
- [ ] **Step 2: Implementar.** Só RSA. `replace` grava num temporário e renomeia; permissões só do dono. As senhas em `CharArray` são zeradas depois do uso. No CI, `openssl pkcs12` abre um arquivo exportado pela JVM.
- [ ] **Step 3:** JVM, APP e TELAS passam. **Commit** "IDE Android: cópia com senha da chave de assinatura".

### Task 6: Ícone

**Files:** Create `K/GameIcon.kt`; Test `U/GameIconTest.kt`

**Interfaces — Produces:** `object GameIcon { const val SIZE = 432; fun import(project: Project, open: () -> InputStream): String }` (caminho gravado em `project.cfg`).

- [ ] **Step 1: Testes de emulador que falham:** `cropsTheCenter` (1000×500 com cores por região); `followsTheExifRotation`; `hugeImagesAreSampled` (8000×8000); `keepsTransparency`; `notAnImageIsExplained` e `icone.png` antigo intacto; `replacesTheOldIcon`.
- [ ] **Step 2: Implementar** com `BitmapFactory` (`inSampleSize`) e `android.media.ExifInterface`. TELAS passa. **Commit** "IDE Android: ícone do jogo".

### Task 7: Base da página web dentro do app

**Files:** Modify `.github/workflows/android.yml`, `android/app/build.gradle.kts`, `K/GameBuilder.kt`, `android/README.md`; Test `U/GameBuilderTest.kt`

- [ ] **Step 1: Testes que falham:** `buildsAWebPage` (o HTML tem o nome do jogo em `<title>` e o bloco `mindstone-game` cheio); `webIsHiddenWithoutTheRuntime`.
- [ ] **Step 2: Implementar.** Job `web-runtime` em `android.yml` compila `mindstone-web.html` com a mesma versão do Emscripten de `ci.yml`, com cache por hash dos fontes; `apk` e `emulator` dependem dele. A propriedade Gradle `mindstone.webRuntime` (ou `build-web/mindstone-web.html`, se existir) copia o arquivo para os assets. Sem ele, o app compila e a opção "Página web" não aparece. Release no CI falha se o arquivo faltar.
- [ ] **Step 3:** No CI, a página gerada no emulador é copiada para o runner e passa em `tests/web/smoke.mjs`. O APK cresce no máximo 700.000 bytes por causa da página. **Commit** "IDE Android: gerar a página web do jogo".

### Task 8: Tela "Gerar jogo"

**Files:** Create `K/BuildActivity.kt`, `K/GameInstaller.kt`; Modify `K/ProjectActivity.kt`, `K/MainActivity.kt`, `AndroidManifest.xml`, `res/xml/file_paths.xml`, `strings.xml`; Test `U/BuildScreenTest.kt`, `U/LookTest.kt`

**Interfaces — Consumes:** Tasks 3 a 7. **Produces:** `BuildActivity.open(context: Context, project: String)`; `GameInstaller.conflict(file: File): Conflict?` (`OTHER_SIGNATURE`, `NEWER_INSTALLED`).

- [ ] **Step 1: Testes de tela que falham:** `buildsAndOffersTheActions`; `remembersTheChoices`; `errorOpensTheEditorAtTheLine`; `missingImportShowsAWarning`; `webHasNoInstall`; `asksToBackUpTheKeyUntilSaved`; `restoringAnotherKeyAsksFirst`; `samePackageInTwoProjectsWarns`; `rotatingDuringTheBuildKeepsIt`; `invalidVersionIsExplained`. A tela nova entra em `LookTest` (claro, escuro, botões de 48 dp).
- [ ] **Step 2: Implementar.** O build roda num executor do processo, com o estado fora da Activity, para sobreviver à rotação. Instalar usa `REQUEST_INSTALL_PACKAGES`, `ACTION_VIEW` com `application/vnd.android.package-archive` e o `FileProvider`, que passa a incluir `files/builds/`. Se `canRequestPackageInstalls()` for falso, abre antes a tela de autorização do Android. Campos de senha não aparecem em capturas (`FLAG_SECURE` no diálogo).
- [ ] **Step 3:** Renomear e apagar um projeto levam `files/builds/PROJETO/` junto (teste JVM em `ProjectStoreTest`).
- [ ] **Step 4:** JVM, APP e TELAS passam; olhar as capturas. **Commit** "IDE Android: tela para gerar, instalar e compartilhar o jogo".

### Task 9: Terminal, teste completo e documentação

**Files:** Modify `K/Sessions.kt`, `android/tools/test-game-apk.sh`, `.github/workflows/android.yml`, `README.md`, `android/README.md`; Test `U/ToolsTest.kt`, `U/GameBuilderTest.kt`

- [ ] **Step 1: Testes que falham:** `buildFromTheTerminal`; `buildWebFromTheTerminal`; `buildOutsideAProjectIsExplained`.
- [ ] **Step 2: Implementar** `mindstone build [--web]`, com a mesma fila da tela, e a ajuda.
- [ ] **Step 3: Teste completo no CI:** o emulador gera no app a versão 1 de um projeto; `adb install`, abre e salva um dado. O projeto é renomeado, a versão 2 é gerada e instalada com `adb install -r`; o jogo lê o dado da versão 1.
- [ ] **Step 4: Documentação:** gerar, ícone, versão, chave e cópia, aviso do Play Protect, `--icon`, e como pôr a página num link.
- [ ] **Step 5: Fechamento.** MOTOR em `build`, `build-clang` e `build-asan`; JVM; APP; TELAS; `ci.yml` por dispatch; tamanho do APK. **Commit** "IDE Android: build pelo terminal e documentação".
