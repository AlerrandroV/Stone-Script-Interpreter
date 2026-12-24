# IDE: projetos, arquivos e Material You — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Fazer do app Android um IDE por projetos, com árvore de arquivos, abas, zip e visual Material You, sem perder scripts nem dados salvos.

**Architecture:** A lógica de projetos fica em classes Kotlin que só usam `java.io.File`, testadas na JVM. As telas (Views + Material 3) usam essas classes e são testadas nos emuladores do CI. O motor C++ ganha só uma pasta-base opcional para nomear os arquivos de `storage`.

**Tech Stack:** C++17, JNI, Kotlin 2.4.21, AGP 9.5.3, `com.google.android.material:material:1.14.0`, JUnit 4.13.2, UiAutomator.

**Spec:** `docs/superpowers/specs/2026-12-24-ide-projetos-material-design.md`

## Global Constraints

- `minSdk = 24`, `targetSdk = 36`; `applicationId` e assinatura não mudam.
- Única dependência nova do app: `com.google.android.material:material:1.14.0`. Testes na JVM: `junit:junit:4.13.2`. O motor não ganha dependências.
- O APK de release não pode crescer mais de 3 MB (3.145.728 bytes) por causa da biblioteca.
- Textos da interface em português, em `strings.xml`; comentários do código em inglês, como no resto do projeto.
- Projetos em `files/projects/NOME/`, dados salvos em `files/saves/NOME/`, pacotes globais em `files/packages/`.
- A `GameActivity` continua `android.app.Activity`, com o tema próprio, sem Material.
- PC, web e jogos empacotados gravam `storage` com os mesmos nomes de hoje.
- Leitura e gravação de zip, duplicação e exclusão de projeto fora da thread principal.
- Nunca pular ou desativar um teste para passar.
- Commits no branch `ccr-9d1e4b4a-0lqron`, com autor Claude e os trailers da sessão.

## Como verificar

| Nome | Comando | Passa quando |
|---|---|---|
| **MOTOR** | `cmake --build build -j8 && (cd build && ctest --output-on-failure)` | `100% tests passed` |
| **JVM** | `cd android && ./gradlew testDebugUnitTest` | `BUILD SUCCESSFUL` |
| **APP** | `cd android && ./gradlew assembleDebug assembleDebugAndroidTest` | `BUILD SUCCESSFUL`, sem avisos novos |
| **TELAS** | `git push`, depois `gh api -X POST repos/AlerrandroV/Stone-Script-Interpreter/actions/workflows/android.yml/dispatches -f ref=ccr-9d1e4b4a-0lqron` | os três jobs `emulator (API 24/30/36)` com `success` |

Este ambiente não tem KVM, então os testes de tela só rodam no CI. Um push
neste branch não dispara o CI sozinho; por isso o `dispatch`.

## Review Focus

1. Girar o celular ou trocar claro/escuro com texto não salvo em várias abas: nada se perde (Task 6).
2. Renomear ou mover um arquivo aberto com mudanças não salvas: elas vão para o caminho novo, e o antigo não reaparece (Task 8).
3. Projeto com espaço e acento no nome ("Ação 2"): roda, salva e funciona no terminal (Tasks 2, 6 e 7).
4. Zip feito no PC, com `__MACOSX/`, sem pasta única no topo ou sem `project.cfg`: importa certo (Task 5).
5. Renomear mudando só maiúsculas ("cripta" → "Cripta"): funciona em vez de dizer que o nome já existe (Tasks 3 e 4).

## File Structure

Base Kotlin: `android/app/src/main/java/io/github/alerrandrov/mindstone/` (**K/**).
Testes JVM: `android/app/src/test/java/io/github/alerrandrov/mindstone/` (**T/**).
Testes de tela: `android/app/src/androidTest/java/io/github/alerrandrov/mindstone/` (**U/**).

| Arquivo | Papel |
|---|---|
| `K/Names.kt` | regras de nomes de projeto e de arquivo |
| `K/Project.kt` | um projeto: principal, arquivos, árvore, dados salvos |
| `K/ProjectStore.kt` | a coleção de projetos |
| `K/LegacyMigration.kt` | `files/scripts` → "Meus scripts" |
| `K/ProjectZip.kt` | exportar e importar |
| `K/IdeActivity.kt` | base Material das telas do IDE (cores dinâmicas) |
| `K/ProjectActivity.kt` | tela do projeto; substitui `EditorActivity.kt` |
| `K/EditorTabs.kt` | abas abertas, texto não salvo, restauração |
| `K/FileDrawer.kt` | árvore na gaveta e ações dos itens |
| `K/Dialogs.kt` | diálogos de nome, confirmação e escolha de pasta |
| `K/MainActivity.kt` | reescrita: lista de projetos |
| `K/ScriptStore.kt`, `K/EditorActivity.kt` | apagados na Task 9 |

---

### Task 1: Material 3 e medição do APK

**Files:**
- Create: `K/IdeActivity.kt`, `android/app/src/main/res/values-night/colors.xml`
- Modify: `android/app/build.gradle.kts`, `android/app/src/main/res/values/{themes,colors}.xml`, `K/MainActivity.kt`, `K/EditorActivity.kt`, `K/ToolsActivity.kt`, `K/Ui.kt`

**Interfaces:**
- Produces: `open class IdeActivity : AppCompatActivity()`, que chama `DynamicColors.applyToActivityIfAvailable(this)` antes de `super.onCreate`; `fun Context.themeColor(attr: Int): Int`; `fun Activity.makeToolbar(title: String): MaterialToolbar`; temas `Theme.MindStone` (`Theme.Material3.DayNight.NoActionBar`) e `Theme.MindStone.Game` (pai `android:Theme.Material.NoActionBar`, independente do outro).

- [ ] **Step 1: Medir antes.** `cd android && ./gradlew assembleRelease && stat -c %s app/build/outputs/apk/release/*.apk`. Anotar o número.
- [ ] **Step 2: Incluir a biblioteca** e trocar a base das três telas do IDE para `IdeActivity`, com `MaterialToolbar` e `MaterialAlertDialogBuilder`. Paleta fixa gerada da semente `#4FC3F7`, em `values/` (claro) e `values-night/` (escuro). `MainActivity` decide se é um jogo empacotado antes de montar qualquer tela.
- [ ] **Step 3: Medir depois**, com o mesmo comando. **Se a diferença passar de 3.145.728 bytes, parar o plano e levar os dois números a quem pediu.**
- [ ] **Step 4: Confirmar o jogo gerado.** `build/mindstone build tests/bundle/main.ss --runtime android/app/build/outputs/apk/debug/app-debug.apk -o $SCRATCH/jogo.apk`, depois `aapt2 dump xmltree --file AndroidManifest.xml $SCRATCH/jogo.apk`. Esperado: nenhuma `authorities`, `permission` ou `uses-permission` contém `io.github.alerrandrov.mindstone`. Se contiver, acrescentar o caso em `tests/test_apk.cpp` e corrigir `src/apk.cpp`.
- [ ] **Step 5:** APP e TELAS passam (os testes atuais, sem mudar o que verificam).
- [ ] **Step 6: Commit** "IDE Android: Material 3 com cores dinâmicas", com os dois tamanhos na mensagem.

### Task 2: `storage` com pasta-base

**Files:**
- Modify: `include/stone/interpreter.hpp`, `src/interpreter.cpp`, `include/stone/runtime.hpp`, `src/runtime.cpp`, `src/natives.cpp`, `android/app/src/main/cpp/mindstone_jni.cpp`, `K/NativeEngine.kt`, `K/GameActivity.kt`, `K/Sessions.kt`, `docs/SPEC.md`
- Test: `tests/test_interpreter.cpp`

**Interfaces:**
- Produces (C++): `std::string storage_base;` em `Interpreter::Options` e `Runtime::Options` (vazio = como hoje); `std::string Interpreter::storage_key(const std::string& module_path) const`, usado por `storage_scope`.
- Produces (Kotlin): `NativeEngine.create(path: String, projectDir: String, storageDir: String, storageBase: String?, globalPackages: String): Long` e `NativeEngine.replCreate(projectDir: String, storageDir: String, storageBase: String?, globalPackages: String): Long`. `projectDir` e `projectDir/packages` entram na busca de `import`. `createBundle` não muda.

- [ ] **Step 1: Teste que falha** em `storage()`, com a pasta `Ação 2`:

```cpp
// base = dir/"Ação 2"; main.ss does storage.Set("n", 1); sub/m.ss, imported by it, Set("n", 2)
CHECK(fs::exists(store / "main.ss.txt"));
CHECK(fs::exists(store / "sub_m.ss.txt"));
// The folder is renamed and the base with it: the value is still there.
CHECK_EQ(r_after_rename.joined(), std::string("1"));
// A script outside the base, and an empty base, keep the full-path name.
CHECK_EQ(files_without_base, files_before_this_change);
```

- [ ] **Step 2:** MOTOR falha: `storage_base` não existe.
- [ ] **Step 3: Implementar.** Comparar com `fs::weakly_canonical` dos dois lados, porque `/data/data/PKG` e `/data/user/0/PKG` são a mesma pasta; devolver o caminho relativo com `/`. Caminhos com `kBundlePrefix` e fora da base voltam inteiros.
- [ ] **Step 4: JNI e chamadas.** Remover `global_packages()`; por enquanto, as telas passam `storageBase = null` e `files/packages`.
- [ ] **Step 5:** MOTOR e APP passam. Repetir MOTOR em `build-asan`.
- [ ] **Step 6:** Documentar na SPEC, junto ao `storage` do Android. **Commit** "storage: pasta-base opcional para nomes que sobrevivem a mudanças de pasta".

### Task 3: Nomes, projetos e principal

**Files:**
- Create: `K/Names.kt`, `K/Project.kt`, `K/ProjectStore.kt`
- Modify: `android/app/build.gradle.kts` (`testImplementation("junit:junit:4.13.2")`)
- Test: `T/ProjectStoreTest.kt`

**Interfaces:**
- Produces:

```kotlin
object Names {
    fun isValidProject(name: String): Boolean  // letters, digits, space - _ ; 1..60; no space at the ends
    fun isValidFile(name: String): Boolean     // A-Z a-z 0-9 _ - . ; 1..60; does not start with '.'
    fun sanitizeProject(raw: String): String   // never empty: "Projeto"
    fun sanitizeFile(raw: String): String      // keeps the extension; never empty: "arquivo"
}
class Project(val dir: File, val saves: File) {
    val name: String
    fun file(rel: String): File                // throws IllegalArgumentException outside dir
    fun relative(file: File): String?          // null outside dir; accepts /data/data aliases
    fun main(): String?                        // the spec's four rules; null = ask
    fun mainCandidates(): List<String>         // StoneScript files of the whole project, not packages/
    fun setMain(rel: String)                   // keeps other project.cfg lines
    fun fileCount(): Int                       // without packages/ and dot files
    fun lastModified(): Long
}
class ProjectStore(val files: File) {          // files = context.filesDir
    val root: File                             // files/projects
    val globalPackages: File                   // files/packages
    fun list(): List<Project>                  // most recently changed first
    fun get(name: String): Project?
    fun projectOf(file: File): Project?
    fun create(name: String, mainText: String): Project  // main.ss + project.cfg
    fun uniqueName(base: String): String       // "Cripta", "Cripta 2", "Cripta 3"…
    fun rename(project: Project, newName: String): Project  // moves saves too
    fun duplicate(project: Project): Project   // "Cripta 2", without saves
    fun delete(project: Project)               // dir and saves
}
class ProjectException(message: String) : Exception(message)  // text ready for the user
```

- [ ] **Step 1: Testes que falham:** `namesFollowTheRules` ("Ação 2" vale; "", " a", "a/b", ".." e 61 letras não); `mainFollowsProjectCfgThenMainThenOnlyScript` (as quatro regras, e `project.cfg` apontando para arquivo ausente); `setMainKeepsOtherLines`; `uniqueNameIgnoresCase` ("cripta" existe → "Cripta 2"); `renameMovesSaves`; `renameChangesOnlyCase` ("cripta" → "Cripta" funciona); `renameToExistingFails`; `deleteRemovesSaves`; `duplicateDoesNotCopySaves`; `fileRefusesPathsOutside` (`../x`, `/etc/x`); `listIsNewestFirst`.
- [ ] **Step 2:** JVM falha: classes não existem.
- [ ] **Step 3: Implementar.** Mudança só de maiúsculas passa por um nome temporário.
- [ ] **Step 4:** JVM passa. **Commit** "IDE Android: modelo de projetos".

### Task 4: Operações com arquivos

**Files:**
- Modify: `K/Project.kt`
- Test: `T/ProjectFilesTest.kt`

**Interfaces:**
- Consumes: Task 3.
- Produces, em `Project`:

```kotlin
data class Node(val rel: String, val name: String, val isDir: Boolean, val children: List<Node>)
fun tree(): List<Node>                         // folders first, alphabetical, no dot files
fun createFile(rel: String, text: String): String
fun createFolder(rel: String): String
fun rename(rel: String, newName: String): String     // returns the new relative path
fun move(rel: String, targetDir: String): String     // "" = project root
fun duplicate(rel: String): String                   // "mapa_2.lua"
fun delete(rel: String)
fun read(rel: String): String
fun write(rel: String, text: String)                 // temporary file, then rename
fun isReadOnly(rel: String): Boolean                 // packages/ and below
enum class Kind { STONE, LUA, TEXT, OTHER }
fun kind(rel: String): Kind                          // OTHER: over 1 MB or not UTF-8
```

- [ ] **Step 1: Testes que falham:** `treeOrdersAndHidesDotFiles`; `renameMovesTheSaveFile` (`sons/Passos.ss` leva `sons_Passos.ss.txt`); `movingAFolderMovesEverySaveInside`; `renamingMainUpdatesProjectCfg`; `movingAFolderWithMainUpdatesProjectCfg`; `cannotMoveAFolderIntoItself`; `cannotOverwriteAnExistingFile` (criar, renomear e mover); `renameChangesOnlyCase`; `packagesAreReadOnly` (todas as mudanças lançam `ProjectException`); `kindRejectsBinaryAndLarge` (1.048.576 bytes de texto vale; um a mais, não); `failedWriteKeepsTheOldText` (pasta sem permissão de escrita; o teste usa `assumeTrue` só se rodar como root, em que a permissão não vale).
- [ ] **Step 2:** JVM falha.
- [ ] **Step 3: Implementar.** Os dados salvos a mover saem da lista de scripts sob o caminho, cada um pelo seu nome (`[^A-Za-z0-9.-]` byte a byte vira `_`, mais `.txt`, igual a `Storage::file_for`), nunca por prefixo.
- [ ] **Step 4:** JVM passa. **Commit** "IDE Android: criar, mover, renomear e apagar arquivos do projeto".

### Task 5: Atualização dos scripts antigos e zip

**Files:**
- Create: `K/LegacyMigration.kt`, `K/ProjectZip.kt`
- Modify: `K/ProjectStore.kt`
- Test: `T/LegacyMigrationTest.kt`, `T/ProjectZipTest.kt`

**Interfaces:**
- Produces:

```kotlin
object LegacyMigration { fun run(files: File, packageName: String) }   // safe to call again
object ProjectZip {
    const val MAX_FILES = 5_000
    const val MAX_BYTES = 200L * 1024 * 1024
    fun export(project: Project, out: OutputStream)
    fun import(store: ProjectStore, input: InputStream, fileName: String): Project
}
// ProjectStore companion: runs the migration and installs the examples, once per process.
fun open(context: Context): ProjectStore
```

- [ ] **Step 1: Testes que falham da atualização:** `movesScriptsPackagesAndSaves` (saves com prefixo `_data_user_0_PKG_files_scripts_` e `_data_data_PKG_files_scripts_`); `runningTwiceChangesNothing`; `finishesAfterStoppingBetweenTheTwoSteps` (pasta já movida, saves ainda não); `unknownSavesStay`; `neverOverwritesASave`; `emptyScriptsFolderMakesNoProject`.
- [ ] **Step 2: Testes que falham do zip:** `roundTripIsIdentical` (bytes de todos os arquivos, com `packages/`, pasta vazia e nome com acento); `savesAreNotExported`; `importNeverOverwrites` ("Cripta" → "Cripta 2"); `importsAZipWithoutATopFolder` (nome vem do arquivo); `importsAMacZip` (`__MACOSX/` e `.DS_Store` ignorados); `importsWithoutProjectCfg`; `refusesDangerousPaths` (`../x`, `/x`, `a\\..\\x`, `C:x`); `refusesTooManyFiles`; `refusesTooManyBytes` (contados ao descompactar, não pelo cabeçalho); `aFailedImportLeavesNothing`; `refusesAFileThatIsNotAZip`.
- [ ] **Step 3:** JVM falha.
- [ ] **Step 4: Implementar** com `java.util.zip`. Extrair em `files/tmp-import/` e mover no fim; `open()` limpa restos dessa pasta. `open()` instala `cripta`, `hello` e `snake` como projetos "Cripta", "Hello" e "Snake" só se a preferência `examples_installed_v1` não existir **e** não houver `files/scripts`.
- [ ] **Step 5:** JVM passa. **Commit** "IDE Android: levar os scripts antigos para um projeto; exportar e importar zip".

### Task 6: Tela do projeto com abas

**Files:**
- Create: `K/ProjectActivity.kt`, `K/EditorTabs.kt`, `K/Dialogs.kt`
- Modify: `K/GameActivity.kt`, `K/CodeEditor.kt`, `android/app/src/main/AndroidManifest.xml`, `strings.xml`
- Test: `U/ProjectTest.kt`, `U/UiHelpers.kt` (auxiliares movidos de `AppTest.kt`)

**Interfaces:**
- Consumes: Tasks 1 a 5.
- Produces:

```kotlin
// ProjectActivity
companion fun open(context: Context, project: String, rel: String? = null, line: Int = 0)
// GameActivity: finds the project of the file; without one, runs as today
companion fun runFile(context: Context, file: File)
class EditorTabs(activity: ProjectActivity, project: Project) {
    fun open(rel: String, line: Int = 0, col: Int = 0)
    fun saveAll(): Boolean                 // false and the tabs stay dirty if a write fails
    fun renamed(oldRel: String, newRel: String)  // files and folders
    fun deleted(rel: String)
    fun reloadChanged()
}
```

- [ ] **Step 1: Testes de tela que falham:** `runUsesTheMainFileWithAModuleOpen`; `runThisFileRunsTheOpenScript`; `luaHasNoRunThisFile`; `errorInMainOpensItAtTheLine`; `firstRunAsksForTheMainFile` (e grava); `tabsKeepUnsavedTextAndUndo`; `tabsComeBackAfterReopening`; `rotationKeepsUnsavedText` (duas abas alteradas); `closedTabSavesItsText`; `fileChangedOutsideReloads`; `deletedFileClosesItsTab`; `gameSavesInTheProjectFolder` (projeto "Ação 2" → `files/saves/Ação 2/main.ss.txt`).
- [ ] **Step 2: Implementar.** Um `CodeEditor` por aba, para manter desfazer e cursor. Abas e aba ativa ficam em `SharedPreferences("tabs")`, por projeto. Arquivos de `packages/` abrem sem edição e com um aviso fixo. ▶ verifica o principal e o arquivo ativo; `NativeEngine.create` recebe `storageBase = project.dir`. Atalhos: os de hoje, mais Ctrl+W para fechar a aba.
  Até a Task 9 a lista antiga ainda existe: estas telas usam `ProjectStore(filesDir)`, não `ProjectStore.open`, para a atualização dos scripts não rodar antes da hora.
- [ ] **Step 3:** Falha ao salvar mostra a mensagem do sistema e mantém o ponto na aba.
- [ ] **Step 4:** Adaptar os testes de editor e de jogo de `AppTest.kt` à tela nova, mantendo o que cada um verifica.
- [ ] **Step 5:** JVM, APP e TELAS passam. **Commit** "IDE Android: tela do projeto com abas".

### Task 7: Console e terminal por projeto

**Files:**
- Modify: `K/Sessions.kt`, `K/ToolsActivity.kt`, `K/TermPanel.kt`, `K/ProjectActivity.kt`
- Create: `K/CommandLine.kt`
- Test: `T/CommandLineTest.kt`, `U/ToolsTest.kt` (testes movidos de `AppTest.kt`)

**Interfaces:**
- Produces: `ToolsActivity.open(context: Context, tab: Int, project: String?)`; `ConsoleSession.ensure(context: Context, project: Project?)`; `ShellSession.ensure(context: Context, project: Project?)`; `fun splitWords(line: String): List<String>` (aspas simples, duplas e `\`).

- [ ] **Step 1: Teste JVM que falha** `splitsLikeTheShell`: `run "a b/x.ss"`, `run a\ b/x.ss` e `run 'a b/x.ss'` dão `["run", "a b/x.ss"]`; aspa sem par vai até o fim.
- [ ] **Step 2: Testes de tela que falham:** `terminalStartsInTheProject` (prompt termina em `Ação 2 $`); `openingAnotherProjectChangesTheFolder`; `aRunningCommandKeepsTheFolder` (`sleep 5`); `consoleImportsAProjectModule`; `changingProjectRestartsTheConsole` (variável some, linha avisa); `runFromTheTerminalUsesTheProjectSaves`; `editOpensAFileInASubfolder`; `toolsWithoutAProjectStartInProjects` (`~/projects $`).
- [ ] **Step 3: Implementar.** A mudança de pasta vai ao shell como `cd` com o caminho entre aspas simples (`'` vira `'\''`). O ambiente ganha `MINDSTONE_PROJECT`; `MINDSTONE_SCRIPTS` continua, com o mesmo valor. Atualizar a ajuda e as boas-vindas.
- [ ] **Step 4:** JVM, APP e TELAS passam, inclusive os testes atuais de pacotes e de relatório do jogo. **Commit** "IDE Android: console e terminal no projeto atual".

### Task 8: Gaveta de arquivos

**Files:**
- Create: `K/FileDrawer.kt`
- Modify: `K/ProjectActivity.kt`, `K/Dialogs.kt`, `strings.xml`, `AndroidManifest.xml`, `res/drawable/` (ícones próprios), `res/xml/file_paths.xml` (novo)
- Test: `U/DrawerTest.kt`

**Interfaces:**
- Consumes: `Project` (Task 4), `EditorTabs` (Task 6).
- Produces: `class FileDrawer(activity: ProjectActivity, project: Project, tabs: EditorTabs)` com `fun refresh()`.

- [ ] **Step 1: Testes de tela que falham:** `createsAModuleInAFolderAndRunsIt` (pasta `sons`, `Passos.ss`, `import sons/Passos`); `createsALuaModule`; `renamingAnOpenDirtyFileKeepsItsText` (o texto não salvo termina no caminho novo; o antigo não existe); `movingAFolderUpdatesOpenTabs`; `deletingAsksFirst`; `mainShowsTheMarkAndCanChange`; `packagesOfferNoChanges`; `installedPackageAppearsAfterTheTerminal`; `backClosesTheDrawerFirst`; `binaryFileOffersSharing`.
- [ ] **Step 2: Implementar.** Antes de renomear, mover ou apagar, `saveAll()`; se falhar, a operação para. Depois, `tabs.renamed`/`deleted`. Pastas abertas são lembradas por projeto. Renomear ou mover script mostra "Confira os import que usam este arquivo". Importar arquivo usa `ACTION_OPEN_DOCUMENT` e `Names.sanitizeFile`; "Salvar cópia em…" usa `ACTION_CREATE_DOCUMENT`. Um arquivo `Kind.OTHER` oferece compartilhar, por um `FileProvider` com autoridade `${applicationId}.files` limitado a `files/projects/`.
- [ ] **Step 3:** APP e TELAS passam. **Commit** "IDE Android: árvore de arquivos na gaveta".

### Task 9: Lista de projetos, exportar e importar

**Files:**
- Modify: `K/MainActivity.kt` (reescrita), `K/ProjectActivity.kt`, `strings.xml`, `AndroidManifest.xml`, `android/tools/test-game-apk.sh`
- Delete: `K/ScriptStore.kt`, `K/EditorActivity.kt`
- Test: `U/ProjectListTest.kt`; `U/AppTest.kt` perde o que foi movido

**Interfaces:**
- Consumes: `ProjectStore.open`, `ProjectZip`, `ProjectActivity.open`, `ToolsActivity.open`.

- [ ] **Step 1: Testes de tela que falham:** `freshInstallShowsTheExamples` (Cripta, Hello, Snake); `newProjectOpensWithoutErrors`; `oldScriptsAppearInMeusScripts` (scripts, pacote e dado salvo antigos; o jogo lê o valor); `renameDuplicateAndDelete`; `emptyListExplains`; `importsALooseScript`. O seletor de arquivos do Android varia por versão; por isso os testes chamam `MainActivity.importFrom(uri: Uri)` (`@VisibleForTesting`) com um arquivo do próprio app.
- [ ] **Step 2: Implementar.** Todas as telas do IDE passam a usar `ProjectStore.open`. `RecyclerView` com cartões, botão "Novo projeto", menu com importar, terminal, console e sobre. Exportar com `ACTION_CREATE_DOCUMENT` (`application/zip`) também no menu do projeto. Trabalho demorado em segundo plano, com indicador. O aviso "Desinstalar o app apaga os projetos" aparece em Sobre e após exportar. Apagar projeto avisa que os dados salvos vão junto.
- [ ] **Step 3: Jogo empacotado.** Em `test-game-apk.sh`, falhar se `run-as PKG ls files/projects` existir. No CI, gerar dois jogos com nomes diferentes, instalar os dois com o IDE presente e abrir cada um.
- [ ] **Step 4:** JVM, APP e TELAS passam. `grep -rn "ScriptStore\|EditorActivity" android/app/src` não acha nada. **Commit** "IDE Android: lista de projetos, exportar e importar".

### Task 10: Cores, acessibilidade, documentação e fechamento

**Files:**
- Modify: `values/colors.xml`, `values-night/colors.xml`, `K/CodeEditor.kt`, `K/Ansi.kt`, `K/Transcript.kt`, `K/TermPanel.kt`, `android/README.md`, `README.md`
- Test: `T/ContrastTest.kt`, `U/LookTest.kt`

- [ ] **Step 1: Teste JVM que falha** `textColorsAreReadable`: lê os dois `colors.xml` e exige contraste WCAG ≥ 4,5 de toda cor `syn_*` e `term_*` contra as superfícies mais difíceis: `#ECECEC` no claro e `#242424` no escuro.
- [ ] **Step 2: Teste de tela que falha** `iconButtonsAreLabelledAndLargeEnough`: em cada tela do IDE, todo item clicável sem texto tem descrição e mede ao menos 48 dp.
- [ ] **Step 3: Implementar.** Cores ANSI do terminal passam de constantes a recursos `term_*`; mudar o tema recolore o texto que já está na tela. Fundos vêm de `themeColor(...)`.
- [ ] **Step 4: Capturas** de lista, projeto, gaveta, console e terminal, em claro e escuro (`cmd uimode night yes|no`; no Android 7, `AppCompatDelegate.setDefaultNightMode` pelo teste). Olhar as imagens do artefato do CI nos três Androids e corrigir o que estiver cortado ou ilegível.
- [ ] **Step 5: Documentação:** estrutura de pastas, projetos, principal, zip, o que se perde ao desinstalar e como a atualização trata os scripts antigos.
- [ ] **Step 6: Fechamento.** MOTOR em `build`, `build-clang` e `build-asan`; JVM; APP; TELAS; e o CI completo com `.../workflows/ci.yml/dispatches -f ref=ccr-9d1e4b4a-0lqron`. Medir de novo o APK de release e comparar com a Task 1.
- [ ] **Step 7: Commit** "IDE Android: cores legíveis, acessibilidade e documentação".
