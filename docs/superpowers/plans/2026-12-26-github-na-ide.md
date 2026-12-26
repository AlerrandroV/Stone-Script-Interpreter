# GitHub na IDE — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Publicar, enviar, receber e baixar projetos pelo GitHub dentro do app Android.

**Architecture:** `src/git.cpp` ganha rede por um transporte próprio da libgit2, que pede cada requisição a uma interface `Http`. No PC, os testes a ligam ao `git` de verdade; no app, ao HTTPS do Android, que é também quem põe o acesso. Kotlin cuida de entrar, da API do GitHub e das telas.

**Tech Stack:** C++17, libgit2 1.9.6, JNI, Kotlin, `HttpURLConnection`, Android Keystore, `org.json` do Android, Material 3.

**Spec:** `docs/superpowers/specs/2026-12-26-github-na-ide-design.md`

## Global Constraints

- `minSdk = 24`, `targetSdk = 36`; `applicationId` e assinatura não mudam. Nenhuma dependência nova no app; o APK cresce no máximo 300.000 bytes sobre 15.445.576. Jogos gerados e programa de PC não mudam.
- Escopos: `repo offline_access`. Nunca há Client secret. Client ID em `android/app/src/main/res/values/github.xml` (`github_client_id`), vazio até a pessoa mandá-lo.
- O acesso só vai a `https://github.com` e `https://api.github.com`, nome exato. Nunca em log, mensagem, exceção ou no Intent.
- Nunca `force`. Limites: 5.000 arquivos, 200 MB; conexão 20 s, leitura 60 s.
- Textos em português em `strings.xml`; comentários do código em inglês. Testes usam `Ana <ana@example.com>` e acessos inventados.
- Rede e git fora da thread principal, sob a trava de `ProjectStore.alone`.
- Nunca pular ou desativar um teste. Commits no branch `ccr-9d1e4b4a-0lqron`, com os trailers da sessão.

## Como verificar

| Nome | Comando | Passa quando |
|---|---|---|
| **GIT** | `cmake -S . -B build-git -DMINDSTONE_BUILD_GIT=ON -DMINDSTONE_WINDOW=OFF && cmake --build build-git -j4 && (cd build-git && ctest -j4 --output-on-failure)` | `100% tests passed`, com `git` e `git_interop` |
| **MOTOR** | `cmake --build build -j4 && (cd build && ctest -j4 --output-on-failure)` | `100% tests passed` |
| **JVM** | `cd android && ./gradlew testDebugUnitTest` | `BUILD SUCCESSFUL` |
| **APP** | `cd android && ./gradlew assembleDebug assembleDebugAndroidTest` | `BUILD SUCCESSFUL`, sem avisos novos |
| **TELAS** | push e dispatch de `android.yml` no branch | os três jobs `emulator` com `success` |

## Review Focus

1. A internet cai no meio de receber ou enviar: pasta e histórico iguais, e tentar de novo funciona (Task 2).
2. Texto ainda não salvo no editor ao tocar em Receber: nada se perde, e as abas mostram os arquivos novos (Task 5).
3. Projeto importado cujo `.git/config` aponta para outro site ou traz `insteadOf`: o acesso não sai (Task 3).
4. O celular fecha o app durante a renovação do acesso: não fica um acesso pela metade (Task 3).
5. Repositório renomeado, apagado ou sem permissão no GitHub: mensagem que diz o que fazer, projeto intacto (Tasks 3 e 5).

## File Structure

K/, T/ e U/ são as pastas Kotlin do app, dos testes JVM e dos testes de tela.

| Arquivo | Papel |
|---|---|
| `include/stone/git.hpp`, `src/git.cpp` | juntar e mover os arquivos (reusa o que `go_back` faz) |
| `src/git_remote.cpp`, `src/git_internal.hpp` | transporte, conferir, enviar e baixar; o que os dois arquivos dividem |
| `tests/test_git_remote.cpp` | rede contra `git upload-pack` e `git receive-pack --stateless-rpc` |
| `android/app/src/main/cpp/git_jni.cpp`, `K/GitEngine.kt` | a ponte |
| `K/GitHubLogin.kt`, `K/GitHubAccess.kt` | entrar por código; guardar e renovar o acesso |
| `K/GitHubApi.kt`, `K/GitHubHttp.kt` | usuário e repositórios; requisições, inclusive as do git |
| `K/Remotes.kt` | regras: publicar, enviar, receber, baixar |
| `K/GitHubPanel.kt`, `K/ConflictsActivity.kt`, `K/CloneActivity.kt` | telas |

---

### Task 1: Motor — conferir, enviar e baixar

**Files:** Create `src/git_remote.cpp`, `src/git_internal.hpp`, `tests/test_git_remote.cpp`; Modify `include/stone/git.hpp`, `src/git.cpp`, `CMakeLists.txt`, `android/app/src/main/cpp/CMakeLists.txt`, `.github/workflows/android.yml` (o cache do Gradle também é gravado fora de `main`, porque o Maven Central recusou downloads por excesso)

**Interfaces — Produces:**

```cpp
// One request at a time. An empty `type` is a GET; otherwise a POST of that content type.
class Http {
public:
    virtual ~Http() = default;
    virtual bool open(const std::string& url, const std::string& type, std::string& error) = 0;
    virtual bool write(const char* data, std::size_t size, std::string& error) = 0;
    virtual long read(char* data, std::size_t size, std::string& error) = 0;  // 0 at the end, -1 on error
    virtual void close() = 0;
};
using Progress = std::function<bool(std::int64_t done, std::int64_t total)>;  // false cancels
struct Remote { std::string url; int to_send = 0, to_receive = 0; };          // url empty: none
bool set_remote(const std::string& dir, const std::string& url, std::string& error);  // "" forgets it
bool remote(const std::string& dir, Remote& out, std::string& error);                 // no network
bool fetch(const std::string& dir, Http& http, const Progress& progress, std::string& error);
bool push(const std::string& dir, Http& http, const Progress& progress, std::string& error);
bool clone(const std::string& dir, const std::string& url, Http& http, const Progress& progress, std::string& error);
```

- [ ] **Step 1: Testes que falham**, com um `Http` que roda o `git` do PC sobre um repositório `--bare`:
  - `push_then_clone_is_the_same`: `ação.ss` e um binário vão e voltam iguais; `git fsck --strict` passa dos dois lados.
  - `counts_both_ways`: 2 versões aqui e 1 lá dão `to_send = 2`, `to_receive = 1` depois de `fetch`.
  - `push_never_overwrites`: com versão nova lá, `push` devolve `false`, com "Receba" na mensagem, e o repositório de lá não muda.
  - `clone_follows_the_main_branch`: ramo principal `master` vira o ramo local `master`, e `push` vai para ele.
  - `clone_refuses_too_much`: 5.001 arquivos, ou mais bytes que o limite (parâmetro só do teste), falham sem deixar a pasta.
  - `a_file_named_dot_git_or_with_dots_is_refused`: árvore com `../x` ou `.git/config` não escreve nada fora.
  - `an_empty_repository_clones_with_a_message`.
  - `refusals_are_explained`: respostas com `GH007`, `GH001` e `without workflow scope` viram mensagens em português; outra recusa mostra o texto do servidor.
- [ ] **Step 2:** Rodar **GIT**. Esperado: não compila, `stone::git::Http` não existe.
- [ ] **Step 3:** Implementar. Transporte com `git_transport_smart` e `git_smart_subtransport_definition{cb, 1, http}`, dado por `callbacks.transport`, não registrado para o processo. `redirects` desligado na libgit2. A URL vem de `set_remote`, nunca passa por `insteadOf`.
- [ ] **Step 4:** Rodar **GIT**, também com `-fsanitize=address,undefined`, e **MOTOR**. Esperado: tudo passa.
- [ ] **Step 5:** Commit `git: conferir, enviar e baixar por HTTPS de fora`

### Task 2: Motor — receber e juntar

**Files:** Modify `include/stone/git.hpp`, `src/git.cpp`, `src/git_internal.hpp`, `tests/test_git_remote.cpp`

**Interfaces — Produces:**

```cpp
struct Conflict { std::string path; char here, there; };  // 'M'odified, 'D'eleted or 'N'ew on each side
struct Choice   { std::string path; bool theirs; };
// Joins what `fetch` brought. With conflicts not in `choices`, fills them, changes nothing and returns true.
bool receive(const std::string& dir, const std::vector<Choice>& choices, const Own& own, const Author& author,
             std::vector<Conflict>& conflicts, std::string& error);
bool remote_file(const std::string& dir, const std::string& path, bool& exists, std::string& text, std::string& error);
bool compare(const std::string& dir, const std::string& path, Diff& out, std::string& error);  // here -> there
```

- [ ] **Step 1: Testes que falham:**
  - `only_there_moved`: arquivos iguais aos de lá, `log` sem versão extra, `to_receive = 0`.
  - `both_moved_apart`: linhas 1 e 20 do mesmo arquivo, mais um arquivo novo de cada lado, juntam-se; a versão nova tem dois pais e `git fsck` passa.
  - `same_line_asks`: devolve o conflito e pasta, `HEAD` e índice não mudam; com `theirs` fica o texto de lá, sem marcas `<<<<`; com `!theirs`, o daqui; as duas versões continuam no `log`.
  - `deleted_on_one_side_asks`, nos dois sentidos; `a_binary_on_both_sides_asks`.
  - `own_file_keeps_its_text`: `project.cfg` diferente não vira conflito e fica com `own.text`.
  - `unrelated_histories_are_refused`.
  - `a_cut_connection_changes_nothing`: `Http` que falha no meio de `fetch` e de `push`; pasta e `log` iguais, `fsck` passa, e repetir funciona.
  - `a_full_disk_keeps_everything`: `RLIMIT_FSIZE` pequeno durante `receive`.
  - `history_with_a_join_reads_well`: `version_changes` de uma junção mostra o que ela trouxe em relação ao lado daqui, e `go_back` a uma versão de antes funciona.
- [ ] **Step 2:** Rodar **GIT**. Esperado: não compila, `receive` não existe.
- [ ] **Step 3:** Implementar. O miolo de `go_back` vira `move_to(repo, target tree, own, message, parents)`, usado pelos dois. A junção é feita em memória com `git_merge_commits`; o repositório nunca entra em estado de junção.
- [ ] **Step 4:** Rodar **GIT** com e sem sanitizadores. Esperado: tudo passa, inclusive os testes antigos de `go_back` sem mudança.
- [ ] **Step 5:** Commit `git: receber e juntar, perguntando o que se choca`

### Task 3: Entrar, guardar o acesso e falar com o GitHub

**Files:** Create `K/GitHubLogin.kt`, `K/GitHubAccess.kt`, `K/GitHubApi.kt`, `K/GitHubHttp.kt`, `android/app/src/main/res/values/github.xml`, `T/GitHubLoginTest.kt`, `T/GitHubHttpTest.kt`, `U/GitHubAccessTest.kt`; Modify `backup_rules.xml`, `data_extraction_rules.xml`, `android/app/build.gradle.kts` (`org.json` só em `testImplementation`)

**Interfaces — Produces:**

```kotlin
data class Reply(val code: Int, val headers: Map<String, String>, val body: ByteArray)
fun interface Web { fun send(method: String, url: String, headers: Map<String, String>, body: ByteArray?): Reply }
class DeviceCode(val userCode: String, val page: String, internal val device: String, val expires: Long, val interval: Long)
class GitHubLogin(web: Web, clientId: String, access: GitHubAccess, now: () -> Long, sleep: (Long) -> Unit) {
    fun start(): DeviceCode
    fun wait(code: DeviceCode, cancelled: () -> Boolean): Boolean   // false: cancelled here
}
class GitHubAccess(files: File) { val signedIn: Boolean; fun save(t: Tokens); fun load(): Tokens?; fun forget() }
data class GitHubUser(val id: Long, val login: String) { val privateEmail: String }  // ID+LOGIN@users.noreply.github.com
data class GitHubRepo(val fullName: String, val private: Boolean, val description: String?, val canPush: Boolean)
class GitHubApi(...) { fun user(): GitHubUser; fun repos(page: Int): List<GitHubRepo>; fun create(name: String, private: Boolean): GitHubRepo }
object GitHubUrl { fun parse(text: String): String? }   // "ana/cripta" from a link, or null
class GitHubConnection(...)   // what git_jni.cpp calls: open, write, read, close, with the access
```

- [ ] **Step 1: Testes que falham:**
  - Login: `authorization_pending` espera `interval`; `slow_down` passa a esperar o novo; `expired_token`, `access_denied` e `device_flow_disabled` dão mensagens diferentes; cancelar para de perguntar.
  - Acesso: vencido em menos de 5 minutos é renovado uma vez, com os novos gravados num arquivo temporário e trocados de uma vez antes do uso; `bad_refresh_token` apaga e pede para entrar.
  - `the_access_goes_only_to_github`: `github.com.evil.com`, `http://github.com`, `https://x@evil.com/github.com`, outra porta e redirecionamento para fora são recusados **antes** de abrir a conexão, e nenhum texto de erro contém o acesso.
  - `a_renamed_repository_is_followed`: 301 dentro de `github.com` no GET muda também o endereço do POST seguinte.
  - 401, 403 com limite de uso, 404 e falta de internet têm mensagens próprias.
  - `GitHubUrl.parse`: aceita `https://github.com/ana/cripta(.git)(/)` e `github.com/ana/cripta`; recusa `git@`, outros sites e caminhos extras.
  - No emulador: gravar, ler e esquecer; o arquivo não contém o texto do acesso; arquivo estragado vale como "não entrou".
- [ ] **Step 2:** Rodar **JVM**. Esperado: não compila.
- [ ] **Step 3:** Implementar. AES/GCM com chave do `AndroidKeyStore`; o git usa Basic com o login e o acesso; a API usa `Authorization: Bearer`. `files/github/` e `files/tmp-clone/` ficam fora de backup e de troca de celular.
- [ ] **Step 4:** Rodar **JVM** e **APP**. Esperado: passam.
- [ ] **Step 5:** Commit `android: entrar no GitHub por código, com o acesso cifrado`

### Task 4: A ponte e as regras

**Files:** Create `K/Remotes.kt`, `U/RemotesTest.kt`; Modify `git_jni.cpp`, `K/GitEngine.kt`, `K/Project.kt` (identidade ao receber), `K/ProjectStore.kt`, `proguard-rules.pro`

**Interfaces:**
- Consumes: Tasks 1 a 3.
- Produces:

```kotlin
class Remotes(store: ProjectStore, github: GitHub) {
    fun state(p: Project): GitRemote?                     // no network
    fun check(p: Project, progress: GitProgress)
    fun publish(p: Project, name: String, private: Boolean, progress: GitProgress)
    fun send(p: Project, progress: GitProgress)
    fun receive(p: Project, choices: Map<String, Boolean>, progress: GitProgress): List<GitConflict>  // empty: done
    fun download(repo: String, progress: GitProgress): Project
    fun forget(p: Project)
}
```

- [ ] **Step 1: Testes que falham**, no emulador, com um `Http` que serve respostas gravadas de um repositório pequeno e um `Web` de mentira:
  - `receives_over_unsaved_text`: a mudança não salva vira "Antes de receber" e continua no histórico.
  - `identity_when_receiving`: `package` daqui, `version_code` o maior dos dois.
  - `publish_with_a_failed_send_stays_connected`; `a_taken_name_says_so`.
  - `download_shows_up_only_when_complete`: falha no meio não deixa projeto nem `tmp-clone`.
  - `an_exception_in_the_connection_is_an_error_not_a_crash`: exceção Java dentro do JNI vira `ProjectException`.
- [ ] **Step 2:** Rodar **APP**. Esperado: não compila, `Remotes` não existe.
- [ ] **Step 3:** Implementar. Cada chamada JNI ao `GitHubConnection` confere e limpa a exceção pendente.
- [ ] **Step 4:** Rodar **JVM**, **APP** e **TELAS**. Esperado: passam.
- [ ] **Step 5:** Commit `android: publicar, enviar, receber e baixar`

### Task 5: Telas e terminal

**Files:** Create `K/GitHubPanel.kt`, `K/ConflictsActivity.kt`, `K/CloneActivity.kt`, `U/GitHubScreenTest.kt`; Modify `K/VersionsActivity.kt`, `K/VersionWork.kt`, `K/MainActivity.kt`, `K/ProjectActivity.kt`, `K/ChangeActivity.kt`, `K/GitCommand.kt`, `K/Sessions.kt`, `T/GitCommandTest.kt`, `strings.xml`, `AndroidManifest.xml`

**Interfaces — Consumes:** `Remotes`, `GitHubLogin`, `GitHubApi`; `VersionWork.start` ganha andamento e cancelamento.

- [ ] **Step 1: Testes que falham:**
  - `GitCommandTest`: `push`, `pull` e `clone LINK` são reconhecidos; `push --force` e `clone` sem link explicam.
  - Tela: entrar mostra o código e o copia; publicar vem com "Privado" marcado; os contadores aparecem; enviar e receber funcionam; cancelar volta ao estado de antes.
  - `conflicts_need_every_choice`: "Concluir" só fica ativo com tudo escolhido, e as escolhas sobrevivem a girar a tela.
  - `receive_with_an_open_editor`: texto digitado e não salvo continua no histórico, e a aba mostra o arquivo recebido.
  - `rotation_while_sending_sends_once`.
  - `without_a_client_id_the_screen_explains`.
  - `a_missing_repository_leaves_the_project_alone`.
- [ ] **Step 2:** Rodar **APP** e **JVM**. Esperado: não compila.
- [ ] **Step 3:** Implementar as telas como no spec, com os componentes Material já usados. A tela do código tem a mesma proteção contra captura que a da cópia da chave, se ela tiver uma.
- [ ] **Step 4:** Rodar **JVM**, **APP** e **TELAS**; olhar as capturas claras e escuras. Esperado: passam.
- [ ] **Step 5:** Commit `android: telas do GitHub e git push, pull e clone no terminal`

### Task 6: Documentação e fechamento

**Files:** Modify `android/README.md`

- [ ] **Step 1:** Documentar: como entrar, publicar, enviar, receber, escolher num conflito, baixar e sair; o cadastro do OAuth App para quem compila o próprio app; onde fica o acesso.
- [ ] **Step 2:** Rodar **GIT**, **MOTOR**, **JVM**, **APP** e `assembleRelease`. Esperado: passam; APK de release de até 15.745.576 bytes; um jogo gerado dele não tem `libmindstone_git.so` nem a palavra `github_client_id`.
- [ ] **Step 3:** `ci.yml` e `android.yml` no branch. Esperado: tudo `success`.
- [ ] **Step 4:** Commit `docs: GitHub na IDE`
- [ ] **Step 5:** Entregar o APK à pessoa com um roteiro de teste na conta dela, que é a única parte que os testes não cobrem.
